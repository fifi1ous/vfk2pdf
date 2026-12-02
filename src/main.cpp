#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QString>
#include <QTextStream>
#include <cstdio>

#include "layoutexporter.h"
#include "vfkdrawingbuilder.h"
#include "processvfk.h"
#include "vfk_maps.h"

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace {

QString kontext(short p)
{
    switch (p) {
    case 1: return QStringLiteral("rušeno");
    case 2: return QStringLiteral("beze změny");
    case 3: return QStringLiteral("nový");
    default: return QString();
    }
}

QString stav(short s)
{
    switch (s) {
    case -1: return QStringLiteral("minulost");
    case 0:  return QStringLiteral("přítomnost");
    case 1:  return QStringLiteral("budoucnost");
    case 2:  return QStringLiteral("pořizován");
    case 3:  return QStringLiteral("zrušeno");
    default: return QString::number(s);
    }
}

void title(QTextStream &out, const QString &t)
{
    out << "\n=== " << t << " " << QString(qMax(0, 60 - int(t.size())), QLatin1Char('=')) << "\n";
}

// počty všech bloků (typovaných i netypovaných), které patří do skupiny
void blockCounts(QTextStream &out, VfkGroup group)
{
    for (const auto &[code, block] : ProcessVFK::getData().raw)
        if (vfkGroupsOf(code).contains(group))
            out << "  " << qSetFieldWidth(8) << Qt::left << code << qSetFieldWidth(0)
                << block.rows.size() << " řádků\n";
}

// textový přehled načteného VFK (skupiny 1–5 + ostatní bloky)
void printReport(QTextStream &out)
{
    // ---------------------------------------------------------------- 5.
    const VfkAuthorChange &a = ProcessVFK::getAuthorChange();
    title(out, QStringLiteral("5. Autor a údaje o změně"));
    out << "  Vytvořeno:   " << a.header.vytvoreno << "\n"
        << "  Vytvořil:    " << a.header.jmeno << "\n"
        << "  Původ dat:   " << a.header.puvod << "\n"
        << "  Kódování:    " << a.header.codepage << "\n";
    if (!a.header.verze.isEmpty()) out << "  Verze VF:    " << a.header.verze << "\n";
    if (!a.header.pm.isEmpty())    out << "  Řízení PM:   " << a.header.pm << "\n";
    for (const VfkZpmz &z : a.zpmz)
        out << "  ZPMZ:        k.ú. " << z.ku << ", č. " << z.cislo_zpmz
            << " (stav " << z.stav_zpmz << ", souř. systém " << z.typsos_kod << ")\n";
    for (const VfkNz &nz : a.nz)
        out << "  Návrh změny: " << nz.nz_type << " " << nz.cislo_planu
            << ", vyhotovil: " << nz.vyhotovil << "\n";
    blockCounts(out, VfkGroup::AuthorChange);

    // ---------------------------------------------------------------- 1.
    const VfkGraphics &g = ProcessVFK::getGraphics();
    title(out, QStringLiteral("1. Grafické znázornění"));
    blockCounts(out, VfkGroup::Graphics);
    for (const VfkOp &op : g.op)
        if (!op.text.isEmpty())
            out << "  popis " << op.opar_type << " '" << op.text << "' Y=" << QString::number(op.y, 'f', 2)
                << " X=" << QString::number(op.x, 'f', 2) << "  [" << kontext(op.priznak_kontextu) << "]\n";

    // ---------------------------------------------------------------- 2.
    const VfkVymera &v = ProcessVFK::getVymera();
    QHash<long long, QString> parNames;
    title(out, QStringLiteral("2. Údaje o výměrách"));
    for (const VfkPar &p : v.par) {
        parNames.insert(p.id, p.parcelniCislo());
        out << "  parc. " << qSetFieldWidth(10) << Qt::left << p.parcelniCislo() << qSetFieldWidth(0)
            << " k.ú. " << p.kat_uz_kod
            << "  výměra " << qSetFieldWidth(7) << Qt::right << p.vymera << qSetFieldWidth(0) << Qt::left
            << " m2  druh poz. " << p.druh_poz
            << "  způsob určení " << p.zp_ur_vym
            << "  [" << kontext(p.priznak_kontextu) << "]\n";
    }
    for (const VfkBud &b : v.bud)
        out << "  budova id " << b.id << " typ " << b.typbud_kod << " č.p./č.e. " << b.cislo_domovni
            << "  [" << kontext(b.priznak_kontextu) << "]\n";

    // ---------------------------------------------------------------- 3.
    const VfkBpej &bp = ProcessVFK::getBpej();
    title(out, QStringLiteral("3. Údaje o BPEJ"));
    for (const VfkBdp &d : bp.bdp)
        out << "  parc. " << qSetFieldWidth(10) << Qt::left << parNames.value(d.par_id, QString::number(d.par_id))
            << qSetFieldWidth(0) << " BPEJ " << d.bpej_kod
            << "  výměra " << qSetFieldWidth(7) << Qt::right << d.vymera << qSetFieldWidth(0) << Qt::left
            << " m2  [" << kontext(d.priznak_kontextu) << "]\n";
    out << "  hranice BPEJ: " << bp.hbpej.size() << ", označení BPEJ: " << bp.obpej.size() << "\n";

    // ---------------------------------------------------------------- 4.
    // měřená poloha (SPOL) vedle obrazu v mapě (SOBR) pro každý bod
    const VfkNewCoordinates &c = ProcessVFK::getNewCoordinates();
    title(out, QStringLiteral("4. Nové souřadnice"));
    blockCounts(out, VfkGroup::NewCoordinates);
    out << "  " << qSetFieldWidth(12) << Qt::left << "číslo bodu" << qSetFieldWidth(0)
        << "  poloha (SPOL)                 obraz v mapě (SOBR)           rozdíl\n";
    auto yx = [](double y, double x, short kk) {
        return QStringLiteral("%1 %2 %3").arg(y, 10, 'f', 2).arg(x, 11, 'f', 2).arg(kk, 3);
    };
    QList<long long> printed;
    for (const VfkSPol &p : c.spol) {
        const VfkSObr *o = c.mapPointOf(p);
        out << "  " << qSetFieldWidth(12) << Qt::left << p.cb_uplne << qSetFieldWidth(0)
            << "  " << yx(p.y, p.x, p.kk) << "    "
            << (o ? yx(o->y, o->x, o->kk) : QString(28, QLatin1Char(' ')));
        if (o) {
            printed << o->id;
            const double dy = p.y - o->y, dx = p.x - o->x;
            out << (qFuzzyIsNull(dy) && qFuzzyIsNull(dx)
                        ? QStringLiteral("   shodné")
                        : QStringLiteral("   dY %1 dX %2").arg(dy, 0, 'f', 2).arg(dx, 0, 'f', 2));
        }
        out << "  " << stav(p.stav_dat) << "\n";
    }
    for (const VfkSObr &o : c.sobr)   // body mapy bez měřené polohy
        if (!printed.contains(o.id))
            out << "  " << qSetFieldWidth(12) << Qt::left << o.cb_uplne << qSetFieldWidth(0)
                << "  " << QString(28, QLatin1Char(' ')) << "    " << yx(o.y, o.x, o.kk)
                << "  " << stav(o.stav_dat) << "\n";

    // ---------------------------------------------------------------- ostatní
    bool anyOther = false;
    for (const auto &[code, block] : ProcessVFK::getData().raw)
        anyOther |= vfkGroupOf(code) == VfkGroup::Other;
    if (anyOther) {
        title(out, QStringLiteral("Ostatní bloky"));
        blockCounts(out, VfkGroup::Other);
    }
}

// Vybere vstupní VFK:
//   prázdné            -> výchozí VFK (CMake proměnná VFK_INPUT)
//   existující soubor  -> ten soubor
//   jinak              -> hledá se v data/ soubor *.vfk, jehož název obsahuje zadaný text
//                         (např. "03297" -> data/698032_ZPMZ_03297_vfk.vfk)
QString resolveInput(const QString &arg, QTextStream &err)
{
    if (arg.isEmpty())
        return QStringLiteral(VFK_DEFAULT_INPUT);

    const QFileInfo fi(arg);
    if (fi.isFile())
        return fi.absoluteFilePath();

    const QDir dataDir(QStringLiteral(VFK_DATA_DIR));
    QStringList hits;
    for (const QFileInfo &f : dataDir.entryInfoList({QStringLiteral("*.vfk")}, QDir::Files, QDir::Name))
        if (f.fileName().contains(arg, Qt::CaseInsensitive))
            hits << f.absoluteFilePath();

    if (hits.size() == 1)
        return hits.first();
    if (hits.isEmpty())
        err << "Soubor '" << arg << "' neexistuje a v " << dataDir.absolutePath()
            << " není žádné VFK s tímto názvem.\n";
    else {
        err << "'" << arg << "' odpovídá více souborům v " << dataDir.absolutePath() << ":\n";
        for (const QString &h : hits)
            err << "  " << QFileInfo(h).fileName() << "\n";
    }
    return QString();
}

void listData(QTextStream &out)
{
    const QDir dataDir(QStringLiteral(VFK_DATA_DIR));
    const QString def = QFileInfo(QStringLiteral(VFK_DEFAULT_INPUT)).absoluteFilePath();
    out << "VFK v " << dataDir.absolutePath() << ":\n";
    for (const QFileInfo &f : dataDir.entryInfoList({QStringLiteral("*.vfk")}, QDir::Files, QDir::Name))
        out << (f.absoluteFilePath() == def ? "  * " : "    ") << f.fileName() << "\n";
    out << "(* = výchozí, nastavuje se CMake proměnnou VFK_INPUT)\n";
}

} // namespace

int main(int argc, char *argv[])
{
#ifdef Q_OS_WIN
    SetConsoleOutputCP(CP_UTF8);
#endif
    QCoreApplication app(argc, argv);
    QTextStream out(stdout);
    out.setEncoding(QStringConverter::Utf8);
    QTextStream err(stderr);
    err.setEncoding(QStringConverter::Utf8);

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral(
        "Načte VFK, vypíše přehled a VŽDY vytvoří <název>.json (všechna data VFK)\n"
        "a <název>_layout.json (vstup pro editor/layout2pdf.html)."));
    parser.addHelpOption();
    parser.addPositionalArgument(QStringLiteral("vfk"),
        QStringLiteral("Vstupní VFK: cesta, nebo část názvu souboru v data/ (např. 03297). "
                       "Bez zadání se použije VFK_INPUT z CMake."), QStringLiteral("[vfk]"));
    parser.addPositionalArgument(QStringLiteral("json"),
        QStringLiteral("(volitelně) cesta k výstupnímu JSON, přebije výchozí."), QStringLiteral("[json]"));
    parser.addPositionalArgument(QStringLiteral("layout"),
        QStringLiteral("(volitelně) cesta k výstupnímu layout JSON, přebije výchozí."), QStringLiteral("[layout]"));
    const QCommandLineOption outDirOpt({QStringLiteral("o"), QStringLiteral("out-dir")},
        QStringLiteral("Složka pro výstupy (výchozí: %1).").arg(QStringLiteral(VFK_OUTPUT_DIR)),
        QStringLiteral("dir"), QStringLiteral(VFK_OUTPUT_DIR));
    const QCommandLineOption quietOpt({QStringLiteral("q"), QStringLiteral("quiet")},
        QStringLiteral("Nevypisovat přehled, jen vytvořit JSONy."));
    const QCommandLineOption listOpt({QStringLiteral("l"), QStringLiteral("list")},
        QStringLiteral("Vypsat dostupná VFK v data/ a skončit."));
    parser.addOptions({outDirOpt, quietOpt, listOpt});
    parser.process(app);

    if (parser.isSet(listOpt)) {
        listData(out);
        return 0;
    }

    const QStringList pos = parser.positionalArguments();
    const QString path = resolveInput(pos.value(0), err);
    if (path.isEmpty())
        return 1;
    if (!ProcessVFK::loadVFK(path))
        return 1;

    // výstupy: <out-dir>/<název VFK>.json a <out-dir>/<název VFK>_layout.json
    const QString base = QFileInfo(path).completeBaseName();
    const QDir outDir(parser.value(outDirOpt));
    if (!QDir().mkpath(outDir.absolutePath())) {
        err << "Nelze vytvořit složku " << outDir.absolutePath() << "\n";
        return 1;
    }
    const QString jsonPath = pos.size() > 1 ? pos.at(1) : outDir.filePath(base + QStringLiteral(".json"));
    const QString layoutPath = pos.size() > 2 ? pos.at(2) : outDir.filePath(base + QStringLiteral("_layout.json"));

    out << "VFK: " << path << "\n";
    if (!parser.isSet(quietOpt))
        printReport(out);

    // ---------------------------------------------------------------- export
    if (!ProcessVFK::exportJson(jsonPath))
        return 1;
    out << "\nExport: " << QFileInfo(jsonPath).absoluteFilePath() << "\n";

    if (!LayoutExporter::exportLayout(ProcessVFK::getData(), layoutPath, {}, LayoutExporter::Sheet{}, path))
        return 1;
    out << "Layout: " << QFileInfo(layoutPath).absoluteFilePath() << "\n";

    // nesrovnalosti kresby a výkazu → mistake.txt vedle layout.json
    // (bez nesrovnalostí nebo s prázdným výkazem se nic nezapisuje a starý
    // mistake.txt se smaže, aby nemátl)
    const QString mistakePath = QFileInfo(layoutPath).absoluteDir().filePath(QStringLiteral("mistakes.txt"));
    const QStringList mistakes = VfkDrawingBuilder::mistakes(ProcessVFK::getData());
    if (mistakes.isEmpty()) {
        QFile::remove(mistakePath);
        out << "Chyby:  žádné\n";
    } else {
        QFile f(mistakePath);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
            err << "Nelze zapsat " << mistakePath << "\n";
            return 1;
        }
        f.write((mistakes.join(QLatin1Char('\n')) + QLatin1Char('\n')).toUtf8());
        out << "Chyby:  " << QFileInfo(mistakePath).absoluteFilePath()
            << " (" << mistakes.size() << ")\n";
    }
    return 0;
}
