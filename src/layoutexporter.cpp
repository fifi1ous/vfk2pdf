#include "layoutexporter.h"

#include <QDateTime>
#include <QDebug>
#include <QFile>
#include <QJsonDocument>
#include <algorithm>
#include <cmath>

#include "DesignConfig/grafika.h"
#include "DesignConfig/mapoveznacky.h"
#include "DesignConfig/popispole.h"
#include "DesignConfig/bpej.h"
#include "DesignConfig/seznamsouradnic.h"
#include "DesignConfig/vymery.h"
#include "vfkdrawingbuilder.h"
#include "vfktablebuilder.h"

namespace {

QString toString(HAlign a)
{
    switch (a) {
    case HAlign::Left:    return QStringLiteral("left");
    case HAlign::Center:  return QStringLiteral("center");
    case HAlign::Right:   return QStringLiteral("right");
    case HAlign::Justify: return QStringLiteral("justify");
    }
    return QStringLiteral("left");
}

QString toString(VAlign a)
{
    switch (a) {
    case VAlign::Top:    return QStringLiteral("top");
    case VAlign::Center: return QStringLiteral("center");
    case VAlign::Bottom: return QStringLiteral("bottom");
    }
    return QStringLiteral("top");
}

double round2(double v) { return std::round(v * 100.0) / 100.0; }

QJsonObject textToJson(const PopisPoleText &t)
{
    return {
        {"x", t.x}, {"y", t.y}, {"w", t.w}, {"h", t.h},
        {"text", t.text.trimmed()},
        {"size", t.fontSize}, {"bold", t.bold},
        {"hAlign", toString(t.hAlign)}, {"vAlign", toString(t.vAlign)},
    };
}

QJsonObject fixedBlock(const Popispole &p, const LayoutExporter::FieldValues &values,
                       double x, double y)
{
    QJsonArray lines;
    for (const PopisPoleLine &l : p.lines)
        lines.append(QJsonObject{
            {"x1", l.x1}, {"y1", l.y1}, {"x2", l.x2}, {"y2", l.y2},
            {"style", l.weight == PopisPoleLine::Medium ? "medium" : "thin"},
            {"width", p.lineWidth(l.weight)},
        });

    QJsonArray texts;
    for (const PopisPoleText &t : p.texts)
        texts.append(textToJson(t));

    QJsonArray fields;
    for (const PopisPoleField &f : p.fields)
        fields.append(QJsonObject{
            {"key", f.key},
            {"x", f.x}, {"y", f.y}, {"w", f.w}, {"h", f.h},
            {"size", f.fontSize}, {"bold", f.bold},
            {"hAlign", toString(f.hAlign)}, {"vAlign", toString(f.vAlign)},
            {"value", values.value(f.key)},
        });

    return {
        {"id", p.id}, {"type", "FixedBlock"}, {"locked", p.locked},
        {"x", round2(x)}, {"y", round2(y)}, {"width", p.width}, {"height", p.height},
        {"font", p.font}, {"padding", p.padding},
        {"lines", lines}, {"texts", texts}, {"fields", fields},
    };
}

template <class Design>
QJsonObject tableBlock(const Design &d, const SeznamSouradnicData &table, double x, double y)
{
    QJsonArray header;
    for (const PopisPoleText &t : d.header)
        header.append(textToJson(t));

    QJsonArray columns;
    for (const ListColumn &c : d.columns)
        columns.append(QJsonObject{
            {"key", c.key}, {"x", c.x}, {"w", c.width},
            {"hAlign", toString(c.hAlign)}, {"size", c.fontSize}, {"bold", c.bold},
        });

    QJsonArray rows;
    for (const auto &row : table.rows) {
        QJsonObject r;
        for (auto it = row.cbegin(); it != row.cend(); ++it)
            r[it.key()] = it.value();
        rows.append(r);
    }

    return {
        {"id", d.id}, {"type", "TableBlock"}, {"locked", d.locked},
        {"variant", table.mereni ? "mereni" : "zakladni"},
        {"x", round2(x)}, {"y", round2(y)}, {"width", d.width},
        // bez poznámky – tu doplní editor (závisí na zalomení textu)
        {"height", round2(d.rowsTop + d.rowHeight * double(table.rows.size()))},
        {"font", d.font}, {"padding", 0.5},
        {"rowsTop", d.rowsTop}, {"rowHeight", d.rowHeight},
        {"maxHeight", d.maxHeight}, {"repeatHeader", d.repeatHeader},
        {"header", header}, {"columns", columns}, {"rows", rows},
    };
}

// Výkaz výměr – objekt "VymeryBlock" (vzhled DesignConfig/vymery.h, data VfkTableBuilder::vykazVymer).
// Řádky nesou příznaky newGroup / newParcel / soucet, podle nich editor kreslí
// groupLines / rowLines / sumLines.
QJsonObject vymeryBlock(const Vymery &d, const VymeryData &v, double x, double y)
{
    auto lineJson = [&](double x1, double y1, double x2, double y2, PopisPoleLine::Weight w, bool dashed) {
        QJsonObject o{
            {"x1", x1}, {"y1", y1}, {"x2", x2}, {"y2", y2},
            {"style", w == PopisPoleLine::Medium ? "medium" : "thin"},
            {"width", w == PopisPoleLine::Medium ? d.mediumLine : d.thinLine},
        };
        if (dashed)
            o[QStringLiteral("dashed")] = true;
        return o;
    };
    auto spans = [](const std::vector<VymerySpan> &s) {
        QJsonArray a;
        for (const VymerySpan &sp : s)
            a.append(QJsonArray{sp.x1, sp.x2});
        return a;
    };

    QJsonArray headerLines;
    for (const VymeryLine &l : d.headerLines)
        headerLines.append(lineJson(l.x1, l.y1, l.x2, l.y2, l.weight, l.dashed));

    QJsonArray header;
    for (const PopisPoleText &t : d.header)
        header.append(textToJson(t));

    QJsonArray columnLines;
    for (const VymeryColumnLine &c : d.columnLines) {
        QJsonObject o{
            {"x", c.x}, {"style", c.weight == PopisPoleLine::Medium ? "medium" : "thin"},
            {"width", c.weight == PopisPoleLine::Medium ? d.mediumLine : d.thinLine},
        };
        if (c.dashed)
            o[QStringLiteral("dashed")] = true;
        columnLines.append(o);
    }

    QJsonArray cells;
    for (const VymeryCell &c : d.cells) {
        QJsonObject o{{"key", c.key}, {"x", c.x}, {"w", c.width}, {"hAlign", toString(c.hAlign)}};
        if (!c.keyBottom.isEmpty())
            o[QStringLiteral("keyBottom")] = c.keyBottom;
        if (c.fraction)
            o[QStringLiteral("fraction")] = true;
        cells.append(o);
    }

    QJsonArray rows;
    for (const VymeryRow &r : v.rows) {
        QJsonObject values;
        for (auto it = r.values.cbegin(); it != r.values.cend(); ++it)
            if (!it.value().isEmpty())          // prázdné se nekreslí, nemusí být v souboru
                values[it.key()] = it.value();
        rows.append(QJsonObject{
            {"newGroup", r.newGroup}, {"newParcel", r.newParcel}, {"soucet", r.soucet},
            {"values", values},
        });
    }

    QJsonArray notes;
    for (const QString &n : v.poznamky)
        notes.append(n);

    // výška: hlavička + řádky + odhad poznámek (zalamuje je až editor)
    double height = d.rowsTop + d.rowHeight * double(v.rows.size());
    if (!v.poznamky.isEmpty()) {
        const double lineH = d.note.fontSize * 25.4 / 72.0 * 1.2;
        const double charsPerLine = d.width / (d.note.fontSize * 25.4 / 72.0 * 0.45);
        double lines = d.notesTitle.isEmpty() ? 0.0 : 1.0;
        for (const QString &n : v.poznamky)
            lines += std::ceil(double(n.size()) / charsPerLine);
        height += d.notesGap + lines * lineH;
    }

    QJsonObject note = textToJson(d.note);
    note.remove(QStringLiteral("text"));

    return {
        {"id", d.id}, {"type", "VymeryBlock"}, {"locked", d.locked},
        {"x", round2(x)}, {"y", round2(y)}, {"width", d.width}, {"height", round2(height)},
        {"headerFont", d.headerFont}, {"dataFont", d.dataFont}, {"padding", d.padding},
        {"lines", QJsonObject{
             {"thin", d.thinLine}, {"medium", d.mediumLine},
             {"dashLength", d.dashLength}, {"dashGap", d.dashGap},
         }},
        {"rowsTop", d.rowsTop}, {"rowHeight", d.rowHeight},
        {"fontSize", d.fontSize}, {"fontSizeTop", d.fontSizeTop}, {"fontSizeBottom", d.fontSizeBottom},
        {"fractionInset", d.fractionInset},
        {"maxHeight", d.maxHeight}, {"repeatHeader", d.repeatHeader},
        {"rowLines", spans(d.rowLines)}, {"groupLines", spans(d.groupLines)}, {"sumLines", spans(d.sumLines)},
        {"rowLineStyle", d.rowLineWeight == PopisPoleLine::Medium ? "medium" : "thin"},
        {"bottomLine", d.bottomLine},
        {"headerLines", headerLines}, {"header", header},
        {"columnLines", columnLines}, {"cells", cells},
        {"rows", rows},
        {"sums", QJsonObject{
             {"dosavadni", v.soucetDosavadni}, {"novy", v.soucetNovy}, {"rozdil", v.rozdil},
             {"zuv", v.zuv}, {"rozdilMimoToleranci", v.rozdilMimoToleranci},
         }},
        {"notesTitle", d.notesTitle}, {"notesGap", d.notesGap}, {"note", note}, {"notes", notes},
    };
}

// Výkaz BPEJ – objekt "BpejBlock" (vzhled DesignConfig/bpej.h, data VfkTableBuilder::vykazBpej).
// Stejný tvar jako "VymeryBlock" (editor ho kreslí stejně), jen bez příznaků řádků,
// čar mezi řádky, součtů a poznámek. Řádek = dvojice záznamů (levá / pravá polovina).
QJsonObject bpejBlock(const Bpej &d, const BpejData &b, double x, double y)
{
    auto style = [&](PopisPoleLine::Weight w) { return w == PopisPoleLine::Medium ? "medium" : "thin"; };
    auto width = [&](PopisPoleLine::Weight w) { return w == PopisPoleLine::Medium ? d.mediumLine : d.thinLine; };

    QJsonArray headerLines;
    for (const VymeryLine &l : d.headerLines()) {
        QJsonObject o{
            {"x1", l.x1}, {"y1", l.y1}, {"x2", l.x2}, {"y2", l.y2},
            {"style", style(l.weight)}, {"width", width(l.weight)},
        };
        if (l.dashed)
            o[QStringLiteral("dashed")] = true;
        headerLines.append(o);
    }

    QJsonArray header;
    for (const PopisPoleText &t : d.header())
        header.append(textToJson(t));

    QJsonArray columnLines;
    for (const VymeryColumnLine &c : d.columnLines()) {
        QJsonObject o{{"x", c.x}, {"style", style(c.weight)}, {"width", width(c.weight)}};
        if (c.dashed)
            o[QStringLiteral("dashed")] = true;
        columnLines.append(o);
    }

    QJsonArray cells;
    for (const VymeryCell &c : d.cells())
        cells.append(QJsonObject{{"key", c.key}, {"x", c.x}, {"w", c.width}, {"hAlign", toString(c.hAlign)}});

    QJsonArray rows;
    for (const auto &r : b.rows) {
        QJsonObject values;
        for (auto it = r.cbegin(); it != r.cend(); ++it)
            if (!it.value().isEmpty())
                values[it.key()] = it.value();
        rows.append(QJsonObject{{"values", values}});
    }

    const double height = d.rowsTop + d.rowHeight * double(b.rows.size());

    return {
        {"id", d.id}, {"type", "BpejBlock"}, {"locked", d.locked},
        {"x", round2(x)}, {"y", round2(y)}, {"width", d.width}, {"height", round2(height)},
        {"headerFont", d.headerFont}, {"dataFont", d.dataFont}, {"padding", d.padding},
        {"lines", QJsonObject{
             {"thin", d.thinLine}, {"medium", d.mediumLine},
             {"dashLength", d.dashLength}, {"dashGap", d.dashGap},
         }},
        {"rowsTop", d.rowsTop}, {"rowHeight", d.rowHeight}, {"textShift", d.textShift},
        {"fontSize", d.fontSize}, {"fontSizeTop", d.fontSize}, {"fontSizeBottom", d.fontSize},
        {"maxHeight", d.maxHeight}, {"repeatHeader", d.repeatHeader},
        {"bottomLine", d.bottomLine},
        {"headerLines", headerLines}, {"header", header},
        {"columnLines", columnLines}, {"cells", cells},
        {"rows", rows},
        {"records", qsizetype(b.records.size())},
    };
}

QJsonArray colorToJson(const GrafikaColor &c)
{
    return {c.r, c.g, c.b};
}

// největší měřítko (nejmenší jmenovatel) ze seznamu, při kterém se rozsah
// [spanY × spanX] m vejde do [w × h] mm; když se nevejde žádné, poslední
int chooseScale(const std::vector<int> &scales, double spanY, double spanX, double w, double h)
{
    for (int s : scales)
        if (spanY * 1000.0 / s <= w && spanX * 1000.0 / s <= h)
            return s;
    return scales.empty() ? 1000 : scales.back();
}

// Grafické znázornění – objekt "Drawing".
// Velikost objektu = rozsah kresby v měřítku + padding, nejvýš maxW × maxH.
QJsonObject drawingBlock(const Grafika &d, const DrawingData &dd, int scale, double x, double y)
{
    QJsonArray scalesJson;
    for (int sc : d.scales)
        scalesJson.append(sc);

    const double k = 1000.0 / scale;   // mm na listu / m v terénu
    const double w = round2((dd.maxY - dd.minY) * k + 2.0 * d.padding);
    const double h = round2((dd.maxX - dd.minX) * k + 2.0 * d.padding);

    auto pt = [](double py, double px) { return QJsonArray{py, px}; };

    QJsonArray lines;
    for (const DrawLine &l : dd.lines) {
        QJsonArray pts;
        for (const DrawVertex &v : l.vertices)
            pts.append(pt(v.y, v.x));
        QJsonObject o{
            {"id", QStringLiteral("%1:%2").arg(l.source).arg(l.id)},
            {"src", l.source}, {"typppd", double(l.typppd)},
            {"state", toString(l.state)}, {"geom", l.geom}, {"pts", pts},
        };
        if (!l.lengths.isEmpty())
            o[QStringLiteral("lengths")] = QJsonArray::fromStringList(l.lengths);
        if (l.closed)
            o[QStringLiteral("closed")] = true;
        if (l.source == QLatin1String("ZVB") && !d.zvbSign.isEmpty())
            o[QStringLiteral("sign")] = d.zvbSign;    // hranice rozsahu VB → čára podle značky
        lines.append(o);
    }

    QJsonArray points;
    for (const DrawPoint &p : dd.points)
        points.append(QJsonObject{
            {"cislo", p.cislo}, {"y", p.y}, {"x", p.x},
            {"state", toString(p.state)}, {"label", p.label},
        });

    QJsonArray texts;
    for (const DrawText &t : dd.texts)
        texts.append(QJsonObject{
            {"text", t.text}, {"kind", t.kind}, {"y", t.y}, {"x", t.x},
            {"angle", t.angle}, {"ref", t.vztaznyBod}, {"state", toString(t.state)},
        });

    QJsonArray symbols;
    // značka z knihovny (DesignConfig/mapoveznacky.h) podle typu prvku
    auto signOf = [](const DrawSymbol &s) -> QString {
        if (s.source == QLatin1String("OB") && s.kind == QLatin1String("OB"))
            return QStringLiteral("4.02");          // budova
        return QString();                           // ostatní značky zatím nekreslíme
    };
    for (const DrawSymbol &s : dd.symbols)
        symbols.append(QJsonObject{
            {"sign", s.sign.isEmpty() ? signOf(s) : s.sign}, {"aboveText", s.textIndex},
            {"src", s.source}, {"kind", s.kind}, {"typppd", double(s.typppd)},
            {"y", s.y}, {"x", s.x}, {"angle", s.angle}, {"state", toString(s.state)},
        });

    return {
        {"id", d.id}, {"type", "Drawing"}, {"locked", d.locked},
        {"x", round2(x)}, {"y", round2(y)}, {"width", w}, {"height", h},
        {"font", d.font},
        // S-JTSK → mm objektu: x = offset + (y0 − Y)·1000/scale, y = offset + (X − x0)·1000/scale
        // extent + scales + padding: editor can change the scale (bigger drawing) and the window
        {"view", QJsonObject{
             {"scale", scale}, {"y0", dd.maxY}, {"x0", dd.minX}, {"offset", d.padding},
             {"offsetX", d.padding}, {"offsetY", d.padding}, {"padding", d.padding},
             {"extent", QJsonObject{{"minY", dd.minY}, {"maxY", dd.maxY}, {"minX", dd.minX}, {"maxX", dd.maxX}}},
             {"scales", scalesJson},
         }},
        {"style", QJsonObject{
             {"lineWidth", d.lineWidth},
             {"black", colorToJson(d.black)}, {"red", colorToJson(d.red)},
             {"cancelTickLength", d.cancelTickLength}, {"cancelTickGap", d.cancelTickGap},
             {"pointSymbols", d.pointSymbols},
             {"redPointLabels", d.redPointLabels}, {"redLengths", d.redLengths},
             {"pointDiameter", d.pointDiameter}, {"pointLineWidth", d.pointLineWidth},
             {"pointLabelSize", d.pointLabelSize}, {"pointLabelGap", d.pointLabelGap},
             {"parcelLabelSize", d.parcelLabelSize},
             {"parcelLabelsHorizontal", d.parcelLabelsHorizontal},
             {"signGap", d.signGap},
             {"lengthSize", d.lengthSize}, {"lengthOffset", d.lengthOffset},
             {"lengthsInParentheses", d.lengthsInParentheses},
             {"minLengthSegment", d.minLengthSegment},
             {"zvb", QJsonObject{
                  {"red", d.zvbRed}, {"hatch", d.zvbHatch},
                  {"hatchSpacing", d.zvbHatchSpacing}, {"hatchAngle", d.zvbHatchAngle},
                  {"hatchWidth", d.zvbHatchWidth},
              }},
         }},
        {"lines", lines}, {"points", points}, {"texts", texts}, {"symbols", symbols},
    };
}

// knihovna mapových značek (bod 10) → styles.mapSigns
QJsonObject mapSignsToJson(const MapoveZnacky &m)
{
    QJsonObject widths;
    for (const MapLineWidth &w : m.widths)
        widths[QString::number(w.spec)] = w.width;

    QJsonObject lineTypes;
    for (const MapLineType &t : m.lineTypes) {
        QJsonArray dash;
        for (double d : t.dash) dash.append(d);
        QJsonObject o{{"name", t.nazev}, {"dash", dash}};
        if (!t.ticks.empty()) {
            QJsonArray ticks;
            for (const MapLineTick &k : t.ticks)
                ticks.append(QJsonObject{{"at", k.at}, {"length", k.length}});
            o[QStringLiteral("ticks")] = ticks;
        }
        lineTypes[t.druh] = o;
    }

    QJsonObject boundaries;
    for (const MapBoundary &b : m.hranice)
        boundaries[b.cislo] = QJsonObject{{"name", b.nazev}, {"lineCode", b.kodCary}, {"note", b.poznamka}};

    QJsonObject signs;
    for (const MapSign &z : m.znacky) {
        QJsonArray prims;
        for (const SignPrim &p : z.prims) {
            static const char *kinds[] = {"polyline", "polygon", "circle", "arc", "dot"};
            QJsonArray pts;
            for (double v : p.pts) pts.append(v);
            prims.append(QJsonObject{{"kind", kinds[p.kind]}, {"pts", pts},
                                     {"width", p.width}, {"fill", p.fill}});
        }
        signs[z.cislo] = QJsonObject{
            {"name", z.nazev}, {"group", z.skupina}, {"note", z.poznamka},
            {"sketchOnly", z.jenNacrt}, {"rotate", z.natocit}, {"prims", prims},
        };
    }

    return {{"widths", widths}, {"lineTypes", lineTypes}, {"boundaries", boundaries}, {"signs", signs}};
}

// stav objektu v předchozím layout.json
struct PrevState
{
    double x = 0.0, y = 0.0;
    int    page = 0;
};

// id -> {x, y, page} objektů v předchozím layout.json
QHash<QString, PrevState> previousPositions(const QJsonObject &previous)
{
    QHash<QString, PrevState> out;
    for (const QJsonValue &v : previous.value(QStringLiteral("objects")).toArray()) {
        const QJsonObject o = v.toObject();
        if (o.contains(QStringLiteral("id")) && o.contains(QStringLiteral("x")) && o.contains(QStringLiteral("y")))
            out.insert(o.value(QStringLiteral("id")).toString(),
                       {o.value(QStringLiteral("x")).toDouble(), o.value(QStringLiteral("y")).toDouble(),
                        std::max(0, o.value(QStringLiteral("page")).toInt(0))});
    }
    return out;
}

// Úpravy z editoru, které opakovaný export převezme z předchozího layout.json
// (objekty se párují podle "id"):
//   - "labelOffsets" – posunuté popisky grafického znázornění (klíč -> [dx, dy] mm)
//   - "viewEdited": true – změněné měřítko / okno kresby (view, width, height)
//   - pole s "edited": true – hodnota vyplněná / opravená v editoru; má přednost
//     před hodnotou z VFK i z parametru `values`
void keepUserEdits(QJsonArray &objects, const QJsonObject &previous)
{
    QHash<QString, QJsonObject> prev;
    for (const QJsonValue &v : previous.value(QStringLiteral("objects")).toArray())
        prev.insert(v.toObject().value(QStringLiteral("id")).toString(), v.toObject());

    for (qsizetype i = 0; i < objects.size(); ++i) {
        QJsonObject o = objects.at(i).toObject();
        const QJsonObject p = prev.value(o.value(QStringLiteral("id")).toString());
        if (p.isEmpty())
            continue;

        // měřítko a okno kresby změněné v editoru ("viewEdited": true)
        if (p.value(QStringLiteral("viewEdited")).toBool() && o.contains(QStringLiteral("view"))) {
            QJsonObject view = o.value(QStringLiteral("view")).toObject();
            const QJsonObject pv = p.value(QStringLiteral("view")).toObject();
            for (const char *k : {"scale", "y0", "x0", "offset", "offsetX", "offsetY"})
                if (pv.contains(QLatin1String(k)))
                    view[QLatin1String(k)] = pv.value(QLatin1String(k));
            o[QStringLiteral("view")] = view;
            o[QStringLiteral("width")] = p.value(QStringLiteral("width"));
            o[QStringLiteral("height")] = p.value(QStringLiteral("height"));
            o[QStringLiteral("viewEdited")] = true;
        }

        const QJsonObject offsets = p.value(QStringLiteral("labelOffsets")).toObject();
        if (!offsets.isEmpty())
            o[QStringLiteral("labelOffsets")] = offsets;

        QHash<QString, QString> edited;
        for (const QJsonValue &f : p.value(QStringLiteral("fields")).toArray())
            if (f.toObject().value(QStringLiteral("edited")).toBool())
                edited.insert(f.toObject().value(QStringLiteral("key")).toString(),
                              f.toObject().value(QStringLiteral("value")).toString());
        if (!edited.isEmpty()) {
            QJsonArray fields = o.value(QStringLiteral("fields")).toArray();
            for (qsizetype k = 0; k < fields.size(); ++k) {
                QJsonObject f = fields.at(k).toObject();
                const QString key = f.value(QStringLiteral("key")).toString();
                if (edited.contains(key)) {
                    f[QStringLiteral("value")] = edited.value(key);
                    f[QStringLiteral("edited")] = true;
                    fields[k] = f;
                }
            }
            o[QStringLiteral("fields")] = fields;
        }
        objects[i] = o;
    }
}

LayoutSheet sheetFromJson(const QJsonObject &o, double margin)
{
    LayoutSheet s = LayoutSheet::paper(o.value(QStringLiteral("format")).toString(QStringLiteral("A4")),
                                       o.value(QStringLiteral("orientation")).toString());
    // vlastní rozměry (i starý "sheet" bez orientace) mají přednost
    if (o.value(QStringLiteral("width")).toDouble() > 0 && o.value(QStringLiteral("height")).toDouble() > 0) {
        s.width  = o.value(QStringLiteral("width")).toDouble();
        s.height = o.value(QStringLiteral("height")).toDouble();
        s.orientation = s.width > s.height ? QStringLiteral("landscape") : QStringLiteral("portrait");
    }
    s.margin = margin;
    return s;
}

// stránky z předchozího layout.json ("pages", starší "sheet"), jinak jedna stránka `fallback`
std::vector<LayoutSheet> previousPages(const QJsonObject &previous, const LayoutSheet &fallback)
{
    std::vector<LayoutSheet> pages;
    for (const QJsonValue &v : previous.value(QStringLiteral("pages")).toArray())
        pages.push_back(sheetFromJson(v.toObject(), fallback.margin));
    if (pages.empty() && previous.value(QStringLiteral("sheet")).isObject())
        pages.push_back(sheetFromJson(previous.value(QStringLiteral("sheet")).toObject(), fallback.margin));
    if (pages.empty())
        pages.push_back(fallback);
    return pages;
}

QJsonObject sheetToJson(const LayoutSheet &s)
{
    return {
        {"format", s.format}, {"orientation", s.orientation},
        {"width", s.width}, {"height", s.height},
    };
}

} // namespace

LayoutSheet LayoutSheet::paper(const QString &format, const QString &orientation)
{
    // ISO 216, na výšku (šířka × výška)
    static const QHash<QString, QPair<double, double>> sizes = {
        {QStringLiteral("A0"), {841.0, 1189.0}}, {QStringLiteral("A1"), {594.0, 841.0}},
        {QStringLiteral("A2"), {420.0, 594.0}},  {QStringLiteral("A3"), {297.0, 420.0}},
        {QStringLiteral("A4"), {210.0, 297.0}},  {QStringLiteral("A5"), {148.0, 210.0}},
        {QStringLiteral("A6"), {105.0, 148.0}},
    };
    const QString f = format.trimmed().toUpper();
    const auto wh = sizes.value(f, sizes.value(QStringLiteral("A4")));

    LayoutSheet s;
    s.format = sizes.contains(f) ? f : QStringLiteral("A4");
    s.orientation = orientation == QLatin1String("landscape") ? QStringLiteral("landscape")
                                                              : QStringLiteral("portrait");
    const bool landscape = s.orientation == QLatin1String("landscape");
    s.width  = landscape ? wh.second : wh.first;
    s.height = landscape ? wh.first  : wh.second;
    return s;
}

LayoutExporter::FieldValues LayoutExporter::valuesFromVfk(const VfkData &data)
{
    FieldValues v;
    const VfkAuthorChange &a = data.author;

    if (!a.nz.empty()) {
        const VfkNz &nz = a.nz.front();
        if (!nz.cislo_planu.isEmpty())             v[QStringLiteral("cislo_planu")] = nz.cislo_planu;
        if (!nz.vyhotovil.isEmpty())               v[QStringLiteral("vyhotovitel")] = nz.vyhotovil;
        if (!nz.oznaceni_mapoveho_listu.isEmpty()) v[QStringLiteral("mapovy_list")] = nz.oznaceni_mapoveho_listu;
    }
    if (!v.contains(QStringLiteral("vyhotovitel")) && !a.header.jmeno.isEmpty())
        v[QStringLiteral("vyhotovitel")] = a.header.jmeno;

    // ve VFK je jen kód, název musí dodat číselník / uživatel
    if (!a.zpmz.empty() && a.zpmz.front().ku != 0)
        v[QStringLiteral("katastralni_uzemi")] = QString::number(a.zpmz.front().ku);

    return v;
}

QJsonObject LayoutExporter::build(const VfkData &data, const FieldValues &values,
                                  const QJsonObject &previous, const Sheet &sheet,
                                  const QString &sourcePath)
{
    FieldValues fieldValues = valuesFromVfk(data);
    for (auto it = values.cbegin(); it != values.cend(); ++it)
        fieldValues[it.key()] = it.value();

    const auto prev = previousPositions(previous);
    std::vector<LayoutSheet> pages = previousPages(previous, sheet);

    // výkaz výměr dostane vlastní stránku (A4 na výšku), aby nezmenšil kresbu na první
    // stránce – když ho nemá už předchozí layout a stránka 2 ještě není
    // výkaz BPEJ jde na stejnou stránku pod výkaz výměr
    const VymeryData vykaz = VfkTableBuilder::vykazVymer(data);
    const BpejData bpej = VfkTableBuilder::vykazBpej(data);
    const bool needPage2 = (vykaz.valid && !prev.contains(Vymery{}.id))
                           || (bpej.valid && !prev.contains(Bpej{}.id));
    if (needPage2 && pages.size() < 2)
        pages.push_back(LayoutSheet::paper(QStringLiteral("A4"), QStringLiteral("portrait")));
    const int lastPage = int(pages.size()) - 1;

    // pozice objektu: nezamčený z předchozího layoutu (stránka oříznutá na počet
    // stránek), jinak výchozí na první stránce
    auto place = [&](const QString &id, bool locked, double defX, double defY) {
        if (!locked && prev.contains(id)) {
            PrevState p = prev.value(id);
            p.page = std::min(p.page, lastPage);
            return p;
        }
        return PrevState{defX, defY, 0};
    };
    // první stránka – výchozí umístění objektů se počítá na ní
    const LayoutSheet &sheet0 = pages.front();

    QJsonArray objects;

    // popisové pole – v pravém dolním rohu první stránky (na A4 na výšku = dole na střed);
    // "anchor" říká editoru, ať ho při změně formátu stránky přesune do rohu
    const Popispole pp;
    {
        const bool unset = pp.defaultX == 0.0 && pp.defaultY == 0.0;
        const double dx = unset ? sheet0.width - sheet0.margin - pp.width : pp.defaultX;
        const double dy = unset ? sheet0.height - sheet0.margin - pp.height : pp.defaultY;
        const PrevState pos = place(pp.id, pp.locked, dx, dy);
        QJsonObject o = fixedBlock(pp, fieldValues, pos.x, pos.y);
        o[QStringLiteral("page")] = pos.page;
        if (unset)
            o[QStringLiteral("anchor")] = QJsonObject{
                {"h", "right"}, {"v", "bottom"}, {"marginX", sheet0.margin}, {"marginY", sheet0.margin},
            };
        objects.append(o);
    }

    // seznam souřadnic – vlevo nahoře, varianta podle dat
    const SeznamSouradnicData table = VfkTableBuilder::seznamSouradnic(data);
    double tableBottom = sheet0.margin;
    int tablePage = 0;   // spodní hrana seznamu (odhad, poznámku zalamuje editor)
    if (table.mereni) {
        const SeznamSouradnicMereni d;
        const double dx = sheet0.width - sheet0.margin - pp.width;
        const PrevState pos = place(d.id, d.locked, d.defaultX != 0.0 ? d.defaultX : dx,
                                    d.defaultY != 0.0 ? d.defaultY : sheet0.margin);
        const double y = pos.y;
        QJsonObject o = tableBlock(d, table, pos.x, pos.y);
        o[QStringLiteral("page")] = pos.page;
        tablePage = pos.page;
        if (d.showNote) {
            QJsonObject note = textToJson(d.note);
            note[QStringLiteral("gap")] = d.noteGap;
            o[QStringLiteral("note")] = note;
        }
        tableBottom = y + o.value(QStringLiteral("height")).toDouble()
                      + (d.showNote ? d.noteGap + Grafika{}.noteReserve : 0.0);
        objects.append(o);
    } else {
        const SeznamSouradnic d;
        const double dx = sheet0.width - sheet0.margin - pp.width;
        const PrevState pos = place(d.id, d.locked, d.defaultX != 0.0 ? d.defaultX : dx,
                                    d.defaultY != 0.0 ? d.defaultY : sheet0.margin);
        const double y = pos.y;
        QJsonObject o = tableBlock(d, table, pos.x, pos.y);
        o[QStringLiteral("page")] = pos.page;
        tablePage = pos.page;
        tableBottom = y + o.value(QStringLiteral("height")).toDouble();
        objects.append(o);
    }

    if (tablePage != 0)                 // seznam je na jiné stránce → celá první stránka nad popisovým polem
        tableBottom = sheet0.margin;

    // výkaz výměr – vlevo nahoře na druhé stránce (jen když se dá vytvořit)
    const QJsonObject ppObj = objects.first().toObject();
    double areaBottom = ppObj.value(QStringLiteral("y")).toDouble();   // spodní hrana volné plochy pro kresbu
    for (const QString &w : vykaz.warnings)
        qWarning().noquote() << "vymery:" << w;
    int vymeryPage = -1;          // stránka a spodní hrana výkazu výměr (pod něj jde výkaz BPEJ)
    double vymeryBottom = 0.0;
    if (vykaz.valid) {
        const Vymery d;
        const int vPage = std::min(1, lastPage);
        const LayoutSheet &vs = pages[std::size_t(vPage)];
        QJsonObject o = vymeryBlock(d, vykaz, 0.0, 0.0);
        const double dx = d.defaultX != 0.0 ? d.defaultX : vs.width - vs.margin - d.width;
        const double dy = d.defaultY != 0.0 ? d.defaultY : vs.margin;
        PrevState pos = place(d.id, d.locked, dx, dy);
        if (!prev.contains(d.id))
            pos.page = vPage;
        o[QStringLiteral("x")] = round2(pos.x);
        o[QStringLiteral("y")] = round2(pos.y);
        o[QStringLiteral("page")] = pos.page;
        // na první stránce mezi seznamem a popisovým polem → kresba jen nad ním
        if (pos.page == 0 && pos.y > tableBottom && pos.y < areaBottom)
            areaBottom = pos.y;
        vymeryPage = pos.page;
        vymeryBottom = pos.y + o.value(QStringLiteral("height")).toDouble();
        objects.append(o);
    }

    // výkaz BPEJ – pod výkazem výměr, bez něj vlevo nahoře na druhé stránce
    for (const QString &w : bpej.warnings)
        qWarning().noquote() << "bpej:" << w;
    if (bpej.valid) {
        const Bpej d;
        const int bPage = vymeryPage >= 0 ? vymeryPage : std::min(1, lastPage);
        const LayoutSheet &bs = pages[std::size_t(bPage)];
        QJsonObject o = bpejBlock(d, bpej, 0.0, 0.0);
        const double dx = d.defaultX != 0.0 ? d.defaultX : bs.width - bs.margin - d.width;
        const double dy = d.defaultY != 0.0 ? d.defaultY
                        : vymeryPage >= 0 ? vymeryBottom + d.gap : bs.margin;
        PrevState pos = place(d.id, d.locked, dx, dy);
        if (!prev.contains(d.id))
            pos.page = bPage;
        o[QStringLiteral("x")] = round2(pos.x);
        o[QStringLiteral("y")] = round2(pos.y);
        o[QStringLiteral("page")] = pos.page;
        if (pos.page == 0 && pos.y > tableBottom && pos.y < areaBottom)
            areaBottom = pos.y;
        objects.append(o);
    }

    // grafické znázornění – volné místo mezi seznamem souřadnic a popisovým polem
    const DrawingData drawing = VfkDrawingBuilder::build(data);
    for (const QString &w : drawing.warnings)
        qWarning().noquote() << "drawing:" << w;
    if (drawing.valid) {
        const Grafika g;
        const double ppTop = areaBottom;   // popisové pole, případně výkaz výměr nad ním
        const double areaTop = tableBottom + g.gap;
        const double areaW = g.maxWidth  > 0.0 ? g.maxWidth  : sheet0.width - 2.0 * sheet0.margin;
        const double areaH = g.maxHeight > 0.0 ? g.maxHeight
                                               : std::max(g.minHeight, ppTop - g.gap - areaTop);
        const int scale = g.fixedScale > 0 ? g.fixedScale : chooseScale(g.scales, drawing.maxY - drawing.minY, drawing.maxX - drawing.minX,
                                      areaW - 2.0 * g.padding, areaH - 2.0 * g.padding);

        QJsonObject o = drawingBlock(g, drawing, scale, 0.0, 0.0);
        const double w = o.value(QStringLiteral("width")).toDouble();
        const double h = o.value(QStringLiteral("height")).toDouble();
        // na střed volné plochy
        const double dx = g.defaultX != 0.0 ? g.defaultX : (sheet0.width - w) / 2.0;
        const double dy = g.defaultY != 0.0 ? g.defaultY : areaTop + std::max(0.0, (areaH - h) / 2.0);
        const PrevState pos = place(g.id, g.locked, dx, dy);
        o[QStringLiteral("x")] = round2(pos.x);
        o[QStringLiteral("y")] = round2(pos.y);
        o[QStringLiteral("page")] = pos.page;
        objects.append(o);
    }

    keepUserEdits(objects, previous);

    QJsonArray pagesJson;
    for (const LayoutSheet &p : pages)
        pagesJson.append(sheetToJson(p));

    return {
        {"version", 1},
        {"source", QJsonObject{
             {"vfk", sourcePath},
             {"exported", QDateTime::currentDateTime().toString(Qt::ISODate)},
         }},
        {"pages", pagesJson},
        {"styles", QJsonObject{
             {"lines", QJsonObject{{"thin", pp.thinLine}, {"medium", pp.mediumLine}}},
             {"mapSigns", mapSignsToJson(MapoveZnacky{})},
         }},
        {"objects", objects},
    };
}

bool LayoutExporter::exportLayout(const VfkData &data, const QString &filePath,
                                  const FieldValues &values, const Sheet &sheet,
                                  const QString &sourcePath)
{
    QJsonObject previous;
    {
        QFile in(filePath);
        if (in.open(QIODevice::ReadOnly))
            previous = QJsonDocument::fromJson(in.readAll()).object();
    }

    const QJsonObject root = build(data, values, previous, sheet, sourcePath);

    QFile out(filePath);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        qWarning() << "Could not write file:" << filePath;
        return false;
    }
    out.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return true;
}
