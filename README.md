# vfk2pdf

VFK (Czech cadastral exchange format) → JSON → PDF of the geometric plan.
The C++ part parses the VFK and writes the JSON; `editor/layout2pdf.html` turns the layout JSON into the PDF.

The JSON gets the name of the VFK with only the extension changed:
`data/698032_ZPMZ_03286_vfk.vfk` → `<output dir>/698032_ZPMZ_03286_vfk.json`.
By default it is the **layout JSON** (input of the editor); `data` writes all VFK data instead.
If the layout JSON already exists, the edits made in the editor are kept.

## In the browser

**https://fifi1ous.github.io/vfk2pdf/** – drop a `.vfk`, adjust the layout, *Download PDF*.
The C++ code runs in the page as WebAssembly (`vfk2json.js`), so the VFK never leaves the computer.
Built and deployed by `.github/workflows/pages.yml` after every merge into `main`; see `editor/README.md`.

## Python

```bash
pip install vfk2pdf --find-links https://github.com/fifi1ous/vfk2pdf/releases/expanded_assets/latest
```

```python
import vfk2pdf

vfk2pdf.convert("data/698032_ZPMZ_03286_vfk.vfk", "out")                 # -> Path('out/698032_ZPMZ_03286_vfk.json')
vfk2pdf.convert("data/698032_ZPMZ_03286_vfk.vfk")                        # next to the VFK
vfk2pdf.convert("data/698032_ZPMZ_03286_vfk.vfk", "out", content="data") # all VFK data
vfk2pdf.mistakes("data/698032_ZPMZ_03286_vfk.vfk")                       # drawing vs. výkaz výměr
```

Command line (installed with the wheel): `vfk2json input.vfk [output_dir] [--data]`.

The wheels carry their own Qt – nothing else to install. Errors: `FileNotFoundError` (no VFK),
`RuntimeError` (VFK can't be read / JSON can't be written).

## C++

Download `vfk2json-<version>-<platform>.zip` from the
[releases](https://github.com/fifi1ous/vfk2pdf/releases) (Windows: Qt6Core.dll included;
Linux: needs `libqt6core6`), or build and install it yourself (below).

```cpp
#include <vfk2json.h>   // no Qt in this header

std::filesystem::path json = vfk2json::convert("x.vfk", "out");            // layout JSON
vfk2json::convert("x.vfk", "out", vfk2json::Content::Data);                // all VFK data
// throws std::runtime_error on failure
```

```cmake
find_package(vfk2pdf REQUIRED)          # -DCMAKE_PREFIX_PATH=<unzipped folder>
target_link_libraries(app PRIVATE vfk2pdf::vfk2json)
```

## Building

Needs CMake ≥ 3.25 and Qt 6 (Core).

```bash
cmake -S . -B build -DCMAKE_PREFIX_PATH=<Qt>/lib/cmake
cmake --build build
ctest --test-dir build
cmake --install build --prefix <dir>    # bin/, lib/, include/, lib/cmake/vfk2pdf
pip install .                           # Python module (Qt must be findable, e.g. CMAKE_PREFIX_PATH=<Qt>)
```

CMake options: `VFK_BUILD_APP` (load_vfk), `VFK_BUILD_TESTS`, `VFK_BUILD_LIBRARY` (vfk2json),
`VFK_BUILD_PYTHON` (module into `python/vfk2pdf/`, then `PYTHONPATH=python`),
`VFK_BUILD_WASM` (`vfk2json.js`, on by default with Qt for WebAssembly – see `editor/README.md`).

## Automatic builds

`.github/workflows/build.yml` builds and tests the C++ library (Linux, Windows) and the wheels
(Python 3.10–3.14, Linux, Windows) on every pull request. After a merge into `main` it also publishes:

- release **latest** – replaced on every merge, always the newest `main`;
- release **v&lt;version&gt;** – once per version; bump `project(load_vfk VERSION x.y.z)` in `CMakeLists.txt`
  for a new one (the Python package takes its version from there).

`.github/workflows/pages.yml` builds `vfk2json.js`, tests the page in Chromium (`tests/test_web.py`)
and, after a merge into `main`, deploys it to GitHub Pages
(one-time: *Settings → Pages → Source: GitHub Actions*).
