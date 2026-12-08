// vfk2json for the browser (Emscripten + Qt for WebAssembly) → vfk2json.js
//
//   const vfk = await createVfk2json();
//   const r = vfk.convert(new Uint8Array(await file.arrayBuffer()), file.name, previousLayoutJson);
//   // r = { ok, layout (string), messages [..], mistakes [..], error, version }
//
// The VFK goes through the in-memory file system of Emscripten and the same
// vfk2json::convert() as the desktop / Python builds – nothing leaves the browser.
// previousLayoutJson ("" = none): a layout.json of the same VFK, whose edits
// from the editor are kept (pages, moved objects, edited fields, …).

#include <emscripten/bind.h>
#include <emscripten/val.h>

#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "vfk2json.h"

namespace fs = std::filesystem;
using emscripten::val;

namespace {

// keep only the file name, no folders, no odd characters
std::string safeName(const std::string &name)
{
    std::string base = fs::path(name).filename().string();
    std::string out;
    for (char c : base)
        out += (c == '/' || c == '\\' || c == ':') ? '_' : c;
    return out.empty() || out == "." || out == ".." ? std::string("input.vfk") : out;
}

std::string readFile(const fs::path &p)
{
    std::ifstream in(p, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

val toArray(const std::vector<std::string> &items)
{
    val a = val::array();
    for (const std::string &s : items)
        a.call<void>("push", s);
    return a;
}

val convert(const val &bytes, const std::string &name, const std::string &previousLayout)
{
    val result = val::object();
    result.set("ok", false);
    result.set("version", vfk2json::version());
    std::vector<std::string> messages;

    try {
        const std::vector<std::uint8_t> data = emscripten::convertJSArrayToNumberVector<std::uint8_t>(bytes);

        // fresh folders for every call (MEMFS)
        const fs::path work = "/vfk2json";
        fs::remove_all(work);
        const fs::path in = work / "in", out = work / "out";
        fs::create_directories(in);
        fs::create_directories(out);

        const fs::path vfk = in / safeName(name);
        {
            std::ofstream f(vfk, std::ios::binary);
            f.write(reinterpret_cast<const char *>(data.data()), std::streamsize(data.size()));
        }
        if (!previousLayout.empty()) {
            std::ofstream f(out / (vfk.stem().string() + ".json"), std::ios::binary);
            f << previousLayout;
        }

        const fs::path json = vfk2json::convert(vfk, out, vfk2json::Content::Layout, &messages);
        result.set("layout", readFile(json));
        result.set("name", json.filename().string());
        result.set("mistakes", toArray(vfk2json::mistakes(vfk)));
        result.set("ok", true);
    } catch (const std::exception &e) {
        result.set("error", std::string(e.what()));
    } catch (...) {
        result.set("error", std::string("unknown error"));
    }
    result.set("messages", toArray(messages));
    return result;
}

} // namespace

EMSCRIPTEN_BINDINGS(vfk2json)
{
    emscripten::function("convert", &convert);
    emscripten::function("version", &vfk2json::version);
}

int main()
{
    return 0;   // nothing to run – the page calls convert()
}
