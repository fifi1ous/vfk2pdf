#ifndef PROCESSVFK_H
#define PROCESSVFK_H

#include <QFile>
#include <QTextStream>
#include <QStringList>
#include <QDebug>
#include "structures.h"

class ProcessVFK
{
private:
    static std::vector<VfkSObr> s_obr;
    static std::vector<VfkSPol> s_pol;
    static std::vector<VfkPar> par;


    static void parseSObr(const QStringList &list);
    static void parseSPol(const QStringList &list);
    static void parsePar(const QStringList &list);

public:
    ProcessVFK();
    static void loadVFK(const QString &filePath);

    static std::vector<VfkSObr> getSOBR();
    static std::vector<VfkSPol> getSPOL();
    static std::vector<VfkPar> getPAR();
};

#endif // PROCESSVFK_H
