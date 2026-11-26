#ifndef VFKTABLEBUILDER_H
#define VFKTABLEBUILDER_H

#include <QChar>
#include <QHash>
#include <QMap>
#include <QString>
#include <vector>

#include "structures.h"

// Řádky seznamu souřadnic + volba varianty vzhledu.
struct SeznamSouradnicData
{
    bool mereni = false;                        // true → SeznamSouradnicMereni, false → SeznamSouradnic
    std::vector<QMap<QString, QString>> rows;   // klíče: cislo, y, x, kk, y_mer, x_mer, poznamka
};

struct VymeryData
{
    bool zuv = false;                           // způsob určení výměr is 2 → true otherwise false
    bool difference = false;                    // if zuv is 2 and difference is 1 than true othewise false
    std::vector<QMap<QString, QString>> rows;   // klíče: cislo, y, x, kk, y_mer, x_mer, poznamka
};

class VfkTableBuilder
{
public:
    VfkTableBuilder();

    // Seznam souřadnic ze SOBR a SPOL (VfkData::coordinates).
    //
    // - Body se párují podle (ku, zpmz, tl, cb).
    // - Souřadnice pro zápis do KN = SOBR (bod bez SOBR → SPOL).
    //   Kód kvality = SOBR, když je vyplněný, jinak SPOL.
    // - Souřadnice určené měřením (y_mer, x_mer) se vyplní, když se SPOL liší
    //   od SOBR po zaokrouhlení na cm. Platí-li to pro aspoň jeden bod, mereni = true.
    // - Číslo bodu: body ZPMZ tohoto plánu jen číslem ("7"), ostatní "zpmz-cb" ("44-5").
    //   ZPMZ plánu se bere z VfkData::author.zpmz.
    // - Pořadí: nejdřív body cizích ZPMZ (podle ku, zpmz, cb), pak body tohoto plánu (podle cb).
    //
    // poznamky – poznámka ke každému bodu, klíč = číslo bodu jak je ve sloupci "cislo" (volitelné)
    static SeznamSouradnicData seznamSouradnic(const VfkData &data,
                                               const QHash<QString, QString> &poznamky = {},
                                               QChar decimalSeparator = QLatin1Char(','));

    static VymeryData vykazVymer(const VfkData &data);

};

#endif // VFKTABLEBUILDER_H
