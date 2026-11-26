#ifndef LAYOUTEXPORTER_H
#define LAYOUTEXPORTER_H

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>

#include "structures.h"

// Zapisuje layout.json – vstup HTML editoru (editor/layout2pdf.html),
// který kreslí náhled a výsledné PDF.
//
// layout.json
//   version, source { vfk, exported }
//   sheet   { format, width, height }                      – mm
//   styles  { lines { thin, medium } }                     – mm
//   objects [ FixedBlock | TableBlock ]
//
// Všechny pozice jsou v mm, počátek = levý horní roh listu, osa y dolů.
// Každý objekt má stálé "id"; když cílový soubor už existuje, převezmou
// se z něj pozice (x, y) nezamčených objektů, takže opakovaný export
// zachová, co uživatel v editoru přesunul.
// list plánu, mm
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

    // hodnoty polí popisového pole (klíč -> text); přepisují
    // hodnoty odvozené z VFK (cislo_planu, vyhotovitel, ...)
    using FieldValues = QHash<QString, QString>;

    static QJsonObject build(const VfkData &data,
                             const FieldValues &values = {},
                             const QJsonObject &previous = {},
                             const Sheet &sheet = Sheet{},
                             const QString &sourcePath = QString());

    // build() + zápis souboru (nejdřív načte předchozí soubor, viz výše)
    static bool exportLayout(const VfkData &data, const QString &filePath,
                             const FieldValues &values = {},
                             const Sheet &sheet = Sheet{},
                             const QString &sourcePath = QString());

    // hodnoty polí, které lze vyčíst z VFK
    static FieldValues valuesFromVfk(const VfkData &data);
};

#endif // LAYOUTEXPORTER_H
