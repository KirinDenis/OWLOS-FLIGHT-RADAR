// the M5Stack CoreS3's power chip and IO expander (cores3.c)
#pragma once
void cores3_power_on(void);          // the rails up, the screen and the touch out of reset, the light off
void cores3_backlight(int percent);
int  cores3_screen_is_e(void);       // 1 an ILI9342E, 0 an ILI9342C. before the SPI bus is set up
