// Test run of the layout export:
//   test_layout [input.vfk] [layout.json]
// Loads the VFK (default: the sample in data/), writes layout.json
// (default: ./layout.json), reads it back and checks its structure.
// Open the written file in editor/layout2pdf.html to get the PDF.

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextStream>
#include <cstdio>

#include "layoutexporter.h"
#include "processvfk.h"
#include "vfktablebuilder.h"

namespace {

int failures = 0;

void check(bool ok, const QString &what)
{
    QTextStream out(stdout);
    out << (ok ? "  ok    " : "  FAIL  ") << what << "\n";
    if (!ok)
        ++failures;
}

QJsonObject objectById(const QJsonArray &objects, const QString &id)
{
    for (const QJsonValue &v : objects)
        if (v.toObject().value(QStringLiteral("id")).toString() == id)
            return v.toObject();
    return {};
}

} // namespace

int main(int argc, char *argv[])
{
    QTextStream out(stdout);
    out.setEncoding(QStringConverter::Utf8);

    const QString vfkPath  = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QStringLiteral(VFK_SAMPLE_PATH);
    const QString jsonPath = argc > 2 ? QString::fromLocal8Bit(argv[2]) : QStringLiteral("layout.json");

    out << "VFK:    " << vfkPath << "\n" << "layout: " << jsonPath << "\n";

    if (!ProcessVFK::loadVFK(vfkPath)) {
        out << "FAIL  cannot load VFK\n";
        return 1;
    }

    // start from scratch, so that the default positions are tested
    QDir().mkpath(QFileInfo(jsonPath).absolutePath());
    QFile::remove(jsonPath);

    // values the user would type in (the rest comes from the VFK or stays empty)
    const LayoutExporter::FieldValues values = {
        {QStringLiteral("ucel"), QStringLiteral("rozdělení pozemku")},
    };
    if (!LayoutExporter::exportLayout(ProcessVFK::getData(), jsonPath, values,
                                      LayoutExporter::Sheet{}, vfkPath)) {
        out << "FAIL  cannot write " << jsonPath << "\n";
        return 1;
    }

    // ---- read back
    QFile f(jsonPath);
    f.open(QIODevice::ReadOnly);
    QJsonParseError err;
    const QJsonObject root = QJsonDocument::fromJson(f.readAll(), &err).object();
    f.close();
    check(err.error == QJsonParseError::NoError, QStringLiteral("valid JSON"));

    const QJsonArray objects = root.value(QStringLiteral("objects")).toArray();
    check(root.value(QStringLiteral("version")).toInt() == 1, QStringLiteral("version = 1"));
    check(root.value(QStringLiteral("sheet")).toObject().value(QStringLiteral("width")).toDouble() == 210.0,
          QStringLiteral("sheet A4"));
    check(objects.size() == 2, QStringLiteral("2 objects (popis_pole, seznam_souradnic)"));

    const QJsonObject pp = objectById(objects, QStringLiteral("popis_pole"));
    check(pp.value(QStringLiteral("type")).toString() == QLatin1String("FixedBlock"), QStringLiteral("popis_pole is FixedBlock"));
    check(pp.value(QStringLiteral("locked")).toBool(), QStringLiteral("popis_pole locked"));
    check(pp.value(QStringLiteral("lines")).toArray().size() == 17, QStringLiteral("popis_pole 17 lines"));
    check(pp.value(QStringLiteral("texts")).toArray().size() == 22, QStringLiteral("popis_pole 22 texts"));
    check(pp.value(QStringLiteral("fields")).toArray().size() == 15, QStringLiteral("popis_pole 15 fields"));
    check(pp.value(QStringLiteral("y")).toDouble() + pp.value(QStringLiteral("height")).toDouble() <= 297.0,
          QStringLiteral("popis_pole fits on the sheet"));

    QString ucel;
    for (const QJsonValue &v : pp.value(QStringLiteral("fields")).toArray())
        if (v.toObject().value(QStringLiteral("key")).toString() == QLatin1String("ucel"))
            ucel = v.toObject().value(QStringLiteral("value")).toString();
    check(ucel == QStringLiteral("rozdělení pozemku"), QStringLiteral("user value of field 'ucel'"));

    const SeznamSouradnicData table = VfkTableBuilder::seznamSouradnic(ProcessVFK::getData());
    const QJsonObject ss = objectById(objects, QStringLiteral("seznam_souradnic"));
    check(ss.value(QStringLiteral("type")).toString() == QLatin1String("TableBlock"), QStringLiteral("seznam_souradnic is TableBlock"));
    check(ss.value(QStringLiteral("rows")).toArray().size() == qsizetype(table.rows.size()),
          QStringLiteral("seznam_souradnic %1 rows").arg(table.rows.size()));
    check(ss.value(QStringLiteral("variant")).toString() == (table.mereni ? "mereni" : "zakladni"),
          QStringLiteral("variant '%1'").arg(ss.value(QStringLiteral("variant")).toString()));
    check(ss.contains(QStringLiteral("note")) == table.mereni, QStringLiteral("note only in the 'mereni' variant"));

    // ---- re-export keeps a moved (unlocked) object and resets a locked one
    QJsonObject moved = root;
    QJsonArray movedObjects;
    for (const QJsonValue &v : objects) {
        QJsonObject o = v.toObject();
        o[QStringLiteral("x")] = 42.0;
        o[QStringLiteral("y")] = 24.0;
        movedObjects.append(o);
    }
    moved[QStringLiteral("objects")] = movedObjects;
    const QJsonObject again = LayoutExporter::build(ProcessVFK::getData(), values, moved);
    const QJsonObject ss2 = objectById(again.value(QStringLiteral("objects")).toArray(), QStringLiteral("seznam_souradnic"));
    const QJsonObject pp2 = objectById(again.value(QStringLiteral("objects")).toArray(), QStringLiteral("popis_pole"));
    check(ss2.value(QStringLiteral("x")).toDouble() == 42.0 && ss2.value(QStringLiteral("y")).toDouble() == 24.0,
          QStringLiteral("re-export keeps position of seznam_souradnic"));
    check(pp2.value(QStringLiteral("x")).toDouble() == pp.value(QStringLiteral("x")).toDouble(),
          QStringLiteral("re-export ignores position of locked popis_pole"));

    out << (failures == 0 ? "\nAll checks passed.\n" : QStringLiteral("\n%1 check(s) failed.\n").arg(failures));
    out << "Open " << jsonPath << " in editor/layout2pdf.html to create the PDF.\n";
    return failures == 0 ? 0 : 1;
}
