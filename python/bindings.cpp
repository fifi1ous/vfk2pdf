// Python bindings of the vfk2json C++ API (src/vfk2json.h) → module vfk2pdf._core
// The public Python API is in python/vfk2pdf/__init__.py.

#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <pybind11/stl/filesystem.h>

#include "vfk2json.h"

namespace py = pybind11;

PYBIND11_MODULE(_core, m)
{
    m.doc() = "VFK (cadastral exchange format) → JSON for the vfk2pdf editor";

    py::enum_<vfk2json::Content>(m, "Content")
        .value("LAYOUT", vfk2json::Content::Layout, "layout JSON – input of editor/layout2pdf.html")
        .value("DATA", vfk2json::Content::Data, "all VFK data in 5 groups + 'other'");

    // std::runtime_error -> RuntimeError (pybind11 default); the wrapper
    // in __init__.py turns a missing file into FileNotFoundError first.
    m.def("convert",
          [](const std::filesystem::path &vfk, const std::filesystem::path &out, vfk2json::Content content) {
              return vfk2json::convert(vfk, out, content);
          },
          py::arg("vfk_path"), py::arg("output_dir") = std::filesystem::path(),
          py::arg("content") = vfk2json::Content::Layout,
          py::call_guard<py::gil_scoped_release>(),
          "Write <output_dir>/<name of the VFK>.json and return its path.");

    m.def("mistakes", &vfk2json::mistakes, py::arg("vfk_path"),
          py::call_guard<py::gil_scoped_release>(),
          "Discrepancies between the drawing and the výkaz výměr (empty list = none).");

    m.def("version", &vfk2json::version);
}
