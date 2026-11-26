#include "processvfk.h"

#include <QDebug>
#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextStream>
#include <functional>
#include <map>

#include "vfk_maps.h"

VfkData ProcessVFK::data;

ProcessVFK::ProcessVFK() {}

namespace {

// Rozparsuje jeden řádek &D (hodnoty bez tokenu "&Dxxx") daného bloku.
using BlockParser = std::function<void(const VfkRawBlock &block, const QStringList &values)>;

template <class T>
BlockParser makeParser(const FieldMap<T> &map, std::vector<T> &out)
{
    return [&map, &out](const VfkRawBlock &block, const QStringList &values) {
        T rec{};
        const qsizetype n = qMin(block.columns.size(), values.size());
        for (qsizetype i = 0; i < n; ++i) {
            const auto it = map.find(block.columns[i]);
            if (it != map.end())
                it->second(rec, values[i]);
        }
        out.push_back(std::move(rec));
    };
}

// Kód bloku -> typovaný parser. Bloky, které tu nejsou, se uchovají jen jako surový text.
QHash<QString, BlockParser> buildParsers(VfkData &d)
{
    auto &g = d.graphics;
    auto &v = d.vymera;
    auto &b = d.bpej;
    auto &c = d.coordinates;
    auto &a = d.author;

    return {
        // 1. grafika
        // SOBR jde do grafiky (kreslí se z něj linie) i do nových souřadnic
        // (seznam souřadnic ukazuje souřadnice obrazu v mapě vedle měřených)
        {"SOBR",    [sobrG = makeParser(SOBR_MAP, g.sobr),
                     sobrC = makeParser(SOBR_MAP, c.sobr)](const VfkRawBlock &blk, const QStringList &vals) {
                        sobrG(blk, vals);
                        sobrC(blk, vals);
                    }},
        {"SBP",     makeParser(SBP_MAP,    g.sbp)},
        {"SBM",     makeParser(SBM_MAP,    g.sbm)},
        {"HP",      makeParser(HP_MAP,     g.hp)},
        {"OP",      makeParser(OP_MAP,     g.op)},
        {"OB",      makeParser(OB_MAP,     g.ob)},
        {"DPM",     makeParser(DPM_MAP,    g.dpm)},
        {"OBBP",    makeParser(OBBP_MAP,   g.obbp)},
        {"ZVB",     makeParser(ZVB_MAP,    g.zvb)},
        {"POM",     makeParser(POM_MAP,    g.pom)},
        {"SPOM",    makeParser(SPOM_MAP,   g.spom)},
        {"OBDEBO",  makeParser(OBDEBO_MAP, g.obdebo)},
        {"SBPG",    makeParser(SBP_MAP,    g.sbp_g)},
        {"SBMG",    makeParser(SBM_MAP,    g.sbm_g)},
        {"HPG",     makeParser(HP_MAP,     g.hp_g)},
        {"OPG",     makeParser(OP_MAP,     g.op_g)},
        {"OBG",     makeParser(OB_MAP,     g.ob_g)},
        {"DPMG",    makeParser(DPM_MAP,    g.dpm_g)},
        {"ZVBG",    makeParser(ZVB_MAP,    g.zvb_g)},
        {"OBDEBOG", makeParser(OBDEBO_MAP, g.obdebo_g)},
        // 2. vymera
        {"PAR",     makeParser(PAR_MAP,    v.par)},
        {"BUD",     makeParser(BUD_MAP,    v.bud)},
        {"PARG",    makeParser(PAR_MAP,    v.par_g)},
        {"BUDG",    makeParser(BUD_MAP,    v.bud_g)},
        // 3. BPEJ
        {"BDP",     makeParser(BDP_MAP,    b.bdp)},
        {"HBPEJ",   makeParser(HBPEJ_MAP,  b.hbpej)},
        {"OBPEJ",   makeParser(OBPEJ_MAP,  b.obpej)},
        {"BDPG",    makeParser(BDP_MAP,    b.bdp_g)},
        {"HBPEJG",  makeParser(HBPEJ_MAP,  b.hbpej_g)},
        {"OBPEJG",  makeParser(OBPEJ_MAP,  b.obpej_g)},
        // 4. nové souřadnice
        {"SPOL",    makeParser(SPOL_MAP,   c.spol)},
        // 5. autor / změna
        {"ZPMZ",    makeParser(ZPMZ_MAP,   a.zpmz)},
        {"NZ",      makeParser(NZ_MAP,     a.nz)},
        {"NZZP",    makeParser(NZZP_MAP,   a.nzzp)},
        {"NZU",     makeParser(NZU_MAP,    a.nzu)},
        {"NZML",    makeParser(NZML_MAP,   a.nzml)},
    };
}

// "ID N30" -> sloupec "ID", typ "N30"
VfkRawBlock makeBlockDefinition(const QStringList &defs)
{
    VfkRawBlock block;
    for (const QString &def : defs) {
        const QString d = def.trimmed();
        const qsizetype space = d.indexOf(QLatin1Char(' '));
        block.columns << (space < 0 ? d : d.left(space));
        block.types   << (space < 0 ? QString() : d.mid(space + 1).trimmed());
    }
    return block;
}

// Řádky hlavičky, které definují malou tabulku (omezující podmínky, kap. 1.1.9-1.1.11)
bool isHeaderTable(const QString &key)
{
    return key == QLatin1String("KATUZE") || key == QLatin1String("OPSUB")
           || key == QLatin1String("PAR");
}

void parseHeaderLine(VfkHeader &h, const QString &key, const QStringList &values)
{
    h.all[key] += values;   // POLYGDATA apod. se může vyskytnout víckrát
    const QString v = values.value(0);

    if      (key == QLatin1String("VERZE"))     h.verze = v;
    else if (key == QLatin1String("VYTVORENO")) h.vytvoreno = v;
    else if (key == QLatin1String("PUVOD"))     h.puvod = v;
    else if (key == QLatin1String("CODEPAGE"))  h.codepage = v;
    else if (key == QLatin1String("SKUPINA"))   h.skupina = values;
    else if (key == QLatin1String("JMENO"))     h.jmeno = v;
    else if (key == QLatin1String("PLATNOST"))  h.platnost = values;
    else if (key == QLatin1String("ZMENY"))     h.zmeny = v;
    else if (key == QLatin1String("PM"))        h.pm = v;
    else if (key == QLatin1String("POLYG"))     h.polyg = v;
    else if (key == QLatin1String("OSOBDATA"))  h.osobdata = v;
}

// surová hodnota + typ sloupce -> hodnota JSON (čísla jako čísla, prázdné jako null)
QJsonValue toJson(const QString &type, const QString &value)
{
    if (value.isEmpty())
        return QJsonValue(QJsonValue::Null);
    if (type.startsWith(QLatin1Char('N'))) {
        bool ok = false;
        if (type.contains(QLatin1Char('.')) || value.contains(QLatin1Char('.'))) {
            const double d = value.toDouble(&ok);
            if (ok) return d;
        } else {
            const qint64 i = value.toLongLong(&ok);
            if (ok) return i;
        }
    }
    return value;
}

QJsonArray blockToJson(const VfkRawBlock &block)
{
    QJsonArray rows;
    for (const QStringList &row : block.rows) {
        QJsonObject o;
        for (qsizetype i = 0; i < row.size(); ++i) {
            const QString col = i < block.columns.size() ? block.columns[i]
                                                         : QStringLiteral("COL_%1").arg(i + 1);
            o[col] = toJson(block.types.value(i), row[i]);
        }
        rows.append(o);
    }
    return rows;
}

} // namespace

QStringList ProcessVFK::splitLine(const QString &line)
{
    QStringList out;
    QString cur;
    bool inQuotes = false;

    for (qsizetype i = 0; i < line.size(); ++i) {
        const QChar ch = line.at(i);
        if (inQuotes) {
            if (ch == QLatin1Char('"')) {
                if (i + 1 < line.size() && line.at(i + 1) == QLatin1Char('"')) {
                    cur += QLatin1Char('"');   // "" uvnitř textu -> "
                    ++i;
                } else {
                    inQuotes = false;
                }
            } else {
                cur += ch;
            }
        } else if (ch == QLatin1Char('"')) {
            inQuotes = true;
        } else if (ch == QLatin1Char(';')) {
            out << cur;
            cur.clear();
        } else {
            cur += ch;
        }
    }
    out << cur;
    return out;
}

bool ProcessVFK::loadVFK(const QString &filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qWarning() << "Could not open file:" << filePath;
        return false;
    }

    data = VfkData{};
    const QHash<QString, BlockParser> parsers = buildParsers(data);
    QHash<QString, bool> definedInHeader;   // kód bloku -> sloupce pocházejí z řádku &H

    QTextStream in(&file);
    in.setEncoding(QStringConverter::Utf8);

    while (!in.atEnd()) {
        QString line = in.readLine();

        // '¤' na konci = textová hodnota pokračuje na dalším řádku (kap. 1)
        while (line.endsWith(QChar(0x00A4)) && !in.atEnd()) {
            line.chop(1);
            line += QLatin1Char('\n') + in.readLine();
        }

        if (line.size() < 2 || line.at(0) != QLatin1Char('&'))
            continue;

        QStringList parts = splitLine(line);
        const QChar kind = line.at(1);
        const QString code = parts.takeFirst().mid(2);   // "&DPAR" -> "PAR"

        if (kind == QLatin1Char('H')) {
            if (isHeaderTable(code) && !parts.isEmpty() && parts.first().contains(QLatin1Char(' '))) {
                data.author.header.restrictions[code] = makeBlockDefinition(parts);
                definedInHeader[code] = true;
            } else {
                parseHeaderLine(data.author.header, code, parts);
            }
        } else if (kind == QLatin1Char('B')) {
            data.raw[code] = makeBlockDefinition(parts);
            definedInHeader[code] = false;
        } else if (kind == QLatin1Char('D')) {
            if (definedInHeader.value(code, false)) {
                data.author.header.restrictions[code].rows.push_back(parts);
                continue;
            }
            VfkRawBlock &block = data.raw[code];
            if (block.columns.isEmpty())
                qWarning() << "Data line without block definition (&B) for block" << code;
            block.rows.push_back(parts);

            const auto it = parsers.constFind(code);
            if (it != parsers.constEnd())
                it.value()(block, parts);
        } else if (kind == QLatin1Char('K')) {
            break;   // konec souboru
        }
    }

    file.close();
    return true;
}

bool ProcessVFK::exportJson(const QString &filePath)
{
    std::map<VfkGroup, QJsonObject> groups;

    // hlavička -> skupina autor / změna
    const VfkHeader &h = data.author.header;
    QJsonObject header;
    for (const auto &[key, values] : h.all)
        header[key] = values.size() == 1 ? QJsonValue(values.first())
                                         : QJsonValue(QJsonArray::fromStringList(values));
    QJsonObject restrictions;
    for (const auto &[key, block] : h.restrictions)
        restrictions[key] = blockToJson(block);
    if (!restrictions.isEmpty())
        header[QStringLiteral("RESTRICTIONS")] = restrictions;
    groups[VfkGroup::AuthorChange][QStringLiteral("HEADER")] = header;

    // každý datový blok do jeho skupiny
    for (const auto &[code, block] : data.raw)
        for (VfkGroup g : vfkGroupsOf(code))
            groups[g][code] = blockToJson(block);

    QJsonObject root;
    for (VfkGroup g : {VfkGroup::Graphics, VfkGroup::Vymera, VfkGroup::Bpej,
                       VfkGroup::NewCoordinates, VfkGroup::AuthorChange, VfkGroup::Other})
        root[vfkGroupName(g)] = groups[g];

    QFile out(filePath);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        qWarning() << "Could not write file:" << filePath;
        return false;
    }
    out.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return true;
}
