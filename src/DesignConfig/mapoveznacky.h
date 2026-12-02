#ifndef MAPOVEZNACKY_H
#define MAPOVEZNACKY_H

#include <QString>
#include <map>
#include <vector>

// Mapové značky katastrální mapy – příloha vyhl. 357/2013 Sb., bod 10.
//
// Knihovna se exportuje do layout.json ("styles.mapSigns") a editor podle ní kreslí
// čáry (podle kódu čáry) a bodové značky (podle pořadového čísla, např. "3.04").
//
// Barva se neurčuje tady: dosavadní stav černě, nový stav červeně (bod 17.8).
// Rozměry v mm na listu (značky se se změnou měřítka nemění).
// Tloušťka čar kresby značky je 0,1 mm, pokud není uvedeno jinak (poznámka k bodu 10).

// ---------------------------------------------------------------------------
// 10.1 Čáry
// Kód čáry = pořadové číslo druhu čáry + na třetím desetinném místě specifikace
// tloušťky, např. "0.186" = druh 0.18, specifikace 6 (0,70 mm).
// ---------------------------------------------------------------------------
// kolmá čárka v opakující se skupině čáry (např. čára 0.05 hranice věcného břemene)
struct MapLineTick
{
    double at     = 0.0;          // poloha od začátku skupiny podél čáry, mm
    double length = 0.0;          // délka kolmo k čáře, mm (na stranu dle prvku, u 2.28 dovnitř)
};

struct MapLineType
{
    QString druh;                 // "0.01" … "0.19"
    QString nazev;
    std::vector<double> dash;     // délky čárek / teček / mezer v mm, prázdné = plná
    std::vector<MapLineTick> ticks = {};   // kolmé čárky ve skupině (jen některé druhy)
};

struct MapLineWidth
{
    int     spec;                 // číslo na 3. desetinném místě kódu
    double  width;                // mm
    QString nazev;
};

// ---------------------------------------------------------------------------
// Bodové značky (10.4 Druhy pozemků, 10.5 Ochrana, 10.6 Stavební objekty)
// Kresba z jednoduchých prvků v mm, počátek [0,0] = vztažný bod značky
// (umísťuje se nad parcelní číslo, bod 10.4), osa y nahoru.
// ---------------------------------------------------------------------------
struct SignPrim
{
    enum Kind { Polyline, Polygon, Circle, Arc, Dot };
    Kind kind;
    std::vector<double> pts;      // Polyline/Polygon: x1,y1,x2,y2,…
                                  // Circle: cx,cy,r   Arc: cx,cy,r,from°,to° (proti směru hod. ruč.)
                                  // Dot: cx,cy,r (vyplněný kruh)
    double width = 0.1;           // tloušťka čáry, mm
    bool   fill  = false;         // Polygon/Circle vyplnit barvou značky
};

struct MapSign
{
    QString cislo;                // pořadové číslo podle bodu 10, např. "3.04"
    QString nazev;
    QString skupina;              // "druh_pozemku", "ochrana", "stavebni_objekt"
    QString poznamka;             // umístění podle sloupce Poznámka
    bool    jenNacrt = false;     // "jen v náčrtu" – do GP/mapy se nekreslí
    bool    natocit  = false;     // natáčí se (např. kostel ve směru chrámové lodi)
    std::vector<SignPrim> prims;  // prázdné = kresba zatím není doplněná
};

// Hraniční čáry (10.3)
struct MapBoundary
{
    QString cislo;                // "2.01"
    QString nazev;
    QString kodCary;              // "0.186"; prázdný = doplnit z výkresu
    QString poznamka;
};

inline const QString kNadCislem = QStringLiteral(
    "uprostřed parcely, pokud možno nad parcelním číslem; u rozsáhlých nebo členitých parcel "
    "může být umístěna vícekrát, u parcel malé výměry může být vynechána");

struct MapoveZnacky
{
    // ---- 10.1 tloušťky čar
    std::vector<MapLineWidth> widths = {
        { 1, 0.13, QStringLiteral("tenká") },
        { 2, 0.18, QStringLiteral("tenká") },
        { 4, 0.35, QStringLiteral("tlustá") },
        { 6, 0.70, QStringLiteral("velmi tlustá") },
    };

    // ---- 10.1 druhy čar (rozměry v mm v opakující se skupině)
    std::vector<MapLineType> lineTypes = {
        { "0.01", QStringLiteral("čára plná"),        {} },
        { "0.02", QStringLiteral("čára čárkovaná"),   { 1.0, 1.0 } },
        { "0.03", QStringLiteral("čára čárkovaná"),   { 2.0, 1.0 } },
        { "0.04", QStringLiteral("čára čárkovaná"),   { 2.0, 2.0 } },
        // čára 0.05 (hranice rozsahu věcného břemene 2.28): dlouhá čárka, mezera, krátká
        // čárka s kolmou čárkou 0,7 mm uprostřed, mezera – ověřit rozměry ve výkresu bodu 10.1
        { "0.05", QStringLiteral("čára čárkovaná s kolmou čárkou"), { 3.0, 1.0, 1.0, 1.0 },
          { { 4.5, 0.7 } } },
        { "0.07", QStringLiteral("čára čárkovaná"),   { 5.0, 2.0 } },
        { "0.10", QStringLiteral("čára tečkovaná"),   { 0.3, 0.1 } },   // ověřit v PDF (text: "0,3 0,1")
        { "0.12", QStringLiteral("čára střídavá"),    { 1.0, 0.8, 0.3, 0.8 } },
        { "0.13", QStringLiteral("čára střídavá"),    { 2.0, 0.8, 0.3, 0.8 } },
        { "0.14", QStringLiteral("čára střídavá"),    { 3.0, 1.3, 0.3, 1.3 } },
        { "0.18", QStringLiteral("čára střídavá"),    { 3.0, 2.0, 3.0, 1.3, 0.3, 1.3 } },
        { "0.19", QStringLiteral("čára střídavá"),    { 5.0, 2.0, 5.0, 1.3, 0.3, 1.3 } },
    };

    // ---- 10.3 hranice
    std::vector<MapBoundary> hranice = {
        { "2.01", QStringLiteral("Hranice státní"),              "",      QStringLiteral("značka 2.01 až 2.06 se umisťuje zejména u trojmezí a u hlavních lomových bodů") },
        { "2.03", QStringLiteral("Hranice kraje"),               "0.186", "" },
        { "2.04", QStringLiteral("Hranice okresu"),              "0.146", "" },
        { "2.05", QStringLiteral("Hranice obce"),                "",      "" },
        { "2.06", QStringLiteral("Hranice katastrálního území"), "",      "" },
        // hranice používané v GP (bod 17.8)
        { "2.19", QStringLiteral("Hranice parcely, vnější obvod stavby, vnitřní kresba"), "0.011", "" },
        { "2.20", QStringLiteral("Hranice jako 2.19, ale shora neviditelná"),            "0.021", "" },
        { "2.27", QStringLiteral("Hranice sporná"),                                      "0.131", "" },
        { "2.28", QStringLiteral("Hranice rozsahu věcného břemene"),                     "0.051",
          QStringLiteral("orientuje se směrem do části pozemku zatížené věcným břemenem") },
    };

    // ---- značka nad parcelním číslem podle druhu pozemku (PAR.DRUPOZ_KOD) – bod 10.4, 17.8 f)
    // 2 orná půda nemá značku (3.01 jen v náčrtu); 11 vodní plocha a 14 ostatní plocha
    // mají značku podle způsobu využití (ZPVYPA_KOD) – doplnit do vyuzitiZnacka
    std::map<int, QString> druhZnacka = {
        { 3,  "3.02" },   // chmelnice
        { 4,  "3.03" },   // vinice
        { 5,  "3.04" },   // zahrada
        { 6,  "3.05" },   // ovocný sad
        { 7,  "3.06" },   // trvalý travní porost
        { 8,  "3.06" },   // trvalý travní porost (dřívější kód)
        { 10, "3.08" },   // lesní pozemek
        { 13, "4.02" },   // zastavěná plocha a nádvoří – čtverec budovy
    };
    // ZPVYPA_KOD → značka (např. hřbitov 3.15, park 3.14, neplodná půda 3.16,
    // koryto vodního toku 8.02, vodní nádrž 8.03, zamokřená plocha 8.04)
    std::map<int, QString> vyuzitiZnacka = {};

    // ---- 10.4 druhy pozemků a způsob jejich využití, 10.5 ochrana, 10.6 stavební objekty
    // prims = kresba značky; doplnit podle výkresů v příloze (strany 83–86), dokud je
    // prázdná, editor značku nekreslí a přehled (--legend) hlásí „kresba chybí“
    std::vector<MapSign> znacky = {
        // 10.4 – umístění: uprostřed parcely, pokud možno nad parcelním číslem; u rozsáhlých
        // nebo členitých parcel i vícekrát, u parcel malé výměry může být vynechána
        { "3.01", QStringLiteral("Orná půda"),                              "druh_pozemku", QStringLiteral("jen v náčrtu"), true },
        { "3.02", QStringLiteral("Chmelnice"),                              "druh_pozemku", kNadCislem },
        { "3.03", QStringLiteral("Vinice"),                                 "druh_pozemku", kNadCislem },
        // kroužek Ø 1,5 mm stojící na čáře, čára od spodku kroužku doprava, celková šířka 2,5 mm
        // (vztažný bod = střed spodní hrany značky)
        { "3.04", QStringLiteral("Zahrada"),                                "druh_pozemku", kNadCislem, false, false,
          { { SignPrim::Circle,   { -0.5, 0.75, 0.75 } },
            { SignPrim::Polyline, { -0.5, 0.0, 1.25, 0.0 } } } },
        { "3.05", QStringLiteral("Ovocný sad"),                             "druh_pozemku", kNadCislem },
        { "3.06", QStringLiteral("Trvalý travní porost"),                   "druh_pozemku", kNadCislem },
        { "3.08", QStringLiteral("Lesní půda bez rozlišení druhu porostu"), "druh_pozemku", kNadCislem },
        { "3.14", QStringLiteral("Park, okrasná zahrada"),                  "druh_pozemku", kNadCislem },
        { "3.15", QStringLiteral("Pohřebiště"),                             "druh_pozemku", kNadCislem },
        { "3.16", QStringLiteral("Neplodná půda"),                          "druh_pozemku", kNadCislem },
        { "3.19", QStringLiteral("Zbořeniště, společný dvůr"),              "druh_pozemku", kNadCislem },
        { "8.02", QStringLiteral("Koryto vodního toku"),                    "druh_pozemku", kNadCislem },
        { "8.03", QStringLiteral("Vodní nádrž"),                            "druh_pozemku", kNadCislem },
        { "8.04", QStringLiteral("Zamokřená plocha (močál, mokřad, bažina)"), "druh_pozemku", kNadCislem },

        // 10.5 ochrana nemovitosti
        { "3.18", QStringLiteral("Nemovitá kulturní památka"), "ochrana",
          QStringLiteral("umisťuje se uvnitř zobrazených chráněných objektů") },
        { "7.03", QStringLiteral("Ložisko slatin a rašelin"),  "ochrana", QString() },

        // 10.6 stavební objekty
        // vyplněný čtverec 0,35 × 0,35 mm uvnitř budovy, nad parcelním číslem
        // (vztažný bod = střed spodní hrany)
        { "4.02", QStringLiteral("Budova"),                     "stavebni_objekt",
          QStringLiteral("čtverec 0,35 × 0,35 mm uvnitř budovy nad parcelním číslem"), false, false,
          { { SignPrim::Polygon, { -0.175, 0.0, 0.175, 0.0, 0.175, 0.35, -0.175, 0.35 }, 0.0, true } } },
        { "4.06", QStringLiteral("Nádvoří"),                    "stavebni_objekt", QStringLiteral("jen v náčrtu"), true },
        { "4.09", QStringLiteral("Kostel, kaple nebo modlitebna"), "stavebni_objekt",
          QStringLiteral("umísťuje se uvnitř zobrazeného objektu ve směru chrámové lodi"), false, true },
        { "4.10", QStringLiteral("Synagoga"),                   "stavebni_objekt",
          QStringLiteral("umísťuje se uvnitř zobrazeného objektu"), false, true },
        { "4.20", QStringLiteral("Most bez rozlišení, propustek"), "stavebni_objekt", QString(), false, true },
        { "4.24", QStringLiteral("Vodní dílo"),                 "stavebni_objekt", QString() },
    };
};

#endif // MAPOVEZNACKY_H
