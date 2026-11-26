#ifndef LAYOUTEXPORTER_H
#define LAYOUTEXPORTER_H

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>

#include "structures.h"

// Writes layout.json – the input of the HTML editor (editor/layout2pdf.html),
// which draws the preview and the final PDF.
//
// layout.json
//   version, source { vfk, exported }
//   sheet   { format, width, height }                      – mm
//   styles  { lines { thin, medium } }                     – mm
//   objects [ FixedBlock | TableBlock ]
//
// All positions are in mm, origin = top left corner of the sheet, y down.
// Every object has a stable "id"; when the target file already exists, the
// positions (x, y) of unlocked objects are taken over from it, so re-exporting
// keeps what the user moved in the editor.
// sheet of the plan, mm
struct LayoutSheet
{
    QString format = QStringLiteral("A4");
    double  width  = 210.0;
    double  height = 297.0;
    double  margin = 15.0;
};

class LayoutExporter
{
public:
    using Sheet = LayoutSheet;

    // values of the popisové pole fields (key -> text); they override the
    // values derived from the VFK (cislo_planu, vyhotovitel, ...)
    using FieldValues = QHash<QString, QString>;

    static QJsonObject build(const VfkData &data,
                             const FieldValues &values = {},
                             const QJsonObject &previous = {},
                             const Sheet &sheet = Sheet{},
                             const QString &sourcePath = QString());

    // build() + write the file (reads the previous file first, see above)
    static bool exportLayout(const VfkData &data, const QString &filePath,
                             const FieldValues &values = {},
                             const Sheet &sheet = Sheet{},
                             const QString &sourcePath = QString());

    // field values that can be read from the VFK
    static FieldValues valuesFromVfk(const VfkData &data);
};

#endif // LAYOUTEXPORTER_H
