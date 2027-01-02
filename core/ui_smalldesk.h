/* the small boards' desk (ui_smalldesk.c), config.h RADAR_DESK3D: what ui_desk.c hands it and what it borrows of it */
#ifndef UI_SMALLDESK_H
#define UI_SMALLDESK_H
#include "ui_int.h"
#include "font.h"

#if RADAR_DESK3D

/* the apps (ui_desk.c A_*), the same numbers: ui_desk.c checks they are */
enum { SMALL_RADAR, SMALL_SKY, SMALL_WEATHER, SMALL_SHIPS, SMALL_SCAN, SMALL_MAP };

/* its taps, over HIT_DESK. the first are ui_desk.c's own (H_*), checked there too */
#define SMALL_H_APP  0
#define SMALL_H_HUB  10                              /* the owl: the card THIS BOARD */
#define SMALL_H_GEAR 11
#define SMALL_H_HOME 12                              /* SET YOUR HOME */
#define SMALL_H_CARD 40                              /* a tap past a card, or past ALL's sheet: it goes */
#define SMALL_H_ALL  50                              /* the key ALL: every app on a sheet */
#define SMALL_H_SOS  51                              /* the head while a plane calls for help: the radar with it picked */
#define SMALL_H_MAP  (HIT_DESK_MAP - HIT_DESK)       /* the map between the tiles: they go, or come back */
#define SMALL_CARD_ALL 5                             /* ui_t.desk.card: ALL's sheet, after ui_desk.c's DC_* */

/* what ui_desk.c found this frame, before the strips */
typedef struct {
    const char *said[UI_APPS];                       /* each app's word now, and its colour */
    uint32_t    said_c[UI_APPS];
    const char *clock;
    int         press;                               /* 1 + the app whose tile or key is drawn pressed, 0 none */
    int         bars, blink, home_hint;
    int         seen;                                /* the desk is on the screen: its memory is wanted */
} small_found_t;

void smalldesk_frame(ui_t *u, const small_found_t *f);   /* once a frame, at the end of desk_frame */
void smalldesk_draw(const ui_t *u, canvas_t *cv);        /* a strip, either core's: all but the card */
int  smalldesk_hit(const ui_t *u, int x, int y);
int  smalldesk_act(ui_t *u, int hit, ui_cmd_t *cmd);     /* 1: one of its own, done */

/* an app, as the desk has it: it never draws one itself, it asks for its name (desk_app_name, ui_int.h) and for its
 * picture (ui_desk.c) */
void desk_app_pic(const ui_t *u, canvas_t *cv, int app, float cx, float cy, float s, int a);

/* ui_desk.c's own marks: a word, a glowing outline, a glowing ring, the WiFi's bars, a warning sign */
void desk_word(canvas_t *cv, const font_t *f, float x, float base, const char *s, uint32_t c, int a, int align);   /* align -1 left, 0 middle, 1 right */
void desk_edges(canvas_t *cv, const float *p, int n, float w, uint32_t c, float a);
void desk_ring(canvas_t *cv, float x, float y, float r, float w, uint32_t c, float a);
void desk_bars(canvas_t *cv, float x, float y, float h, uint32_t c);
void desk_sign(canvas_t *cv, float x, float y, float r, uint32_t c, int a);

#endif
#endif
