#include "vfkdrawingbuilder.h"

#include <QHash>
#include <QSet>
#include <algorithm>
#include <cmath>
#include <map>

#include "vfktablebuilder.h"

QString toString(DrawState s)
{
    switch (s) {
    case DrawState::New:       return QStringLiteral("new");
    case DrawState::Cancelled: return QStringLiteral("cancelled");
    case DrawState::Existing:  break;
    }
    return QStringLiteral("existing");
}

namespace {

// Příznaky kontextu všech záznamů jednoho ID → stav prvku
struct Flags
{
    bool has1 = false, has2 = false, has3 = false;
    void add(short p)
    {
        if (p == 1) has1 = true;
        else if (p == 3) has3 = true;
        else has2 = true;
    }
    DrawState state() const
    {
        if (has3 && !has1) return DrawState::New;
        if (has1 && !has3) return DrawState::Cancelled;
        return DrawState::Existing;          // 2, nebo aktualizace 1 + 3
    }
    bool isUpdate() const { return has1 && has3; }
};

template <class T>
QHash<long long, Flags> flagsById(const std::vector<T> &rows)
{
    QHash<long long, Flags> out;
    for (const T &r : rows)
        out[r.id].add(r.priznak_kontextu);
    return out;
}

// Z více verzí jednoho prvku (aktualizace 1 + 3) se kreslí ta nová
template <class T>
bool useRow(const T &r, const Flags &f)
{
    return !f.isUpdate() || r.priznak_kontextu != 1;
}

QString formatLength(double meters, QChar sep)
{
    QString s = QString::number(std::llround(meters * 100.0) / 100.0, 'f', 2);
    if (sep != QLatin1Char('.'))
        s.replace(QLatin1Char('.'), sep);
    return s;
}

struct LineKey
{
    QString source;
    long long id;
    bool operator<(const LineKey &o) const
    {
        return source != o.source ? source < o.source : id < o.id;
    }
};

struct RawVertex
{
    long long order = 0;
    short     priznak = 0;
    double    y = 0.0, x = 0.0;
    long long bpId = 0;
    QString   params;
};

} // namespace

QString VfkDrawingBuilder::pointNumber(int ku, int zpmz, long long cb, int planKu, int planZpmz)
{
    return (ku == planKu && zpmz == planZpmz)
        ? QString::number(cb)
        : QStringLiteral("%1-%2").arg(zpmz).arg(cb);
}

DrawingData VfkDrawingBuilder::build(const VfkData &data, QChar decimalSeparator)
{
    DrawingData out;
    const VfkGraphics &g = data.graphics;

    int planKu = 0, planZpmz = 0;
    if (!data.author.zpmz.empty()) {
        planKu   = data.author.zpmz.front().ku;
        planZpmz = data.author.zpmz.front().cislo_zpmz;
    }

    // --- body polohopisu (SOBR) podle ID
    QHash<long long, const VfkSObr *> sobr;
    for (const VfkSObr &p : g.sobr)
        sobr.insert(p.id, &p);
    for (const VfkSObr &p : data.coordinates.sobr)
        if (!sobr.contains(p.id))
            sobr.insert(p.id, &p);

    // --- stavy prvků mapy
    const auto hpFlags  = flagsById(g.hp);
    const auto obFlags  = flagsById(g.ob);
    const auto dpmFlags = flagsById(g.dpm);
    const auto zvbFlags = flagsById(g.zvb);
    const auto opFlags  = flagsById(g.op);

    auto flagsOf = [&](const QString &src, long long id) -> Flags {
        if (src == QLatin1String("HP"))  return hpFlags.value(id);
        if (src == QLatin1String("OB"))  return obFlags.value(id);
        if (src == QLatin1String("DPM")) return dpmFlags.value(id);
        if (src == QLatin1String("ZVB")) return zvbFlags.value(id);
        if (src == QLatin1String("OP"))  return opFlags.value(id);
        return {};
    };
    auto typOf = [&](const QString &src, long long id) -> long long {
        auto find = [id](const auto &v) -> long long {
            for (const auto &r : v)
                if (r.id == id) return r.typppd_kod;
            return 0;
        };
        if (src == QLatin1String("HP"))  return find(g.hp);
        if (src == QLatin1String("OB"))  return find(g.ob);
        if (src == QLatin1String("DPM")) return find(g.dpm);
        if (src == QLatin1String("ZVB")) return find(g.zvb);
        if (src == QLatin1String("OP"))  return find(g.op);
        return 0;
    };

    // --- liniové prvky: SBP (polohopisné, přes SOBR) a SBM (nepolohopisné, souřadnice přímo)
    std::map<LineKey, std::vector<RawVertex>> raw;

    for (const VfkSbp &s : g.sbp) {
        LineKey key;
        if (s.hp_id)       key = {QStringLiteral("HP"),  s.hp_id};
        else if (s.ob_id)  key = {QStringLiteral("OB"),  s.ob_id};
        else if (s.dpm_id) key = {QStringLiteral("DPM"), s.dpm_id};
        else if (s.zvb_id) key = {QStringLiteral("ZVB"), s.zvb_id};
        else continue;

        const VfkSObr *p = sobr.value(s.bp_id, nullptr);
        if (!p) {
            out.warnings << QStringLiteral("SBP %1: bod BP_ID %2 není v SOBR").arg(s.id).arg(s.bp_id);
            continue;
        }
        raw[key].push_back({s.poradove_cislo_bodu, s.priznak_kontextu, p->y, p->x, p->id,
                            s.parametry_spojeni.trimmed()});
    }

    for (const VfkSbm &s : g.sbm) {
        LineKey key;
        if (s.dpm_id)     key = {QStringLiteral("DPM"), s.dpm_id};
        else if (s.op_id) key = {QStringLiteral("OP"),  s.op_id};    // vývodka parcelního čísla
        else continue;                                               // HBPEJ se v GP nekreslí
        raw[key].push_back({s.poradove_cislo_bodu, s.priznak_kontextu, s.y, s.x, 0,
                            s.parametry_spojeni.trimmed()});
    }

    QSet<long long> linearDpm;   // DPM, které jsou čárou (nekreslí se jako značka)

    for (auto &[key, verts] : raw) {
        const Flags f = flagsOf(key.source, key.id);

        // aktualizace (1 + 3): jen nová verze spojení
        if (f.isUpdate()) {
            const bool hasNew = std::any_of(verts.begin(), verts.end(),
                                            [](const RawVertex &v) { return v.priznak != 1; });
            if (hasNew)
                verts.erase(std::remove_if(verts.begin(), verts.end(),
                                           [](const RawVertex &v) { return v.priznak == 1; }),
                            verts.end());
        }
        std::stable_sort(verts.begin(), verts.end(),
                         [](const RawVertex &a, const RawVertex &b) { return a.order < b.order; });
        verts.erase(std::unique(verts.begin(), verts.end(),
                                [](const RawVertex &a, const RawVertex &b) { return a.order == b.order; }),
                    verts.end());
        if (verts.empty())
            continue;

        DrawLine line;
        line.source = key.source;
        line.id     = key.id;
        line.typppd = typOf(key.source, key.id);
        line.state  = f.has1 || f.has2 || f.has3
            ? f.state()
            // prvek bez záznamu v HP/OB/… – stav podle samotného spojení
            : (verts.front().priznak == 3 ? DrawState::New
               : verts.front().priznak == 1 ? DrawState::Cancelled : DrawState::Existing);
        for (const RawVertex &v : verts)
            if (!v.params.isEmpty()) { line.geom = v.params; break; }
        for (const RawVertex &v : verts)
            line.vertices.push_back({v.y, v.x, v.bpId});

        if (line.vertices.size() < 2 && !line.geom.startsWith(QLatin1String("15"))) {
            out.warnings << QStringLiteral("%1 %2: méně než 2 body").arg(key.source).arg(key.id);
            continue;
        }

        // délky úseků nových hranic (bod 17.11) – jen přímé úseky
        if (line.state == DrawState::New && line.source != QLatin1String("OP")
            && (line.geom == QLatin1String("3") || line.geom == QLatin1String("4"))) {
            for (size_t i = 1; i < line.vertices.size(); ++i) {
                const double dy = line.vertices[i].y - line.vertices[i - 1].y;
                const double dx = line.vertices[i].x - line.vertices[i - 1].x;
                line.lengths << formatLength(std::hypot(dy, dx), decimalSeparator);
            }
        }

        if (key.source == QLatin1String("DPM"))
            linearDpm.insert(key.id);
        out.lines.push_back(line);
    }

    // --- body: lomové body čar + body seznamu souřadnic
    QSet<QString> inList;
    for (const auto &row : VfkTableBuilder::seznamSouradnic(data).rows)
        inList.insert(row.value(QStringLiteral("cislo")));

    QSet<long long> seen;
    auto addPoint = [&](const VfkSObr &p) {
        if (seen.contains(p.id))
            return;
        seen.insert(p.id);
        DrawPoint dp;
        dp.bpId  = p.id;
        dp.y     = p.y;
        dp.x     = p.x;
        dp.state = p.stav_dat == 2 ? DrawState::New : DrawState::Existing;
        dp.cislo = pointNumber(p.ku, p.zpmz, p.cb, planKu, planZpmz);
        dp.label = inList.contains(dp.cislo);
        out.points.push_back(dp);
    };
    for (const DrawLine &l : out.lines)
        for (const DrawVertex &v : l.vertices)
            if (v.bpId && sobr.contains(v.bpId))
                addPoint(*sobr.value(v.bpId));
    for (const VfkSObr &p : data.coordinates.sobr)
        if (inList.contains(pointNumber(p.ku, p.zpmz, p.cb, planKu, planZpmz)))
            addPoint(p);

    // --- parcelní čísla (OP s textem) a značky druhu pozemku (OP bez textu)
    for (const VfkOp &o : g.op) {
        const Flags f = opFlags.value(o.id);
        if (!useRow(o, f))
            continue;
        if (!o.text.trimmed().isEmpty()) {
            DrawText t;
            t.text  = o.text.trimmed();
            t.kind  = o.opar_type;
            t.y     = o.y;
            t.x     = o.x;
            t.angle = o.uhel;
            t.vztaznyBod = o.vztazny_bod;
            t.state = f.state();
            t.parId = o.par_id;
            out.texts.push_back(t);
        } else if (o.y != 0.0 || o.x != 0.0) {
            out.symbols.push_back({QStringLiteral("OP"), o.opar_type, o.typppd_kod,
                                   o.y, o.x, o.uhel, f.state()});
        }
    }

    // --- další prvky mapy: texty a značky (liniové už jsou v lines)
    for (const VfkDpm &d : g.dpm) {
        const Flags f = dpmFlags.value(d.id);
        if (linearDpm.contains(d.id) || !useRow(d, f))
            continue;
        double y = d.y, x = d.x;
        if (d.bp_id && sobr.contains(d.bp_id)) {
            y = sobr.value(d.bp_id)->y;
            x = sobr.value(d.bp_id)->x;
        }
        if (y == 0.0 && x == 0.0)
            continue;
        if (!d.text.trimmed().isEmpty()) {
            DrawText t;
            t.text  = d.text.trimmed();
            t.kind  = d.dpm_type;
            t.y = y; t.x = x;
            t.angle = d.uhel;
            t.vztaznyBod = d.vztazny_bod;
            t.state = f.state();
            out.texts.push_back(t);
        } else {
            out.symbols.push_back({QStringLiteral("DPM"), d.dpm_type, d.typppd_kod,
                                   y, x, d.uhel, f.state()});
        }
    }

    // --- obrazy budov se značkou (OB s polohou)
    // Značka budovy se kreslí nad parcelní číslo parcely, na které budova stojí
    // (PAR.BUD_ID → OP.PAR_ID); když číslo není, na souřadnice OB.
    auto parcelTextOf = [&](long long budId, DrawState state) -> int {
        if (!budId)
            return -1;
        QSet<long long> parIds;
        for (const auto *v : {&data.vymera.par, &data.vymera.par_g})
            for (const VfkPar &p : *v)
                if (p.bud_id == budId)
                    parIds.insert(p.id);
        int best = -1;
        for (int i = 0; i < int(out.texts.size()); ++i) {
            const DrawText &t = out.texts[i];
            if (!t.parId || !parIds.contains(t.parId))
                continue;
            if (t.state == state)
                return i;                                    // číslo ve stejném stavu jako budova
            if (best < 0 && t.state != DrawState::Cancelled)
                best = i;
        }
        return best;
    };
    for (const VfkOb &b : g.ob) {
        const Flags f = obFlags.value(b.id);
        if (!useRow(b, f) || (b.y == 0.0 && b.x == 0.0))
            continue;
        DrawSymbol sym{QStringLiteral("OB"), b.obrbud_type, b.typppd_kod,
                       b.y, b.x, b.uhel, f.state()};
        sym.textIndex = parcelTextOf(b.bud_id, sym.state);
        out.symbols.push_back(sym);
    }

    // --- rozsah
    auto extend = [&](double y, double x) {
        if (!out.valid) {
            out.minY = out.maxY = y;
            out.minX = out.maxX = x;
            out.valid = true;
            return;
        }
        out.minY = std::min(out.minY, y); out.maxY = std::max(out.maxY, y);
        out.minX = std::min(out.minX, x); out.maxX = std::max(out.maxX, x);
    };
    for (const DrawLine &l : out.lines)
        for (const DrawVertex &v : l.vertices)
            extend(v.y, v.x);
    for (const DrawPoint &p : out.points)  extend(p.y, p.x);
    for (const DrawText &t : out.texts)    extend(t.y, t.x);
    for (const DrawSymbol &s : out.symbols) extend(s.y, s.x);

    return out;
}
