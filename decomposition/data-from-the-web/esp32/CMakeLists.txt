# the board: the 2.8" CYD (ESP32-2432S028R), a classic ESP32 with no PSRAM. its own code is in main/, and beside it
# the very files the PC builds and checks, core/
cmake_minimum_required(VERSION 3.16)
set(IDF_TARGET esp32)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
# the screen's size goes to every file as a definition, core/ too: a size known to some files and not to others draws
# into the wrong rows
foreach(d GFX_W=320 GFX_H=240)
    idf_build_set_property(COMPILE_DEFINITIONS "${d}" APPEND)
endforeach()
project(data-from-the-web)
