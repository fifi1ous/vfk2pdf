#ifndef GRAFIKA_H
#define GRAFIKA_H

#include <QString>
#include <vector>

// Grafické znázornění geometrického plánu (příloha vyhl. 357/2013 Sb., body 17.7–17.12).
//
// Kresba se exportuje do layout.json jako objekt typu "Drawing". Geometrie zůstává
// v S-JTSK (metry), převod na mm listu dělá editor podle "view":
//   x_mm = offset + (y0 − Y) · 1000 / scale      (východ = −Y)
//   y_mm = offset + (X − x0) · 1000 / scale      (sever  = −X, osa y listu dolů)
//
// Rozměry v mm, písmo v pt, barvy RGB 0–1.

struct GrafikaColor
{
    double r = 0.0, g = 0.0, b = 0.0;
};

struct Grafika
{
    // --- obecné ---
    QString id     = QStringLiteral("graficke_znazorneni");
    QString font   = QStringLiteral("Times New Roman");
    bool    locked = false;            // v editoru půjde přesunout

    // --- umístění a velikost na listu ---
    // 0 = automaticky: volné místo mezi seznamem souřadnic a popisovým polem
    double defaultX  = 0.0;
    double defaultY  = 0.0;
    double maxWidth  = 0.0;
    double maxHeight = 0.0;
    double gap       = 5.0;            // odstup od seznamu souřadnic a popisového pole
    double minHeight = 60.0;           // když je volného místa méně, kresba přesto dostane tolik
    double noteReserve = 22.0;         // odhad výšky poznámky pod seznamem (varianta "měření"),
                                       // přesnou výšku zná až editor (zalomení textu)

    // okraj kolem kresby uvnitř objektu – místo pro čísla bodů a délky
    double padding = 8.0;

    // měřítka, ze kterých se vybírá největší, při kterém se kresba vejde (bod 17.7)
    std::vector<int> scales = { 100, 200, 250, 500, 1000, 2000, 2880, 5000, 10000 };
    int fixedScale = 0;                // > 0 = vždy toto měřítko (např. 500), 0 = vybrat automaticky

    // --- čáry (bod 10.1, 17.8 a), b)) ---
    double       lineWidth = 0.18;     // tenká čára plná, kód 0.012 (specifikace 2)
    GrafikaColor black     = { 0.0, 0.0, 0.0 };
    GrafikaColor red       = { 1.0, 0.0, 0.0 };

    // --- rušení čar (bod 17.9): dvě krátké červené čárky kolmo k rušené čáře ---
    double cancelTickLength = 2.0;     // délka čárky
    double cancelTickGap    = 0.8;     // vzdálenost mezi oběma čárkami (podél čáry)

    // --- věcné břemeno (ZVB, hranice rozsahu VB značkou 2.28 – čára 0.051)
    // Čára i šrafa se kreslí červeně i u dosavadního stavu; rušené VB černě se škrtnutím (17.9).
    // Kolmé čárky čáry 0.05 míří dovnitř uzavřeného obvodu (do zatížené části pozemku).
    QString zvbSign        = QStringLiteral("2.28");   // hraniční značka (kód čáry z mapoveznacky.h)
    bool    zvbRed         = true;     // čára a šrafa VB vždy červeně
    bool    zvbHatch       = true;     // uzavřený obvod VB vyšrafovat
    double  zvbHatchSpacing = 1.0;     // vzdálenost šrafovacích čar, mm na listu
    double  zvbHatchAngle  = 45.0;     // úhel šrafy od vodorovné osy listu, stupně
    double  zvbHatchWidth  = 0.13;     // tloušťka šrafovací čáry, mm

    // --- body (bod 17.8 c)): značka 1.05, černě dosavadní, červeně nové ---
    bool   pointSymbols   = false;     // false = na lomových bodech se kroužky nekreslí
    double pointDiameter  = 1.0;       // průměr kroužku
    double pointLineWidth = 0.35;      // specifikace 4

    // --- popis ---
    // čísla bodů a délky vždy černě (true = nové červeně)
    bool   redPointLabels = false;
    bool   redLengths     = false;
    double pointLabelSize  = 7.0;      // čísla bodů ze seznamu souřadnic (bod 17.11)
    double pointLabelGap   = 0.6;      // odstup čísla od značky bodu
    bool   parcelLabelsHorizontal = true;   // parcelní čísla vždy vodorovně (úhel z VFK se nepoužije)
    double parcelLabelSize = 10.0;
    double signGap         = 0.5;     // mezera mezi parcelním číslem a značkou nad ním (bod 10.4)     // parcelní čísla, výška číslic ≈ 2,5 mm (bod 17.8 e))
    double lengthSize      = 7.0;      // délky na nových hranicích (bod 17.11)
    double lengthOffset    = 0.5;      // odstup délky od čáry
    // délky nelze z VFK zjistit jako měřené – jsou vypočtené ze souřadnic.
    // true = uvádět je v kulaté závorce (bod 17.11, věta druhá)
    bool   lengthsInParentheses = false;
    double minLengthSegment     = 2.0; // kratší úsek (mm na listu) se délkou nepopisuje
};

#endif // GRAFIKA_H
