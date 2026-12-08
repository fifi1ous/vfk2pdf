#ifndef VFK2JSON_H
#define VFK2JSON_H

// Public C++ API of vfk2pdf – no Qt in this header, so a program that
// only converts VFK → JSON needs just this file + the vfk2json library.
//
//   #include <vfk2json.h>
//   auto json = vfk2json::convert("C:/data/698032_ZPMZ_03286_vfk.vfk", "C:/out");
//   // -> C:/out/698032_ZPMZ_03286_vfk.json
//
// The same functions are exposed to Python as the `vfk2pdf` module
// (python/bindings.cpp) and to the browser as vfk2json.js (wasm/vfk2json_wasm.cpp).

#include <filesystem>
#include <string>
#include <vector>

#include "vfk2json_export.h"

namespace vfk2json {

// What goes into the JSON file
enum class Content
{
    Layout,   // layout JSON – input of editor/layout2pdf.html (the GP pages)
    Data      // all VFK data, organised into the 5 groups + "other"
};

// Loads `vfkPath` and writes `<outputDir>/<name of the VFK>.json`
// (only the extension changes). The folder is created when missing;
// an empty `outputDir` means the folder of the VFK.
//
// Layout: when the target file already exists, the user's edits from the
// editor are kept (pages, moved objects, edited fields, …), like load_vfk.
//
// `messages` (optional): collects the warnings of the parser and exporter
// (e.g. "Výkaz výměr nevytvořen: …") instead of printing them to stderr.
//
// Returns the path of the written file. Throws std::runtime_error when the
// VFK can't be read or the JSON can't be written.
// Thread-safe (calls are serialised – the parser keeps its data in a static).
VFK2JSON_EXPORT std::filesystem::path convert(const std::filesystem::path &vfkPath,
                                              const std::filesystem::path &outputDir = {},
                                              Content content = Content::Layout,
                                              std::vector<std::string> *messages = nullptr);

// Discrepancies between the drawing and the výkaz výměr (what load_vfk
// writes into mistakes.txt), one sentence per item. Empty = no problems.
VFK2JSON_EXPORT std::vector<std::string> mistakes(const std::filesystem::path &vfkPath);

// Library version ("major.minor.patch")
VFK2JSON_EXPORT std::string version();

} // namespace vfk2json

#endif // VFK2JSON_H
