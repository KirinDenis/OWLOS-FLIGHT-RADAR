# the board's own code is in here. the scene, the demos and the light they are drawn in are not copied in: they are
# the files two folders up, the same ones the PC and the web page build
set(EX "${CMAKE_CURRENT_LIST_DIR}/../..")
file(GLOB CORE_SRCS "${EX}/core/*.c")
file(GLOB DEMO_SRCS "${EX}/demos/*.c")
idf_component_register(SRCS "main.c" "lcd.c" "touch.c" "align.c" ${CORE_SRCS} ${DEMO_SRCS}
                       INCLUDE_DIRS "." "${EX}/core" "${EX}/demos"
                       REQUIRES esp_lcd esp_driver_spi esp_driver_gpio esp_driver_ledc nvs_flash esp_timer)
