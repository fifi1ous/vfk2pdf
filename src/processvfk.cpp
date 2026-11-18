#include "processvfk.h"
#include <iostream>

#include "vfk_maps.h"

ProcessVFK::ProcessVFK() {}

std::vector<VfkSObr> ProcessVFK::s_obr;
std::vector<VfkSPol> ProcessVFK::s_pol;
std::vector<VfkPar> ProcessVFK::par;

enum class Command { Unknown, parseSObr, parseSPol, parsePar };

Command getCommand(const QString& str) {
    static const QMap<QString, Command> stringToEnum = {
        {"&DSOBR", Command::parseSObr},
        {"&DSPOL", Command::parseSPol},
        {"&DPAR",    Command::parsePar}
    };
    return stringToEnum.value(str, Command::Unknown);
}


void ProcessVFK::loadVFK(const QString &filePath)
{
    QFile file(filePath);

    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qDebug() << "Could not open file:" << filePath;
        return;
    }

    QTextStream in(&file);

    while (!in.atEnd())
    {
        QString line = in.readLine();
        QStringList parts = line.split(";");

        if (!parts.isEmpty()) {
            switch (getCommand(parts[0])) {
            case Command::parseSObr:
                parseSObr(parts);
                break;
            case Command::parseSPol:
                parseSPol(parts);
                break;
            case Command::parsePar:
                parsePar(parts);
                break;
            default:
                break;
            }
        }

    }

    file.close();
};

void ProcessVFK::parseSObr(const QStringList &list)
{
    VfkSObr sobr;

    for (int i = 0; i < list.size(); ++i)
    {
        auto it = SOBR_MAP.find(i);
        if (it != SOBR_MAP.end())
        {
            it->second(sobr, list[i]);
        }
    }

    s_obr.push_back(sobr);
};

void ProcessVFK::parseSPol(const QStringList &list)
{
    VfkSPol spol;

    for (int i = 0; i < list.size(); ++i)
    {
        auto it = SPOL_MAP.find(i);
        if (it != SPOL_MAP.end())
        {
            it->second(spol, list[i]);
        }
    }

    s_pol.push_back(spol);
};

void ProcessVFK::parsePar(const QStringList &list)
{
    VfkPar par_line;

    for (int i = 0; i < list.size(); ++i)
    {
        auto it = PAR_MAP.find(i);
        if (it != PAR_MAP.end())
        {
            it->second(par_line, list[i]);
        }
    }

    par.push_back(par_line);
};

std::vector<VfkSObr> ProcessVFK::getSOBR()
{
    return s_obr;
};

std::vector<VfkSPol> ProcessVFK::getSPOL()
{
    return s_pol;
};

std::vector<VfkPar> ProcessVFK::getPAR()
{
    return par;
};
