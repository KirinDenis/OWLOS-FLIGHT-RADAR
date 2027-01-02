# every board's driver is in here, each file compiles to nothing unless board.h picks it
# the P4 (the Tab5) turns its strips with the chip's PPA, a component the other chips do not have
set(TAB5_REQ "")
if(IDF_TARGET STREQUAL "esp32p4")
    set(TAB5_REQ esp_driver_ppa)
endif()
idf_component_register(SRCS "main.c" "net.c" "air_radio.c" "nets.c" "store.c" "console.c" "button.c" "keys.c" "touch.c"
                            "lcd_spi.c" "cores3.c" "lcd_st77922.c" "lcd_nv3041a.c" "lcd_rgb.c" "lcd_dsi.c" "lcd_ili9486.c" "epd.c" "i2c_bus.c" "tiles.c" "led.c"
                            "lcd_wave7.c" "lcd_wave7_panel.cpp" "ovl.c" "lcd_jc8012.c" "lcd_jc8012_panel.cpp" "logbuf.c" "tube.c" "tube_page.c"
                            "deskpic.c" "deskpic_small.c" "lz4_block.c"
                       INCLUDE_DIRS "."
                       REQUIRES core esp_lcd esp_driver_spi esp_driver_gpio esp_driver_ledc esp_driver_i2c esp_driver_rmt
                                esp_driver_uart esp_wifi esp_event esp_netif nvs_flash esp_timer
                                esp_http_client mbedtls esp_partition app_update chipguy_lcd7_7b chipguy_jc8012 ${TAB5_REQ})
