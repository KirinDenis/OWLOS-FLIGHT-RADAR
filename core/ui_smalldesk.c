/* the small boards' desk (0.20): the CYDs', config.h RADAR_DESK3D. the site's 3D map of home under the whole screen with
 * the planes over it, four square tiles with the apps that say most, each with its picture and its word now, keys at
 * the foot for the rest and for ALL, and the system's line along the top: the owl, the whole date, the time, the WiFi
 * and the gear. a plane that calls for help has that line, all of it, red.
 * the desk never draws an app: it asks for its name, its picture and its word (ui_smalldesk.h), so an app can come and
 * go without this file knowing.
 * the picture is the site's (firmware/main/deskpic_small.c), kept packed in the flash: these boards have no room for it
 * unpacked. a strip unpacks the blocks it needs, each core into a block of its own, and the camera that drew it says
 * where a plane stands on it (deskcam.h). a board that was not sent one has a floor of its own in its place, drawn here:
 * the range's rings round home seen from as low, and the planes stand on it the same way.
 * ui_desk.c keeps what every desk shares: what each server is doing, the owl's eyes, the card, the apps opening */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ui_smalldesk.h"
#include "deskcam.h"

#if RADAR_DESK3D

#define WHITE   RGB(255, 255, 255)
#define BRAND   RGB(255, 184, 72)                      /* the site's yellow, the same in every theme */
#define SOS_BG  RGB(120, 14, 14)                       /* the head while a plane calls for help */
#define SOS_INK RGB(255, 210, 90)
#define DEG     "\xC2\xB0"

/* --- where everything is, in the 2.8"'s pixels: a third as big again on the 3.5" --- */
static inline int kk(float n) { return (int)lroundf(n * (float)GFX_H / 240.0f); }
static inline float kf(float n) { return n * (float)GFX_H / 240.0f; }
#define HEAD   kk(22)                                  /* the system's line */
#define TILE   kk(84)
#define EDGE   kk(5)
#define HOME_X ((float)GFX_W / 2.0f)                   /* home on the glass: where the site's camera looks */
#define HOME_Y kf(118.5f)

#define TILES 4
static const uint8_t TILE_APP[TILES] = { SMALL_RADAR, SMALL_WEATHER, SMALL_SKY, SMALL_SHIPS };
#define KEYS 3
static const int8_t KEY_APP[KEYS] = { SMALL_MAP, SMALL_SCAN, -1 };   /* -1: ALL */
static const uint8_t ALL_APP[UI_APPS] = { SMALL_RADAR, SMALL_MAP, SMALL_WEATHER, SMALL_SKY, SMALL_SHIPS, SMALL_SCAN };

typedef struct { int x, y, w, h; } rect_t;

static rect_t tile_at(int i)
{
    return (rect_t){ i & 1 ? GFX_W - EDGE - TILE : EDGE, kk(i < 2 ? 27.0f : 115.0f), TILE, TILE };
}

static rect_t key_at(int i)
{
    const int gap = kk(6), w = (GFX_W - 2 * EDGE - (KEYS - 1) * gap) / KEYS;
    return (rect_t){ EDGE + i * (w + gap), kk(204), w, kk(32) };
}

static rect_t all_at(int i)                            /* ALL's sheet: three by two, under the head */
{
    const int s = kk(90), gap = kk(8), x0 = (GFX_W - 3 * s - 2 * gap) / 2, y0 = HEAD + (GFX_H - HEAD - 2 * s - gap) / 2;
    return (rect_t){ x0 + i % 3 * (s + gap), y0 + i / 3 * (s + gap), s, s };
}

static rect_t home_at(void)                            /* SET YOUR HOME, under home's ring */
{
    const int w = font_width(&FONT_SMALL, "SET YOUR HOME") + kk(12), h = kk(20);
    return (rect_t){ (GFX_W - w) / 2, (int)HOME_Y + kk(14), w, h };
}

static int in(rect_t r, int x, int y, int pad)
{
    return x >= r.x - pad && x < r.x + r.w + pad && y >= r.y - pad && y < r.y + r.h + pad;
}

/* --- the scene under it all. its memory is the desk's while it is on the screen, and an app's after --- */
#define BLOCK    4096                                  /* the picture's numbers a block, as the site packs them */
#define RINGS    3
#define RING_N   36
#define SPOKES   12
#define FLOOR_R  10.0f                                 /* the floor: the range, in the scene's units */
#define FLOOR_D  30.0f                                 /* and the camera's way from home */

typedef struct {
    float    x, y, gx, gy;                             /* on the glass: the plane, the ground under it */
    float    ax[4], k, w;                              /* its axes there, its size, how far from the camera */
    uint32_t col;
    uint8_t  kind, over;                               /* over: there is ground of the map under it */
    uint8_t  i;                                        /* in ui_t.snap */
    int8_t   name;                                     /* its name, with the tiles away: 1 right of it, -1 left, 0 no room */
} over_t;

typedef struct {
    const smallpic_t *pic;                             /* the picture it is drawn from, NULL: the floor */
    uint32_t pal[256];
    uint32_t pal_of;                                   /* which picture's colours, and in which of the board's */
    int      pal_theme;
    uint8_t *block;                                    /* two blocks unpacked, a core's each; with a picture only */
    int      have[2];                                  /* which, -1 none */
    float    m[16], per_km;                            /* the camera: the picture's, or the floor's */
    float    ring[RINGS][RING_N + 1][2], spoke[SPOKES][4];
    float    hx, hy;                                   /* home on the glass */
    int      n;
    over_t   pl[SKY_MAX];
} scene_t;
static scene_t *D;                                     /* NULL: not on the screen, or no memory: plain ground */

static const smallpic_t *volatile s_pic;
static volatile uint32_t s_pic_n;                      /* counts them: another one may come in the same place */
static small_found_t S;
static int s_bare;                                     /* the tiles away: the map alone */
static struct { uint32_t icao; char what[12], where[28]; } s_sos;   /* icao 0: nobody calls */
static char s_date[20];

void smalldesk_picture(const smallpic_t *p)
{
    s_pic_n++;
    s_pic = p;
}

int smalldesk_pictured(const ui_t *u)
{
    const smallpic_t *p = s_pic;
    return p && fabsf(p->lat - u->cfg.lat) <= 1e-4f && fabsf(p->lon - u->cfg.lon) <= 1e-4f;
}

/* the night's picture in the board's colours, by how light each is: as the 7" has it. ARCTIC's are the site's own */
static void tint(uint32_t *pal, int theme)
{
    static const float AT[5] = { 0.0f, 0.14f, 0.42f, 0.72f, 1.0f };
    const theme_t *t = &UI_THEME[theme];
    const uint32_t ink[5] = { t->bg0, t->glass, t->quiet, t->prim, t->focus };
    for (int i = 0; i < 256; i++) {
        const uint32_t c = pal[i];
        const float l = ((float)(c >> 16 & 255u) * 0.2126f + (float)(c >> 8 & 255u) * 0.7152f + (float)(c & 255u) * 0.0722f) / 255.0f;
        int s = 0;
        while (s < 3 && l > AT[s + 1]) {
            s++;
        }
        pal[i] = gfx_mix(ink[s], ink[s + 1], (uint32_t)(256.0f * clampf((l - AT[s]) / (AT[s + 1] - AT[s]), 0, 1)));
    }
}

static float ground(float x, float z)
{
    const smallpic_t *p = D->pic;
    return p ? cam_grid(p->y, p->n, p->x0, p->z0, p->step, x, z) : 0.0f;
}

/* the floor's camera: the site's low view (20 degrees up) from due south, home where the site puts it, the range's ring
 * 140 of the 2.8"'s pixels each way. a point's depth is w = D - y sin - z cos, how high it is there y cos - z sin */
static void floor_camera(const ui_t *u)
{
    const float a = 20.0f * D2R, s = sinf(a), c = cosf(a), f = kf(14.0f) * FLOOR_D;
    const float fx = 2.0f * f / (float)GFX_W, fy = 2.0f * f / (float)GFX_H, b = 1.0f - 2.0f * HOME_Y / (float)GFX_H;
    const float m[16] = { fx, 0, 0, 0,  0, fy * c - b * s, 0, -s,  0, -fy * s - b * c, 0, -c,  0, b * FLOOR_D, 0, FLOOR_D };
    memcpy(D->m, m, sizeof m);
    D->per_km = FLOOR_R / range_km(&u->cfg);
    float w;
    for (int r = 0; r < RINGS; r++) {
        for (int i = 0; i <= RING_N; i++) {
            const float q = (float)(360 / RING_N * i) * D2R, d = FLOOR_R * (float)(r + 1) / RINGS;
            cam_put(D->m, sinf(q) * d, 0, -cosf(q) * d, &D->ring[r][i][0], &D->ring[r][i][1], &w);
        }
    }
    for (int i = 0; i < SPOKES; i++) {
        const float q = (float)(360 / SPOKES * i) * D2R, x = sinf(q), z = -cosf(q);
        cam_put(D->m, x * FLOOR_R / RINGS, 0, z * FLOOR_R / RINGS, &D->spoke[i][0], &D->spoke[i][1], &w);
        cam_put(D->m, x * FLOOR_R, 0, z * FLOOR_R, &D->spoke[i][2], &D->spoke[i][3], &w);
    }
}

/* each plane where the camera has it, the ground under it, where it heads; the farthest first */
static void planes_frame(const ui_t *u)
{
    const smallpic_t *p = D->pic;
    const float squash = cam_squash(D->m);
    float home_w = FLOOR_D;
    D->hx = HOME_X;
    D->hy = HOME_Y;
    D->n = 0;
    if (p && p->n < 2) {
        return;                                        // its camera has not come yet: the map alone
    }
    cam_put(D->m, 0, ground(0, 0), 0, &D->hx, &D->hy, &home_w);
    for (int i = 0; i < u->snap.n && i < SKY_MAX; i++) {
        const plane_t *q = &u->snap.p[i];
        if (!q->icao) {
            continue;
        }
        float e, n;
        plane_now(&u->snap, q, u->now, &e, &n);
        if (u->fol_on) {
            geo_offset(u->cfg.lat, u->cfg.lon, q->lat, q->lon, &e, &n);   // round a plane followed: from home, the map's
        }
        const float x = e * D->per_km, z = -n * D->per_km;
        int over = x * x + z * z <= FLOOR_R * FLOOR_R;
        if (p) {
            const float side = (float)(p->n - 1) * p->step;
            over = x > p->x0 && x < p->x0 + side && z > p->z0 && z < p->z0 + side;
        } else if (!over) {
            continue;                                  // past the floor's last ring there is nothing for it to be over
        }
        const float g = ground(x, z), y = q->ground ? g + 0.004f : fmaxf(cam_shown_km((float)q->alt * 0.0003048f), g + 0.02f);
        const float tr = q->track * D2R, ts = sinf(tr), tc = cosf(tr);
        float hx, hy, hw, gw;
        over_t o;
        if (!cam_put(D->m, x, y, z, &o.x, &o.y, &o.w) || !cam_put(D->m, x, g, z, &o.gx, &o.gy, &gw) ||
            !cam_put(D->m, x + ts * 0.3f, y, z - tc * 0.3f, &hx, &hy, &hw)) {
            continue;
        }
        if (o.x < -20 || o.x > GFX_W + 20 || o.y < (float)HEAD || o.y > GFX_H + 20) {
            continue;
        }
        cam_axes(o.ax, hx - o.x, hy - o.y, squash);
        o.k = clampf(home_w / o.w, 0.7f, 1.5f);        // nearer, bigger: 1 at home's distance
        o.col = alt_colour(u, q);
        o.kind = q->kind;
        o.over = (uint8_t)over;
        o.i = (uint8_t)i;
        int j = D->n++;
        for (; j > 0 && D->pl[j - 1].w < o.w; j--) {
            D->pl[j] = D->pl[j - 1];
        }
        D->pl[j] = o;
    }
}

/* the tiles away: the planes' names, the nearest to the eye first, each beside its plane where it is on the glass and
 * clear of the names before it */
static void names_frame(const ui_t *u)
{
    const int h = FONT_LINE_H(&FONT_SMALL), gap = kk(9);
    for (int i = D->n - 1; i >= 0; i--) {
        over_t *o = &D->pl[i];
        const int w = font_width(&FONT_SMALL, u->snap.p[o->i].flight);
        o->name = 0;
        for (int side = 1; side >= -1 && !o->name && w; side -= 2) {
            const int x = (int)o->x + (side > 0 ? gap : -gap - w), y = (int)o->y;
            int clear = x >= 2 && x + w < GFX_W - 2 && y > HEAD + h;
            for (int j = D->n - 1; j > i && clear; j--) {
                const over_t *q = &D->pl[j];
                if (q->name) {
                    const int qw = font_width(&FONT_SMALL, u->snap.p[q->i].flight), qx = (int)q->x + (q->name > 0 ? gap : -gap - qw);
                    clear = x + w < qx || x > qx + qw || abs(y - (int)q->y) >= h;
                }
            }
            if (clear) {
                o->name = (int8_t)side;
            }
        }
    }
}

/* home's day, all of it: SAT 2 JAN 2027. the days since 1970 into a date: H. Hinnant's civil_from_days */
static void date_frame(const ui_t *u)
{
    static const char *const WD[7] = { "THU", "FRI", "SAT", "SUN", "MON", "TUE", "WED" };   /* 1970 began on a Thursday */
    static const char *const MON[12] = { "JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC" };
    s_date[0] = 0;
    if (!u->net.utc) {
        return;
    }
    const int32_t days = (int32_t)(((int64_t)u->net.utc + (u->wx ? u->wx->utc_min * 60 : 0)) / 86400);
    const int32_t z = days + 719468, era = z / 146097, doe = z - era * 146097;
    const int32_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365, doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const int32_t mp = (5 * doy + 2) / 153, mon = mp < 10 ? mp + 3 : mp - 9;
    snprintf(s_date, sizeof s_date, "%s %d %s %d", WD[days % 7], (int)(doy - (153 * mp + 2) / 5 + 1), MON[mon - 1],
             (int)(yoe + era * 400 + (mon <= 2)));
}

/* a plane that calls for help, the nearest: the head is its own till it stops */
static void sos_frame(const ui_t *u)
{
    const plane_t *best = NULL;
    for (int i = 0; i < u->snap.n; i++) {
        const plane_t *p = &u->snap.p[i];
        if (p->icao && (p->squawk == 7500 || p->squawk == 7600 || p->squawk == 7700) && (!best || p->dist < best->dist)) {
            best = p;
        }
    }
    s_sos.icao = best ? best->icao : 0;
    if (!best) {
        return;
    }
    snprintf(s_sos.what, sizeof s_sos.what, "SOS %d", (int)best->squawk);
    char name[10];
    if (best->flight[0]) {
        snprintf(name, sizeof name, "%s", best->flight);
    } else {
        snprintf(name, sizeof name, "%06X", (unsigned)best->icao);
    }
    snprintf(s_sos.where, sizeof s_sos.where, "%s, %d %s %s", name, (int)lroundf(best->dist / unit_km(u->cfg.dist_unit)),
             unit_name(u->cfg.dist_unit), compass8(best->brg));
}

static void scene_free(void)
{
    if (D) {
        free(D->block);
        free(D);
        D = NULL;
    }
}

void smalldesk_frame(ui_t *u, const small_found_t *f)
{
    S = *f;
    if (!S.seen) {
        scene_free();                                  // the strips of the frame before are all drawn, the second core's too
        return;
    }
    date_frame(u);
    sos_frame(u);
    if (!D) {
        D = calloc(1, sizeof *D);
        if (!D) {
            return;                                    // no memory now: the tiles on plain ground, tried again
        }
    }
    const smallpic_t *pic = smalldesk_pictured(u) ? s_pic : NULL;
    if (pic && !D->block) {
        D->block = malloc(2 * BLOCK);
        D->have[0] = D->have[1] = -1;
        if (!D->block) {
            pic = NULL;
        }
    }
    if (!pic && D->block) {
        free(D->block);
        D->block = NULL;
    }
    D->pic = pic;
    if (pic) {
        if (D->pal_of != s_pic_n || D->pal_theme != u->theme) {
            pic->colours(D->pal);
            if (!pic->day && u->theme) {
                tint(D->pal, u->theme);
            }
            D->pal_of = s_pic_n;
            D->pal_theme = u->theme;
            D->have[0] = D->have[1] = -1;
        }
        memcpy(D->m, pic->m, sizeof D->m);
        D->per_km = pic->per_km;
    } else {
        floor_camera(u);
    }
    planes_frame(u);
    if (s_bare) {
        names_frame(u);
    }
}

/* --- the strips --- */
static void d_picture(canvas_t *cv)
{
    const int me = cv->helper ? 1 : 0;
    uint8_t *mine = D->block + me * BLOCK;
    for (int y = cv->y0; y < cv->y0 + cv->h; y++) {
        uint32_t *row = gfx_row(cv, y);
        int at = y * GFX_W;
        for (int x = 0; x < GFX_W;) {
            const int b = at / BLOCK, o = at % BLOCK, n = GFX_W - x < BLOCK - o ? GFX_W - x : BLOCK - o;
            if (D->have[me] != b) {
                D->have[me] = D->pic->block(b, mine) ? b : -1;
            }
            if (D->have[me] == b) {
                const uint8_t *q = mine + o;
                for (int i = 0; i < n; i++) {
                    row[x + i] = D->pal[q[i]];
                }
            } else {
                for (int i = 0; i < n; i++) {
                    row[x + i] = C_BG0;
                }
            }
            x += n;
            at += n;
        }
    }
}

static void d_floor(const ui_t *u, canvas_t *cv)
{
    for (int y = cv->y0; y < cv->y0 + cv->h; y++) {    // the air darkest at the top, the floor a little lighter towards the eye
        const uint32_t c = gfx_mix(C_BG0, C_PANEL, (uint32_t)(y * 150 / GFX_H));
        uint32_t *row = gfx_row(cv, y);
        for (int x = 0; x < GFX_W; x++) {
            row[x] = c;
        }
    }
    if (!D) {
        return;
    }
    for (int i = 0; i < SPOKES; i++) {
        const float *p = D->spoke[i];
        gfx_line(cv, p[0], p[1], p[2], p[3], 1.0f, C_PRIM, i % 3 ? 26 : 60);
    }
    for (int r = 0; r < RINGS; r++) {
        for (int i = 0; i < RING_N; i++) {
            const float *p = D->ring[r][i], *q = D->ring[r][i + 1];
            gfx_line(cv, p[0], p[1], q[0], q[1], r == RINGS - 1 ? 1.4f : 1.0f, C_PRIM, r == RINGS - 1 ? 130 : 70);
        }
    }
    char b[16];
    snprintf(b, sizeof b, "%d %s", (int)lroundf(range_km(&u->cfg) / unit_km(u->cfg.dist_unit)), unit_name(u->cfg.dist_unit));
    desk_word(cv, &FONT_SMALL, D->ring[RINGS - 1][RING_N / 2][0], D->ring[RINGS - 1][RING_N / 2][1] - kf(3), b, C_PRIM, 190, 0);
    desk_word(cv, &FONT_SMALL, D->ring[RINGS - 1][0][0], D->ring[RINGS - 1][0][1] - kf(3), "N", C_PRIM, 190, 0);
}

static void d_planes(const ui_t *u, canvas_t *cv)
{
    if (gfx_touches(cv, (int)(D->hy - kf(12)), (int)(D->hy + kf(12)))) {
        desk_ring(cv, D->hx, D->hy, kf(6), 1.0f, BRAND, 0.8f);   // home
        gfx_disc(cv, D->hx, D->hy, kf(2), BRAND, 255);
    }
    for (int i = 0; i < D->n; i++) {
        const over_t *o = &D->pl[i];
        const float r = kf(12) * o->k, low = o->over ? fmaxf(o->gy, o->y) : o->y;
        if (!gfx_touches(cv, (int)(o->y - r), (int)(low + r))) {
            continue;
        }
        if (o->over) {
            gfx_line(cv, o->gx, o->gy, o->x, o->y, 1.0f, o->col, 100);
            gfx_disc(cv, o->gx, o->gy, 1.2f, o->col, 150);
        }
        silhouette_on(cv, o->kind, o->x, o->y, o->ax, 0.0f, kf(0.66f) * o->k * 1.35f, C_BG0, 216);
        silhouette_on(cv, o->kind, o->x, o->y, o->ax, 0.0f, kf(0.66f) * o->k, o->col, 255);
        if (s_bare && o->name) {
            desk_word(cv, &FONT_SMALL, o->x + kf(9) * (float)o->name, o->y - kf(3), u->snap.p[o->i].flight, C_FOCUS, 220, -o->name);
        }
    }
}

static void round_edge(canvas_t *cv, rect_t b, float r, uint32_t c, float a)
{
    enum { Q = 5 };                                    // a corner's points
    float p[2 * 4 * Q];
    const float x0 = (float)b.x + 0.5f, y0 = (float)b.y + 0.5f, x1 = x0 + (float)b.w - 1, y1 = y0 + (float)b.h - 1;
    const float cx[4] = { x1 - r, x1 - r, x0 + r, x0 + r }, cy[4] = { y0 + r, y1 - r, y1 - r, y0 + r };
    for (int k = 0, n = 0; k < 4; k++) {
        for (int j = 0; j < Q; j++, n++) {
            const float q = (-90.0f + 90.0f * (float)k + 90.0f / (Q - 1) * (float)j) * D2R;
            p[2 * n] = cx[k] + cosf(q) * r;
            p[2 * n + 1] = cy[k] + sinf(q) * r;
        }
    }
    desk_edges(cv, p, 4 * Q, kf(0.9f), c, a);
}

// dark glass over the map, more of it over a day's: the words on it stay clear
static int glass(void) { return D && D->pic && D->pic->day ? 205 : 178; }

// an app's tile: its picture, its name, its word now. lit under the finger, and a moment when it got something
static void d_tile(const ui_t *u, canvas_t *cv, rect_t b, int app)
{
    if (!gfx_touches(cv, b.y - 6, b.y + b.h + 6)) {
        return;
    }
    const int press = S.press == 1 + app;
    const uint32_t at = u->desk.lit_app[app];
    const float since = at ? (float)(u->now - at) / 1200.0f : 1.0f, glow = since < 1.0f ? (1.0f - since) * (1.0f - since) : 0.0f;
    round_box(cv, b.x, b.y, b.w, b.h, kk(9), press ? C_GLASS : gfx_mix(C_BG0, C_PANEL, 120), press ? 220 : glass());
    round_edge(cv, b, kf(9), press ? C_FOCUS : gfx_mix(C_PRIM, C_FOCUS, (uint32_t)(200 * glow)), press ? 1.0f : 0.62f + 0.38f * glow);
    const char *name = desk_app_name(app), *said = S.said[app];
    const font_t *fn = font_width(&FONT_MEDIUM, name) < b.w - kk(10) ? &FONT_MEDIUM : &FONT_SMALL;
    const float cx = (float)b.x + (float)b.w / 2, word = (float)(b.y + b.h) - kf(6), base = word - (float)FONT_ASCENT(&FONT_SMALL) - kf(4);
    const float top = (float)b.y + kf(5), room = base - (float)FONT_ASCENT(fn) - kf(3) - top;
    canvas_t part;
    if (gfx_sub(cv, (int)top - 2, (int)(top + room) + 3, &part)) {
        desk_app_pic(u, &part, app, cx, top + room / 2, fminf(room, (float)b.w * 0.66f), 255);
    }
    desk_word(cv, fn, cx, base, name, press ? C_FOCUS : C_PRIM, 255, 0);
    if (said && font_width(&FONT_SMALL, said) <= b.w - 4) {
        desk_word(cv, &FONT_SMALL, cx, word, said, S.said_c[app], 255, 0);
    }
}

static void d_key(canvas_t *cv, rect_t b, const char *name, int press, uint32_t c)
{
    if (!gfx_touches(cv, b.y - 6, b.y + b.h + 6)) {
        return;
    }
    round_box(cv, b.x, b.y, b.w, b.h, kk(6), press ? C_GLASS : gfx_mix(C_BG0, C_PANEL, 120), press ? 220 : glass());
    round_edge(cv, b, kf(6), press ? C_FOCUS : c, press ? 1.0f : 0.5f);
    desk_word(cv, &FONT_SMALL, (float)b.x + (float)b.w / 2, (float)b.y + (float)(b.h + FONT_ASCENT(&FONT_SMALL)) / 2 - 1, name,
              press ? C_FOCUS : c, 255, 0);
}

/* the owl in the head's corner, the system's own button: its eyes go where the data is, and it blinks. the feathers the
 * big one has on its breast ran into a blue beard at this size: none here */
static void d_owl(const ui_t *u, canvas_t *cv, float x, float y, float r)
{
    const int asleep = !u->net.wifi;
    for (int s = -1; s <= 1; s += 2) {
        const float q = (float)s * r;
        gfx_tri(cv, x + q * 0.22f, y - r * 0.86f, x + q * 0.62f, y - r * 1.12f, x + q * 0.58f, y - r * 0.6f, BRAND, 230);
        gfx_ring(cv, x + q * 0.36f, y - r * 0.08f, r * 0.47f, 1.0f, C_PRIM, 90);
    }
    const float er = r * 0.3f, rw = fmaxf(1.2f, r * 0.08f);
    for (int s = -1; s <= 1; s += 2) {
        const float ex = x + (float)s * r * 0.36f, ey = y - r * 0.08f;
        if (S.blink || asleep) {                       // shut: it sleeps while there is no WiFi
            gfx_line(cv, ex - er, ey, ex + er, ey, rw, BRAND, 255);
            continue;
        }
        gfx_disc(cv, ex, ey, er, C_BG0, 255);
        gfx_ring(cv, ex, ey, er, rw, BRAND, 255);
        const float ix = ex + u->desk.ex * er * 0.35f, iy = ey + u->desk.ey * er * 0.35f;
        gfx_disc(cv, ix, iy, er * 0.62f, C_PRIM, 255);
        gfx_glow(cv, ix, iy, er * 0.5f, C_FOCUS, 200);
        gfx_disc(cv, ix, iy, er * 0.24f, C_BG0, 255);
    }
    gfx_tri(cv, x - r * 0.1f, y + r * 0.1f, x + r * 0.1f, y + r * 0.1f, x, y + r * 0.38f, BRAND, 255);
}

/* the system's line: what an eye wants without asking. the rest of the board is behind the owl */
#define GEAR_X (GFX_W - kf(14))
#define BARS_X (GFX_W - kf(42))
#define TIME_X (GFX_W - kf(52))                        /* where the time ends */
#define NOTE_X kf(126)                                 /* a warning's sign, in the free middle */

static void d_head(const ui_t *u, canvas_t *cv)
{
    if (!gfx_touches(cv, 0, HEAD + 1)) {
        return;
    }
    const float small = (float)(HEAD + FONT_ASCENT(&FONT_SMALL)) / 2 - 1, big = (float)(HEAD + FONT_ASCENT(&FONT_MEDIUM)) / 2 - 1;
    const int sos = s_sos.icao != 0;
    const uint32_t ink = sos ? WHITE : C_PRIM;
    gfx_fill(cv, 0, 0, GFX_W, HEAD, sos ? SOS_BG : gfx_mix(C_BG0, C_PANEL, 90), sos ? 235 : glass() - 4);
    gfx_hline(cv, 0, GFX_W - 1, HEAD - 1, sos ? C_ALARM : C_PRIM, sos ? 255 : 70);
    desk_gear(cv, GEAR_X, (float)HEAD / 2, kf(6.5f), ink, sos ? SOS_BG : C_BG0);
    desk_bars(cv, BARS_X, kf(5), kf(11), ink);
    if (sos) {
        desk_sign(cv, kf(13), (float)HEAD / 2, kf(6), SOS_INK, 255);
        desk_word(cv, &FONT_MEDIUM, kf(25), big, s_sos.what, WHITE, 255, -1);
        desk_word(cv, &FONT_SMALL, TIME_X, small, s_sos.where, SOS_INK, 255, 1);
        return;
    }
    d_owl(u, cv, kf(14), kf(12.5f), kf(9));
    desk_word(cv, &FONT_SMALL, kf(30), small, s_date, BRAND, 255, -1);
    desk_word(cv, &FONT_MEDIUM, TIME_X, big, S.clock, C_FOCUS, 255, 1);
    const int worst = wx_alert_worst(&u->alert);
    if (!u->net.wifi) {
        desk_word(cv, &FONT_SMALL, NOTE_X, small, "NO WIFI", C_ALARM, 255, -1);
    } else if (worst >= 0) {
        const uint32_t c = u->alert.level[worst] == WXA_RED ? C_ALARM : C_LOW;
        desk_sign(cv, NOTE_X, (float)HEAD / 2, kf(4.5f), c, 255);
        desk_word(cv, &FONT_SMALL, NOTE_X + kf(9), small, alert_word(&u->alert, worst), c, 255, -1);
    }
}

void smalldesk_draw(const ui_t *u, canvas_t *cv)
{
    const int all = u->desk.card == SMALL_CARD_ALL;
    if (D && D->pic) {
        d_picture(cv);
    } else {
        d_floor(u, cv);
    }
    ui_lap((ui_t *)u, cv, 1);
    if (D) {
        d_planes(u, cv);
    }
    ui_lap((ui_t *)u, cv, 2);
    if (D && D->pic) {                                 // the map's people
        desk_word(cv, &FONT_SMALL, HOME_X, kf(199), "\xC2\xA9 OpenStreetMap", C_DIM, 200, 0);
    }
    if (all) {
        gfx_fill(cv, 0, HEAD, GFX_W, GFX_H - HEAD, C_BG0, 150);
        for (int i = 0; i < UI_APPS; i++) {
            d_tile(u, cv, all_at(i), ALL_APP[i]);
        }
    } else if (!s_bare) {
        for (int i = 0; i < TILES; i++) {
            d_tile(u, cv, tile_at(i), TILE_APP[i]);
        }
        for (int i = 0; i < KEYS; i++) {
            const int app = KEY_APP[i];
            d_key(cv, key_at(i), app < 0 ? "ALL" : desk_app_name(app), app < 0 ? ui_pressing(u) && u->t_hit == HIT_DESK + SMALL_H_ALL : S.press == 1 + app, C_PRIM);
        }
        if (S.home_hint) {
            d_key(cv, home_at(), "SET YOUR HOME", ui_pressing(u) && u->t_hit == HIT_DESK + SMALL_H_HOME, C_LOW);
        }
    }
    ui_lap((ui_t *)u, cv, 3);
    d_head(u, cv);
    ui_lap((ui_t *)u, cv, 4);
}

/* --- touch --- */
int smalldesk_hit(const ui_t *u, int x, int y)
{
    const int all = u->desk.card == SMALL_CARD_ALL;
    if (y < HEAD + kk(3)) {                            // the head first: a finger is bigger than it
        if (all) {
            return HIT_DESK + SMALL_H_CARD;
        }
        if ((float)x > BARS_X) {
            return HIT_DESK + SMALL_H_GEAR;
        }
        if (s_sos.icao) {
            return HIT_DESK + SMALL_H_SOS;
        }
        if ((float)x < kf(30)) {
            return HIT_DESK + SMALL_H_HUB;
        }
        if (u->net.wifi && wx_alert_worst(&u->alert) >= 0 && (float)x > NOTE_X - kf(8) && (float)x < NOTE_X + kf(66)) {
            return HIT_DESK + SMALL_H_APP + SMALL_WEATHER;
        }
        return HIT_NONE;
    }
    if (all) {
        for (int i = 0; i < UI_APPS; i++) {
            if (in(all_at(i), x, y, kk(3))) {
                return HIT_DESK + SMALL_H_APP + ALL_APP[i];
            }
        }
        return HIT_DESK + SMALL_H_CARD;
    }
    if (!s_bare) {
        for (int i = 0; i < TILES; i++) {
            if (in(tile_at(i), x, y, 2)) {
                return HIT_DESK + SMALL_H_APP + TILE_APP[i];
            }
        }
        for (int i = 0; i < KEYS; i++) {
            if (in(key_at(i), x, y, kk(3))) {
                return HIT_DESK + (KEY_APP[i] < 0 ? SMALL_H_ALL : SMALL_H_APP + KEY_APP[i]);
            }
        }
        if (S.home_hint && in(home_at(), x, y, kk(4))) {
            return HIT_DESK + SMALL_H_HOME;
        }
    }
    return HIT_DESK + SMALL_H_MAP;
}

int smalldesk_act(ui_t *u, int hit, ui_cmd_t *cmd)
{
    switch (hit - HIT_DESK) {
    case SMALL_H_ALL:
        u->desk.card = SMALL_CARD_ALL;
        return 1;
    case SMALL_H_MAP:
        s_bare = !s_bare;
        return 1;
    case SMALL_H_SOS:
        desk_open(u, cmd, SMALL_RADAR);
        u->sel = s_sos.icao;
        return 1;
    default:
        return 0;
    }
}

#endif
