# the board's own code is in here. the answer's reading, the pace and the screen are not copied in: they are the files
# two folders up, the same ones the PC checks
set(EX "${CMAKE_CURRENT_LIST_DIR}/../..")
idf_component_register(SRCS "main.c" "net.c" "keys.c" "lcd_spi.c"
                            "${EX}/core/gfx.c" "${EX}/core/micro.c" "${EX}/core/forecast.c" "${EX}/core/answer.c"
                            "${EX}/core/pace.c" "${EX}/core/screen.c"
                       INCLUDE_DIRS "." "${EX}/core"
                       REQUIRES esp_lcd esp_driver_spi esp_driver_gpio esp_driver_ledc esp_driver_uart nvs_flash
                                esp_timer esp_wifi esp_netif esp_event esp_http_client esp-tls mbedtls)
