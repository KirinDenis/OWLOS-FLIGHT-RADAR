# the scene on the 2.8" CYD (ESP32-2432S028R): the board's own code in main/, and beside it the very files the PC and
# the web page build, core/ and demos/
cmake_minimum_required(VERSION 3.16)
set(IDF_TARGET esp32)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(tube-look)
