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
#include "DesignConfig/seznamsouradnic.h"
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
            {"sign", signOf(s)}, {"aboveText", s.textIndex},
            {"src", s.source}, {"kind", s.kind}, {"typppd", double(s.typppd)},
            {"y", s.y}, {"x", s.x}, {"angle", s.angle}, {"state", toString(s.state)},
        });

    return {
        {"id", d.id}, {"type", "Drawing"}, {"locked", d.locked},
        {"x", round2(x)}, {"y", round2(y)}, {"width", w}, {"height", h},
        {"font", d.font},
        // S-JTSK → mm objektu: x = offset + (y0 − Y)·1000/scale, y = offset + (X − x0)·1000/scale
        {"view", QJsonObject{
             {"scale", scale}, {"y0", dd.maxY}, {"x0", dd.minX}, {"offset", d.padding},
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
        lineTypes[t.druh] = QJsonObject{{"name", t.nazev}, {"dash", dash}};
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

// id -> {x, y} objektů v předchozím layout.json
QHash<QString, QPair<double, double>> previousPositions(const QJsonObject &previous)
{
    QHash<QString, QPair<double, double>> out;
    for (const QJsonValue &v : previous.value(QStringLiteral("objects")).toArray()) {
        const QJsonObject o = v.toObject();
        if (o.contains(QStringLiteral("id")) && o.contains(QStringLiteral("x")) && o.contains(QStringLiteral("y")))
            out.insert(o.value(QStringLiteral("id")).toString(),
                       {o.value(QStringLiteral("x")).toDouble(), o.value(QStringLiteral("y")).toDouble()});
    }
    return out;
}

} // namespace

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
    auto place = [&](const QString &id, bool locked, double defX, double defY) {
        if (!locked && prev.contains(id))
            return prev.value(id);
        return qMakePair(defX, defY);
    };

    QJsonArray objects;

    // popisové pole – dole na listu, na střed
    const Popispole pp;
    {
        const bool unset = pp.defaultX == 0.0 && pp.defaultY == 0.0;
        const double dx = unset ? (sheet.width - pp.width) / 2.0 : pp.defaultX;
        const double dy = unset ? sheet.height - sheet.margin - pp.height : pp.defaultY;
        const auto [x, y] = place(pp.id, pp.locked, dx, dy);
        objects.append(fixedBlock(pp, fieldValues, x, y));
    }

    // seznam souřadnic – vlevo nahoře, varianta podle dat
    const SeznamSouradnicData table = VfkTableBuilder::seznamSouradnic(data);
    double tableBottom = sheet.margin;   // spodní hrana seznamu (odhad, poznámku zalamuje editor)
    if (table.mereni) {
        const SeznamSouradnicMereni d;
        const double dx = (sheet.width - pp.width) / 2.0;
        const auto [x, y] = place(d.id, d.locked, d.defaultX != 0.0 ? d.defaultX : dx,
                                  d.defaultY != 0.0 ? d.defaultY : sheet.margin);
        QJsonObject o = tableBlock(d, table, x, y);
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
        const double dx = (sheet.width - pp.width) / 2.0;
        const auto [x, y] = place(d.id, d.locked, d.defaultX != 0.0 ? d.defaultX : dx,
                                  d.defaultY != 0.0 ? d.defaultY : sheet.margin);
        const QJsonObject o = tableBlock(d, table, x, y);
        tableBottom = y + o.value(QStringLiteral("height")).toDouble();
        objects.append(o);
    }

    // grafické znázornění – volné místo mezi seznamem souřadnic a popisovým polem
    const DrawingData drawing = VfkDrawingBuilder::build(data);
    for (const QString &w : drawing.warnings)
        qWarning().noquote() << "drawing:" << w;
    if (drawing.valid) {
        const Grafika g;
        const double ppTop = objects.first().toObject().value(QStringLiteral("y")).toDouble();
        const double areaTop = tableBottom + g.gap;
        const double areaW = g.maxWidth  > 0.0 ? g.maxWidth  : sheet.width - 2.0 * sheet.margin;
        const double areaH = g.maxHeight > 0.0 ? g.maxHeight
                                               : std::max(g.minHeight, ppTop - g.gap - areaTop);
        const int scale = g.fixedScale > 0 ? g.fixedScale : chooseScale(g.scales, drawing.maxY - drawing.minY, drawing.maxX - drawing.minX,
                                      areaW - 2.0 * g.padding, areaH - 2.0 * g.padding);

        QJsonObject o = drawingBlock(g, drawing, scale, 0.0, 0.0);
        const double w = o.value(QStringLiteral("width")).toDouble();
        const double h = o.value(QStringLiteral("height")).toDouble();
        // na střed volné plochy
        const double dx = g.defaultX != 0.0 ? g.defaultX : (sheet.width - w) / 2.0;
        const double dy = g.defaultY != 0.0 ? g.defaultY : areaTop + std::max(0.0, (areaH - h) / 2.0);
        const auto [x, y] = place(g.id, g.locked, dx, dy);
        o[QStringLiteral("x")] = round2(x);
        o[QStringLiteral("y")] = round2(y);
        objects.append(o);
    }

    return {
        {"version", 1},
        {"source", QJsonObject{
             {"vfk", sourcePath},
             {"exported", QDateTime::currentDateTime().toString(Qt::ISODate)},
         }},
        {"sheet", QJsonObject{
             {"format", sheet.format}, {"width", sheet.width}, {"height", sheet.height},
         }},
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
