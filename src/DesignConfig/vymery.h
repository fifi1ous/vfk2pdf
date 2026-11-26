#ifndef VYMERY_H
#define VYMERY_H

#include <QString>
#include <vector>

#include "popispole.h"   // HAlign, VAlign, PopisPoleLine (Weight), PopisPoleText

// Výkaz dosavadního a nového stavu údajů katastru nemovitostí („výkaz výměr“).
//
// Rozměry převzaty z GPvykaz.xls (List1, oblast A1:S7 = hlavička, od řádku 8 data),
// šířka přepočtena na 179.7 mm (= šířka popisového pole). Vzhled dat podle vzoru
// z PDF: data patkovým písmem, čárkované dělení ha | m² | m², zlomková čára
// u typu stavby, součtový řádek a poznámky pod tabulkou.
// Všechny rozměry v mm, počátek [0,0] = levý horní roh bloku, osa y dolů, písmo v pt.
//
// Hlavička = pevné čáry + pevné texty.
// Data     = záznamy (řádky) pod sebou od rowsTop po rowHeight. Každý záznam má dvě
//            poloviny (horní / spodní) – viz VymeryCell.

// Čára s volitelným čárkováním (oddělení ha | m² | m²).
struct VymeryLine
{
    double x1, y1, x2, y2;
    PopisPoleLine::Weight weight;
    bool dashed = false;
};

// Svislá čára sloupce v datové části – vede od spodku hlavičky po poslední záznam.
struct VymeryColumnLine
{
    double x;
    PopisPoleLine::Weight weight;
    bool dashed = false;
};

// Vodorovný úsek [x1, x2] – pro čáry mezi záznamy.
struct VymerySpan
{
    double x1, x2;
};

// Jedna buňka záznamu v pásu [x, x + width].
//
// - jen `key` (keyBottom prázdné)         → hodnota svisle na střed záznamu
// - `key` + `keyBottom`                     → horní hodnota v horní polovině, spodní ve spodní
//   (je-li spodní hodnota prázdná, horní jde na střed – „zahrada“ vs. „orná půda / …“)
// - `fraction = true` a obě hodnoty vyplněné → mezi nimi krátká čára („č.p. / rod.dům“)
struct VymeryCell
{
    QString key;
    double  x;
    double  width;
    HAlign  hAlign    = HAlign::Center;
    QString keyBottom = {};
    bool    fraction  = false;
};

struct Vymery
{
    // --- obecné ---
    QString id         = QStringLiteral("vymery");
    double  width      = 179.7;   // mm
    QString headerFont = QStringLiteral("Arial");             // hlavička (jako v .xls)
    QString dataFont   = QStringLiteral("Times New Roman");   // data a poznámky (jako ve vzoru PDF)
    double  padding    = 0.5;     // vnitřní odsazení textu od čar, mm

    // --- čáry ---
    double thinLine   = 0.25;
    double mediumLine = 0.50;
    double dashLength = 0.8;      // čárkovaná čára: délka čárky
    double dashGap    = 0.6;      //                 mezera

    // --- umístění na listu ---
    bool   locked   = false;      // v editoru půjde přesunout
    double defaultX = 0.0;
    double defaultY = 0.0;

    // --- záznamy ---
    double rowsTop        = 25.4;   // y prvního záznamu (= spodek hlavičky)
    double rowHeight      = 5.3;    // výška záznamu (2 řádky .xls po 2.65 mm)
    double fontSize       = 8;      // hodnota přes celý záznam
    double fontSizeTop    = 8;      // horní hodnota dělené buňky (druh pozemku, typ stavby)
    double fontSizeBottom = 7;      // spodní hodnota dělené buňky (způsob využití)
    double fractionInset  = 1.0;    // zlomková čára je o tolik mm kratší z každé strany buňky
    double maxHeight      = 0.0;    // 0 = bez omezení; jinak editor rozdělí blok na pokračování
    bool   repeatHeader   = true;   // hlavička i na pokračování

    // --- čáry mezi záznamy ---
    // mezi díly téhož nového pozemku – jen v části „Porovnání se stavem evidence…“
    std::vector<VymerySpan> rowLines   = { { 115.3, 179.7 } };
    // při změně dosavadního pozemku – přes celou šířku
    std::vector<VymerySpan> groupLines = { { 0.0, 179.7 } };
    // nad součtovým řádkem – přes celou šířku
    std::vector<VymerySpan> sumLines   = { { 0.0, 179.7 } };
    PopisPoleLine::Weight   rowLineWeight = PopisPoleLine::Thin;
    bool bottomLine = false;        // vzor PDF tabulku dole neuzavírá, svislice jen končí

    // --- čáry hlavičky (z okrajů buněk .xls, vnitřní hrany sloučených buněk vynechány) ---
    std::vector<VymeryLine> headerLines = {
        { 0.0, 0.0, 179.7, 0.0, PopisPoleLine::Medium },
        { 0.0, 4.8, 179.7, 4.8, PopisPoleLine::Medium },
        { 0.0, 9.5, 179.7, 9.5, PopisPoleLine::Medium },
        { 115.3, 12.7, 179.7, 12.7, PopisPoleLine::Medium },
        { 32.9, 15.9, 46.9, 15.9, PopisPoleLine::Thin },
        { 79.8, 15.9, 107.9, 15.9, PopisPoleLine::Thin },
        { 12.2, 19.1, 32.9, 19.1, PopisPoleLine::Thin },
        { 59.1, 19.1, 79.8, 19.1, PopisPoleLine::Thin },
        { 115.3, 19.1, 139.1, 19.1, PopisPoleLine::Thin },
        { 149.5, 19.1, 170.2, 19.1, PopisPoleLine::Thin },
        { 0.0, 25.4, 179.7, 25.4, PopisPoleLine::Medium },

        { 0.0, 0.0, 0.0, 25.4, PopisPoleLine::Medium },
        { 12.2, 9.5, 12.2, 25.4, PopisPoleLine::Thin },
        { 20.7, 19.1, 20.7, 25.4, PopisPoleLine::Thin, true },
        { 32.9, 9.5, 32.9, 25.4, PopisPoleLine::Thin },
        { 46.9, 4.8, 46.9, 25.4, PopisPoleLine::Medium },
        { 59.1, 9.5, 59.1, 25.4, PopisPoleLine::Thin },
        { 67.6, 19.1, 67.6, 25.4, PopisPoleLine::Thin, true },
        { 79.8, 9.5, 79.8, 25.4, PopisPoleLine::Thin },
        { 93.8, 9.5, 93.8, 25.4, PopisPoleLine::Thin },
        { 107.9, 9.5, 107.9, 25.4, PopisPoleLine::Thin },
        { 115.3, 9.5, 115.3, 25.4, PopisPoleLine::Medium },
        { 127.2, 19.1, 127.2, 25.4, PopisPoleLine::Thin },
        { 139.1, 12.7, 139.1, 25.4, PopisPoleLine::Thin },
        { 149.5, 12.7, 149.5, 25.4, PopisPoleLine::Thin },
        { 158.0, 19.1, 158.0, 25.4, PopisPoleLine::Thin, true },
        { 170.2, 12.7, 170.2, 25.4, PopisPoleLine::Thin },
        { 179.7, 0.0, 179.7, 25.4, PopisPoleLine::Medium },
    };

    // --- pevné texty hlavičky (písmo headerFont) ---
    std::vector<PopisPoleText> header = {
        { 0.0, 0.0, 179.7, 4.8, QStringLiteral("VÝKAZ DOSAVADNÍHO A NOVÉHO STAVU ÚDAJŮ KATASTRU NEMOVITOSTÍ"), 9, true, HAlign::Center, VAlign::Center },  // A1:S1
        { 0.0, 4.8, 46.9, 4.7, QStringLiteral("Dosavadní stav"), 9, true, HAlign::Center, VAlign::Center },  // A2:E2
        { 46.9, 4.8, 132.8, 4.7, QStringLiteral("Nový stav"), 9, true, HAlign::Center, VAlign::Center },  // F2:S2

        // dosavadní stav
        { 0.0, 9.5, 12.2, 15.9, QStringLiteral("Označení pozemku parc. číslem"), 6, false, HAlign::Center, VAlign::Top },  // A3:A7
        { 12.2, 9.5, 20.7, 9.6, QStringLiteral("Výměra parcely"), 6, false, HAlign::Center, VAlign::Top },  // B3:D5
        { 12.2, 19.1, 8.5, 6.3, QStringLiteral("ha"), 7, false, HAlign::Center, VAlign::Center },  // B6:B7
        { 20.7, 19.1, 12.2, 6.3, QStringLiteral("m²"), 7, false, HAlign::Center, VAlign::Center },  // C6:D7
        { 32.9, 9.5, 14.0, 6.4, QStringLiteral("Druh pozemku"), 6, false, HAlign::Center, VAlign::Top },  // E3:E4
        { 32.9, 15.9, 14.0, 9.5, QStringLiteral("Způsob využití"), 6, false, HAlign::Center, VAlign::Top },  // E5:E7

        // nový stav
        { 46.9, 9.5, 12.2, 15.9, QStringLiteral("Označení pozemku parc. číslem"), 6, false, HAlign::Center, VAlign::Top },  // F3:F7
        { 59.1, 9.5, 20.7, 9.6, QStringLiteral("Výměra parcely"), 6, false, HAlign::Center, VAlign::Top },  // G3:I5
        { 59.1, 19.1, 8.5, 6.3, QStringLiteral("ha"), 7, false, HAlign::Center, VAlign::Center },  // G6:G7
        { 67.6, 19.1, 12.2, 6.3, QStringLiteral("m²"), 7, false, HAlign::Center, VAlign::Center },  // H6:I7
        { 79.8, 9.5, 14.0, 6.4, QStringLiteral("Druh pozemku"), 6, false, HAlign::Center, VAlign::Top },  // J3:J4
        { 79.8, 15.9, 14.0, 9.5, QStringLiteral("Způsob využití"), 6, false, HAlign::Center, VAlign::Top },  // J5:J7
        { 93.8, 9.5, 14.1, 6.4, QStringLiteral("Typ stavby"), 6, false, HAlign::Center, VAlign::Top },  // K3:K4
        { 93.8, 15.9, 14.1, 9.5, QStringLiteral("Způsob využití"), 6, false, HAlign::Center, VAlign::Top },  // K5:K7
        { 107.9, 9.5, 7.4, 15.9, QStringLiteral("Způs. určení výměr"), 6, false, HAlign::Center, VAlign::Top },  // L3:L7

        // porovnání se stavem evidence právních vztahů
        { 115.3, 9.5, 64.4, 3.2, QStringLiteral("Porovnání se stavem evidence právních vztahů"), 6, true, HAlign::Center, VAlign::Top },  // M3:S3
        { 115.3, 12.7, 23.8, 6.4, QStringLiteral("Díl přechází z pozemku označeného v"), 6, false, HAlign::Center, VAlign::Top },  // M4:N5
        { 115.3, 19.1, 11.9, 6.3, QStringLiteral("katastru nemovitostí"), 6, false, HAlign::Center, VAlign::Top },  // M6:M7
        { 127.2, 19.1, 11.9, 6.3, QStringLiteral("dřívější poz. evidenci"), 6, false, HAlign::Center, VAlign::Top },  // N6:N7
        { 139.1, 12.7, 10.4, 12.7, QStringLiteral("Číslo listu vlastnictví"), 6, false, HAlign::Center, VAlign::Top },  // O4:O7
        { 149.5, 12.7, 20.7, 6.4, QStringLiteral("Výměra dílu"), 6, false, HAlign::Center, VAlign::Top },  // P4:R5
        { 149.5, 19.1, 8.5, 6.3, QStringLiteral("ha"), 7, false, HAlign::Center, VAlign::Center },  // P6:P7
        { 158.0, 19.1, 12.2, 6.3, QStringLiteral("m²"), 7, false, HAlign::Center, VAlign::Center },  // Q6:R7
        { 170.2, 12.7, 9.5, 12.7, QStringLiteral("Označení dílu"), 6, false, HAlign::Center, VAlign::Top },  // S4:S7
    };

    // --- svislé čáry datové části (z okrajů buněk řádku 9 .xls) ---
    std::vector<VymeryColumnLine> columnLines = {
        { 0.0,   PopisPoleLine::Medium },
        { 12.2,  PopisPoleLine::Thin },
        { 20.7,  PopisPoleLine::Thin, true },
        { 26.8,  PopisPoleLine::Thin, true },
        { 32.9,  PopisPoleLine::Thin },
        { 46.9,  PopisPoleLine::Medium },
        { 59.1,  PopisPoleLine::Thin },
        { 67.6,  PopisPoleLine::Thin, true },
        { 73.7,  PopisPoleLine::Thin, true },
        { 79.8,  PopisPoleLine::Thin },
        { 93.8,  PopisPoleLine::Thin },
        { 107.9, PopisPoleLine::Thin },
        { 115.3, PopisPoleLine::Medium },
        { 127.2, PopisPoleLine::Thin },
        { 139.1, PopisPoleLine::Thin },
        { 149.5, PopisPoleLine::Thin },
        { 158.0, PopisPoleLine::Thin, true },
        { 164.1, PopisPoleLine::Thin, true },
        { 170.2, PopisPoleLine::Thin },
        { 179.7, PopisPoleLine::Medium },
    };

    // --- buňky záznamu (písmo dataFont) ---
    // Výměra je rozdělená do tří sloupců: ha | stovky m² | jednotky m² (568 m² → "", "5", "68";
    // 12 345 m² → "1", "23", "45"). Rozdělení a doplnění nul dělá VfkTableBuilder.
    std::vector<VymeryCell> cells = {
        // dosavadní stav
        { QStringLiteral("dos_parcela"),    0.0,   12.2, HAlign::Right },
        { QStringLiteral("dos_odkaz"),      12.2,  8.5,  HAlign::Left },    // odkaz na poznámku, např. "*1)" (rozdíl součtů → v součtovém řádku)
        { QStringLiteral("dos_vymera_ha"),  12.2,  8.5,  HAlign::Right },
        { QStringLiteral("dos_vymera_m2h"), 20.7,  6.1,  HAlign::Right },
        { QStringLiteral("dos_vymera_m2"),  26.8,  6.1,  HAlign::Right },
        { QStringLiteral("dos_druh"),       32.9,  14.0, HAlign::Center, QStringLiteral("dos_vyuziti") },

        // nový stav
        { QStringLiteral("nov_parcela"),    46.9,  12.2, HAlign::Right },
        { QStringLiteral("nov_odkaz"),      59.1,  8.5,  HAlign::Left },
        { QStringLiteral("nov_vymera_ha"),  59.1,  8.5,  HAlign::Right },
        { QStringLiteral("nov_vymera_m2h"), 67.6,  6.1,  HAlign::Right },
        { QStringLiteral("nov_vymera_m2"),  73.7,  6.1,  HAlign::Right },
        { QStringLiteral("nov_druh"),       79.8,  14.0, HAlign::Center, QStringLiteral("nov_vyuziti") },
        { QStringLiteral("typ_stavby"),     93.8,  14.1, HAlign::Center, QStringLiteral("stavba_vyuziti"), true },
        { QStringLiteral("zpusob_urceni"),  107.9, 7.4,  HAlign::Center },

        // porovnání se stavem evidence právních vztahů (jeden záznam = jeden díl)
        { QStringLiteral("dil_z_kn"),       115.3, 11.9, HAlign::Right },
        { QStringLiteral("dil_z_pk"),       127.2, 11.9, HAlign::Center },
        { QStringLiteral("lv"),             139.1, 10.4, HAlign::Center },
        { QStringLiteral("dil_vymera_ha"),  149.5, 8.5,  HAlign::Right },
        { QStringLiteral("dil_vymera_m2h"), 158.0, 6.1,  HAlign::Right },
        { QStringLiteral("dil_vymera_m2"),  164.1, 6.1,  HAlign::Right },
        { QStringLiteral("dil_oznaceni"),   170.2, 9.5,  HAlign::Center },
    };

    // --- součtový řádek ---
    // Používá stejné buňky (dos_vymera_*, nov_vymera_*); ostatní zůstanou prázdné.
    // Liší-li se součty zaokrouhlením (ZUV 2: max. 2 m²), dostane součtový řádek
    // dos_odkaz = "*1)" a pod tabulku se přidá poznámka.
    bool showSum = true;

    // --- poznámky pod tabulkou ("*1) Rozdíl +1 m2 vzniklý zaokrouhlením …") ---
    // Každá poznámka = jeden odstavec pod předchozím; y a výšku dopočítá editor podle zalomení.
    double        notesGap = 1.5;   // mezera mezi koncem tabulky a první poznámkou
    PopisPoleText note = {
        0.0, 0.0, 179.7, 0.0, QString(), 10, false, HAlign::Left, VAlign::Top
    };
    QString notesTitle = QStringLiteral("Poznámky:");   // nad poznámkami; prázdné = bez nadpisu

    // Šablony poznámky k rozdílu součtů (doplní VfkTableBuilder přes QString::arg):
    //   %1 = odkaz ("*1)"), %2 = rozdíl se znaménkem ("+1", "−9"), %3 = čísla dosavadních parcel
    // ZUV 2 – rozdíl jen ze zaokrouhlení, nejvýše 2 m²
    QString noteZaokrouhleni = QStringLiteral(
        "%1 Rozdíl %2 m2 vzniklý zaokrouhlením výměr (bod 14.6 přílohy katastrální vyhlášky) "
        "u dosavadní parcely č. %3");
    // ZUV 0 – rozdíl v mezní odchylce
    QString noteMezniOdchylka = QStringLiteral(
        "%1 Rozdíl %2 m2 mezi součtem výměr dílů dosavadních parcel vstupujících do nového stavu "
        "a součtem výměr parcel nového stavu je menší než hodnota mezní odchylky podle bodu 14.10 "
        "přílohy katastrální vyhlášky.");
};

#endif // VYMERY_H
