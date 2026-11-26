#include "layoutexporter.h"

#include <QDateTime>
#include <QDebug>
#include <QFile>
#include <QJsonDocument>
#include <cmath>

#include "DesignConfig/popispole.h"
#include "DesignConfig/seznamsouradnic.h"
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
        // without the note – the editor adds it (it depends on text wrapping)
        {"height", round2(d.rowsTop + d.rowHeight * double(table.rows.size()))},
        {"font", d.font}, {"padding", 0.5},
        {"rowsTop", d.rowsTop}, {"rowHeight", d.rowHeight},
        {"maxHeight", d.maxHeight}, {"repeatHeader", d.repeatHeader},
        {"header", header}, {"columns", columns}, {"rows", rows},
    };
}

// id -> {x, y} of the objects in the previous layout.json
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

    // only the code is in the VFK, the name has to come from a číselník / the user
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

    // popisové pole – bottom of the sheet, centred
    const Popispole pp;
    {
        const bool unset = pp.defaultX == 0.0 && pp.defaultY == 0.0;
        const double dx = unset ? (sheet.width - pp.width) / 2.0 : pp.defaultX;
        const double dy = unset ? sheet.height - sheet.margin - pp.height : pp.defaultY;
        const auto [x, y] = place(pp.id, pp.locked, dx, dy);
        objects.append(fixedBlock(pp, fieldValues, x, y));
    }

    // seznam souřadnic – top left, the variant follows the data
    const SeznamSouradnicData table = VfkTableBuilder::seznamSouradnic(data);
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
        objects.append(o);
    } else {
        const SeznamSouradnic d;
        const double dx = (sheet.width - pp.width) / 2.0;
        const auto [x, y] = place(d.id, d.locked, d.defaultX != 0.0 ? d.defaultX : dx,
                                  d.defaultY != 0.0 ? d.defaultY : sheet.margin);
        objects.append(tableBlock(d, table, x, y));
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
