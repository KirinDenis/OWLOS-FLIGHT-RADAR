/* display: one face for every screen. main.c draws a frame strip by strip and hands each strip over, and the driver
 * sends it. here the one driver is lcd_spi.c, for the 2.8" CYD; decomposition/one-code-every-screen has the same calls
 * on three buses, and this file is copied from it. cut down from OWLOS Flight Radar's firmware/main/display.h */
#pragma once
#include "gfx.h"
#include "board.h"

void disp_init(void);
/* a strip of the frame, top to bottom, GFX_W wide. the last of a frame may be lower */
void disp_strip(const canvas_t *cv);
/* the frame is done: e-paper prints it here, seconds; an SPI panel waits for its last strip to go out */
void disp_frame_end(void);
/* the screen start-ups a board may want: three on the 2.8" CYD, sold with three screens under one name, two colour
 * orders on the RGB bus, one elsewhere. disp_profile before disp_init only picks; after it, starts the screen again */
int disp_profiles(void);
void disp_profile(int p);
const char *disp_profile_name(void);
