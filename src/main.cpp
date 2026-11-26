#include <QHash>
#include <QString>
#include <QTextStream>
#include <cstdio>

#include "layoutexporter.h"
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

// counts of every block (typed or not) that belongs to the group
void blockCounts(QTextStream &out, VfkGroup group)
{
    for (const auto &[code, block] : ProcessVFK::getData().raw)
        if (vfkGroupsOf(code).contains(group))
            out << "  " << qSetFieldWidth(8) << Qt::left << code << qSetFieldWidth(0)
                << block.rows.size() << " řádků\n";
}

} // namespace

int main(int argc, char *argv[])
{
#ifdef Q_OS_WIN
    SetConsoleOutputCP(CP_UTF8);
#endif
    QTextStream out(stdout);
    out.setEncoding(QStringConverter::Utf8);

    // Usage: load_vfk [input.vfk] [output.json] [layout.json]   (input defaults to the sample in data/)
    //   output.json – all VFK data, layout.json – input of editor/layout2pdf.html
    const QString path = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QStringLiteral(VFK_SAMPLE_PATH);
    if (!ProcessVFK::loadVFK(path))
        return 1;

    out << "VFK: " << path << "\n";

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
    // measured position (SPOL) next to the image in the map (SOBR) of every point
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
    for (const VfkSObr &o : c.sobr)   // map points without a measured position
        if (!printed.contains(o.id))
            out << "  " << qSetFieldWidth(12) << Qt::left << o.cb_uplne << qSetFieldWidth(0)
                << "  " << QString(28, QLatin1Char(' ')) << "    " << yx(o.y, o.x, o.kk)
                << "  " << stav(o.stav_dat) << "\n";

    // ---------------------------------------------------------------- other
    bool anyOther = false;
    for (const auto &[code, block] : ProcessVFK::getData().raw)
        anyOther |= vfkGroupOf(code) == VfkGroup::Other;
    if (anyOther) {
        title(out, QStringLiteral("Ostatní bloky"));
        blockCounts(out, VfkGroup::Other);
    }

    // ---------------------------------------------------------------- export
    if (argc > 2) {
        const QString jsonPath = QString::fromLocal8Bit(argv[2]);
        if (!ProcessVFK::exportJson(jsonPath))
            return 1;
        out << "\nExport: " << jsonPath << "\n";
    }
    if (argc > 3) {
        const QString layoutPath = QString::fromLocal8Bit(argv[3]);
        if (!LayoutExporter::exportLayout(ProcessVFK::getData(), layoutPath, {}, LayoutExporter::Sheet{}, path))
            return 1;
        out << "Layout: " << layoutPath << "\n";
    }
    return 0;
}
