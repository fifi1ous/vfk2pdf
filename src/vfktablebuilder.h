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

// Jeden řádek výkazu výměr (= jeden díl, případně součtový řádek).
struct VymeryRow
{
    // Klíče podle DesignConfig/vymery.h (Vymery::cells); prázdný klíč se nekreslí.
    //   dosavadní stav: dos_parcela, dos_odkaz, dos_vymera_ha, dos_vymera_m2h, dos_vymera_m2,
    //                   dos_druh, dos_vyuziti
    //   nový stav:      nov_parcela, nov_odkaz, nov_vymera_ha, nov_vymera_m2h, nov_vymera_m2,
    //                   nov_druh, nov_vyuziti, typ_stavby, stavba_vyuziti, zpusob_urceni
    //   porovnání:      dil_z_kn, dil_z_pk, lv, dil_vymera_ha, dil_vymera_m2h, dil_vymera_m2,
    //                   dil_oznaceni
    QMap<QString, QString> values;

    bool newGroup = false;   // první řádek nové dosavadní parcely → nad ním groupLine
    bool newParcel = false;  // první řádek nové parcely nového stavu (jinak jen další díl → rowLine)
    bool soucet   = false;   // součtový řádek → nad ním sumLine; plní jen dos_vymera_*, nov_vymera_*, dos_odkaz
};

// Výkaz dosavadního a nového stavu údajů KN – vstup pro Vymery (DesignConfig/vymery.h).
struct VymeryData
{
    // Řádky v pořadí kreslení: skupiny dosavadních parcel, v nich nové parcely, v nich díly.
    // Dosavadní parcela je vyplněná jen v prvním řádku skupiny, nová parcela jen v prvním
    // řádku svých dílů. Poslední řádek je součtový (soucet = true).
    std::vector<VymeryRow> rows;

    // --- součty (m²) ---
    int soucetDosavadni = 0;   // Σ výměr dosavadních parcel vstupujících do nového stavu
    int soucetNovy      = 0;   // Σ výměr parcel nového stavu
    int rozdil          = 0;   // soucetNovy − soucetDosavadni

    // --- způsob určení výměr ---
    // 2 = všechny parcely nového stavu mají výměru ze souřadnic (ZUV 2) → rozdíl jen
    //     ze zaokrouhlení, nejvýše 2 m² (bod 14.6), poznámka Vymery::noteZaokrouhleni
    // 0 = jinak → rozdíl v mezní odchylce (bod 14.10), poznámka Vymery::noteMezniOdchylka
    int zuv = 0;

    // ZUV 2 a |rozdil| > 2 m² → chyba v datech (builder vypíše varování, výkaz se přesto vytvoří)
    bool rozdilMimoToleranci = false;

    // Poznámky pod tabulkou, už vyplněné šablony z Vymery
    // (např. "*1) Rozdíl +1 m2 vzniklý zaokrouhlením výměr …").
    // Je-li rozdil ≠ 0, má součtový řádek dos_odkaz = "*1)" a tady je odpovídající text.
    QStringList poznamky;

    // valid = výkaz se vytvořil; jinak warnings říkají proč (objekt se do layoutu nepřidá)
    bool        valid = false;
    QStringList warnings;
};

// Výkaz BPEJ k parcelám nového stavu – vstup pro Bpej (DesignConfig/bpej.h).
struct BpejData
{
    // Jeden záznam = jedna dvojice parcela nového stavu × kód BPEJ, v pořadí kreslení.
    // Klíče bez předpony: parcela_kn, parcela_ze, kod, vymera_ha, vymera_m2h, vymera_m2, bpej_dil.
    std::vector<QMap<QString, QString>> records;

    // Řádky tabulky: levá polovina = prvních ceil(n/2) záznamů, pravá = zbytek.
    // Klíče s předponou l_ / r_ (Bpej::cells), prázdný klíč se nekreslí.
    std::vector<QMap<QString, QString>> rows;

    // valid = výkaz se vytvořil; jinak warnings říkají proč (objekt se do layoutu nepřidá)
    bool        valid = false;
    QStringList warnings;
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

    // Výkaz dosavadního a nového stavu údajů KN z bloku PAR
    // (dosavadní stav = PRIZNAK_KONTEXTU 1, nový stav = PRIZNAK_KONTEXTU 3, jako VfkDrawingBuilder).
    //
    // Zatím jen jednoduchý případ (rozhodnuto 2026-12-08): právě jedna dosavadní parcela,
    // která trvá i v novém stavu (stejné PAR.ID). Každá parcela nového stavu je pak jeden
    // díl této parcely (díl = celá nová parcela). Jinak valid = false a důvod ve warnings –
    // VFK neříká, ze které dosavadní parcely který díl je.
    //
    // - Čísla parcel přes VfkPar::parcelniCislo(), výměry rozdělené na ha | stovky m² | m².
    // - Druh pozemku: zkratka z číselníku DRUPOZ ve VFK, když tam je, jinak vestavěná tabulka.
    //   Způsob využití: jen z číselníku ZPVYPO ve VFK (jinak prázdné).
    // - Nové parcely: nejdřív ta, která pokračuje (stejné ID), pak podle čísla.
    // - zuv = 2, když mají všechny nové parcely ZPURVY 2, jinak 0.
    // - rozdil ≠ 0 → součtový řádek dos_odkaz = "*1)" + poznámka podle šablony z Vymery
    //   (ZUV 2: bod 14.6, nad 2 m² navíc varování; ZUV 0: bod 14.10).
    // - Číslo LV, typ stavby a způsob využití stavby ve VFK GP nejsou → zůstanou prázdné.
    static VymeryData vykazVymer(const VfkData &data);

    // Výkaz údajů o BPEJ k parcelám nového stavu z bloku BDP (PRIZNAK_KONTEXTU 3),
    // spárovaných s PAR nového stavu přes BDP.PAR_ID = PAR.ID.
    //
    // - Pořadí: parcely jako ve výkazu výměr (k.ú., druh číslování, kmen, poddělení),
    //   v parcele podle kódu BPEJ. Číslo parcely je v každém záznamu.
    // - Parcela PAR_TYPE "PZE" jde do sloupce zjednodušené evidence, jinak do KN.
    // - Výměry rozdělené na ha | stovky m² | m² jako ve výkazu výměr.
    // - Liší-li se součet výměr BPEJ parcely od její výměry, jen varování.
    // - "BPEJ na dílu parcely" ve VFK není → prázdné.
    // - Bez záznamů (žádné BDP nového stavu) valid = false.
    static BpejData vykazBpej(const VfkData &data);

};

#endif // VFKTABLEBUILDER_H
