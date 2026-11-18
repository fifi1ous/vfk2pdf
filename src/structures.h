#ifndef STRUCTURES_H
#define STRUCTURES_H

#include <QString>

struct VfkSObr
{
    long long id;
    short stav_dat;
    int ku;
    int zpmz;
    int tl;
    int cb;
    int cb_uplne;
    double y;
    double x;
    short kk;
};

struct VfkSPol
{
    long long id;
    short stav_dat;
    int ku;
    int zpmz;
    int tl;
    int cb;
    int cb_uplne;
    double y;
    double x;
    short kk;
    int ku_kod_mereni;
    int zpmz_cislo_mereni;
};

struct  VfkPar
{
    long long id;
    short stav_dat;
    QString dat_vzniku;
    QString dat_zaniku;
    short priznak_kontextu;
    long long rizeni_id_vzniku;
    long long rizeni_id_zaniku;
    long long pkn_id;
    int par_type;
    int kat_uz_kod;
    int kat_uz_kod_puv;
    short druh_cislovani;
    int kmenove_cislo_par;
    short zdpace_kod;
    short podeleni_cisla_par;
    short dil_parcely;
    long long maplis_kod;
    short zp_ur_vym;
    short druh_poz;
    int zpus_vyuz;
    short typ_parcely;
    int vymera;
    QString def_bod;
    long long tel_id;
    long long par_id;
    long long bud_id;
    QString ident_bud;
    QString soucasti;
    long long ps_id;
    QString ident_ps;
};

#endif // STRUCTURES_H
