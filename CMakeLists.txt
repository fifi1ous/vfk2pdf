cmake_minimum_required(VERSION 3.16)

project(load_vfk LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Core)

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

# ---------------------------------------------------------------- app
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
if(VFK_EXPORT_ON_BUILD)
    add_custom_command(TARGET load_vfk POST_BUILD
        COMMAND ${_vfk_run_env} $<TARGET_FILE:load_vfk> --quiet "${VFK_INPUT}"
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
        COMMENT "Exporting JSON + layout JSON from ${VFK_INPUT} -> ${VFK_OUTPUT_DIR}"
        VERBATIM)
endif()

# ---------------------------------------------------------------- test run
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

include(GNUInstallDirs)

install(TARGETS load_vfk
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
