#ifndef PROCESSVFK_H
#define PROCESSVFK_H

#include <QString>
#include <QStringList>
#include <vector>
#include "structures.h"

class ProcessVFK
{
private:
    static VfkData data;

public:
    ProcessVFK();

    // Načte celý soubor VFK. Vrací false, pokud soubor nejde otevřít.
    static bool loadVFK(const QString &filePath);

    // Zapíše všechna načtená data do souboru JSON, rozdělená do 5 skupin
    // (graphics, vymera, bpej, new_coordinates, author_change) + "other".
    static bool exportJson(const QString &filePath);

    // Rozdělí jeden záznam VFK na pole (zvládá uvozovky "..." a zdvojené "").
    static QStringList splitLine(const QString &line);

    // --- celý obsah / pět skupin ----------------------------------------
    static const VfkData           &getData()           { return data; }
    static const VfkGraphics       &getGraphics()       { return data.graphics; }
    static const VfkVymera         &getVymera()         { return data.vymera; }
    static const VfkBpej           &getBpej()           { return data.bpej; }
    static const VfkNewCoordinates &getNewCoordinates() { return data.coordinates; }
    static const VfkAuthorChange   &getAuthorChange()   { return data.author; }

    // --- ponecháno kvůli kompatibilitě s předchozí verzí -----------------
    static std::vector<VfkSObr> getSOBR() { return data.graphics.sobr; }
    static std::vector<VfkSPol> getSPOL() { return data.coordinates.spol; }
    static std::vector<VfkPar>  getPAR()  { return data.vymera.par; }
};

#endif // PROCESSVFK_H
