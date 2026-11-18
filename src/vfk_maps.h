#ifndef VFK_MAPS_H
#define VFK_MAPS_H

// Column-name -> setter maps for every typed VFK block.
//
// Columns are matched by NAME (taken from the &B header line of the block),
// not by position, so the parser keeps working when ČÚZK adds/reorders
// columns (e.g. CENA_NEMOVITOSTI in PAR, SOUCASTI/PS_ID/IDENT_PS, ...).
// Columns that are not listed here are simply skipped (they are still kept
// in VfkData::raw).

#include <functional>
#include <unordered_map>
#include <QHash>
#include <QList>
#include <QString>
#include "structures.h"

template <class T>
using FieldMap = std::unordered_map<QString, std::function<void(T &, const QString &)>>;

// --- value conversion ------------------------------------------------------
inline void vfkAssign(QString &dst, const QString &v)   { dst = v; }
inline void vfkAssign(double &dst, const QString &v)    { dst = v.toDouble(); }
inline void vfkAssign(long long &dst, const QString &v) { dst = v.toLongLong(); }
inline void vfkAssign(int &dst, const QString &v)       { dst = v.toInt(); }
inline void vfkAssign(short &dst, const QString &v)     { dst = v.toShort(); }

// field(&Struct::member) -> setter usable for Struct and any struct derived from it
template <class M, class B>
auto field(M B::*member)
{
    return [member](auto &s, const QString &v) { vfkAssign(s.*member, v); };
}

// adds the common history columns (STAV_DAT, DATUM_VZNIKU, ...)
template <class T>
FieldMap<T> withHist(FieldMap<T> m)
{
    m.insert({QStringLiteral("STAV_DAT"),         field(&VfkHist::stav_dat)});
    m.insert({QStringLiteral("DATUM_VZNIKU"),     field(&VfkHist::dat_vzniku)});
    m.insert({QStringLiteral("DATUM_ZANIKU"),     field(&VfkHist::dat_zaniku)});
    m.insert({QStringLiteral("PRIZNAK_KONTEXTU"), field(&VfkHist::priznak_kontextu)});
    m.insert({QStringLiteral("RIZENI_ID_VZNIKU"), field(&VfkHist::rizeni_id_vzniku)});
    m.insert({QStringLiteral("RIZENI_ID_ZANIKU"), field(&VfkHist::rizeni_id_zaniku)});
    return m;
}

// ===========================================================================
// 1. GRAPHICS
// ===========================================================================
inline const FieldMap<VfkSObr> SOBR_MAP = {
    {"ID",           field(&VfkSObr::id)},
    {"STAV_DAT",     field(&VfkSObr::stav_dat)},
    {"KATUZE_KOD",   field(&VfkSObr::ku)},
    {"CISLO_ZPMZ",   field(&VfkSObr::zpmz)},
    {"CISLO_TL",     field(&VfkSObr::tl)},
    {"CISLO_BODU",   field(&VfkSObr::cb)},
    {"UPLNE_CISLO",  field(&VfkSObr::cb_uplne)},
    {"SOURADNICE_Y", field(&VfkSObr::y)},
    {"SOURADNICE_X", field(&VfkSObr::x)},
    {"KODCHB_KOD",   field(&VfkSObr::kk)},
};

inline const FieldMap<VfkSbp> SBP_MAP = withHist<VfkSbp>({
    {"ID",                  field(&VfkSbp::id)},
    {"BP_ID",               field(&VfkSbp::bp_id)},
    {"PORADOVE_CISLO_BODU", field(&VfkSbp::poradove_cislo_bodu)},
    {"OB_ID",               field(&VfkSbp::ob_id)},
    {"HP_ID",               field(&VfkSbp::hp_id)},
    {"DPM_ID",              field(&VfkSbp::dpm_id)},
    {"PARAMETRY_SPOJENI",   field(&VfkSbp::parametry_spojeni)},
    {"ZVB_ID",              field(&VfkSbp::zvb_id)},
});

inline const FieldMap<VfkSbm> SBM_MAP = withHist<VfkSbm>({
    {"PORADOVE_CISLO_BODU", field(&VfkSbm::poradove_cislo_bodu)},
    {"SOURADNICE_Y",        field(&VfkSbm::y)},
    {"SOURADNICE_X",        field(&VfkSbm::x)},
    {"OP_ID",               field(&VfkSbm::op_id)},
    {"DPM_ID",              field(&VfkSbm::dpm_id)},
    {"HBPEJ_ID",            field(&VfkSbm::hbpej_id)},
    {"PARAMETRY_SPOJENI",   field(&VfkSbm::parametry_spojeni)},
});

inline const FieldMap<VfkHp> HP_MAP = withHist<VfkHp>({
    {"ID",         field(&VfkHp::id)},
    {"TYPPPD_KOD", field(&VfkHp::typppd_kod)},
    {"PAR_ID_1",   field(&VfkHp::par_id_1)},
    {"PAR_ID_2",   field(&VfkHp::par_id_2)},
});

inline const FieldMap<VfkOp> OP_MAP = withHist<VfkOp>({
    {"ID",           field(&VfkOp::id)},
    {"TYPPPD_KOD",   field(&VfkOp::typppd_kod)},
    {"SOURADNICE_Y", field(&VfkOp::y)},
    {"SOURADNICE_X", field(&VfkOp::x)},
    {"TEXT",         field(&VfkOp::text)},
    {"VELIKOST",     field(&VfkOp::velikost)},
    {"UHEL",         field(&VfkOp::uhel)},
    {"PAR_ID",       field(&VfkOp::par_id)},
    {"OPAR_TYPE",    field(&VfkOp::opar_type)},
    {"VZTAZNY_BOD",  field(&VfkOp::vztazny_bod)},
});

inline const FieldMap<VfkOb> OB_MAP = withHist<VfkOb>({
    {"ID",           field(&VfkOb::id)},
    {"TYPPPD_KOD",   field(&VfkOb::typppd_kod)},
    {"SOURADNICE_Y", field(&VfkOb::y)},
    {"SOURADNICE_X", field(&VfkOb::x)},
    {"VELIKOST",     field(&VfkOb::velikost)},
    {"UHEL",         field(&VfkOb::uhel)},
    {"BUD_ID",       field(&VfkOb::bud_id)},
    {"OBRBUD_TYPE",  field(&VfkOb::obrbud_type)},
});

inline const FieldMap<VfkDpm> DPM_MAP = withHist<VfkDpm>({
    {"ID",           field(&VfkDpm::id)},
    {"TYPPPD_KOD",   field(&VfkDpm::typppd_kod)},
    {"SOURADNICE_Y", field(&VfkDpm::y)},
    {"SOURADNICE_X", field(&VfkDpm::x)},
    {"TEXT",         field(&VfkDpm::text)},
    {"VELIKOST",     field(&VfkDpm::velikost)},
    {"UHEL",         field(&VfkDpm::uhel)},
    {"BP_ID",        field(&VfkDpm::bp_id)},
    {"DPM_TYPE",     field(&VfkDpm::dpm_type)},
    {"VZTAZNY_BOD",  field(&VfkDpm::vztazny_bod)},
    {"KATUZE_KOD",   field(&VfkDpm::ku)},
});

inline const FieldMap<VfkObbp> OBBP_MAP = withHist<VfkObbp>({
    {"ID",           field(&VfkObbp::id)},
    {"TYPPPD_KOD",   field(&VfkObbp::typppd_kod)},
    {"SOURADNICE_Y", field(&VfkObbp::y)},
    {"SOURADNICE_X", field(&VfkObbp::x)},
    {"TEXT",         field(&VfkObbp::text)},
    {"VELIKOST",     field(&VfkObbp::velikost)},
    {"UHEL",         field(&VfkObbp::uhel)},
    {"BP_ID",        field(&VfkObbp::bp_id)},
    {"OBBP_TYPE",    field(&VfkObbp::obbp_type)},
    {"VZTAZNY_BOD",  field(&VfkObbp::vztazny_bod)},
});

inline const FieldMap<VfkZvb> ZVB_MAP = withHist<VfkZvb>({
    {"ID",         field(&VfkZvb::id)},
    {"TYPPPD_KOD", field(&VfkZvb::typppd_kod)},
    {"KATUZE_KOD", field(&VfkZvb::ku)},
    {"HJPV_ID",    field(&VfkZvb::hjpv_id)},
});

inline const FieldMap<VfkPom> POM_MAP = withHist<VfkPom>({
    {"ID",          field(&VfkPom::id)},
    {"TYPPPD_KOD",  field(&VfkPom::typppd_kod)},
    {"TEXT",        field(&VfkPom::text)},
    {"VELIKOST",    field(&VfkPom::velikost)},
    {"UHEL",        field(&VfkPom::uhel)},
    {"VZTAZNY_BOD", field(&VfkPom::vztazny_bod)},
    {"KATUZE_KOD",  field(&VfkPom::ku)},
});

inline const FieldMap<VfkSpom> SPOM_MAP = withHist<VfkSpom>({
    {"PORADOVE_CISLO_BODU", field(&VfkSpom::poradove_cislo_bodu)},
    {"SOURADNICE_Y",        field(&VfkSpom::y)},
    {"SOURADNICE_X",        field(&VfkSpom::x)},
    {"POM_ID",              field(&VfkSpom::pom_id)},
    {"PARAMETRY_SPOJENI",   field(&VfkSpom::parametry_spojeni)},
});

inline const FieldMap<VfkObdebo> OBDEBO_MAP = withHist<VfkObdebo>({
    {"ID",            field(&VfkObdebo::id)},
    {"PAR_ID",        field(&VfkObdebo::par_id)},
    {"BUD_ID",        field(&VfkObdebo::bud_id)},
    {"TYPBUD_KOD",    field(&VfkObdebo::typbud_kod)},
    {"CISLO_DOMOVNI", field(&VfkObdebo::cislo_domovni)},
    {"SOURADNICE_Y",  field(&VfkObdebo::y)},
    {"SOURADNICE_X",  field(&VfkObdebo::x)},
});

// ===========================================================================
// 2. VYMERA
// ===========================================================================
inline const FieldMap<VfkPar> PAR_MAP = withHist<VfkPar>({
    {"ID",                  field(&VfkPar::id)},
    {"PKN_ID",              field(&VfkPar::pkn_id)},
    {"PAR_TYPE",            field(&VfkPar::par_type)},
    {"KATUZE_KOD",          field(&VfkPar::kat_uz_kod)},
    {"KATUZE_KOD_PUV",      field(&VfkPar::kat_uz_kod_puv)},
    {"DRUH_CISLOVANI_PAR",  field(&VfkPar::druh_cislovani)},
    {"KMENOVE_CISLO_PAR",   field(&VfkPar::kmenove_cislo_par)},
    {"ZDPAZE_KOD",          field(&VfkPar::zdpaze_kod)},
    {"PODDELENI_CISLA_PAR", field(&VfkPar::podeleni_cisla_par)},
    {"DIL_PARCELY",         field(&VfkPar::dil_parcely)},
    {"MAPLIS_KOD",          field(&VfkPar::maplis_kod)},
    {"ZPURVY_KOD",          field(&VfkPar::zp_ur_vym)},
    {"DRUPOZ_KOD",          field(&VfkPar::druh_poz)},
    {"ZPVYPA_KOD",          field(&VfkPar::zpus_vyuz)},
    {"TYP_PARCELY",         field(&VfkPar::typ_parcely)},
    {"VYMERA_PARCELY",      field(&VfkPar::vymera)},
    {"CENA_NEMOVITOSTI",    field(&VfkPar::cena_nemovitosti)},
    {"DEFINICNI_BOD_PAR",   field(&VfkPar::def_bod)},
    {"TEL_ID",              field(&VfkPar::tel_id)},
    {"PAR_ID",              field(&VfkPar::par_id)},
    {"BUD_ID",              field(&VfkPar::bud_id)},
    {"IDENT_BUD",           field(&VfkPar::ident_bud)},
    {"SOUCASTI",            field(&VfkPar::soucasti)},
    {"SOUCASTI_T1",         field(&VfkPar::soucasti)},   // name used in PARG
    {"PS_ID",               field(&VfkPar::ps_id)},
    {"IDENT_PS",            field(&VfkPar::ident_ps)},
});

inline const FieldMap<VfkBud> BUD_MAP = withHist<VfkBud>({
    {"ID",               field(&VfkBud::id)},
    {"TYPBUD_KOD",       field(&VfkBud::typbud_kod)},
    {"CAOBCE_KOD",       field(&VfkBud::caobce_kod)},
    {"CISLO_DOMOVNI",    field(&VfkBud::cislo_domovni)},
    {"CENA_NEMOVITOSTI", field(&VfkBud::cena_nemovitosti)},
    {"ZPVYBU_KOD",       field(&VfkBud::zpvybu_kod)},
    {"TEL_ID",           field(&VfkBud::tel_id)},
    {"DOCASNA_STAVBA",   field(&VfkBud::docasna_stavba)},
    {"JE_SOUCASTI",      field(&VfkBud::je_soucasti)},
    {"PS_ID",            field(&VfkBud::ps_id)},
});

// ===========================================================================
// 3. BPEJ
// ===========================================================================
inline const FieldMap<VfkBdp> BDP_MAP = withHist<VfkBdp>({
    {"PAR_ID",   field(&VfkBdp::par_id)},
    {"BPEJ_KOD", field(&VfkBdp::bpej_kod)},
    {"VYMERA",   field(&VfkBdp::vymera)},
});

inline const FieldMap<VfkHbpej> HBPEJ_MAP = withHist<VfkHbpej>({
    {"ID",                 field(&VfkHbpej::id)},
    {"TYPPPD_KOD",         field(&VfkHbpej::typppd_kod)},
    {"BPEJ_KOD_HRANICE_1", field(&VfkHbpej::bpej_kod_hranice_1)},
    {"BPEJ_KOD_HRANICE_2", field(&VfkHbpej::bpej_kod_hranice_2)},
    {"KATUZE_KOD",         field(&VfkHbpej::ku)},
});

inline const FieldMap<VfkObpej> OBPEJ_MAP = withHist<VfkObpej>({
    {"ID",           field(&VfkObpej::id)},
    {"TYPPPD_KOD",   field(&VfkObpej::typppd_kod)},
    {"SOURADNICE_Y", field(&VfkObpej::y)},
    {"SOURADNICE_X", field(&VfkObpej::x)},
    {"TEXT",         field(&VfkObpej::text)},
    {"VELIKOST",     field(&VfkObpej::velikost)},
    {"UHEL",         field(&VfkObpej::uhel)},
    {"BPEJ_KOD",     field(&VfkObpej::bpej_kod)},
    {"KATUZE_KOD",   field(&VfkObpej::ku)},
    {"VZTAZNY_BOD",  field(&VfkObpej::vztazny_bod)},
});

// ===========================================================================
// 4. NEW COORDINATES
// ===========================================================================
inline const FieldMap<VfkSPol> SPOL_MAP = {
    {"ID",             field(&VfkSPol::id)},
    {"STAV_DAT",       field(&VfkSPol::stav_dat)},
    {"KATUZE_KOD",     field(&VfkSPol::ku)},
    {"CISLO_ZPMZ",     field(&VfkSPol::zpmz)},
    {"CISLO_TL",       field(&VfkSPol::tl)},
    {"CISLO_BODU",     field(&VfkSPol::cb)},
    {"UPLNE_CISLO",    field(&VfkSPol::cb_uplne)},
    {"SOURADNICE_Y",   field(&VfkSPol::y)},
    {"SOURADNICE_X",   field(&VfkSPol::x)},
    {"KODCHB_KOD",     field(&VfkSPol::kk)},
    {"KATUZE_KOD_MER", field(&VfkSPol::ku_kod_mereni)},
    {"CISLO_ZPMZ_MER", field(&VfkSPol::zpmz_cislo_mereni)},
};

// ===========================================================================
// 5. AUTHOR / CHANGE
// ===========================================================================
inline const FieldMap<VfkZpmz> ZPMZ_MAP = {
    {"KATUZE_KOD",             field(&VfkZpmz::ku)},
    {"CISLO_ZPMZ",             field(&VfkZpmz::cislo_zpmz)},
    {"PPZ_ID",                 field(&VfkZpmz::ppz_id)},
    {"STAV_ZPMZ",              field(&VfkZpmz::stav_zpmz)},
    {"MERICKY_NACRT",          field(&VfkZpmz::mericky_nacrt)},
    {"ZAPISNIK_PODROB_MERENI", field(&VfkZpmz::zapisnik_podrob_mereni)},
    {"VYPOCET_PROTOKOL_VYMER", field(&VfkZpmz::vypocet_protokol_vymer)},
    {"TYPSOS_KOD",             field(&VfkZpmz::typsos_kod)},
};

inline const FieldMap<VfkNz> NZ_MAP = {
    {"ID",                      field(&VfkNz::id)},
    {"STAV_NZ",                 field(&VfkNz::stav_nz)},
    {"NZ_TYPE",                 field(&VfkNz::nz_type)},
    {"PORIZENI_DAT_NZ",         field(&VfkNz::porizeni_dat_nz)},
    {"RIZENI_ID",               field(&VfkNz::rizeni_id)},
    {"CISLO_PLANU",             field(&VfkNz::cislo_planu)},
    {"VYHOTOVIL",               field(&VfkNz::vyhotovil)},
    {"OZNACENI_MAPOVEHO_LISTU", field(&VfkNz::oznaceni_mapoveho_listu)},
};

inline const FieldMap<VfkNzzp> NZZP_MAP = {
    {"NZ_ID",           field(&VfkNzzp::nz_id)},
    {"ZPMZ_CISLO_ZPMZ", field(&VfkNzzp::zpmz_cislo_zpmz)},
    {"ZPMZ_KATUZE_KOD", field(&VfkNzzp::zpmz_katuze_kod)},
};

inline const FieldMap<VfkNzu> NZU_MAP = {
    {"NZ_ID",       field(&VfkNzu::nz_id)},
    {"U_KOD",       field(&VfkNzu::u_kod)},
    {"CREATED_BY",  field(&VfkNzu::created_by)},
    {"CREATE_DATE", field(&VfkNzu::create_date)},
    {"UPDATED_BY",  field(&VfkNzu::updated_by)},
    {"UPDATE_DATE", field(&VfkNzu::update_date)},
};

inline const FieldMap<VfkNzml> NZML_MAP = {
    {"NZ_ID",       field(&VfkNzml::nz_id)},
    {"ML_ID",       field(&VfkNzml::ml_id)},
    {"CREATED_BY",  field(&VfkNzml::created_by)},
    {"CREATE_DATE", field(&VfkNzml::create_date)},
    {"UPDATED_BY",  field(&VfkNzml::updated_by)},
    {"UPDATE_DATE", field(&VfkNzml::update_date)},
};

// ===========================================================================
// Which group every block code belongs to (used also for untyped blocks,
// e.g. code lists, so they end up in a sensible group in the export).
// vfkGroupOf() gives the main group; vfkGroupsOf() all groups the block
// appears in (SOBR is both in Graphics and in NewCoordinates).
// ===========================================================================
inline VfkGroup vfkGroupOf(const QString &blockCode)
{
    static const QHash<QString, VfkGroup> groups = {
        // 1. graphics - prvky katastrální mapy
        {"SOBR", VfkGroup::Graphics},  {"SBP", VfkGroup::Graphics},   {"SBM", VfkGroup::Graphics},
        {"HP", VfkGroup::Graphics},    {"OP", VfkGroup::Graphics},    {"OB", VfkGroup::Graphics},
        {"DPM", VfkGroup::Graphics},   {"OBBP", VfkGroup::Graphics},  {"ZVB", VfkGroup::Graphics},
        {"POM", VfkGroup::Graphics},   {"SPOM", VfkGroup::Graphics},  {"OBDEBO", VfkGroup::Graphics},
        {"SBPG", VfkGroup::Graphics},  {"SBMG", VfkGroup::Graphics},  {"HPG", VfkGroup::Graphics},
        {"OPG", VfkGroup::Graphics},   {"OBG", VfkGroup::Graphics},   {"DPMG", VfkGroup::Graphics},
        {"ZVBG", VfkGroup::Graphics},  {"OBDEBOG", VfkGroup::Graphics},
        {"TYPPPD", VfkGroup::Graphics}, {"KODCHB", VfkGroup::Graphics}, {"TYPSOS", VfkGroup::Graphics},
        // 2. vymera - nemovitosti
        {"PAR", VfkGroup::Vymera},     {"BUD", VfkGroup::Vymera},     {"CABU", VfkGroup::Vymera},
        {"PARG", VfkGroup::Vymera},    {"BUDG", VfkGroup::Vymera},    {"SRST", VfkGroup::Vymera},
        {"DRUPOZ", VfkGroup::Vymera},  {"ZPVYPO", VfkGroup::Vymera},  {"ZPURVY", VfkGroup::Vymera},
        {"ZDPAZE", VfkGroup::Vymera},  {"TYPBUD", VfkGroup::Vymera},  {"ZPVYBU", VfkGroup::Vymera},
        {"MAPLIS", VfkGroup::Vymera},  {"KATUZE", VfkGroup::Vymera},  {"OBCE", VfkGroup::Vymera},
        {"RECI", VfkGroup::Vymera},    {"DOCI", VfkGroup::Vymera},    {"DOHICI", VfkGroup::Vymera},
        // 3. BPEJ
        {"BDP", VfkGroup::Bpej},       {"HBPEJ", VfkGroup::Bpej},     {"OBPEJ", VfkGroup::Bpej},
        {"BDPG", VfkGroup::Bpej},      {"HBPEJG", VfkGroup::Bpej},    {"OBPEJG", VfkGroup::Bpej},
        // 4. new coordinates
        {"SPOL", VfkGroup::NewCoordinates}, {"REZBP", VfkGroup::NewCoordinates},
        // 5. author / change
        {"ZPMZ", VfkGroup::AuthorChange}, {"NZ", VfkGroup::AuthorChange},  {"NZZP", VfkGroup::AuthorChange},
        {"NZU", VfkGroup::AuthorChange},  {"NZML", VfkGroup::AuthorChange},
        {"RIZENI", VfkGroup::AuthorChange}, {"RIZKU", VfkGroup::AuthorChange},
        {"TYPRIZ", VfkGroup::AuthorChange},
    };
    return groups.value(blockCode, VfkGroup::Other);
}

inline QList<VfkGroup> vfkGroupsOf(const QString &blockCode)
{
    QList<VfkGroup> out{vfkGroupOf(blockCode)};
    if (blockCode == QLatin1String("SOBR"))
        out << VfkGroup::NewCoordinates;
    return out;
}

inline QString vfkGroupName(VfkGroup g)
{
    switch (g) {
    case VfkGroup::Graphics:       return QStringLiteral("graphics");
    case VfkGroup::Vymera:         return QStringLiteral("vymera");
    case VfkGroup::Bpej:           return QStringLiteral("bpej");
    case VfkGroup::NewCoordinates: return QStringLiteral("new_coordinates");
    case VfkGroup::AuthorChange:   return QStringLiteral("author_change");
    case VfkGroup::Other:          break;
    }
    return QStringLiteral("other");
}

#endif // VFK_MAPS_H
