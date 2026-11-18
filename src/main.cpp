#include <iostream>
#include <iomanip>
#include "processvfk.h"

#include <QString>

int main(int argc, char *argv[])
{
    // Usage: load_vfk [path/to/file.vfk]  (defaults to the sample in data/)
    QString path = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QStringLiteral(VFK_SAMPLE_PATH);
    ProcessVFK::loadVFK(path);

    std::vector<VfkSObr> sobr =  ProcessVFK::getSOBR();

    VfkSObr Bod1 = sobr.front();

    std::cout << std::fixed << std::setprecision(6);
    std::cout << "Y : " << Bod1.y << "   x : " << Bod1.x << "     "<< Bod1.cb_uplne   << std::endl;
    return 0;
}
