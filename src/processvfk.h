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

    // Reads the whole VFK file. Returns false if the file cannot be opened.
    static bool loadVFK(const QString &filePath);

    // Writes all loaded data into a JSON file, organised into the 5 groups
    // (graphics, vymera, bpej, new_coordinates, author_change) + "other".
    static bool exportJson(const QString &filePath);

    // Splits one VFK record into fields (handles "..." quoting and "" escapes).
    static QStringList splitLine(const QString &line);

    // --- whole content / the five groups ---------------------------------
    static const VfkData           &getData()           { return data; }
    static const VfkGraphics       &getGraphics()       { return data.graphics; }
    static const VfkVymera         &getVymera()         { return data.vymera; }
    static const VfkBpej           &getBpej()           { return data.bpej; }
    static const VfkNewCoordinates &getNewCoordinates() { return data.coordinates; }
    static const VfkAuthorChange   &getAuthorChange()   { return data.author; }

    // --- kept for compatibility with the previous version -----------------
    static std::vector<VfkSObr> getSOBR() { return data.graphics.sobr; }
    static std::vector<VfkSPol> getSPOL() { return data.coordinates.spol; }
    static std::vector<VfkPar>  getPAR()  { return data.vymera.par; }
};

#endif // PROCESSVFK_H
