# the board's own code is in here. the console, the settings and the store are not copied in: they are the files in
# core/, two folders up, the same ones the PC and the web page build
set(CORE "${CMAKE_CURRENT_LIST_DIR}/../../core")
idf_component_register(SRCS "main.c" "kv_nvs.c" "wifi.c"
                            "${CORE}/console.c" "${CORE}/json.c" "${CORE}/line.c" "${CORE}/settings.c"
                            "${CORE}/store.c"
                       INCLUDE_DIRS "." "${CORE}"
                       REQUIRES nvs_flash esp_wifi esp_netif esp_event esp_timer esp_driver_uart)
