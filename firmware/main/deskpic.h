/* the desk's picture over the console, kept in the flash: the big face's (deskpic.c), the small boards' (deskpic_small.c) */
#pragma once

/* a console line: 1 if it was one of OWLOS DESKPIC's, answered */
int deskpic_line(const char *line);

/* power on, after tiles_init: the kept picture under the desk again, if it was made for home as it is now */
void deskpic_init(void);

/* main.c's: home as the settings have it now */
void main_home(float *lat, float *lon);

/* main.c's, from another task than the ui's: back once every frame begun before it is drawn. a picture taken off the
 * glass is read by none then */
void main_drawn(void);
