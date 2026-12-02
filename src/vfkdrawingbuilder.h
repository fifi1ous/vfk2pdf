#ifndef VFKDRAWINGBUILDER_H
#define VFKDRAWINGBUILDER_H

#include <QChar>
#include <QHash>
#include <QString>
#include <QStringList>
#include <vector>

#include "DesignConfig/mapoveznacky.h"
#include "structures.h"

// Data grafického znázornění GP z bloků katastrální mapy (SBP + HP/OB/DPM/ZVB,
// SOBR, OP). Souřadnice zůstávají v S-JTSK (Y, X v metrech), vzhled
// (barvy, tloušťky, měřítko) určuje DesignConfig/grafika.h.
//
// Stav prvku podle PRIZNAK_KONTEXTU (Popis VF ISKN, import návrhu změny):
//   3        → New        nový prvek – červeně
//   1        → Cancelled  rušený prvek – černě + červené škrtnutí (bod 17.9)
//   1 + 3    → Existing   dvojice se stejným ID = aktualizace, kreslí se jednou černě
//   2, jinak → Existing   zachovaný / kontext – černě

enum class DrawState { Existing, New, Cancelled };

QString toString(DrawState s);

struct DrawVertex
{
    double y = 0.0, x = 0.0;
    long long bpId = 0;              // SOBR.ID (0 u nepolohopisných prvků)
};

// liniový prvek: hranice parcely, obvod budovy, další prvek mapy, věcné břemeno
struct DrawLine
{
    QString   source;                // "HP", "OB", "DPM", "ZVB"
    long long id = 0;
    long long typppd = 0;
    DrawState state = DrawState::Existing;
    QString   geom = QStringLiteral("4");   // PARAMETRY_SPOJENI: 3, 4, 11, 15, 15 r, 16
    std::vector<DrawVertex> vertices;
    bool      closed = false;        // první bod = poslední (uzavřený obvod, např. rozsah VB)
    QStringList lengths;             // jen nové čáry: délka každého úseku ("17,52")
};

// bod polohopisu (značka 1.05) + číslo, je-li v seznamu souřadnic
struct DrawPoint
{
    long long bpId = 0;
    double    y = 0.0, x = 0.0;
    DrawState state = DrawState::Existing;   // New = bod vzniklý tímto ZPMZ (SOBR.STAV_DAT 2)
    QString   cislo;                         // ve formátu seznamu souřadnic
    bool      label = false;                 // je v seznamu souřadnic → popsat číslem
};

// text katastrální mapy (parcelní číslo z OP)
struct DrawText
{
    QString   text;
    QString   kind;                  // OPAR_TYPE: PC, PPC, SPC
    double    y = 0.0, x = 0.0;
    double    angle = 0.0;           // grady, proti směru hodinových ručiček
    short     vztaznyBod = 0;
    DrawState state = DrawState::Existing;
    long long parId = 0;             // OP.PAR_ID (0 u textů DPM)
};

// mapová značka (zatím se jen předává do layout.json, editor ji nekreslí)
struct DrawSymbol
{
    QString   source;                // "OP" (ZDP), "DPM", "OB"
    QString   kind;                  // ZDP, MEZ, BPP, …
    long long typppd = 0;
    double    y = 0.0, x = 0.0;
    double    angle = 0.0;
    DrawState state = DrawState::Existing;
    int       textIndex = -1;        // >= 0: značka patří k parcelnímu číslu texts[textIndex]
                                     // a kreslí se nad ním (budova nad číslem stavební parcely)
    QString   sign;                  // číslo mapové značky ("3.04"); prázdné = podle source/kind
};

// Parcely výkazu dosavadního a nového stavu (PAR z VFK geometrického plánu):
//   dosavadní stav = záznamy PAR s PRIZNAK_KONTEXTU 1, nový stav = PRIZNAK_KONTEXTU 3.
// Klíčem je PAR.ID (aktualizovaná parcela má v obou stavech stejné ID).
// TODO: až bude hotový VfkTableBuilder::vykazVymer(), brát parcely z něj.
struct VykazParcel
{
    bool dosavadni = false;          // je v dosavadním stavu výkazu
    bool novy      = false;          // je v novém stavu výkazu
    bool jenNovy() const { return novy && !dosavadni; }
};

struct DrawingData
{
    std::vector<DrawLine>   lines;
    std::vector<DrawPoint>  points;
    std::vector<DrawText>   texts;
    std::vector<DrawSymbol> symbols;

    // rozsah kresby (S-JTSK); valid = aspoň jeden prvek
    bool   valid = false;
    double minY = 0.0, maxY = 0.0, minX = 0.0, maxX = 0.0;

    QStringList warnings;            // např. SBP odkazuje na neexistující SOBR
    QStringList hiddenTexts;         // parcelní čísla vynechaná, protože parcela není ve výkazu
};

class VfkDrawingBuilder
{
public:
    static DrawingData build(const VfkData &data, QChar decimalSeparator = QLatin1Char(','),
                             const MapoveZnacky &znacky = MapoveZnacky{});

    // číslo bodu ve formátu seznamu souřadnic: body ZPMZ plánu "7", ostatní "44-5"
    // Nesrovnalosti kresby a výkazu pro mistake.txt, jedna věta na řádek:
    // "{parcelní číslo} je v kresbě .vfk, ale není ve výkazu dosavadního a nového stavu KN"
    // (parcelní čísla OP, jejichž parcela není v PAR; každé číslo jen jednou).
    // Je-li výkaz prázdný (žádná parcela PAR), nekontroluje se nic a seznam je prázdný.
    static QStringList mistakes(const VfkData &data);

    // PAR.ID → stav parcely ve výkazu výměr; parcely mimo výkaz v mapě chybí
    static QHash<long long, VykazParcel> vykazParcely(const VfkData &data);

    static QString pointNumber(int ku, int zpmz, long long cb, int planKu, int planZpmz);
};

#endif // VFKDRAWINGBUILDER_H
