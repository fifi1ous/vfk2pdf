cmake_minimum_required(VERSION 3.16)

# VERSION is also the version of the Python package (pyproject.toml reads it from here)
project(load_vfk VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# MSVC (Windows CI, Python wheels): sources are UTF-8 (Czech texts in QStringLiteral)
if(MSVC)
    add_compile_options(/utf-8)
endif()
# WebAssembly: vfk2json::convert reports errors with exceptions → enable them
if(EMSCRIPTEN)
    add_compile_options(-fexceptions)
    add_link_options(-fexceptions)
endif()

# ---------------------------------------------------------------- what to build
# pip / scikit-build-core (SKBUILD) builds only the Python module,
# Qt for WebAssembly (EMSCRIPTEN) only vfk2json.js for the web editor.
if(SKBUILD OR EMSCRIPTEN)
    set(_vfk_default_targets OFF)
else()
    set(_vfk_default_targets ON)
endif()
if(EMSCRIPTEN)
    set(_vfk_default_wasm ON)
else()
    set(_vfk_default_wasm OFF)
endif()
option(VFK_BUILD_APP     "Build the load_vfk command line app"              ${_vfk_default_targets})
option(VFK_BUILD_TESTS   "Build test_layout and register the ctest tests"   ${_vfk_default_targets})
option(VFK_BUILD_LIBRARY "Build the shared C++ library vfk2json (+ install)" ${_vfk_default_targets})
option(VFK_BUILD_PYTHON  "Build the Python module vfk2pdf (pybind11)"       ${SKBUILD})
option(VFK_BUILD_WASM    "Build vfk2json.js (WebAssembly) for the web editor" ${_vfk_default_wasm})

# vfk_core is linked into a shared library / Python module → PIC; export
# only what is marked VFK2JSON_EXPORT
if(NOT EMSCRIPTEN)
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
endif()
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)

find_package(Qt6 REQUIRED COMPONENTS Core)
include(GNUInstallDirs)

# Default input file used when no path is passed on the command line
set(VFK_SAMPLE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/data/698032_ZPMZ_03286_vfk.vfk")

# ---------------------------------------------------------------- core library
# parser + table builder + layout exporter, shared by the app and the tests
add_library(vfk_core STATIC
    # structures
    src/structures.h
    src/DesignConfig/popispole.h
    src/DesignConfig/seznamsouradnic.h
    src/DesignConfig/vymery.h
    src/DesignConfig/bpej.h
    src/DesignConfig/grafika.h
    src/DesignConfig/mapoveznacky.h

    # maps
    src/vfk_maps.h

    # headers
    src/processvfk.h
    src/layoutexporter.h
    src/vfktablebuilder.h
    src/vfkdrawingbuilder.h

    # cpp
    src/processvfk.cpp
    src/layoutexporter.cpp
    src/vfktablebuilder.cpp
    src/vfkdrawingbuilder.cpp
)
target_include_directories(vfk_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_definitions(vfk_core PUBLIC VFK_SAMPLE_PATH="${VFK_SAMPLE_PATH}")
target_link_libraries(vfk_core PUBLIC Qt6::Core)

# ---------------------------------------------------------------- C++ library
# vfk2json::convert(vfk, outDir) → <outDir>/<name>.json   (src/vfk2json.h, no Qt in the header)
if(VFK_BUILD_LIBRARY)
    add_library(vfk2json SHARED src/vfk2json.cpp src/vfk2json.h src/vfk2json_export.h)
    add_library(vfk2pdf::vfk2json ALIAS vfk2json)
    target_include_directories(vfk2json PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
    target_compile_definitions(vfk2json PRIVATE
        VFK2JSON_BUILDING VFK2PDF_VERSION="${PROJECT_VERSION}")
    target_link_libraries(vfk2json PRIVATE vfk_core)
    set_target_properties(vfk2json PROPERTIES
        VERSION ${PROJECT_VERSION}
        SOVERSION ${PROJECT_VERSION_MAJOR}
        INSTALL_RPATH "$<IF:$<PLATFORM_ID:Darwin>,@loader_path,$ORIGIN>")
endif()

# ---------------------------------------------------------------- Python module
# pip install .   →  import vfk2pdf; vfk2pdf.convert("x.vfk", "out")  (python/)
if(VFK_BUILD_PYTHON)
    find_package(Python 3.9 REQUIRED COMPONENTS Interpreter Development.Module)
    find_package(pybind11 CONFIG REQUIRED)
    pybind11_add_module(_core MODULE python/bindings.cpp src/vfk2json.cpp)
    target_compile_definitions(_core PRIVATE VFK2JSON_STATIC VFK2PDF_VERSION="${PROJECT_VERSION}")
    target_link_libraries(_core PRIVATE vfk_core)
    if(SKBUILD)
        install(TARGETS _core LIBRARY DESTINATION vfk2pdf RUNTIME DESTINATION vfk2pdf)
    else()
        # plain CMake build: put _core next to python/vfk2pdf/__init__.py,
        # so PYTHONPATH=<source>/python works for development
        set_target_properties(_core PROPERTIES
            LIBRARY_OUTPUT_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/python/vfk2pdf
            LIBRARY_OUTPUT_DIRECTORY_RELEASE ${CMAKE_CURRENT_SOURCE_DIR}/python/vfk2pdf
            LIBRARY_OUTPUT_DIRECTORY_DEBUG ${CMAKE_CURRENT_SOURCE_DIR}/python/vfk2pdf)
    endif()
endif()

# ---------------------------------------------------------------- WebAssembly
# Qt for WebAssembly:  <Qt>/wasm_singlethread/bin/qt-cmake -S . -B build-wasm -DQT_HOST_PATH=<Qt>/gcc_64
#                      cmake --build build-wasm   →  build-wasm/vfk2json.js (wasm inside, works from file://)
# Copy it next to editor/layout2pdf.html; the editor then also accepts .vfk files.
if(VFK_BUILD_WASM)
    if(NOT EMSCRIPTEN)
        message(FATAL_ERROR "VFK_BUILD_WASM needs Qt for WebAssembly (configure with its qt-cmake)")
    endif()
    add_executable(vfk2json_wasm wasm/vfk2json_wasm.cpp src/vfk2json.cpp)
    set_target_properties(vfk2json_wasm PROPERTIES OUTPUT_NAME vfk2json SUFFIX ".js")
    target_compile_definitions(vfk2json_wasm PRIVATE VFK2JSON_STATIC VFK2PDF_VERSION="${PROJECT_VERSION}")
    # Settings as link items: they come after Qt's own -s options, and for emcc the last one wins.
    target_link_libraries(vfk2json_wasm PRIVATE vfk_core
        -lembind
        -sMODULARIZE=1
        -sEXPORT_NAME=createVfk2json
        -sSINGLE_FILE=1
        -sENVIRONMENT=web,worker
        -sALLOW_MEMORY_GROWTH=1
        -sINVOKE_RUN=0
        -sEXIT_RUNTIME=0)
endif()

# On Windows the built exes (load_vfk, test_layout) need Qt6Core.dll and the MinGW
# runtime DLLs; during the build they are not on PATH (exit 0xC0000135),
# so prepend Qt's bin dir and the compiler's bin dir when they run during the build.
set(_vfk_run_env "")
if(WIN32)
    get_filename_component(_vfk_cxx_bin "${CMAKE_CXX_COMPILER}" DIRECTORY)
    file(TO_NATIVE_PATH "${QT6_INSTALL_PREFIX}/${QT6_INSTALL_BINS}" _vfk_qt_bin)
    file(TO_NATIVE_PATH "${_vfk_cxx_bin}" _vfk_cxx_bin)
    set(_vfk_run_env ${CMAKE_COMMAND} -E env
        --modify "PATH=path_list_prepend:${_vfk_qt_bin}"
        --modify "PATH=path_list_prepend:${_vfk_cxx_bin}"
        --)
endif()

# ---------------------------------------------------------------- app
if(VFK_BUILD_APP)
# Which VFK load_vfk processes when run without arguments and after every build.
# Pick it in Qt Creator: Projects -> Build -> CMake -> VFK_INPUT (dropdown of data/*.vfk),
# or: cmake -DVFK_INPUT=<path> .   A command-line argument always wins.
file(GLOB VFK_DATA_FILES "${CMAKE_CURRENT_SOURCE_DIR}/data/*.vfk")
set(VFK_INPUT "${VFK_SAMPLE_PATH}" CACHE FILEPATH "VFK used by load_vfk by default and after every build")
set_property(CACHE VFK_INPUT PROPERTY STRINGS ${VFK_DATA_FILES})
set(VFK_OUTPUT_DIR "${CMAKE_BINARY_DIR}/output" CACHE PATH "Where load_vfk writes <name>.json and <name>_layout.json")
option(VFK_EXPORT_ON_BUILD "Run load_vfk on VFK_INPUT after every build (creates the JSONs)" ON)

add_executable(load_vfk src/main.cpp)
target_link_libraries(load_vfk PRIVATE vfk_core)
target_compile_definitions(load_vfk PRIVATE
    VFK_DEFAULT_INPUT="${VFK_INPUT}"
    VFK_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data"
    VFK_OUTPUT_DIR="${VFK_OUTPUT_DIR}")

if(VFK_EXPORT_ON_BUILD)
    add_custom_command(TARGET load_vfk POST_BUILD
        COMMAND ${_vfk_run_env} $<TARGET_FILE:load_vfk> --quiet "${VFK_INPUT}"
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
        COMMENT "Exporting JSON + layout JSON from ${VFK_INPUT} -> ${VFK_OUTPUT_DIR}"
        VERBATIM)
endif()

endif() # VFK_BUILD_APP

# ---------------------------------------------------------------- test run
if(VFK_BUILD_TESTS)
# test_layout [input.vfk] [layout.json]  ->  layout.json (+ checks)
add_executable(test_layout tests/test_layout.cpp)
target_link_libraries(test_layout PRIVATE vfk_core)

enable_testing()
add_test(NAME layout_export_03286
         COMMAND test_layout ${VFK_SAMPLE_PATH} ${CMAKE_BINARY_DIR}/test-run/layout_03286.json)
add_test(NAME layout_export_03297
         COMMAND test_layout ${CMAKE_CURRENT_SOURCE_DIR}/data/698032_ZPMZ_03297_vfk.vfk
                 ${CMAKE_BINARY_DIR}/test-run/layout_03297.json)
add_test(NAME layout_export_02023_vb
         COMMAND test_layout ${CMAKE_CURRENT_SOURCE_DIR}/data/779873_ZPMZ_02023_vfk.vfk
                 ${CMAKE_BINARY_DIR}/test-run/layout_02023.json)
if(VFK_BUILD_LIBRARY)   # public C++ API (no Qt in the test itself)
    add_executable(test_vfk2json tests/test_vfk2json.cpp)
    target_link_libraries(test_vfk2json PRIVATE vfk2json)
    add_test(NAME vfk2json_api
             COMMAND test_vfk2json ${VFK_SAMPLE_PATH} ${CMAKE_BINARY_DIR}/test-run/vfk2json)
    set(_vfk_lib_tests vfk2json_api)
endif()
if(WIN32)   # ctest: find Qt6Core.dll (+ MinGW runtime)
    set_tests_properties(layout_export_03286 layout_export_03297 layout_export_02023_vb ${_vfk_lib_tests} PROPERTIES
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${_vfk_qt_bin};PATH=path_list_prepend:${_vfk_cxx_bin}")
endif()

# whole chain: VFK -> layout.json -> PDF (the PDF step needs node; without it,
# open the json in editor/layout2pdf.html)
#   cmake --build . --target test_run
find_program(NODE_EXECUTABLE node)
set(TEST_RUN_DIR ${CMAKE_BINARY_DIR}/test-run)
set(TEST_RUN_COMMANDS
    COMMAND ${CMAKE_COMMAND} -E make_directory ${TEST_RUN_DIR}
    COMMAND ${_vfk_run_env} $<TARGET_FILE:test_layout> ${VFK_SAMPLE_PATH} ${TEST_RUN_DIR}/layout_03286.json
    COMMAND ${_vfk_run_env} $<TARGET_FILE:test_layout> ${CMAKE_CURRENT_SOURCE_DIR}/data/698032_ZPMZ_03297_vfk.vfk
            ${TEST_RUN_DIR}/layout_03297.json)
if(NODE_EXECUTABLE)
    list(APPEND TEST_RUN_COMMANDS
        COMMAND ${NODE_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/editor/layout2pdf-cli.js
                ${TEST_RUN_DIR}/layout_03286.json ${TEST_RUN_DIR}/gp_03286.pdf --empty-fields
        COMMAND ${NODE_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/editor/layout2pdf-cli.js
                ${TEST_RUN_DIR}/layout_03297.json ${TEST_RUN_DIR}/gp_03297.pdf --empty-fields)
endif()
add_custom_target(test_run ${TEST_RUN_COMMANDS}
    DEPENDS test_layout
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
    COMMENT "Test run: VFK -> layout.json -> PDF (${TEST_RUN_DIR})"
    VERBATIM)

endif() # VFK_BUILD_TESTS

# ---------------------------------------------------------------- install
# cmake --install build --prefix <dir>  →  bin/ (load_vfk, vfk2json.dll), lib/, include/,
# lib/cmake/vfk2pdf (find_package(vfk2pdf) → vfk2pdf::vfk2json)
if(VFK_BUILD_APP)
    set_target_properties(load_vfk PROPERTIES
        INSTALL_RPATH "$<IF:$<PLATFORM_ID:Darwin>,@loader_path/../${CMAKE_INSTALL_LIBDIR},$ORIGIN/../${CMAKE_INSTALL_LIBDIR}>")
    install(TARGETS load_vfk RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()

if(VFK_BUILD_LIBRARY)
    include(CMakePackageConfigHelpers)
    install(TARGETS vfk2json EXPORT vfk2pdfTargets
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
    install(FILES src/vfk2json.h src/vfk2json_export.h
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
    install(EXPORT vfk2pdfTargets NAMESPACE vfk2pdf::
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/vfk2pdf)
    configure_package_config_file(cmake/vfk2pdfConfig.cmake.in
        ${CMAKE_CURRENT_BINARY_DIR}/vfk2pdfConfig.cmake
        INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/vfk2pdf)
    write_basic_package_version_file(${CMAKE_CURRENT_BINARY_DIR}/vfk2pdfConfigVersion.cmake
        COMPATIBILITY SameMajorVersion)
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/vfk2pdfConfig.cmake
                  ${CMAKE_CURRENT_BINARY_DIR}/vfk2pdfConfigVersion.cmake
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/vfk2pdf)
endif()
