#include "vfktablebuilder.h"

#include <algorithm>
#include <cmath>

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
    const VfkVymera &c = data.vymera;
};
