// Test of the public C++ API (src/vfk2json.h) – uses no Qt, like an outside program would.
//   test_vfk2json <input.vfk> <output dir>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

#include "vfk2json.h"

namespace fs = std::filesystem;

namespace {

int failures = 0;

void check(bool ok, const char *what)
{
    std::cout << (ok ? "  ok    " : "  FAIL  ") << what << "\n";
    if (!ok)
        ++failures;
}

bool startsWith(const fs::path &file, char c)
{
    std::ifstream in(file);
    char first = 0;
    in >> first;
    return first == c;
}

} // namespace

int main(int argc, char *argv[])
{
    if (argc < 3) {
        std::cerr << "usage: test_vfk2json <input.vfk> <output dir>\n";
        return 2;
    }
    const fs::path vfk = argv[1];
    const fs::path outDir = fs::path(argv[2]) / "nested";   // must be created
    fs::remove_all(outDir);

    std::cout << "vfk2json " << vfk2json::version() << "\n";

    const fs::path layout = vfk2json::convert(vfk, outDir);
    check(layout.filename() == vfk.stem().string() + ".json", "layout: <name of the VFK>.json");
    check(fs::equivalent(layout.parent_path(), outDir), "layout: in the output folder (created)");
    check(fs::is_regular_file(layout) && fs::file_size(layout) > 0, "layout: file written");
    check(startsWith(layout, '{'), "layout: JSON object");

    const fs::path dataDir = outDir / "data";
    const fs::path data = vfk2json::convert(vfk, dataDir, vfk2json::Content::Data);
    check(data.filename() == layout.filename(), "data: same name");
    check(fs::is_regular_file(data) && fs::file_size(data) > 0, "data: file written");

    bool threw = false;
    try {
        vfk2json::convert(outDir / "missing.vfk", outDir);
    } catch (const std::runtime_error &) {
        threw = true;
    }
    check(threw, "missing VFK -> std::runtime_error");

    std::cout << "mistakes: " << vfk2json::mistakes(vfk).size() << "\n";

    std::cout << (failures ? "FAILED\n" : "all ok\n");
    return failures ? 1 : 0;
}
