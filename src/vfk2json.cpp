#include "vfk2json.h"

#include <QDir>
#include <QFileInfo>
#include <QMessageLogContext>
#include <QtGlobal>
#include <QString>
#include <QStringList>
#include <mutex>
#include <stdexcept>

#include "layoutexporter.h"
#include "processvfk.h"
#include "vfkdrawingbuilder.h"

#ifndef VFK2PDF_VERSION
#define VFK2PDF_VERSION "0.0.0"
#endif

namespace vfk2json {

namespace {

// ProcessVFK keeps the loaded data in a static → one conversion at a time
std::mutex &lock()
{
    static std::mutex m;
    return m;
}

QString toQString(const std::filesystem::path &p)
{
    return QString::fromStdU16String(p.u16string());
}

std::filesystem::path toPath(const QString &s)
{
    return std::filesystem::path(s.toStdU16String());
}

std::string utf8(const QString &s)
{
    return s.toUtf8().toStdString();
}

// qWarning()/qInfo() of the parser and exporter → `messages` while it is set
std::vector<std::string> *collected = nullptr;

void collect(QtMsgType, const QMessageLogContext &, const QString &msg)
{
    if (collected)
        collected->push_back(utf8(msg));
}

// installs the handler for the lifetime of the object (only with a target vector)
class MessageCapture
{
public:
    explicit MessageCapture(std::vector<std::string> *target)
    {
        if (!target)
            return;
        collected = target;
        previous = qInstallMessageHandler(collect);
        active = true;
    }
    ~MessageCapture()
    {
        if (!active)
            return;
        qInstallMessageHandler(previous);
        collected = nullptr;
    }
    MessageCapture(const MessageCapture &) = delete;
    MessageCapture &operator=(const MessageCapture &) = delete;

private:
    QtMessageHandler previous = nullptr;
    bool active = false;
};

void load(const QString &vfk)
{
    if (!QFileInfo(vfk).isFile())
        throw std::runtime_error("VFK file not found: " + utf8(vfk));
    if (!ProcessVFK::loadVFK(vfk))
        throw std::runtime_error("Cannot read VFK file: " + utf8(vfk));
}

} // namespace

std::filesystem::path convert(const std::filesystem::path &vfkPath,
                              const std::filesystem::path &outputDir,
                              Content content,
                              std::vector<std::string> *messages)
{
    const QString vfk = QFileInfo(toQString(vfkPath)).absoluteFilePath();
    const QString dir = outputDir.empty() ? QFileInfo(vfk).absolutePath()
                                          : QFileInfo(toQString(outputDir)).absoluteFilePath();

    if (!QDir().mkpath(dir))
        throw std::runtime_error("Cannot create output folder: " + utf8(dir));

    // <name>.vfk -> <name>.json
    const QString json = QDir(dir).filePath(QFileInfo(vfk).completeBaseName() + QStringLiteral(".json"));

    std::lock_guard<std::mutex> guard(lock());
    MessageCapture capture(messages);
    load(vfk);

    const bool ok = content == Content::Data
        ? ProcessVFK::exportJson(json)
        : LayoutExporter::exportLayout(ProcessVFK::getData(), json, {}, LayoutExporter::Sheet{}, vfk);
    if (!ok)
        throw std::runtime_error("Cannot write JSON: " + utf8(json));

    return toPath(json);
}

std::vector<std::string> mistakes(const std::filesystem::path &vfkPath)
{
    const QString vfk = QFileInfo(toQString(vfkPath)).absoluteFilePath();

    std::lock_guard<std::mutex> guard(lock());
    load(vfk);

    std::vector<std::string> result;
    for (const QString &m : VfkDrawingBuilder::mistakes(ProcessVFK::getData()))
        result.push_back(utf8(m));
    return result;
}

std::string version()
{
    return VFK2PDF_VERSION;
}

} // namespace vfk2json
