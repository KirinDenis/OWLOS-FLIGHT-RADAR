# The 8-bit 8080 parallel bus (i80)

The ESP32-S3's LCD peripheral driving a panel with its own frame memory over 8 data lines: WR the clock, DC as on SPI.
Sureness words as in [SKILL.md](../SKILL.md). One board here: the WT32S3-28S PRO
([wt32s3](../../esp32-boards/references/boards/wt32s3.md)) [built, not run].

## Why it is lcd_spi.c

esp_lcd gives the i80 bus the same panel IO as SPI: `esp_lcd_new_i80_bus`, then `esp_lcd_new_panel_io_i80` returns an
`esp_lcd_panel_io_handle_t`, and `tx_param` and `tx_color` send commands and pixels as on SPI. So the start-up
tables, the strips (0x2C for the first, 0x3C RAMWRC for the rest), the done callback and its semaphore, FLIP, the
profiles and `remind()` are SPI's ([bus-spi-strips](bus-spi-strips.md)); only `disp_init` makes another bus, under
`LCD_BUS_I80`, with the board's `LCD_DATA_PINS`, `PIN_LCD_WR` and `LCD_I80_HZ`.

## The facts [docs: ESP-IDF 5.5, esp_lcd_io_i80.h]

- `cs_gpio_num` -1: CS tied low on the board, the bus is this panel's alone.
- `dc_levels`: DC low for commands, high for data, as the SPI panels have it.
- `max_transfer_bytes`: a strip and a little more. The strips come from `alloc_bufs`, DMA-capable internal RAM.
- Bytes go out in memory order on D0 to D7: the 565 pixel after `gfx_pack565`'s swap is high byte first, what the
  ST7789 takes on 8 lines, as on SPI [reasoned].
- 20 MHz on WR: two bytes a pixel, a 320x240 frame about 7.7 ms on the wire, a quarter of SPI's 30.7 ms at 40 MHz.
- The classic ESP32 has an i80 bus too, through I2S (esp_lcd_panel_io_i2s.c): not used here.

## To learn

Whether 20 MHz is clean on the WT32S3's lines, and whether 0x3C goes on the same on 8 lines as over SPI.
