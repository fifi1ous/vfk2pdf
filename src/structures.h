#ifndef STRUCTURES_H
#define STRUCTURES_H

#include <QString>
#include <QStringList>
#include <map>
#include <vector>

// Datové struktury pro bloky VFK (výměnný formát ISKN) podle dokumentu
// "Struktura výměnného formátu ISKN" v6.1 (ČÚZK, 14.11.2024).
//
// Bloky jsou rozdělené do pěti skupin:
//   1. Graphics        - grafické znázornění (prvky katastrální mapy)
//   2. Vymera          - údaje o parcelách / budovách a jejich výměrách
//   3. Bpej            - údaje o BPEJ
//   4. NewCoordinates  - nové souřadnice (souřadnice polohy bodů, SPOL)
//   5. AuthorChange    - autor souboru a údaje o změně (hlavička, ZPMZ, NZ)
//
// Prázdné číselné hodnoty ze souboru se ukládají jako 0, prázdné texty jako "".
// Každý blok se navíc uchovává jako surový text ve VfkData::raw, takže se
// ze souboru nic neztratí ani u bloků, které tu nemají typovanou strukturu.

// ---------------------------------------------------------------------------
// Společné sloupce historizovaných bloků
// ---------------------------------------------------------------------------
struct VfkHist
{
    short stav_dat = 0;            // STAV_DAT
    QString dat_vzniku;            // DATUM_VZNIKU
    QString dat_zaniku;            // DATUM_ZANIKU
    short priznak_kontextu = 0;    // PRIZNAK_KONTEXTU (1 zrušit, 2 zachovat, 3 nový)
    long long rizeni_id_vzniku = 0;
    long long rizeni_id_zaniku = 0;
};

// ===========================================================================
// 1. GRAFIKA - grafické znázornění
// ===========================================================================

// SOBR - souřadnice obrazu bodů polohopisu v mapě
struct VfkSObr
{
    long long id = 0;
    short stav_dat = 0;
    int ku = 0;               // KATUZE_KOD
    int zpmz = 0;             // CISLO_ZPMZ
    int tl = 0;               // CISLO_TL
    long long cb = 0;         // CISLO_BODU
    long long cb_uplne = 0;   // UPLNE_CISLO
    double y = 0.0;
    double x = 0.0;
    short kk = 0;             // KODCHB_KOD
};

// SBP / SBPG - spojení bodů polohopisu (polohopisné linie)
struct VfkSbp : VfkHist
{
    long long id = 0;
    long long bp_id = 0;               // -> SOBR.ID
    long long poradove_cislo_bodu = 0;
    long long ob_id = 0;               // -> OB.ID
    long long hp_id = 0;               // -> HP.ID
    long long dpm_id = 0;              // -> DPM.ID
    QString parametry_spojeni;
    long long zvb_id = 0;              // -> ZVB.ID
};

// SBM / SBMG - spojení bodů mapy (nepolohopisné linie)
struct VfkSbm : VfkHist
{
    long long poradove_cislo_bodu = 0;
    double y = 0.0;
    double x = 0.0;
    long long op_id = 0;
    long long dpm_id = 0;
    long long hbpej_id = 0;
    QString parametry_spojeni;
};

// HP / HPG - hranice parcel
struct VfkHp : VfkHist
{
    long long id = 0;
    long long typppd_kod = 0;
    long long par_id_1 = 0;
    long long par_id_2 = 0;
};

// OP / OPG - obrazy parcel (parcelní číslo, značka druhu pozemku, ...)
struct VfkOp : VfkHist
{
    long long id = 0;
    long long typppd_kod = 0;
    double y = 0.0;
    double x = 0.0;
    QString text;
    double velikost = 0.0;
    double uhel = 0.0;          // v gradech
    long long par_id = 0;
    QString opar_type;          // PC, PPC, SPC, ZDP
    short vztazny_bod = 0;
};

// OB / OBG - obrazy budov
struct VfkOb : VfkHist
{
    long long id = 0;
    long long typppd_kod = 0;
    double y = 0.0;
    double x = 0.0;
    double velikost = 0.0;
    double uhel = 0.0;
    long long bud_id = 0;
    QString obrbud_type;        // OB, ZDB
};

// DPM / DPMG - další prvky mapy
struct VfkDpm : VfkHist
{
    long long id = 0;
    long long typppd_kod = 0;
    double y = 0.0;
    double x = 0.0;
    QString text;
    double velikost = 0.0;
    double uhel = 0.0;
    long long bp_id = 0;
    QString dpm_type;           // BDPP, BPP, HCHU, HOCHP, LDPP, LPP, MEZ, TPP
    short vztazny_bod = 0;
    int ku = 0;
};

// OBBP - obrazy bodů bodových polí
struct VfkObbp : VfkHist
{
    long long id = 0;
    long long typppd_kod = 0;
    double y = 0.0;
    double x = 0.0;
    QString text;
    double velikost = 0.0;
    double uhel = 0.0;
    long long bp_id = 0;
    QString obbp_type;          // CB, ZB
    short vztazny_bod = 0;
};

// ZVB / ZVBG - zobrazení věcných břemen
struct VfkZvb : VfkHist
{
    long long id = 0;
    long long typppd_kod = 0;
    int ku = 0;
    long long hjpv_id = 0;
};

// POM - prvky orientační mapy
struct VfkPom : VfkHist
{
    long long id = 0;
    long long typppd_kod = 0;
    QString text;
    double velikost = 0.0;
    double uhel = 0.0;
    short vztazny_bod = 0;
    int ku = 0;
};

// SPOM - spojení prvků orientační mapy
struct VfkSpom : VfkHist
{
    long long poradove_cislo_bodu = 0;
    double y = 0.0;
    double x = 0.0;
    long long pom_id = 0;
    QString parametry_spojeni;
};

// OBDEBO / OBDEBOG - obrazy definičních bodů
struct VfkObdebo : VfkHist
{
    long long id = 0;
    long long par_id = 0;
    long long bud_id = 0;
    short typbud_kod = 0;
    int cislo_domovni = 0;
    double y = 0.0;
    double x = 0.0;
};

struct VfkGraphics
{
    std::vector<VfkSObr>   sobr;
    std::vector<VfkSbp>    sbp;
    std::vector<VfkSbm>    sbm;
    std::vector<VfkHp>     hp;
    std::vector<VfkOp>     op;
    std::vector<VfkOb>     ob;
    std::vector<VfkDpm>    dpm;
    std::vector<VfkObbp>   obbp;
    std::vector<VfkZvb>    zvb;
    std::vector<VfkPom>    pom;
    std::vector<VfkSpom>   spom;
    std::vector<VfkObdebo> obdebo;

    // tatáž data z potvrzených geometrických plánů (bloky *_G)
    std::vector<VfkSbp>    sbp_g;
    std::vector<VfkSbm>    sbm_g;
    std::vector<VfkHp>     hp_g;
    std::vector<VfkOp>     op_g;
    std::vector<VfkOb>     ob_g;
    std::vector<VfkDpm>    dpm_g;
    std::vector<VfkZvb>    zvb_g;
    std::vector<VfkObdebo> obdebo_g;
};

// ===========================================================================
// 2. VYMERA - parcely, budovy a jejich výměry
// ===========================================================================

// PAR / PARG - parcely
struct VfkPar : VfkHist
{
    long long id = 0;
    long long pkn_id = 0;
    QString par_type;            // PKN, PZE
    int kat_uz_kod = 0;          // KATUZE_KOD
    int kat_uz_kod_puv = 0;      // KATUZE_KOD_PUV
    short druh_cislovani = 0;    // 1 stavební, 2 pozemková
    int kmenove_cislo_par = 0;
    short zdpaze_kod = 0;
    short podeleni_cisla_par = 0;
    short dil_parcely = 0;
    long long maplis_kod = 0;
    short zp_ur_vym = 0;         // ZPURVY_KOD - způsob určení výměry
    short druh_poz = 0;          // DRUPOZ_KOD
    int zpus_vyuz = 0;           // ZPVYPA_KOD
    short typ_parcely = 0;
    long long vymera = 0;        // VYMERA_PARCELY [m2]
    double cena_nemovitosti = 0.0;
    QString def_bod;             // DEFINICNI_BOD_PAR
    long long tel_id = 0;
    long long par_id = 0;
    long long bud_id = 0;
    QString ident_bud;
    QString soucasti;
    long long ps_id = 0;
    QString ident_ps;

    // "2794/240" nebo "st. 123/4"
    QString parcelniCislo() const
    {
        QString s = (druh_cislovani == 1 ? QStringLiteral("st. ") : QString())
                    + QString::number(kmenove_cislo_par);
        if (podeleni_cisla_par > 0)
            s += QLatin1Char('/') + QString::number(podeleni_cisla_par);
        if (dil_parcely > 0)
            s += QStringLiteral(" díl ") + QString::number(dil_parcely);
        return s;
    }
};

// BUD / BUDG - budovy
struct VfkBud : VfkHist
{
    long long id = 0;
    short typbud_kod = 0;
    int caobce_kod = 0;
    int cislo_domovni = 0;
    double cena_nemovitosti = 0.0;
    int zpvybu_kod = 0;
    long long tel_id = 0;
    QString docasna_stavba;
    QString je_soucasti;
    long long ps_id = 0;
};

struct VfkVymera
{
    std::vector<VfkPar> par;
    std::vector<VfkBud> bud;
    std::vector<VfkPar> par_g;   // parcely potvrzených GP
    std::vector<VfkBud> bud_g;   // budovy potvrzených GP
};

// ===========================================================================
// 3. BPEJ
// ===========================================================================

// BDP / BDPG - bonitní díly parcel
struct VfkBdp : VfkHist
{
    long long par_id = 0;
    QString bpej_kod;
    long long vymera = 0;
};

// HBPEJ / HBPEJG - hranice BPEJ
struct VfkHbpej : VfkHist
{
    long long id = 0;
    long long typppd_kod = 0;
    QString bpej_kod_hranice_1;
    QString bpej_kod_hranice_2;
    int ku = 0;
};

// OBPEJ / OBPEJG - označení BPEJ
struct VfkObpej : VfkHist
{
    long long id = 0;
    long long typppd_kod = 0;
    double y = 0.0;
    double x = 0.0;
    QString text;
    double velikost = 0.0;
    double uhel = 0.0;
    QString bpej_kod;
    int ku = 0;
    short vztazny_bod = 0;
};

struct VfkBpej
{
    std::vector<VfkBdp>   bdp;
    std::vector<VfkHbpej> hbpej;
    std::vector<VfkObpej> obpej;
    std::vector<VfkBdp>   bdp_g;
    std::vector<VfkHbpej> hbpej_g;
    std::vector<VfkObpej> obpej_g;
};

// ===========================================================================
// 4. NOVÉ SOUŘADNICE - souřadnice polohy (měřené)
// ===========================================================================

// SPOL - souřadnice polohy bodů polohopisu
struct VfkSPol
{
    long long id = 0;
    short stav_dat = 0;          // 2 = pořizován (nový bod GP), 0 = existující
    int ku = 0;
    int zpmz = 0;
    int tl = 0;
    long long cb = 0;
    long long cb_uplne = 0;
    double y = 0.0;
    double x = 0.0;
    short kk = 0;
    int ku_kod_mereni = 0;       // KATUZE_KOD_MER
    int zpmz_cislo_mereni = 0;   // CISLO_ZPMZ_MER
};

// Obě sady souřadnic bodů: měřená poloha (SPOL) a obraz bodu
// v mapě (SOBR). Tam, kde mapa není tak přesná jako měření
// (např. KMD, digitalizované mapy), se obě sady liší a seznam
// souřadnic geometrického plánu musí ukázat obě. SOBR je proto
// tady I ve VfkGraphics (kde je potřeba pro kreslení linií).
struct VfkNewCoordinates
{
    std::vector<VfkSPol> spol;   // souřadnice polohy (měřené), kk 1-3
    std::vector<VfkSObr> sobr;   // souřadnice obrazu v mapě, kk 4-8

    // jen body vzniklé touto změnou (STAV_DAT = 2, "pořizován")
    std::vector<VfkSPol> newPoints() const
    {
        std::vector<VfkSPol> out;
        for (const auto &p : spol)
            if (p.stav_dat == 2)
                out.push_back(p);
        return out;
    }

    std::vector<VfkSObr> newMapPoints() const
    {
        std::vector<VfkSObr> out;
        for (const auto &p : sobr)
            if (p.stav_dat == 2)
                out.push_back(p);
        return out;
    }

    // bod SOBR se stejným číslem jako daný bod SPOL, jinak nullptr
    const VfkSObr *mapPointOf(const VfkSPol &p) const
    {
        for (const auto &o : sobr)
            if (o.ku == p.ku && o.zpmz == p.zpmz && o.tl == p.tl && o.cb == p.cb)
                return &o;
        return nullptr;
    }
};

// ===========================================================================
// 5. AUTOR / ZMĚNA - hlavička souboru, ZPMZ, návrhy změn
// ===========================================================================

// Surový blok (názvy sloupců, typy a textové řádky)
struct VfkRawBlock
{
    QStringList columns;               // např. "ID"
    QStringList types;                 // např. "N30"
    std::vector<QStringList> rows;     // hodnoty bez úvodního "&Dxxx"
};

// řádky &H...
struct VfkHeader
{
    QString verze;          // &HVERZE
    QString vytvoreno;      // &HVYTVORENO - kdy byl soubor vytvořen
    QString puvod;          // &HPUVOD     - původ dat (firma, zakázka, SW)
    QString codepage;       // &HCODEPAGE
    QStringList skupina;    // &HSKUPINA
    QString jmeno;          // &HJMENO     - kdo soubor vytvořil
    QStringList platnost;   // &HPLATNOST  - od, do
    QString zmeny;          // &HZMENY
    QString pm;             // &HPM        - řízení PM
    QString polyg;          // &HPOLYG
    QString osobdata;       // &HOSOBDATA
    std::map<QString, QStringList> all;           // každý řádek &H tak, jak byl načten
    std::map<QString, VfkRawBlock> restrictions;  // &HKATUZE / &HOPSUB / &HPAR + data
};

// ZPMZ - záznam podrobného měření změn
struct VfkZpmz
{
    int ku = 0;
    int cislo_zpmz = 0;
    long long ppz_id = 0;
    short stav_zpmz = 0;            // 1 pořizován, 2 naplněn
    QString mericky_nacrt;
    QString zapisnik_podrob_mereni;
    QString vypocet_protokol_vymer;
    short typsos_kod = 0;
};

// NZ - návrhy změn KM (hlavička GP)
struct VfkNz
{
    long long id = 0;
    short stav_nz = 0;
    QString nz_type;                // GP, ZPMZ
    QString porizeni_dat_nz;
    long long rizeni_id = 0;
    QString cislo_planu;
    QString vyhotovil;              // vyhotovitel změny
    QString oznaceni_mapoveho_listu;
};

// NZZP - vazba NZ - ZPMZ
struct VfkNzzp
{
    long long nz_id = 0;
    int zpmz_cislo_zpmz = 0;
    int zpmz_katuze_kod = 0;
};

// NZU - účely návrhu změny
struct VfkNzu
{
    long long nz_id = 0;
    QString u_kod;
    QString created_by;
    QString create_date;
    QString updated_by;
    QString update_date;
};

// NZML - mapové listy návrhu změny
struct VfkNzml
{
    long long nz_id = 0;
    long long ml_id = 0;
    QString created_by;
    QString create_date;
    QString updated_by;
    QString update_date;
};

struct VfkAuthorChange
{
    VfkHeader header;
    std::vector<VfkZpmz> zpmz;
    std::vector<VfkNz>   nz;
    std::vector<VfkNzzp> nzzp;
    std::vector<VfkNzu>  nzu;
    std::vector<VfkNzml> nzml;
};

// ===========================================================================
// Celý soubor
// ===========================================================================
enum class VfkGroup { Graphics, Vymera, Bpej, NewCoordinates, AuthorChange, Other };

struct VfkData
{
    VfkGraphics       graphics;
    VfkVymera         vymera;
    VfkBpej           bpej;
    VfkNewCoordinates coordinates;
    VfkAuthorChange   author;

    // všechny datové bloky souboru v textové podobě, klíčem je kód bloku
    // (obsahuje i bloky bez typované struktury, např. číselníky, RIZENI, VLA, ...)
    std::map<QString, VfkRawBlock> raw;
};

#endif // STRUCTURES_H
