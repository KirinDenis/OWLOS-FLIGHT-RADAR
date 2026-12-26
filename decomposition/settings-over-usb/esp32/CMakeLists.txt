# the settings on a board: the board's own code in main/, and beside it the very files the PC and the web page build,
# core/. any ESP32 with a USB cable will do, nothing else is used on it. BUILD.BAT and build.sh pass IDF_TARGET, the
# chip: esp32 (a classic ESP32 through a CH340 or CP210x), esp32c3 or esp32s3 (also their own USB)
cmake_minimum_required(VERSION 3.16)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(settings-over-usb)
