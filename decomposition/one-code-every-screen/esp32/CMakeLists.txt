# the card on a board. which board is its name in ../boards.txt, passed as BOARD (BUILD.BAT and build.sh pass it);
# that one line says all that differs from one board to the next:
#   the chip            IDF_TARGET, set before ESP-IDF is included
#   the screen          GFX_W, GFX_H, GFX_ROUND, GFX_PAPER, to every file as definitions, core/ too
#   the file to drive   main/<driver>.c, the only screen code in the build (main/CMakeLists.txt)
#   the pins            BOARD_<NAME>=1, which picks the board's block in main/board.h
#   the settings        sdkconfig.defaults for every board, then sdkconfig.defaults.<chip> (ESP-IDF reads that one
#                       by itself), then boards/<name>.defaults where the board has one
cmake_minimum_required(VERSION 3.16)

if(NOT DEFINED BOARD)
    set(BOARD cyd28)
endif()
set(BOARDS_FILE "${CMAKE_CURRENT_LIST_DIR}/../boards.txt")
# a line changed in boards.txt builds the board again from there
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${BOARDS_FILE}")
file(STRINGS "${BOARDS_FILE}" line REGEX "^${BOARD}[ \t]")
if(NOT line MATCHES "^([a-z0-9]+)[ \t]+([a-z0-9]+)[ \t]+([0-9]+)[ \t]+([0-9]+)[ \t]+([a-z]+)[ \t]+([a-z0-9_]+)[ \t]+(.+)$")
    file(STRINGS "${BOARDS_FILE}" all REGEX "^[a-z]")
    set(names "")
    foreach(l ${all})
        string(REGEX MATCH "^[a-z0-9]+" n "${l}")
        string(APPEND names " ${n}")
    endforeach()
    message(FATAL_ERROR "no board ${BOARD} in boards.txt: pick one of${names}")
endif()
set(BOARD_CHIP   ${CMAKE_MATCH_2})
set(BOARD_W      ${CMAKE_MATCH_3})
set(BOARD_H      ${CMAKE_MATCH_4})
set(BOARD_SHAPE  ${CMAKE_MATCH_5})
set(BOARD_DRIVER ${CMAKE_MATCH_6})
string(STRIP "${CMAKE_MATCH_7}" BOARD_TITLE)
if(NOT EXISTS "${CMAKE_CURRENT_LIST_DIR}/main/${BOARD_DRIVER}.c")
    message(FATAL_ERROR "boards.txt names main/${BOARD_DRIVER}.c for ${BOARD}, and there is no such file")
endif()

set(IDF_TARGET ${BOARD_CHIP})
set(SDKCONFIG_DEFAULTS "${CMAKE_CURRENT_LIST_DIR}/sdkconfig.defaults")
if(EXISTS "${CMAKE_CURRENT_LIST_DIR}/boards/${BOARD}.defaults")
    list(APPEND SDKCONFIG_DEFAULTS "${CMAKE_CURRENT_LIST_DIR}/boards/${BOARD}.defaults")
endif()

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# the screen's size goes to every file as a definition, not through a header: core/gfx.c is built with it too, and a
# size known to some files and not to others draws into the wrong rows
set(ROUND 0)
set(PAPER 0)
if(BOARD_SHAPE STREQUAL "round")
    set(ROUND 1)
elseif(BOARD_SHAPE STREQUAL "paper")
    set(PAPER 1)
endif()
string(TOUPPER "${BOARD}" NAME)
foreach(d GFX_W=${BOARD_W} GFX_H=${BOARD_H} GFX_ROUND=${ROUND} GFX_PAPER=${PAPER} BOARD_${NAME}=1
          "BOARD_TITLE=\"${BOARD_TITLE}\"" "BOARD_CHIP=\"${BOARD_CHIP}\"" "BOARD_DRIVER=\"${BOARD_DRIVER}\"")
    idf_build_set_property(COMPILE_DEFINITIONS "${d}" APPEND)
endforeach()
# main/CMakeLists.txt reads the driver from here: ESP-IDF reads that file twice, the first time with only the build's
# properties to go on
idf_build_set_property(BOARD_DRIVER ${BOARD_DRIVER})

message(STATUS "board ${BOARD}: ${BOARD_TITLE}, ${BOARD_CHIP}, ${BOARD_W}x${BOARD_H} ${BOARD_SHAPE}, main/${BOARD_DRIVER}.c")
project(one-code-every-screen)
