/* the lines a page and a board say to each other. the page:
 *   OWLOS HELLO                  who is there
 *   OWLOS GET                    what it has
 *   OWLOS SET {"name":"..",...}  any of the settings; what is left out stays as it is
 * the board:
 *   OWLOS READY settings-over-usb <version> <build> <mac>   at power on, and to HELLO
 *   OWLOS CFG {...}              to GET. never the password, only "pass_kept"
 *   OWLOS OK                     to SET: all of it is kept in flash
 *   OWLOS ERR <why>              to SET: none of it was taken; also to a line too long
 *   OWLOS WIFI JOINING | UP <address> | DOWN <reason> | OFF    when its WiFi changes
 * any other line is let pass with no answer: the log and the junk of a restart come on the same cable */
#pragma once
#include "settings.h"

/* the settings from the store, and the WiFi started with them */
void console_init(void);

/* one line, as line_take found it */
void console_line(const char *line);

/* OWLOS READY ...: the last thing a target does at power on, when everything it promises is there */
void console_ready(void);

/* the WiFi's news, said in the console's words: "JOINING", "UP" with the address, "DOWN" with the reason, "OFF" */
void console_wifi(const char *what, const char *detail);

/* the settings as they are now: for a target that acts on them, and for a test */
const settings_t *console_settings(void);
