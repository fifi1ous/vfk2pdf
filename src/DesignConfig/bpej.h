#ifndef BPEJ_H
#define BPEJ_H

#include <QString>
#include <vector>

#include "vymery.h"   // VymeryLine, VymeryColumnLine, VymeryCell (+ HAlign, PopisPoleLine, PopisPoleText)

// Výkaz údajů o bonitovaných půdně ekologických jednotkách (BPEJ) k parcelám nového stavu.
//
// Rozměry odměřené ze vzoru (obrázek tabulky), šířka 179.7 mm (= šířka popisového pole).
// Tabulka má dvě stejné poloviny vedle sebe (oddělené silnou čarou); záznamy se plní
// nejdřív do levé poloviny, zbytek do pravé (8 záznamů → 4 + 4, 1 záznam → jen vlevo).
// Mezi záznamy nejsou čáry, tabulka dole není uzavřená (jako výkaz výměr).
// Všechny rozměry v mm, počátek [0,0] = levý horní roh bloku, osa y dolů, písmo v pt.
//
// Editor ho kreslí stejně jako výkaz výměr (objekt "BpejBlock" má stejný tvar jako
// "VymeryBlock"); klíče buněk mají předponu poloviny: l_… vlevo, r_… vpravo.

struct Bpej
{
    // --- obecné ---
    QString id         = QStringLiteral("bpej");
    double  width      = 179.7;   // mm
    double  half       = 89.85;   // šířka jedné poloviny = začátek pravé
    QString headerFont = QStringLiteral("Arial");
    QString dataFont   = QStringLiteral("Times New Roman");
    double  padding    = 0.5;

    // --- čáry ---
    double thinLine   = 0.25;
    double mediumLine = 0.50;
    double dashLength = 0.8;
    double dashGap    = 0.6;

    // --- umístění na listu ---
    bool   locked   = false;
    double defaultX = 0.0;        // 0 = pod výkazem výměr (nebo nahoře na stránce 2)
    double defaultY = 0.0;
    double gap      = 8.0;        // mezera pod výkazem výměr

    // --- svislé rozměry hlavičky ---
    double titleBottom   = 9.6;    // spodek řádku s nadpisem
    double subLineY      = 12.5;   // čára pod „Parcelní číslo podle“
    double unitsLineY    = 18.2;   // čára nad ha | m²
    double rowsTop       = 21.1;   // spodek hlavičky = y prvního záznamu
    // „na střed“ editoru (layout2pdf.js) počítá s ascent/descent písma a jednořádkový
    // text vychází asi o 0.5 mm výš – v nízkých řádcích (2.9 mm) by se dotýkal horní
    // čáry, proto se texty „Parcelní číslo podle“ a „ha | m²“ posunou o tolik dolů
    double lowRowShift   = 0.45;

    // --- záznamy ---
    double rowHeight = 3.9;
    double textShift = 0.45;       // hodnoty záznamů o tolik dolů (viz lowRowShift)
    double fontSize  = 8;
    double maxHeight = 0.0;        // 0 = bez omezení
    bool   repeatHeader = true;
    bool   bottomLine   = false;

    // --- sloupce jedné poloviny: levé hrany od začátku poloviny ---
    double colZe   = 17.4;   // parcelní číslo podle zjednodušené evidence
    double colKod  = 35.0;   // kód BPEJ
    double colHa   = 49.3;   // výměra – ha
    double colM2h  = 60.0;   //          stovky m² (čárkovaně)
    double colM2   = 66.7;   //          jednotky m² (čárkovaně)
    double colDil  = 73.6;   // BPEJ na dílu parcely

    // --- čáry hlavičky ---
    std::vector<VymeryLine> headerLines() const
    {
        std::vector<VymeryLine> l = {
            { 0.0, 0.0, width, 0.0, PopisPoleLine::Medium },
            { 0.0, titleBottom, width, titleBottom, PopisPoleLine::Medium },
            { 0.0, rowsTop, width, rowsTop, PopisPoleLine::Medium },
            { 0.0, 0.0, 0.0, rowsTop, PopisPoleLine::Medium },
            { half, titleBottom, half, rowsTop, PopisPoleLine::Medium },
            { width, 0.0, width, rowsTop, PopisPoleLine::Medium },
        };
        for (double o : { 0.0, half }) {
            l.push_back({ o, subLineY, o + colKod, subLineY, PopisPoleLine::Thin });
            l.push_back({ o + colHa, unitsLineY, o + colDil, unitsLineY, PopisPoleLine::Thin });
            l.push_back({ o + colZe, subLineY, o + colZe, rowsTop, PopisPoleLine::Thin });
            l.push_back({ o + colKod, titleBottom, o + colKod, rowsTop, PopisPoleLine::Thin });
            l.push_back({ o + colHa, titleBottom, o + colHa, rowsTop, PopisPoleLine::Thin });
            l.push_back({ o + colM2h, unitsLineY, o + colM2h, rowsTop, PopisPoleLine::Thin, true });
            l.push_back({ o + colDil, titleBottom, o + colDil, rowsTop, PopisPoleLine::Thin });
        }
        return l;
    }

    // --- pevné texty hlavičky (písmo headerFont) ---
    std::vector<PopisPoleText> header() const
    {
        std::vector<PopisPoleText> t = {
            { 0.0, 0.0, width, titleBottom,
              QStringLiteral("Výkaz údajů o bonitovaných půdně ekologických jednotkách (BPEJ) k parcelám nového stavu"),
              10.5, true, HAlign::Center, VAlign::Center },
        };
        const double hh = rowsTop - titleBottom;
        for (double o : { 0.0, half }) {
            t.push_back({ o, titleBottom + lowRowShift, colKod, subLineY - titleBottom,
                          QStringLiteral("Parcelní číslo podle"), 7, false, HAlign::Center, VAlign::Center });
            t.push_back({ o, subLineY, colZe, rowsTop - subLineY,
                          QStringLiteral("katastru nemovitostí"), 6, false, HAlign::Center, VAlign::Center });
            t.push_back({ o + colZe, subLineY, colKod - colZe, rowsTop - subLineY,
                          QStringLiteral("zjednodušené evidence"), 6, false, HAlign::Center, VAlign::Center });
            t.push_back({ o + colKod, titleBottom, colHa - colKod, hh,
                          QStringLiteral("Kód\nBPEJ"), 8, false, HAlign::Center, VAlign::Center });
            t.push_back({ o + colHa, titleBottom, colDil - colHa, unitsLineY - titleBottom,
                          QStringLiteral("Výměra"), 8, false, HAlign::Center, VAlign::Center });
            t.push_back({ o + colHa, unitsLineY + lowRowShift, colM2h - colHa, rowsTop - unitsLineY,
                          QStringLiteral("ha"), 7, false, HAlign::Center, VAlign::Center });
            t.push_back({ o + colM2h, unitsLineY + lowRowShift, colDil - colM2h, rowsTop - unitsLineY,
                          QStringLiteral("m²"), 7, false, HAlign::Center, VAlign::Center });
            t.push_back({ o + colDil, titleBottom, half - colDil, hh,
                          QStringLiteral("BPEJ\nna dílu\nparcely"), 8, false, HAlign::Center, VAlign::Center });
        }
        return t;
    }

    // --- svislé čáry datové části ---
    std::vector<VymeryColumnLine> columnLines() const
    {
        std::vector<VymeryColumnLine> c;
        for (double o : { 0.0, half }) {
            c.push_back({ o, PopisPoleLine::Medium });
            c.push_back({ o + colZe, PopisPoleLine::Thin });
            c.push_back({ o + colKod, PopisPoleLine::Thin });
            c.push_back({ o + colHa, PopisPoleLine::Thin });
            c.push_back({ o + colM2h, PopisPoleLine::Thin, true });
            c.push_back({ o + colM2, PopisPoleLine::Thin, true });
            c.push_back({ o + colDil, PopisPoleLine::Thin });
        }
        c.push_back({ width, PopisPoleLine::Medium });
        return c;
    }

    // --- buňky záznamu (písmo dataFont); klíče l_… / r_… ---
    //   parcela_kn, parcela_ze, kod, vymera_ha, vymera_m2h, vymera_m2, bpej_dil
    std::vector<VymeryCell> cells() const
    {
        std::vector<VymeryCell> c;
        for (const auto &[o, p] : { std::pair<double, QString>{ 0.0, QStringLiteral("l_") },
                                    std::pair<double, QString>{ half, QStringLiteral("r_") } }) {
            c.push_back({ p + QStringLiteral("parcela_kn"), o,          colZe,          HAlign::Center });
            c.push_back({ p + QStringLiteral("parcela_ze"), o + colZe,  colKod - colZe, HAlign::Center });
            c.push_back({ p + QStringLiteral("kod"),        o + colKod, colHa - colKod, HAlign::Center });
            c.push_back({ p + QStringLiteral("vymera_ha"),  o + colHa,  colM2h - colHa, HAlign::Right });
            c.push_back({ p + QStringLiteral("vymera_m2h"), o + colM2h, colM2 - colM2h, HAlign::Right });
            c.push_back({ p + QStringLiteral("vymera_m2"),  o + colM2,  colDil - colM2, HAlign::Right });
            c.push_back({ p + QStringLiteral("bpej_dil"),   o + colDil, half - colDil,  HAlign::Center });
        }
        return c;
    }
};

#endif // BPEJ_H
