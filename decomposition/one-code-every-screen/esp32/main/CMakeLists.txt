# the board's own code is in here, and of the screen code only the one file boards.txt names for this board
# (CMakeLists.txt one up read it). the card and the renderer are not copied in: they are the files two folders up,
# the same ones the PC builds
set(EX "${CMAKE_CURRENT_LIST_DIR}/../..")
idf_build_get_property(driver BOARD_DRIVER)
idf_component_register(SRCS "main.c" "${driver}.c" "i2c_bus.c"
                            "${EX}/core/gfx.c" "${EX}/core/micro.c" "${EX}/core/card.c" "${EX}/core/paper.c"
                       INCLUDE_DIRS "." "${EX}/core"
                       REQUIRES esp_lcd esp_driver_spi esp_driver_gpio esp_driver_ledc esp_driver_i2c
                                nvs_flash esp_timer)
