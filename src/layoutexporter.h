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
//   pages   [ { format, orientation, width, height } ]     – mm, A1–A4 na výšku / na šířku
//   styles  { lines { thin, medium }, mapSigns }           – mm
//   objects [ FixedBlock | TableBlock | VymeryBlock | BpejBlock | Drawing ]          – každý s "page" (index do pages)
//
// Všechny pozice jsou v mm, počátek = levý horní roh své stránky, osa y dolů.
// Každý objekt má stálé "id"; když cílový soubor už existuje, převezmou
// se z něj stránky (formát, orientace) a u nezamčených objektů pozice
// (x, y, page), takže opakovaný export zachová, co uživatel v editoru
// nastavil. Zamčené objekty s "anchor" (popisové pole) se umístí ke
// svému rohu stránky podle jejího formátu.
// Převezmou se i úpravy z editoru: posunuté popisky grafického znázornění
// ("labelOffsets"), jeho měřítko a okno ("viewEdited") a hodnoty polí označené "edited": true (mají přednost
// před hodnotami z VFK i z parametru `values`).
//
// Starší soubory s jedním "sheet" místo "pages" se načtou jako jedna stránka.
// stránka (list) plánu, mm
struct LayoutSheet
{
    QString format      = QStringLiteral("A4");
    QString orientation = QStringLiteral("portrait");   // "portrait" | "landscape"
    double  width  = 210.0;
    double  height = 297.0;
    double  margin = 15.0;

    // list formátu A0–A6 (ISO 216) v dané orientaci; neznámý formát → A4
    static LayoutSheet paper(const QString &format,
                             const QString &orientation = QStringLiteral("portrait"));
};

class LayoutExporter
{
public:
    using Sheet = LayoutSheet;

    // hodnoty polí popisového pole (klíč -> text); přepisují
    // hodnoty odvozené z VFK (cislo_planu, vyhotovitel, ...)
    using FieldValues = QHash<QString, QString>;

    // sheet = první stránka, když předchozí layout žádné stránky nemá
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
