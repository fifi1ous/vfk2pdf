#ifndef POPISPOLE_H
#define POPISPOLE_H

#include <QString>
#include <vector>

// Popisové pole geometrického plánu.
// Všechny rozměry jsou v mm, počátek [0,0] = levý horní roh popisového pole,
// osa y směřuje dolů. Velikost písma v pt.
// Převzato z GP_popis_pole.xlsx (List1, oblast B34:O48).

enum class HAlign { Left, Center, Right, Justify };
enum class VAlign { Top, Center, Bottom };

struct PopisPoleLine
{
    enum Weight { Thin, Medium };
    double x1, y1, x2, y2;
    Weight weight;
};
using Line = PopisPoleLine;

// Pevný text (popisek) – nemění se
struct PopisPoleText
{
    double x, y, w, h;
    QString text;
    double fontSize;
    bool bold;
    HAlign hAlign;
    VAlign vAlign;
};

// Místo pro hodnotu, kterou doplní program (z VFK nebo zadání uživatele)
struct PopisPoleField
{
    QString key;          // klíč, podle kterého se hodnota doplní
    double x, y, w, h;
    double fontSize;
    VAlign vAlign;
    HAlign hAlign = HAlign::Left;
    bool bold = false;
};

struct Popispole
{
    // --- obecné ---
    QString id      = QStringLiteral("popis_pole");
    double  width   = 179.7;   // mm
    double  height  = 85.7;    // mm
    QString font    = QStringLiteral("Times New Roman");
    double  padding = 0.5;     // vnitřní odsazení textu od čar, mm

    // --- tloušťky čar (mm) ---
    double thinLine   = 0.25;
    double mediumLine = 0.50;

    // --- umístění na listu ---
    bool   locked  = true;     // v editoru nepůjde přesunout
    double defaultX = 0.0;     // mm od levého okraje listu (doplnit dle formátu)
    double defaultY = 0.0;     // mm od horního okraje listu

    // --- čáry (sloučené úseky, vnitřní hrany sloučených buněk vynechány) ---
    std::vector<PopisPoleLine> lines = {
        { 0.0, 0.0, 179.7, 0.0, Line::Medium },
        { 51.6, 5.0, 179.7, 5.0, Line::Thin },
        { 51.6, 12.2, 179.7, 12.2, Line::Thin },
        { 51.6, 19.3, 179.7, 19.3, Line::Thin },
        { 51.6, 26.5, 179.7, 26.5, Line::Thin },
        { 0.0, 32.5, 179.7, 32.5, Line::Medium },
        { 0.0, 47.1, 51.6, 47.1, Line::Thin },
        { 0.0, 52.1, 51.6, 52.1, Line::Thin },
        { 0.0, 57.2, 51.6, 57.2, Line::Thin },
        { 0.0, 62.2, 51.6, 62.2, Line::Thin },
        { 0.0, 67.2, 51.6, 67.2, Line::Thin },
        { 0.0, 72.2, 51.6, 72.2, Line::Thin },
        { 0.0, 85.7, 179.7, 85.7, Line::Medium },
        { 0.0, 0.0, 0.0, 85.7, Line::Medium },
        { 51.6, 0.0, 51.6, 85.7, Line::Medium },
        { 115.6, 0.0, 115.6, 85.7, Line::Medium },
        { 179.7, 0.0, 179.7, 85.7, Line::Medium },
    };

    // --- pevné texty ---
    std::vector<PopisPoleText> texts = {
        { 0.0, 0.0, 51.3, 12.2, QStringLiteral("GEOMETRICKÝ PLÁN pro "), 14, true, HAlign::Left, VAlign::Top },  // B34:D35
        { 51.6, 0.0, 62.4, 5.0, QStringLiteral("Geometrický plán ověřil autorizovaný zeměměřický inženýr: "), 6, true, HAlign::Center, VAlign::Top },  // F34:I34
        { 115.6, 0.0, 64.0, 5.0, QStringLiteral("Stejnopis ověřil autorizovaný zeměměřický inženýr: "), 6, true, HAlign::Center, VAlign::Top },  // K34:O34
        { 51.6, 5.0, 16.9, 7.1, QStringLiteral("Jméno, příjmení: "), 6, false, HAlign::Left, VAlign::Top },  // F35:G35
        { 115.6, 5.0, 16.9, 7.1, QStringLiteral("Jméno, příjmení: "), 6, false, HAlign::Left, VAlign::Top },  // K35:L35
        { 51.6, 12.2, 40.5, 7.1, QStringLiteral("Číslo položky rejstříku autorizovaných zeměměřických inženýrů: "), 6, false, HAlign::Left, VAlign::Top },  // F36:H36
        { 115.6, 12.2, 40.5, 7.1, QStringLiteral("Číslo položky rejstříku autorizovaných zeměměřických inženýrů: "), 6, false, HAlign::Left, VAlign::Top },  // K36:M36
        { 51.6, 19.3, 16.9, 7.1, QStringLiteral("Dne: "), 6, false, HAlign::Left, VAlign::Center },  // F37:G37
        { 92.1, 19.3, 22.0, 7.1, QStringLiteral("Číslo: "), 6, false, HAlign::Left, VAlign::Center },  // I37
        { 115.6, 19.3, 16.9, 7.1, QStringLiteral("Dne: "), 6, false, HAlign::Left, VAlign::Center },  // K37:L37
        { 156.1, 19.3, 23.5, 7.1, QStringLiteral("Číslo: "), 6, false, HAlign::Left, VAlign::Center },  // N37:O37
        { 51.6, 26.5, 62.4, 6.1, QStringLiteral("Náležitostmi a přesností odpovídá právním předpisům. "), 6, false, HAlign::Justify, VAlign::Top },  // F38:I38
        { 115.6, 26.5, 64.0, 6.1, QStringLiteral("Tento stejnopis odpovídá geometrickému plánu v elektronické podobě uloženému v dokumentaci katastrálního úřadu. "), 6, false, HAlign::Justify, VAlign::Top },  // K38:O38
        { 0.0, 32.5, 9.3, 4.8, QStringLiteral("Vyhotovitel: "), 8, false, HAlign::Left, VAlign::Bottom },  // B39
        { 51.6, 32.5, 64.0, 53.2, QStringLiteral("Katastrální úřad souhlasí s očíslováním parcel. "), 6, true, HAlign::Center, VAlign::Top },  // F39:J48
        { 115.6, 32.5, 64.0, 53.2, QStringLiteral("Ověření stejnopisu geometrického plánu v listinné podobě. "), 6, true, HAlign::Center, VAlign::Top },  // K39:O48
        { 0.0, 47.1, 16.9, 5.0, QStringLiteral("Číslo plánu: "), 8, false, HAlign::Left, VAlign::Top },  // B42:C42
        { 0.0, 52.1, 9.3, 5.0, QStringLiteral("Okres: "), 8, false, HAlign::Left, VAlign::Bottom },  // B43
        { 0.0, 57.2, 9.3, 5.0, QStringLiteral("Obec: "), 8, false, HAlign::Left, VAlign::Bottom },  // B44
        { 0.0, 62.2, 9.3, 5.0, QStringLiteral("Kat. území: "), 8, false, HAlign::Left, VAlign::Bottom },  // B45
        { 0.0, 67.2, 9.3, 5.0, QStringLiteral("Mapový list: "), 8, false, HAlign::Left, VAlign::Bottom },  // B46
        { 0.0, 72.2, 51.3, 13.5, QStringLiteral("Dosavadním vlastníkům pozemků byla poskytnuta možnost seznámit se v terénu s průběhem navrhovaných nových hranic, které byly označeny předepsaným způsobem: "), 6, false, HAlign::Justify, VAlign::Top },  // B47:D48
    };

    // --- pole pro hodnoty ---
    std::vector<PopisPoleField> fields = {
        { "ucel", 0.0, 12.2, 51.3, 20.4, 11, VAlign::Top },  // B36:D38
        { "vyhotovitel", 16.9, 32.5, 34.7, 14.6, 10, VAlign::Top },  // D39:E41
        { "cislo_planu", 16.9, 47.1, 34.7, 5.0, 10, VAlign::Top },  // D42:E42
        { "okres", 16.9, 52.1, 34.7, 5.0, 10, VAlign::Center },  // D43:E43
        { "obec", 16.9, 57.2, 34.7, 5.0, 10, VAlign::Center },  // D44:E44
        { "katastralni_uzemi", 16.9, 62.2, 34.7, 5.0, 10, VAlign::Center },  // D45:E45
        { "mapovy_list", 16.9, 67.2, 34.7, 5.0, 10, VAlign::Center },  // D46:E46
        { "overil_jmeno", 68.5, 5.0, 45.5, 7.1, 8, VAlign::Center },  // H35:I35
        { "overil_cislo_rejstriku", 92.1, 12.2, 22.0, 7.1, 8, VAlign::Center },  // I36
        { "overil_dne", 68.5, 19.3, 23.5, 7.1, 8, VAlign::Center },  // H37
        { "stejnopis_jmeno", 132.6, 5.0, 47.1, 7.1, 8, VAlign::Center },  // M35:O35
        { "stejnopis_cislo_rejstriku", 156.1, 12.2, 23.5, 7.1, 8, VAlign::Center },  // N36:O36
        { "stejnopis_dne", 132.6, 19.3, 23.5, 7.1, 8, VAlign::Center },  // M37
        { "overil_cislo", 99.1, 19.3, 15.0, 7.1, 8, VAlign::Center },  // I37 (za popiskem "Číslo:")
        { "stejnopis_cislo", 163.1, 19.3, 16.5, 7.1, 8, VAlign::Center },  // N37:O37 (za popiskem "Číslo:")
    };

    double lineWidth(PopisPoleLine::Weight w) const
    {
        return w == PopisPoleLine::Medium ? mediumLine : thinLine;
    }
};

#endif // POPISPOLE_H
