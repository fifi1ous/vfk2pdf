#ifndef SEZNAMSOURADNIC_H
#define SEZNAMSOURADNIC_H

#include <QChar>
#include <QString>
#include <vector>

#include "popispole.h"   // HAlign, VAlign, PopisPoleText

// Seznam souřadnic (S-JTSK) – dvě varianty vzhledu.
//
//   SeznamSouradnic        – SOBR a SPOL se neliší: jen souřadnice pro zápis do KN
//   SeznamSouradnicMereni  – aspoň jeden bod má SPOL ≠ SOBR: navíc sloupce
//                            „Souřadnice určené měřením“ a poznámka pod seznamem
//
// Kterou variantu použít, rozhoduje VfkTableBuilder::seznamSouradnic().
// Rozměry podle vzoru ČÚZK; čáry tabulky se nekreslí, vzor slouží jen pro texty.
// Všechny rozměry v mm, počátek [0,0] = levý horní roh bloku, osa y dolů, písmo v pt.
//
// Hlavička = pevné texty (PopisPoleText jako v popisovém poli).
// Data     = sloupce (ListColumn); řádky se skládají pod sebe od rowsTop po rowHeight.

// Jeden sloupec dat: text řádku pod klíčem `key` v pásu [x, x + width].
struct ListColumn
{
    QString key;
    double  x;
    double  width;
    HAlign  hAlign   = HAlign::Left;
    double  fontSize = 10;
    bool    bold     = false;
};

// ---------------------------------------------------------------------------
// Varianta 1: bez souřadnic určených měřením
// ---------------------------------------------------------------------------
struct SeznamSouradnic
{
    // --- obecné ---
    QString id    = QStringLiteral("seznam_souradnic");
    double  width = 132.0;   // mm
    QString font  = QStringLiteral("Times New Roman");

    // --- umístění na listu ---
    bool   locked   = false;   // v editoru půjde přesunout
    double defaultX = 0.0;
    double defaultY = 0.0;

    // --- řádky ---
    double rowsTop      = 24.0;   // y prvního řádku dat (pod hlavičkou)
    double rowHeight    = 4.0;    // rozteč řádků
    double maxHeight    = 0.0;    // 0 = bez omezení; jinak editor rozdělí blok na pokračování
    bool   repeatHeader = true;   // hlavička i na pokračování

    // --- hlavička ---
    std::vector<PopisPoleText> header = {
        { 0.0, 0.0, 132.0, 6.0, QStringLiteral("Seznam souřadnic (S-JTSK)"), 12, false, HAlign::Center, VAlign::Top },

        { 0.0, 8.0, 17.0, 5.0, QStringLiteral("Číslo"), 10, true, HAlign::Center, VAlign::Top },
        { 0.0, 13.5, 17.0, 5.0, QStringLiteral("bodu"), 10, true, HAlign::Center, VAlign::Top },

        { 17.5, 8.0, 52.0, 5.0, QStringLiteral("Souřadnice pro zápis do KN"), 10, true, HAlign::Left, VAlign::Top },
        { 17.5, 13.5, 16.0, 5.0, QStringLiteral("Y"), 10, true, HAlign::Center, VAlign::Top },
        { 36.0, 13.5, 19.5, 5.0, QStringLiteral("X"), 10, true, HAlign::Center, VAlign::Top },
        { 57.0, 13.5, 13.0, 5.0, QStringLiteral("Kód"), 10, true, HAlign::Center, VAlign::Top },
        { 57.0, 18.5, 13.0, 5.0, QStringLiteral("kvality"), 10, true, HAlign::Center, VAlign::Top },

        { 72.0, 13.5, 60.0, 5.0, QStringLiteral("Poznámka"), 10, true, HAlign::Left, VAlign::Top },
    };

    // --- sloupce dat ---
    std::vector<ListColumn> columns = {
        { QStringLiteral("cislo"),    0.5,  16.0, HAlign::Left },
        { QStringLiteral("y"),        17.5, 16.0, HAlign::Right },
        { QStringLiteral("x"),        36.0, 19.5, HAlign::Right },
        { QStringLiteral("kk"),       57.0, 13.0, HAlign::Center },
        { QStringLiteral("poznamka"), 72.0, 60.0, HAlign::Left },
    };
};

// ---------------------------------------------------------------------------
// Varianta 2: se souřadnicemi určenými měřením (SPOL ≠ SOBR)
// ---------------------------------------------------------------------------
struct SeznamSouradnicMereni
{
    // --- obecné ---
    QString id    = QStringLiteral("seznam_souradnic");   // stejné id → pozice se zachová i při změně varianty
    double  width = 179.7;   // mm (= šířka popisového pole)
    QString font  = QStringLiteral("Times New Roman");

    // --- umístění na listu ---
    bool   locked   = false;
    double defaultX = 0.0;
    double defaultY = 0.0;

    // --- řádky ---
    double rowsTop      = 24.0;
    double rowHeight    = 4.0;
    double maxHeight    = 0.0;
    bool   repeatHeader = true;

    // --- hlavička ---
    std::vector<PopisPoleText> header = {
        { 0.0, 0.0, 179.7, 6.0, QStringLiteral("Seznam souřadnic (S-JTSK)"), 12, false, HAlign::Center, VAlign::Top },

        { 0.0, 8.0, 17.0, 5.0, QStringLiteral("Číslo"), 10, true, HAlign::Center, VAlign::Top },
        { 0.0, 13.5, 17.0, 5.0, QStringLiteral("bodu"), 10, true, HAlign::Center, VAlign::Top },

        { 17.5, 8.0, 52.0, 5.0, QStringLiteral("Souřadnice pro zápis do KN"), 10, true, HAlign::Left, VAlign::Top },
        { 17.5, 13.5, 16.0, 5.0, QStringLiteral("Y"), 10, true, HAlign::Center, VAlign::Top },
        { 36.0, 13.5, 19.5, 5.0, QStringLiteral("X"), 10, true, HAlign::Center, VAlign::Top },
        { 57.0, 13.5, 13.0, 5.0, QStringLiteral("Kód"), 10, true, HAlign::Center, VAlign::Top },
        { 57.0, 18.5, 13.0, 5.0, QStringLiteral("kvality"), 10, true, HAlign::Center, VAlign::Top },

        { 71.0, 8.0, 60.0, 5.0, QStringLiteral("Souřadnice určené měřením"), 10, true, HAlign::Left, VAlign::Top },
        { 71.0, 13.5, 16.0, 5.0, QStringLiteral("Y"), 10, true, HAlign::Center, VAlign::Top },
        { 89.0, 13.5, 20.0, 5.0, QStringLiteral("X"), 10, true, HAlign::Center, VAlign::Top },

        { 111.0, 13.5, 68.7, 5.0, QStringLiteral("Poznámka"), 10, true, HAlign::Left, VAlign::Top },
    };

    // --- sloupce dat ---
    std::vector<ListColumn> columns = {
        { QStringLiteral("cislo"),    0.5,   16.0, HAlign::Left },
        { QStringLiteral("y"),        17.5,  16.0, HAlign::Right },
        { QStringLiteral("x"),        36.0,  19.5, HAlign::Right },
        { QStringLiteral("kk"),       57.0,  13.0, HAlign::Center },
        { QStringLiteral("y_mer"),    71.0,  16.0, HAlign::Right },   // prázdné, když SPOL = SOBR
        { QStringLiteral("x_mer"),    89.0,  20.0, HAlign::Right },   // prázdné, když SPOL = SOBR
        { QStringLiteral("poznamka"), 111.0, 68.7, HAlign::Left },
    };

    // --- poznámka pod seznamem (noteGap mm pod posledním řádkem) ---
    bool          showNote = true;
    double        noteGap  = 1.0;
    PopisPoleText note = {
        0.0, 0.0, 179.7, 0.0,   // y a výšku dopočítá editor podle počtu řádků a zalomení
        QStringLiteral("Souřadnice bodů na dosavadní hranici pozemku určené měřením v terénu budou pro zápis "
                       "do katastru nemovitostí upraveny podle dosavadního určení hranice lomovými body "
                       "s kódem charakteristiky kvality souřadnic vyšším než 3. Důvodem je nerealizované "
                       "zpřesnění této hranice, ke kterému je nutné doložit listinu prokazující shodu "
                       "vlastníků na jejím průběhu [§ 50 odst. 1 písm. a) katastrálního zákona]."),
        10, false, HAlign::Justify, VAlign::Top
    };
};

#endif // SEZNAMSOURADNIC_H
