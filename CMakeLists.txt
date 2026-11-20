cmake_minimum_required(VERSION 3.16)

project(load_vfk LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Core)

add_executable(load_vfk
    src/main.cpp

    # structures
    src/structures.h
    src/DesignConfig/popispole.h
    src/DesignConfig/seznamsouradnic.h

    # maps
    src/vfk_maps.h

    # headers
    src/processvfk.h
    src/layoutexporter.h
    src/vfktablebuilder.h

    # cpp
    src/processvfk.cpp
    src/layoutexporter.cpp
    src/vfktablebuilder.cpp
)

target_include_directories(load_vfk PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

# Default input file used when no path is passed on the command line
target_compile_definitions(load_vfk PRIVATE
    VFK_SAMPLE_PATH="${CMAKE_CURRENT_SOURCE_DIR}/data/698032_ZPMZ_03286_vfk.vfk"
)

target_link_libraries(load_vfk PRIVATE Qt6::Core)

include(GNUInstallDirs)

install(TARGETS load_vfk
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
