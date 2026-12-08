// Test run of the layout export:
//   test_layout [input.vfk] [layout.json]
// Loads the VFK (default: the sample in data/), writes layout.json
// (default: ./layout.json), reads it back and checks its structure.
// Open the written file in editor/layout2pdf.html to get the PDF.

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextStream>
#include <cmath>
#include <cstdio>

#include "layoutexporter.h"
#include "processvfk.h"
#include "vfkdrawingbuilder.h"
#include "vfktablebuilder.h"
#include "DesignConfig/bpej.h"
#include "DesignConfig/vymery.h"

namespace {

int failures = 0;

void check(bool ok, const QString &what)
{
    QTextStream out(stdout);
    out << (ok ? "  ok    " : "  FAIL  ") << what << "\n";
    if (!ok)
        ++failures;
}

QJsonObject objectById(const QJsonArray &objects, const QString &id)
{
    for (const QJsonValue &v : objects)
        if (v.toObject().value(QStringLiteral("id")).toString() == id)
            return v.toObject();
    return {};
}

} // namespace

int main(int argc, char *argv[])
{
    QTextStream out(stdout);
    out.setEncoding(QStringConverter::Utf8);

    const QString vfkPath  = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QStringLiteral(VFK_SAMPLE_PATH);
    const QString jsonPath = argc > 2 ? QString::fromLocal8Bit(argv[2]) : QStringLiteral("layout.json");

    out << "VFK:    " << vfkPath << "\n" << "layout: " << jsonPath << "\n";

    if (!ProcessVFK::loadVFK(vfkPath)) {
        out << "FAIL  cannot load VFK\n";
        return 1;
    }

    // start from scratch, so that the default positions are tested
    QDir().mkpath(QFileInfo(jsonPath).absolutePath());
    QFile::remove(jsonPath);

    // values the user would type in (the rest comes from the VFK or stays empty)
    const LayoutExporter::FieldValues values = {
        {QStringLiteral("ucel"), QStringLiteral("rozdělení pozemku")},
    };
    if (!LayoutExporter::exportLayout(ProcessVFK::getData(), jsonPath, values,
                                      LayoutExporter::Sheet{}, vfkPath)) {
        out << "FAIL  cannot write " << jsonPath << "\n";
        return 1;
    }

    // ---- read back
    QFile f(jsonPath);
    f.open(QIODevice::ReadOnly);
    QJsonParseError err;
    const QJsonObject root = QJsonDocument::fromJson(f.readAll(), &err).object();
    f.close();
    check(err.error == QJsonParseError::NoError, QStringLiteral("valid JSON"));

    const QJsonArray objects = root.value(QStringLiteral("objects")).toArray();
    check(root.value(QStringLiteral("version")).toInt() == 1, QStringLiteral("version = 1"));

    // výkaz výměr – jen jednoduchý případ (jedna dosavadní parcela, trvá v novém stavu),
    // pak má vlastní stránku 2
    // výkaz BPEJ (BDP nového stavu) jde na stránku 2 pod výkaz výměr
    const VymeryData vykaz = VfkTableBuilder::vykazVymer(ProcessVFK::getData());
    const BpejData bpej = VfkTableBuilder::vykazBpej(ProcessVFK::getData());
    // pravidla stránek: 1 = seznam souřadnic + grafické znázornění,
    // 2 = výkaz výměr + výkaz BPEJ + popisové pole; bez výkazů je popisové pole na stránce 1
    const bool page2 = vykaz.valid || bpej.valid;
    const QJsonArray pages = root.value(QStringLiteral("pages")).toArray();
    check(pages.size() == (page2 ? 2 : 1)
              && pages.first().toObject().value(QStringLiteral("format")).toString() == QLatin1String("A4")
              && pages.first().toObject().value(QStringLiteral("width")).toDouble() == 210.0,
          page2 ? QStringLiteral("two pages A4 portrait (page 2 = vykazy + popis_pole)")
                : QStringLiteral("one page A4 portrait"));
    bool rulesOk = true;
    for (const QJsonValue &v : objects) {
        const QString id = v.toObject().value(QStringLiteral("id")).toString();
        const bool onPage2 = page2 && (id == QLatin1String("vymery") || id == QLatin1String("bpej")
                                       || id == QLatin1String("popis_pole"));
        rulesOk &= v.toObject().value(QStringLiteral("page")).toInt(-1) == (onPage2 ? 1 : 0);
    }
    check(rulesOk, page2 ? QStringLiteral("seznam + drawing on page 1, vymery / bpej / popis_pole on page 2")
                         : QStringLiteral("every object on page 1"));
    const int expectedObjects = 3 + (vykaz.valid ? 1 : 0) + (bpej.valid ? 1 : 0);
    check(objects.size() == expectedObjects,
          QStringLiteral("%1 objects (popis_pole, seznam_souradnic, graficke_znazorneni%2%3)")
              .arg(expectedObjects)
              .arg(vykaz.valid ? QStringLiteral(", vymery") : QString())
              .arg(bpej.valid ? QStringLiteral(", bpej") : QString()));

    {
        const QJsonObject bo = objectById(objects, QStringLiteral("bpej"));
        if (!bpej.valid) {
            check(bo.isEmpty() && !bpej.warnings.isEmpty(),
                  QStringLiteral("no vykaz BPEJ: %1").arg(bpej.warnings.value(0)));
        } else {
            const QJsonArray rows = bo.value(QStringLiteral("rows")).toArray();
            const qsizetype n = qsizetype(bpej.records.size());
            check(bo.value(QStringLiteral("type")).toString() == QLatin1String("BpejBlock"),
                  QStringLiteral("bpej is BpejBlock"));
            check(rows.size() == (n + 1) / 2,
                  QStringLiteral("bpej %1 records in %2 rows (left half first)").arg(n).arg(rows.size()));
            const QJsonObject first = rows.first().toObject().value(QStringLiteral("values")).toObject();
            check(first.value(QStringLiteral("l_parcela_kn")).toString() == bpej.records.front().value(QStringLiteral("parcela_kn"))
                      && !first.value(QStringLiteral("l_kod")).toString().isEmpty()
                      && first.contains(QStringLiteral("r_kod")) == (n > 1),
                  QStringLiteral("bpej first row: %1 %2").arg(first.value(QStringLiteral("l_parcela_kn")).toString(),
                                                         first.value(QStringLiteral("l_kod")).toString()));
            check(bo.value(QStringLiteral("cells")).toArray().size() == qsizetype(Bpej{}.cells().size())
                      && bo.value(QStringLiteral("headerLines")).toArray().size() == qsizetype(Bpej{}.headerLines().size()),
                  QStringLiteral("bpej design (header lines, cells) exported"));
            const QJsonObject vo = objectById(objects, QStringLiteral("vymery"));
            if (!vo.isEmpty())
                check(bo.value(QStringLiteral("y")).toDouble()
                          >= vo.value(QStringLiteral("y")).toDouble() + vo.value(QStringLiteral("height")).toDouble(),
                      QStringLiteral("bpej below vymery"));
        }
    }

    {
        const QJsonObject vo = objectById(objects, QStringLiteral("vymery"));
        if (!vykaz.valid) {
            check(vo.isEmpty() && !vykaz.warnings.isEmpty(),
                  QStringLiteral("no vykaz vymer: %1").arg(vykaz.warnings.value(0)));
        } else {
            const QJsonArray rows = vo.value(QStringLiteral("rows")).toArray();
            const QJsonObject sums = vo.value(QStringLiteral("sums")).toObject();
            const QJsonObject last = rows.last().toObject();
            check(vo.value(QStringLiteral("type")).toString() == QLatin1String("VymeryBlock"),
                  QStringLiteral("vymery is VymeryBlock"));
            check(rows.size() == qsizetype(vykaz.rows.size()) && last.value(QStringLiteral("soucet")).toBool(),
                  QStringLiteral("vymery %1 rows, last = sum row").arg(rows.size()));
            check(rows.first().toObject().value(QStringLiteral("newGroup")).toBool()
                      && !rows.first().toObject().value(QStringLiteral("values")).toObject()
                              .value(QStringLiteral("dos_parcela")).toString().isEmpty(),
                  QStringLiteral("dosavadni parcela in the first row"));
            check(sums.value(QStringLiteral("rozdil")).toInt()
                      == sums.value(QStringLiteral("novy")).toInt() - sums.value(QStringLiteral("dosavadni")).toInt(),
                  QStringLiteral("rozdil = novy - dosavadni (%1 - %2)")
                      .arg(sums.value(QStringLiteral("novy")).toInt()).arg(sums.value(QStringLiteral("dosavadni")).toInt()));
            const bool odkaz = !last.value(QStringLiteral("values")).toObject().value(QStringLiteral("dos_odkaz")).toString().isEmpty();
            check(odkaz == (vykaz.rozdil != 0)
                      && vo.value(QStringLiteral("notes")).toArray().size() == (vykaz.rozdil != 0 ? 1 : 0),
                  QStringLiteral("*1) in the sum row and a note only when rozdil != 0 (%1)").arg(vykaz.rozdil));
            check(vo.value(QStringLiteral("headerLines")).toArray().size() == qsizetype(Vymery{}.headerLines.size())
                      && vo.value(QStringLiteral("cells")).toArray().size() == qsizetype(Vymery{}.cells.size()),
                  QStringLiteral("vymery design (header lines, cells) exported"));
        }
    }

    const QJsonObject pp = objectById(objects, QStringLiteral("popis_pole"));
    check(pp.value(QStringLiteral("type")).toString() == QLatin1String("FixedBlock"), QStringLiteral("popis_pole is FixedBlock"));
    check(pp.value(QStringLiteral("locked")).toBool(), QStringLiteral("popis_pole locked"));
    check(pp.value(QStringLiteral("lines")).toArray().size() == 17, QStringLiteral("popis_pole 17 lines"));
    check(pp.value(QStringLiteral("texts")).toArray().size() == 22, QStringLiteral("popis_pole 22 texts"));
    check(pp.value(QStringLiteral("fields")).toArray().size() == 15, QStringLiteral("popis_pole 15 fields"));
    check(pp.value(QStringLiteral("y")).toDouble() + pp.value(QStringLiteral("height")).toDouble() <= 297.0,
          QStringLiteral("popis_pole fits on the sheet"));

    QString ucel;
    for (const QJsonValue &v : pp.value(QStringLiteral("fields")).toArray())
        if (v.toObject().value(QStringLiteral("key")).toString() == QLatin1String("ucel"))
            ucel = v.toObject().value(QStringLiteral("value")).toString();
    check(ucel == QStringLiteral("rozdělení pozemku"), QStringLiteral("user value of field 'ucel'"));

    const SeznamSouradnicData table = VfkTableBuilder::seznamSouradnic(ProcessVFK::getData());
    const QJsonObject ss = objectById(objects, QStringLiteral("seznam_souradnic"));
    check(ss.value(QStringLiteral("type")).toString() == QLatin1String("TableBlock"), QStringLiteral("seznam_souradnic is TableBlock"));
    check(ss.value(QStringLiteral("rows")).toArray().size() == qsizetype(table.rows.size()),
          QStringLiteral("seznam_souradnic %1 rows").arg(table.rows.size()));
    check(ss.value(QStringLiteral("variant")).toString() == (table.mereni ? "mereni" : "zakladni"),
          QStringLiteral("variant '%1'").arg(ss.value(QStringLiteral("variant")).toString()));
    check(ss.contains(QStringLiteral("note")) == table.mereni, QStringLiteral("note only in the 'mereni' variant"));

    // ---- grafické znázornění
    const DrawingData drawing = VfkDrawingBuilder::build(ProcessVFK::getData());
    const QJsonObject gz = objectById(objects, QStringLiteral("graficke_znazorneni"));
    check(gz.value(QStringLiteral("type")).toString() == QLatin1String("Drawing"), QStringLiteral("graficke_znazorneni is Drawing"));
    check(drawing.warnings.isEmpty(), QStringLiteral("drawing without warnings"));
    check(gz.value(QStringLiteral("lines")).toArray().size() == qsizetype(drawing.lines.size()) && !drawing.lines.empty(),
          QStringLiteral("drawing %1 lines").arg(drawing.lines.size()));
    int newLines = 0, labelled = 0;
    bool lengthsOk = true;
    for (const QJsonValue &v : gz.value(QStringLiteral("lines")).toArray()) {
        const QJsonObject l = v.toObject();
        const bool isNew = l.value(QStringLiteral("state")).toString() == QLatin1String("new");
        newLines += isNew;
        const qsizetype segments = l.value(QStringLiteral("pts")).toArray().size() - 1;
        if (isNew && l.value(QStringLiteral("lengths")).toArray().size() != segments)
            lengthsOk = false;
    }
    check(newLines > 0, QStringLiteral("drawing has %1 new (red) lines").arg(newLines));

    // věcné břemeno: čára ZVB nese značku 2.28 (čára 0.051) a uzavřený obvod se šrafuje
    {
        int zvb = 0, zvbOk = 0;
        for (const QJsonValue &v : gz.value(QStringLiteral("lines")).toArray()) {
            const QJsonObject l = v.toObject();
            if (l.value(QStringLiteral("src")).toString() != QLatin1String("ZVB"))
                continue;
            ++zvb;
            if (l.value(QStringLiteral("sign")).toString() == QLatin1String("2.28"))
                ++zvbOk;
        }
        if (zvb > 0)
            check(zvbOk == zvb && gz.value(QStringLiteral("style")).toObject().contains(QStringLiteral("zvb")),
                  QStringLiteral("%1 easement line(s) drawn as boundary 2.28 with hatch style").arg(zvb));
    }
    check(lengthsOk, QStringLiteral("every segment of a new line has a length"));
    for (const QJsonValue &v : gz.value(QStringLiteral("points")).toArray())
        labelled += v.toObject().value(QStringLiteral("label")).toBool();
    check(labelled == qsizetype(table.rows.size()),
          QStringLiteral("every point of seznam souradnic is labelled in the drawing (%1)").arg(labelled));
    {
        const double gx = gz.value(QStringLiteral("x")).toDouble(), gy = gz.value(QStringLiteral("y")).toDouble();
        const double gw = gz.value(QStringLiteral("width")).toDouble(), gh = gz.value(QStringLiteral("height")).toDouble();
        const bool samePage = gz.value(QStringLiteral("page")).toInt() == pp.value(QStringLiteral("page")).toInt();
        const double bottom = samePage ? pp.value(QStringLiteral("y")).toDouble() : 297.0 - 15.0;
        check(gx >= 0 && gy >= 0 && gx + gw <= 210.0 && gy + gh <= bottom,
              QStringLiteral("drawing on the sheet%2 (scale 1:%1)")
                  .arg(gz.value(QStringLiteral("view")).toObject().value(QStringLiteral("scale")).toInt())
                  .arg(samePage ? QStringLiteral(", above popis_pole") : QString()));
    }

    // ---- parcelní čísla jen z výkazu výměr, červeně jen parcely jen v novém stavu
    {
        const auto vykaz = VfkDrawingBuilder::vykazParcely(ProcessVFK::getData());
        bool onlyVykaz = true, colorsOk = true;
        for (const DrawText &t : drawing.texts) {
            if (!t.parId || vykaz.isEmpty())
                continue;                                   // texty DPM / prázdný výkaz se nekontroluje
            if (!vykaz.contains(t.parId))
                onlyVykaz = false;
            else if ((t.state == DrawState::New) != vykaz.value(t.parId).jenNovy())
                colorsOk = false;
        }
        check(onlyVykaz, QStringLiteral("only parcels of vykaz vymer are labelled (%1 hidden)")
                             .arg(drawing.hiddenTexts.size()));
        check(colorsOk, QStringLiteral("red parcel numbers = parcels only in the new state"));

        // každé vynechané číslo je v mistake.txt právě jednou
        const QStringList mistakes = VfkDrawingBuilder::mistakes(ProcessVFK::getData());
        bool allListed = true;
        for (const QString &cislo : drawing.hiddenTexts)
            allListed &= mistakes.count(cislo + QStringLiteral(
                " je v kresbě .vfk, ale není ve výkazu dosavadního a nového stavu KN")) == 1;
        check(allListed, QStringLiteral("mistake.txt lists every hidden parcel number once (%1)")
                             .arg(mistakes.size()));
        if (vykaz.isEmpty())
            check(drawing.hiddenTexts.isEmpty() && mistakes.isEmpty(),
                  QStringLiteral("empty vykaz: nothing hidden, no mistake.txt"));
        for (const QString &m : mistakes)
            out << "        " << m << "\n";

        // značka druhu pozemku nad číslem každé parcely nového stavu, která značku má
        const MapoveZnacky mz;
        int expected = 0, found = 0;
        for (const VfkPar &p : ProcessVFK::getData().vymera.par) {
            if (p.priznak_kontextu != 3 || !mz.druhZnacka.count(p.druh_poz))
                continue;
            bool hasText = false;
            for (const DrawText &t : drawing.texts)
                hasText |= t.parId == p.id && t.state != DrawState::Cancelled;
            if (!hasText)
                continue;
            ++expected;
            for (const DrawSymbol &s : drawing.symbols)
                if (s.source == QLatin1String("PAR") && s.textIndex >= 0
                    && drawing.texts[s.textIndex].parId == p.id
                    && s.sign == mz.druhZnacka.at(p.druh_poz))
                    ++found;
        }
        check(found == expected, QStringLiteral("land type sign above %1 parcel number(s)").arg(expected));
    }

    // ---- re-export keeps a moved (unlocked) object and resets a locked one
    QJsonObject moved = root;
    QJsonArray movedObjects;
    for (const QJsonValue &v : objects) {
        QJsonObject o = v.toObject();
        o[QStringLiteral("x")] = 42.0;
        o[QStringLiteral("y")] = 24.0;
        movedObjects.append(o);
    }
    moved[QStringLiteral("objects")] = movedObjects;
    const QJsonObject again = LayoutExporter::build(ProcessVFK::getData(), values, moved);
    const QJsonObject ss2 = objectById(again.value(QStringLiteral("objects")).toArray(), QStringLiteral("seznam_souradnic"));
    const QJsonObject pp2 = objectById(again.value(QStringLiteral("objects")).toArray(), QStringLiteral("popis_pole"));
    check(ss2.value(QStringLiteral("x")).toDouble() == 42.0 && ss2.value(QStringLiteral("y")).toDouble() == 24.0,
          QStringLiteral("re-export keeps position of seznam_souradnic"));
    check(pp2.value(QStringLiteral("x")).toDouble() == pp.value(QStringLiteral("x")).toDouble(),
          QStringLiteral("re-export ignores position of locked popis_pole"));

    // ---- více stránek: A3 na šířku + A4, seznam na druhé stránce
    {
        QJsonObject multi = moved;
        multi[QStringLiteral("pages")] = QJsonArray{
            QJsonObject{{"format", "A3"}, {"orientation", "landscape"}},
            QJsonObject{{"format", "A4"}, {"orientation", "portrait"}},
        };
        QJsonArray objs;
        for (const QJsonValue &v : movedObjects) {
            QJsonObject o = v.toObject();
            if (o.value(QStringLiteral("id")).toString() == QLatin1String("seznam_souradnic"))
                o[QStringLiteral("page")] = 1;
            if (o.value(QStringLiteral("id")).toString() == QLatin1String("popis_pole"))
                o[QStringLiteral("page")] = 0;          // zamčený – export ho dá na stránku podle pravidel
            objs.append(o);
        }
        multi[QStringLiteral("objects")] = objs;
        const QJsonObject m = LayoutExporter::build(ProcessVFK::getData(), values, multi);
        const QJsonArray mp = m.value(QStringLiteral("pages")).toArray();
        const QJsonArray mo = m.value(QStringLiteral("objects")).toArray();
        check(mp.size() == 2
                  && mp.at(0).toObject().value(QStringLiteral("width")).toDouble() == 420.0
                  && mp.at(0).toObject().value(QStringLiteral("height")).toDouble() == 297.0
                  && mp.at(1).toObject().value(QStringLiteral("format")).toString() == QLatin1String("A4"),
              QStringLiteral("re-export keeps pages (A3 landscape, A4)"));
        check(objectById(mo, QStringLiteral("seznam_souradnic")).value(QStringLiteral("page")).toInt() == 1,
              QStringLiteral("re-export keeps seznam_souradnic on page 2"));
        // popisové pole: s výkazy na stránce 2 (A4), bez nich na stránce 1 (A3 na šířku)
        const QJsonObject ppm = objectById(mo, QStringLiteral("popis_pole"));
        const int ppPage = page2 ? 1 : 0;
        const double pw = page2 ? 210.0 : 420.0, ph = page2 ? 297.0 : 297.0;
        check(ppm.value(QStringLiteral("page")).toInt() == ppPage
                  && std::abs(ppm.value(QStringLiteral("x")).toDouble() + ppm.value(QStringLiteral("width")).toDouble() - (pw - 15.0)) < 0.01
                  && std::abs(ppm.value(QStringLiteral("y")).toDouble() + ppm.value(QStringLiteral("height")).toDouble() - (ph - 15.0)) < 0.01,
              QStringLiteral("locked popis_pole in the bottom right corner of page %1 (%2)")
                  .arg(ppPage + 1).arg(page2 ? QStringLiteral("A4") : QStringLiteral("A3 landscape")));

        // starý layout s "sheet" a stránka objektu mimo rozsah
        QJsonObject old = moved;
        old.remove(QStringLiteral("pages"));
        old[QStringLiteral("sheet")] = QJsonObject{{"format", "A4"}, {"width", 210.0}, {"height", 297.0}};
        QJsonArray objs2;
        for (const QJsonValue &v : movedObjects) {
            QJsonObject o = v.toObject();
            o[QStringLiteral("page")] = 5;
            objs2.append(o);
        }
        old[QStringLiteral("objects")] = objs2;
        const QJsonObject o2 = LayoutExporter::build(ProcessVFK::getData(), values, old);
        check(o2.value(QStringLiteral("pages")).toArray().size() == (page2 ? 2 : 1)
                  && objectById(o2.value(QStringLiteral("objects")).toArray(), QStringLiteral("seznam_souradnic"))
                             .value(QStringLiteral("page")).toInt() == (page2 ? 1 : 0),
              QStringLiteral("old 'sheet' layout -> page for popis_pole added, page index clamped"));
    }

    // ---- kolize: na A5 se výkazy a popisové pole nevejdou na jednu stránku →
    //      největší (popisové pole) dostane vlastní stránku
    {
        const QJsonObject a5{{"pages", QJsonArray{QJsonObject{{"format", "A5"}, {"orientation", "portrait"}},
                                                    QJsonObject{{"format", "A5"}, {"orientation", "portrait"}},
                                                    QJsonObject{{"format", "A5"}, {"orientation", "portrait"}}}}};
        const QJsonObject c = LayoutExporter::build(ProcessVFK::getData(), values, a5);
        const QJsonArray co = c.value(QStringLiteral("objects")).toArray();
        auto pageOf = [&](const char *id) {
            return objectById(co, QLatin1String(id)).value(QStringLiteral("page")).toInt(-1);
        };
        // každá stránka: objekty pod sebou se nepřekrývají a nepřesahují list
        bool noOverlap = true;
        const QJsonArray cp = c.value(QStringLiteral("pages")).toArray();
        for (qsizetype i = 0; i < co.size(); ++i)
            for (qsizetype j = i + 1; j < co.size(); ++j) {
                const QJsonObject a = co.at(i).toObject(), b = co.at(j).toObject();
                if (a.value(QStringLiteral("page")).toInt() != b.value(QStringLiteral("page")).toInt())
                    continue;
                const double ay = a.value(QStringLiteral("y")).toDouble(), ah = a.value(QStringLiteral("height")).toDouble();
                const double by = b.value(QStringLiteral("y")).toDouble(), bh = b.value(QStringLiteral("height")).toDouble();
                if (ay < by + bh - 0.01 && by < ay + ah - 0.01)
                    noOverlap = false;
            }
        out << "  A5: " << cp.size() << " pages, popis_pole p" << pageOf("popis_pole") + 1
            << ", seznam p" << pageOf("seznam_souradnic") + 1 << ", drawing p" << pageOf("graficke_znazorneni") + 1 << "\n";
        check(noOverlap, QStringLiteral("A5: objects on one page do not overlap"));
        // 03286: výměry 55,5 + BPEJ 25 + popisové pole 85,7 mm (+ mezery) > 180 mm výšky A5
        if (vykaz.valid && bpej.valid)
            check(pageOf("popis_pole") > pageOf("bpej") && pageOf("popis_pole") > pageOf("vymery")
                      && pageOf("popis_pole") == int(cp.size()) - 1,
                  QStringLiteral("A5: popis_pole (biggest) moved to its own last page"));
    }

    // ---- úpravy z editoru: vyplněné pole a posunutý popisek se při novém exportu zachovají
    {
        QJsonObject edited = root;
        QJsonArray objs;
        for (const QJsonValue &v : objects) {
            QJsonObject o = v.toObject();
            const QString id = o.value(QStringLiteral("id")).toString();
            if (id == QLatin1String("popis_pole")) {
                QJsonArray fields = o.value(QStringLiteral("fields")).toArray();
                for (qsizetype k = 0; k < fields.size(); ++k) {
                    QJsonObject f = fields.at(k).toObject();
                    const QString key = f.value(QStringLiteral("key")).toString();
                    if (key == QLatin1String("obec") || key == QLatin1String("vyhotovitel")) {
                        f[QStringLiteral("value")] = key == QLatin1String("obec") ? QStringLiteral("Praha")
                                                                                  : QStringLiteral("Ing. Jan Novák");
                        f[QStringLiteral("edited")] = true;
                    }
                    if (key == QLatin1String("okres"))
                        f[QStringLiteral("value")] = QStringLiteral("not edited");   // bez "edited" → zahodí se
                    fields[k] = f;
                }
                o[QStringLiteral("fields")] = fields;
            }
            if (id == QLatin1String("graficke_znazorneni")) {
                o[QStringLiteral("labelOffsets")] = QJsonObject{{"pt:1", QJsonArray{2.5, -1.0}}};
                QJsonObject view = o.value(QStringLiteral("view")).toObject();
                view[QStringLiteral("scale")] = 500;
                view[QStringLiteral("offsetX")] = 12.5;
                o[QStringLiteral("view")] = view;
                o[QStringLiteral("width")] = 150.0;
                o[QStringLiteral("height")] = 120.0;
                o[QStringLiteral("viewEdited")] = true;
            }
            objs.append(o);
        }
        edited[QStringLiteral("objects")] = objs;
        const QJsonArray eo = LayoutExporter::build(ProcessVFK::getData(), values, edited)
                                  .value(QStringLiteral("objects")).toArray();
        QHash<QString, QString> fv;
        for (const QJsonValue &f : objectById(eo, QStringLiteral("popis_pole")).value(QStringLiteral("fields")).toArray())
            fv.insert(f.toObject().value(QStringLiteral("key")).toString(), f.toObject().value(QStringLiteral("value")).toString());
        check(fv.value(QStringLiteral("obec")) == QStringLiteral("Praha"), QStringLiteral("re-export keeps a field filled in the editor"));
        check(fv.value(QStringLiteral("vyhotovitel")) == QStringLiteral("Ing. Jan Novák"),
              QStringLiteral("edited field wins over the VFK value"));
        check(fv.value(QStringLiteral("okres")).isEmpty(), QStringLiteral("field without 'edited' comes from VFK again"));
        const QJsonArray off = objectById(eo, QStringLiteral("graficke_znazorneni"))
                                   .value(QStringLiteral("labelOffsets")).toObject().value(QStringLiteral("pt:1")).toArray();
        check(off.size() == 2 && off.at(0).toDouble() == 2.5 && off.at(1).toDouble() == -1.0,
              QStringLiteral("re-export keeps moved labels of the drawing"));
        const QJsonObject gze = objectById(eo, QStringLiteral("graficke_znazorneni"));
        const QJsonObject ve = gze.value(QStringLiteral("view")).toObject();
        check(ve.value(QStringLiteral("scale")).toInt() == 500 && ve.value(QStringLiteral("offsetX")).toDouble() == 12.5
                  && gze.value(QStringLiteral("width")).toDouble() == 150.0 && gze.value(QStringLiteral("height")).toDouble() == 120.0
                  && ve.contains(QStringLiteral("extent")) && ve.value(QStringLiteral("scales")).toArray().size() > 0,
              QStringLiteral("re-export keeps the scale and window of the drawing"));
    }

    out << (failures == 0 ? "\nAll checks passed.\n" : QStringLiteral("\n%1 check(s) failed.\n").arg(failures));
    out << "Open " << jsonPath << " in editor/layout2pdf.html to create the PDF.\n";
    return failures == 0 ? 0 : 1;
}
