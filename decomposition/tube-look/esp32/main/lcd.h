/* the screen: its SPI bus, its start-up commands, and windows of it filled by DMA. a part of the scene goes out as
 * one window: lcd_window says where, then its strips one after another, each packed into the buffer lcd_buffer
 * gives and sent with lcd_send. a strip is sent while the next one is drawn */
#pragma once
#include <stdint.h>

/* the bus, the start-up as profile p, the backlight on */
void lcd_init(int profile);
/* the start-ups this board's screen may want: three, as three revisions of the CYD are sold under one name */
int lcd_profiles(void);
const char *lcd_profile_name(void);
/* start the screen again as profile p. between frames: what it showed is lost */
void lcd_profile(int p);
/* the window the next strips fill, in screen pixels, row by row from its top */
void lcd_window(int x, int y, int w, int h);
/* the buffer for the next strip: free, the strip that went out of it has gone. at most the widest part's
 * width * STRIP_ROWS pixels, RGB565 with the high byte first */
uint16_t *lcd_buffer(void);
/* the strip in that buffer, n pixels, goes into the window after the one before. it returns while it goes out */
void lcd_send(int n);
/* until the last strip has gone: the frame is on the glass */
void lcd_wait_idle(void);
/* strips that waited over 200 ms for the one before: 0 on a healthy bus */
unsigned lcd_late(void);
