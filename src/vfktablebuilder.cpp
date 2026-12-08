#include "vfktablebuilder.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "DesignConfig/vymery.h"

VfkTableBuilder::VfkTableBuilder() {}

namespace {

QString pointKey(int ku, int zpmz, int tl, long long cb)
{
    return QStringLiteral("%1/%2/%3/%4").arg(ku).arg(zpmz).arg(tl).arg(cb);
}

QString formatCoord(double v, QChar sep)
{
    QString s = QString::number(v, 'f', 2);
    if (sep != QLatin1Char('.'))
        s.replace(QLatin1Char('.'), sep);
    return s;
}

bool differs(double a, double b)
{
    return std::llround(a * 100.0) != std::llround(b * 100.0);   // porovnání na cm
}

// jeden bod seznamu před převodem na text
struct Point
{
    int ku = 0, zpmz = 0;
    long long cb = 0;
    double y = 0.0, x = 0.0;     // pro zápis do KN
    short kk = 0;
    bool   mereni = false;
    double yMer = 0.0, xMer = 0.0;
};

// výměra v m² → ha | stovky m² | jednotky m² (568 → "", "5", "68"; 12345 → "1", "23", "45";
// 10005 → "1", "00", "05"); nižší skupiny se doplní nulami, jen když je vyplněná vyšší
void putArea(QMap<QString, QString> &row, const QString &prefix, long long m2)
{
    const long long ha = m2 / 10000, h = (m2 / 100) % 100, u = m2 % 100;
    const auto two = [](long long n) { return QStringLiteral("%1").arg(n, 2, 10, QLatin1Char('0')); };
    row[prefix + QStringLiteral("_ha")]  = ha > 0 ? QString::number(ha) : QString();
    row[prefix + QStringLiteral("_m2h")] = ha > 0 ? two(h) : (h > 0 ? QString::number(h) : QString());
    row[prefix + QStringLiteral("_m2")]  = (ha > 0 || h > 0) ? two(u) : QString::number(u);
}

// hodnota sloupce `column` číselníku `block` (raw blok VFK) pro KOD = code
QString codeList(const VfkData &data, const QString &block, int code, const QString &column)
{
    const auto it = data.raw.find(block);
    if (it == data.raw.end())
        return {};
    const VfkRawBlock &b = it->second;
    const qsizetype k = b.columns.indexOf(QStringLiteral("KOD")), c = b.columns.indexOf(column);
    if (k < 0 || c < 0)
        return {};
    for (const QStringList &r : b.rows) {
        if (r.size() <= std::max(k, c))
            continue;
        QString kod = r.at(k), val = r.at(c);
        kod.remove(QLatin1Char('"'));
        if (kod.toInt() == code) {
            val.remove(QLatin1Char('"'));
            return val.trimmed();
        }
    }
    return {};
}

// druh pozemku – zkratka z číselníku DRUPOZ ve VFK, jinak vestavěná
QString druhPozemku(const VfkData &data, int kod)
{
    if (kod == 0)
        return {};
    QString s = codeList(data, QStringLiteral("DRUPOZ"), kod, QStringLiteral("ZKRATKA"));
    if (s.isEmpty())
        s = codeList(data, QStringLiteral("DRUPOZ"), kod, QStringLiteral("NAZEV"));
    if (!s.isEmpty())
        return s;
    static const QHash<int, QString> zkratky = {
        {2, QStringLiteral("orná půda")},   {3, QStringLiteral("chmelnice")},
        {4, QStringLiteral("vinice")},      {5, QStringLiteral("zahrada")},
        {6, QStringLiteral("ovoc. sad")},   {7, QStringLiteral("travní p.")},
        {8, QStringLiteral("travní p.")},   {10, QStringLiteral("lesní poz")},
        {11, QStringLiteral("vodní pl.")},  {13, QStringLiteral("zast. pl.")},
        {14, QStringLiteral("ostat.pl.")},
    };
    return zkratky.value(kod, QString::number(kod));
}

// způsob využití – jen z číselníku ZPVYPO ve VFK (vestavěný zatím není)
QString zpusobVyuziti(const VfkData &data, int kod)
{
    if (kod == 0)
        return {};
    QString s = codeList(data, QStringLiteral("ZPVYPO"), kod, QStringLiteral("ZKRATKA"));
    if (s.isEmpty())
        s = codeList(data, QStringLiteral("ZPVYPO"), kod, QStringLiteral("NAZEV"));
    return s;
}

} // namespace

SeznamSouradnicData VfkTableBuilder::seznamSouradnic(const VfkData &data,
                                                     const QHash<QString, QString> &poznamky,
                                                     QChar decimalSeparator)
{
    const VfkNewCoordinates &c = data.coordinates;

    // ZPMZ tohoto plánu
    int planKu = 0, planZpmz = 0;
    if (!data.author.zpmz.empty()) {
        planKu   = data.author.zpmz.front().ku;
        planZpmz = data.author.zpmz.front().cislo_zpmz;
    }

    // SPOL podle čísla bodu
    QHash<QString, const VfkSPol *> spolByKey;
    for (const VfkSPol &p : c.spol)
        spolByKey.insert(pointKey(p.ku, p.zpmz, p.tl, p.cb), &p);

    std::vector<Point> points;
    points.reserve(c.sobr.size() + c.spol.size());
    QHash<QString, bool> used;   // SPOL už spárované se SOBR

    for (const VfkSObr &o : c.sobr) {
        const QString key = pointKey(o.ku, o.zpmz, o.tl, o.cb);
        const VfkSPol *p = spolByKey.value(key, nullptr);

        Point pt;
        pt.ku = o.ku; pt.zpmz = o.zpmz; pt.cb = o.cb;
        pt.y = o.y;   pt.x = o.x;
        pt.kk = o.kk != 0 ? o.kk : (p ? p->kk : 0);

        if (p) {
            used.insert(key, true);
            if (differs(p->y, o.y) || differs(p->x, o.x)) {
                pt.mereni = true;
                pt.yMer = p->y;
                pt.xMer = p->x;
            }
        }
        points.push_back(pt);
    }

    // body jen v SPOL (bez obrazu v mapě)
    for (const VfkSPol &p : c.spol) {
        if (used.contains(pointKey(p.ku, p.zpmz, p.tl, p.cb)))
            continue;
        Point pt;
        pt.ku = p.ku; pt.zpmz = p.zpmz; pt.cb = p.cb;
        pt.y = p.y;   pt.x = p.x;
        pt.kk = p.kk;
        points.push_back(pt);
    }

    auto isOwn = [&](const Point &p) { return p.ku == planKu && p.zpmz == planZpmz; };

    std::sort(points.begin(), points.end(), [&](const Point &a, const Point &b) {
        const bool aOwn = isOwn(a), bOwn = isOwn(b);
        if (aOwn != bOwn)     return !aOwn;   // cizí body první
        if (a.ku != b.ku)     return a.ku < b.ku;
        if (a.zpmz != b.zpmz) return a.zpmz < b.zpmz;
        return a.cb < b.cb;
    });

    SeznamSouradnicData out;
    out.rows.reserve(points.size());

    for (const Point &p : points) {
        QMap<QString, QString> row;

        const QString cislo = isOwn(p)
            ? QString::number(p.cb)
            : QStringLiteral("%1-%2").arg(p.zpmz).arg(p.cb);

        row[QStringLiteral("cislo")]    = cislo;
        row[QStringLiteral("y")]        = formatCoord(p.y, decimalSeparator);
        row[QStringLiteral("x")]        = formatCoord(p.x, decimalSeparator);
        row[QStringLiteral("kk")]       = p.kk != 0 ? QString::number(p.kk) : QString();
        row[QStringLiteral("y_mer")]    = p.mereni ? formatCoord(p.yMer, decimalSeparator) : QString();
        row[QStringLiteral("x_mer")]    = p.mereni ? formatCoord(p.xMer, decimalSeparator) : QString();
        row[QStringLiteral("poznamka")] = poznamky.value(cislo);

        if (p.mereni)
            out.mereni = true;

        out.rows.push_back(row);
    }

    return out;
}

VymeryData VfkTableBuilder::vykazVymer(const VfkData &data)
{
    VymeryData out;
    const Vymery design;

    // --- dosavadní a nový stav (stejně jako VfkDrawingBuilder::vykazParcely)
    std::vector<const VfkPar *> dosavadni, novy;
    for (const VfkPar &p : data.vymera.par) {
        if (p.priznak_kontextu == 1)
            dosavadni.push_back(&p);
        else if (p.priznak_kontextu == 3)
            novy.push_back(&p);
    }

    if (dosavadni.empty() && novy.empty()) {
        out.warnings << QStringLiteral("Výkaz výměr nevytvořen: VFK neobsahuje parcely (blok PAR).");
        return out;
    }
    if (dosavadni.size() != 1) {
        out.warnings << QStringLiteral("Výkaz výměr nevytvořen: GP má %1 dosavadních parcel, "
                                       "zatím se umí jen jedna (přiřazení dílů není ve VFK).")
                            .arg(dosavadni.size());
        return out;
    }
    const VfkPar &dos = *dosavadni.front();
    const bool trva = std::any_of(novy.cbegin(), novy.cend(),
                                  [&](const VfkPar *p) { return p->id == dos.id; });
    if (!trva) {
        out.warnings << QStringLiteral("Výkaz výměr nevytvořen: dosavadní parcela %1 není v novém stavu.")
                            .arg(dos.parcelniCislo());
        return out;
    }

    // nejdřív pokračující parcela, pak ostatní podle čísla
    std::sort(novy.begin(), novy.end(), [&](const VfkPar *a, const VfkPar *b) {
        const bool aTrva = a->id == dos.id, bTrva = b->id == dos.id;
        if (aTrva != bTrva) return aTrva;
        if (a->kat_uz_kod != b->kat_uz_kod) return a->kat_uz_kod < b->kat_uz_kod;
        if (a->druh_cislovani != b->druh_cislovani) return a->druh_cislovani < b->druh_cislovani;
        if (a->kmenove_cislo_par != b->kmenove_cislo_par) return a->kmenove_cislo_par < b->kmenove_cislo_par;
        return a->podeleni_cisla_par < b->podeleni_cisla_par;
    });

    // --- řádky
    const QString dosCislo = dos.parcelniCislo();
    bool vsechnyZuv2 = true;
    for (std::size_t i = 0; i < novy.size(); ++i) {
        const VfkPar &n = *novy[i];
        VymeryRow row;
        row.newGroup  = i == 0;
        row.newParcel = true;                  // každá nová parcela = jeden díl
        QMap<QString, QString> &v = row.values;

        if (i == 0) {
            v[QStringLiteral("dos_parcela")] = dosCislo;
            putArea(v, QStringLiteral("dos_vymera"), dos.vymera);
            v[QStringLiteral("dos_druh")]    = druhPozemku(data, dos.druh_poz);
            v[QStringLiteral("dos_vyuziti")] = zpusobVyuziti(data, dos.zpus_vyuz);
        }

        v[QStringLiteral("nov_parcela")] = n.parcelniCislo();
        putArea(v, QStringLiteral("nov_vymera"), n.vymera);
        v[QStringLiteral("nov_druh")]    = druhPozemku(data, n.druh_poz);
        v[QStringLiteral("nov_vyuziti")] = zpusobVyuziti(data, n.zpus_vyuz);
        v[QStringLiteral("zpusob_urceni")] = QString::number(n.zp_ur_vym);

        // díl = celá nová parcela z jediné dosavadní parcely
        v[QStringLiteral("dil_z_kn")] = dosCislo;
        putArea(v, QStringLiteral("dil_vymera"), n.vymera);

        if (n.zp_ur_vym != 2)
            vsechnyZuv2 = false;
        out.soucetNovy += int(n.vymera);
        out.rows.push_back(row);
    }

    // --- součty a rozdíl
    out.soucetDosavadni = int(dos.vymera);
    out.rozdil = out.soucetNovy - out.soucetDosavadni;
    out.zuv = vsechnyZuv2 ? 2 : 0;

    VymeryRow sum;
    sum.soucet = true;
    putArea(sum.values, QStringLiteral("dos_vymera"), out.soucetDosavadni);
    putArea(sum.values, QStringLiteral("nov_vymera"), out.soucetNovy);

    if (out.rozdil != 0) {
        const QString odkaz = QStringLiteral("*1)");
        const QString rozdil = (out.rozdil > 0 ? QStringLiteral("+") : QStringLiteral("-"))
                               + QString::number(std::abs(out.rozdil));
        sum.values[QStringLiteral("dos_odkaz")] = odkaz;
        if (out.zuv == 2) {
            out.poznamky << design.noteZaokrouhleni.arg(odkaz, rozdil, dosCislo);
            if (std::abs(out.rozdil) > 2) {
                out.rozdilMimoToleranci = true;
                out.warnings << QStringLiteral("Rozdíl součtů výměr %1 m2 je při ZUV 2 větší než 2 m2.")
                                    .arg(rozdil);
            }
        } else {
            out.poznamky << design.noteMezniOdchylka.arg(odkaz, rozdil);
        }
    }
    out.rows.push_back(sum);

    out.valid = true;
    return out;
}

BpejData VfkTableBuilder::vykazBpej(const VfkData &data)
{
    BpejData out;

    // parcely nového stavu podle ID
    QHash<long long, const VfkPar *> novy;
    for (const VfkPar &p : data.vymera.par)
        if (p.priznak_kontextu == 3)
            novy.insert(p.id, &p);

    struct Rec { const VfkPar *par; const VfkBdp *bdp; };
    std::vector<Rec> recs;
    for (const VfkBdp &b : data.bpej.bdp) {
        if (b.priznak_kontextu != 3)
            continue;
        const VfkPar *p = novy.value(b.par_id, nullptr);
        if (!p) {
            out.warnings << QStringLiteral("BPEJ %1: parcela PAR_ID %2 není v novém stavu, vynecháno.")
                                .arg(b.bpej_kod).arg(b.par_id);
            continue;
        }
        recs.push_back({ p, &b });
    }

    if (recs.empty()) {
        out.warnings << QStringLiteral("Výkaz BPEJ nevytvořen: VFK neobsahuje BPEJ parcel nového stavu (blok BDP).");
        return out;
    }

    std::stable_sort(recs.begin(), recs.end(), [](const Rec &x, const Rec &y) {
        const VfkPar &a = *x.par, &b = *y.par;
        if (a.kat_uz_kod != b.kat_uz_kod) return a.kat_uz_kod < b.kat_uz_kod;
        if (a.druh_cislovani != b.druh_cislovani) return a.druh_cislovani < b.druh_cislovani;
        if (a.kmenove_cislo_par != b.kmenove_cislo_par) return a.kmenove_cislo_par < b.kmenove_cislo_par;
        if (a.podeleni_cisla_par != b.podeleni_cisla_par) return a.podeleni_cisla_par < b.podeleni_cisla_par;
        if (a.dil_parcely != b.dil_parcely) return a.dil_parcely < b.dil_parcely;
        return x.bdp->bpej_kod < y.bdp->bpej_kod;
    });

    // kontrola: součet výměr BPEJ parcely = výměra parcely
    QHash<long long, long long> soucet;
    for (const Rec &r : recs)
        soucet[r.par->id] += r.bdp->vymera;
    QHash<long long, bool> hlaseno;
    for (const Rec &r : recs) {
        if (hlaseno.contains(r.par->id) || soucet.value(r.par->id) == r.par->vymera)
            continue;
        hlaseno.insert(r.par->id, true);
        out.warnings << QStringLiteral("BPEJ parcely %1: součet výměr %2 m2 ≠ výměra parcely %3 m2.")
                            .arg(r.par->parcelniCislo()).arg(soucet.value(r.par->id)).arg(r.par->vymera);
    }

    for (const Rec &r : recs) {
        QMap<QString, QString> v;
        const bool ze = r.par->par_type == QLatin1String("PZE");
        v[ze ? QStringLiteral("parcela_ze") : QStringLiteral("parcela_kn")] = r.par->parcelniCislo();
        v[QStringLiteral("kod")] = r.bdp->bpej_kod;
        putArea(v, QStringLiteral("vymera"), r.bdp->vymera);
        out.records.push_back(v);
    }

    // levá polovina = prvních ceil(n/2) záznamů, pravá = zbytek
    const std::size_t n = out.records.size(), left = (n + 1) / 2;
    for (std::size_t i = 0; i < left; ++i) {
        QMap<QString, QString> row;
        for (auto it = out.records[i].cbegin(); it != out.records[i].cend(); ++it)
            row[QStringLiteral("l_") + it.key()] = it.value();
        if (left + i < n)
            for (auto it = out.records[left + i].cbegin(); it != out.records[left + i].cend(); ++it)
                row[QStringLiteral("r_") + it.key()] = it.value();
        out.rows.push_back(row);
    }

    out.valid = true;
    return out;
}
