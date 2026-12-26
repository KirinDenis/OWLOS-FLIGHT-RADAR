/*
 * preview - the flight radar's screen on PC, the same core/ code as the firmware. the demo sky
 * (core/demo.c) plays the free network: its JSON goes through the real parser. a script taps
 * like a finger and every page is saved as a PNG of what the panel shows (dithered RGB565).
 * usage: preview <out-dir>
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../core/sky.h"
#include "../../core/demo.h"
#include "../../core/ui.h"
#include "../../core/ui_int.h"
#if RADAR_EPAPER
#include "../../core/paper.h"
#endif

#include "png.inc"
#include "ground.inc"

static sky_t   sky;
static demo_t  demo;
static ui_t    ui;
static uint32_t t_ms;
static const char *g_dir;
static char    json[32768];

#define HOME_LAT 48.8945f              // Trencin: the shots' home, the tiles beside this file are its own
#define HOME_LON 18.0444f

// the sky moves on: an answer every 5 s, like the firmware asks
static void fly(int seconds)
{
    for (int s = 0; s < seconds; s++) {
        t_ms += 1000u;
        if (t_ms % 5000u == 0) {
            int n = demo_json(&demo, HOME_LAT, HOME_LON, range_km(&ui.cfg), t_ms, json, sizeof json);
            static sky_reader_t rd;                  // in pieces, like the network hands it over
            sky_read_begin(&rd, &sky, 0, t_ms);
            for (int at = 0; at < n; at += 37) sky_read(&rd, json + at, n - at < 37 ? n - at : 37);
            if (sky_read_end(&rd, &sky) < 0) printf("parse failed\n");
            sky_forget(&sky, t_ms);
        }
    }
}

#define STRIP 24
static uint32_t strip_px[GFX_PW * STRIP];
static uint16_t frame565[GFX_PW * GFX_PH];
#if RADAR_EPAPER
static uint8_t paper_fb[PAPER_STRIDE * GFX_H];       // the e-paper's 4 greys, 2 bits a pixel, as epd.c gets them
#endif

static int no_tiles;                                  // 1: as a board with no WiFi and no tiles kept, no map at all

static void render(void)
{
    make_ground(&ui);
    if (no_tiles) ui.map = NULL;
    ui.snap = sky;
    ui_frame(&ui, t_ms);                               // on paper it says which inks the strips are in (paper_inks)
    for (int y = 0; y < GFX_PH; y += STRIP) {
        canvas_t cv = { strip_px, y, y + STRIP <= GFX_PH ? STRIP : GFX_PH - y, 0 };
        ui_strip(&ui, &cv);
#if RADAR_EPAPER
        paper_pack(&cv, paper_fb);
#else
        gfx_pack565(&cv, frame565 + y * GFX_PW);
#endif
    }
}

static void shot(const char *name)
{
    render();
    const int zoom = GFX_SCALED ? 1 : 2, w = GFX_PW * zoom, h = GFX_PH * zoom;
    uint8_t *rgb = malloc((size_t)w * h * 3);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
#if RADAR_EPAPER
            // the glass's own greys, as the panel shows each 2-bit code (paper.h PAPER_LEVEL)
            int px = x / zoom, code = paper_fb[(y / zoom) * PAPER_STRIDE + (px >> 2)] >> (6 - 2 * (px & 3)) & 3;
            uint8_t *g = rgb + ((size_t)y * w + x) * 3;
            g[0] = g[1] = g[2] = PAPER_LEVEL[code];
            continue;
#endif
            uint16_t v = frame565[(y / zoom) * GFX_PW + x / zoom];
            if (!RADAR_RGB_BUS) v = (uint16_t)((v >> 8) | (v << 8));
            uint8_t *o = rgb + ((size_t)y * w + x) * 3;
            o[0] = (uint8_t)(((v >> 11) & 31) * 255 / 31);
            o[1] = (uint8_t)(((v >> 5) & 63) * 255 / 63);
            o[2] = (uint8_t)((v & 31) * 255 / 31);
        }
    char path[512];
    snprintf(path, sizeof path, "%s/%s.png", g_dir, name);
    if (write_png(path, rgb, w, h)) printf("wrote %s\n", path);
    free(rgb);
}

static void apply(const ui_cmd_t *c) { (void)c; }

static void tap(int x, int y)
{
    ui_cmd_t cmd;
    memset(&cmd, 0, sizeof cmd);
    ui.snap = sky;
    ui_frame(&ui, t_ms);
    for (int k = 0; k < 4; k++) ui_touch(&ui, 1, x, y, 0, 0, t_ms + k * 20u, &cmd);
    ui_touch(&ui, 0, x, y, 0, 0, t_ms + 100u, &cmd);
    apply(&cmd);
}

static void drag(int x0, int y0, int x1, int y1)
{
    ui_cmd_t cmd;
    memset(&cmd, 0, sizeof cmd);
    for (int k = 0; k <= 10; k++) ui_touch(&ui, 1, x0 + (x1 - x0) * k / 10, y0 + (y1 - y0) * k / 10, 0, 0, t_ms + k * 20u, &cmd);
    ui_touch(&ui, 0, x1, y1, 0, 0, t_ms + 260u, &cmd);
}

// a finger put down, moved through points, lifted: like the touch task sends it, a sample every 20 ms
static void finger(const int (*pts)[2], int n, int lift)
{
    ui_cmd_t cmd;
    memset(&cmd, 0, sizeof cmd);
    ui.snap = sky;
    ui_frame(&ui, t_ms);
    for (int k = 0; k < n; k++) { ui_touch(&ui, 1, pts[k][0], pts[k][1], 0, 0, t_ms, &cmd); t_ms += 20u; }
    if (lift) ui_touch(&ui, 0, pts[n - 1][0], pts[n - 1][1], 0, 0, t_ms, &cmd);
}

// along a circle round the scope centre, from angle a0 to a1 (degrees, 0 up, clockwise), radius r0 to r1
static int path(int (*pts)[2], float a0, float a1, float r0, float r1, int n)
{
    for (int k = 0; k < n; k++) {
        float f = (float)k / (float)(n - 1), a = (a0 + (a1 - a0) * f) * D2R, r = r0 + (r1 - r0) * f;
        pts[k][0] = (int)lroundf(SCX + r * sinf(a));
        pts[k][1] = (int)lroundf(SCY - r * cosf(a));
    }
    return n;
}

static int find(const char *flight)
{
    for (int i = 0; i < sky.n; i++) if (!strcmp(sky.p[i].flight, flight)) return i;
    return -1;
}

static void pick(const char *flight)
{
    int i = find(flight);
    ui.sel = i >= 0 ? sky.p[i].icao : 0;
    if (i < 0) printf("  %s is not in the sky now\n", flight);
}

// HUE LIST SET: the panel's buttons, or on the round glass the row a tap on nothing brings up
static void press(int i)
{
#if RADAR_ROUND
    ui.menu_until = t_ms + ROUND_MENU_MS;
    int m = i ? i + 1 : 0;                           // the row has the look's button second
    tap(menu_x(m) + MENU_W / 2, MENU_Y + MENU_H / 2);
#else
    tap(TX - 3 + i * (BTN_W + 3) + BTN_W / 2, BTN_Y + 10);
#endif
}

// the bottom bar of a page: n buttons, press the i-th
static void press_bar(int i, int n)
{
    int w = (BAR_R - BAR_L - 8 - (n - 1) * 4) / n;
    tap(BAR_L + 4 + i * (w + 4) + w / 2, BAR_Y + BAR_H / 2);
}

/* a stormy day for the weather's warnings: a front comes in the evening, the pressure falls 11 hPa
 * ahead of it (red), the gusts reach 85 km/h (amber). utc is the hour it begins at, home an hour
 * ahead of UTC */
static void stormy_day(weather_t *w, uint32_t utc)
{
    memset(w, 0, sizeof *w);
    w->at = utc - utc % 3600u;
    w->updated = utc;
    w->utc_min = 60;
    for (int i = 0; i < WX_HOURS; i++) {
        wx_hour_t *h = &w->hour[i];
        const int front = i >= 6 && i <= 10;
        h->t10 = (int16_t)(90 + 30 * (i < 6 ? i : 12 - i) / 6);
        h->kind = front ? WX_RAIN : i < 6 ? WX_CLOUDY : WX_PARTLY;
        h->cloud = (uint8_t)(front ? 100 : 70);
        h->rain10 = (uint16_t)(front ? 20 + 10 * (i - 6) : 0);
        h->hpa10 = (uint16_t)(10080 - (i <= 8 ? 14 * i : 112 - 4 * (i - 8)));
        h->wind_from2 = 120;
        h->wind_kmh = (uint8_t)(front ? 45 : 20);
        h->gust_kmh = (uint8_t)(i == 7 ? 85 : front ? 70 : 32);
        h->uv10 = 0;
        h->aqi = 25;
    }
    w->now_t10 = w->hour[0].t10;
    w->feels10 = (int16_t)(w->now_t10 - 30);
    w->now_kind = WX_CLOUDY;
    w->humidity = 80;
    w->now_hpa10 = 10080;
    w->wind_from = 240;
    w->wind_kmh = 20;
    w->gust_kmh = 32;
    w->aqi = 25;
    w->pm25_10 = 60;
    static const wx_day_t DAYS[WX_DAYS] = { { 80, 30, WX_RAIN, 3 }, { 60, 10, WX_CLOUDY, 4 }, { 50, -10, WX_SNOW, 5 }, { 70, 0, WX_CLEAR, 6 } };
    memcpy(w->day, DAYS, sizeof DAYS);
}

#if UI_DESK
/* the OWLOS desktop: preview <out-dir> desk. the servers' questions and answers as net.c notes them, made up */
static void ask(int s, uint32_t at)
{
    ui.net.src[s].asked = at;
    ui.net.bytes_out += 420u;
}

static void answer(int s, int http, int ms, uint32_t bytes)
{
    ui.net.src[s].http = (int16_t)http;
    ui.net.src[s].ms = (uint16_t)ms;
    ui.net.src[s].at = t_ms;
    ui.net.bytes_in += bytes;
}

/* a tap on the desk boards: an app opens after a frame with its tile pressed */
static void desk_tap(int x, int y)
{
    tap(x, y);
    if (desk_covering(&ui)) render();
}

#if DESK_SQUARE
/* the ships: the made-up fleet (sea.c) through the real reader in pieces, as the board gets Open Waters' answer */
static sea_t sea;
static void sail(void)
{
    static char sj[SEA_DEMO_BYTES];
    static sea_reader_t rd;
    const int n = sea_demo_json(sj, sizeof sj, HOME_LAT, HOME_LON, range_km(&ui.cfg), t_ms);
    sea_read_begin(&rd, &sea, HOME_LAT, HOME_LON, t_ms, 0);
    for (int at = 0; at < n; at += 37) sea_read(&rd, sj + at, n - at < 37 ? n - at : 37);
    if (sea_read_end(&rd) < 0) printf("ships: parse failed\n");
}

/* the air for WIFI SCAN: made-up networks, their beacons and some traffic through the real reader (air.c), a channel
 * after another as the board goes round them */
static air_t air;
typedef struct {
    const char *ssid;
    uint8_t ch, sec, gen;
    int8_t  side;                                    // 1, -1: 40 MHz wide
    int8_t  dbm;
    int16_t devices;                                 // -1: it does not say
    uint8_t load, talk;                              // percent: what it says of its channel, the air its own traffic takes
} made_net_t;
static const made_net_t MADE_AIR[] = {
    { "Blue Heron",       6, AIR_WPA3, 6,  0, -48, 7, 24, 9 }, { "Maple 12",        1, AIR_WPA2, 4,  0, -57, -1, 0, 4 },
    { "Cafe Guest",      11, AIR_OPEN, 4,  0, -63, 12, 46, 16 }, { "STUDIO B",       11, AIR_WPA2, 6,  0, -66, 3, 51, 12 },
    { "Upstairs",         1, AIR_WPA2, 4,  1, -71, 2, 13, 3 },  { "old-printer",     9, AIR_WEP,  3,  0, -74, -1, 0, 1 },
    { "",                 6, AIR_WPA2, 4,  0, -76, 0, 20, 1 },  { "Harbour View",    3, AIR_WPA2, 7,  0, -78, 5, 17, 2 },
    { "Kite",            13, AIR_WPA2, 4, -1, -80, -1, 0, 2 },  { "The Reading Room, fourth floor", 11, AIR_WPA2, 4, 0, -82, 1, 60, 3 },
    { "garage",           4, AIR_WPA,  3,  0, -84, -1, 0, 1 },  { "Bakery",         12, AIR_WPA3, 6,  0, -86, 4, 30, 2 },
    { "Lantern",          6, AIR_WPA2, 4,  0, -87, -1, 0, 0 },  { "Pine Street",     8, AIR_WPA2, 4,  0, -89, 2, 11, 1 },
    { "north gate",       2, AIR_WPA2, 4,  0, -90, -1, 0, 0 },  { "Window Seat",    11, AIR_WPA2, 6,  0, -91, 1, 48, 1 },
};
#define MADE_N ((int)(sizeof MADE_AIR / sizeof MADE_AIR[0]))

static int made_beacon(const made_net_t *m, int i, uint8_t *p)
{
    static const uint8_t WPA1[] = { 221, 6, 0x00, 0x50, 0xF2, 1, 1, 0 }, HE[] = { 255, 1, 35 }, EHT[] = { 255, 1, 108 };
    int n = 36;
    const int l = (int)strlen(m->ssid);
    memset(p, 0, 36);
    p[0] = 0x80;
    memset(p + 4, 0xFF, 6);
    p[10] = p[16] = 0x02;                            // an address of nobody's: the locally given ones
    p[15] = p[21] = (uint8_t)(i + 1);
    p[34] = m->sec ? 0x11 : 0x01;
    p[n++] = 0; p[n++] = (uint8_t)l;
    memcpy(p + n, m->ssid, (size_t)l); n += l;
    p[n++] = 3; p[n++] = 1; p[n++] = m->ch;
    if (m->devices >= 0) { p[n++] = 11; p[n++] = 5; p[n++] = (uint8_t)m->devices; p[n++] = 0; p[n++] = (uint8_t)(m->load * 255 / 100); p[n++] = 0; p[n++] = 0; }
    if (m->gen >= 4) { p[n++] = 45; p[n++] = 0; p[n++] = 61; p[n++] = 2; p[n++] = m->ch; p[n++] = (uint8_t)(m->side > 0 ? 1 : m->side < 0 ? 3 : 0); }
    if (m->sec >= AIR_WPA2) {
        const uint8_t r[] = { 48, 18, 1, 0, 0, 0x0F, 0xAC, 4, 1, 0, 0, 0x0F, 0xAC, 4, 1, 0, 0, 0x0F, 0xAC, (uint8_t)(m->sec == AIR_WPA3 ? 8 : 2) };
        memcpy(p + n, r, sizeof r); n += (int)sizeof r;
    }
    if (m->sec == AIR_WPA) { memcpy(p + n, WPA1, sizeof WPA1); n += (int)sizeof WPA1; }
    if (m->gen >= 6) { memcpy(p + n, HE, sizeof HE); n += (int)sizeof HE; }
    if (m->gen >= 7) { memcpy(p + n, EHT, sizeof EHT); n += (int)sizeof EHT; }
    return n;
}

static uint32_t air_rnd = 7;
static int air_chance(int n) { air_rnd = air_rnd * 1103515245u + 12345u; return (int)((air_rnd >> 16) % (uint32_t)n); }

// rounds of the 13 channels, 200 ms a channel. nearer: the first one comes this many dB closer in each round
static void air_listen(int rounds, float nearer)
{
    static air_visit_t v;
    static float by;
    uint8_t p[400];
    if (!ui.air) { air_begin(&air, t_ms); by = 0; }
    ui.air = &air;
    air.mine[0] = 0x02;
    air.mine[5] = 2;                                 // the board is on Maple 12
    for (int r = 0; r < rounds; r++, by += nearer)
        for (int ch = 1; ch <= AIR_CH; ch++) {
            uint32_t at = t_ms * 1000u;
            air_visit_begin(&v, ch);
            for (int i = 0; i < MADE_N; i++) {
                const made_net_t *m = &MADE_AIR[i];
                const int far = abs(ch - m->ch), dbm = m->dbm + (i ? 0 : (int)by) - 12 * far + air_chance(5) - 2;
                if (far > 2 || dbm < -95 || !air_chance(12)) continue;
                const int n = made_beacon(m, i, p);
                air_frame(&v, p, n, dbm, at += 2500u, air_time(n + 4, 0, 0, 0, 0, 0, 0), 1);
                if (far) continue;
                memset(p, 0, 24);
                p[0] = 0x88; p[1] = 2; p[10] = 0x02; p[15] = (uint8_t)(i + 1);   // its traffic, 1 ms a frame
                for (int k = m->talk * (60 + air_chance(80)) / 100; k > 0; k--) air_frame(&v, p, 1500, dbm, at += 1200u, 1000u, 1);
            }
            v.ms = AIR_LISTEN_MS;
            v.last = ch == AIR_CH;
            t_ms += 200u;
            air_take(&air, &v, t_ms);
            air_tick(&air, t_ms);
            ui_frame(&ui, t_ms);
        }
}
#endif

/* where a tile stands on the golden desk (ui_desk.c layout): its middle */
static void tile_at(int left, int row, int *x, int *y)
{
    const float k = (float)(GFX_W < GFX_H ? GFX_W : GFX_H) / 240.0f, phi = 1.61803399f, bar = roundf(18.0f * k);
    const float ha = GFX_H - bar, cy = bar + ha / 2, eb = ha / 2 - 2 * k, ea = fminf(eb * phi, GFX_W / 2.0f - 2 * k);
    const float m = 4 * k, gap = 6 * k, th = (ha - 2 * m - 2 * gap) / 3, tw = th * phi, dy = (row - 1) * (th + gap), q = dy / eb;
    const float inset = (ea - ea * sqrtf(fmaxf(0.0f, 1.0f - q * q))) * 0.3f;
    *x = (int)(left ? m + inset + tw / 2 : GFX_W - m - inset - tw / 2);
    *y = (int)(cy + dy);
}

#if RADAR_EPAPER
/* the desk printed (ui_desk.c, its end), driven by the keys as on the board: the dial from card to card, a press
 * opens one, MENU and EXIT come back */
static void paper_desk_shots(void)
{
    static weather_t w;
    ui_cmd_t kc;
    memset(&kc, 0, sizeof kc);
    ui.net.demo = 0;
    ui.net.configured = ui.net.wifi = 1;
    ui.net.rssi = -61;
    snprintf(ui.net.server, sizeof ui.net.server, "ADSB.LOL");
    ui.cfg.range = 50;
    ui.net.utc = 1796743200u;                        // 2026-12-08 15:20 UTC: dusk at home
    stormy_day(&w, ui.net.utc);
    ui.wx = &w;
    t_ms = 3u * 3600000u + 12u * 60000u;             // up a while
    for (int s = 0; s < NSRCS; s++) { if (s == NSRC_FI || s == NSRC_OSM) continue; ask(s, t_ms); answer(s, 200, 240, 3000u); }
    sail();
    ui.sea = &sea;
    fly(40);
    ask(NSRC_LOL, t_ms);                             // the planes just now
    answer(NSRC_LOL, 200, 310, 9000u);
    ask(NSRC_METEO, t_ms);
    answer(NSRC_METEO, 429, 180, 200u);              // the forecast's server says wait: its card warns
    shot("p00-desk");
    ui_key_pend(&ui, KEY_DOWN, t_ms, &kc);           // the dial down: MAP
    shot("p01-desk-map");
    ui_key_pend(&ui, KEY_DOWN, t_ms, &kc);           // WIFI SCAN, then the right column: WEATHER
    ui_key_pend(&ui, KEY_DOWN, t_ms, &kc);
    shot("p02-desk-weather");
    ui_key_wait(&ui, KEY_OK);                        // pressed: its third black first
    shot("p03-desk-pressed");
    ui_key(&ui, KEY_OK, &kc);
    fly(2);
    shot("p04-weather");
    ui_key_wait(&ui, KEY_MENU);
    ui_key(&ui, KEY_MENU, &kc);                      // MENU: the desk again
    fly(2);
    shot("p05-desk-back");
    ui_key_pend(&ui, KEY_UP, t_ms, &kc);             // up thrice, round to RADAR, and open it
    ui_key_pend(&ui, KEY_UP, t_ms, &kc);
    ui_key_pend(&ui, KEY_UP, t_ms, &kc);
    ui_key(&ui, KEY_OK, &kc);
    fly(2);
    shot("p06-radar");
    ui_key(&ui, KEY_OK, &kc);                        // the nearest plane, then EXIT lets it go, EXIT again: the desk
    shot("p07-radar-picked");
    ui_key(&ui, KEY_BACK, &kc);
    ui_key(&ui, KEY_BACK, &kc);
    fly(2);
    shot("p08-desk-from-radar");
    ui.net.wifi = 0;                                 // the WiFi gone: the owl's eyes half shut, the cards say so
    fly(2);
    shot("p09-desk-no-wifi");
    ui.net.wifi = 1;
    ui.cfg.lat = FIRST_LAT;                          // still the first home: SET YOUR HOME under the owl
    ui.cfg.lon = FIRST_LON;
    fly(2);
    shot("p09b-desk-set-your-home");
    ui.cfg.lat = HOME_LAT;
    ui.cfg.lon = HOME_LON;
    ui.net.utc = 1796743200u - 9u * 3600u;           // the morning: the sun up on the owl's compass
    fly(2);
    shot("p10-desk-morning");
    ui.net.utc = 1796743200u + 3u * 3600u;           // the evening, dark: SKY
    ui.desk.focus = 1;                               /* SKY */
    ui_key(&ui, KEY_OK, &kc);
    fly(2);
    shot("p20-sky");
    ui_key(&ui, KEY_DOWN, &kc);                      // the dial: SUN, then MOON
    fly(1);
    shot("p21-sky-sun");
    ui_key(&ui, KEY_DOWN, &kc);
    fly(1);
    shot("p22-sky-moon");
    ui_key(&ui, KEY_DOWN, &kc);                      // round to NOW, a press picks the highest, the dial the next
    ui_key(&ui, KEY_OK, &kc);
    ui_key(&ui, KEY_DOWN, &kc);
    fly(1);
    shot("p23-sky-picked");
    ui_key(&ui, KEY_BACK, &kc);                      // EXIT lets it go, again: the desk
    ui_key(&ui, KEY_BACK, &kc);
    ui.desk.focus = 3;                               /* SHIPS */
    ui_key(&ui, KEY_OK, &kc);
    sail();
    fly(2);
    ui.toast_until = 0;
    shot("p30-ships");
    ui_key(&ui, KEY_OK, &kc);                        // the nearest ship, then the next
    ui_key(&ui, KEY_OK, &kc);
    fly(1);
    shot("p31-ships-picked");
    ui_key(&ui, KEY_BACK, &kc);
    ui_key(&ui, KEY_BACK, &kc);
    ui.desk.focus = 4;                               /* WIFI SCAN */
    ui_key(&ui, KEY_OK, &kc);
    air_listen(6, 0);
    fly(1);
    shot("p40-wifi");
    ui_key(&ui, KEY_DOWN, &kc);
    fly(1);
    shot("p41-wifi-waves");
    ui_key(&ui, KEY_DOWN, &kc);
    fly(1);
    shot("p42-wifi-list");
    ui_key(&ui, KEY_OK, &kc);                        // the loudest picked: its card
    fly(1);
    shot("p43-wifi-card");
    ui_key(&ui, KEY_BACK, &kc);
    ui_key(&ui, KEY_BACK, &kc);
    ui.air = NULL;
}
#endif

#if RADAR_ROUND
/* the round glass's desk: a chronograph's face, its four dials, and the way home in the row a tap brings */
static void desk_shots(void)
{
    static weather_t w;
    const float k = (float)GFX_W / 240.0f, rr = 79 * k;
    const int cx = GFX_W / 2, cy = GFX_H / 2;
    t_ms = 300u;
    render();
    ui.desk.shown = 0;
    ui.net.demo = 0;
    ui.net.configured = ui.net.wifi = 1;
    ui.net.rssi = -61;
    snprintf(ui.net.server, sizeof ui.net.server, "ADSB.LOL");
    ui.cfg.range = 50;
    ui.net.utc = 1796743200u;                        // 2026-12-08 15:20 UTC: dusk at home
    stormy_day(&w, ui.net.utc);
    ui.wx = &w;
    for (int s = 0; s < NSRCS; s++) { if (s == NSRC_FI || s == NSRC_OSM || s == NSRC_SEA) continue; ask(s, t_ms); answer(s, 200, 240, 3000u); }
    t_ms = 3u * 3600000u + 12u * 60000u;             // up a while
    fly(40);
    render();                                        // the desk comes up: its first sweep starts 300 ms on
    t_ms += 1200u;
    shot("r00-first-sweep");
    t_ms += 3000u;
    fly(5);
    t_ms += 300u;
    render();
    ask(NSRC_METEO, t_ms);
    ask(NSRC_LOL, t_ms);
    render();
    t_ms += 350u;
    shot("r01-asking");
    answer(NSRC_LOL, 200, 310, 9000u);
    answer(NSRC_METEO, 429, 180, 200u);
    render();
    t_ms += 700u;
    shot("r02-answers");
    t_ms += 2000u;
    shot("r03-desk");
    ui.cfg.lat = FIRST_LAT;                          // still the first home: SET HOME at half past ten
    ui.cfg.lon = FIRST_LON;
    t_ms += 1000u;
    shot("r03b-set-home");
    ui.cfg.lat = HOME_LAT;
    ui.cfg.lon = HOME_LON;
    desk_tap(cx, cy);                                // the owl: its card, the colours on it
    shot("r04-card-board");
    desk_tap(cx, 8);                                 // off the card: away
    desk_tap((int)(cx + rr * 0.7071f), (int)(cy + rr * 0.7071f));   // the gold: its ring between WEATHER and MAP
    shot("r05-gold-card");
    desk_tap(cx, 8);
    tap((int)(cx - rr), cy);                         // RADAR: its dial pressed, a frame, as a button
    shot("r06-radar-pressed");
    t_ms += 800u;
    fly(5);
    shot("r07-radar");
    desk_tap(cx + 60, cy + 70);                      // nothing there: the row, the house first
    shot("r08-radar-row");
    desk_tap(menu_x(0) + MENU_W / 2, MENU_Y + MENU_H / 2);   // the house: home
    t_ms += 800u;
    shot("r09-home");
    desk_tap((int)(cx + rr), cy);                    // WEATHER
    t_ms += 800u;
    shot("r10-weather");
    desk_tap(cx, cy);                                // its next page, and the row
    shot("r11-weather-row");
    desk_tap(menu_x(0) + MENU_W / 2, MENU_Y + MENU_H / 2);
    t_ms += 800u;
    desk_tap(cx, (int)(cy + rr));                    // MAP
    t_ms += 2000u;
    shot("r12-map");
    desk_tap(cx + 60, cy - 70);
    shot("r13-map-row");
    desk_tap(menu_x(0) + MENU_W / 2, MENU_Y + MENU_H / 2);
    t_ms += 800u;
    {   // SKY at twelve: the dome the whole glass, the row a tap on nothing brings, its pages' cards, a star, the next
        const int row = MENU_Y + MENU_H / 2, card = CARD_Y + CARD_H / 2;
        desk_tap(cx, (int)(cy - rr));
        t_ms += 800u;
        shot("r20-sky");
        desk_tap(cx + 100, cy - 10);                 // the compass's ring: the row, the house first
        shot("r21-sky-row");
        desk_tap(menu_x(1) + MENU_W / 2, row);       // NOW
        t_ms += 200u;
        shot("r22-sky-now");
        desk_tap(cx, card);                          // the card: the next page, SUN
        t_ms += 400u;
        shot("r23-sky-sun");
        desk_tap(cx, card);                          // and MOON
        t_ms += 400u;
        shot("r24-sky-moon");
        desk_tap(cx + 100, cy - 10);                 // the ring again: the card away
        desk_tap(cx - 13, cy - 9);                   // a star near the zenith: its card, its figure lit
        t_ms += 200u;
        shot("r25-sky-star");
        desk_tap(cx, card);                          // NEXT: the highest up
        t_ms += 400u;
        shot("r26-sky-next");
        desk_tap(cx + 100, cy - 10);                 // let go
        ui.net.utc = 1796839200u;                    // 2026-12-09 18:00 UTC: night, the moon new
        t_ms += 200u;
        shot("r27-sky-night");
        ui.net.utc = 1798059600u;                    // 2026-12-23 21:00 UTC: the moon full
        t_ms += 200u;
        shot("r28-sky-full-moon");
        ui.net.utc = 1796725800u;                    // 2026-12-08 10:30 UTC: day
        t_ms += 200u;
        shot("r29-sky-day");
        drag(cx, cy - 80, cx + 80, cy);              // a finger a quarter round, clockwise: east to the top
        t_ms += 300u;
        printf("  the dome turned by a finger: up %d\n", ui.dome_up);
        shot("r30-sky-turned");
        ui.dome_up = 0;
        ui.net.utc = 1796743200u;
        desk_tap(cx + 100, cy - 10);                 // the row, and the house: home
        desk_tap(menu_x(0) + MENU_W / 2, row);
        t_ms += 800u;
        shot("r31-home-from-sky");
    }
    desk_tap((int)(cx + 66.5f * k), (int)(cy - 65 * k));   // the gear at half past one: SET, and its BACK comes back to the desk
    shot("r14-set");
    ui.net.utc = 1796839200u;                        // 2026-12-09 18:00 UTC: night, the moon new
    ui.view = VIEW_DESK;
    t_ms += 2000u;
    shot("r15-night");
    ui.net.wifi = 0;                                 // the WiFi gone
    t_ms += 2000u;
    shot("r16-no-wifi");
    ui.net.wifi = 1;
}
#elif DESK_SQUARE
#if RADAR_BIG
/* the big face's desk (ui_bigdesk.c): the switch's four lights, then the other themes at night */
/* the big face's pages are laid out in the glass's pixels, the mock's sizes: u(n) is n at 480 rows. a tap where the
 * glass has a thing, turned back to the layout's pixels the touch gives */
static int gu(float n) { return (int)lroundf(n * (float)GFX_PH / 480.0f); }
static void gtap(int gx, int gy)
{
    const float o = (GFX_SCALE_F - 1.0f) * 0.5f;
    tap((int)lroundf(((float)gx - o) / GFX_SCALE_F), (int)lroundf(((float)gy - o) / GFX_SCALE_F));
}

static void big_desk_shots(void)
{
    static weather_t w;
    t_ms = 300u;
    render();
    ui.net.demo = 0;
    ui.net.configured = ui.net.wifi = 1;
    ui.net.rssi = -61;
    snprintf(ui.net.server, sizeof ui.net.server, "ADSB.LOL");
    ui.cfg.range = 50;
    ui.net.utc = 1796743200u;                        // 2026-12-08 15:20 UTC: dusk at home
    stormy_day(&w, ui.net.utc);
    ui.wx = &w;
    ui.net.bytes_in = 18400000u;
    ui.net.bytes_out = 1930000u;
    for (int s = 0; s < NSRCS; s++) { if (s == NSRC_FI || s == NSRC_OSM) continue; ask(s, t_ms); answer(s, 200, 240, 3000u); }
    t_ms = 3u * 3600000u + 12u * 60000u;             // up a while
    sail();
    ui.sea = &sea;
    fly(40);
    render();
    t_ms += 1800u;
    ui.toast_until = 0;                              // the forecast's warning said its word over the owl
    static const char *const NAME[BIGLS] = { "b00-desk-auto", "b01-desk-day", "b02-desk-evening", "b03-desk-night" };
    for (int k = 0; k < BIGLS; k++) {
        ui.big.look = (uint8_t)k;
        t_ms += 200u;
        shot(NAME[k]);
    }
    for (int t = 1; t < UI_THEMES; t++) {
        char n[32];
        ui.cfg.theme = (uint8_t)t;
        ui_set_theme(&ui, t);
        snprintf(n, sizeof n, "b1%d-desk-theme", t);
        shot(n);
    }
    ui.cfg.theme = 0;
    ui_set_theme(&ui, 0);
    ui.big.look = BIGL_AUTO;
    ask(NSRC_LOL, t_ms);                              // a question out
    render();
    t_ms += 350u;
    shot("b20-desk-asking");
    // the radar (ui_bigradar.c): its scope and its column, a plane picked, another theme, the map turned
    ui.view = VIEW_MAIN;
    ui.cfg.look = LOOK_RADAR;
    ui.sea_on = 0;
    ui.sel = 0;
    t_ms += 3000u;
    shot("b30-radar");
    // its taps as a finger makes them: a strip, a plane on the scope, the side view, nothing; the rim turned, a drag zooms
    tap(430, 145);
    printf("big radar: strip 0 tapped, %06x picked (the strip's %06x)\n", (unsigned)ui.sel, (unsigned)ui.bigr.keep[0]);
    t_ms += 400u;
    if (ui.bigr.n > 2) {
        const uint32_t want = ui.bigr.s[2].icao;
        tap((int)lroundf(ui.bigr.s[2].x / GFX_SCALE_F), (int)lroundf(ui.bigr.s[2].y / GFX_SCALE_F));
        printf("big radar: a plane on the scope tapped, %06x picked (%06x there)\n", (unsigned)ui.sel, (unsigned)want);
    }
    for (int i = 0; i < sky.n; i++) {                  // a climbing airliner: its instruments have the most to show
        if (!strcmp(sky.p[i].flight, "OWL205")) ui.sel = sky.p[i].icao;
    }
    for (int k = 0; k < 40; k++) {                     // its instruments settled on it, as a second or four on the board
        t_ms += 100u;
        ui.snap = sky;
        ui_frame(&ui, t_ms);
    }
    shot("b31-radar-picked");
    {
        const float rng = ui.cfg.range;
        const int up = ui.cfg.up;
        drag(160, 100, 160, 50);
        printf("big radar: a drag inside, range %.1f to %.1f\n", (double)rng, (double)ui.cfg.range);
        t_ms += 400u;
        drag(305, 160, 290, 100);
        printf("big radar: a drag on the rim, up %d to %d\n", up, ui.cfg.up);
        ui.cfg.range = rng;
        ui.cfg.up = (int16_t)up;
        t_ms += 400u;
    }
    ui.cfg.theme = 1;
    ui_set_theme(&ui, 1);
    shot("b32-radar-theme");
    ui.cfg.theme = 0;
    ui_set_theme(&ui, 0);
    ui.cfg.up = 60;
    shot("b33-radar-turned");
    shot("b34-radar-kept");                          // the same again: the instruments' still panel now the one kept (ui_bigsix.c)
    ui.cfg.up = 0;
    ui.sel = 0;
    // SET's SWEEP on the big face: MEDIUM, then CLASSIC, the planes the beam passed long ago gone till it comes again
    ui.opt.sweep = SWEEP_MEDIUM;
    shot("b35-radar-medium");
    ui.opt.sweep = SWEEP_CLASSIC;
    shot("b36-radar-classic");
    ui.opt.sweep = SWEEP_FULL;
    // SHIPS (ui_bigsea.c): the radar's scope with the made-up fleet on it, the map in the desk's light; a strip's ship
    // picked, NEXT, by day, at dusk, X; a ship on the scope tapped; the gear, and SET's BACK
    ui.sea_on = 1;
    ui.sea_sel = 0;
    sail();
    ui.toast_until = 0;
    ui.big.look = BIGL_NIGHT;
    t_ms += 1000u;
    shot("b37-ships-night");
    tap(430, 144);                                   // the first strip: its ship's card
    printf("big ships: strip 0 tapped, %09u picked (kept first %09u)\n", (unsigned)ui.sea_sel, (unsigned)ui.bigs.keep[0]);
    t_ms += 400u;
    shot("b38-ships-card");
    tap(479, 39);                                    // NEXT
    printf("big ships: NEXT, %09u picked\n", (unsigned)ui.sea_sel);
    ui.big.look = BIGL_DAY;
    t_ms += 400u;
    shot("b39-ships-day");
    ui.big.look = BIGL_EVENING;
    t_ms += 400u;
    shot("b39e-ships-evening");
    tap(512, 39);                                    // X: the overview again
    printf("big ships: X, %09u picked\n", (unsigned)ui.sea_sel);
    for (int q = 0; q < ui.sea_n; q++) {               // a ship on the scope, where the glass has it
        const vessel_t *v = &sea.v[ui.sea_order[q]];
        if (v->kind == SEAK_ATON) continue;
        float ex, ny;
        vessel_now(&sea, v, ui.now, &ex, &ny);
        const float k = (float)BIGR_R / range_km(&ui.cfg), C = (float)(GFX_PH / 2);
        tap((int)lroundf((C + ex * k) / GFX_SCALE_F), (int)lroundf((C - ny * k) / GFX_SCALE_F));
        printf("big ships: a ship on the scope tapped, %09u picked (%09u there)\n", (unsigned)ui.sea_sel, (unsigned)v->mmsi);
        break;
    }
    ui.big.look = BIGL_NIGHT;
    t_ms += 400u;
    shot("b37b-ships-picked-on-scope");
    tap(514, 306);                                   // the gear: SET's DATA, SHIPS AT in sight
    printf("big ships: the gear tapped, view %d tab %d scroll %d\n", ui.view, ui.setup_tab, ui.setup_scroll);
    ui.view = VIEW_MAIN;                             // as SET's BACK leaves it
    ui_frame(&ui, t_ms);
    printf("big ships: SET's BACK, view %d, ships %d\n", ui.view, ui.sea_on);
    ui.sea_on = 0;
    ui.sea_sel = 0;
    ui.big.look = BIGL_AUTO;
#if DESK_SQUARE
    {   // WIFI SCAN (ui_air.c, the big face's at its end): the first round, BUSY, WAVES, a channel asked, a wave picked, its
        // card, FIND warmer, LIST scrolled and a row picked, NEXT, another theme; the gear and SET's BACK, home
        const int cx = GFX_PH + gu(16), cw = GFX_PW - cx - gu(8), bx = GFX_PW - gu(52), kw = (bx - gu(6) - cx - 2 * gu(4)) / 3;
        const int ky = GFX_PH - gu(38) + gu(17), cy = gu(48), ch = GFX_PH - gu(46) - gu(48);
        const float rgx = (float)GFX_PH / 2.0f, rgp = (float)(GFX_PH - gu(12)) / 15.8f;
#define KEY(i) gtap(cx + (i) * (kw + gu(4)) + kw / 2, ky)
        ui.view = VIEW_AIR;
        ui.air_page = AIRP_BUSY;
        ui.air_sel = 0;
        ui.air_find = ui.air_ch = 0;
        ui.air_scroll = 0;
        ui.toast_until = 0;
        air_listen(1, 0);
        shot("b50-wifi-first-round");
        air_listen(20, 0);
        shot("b51-wifi-busy");
        KEY(1);                                      // WAVES
        air_listen(2, 0);
        printf("big wifi: WAVES key, page %d\n", ui.air_page);
        shot("b52-wifi-waves");
        gtap((int)lroundf(rgx + 4.0f * rgp), GFX_PH - gu(50) + gu(17));   // channel 11's number
        air_listen(1, 0);
        printf("big wifi: the channel under the finger: %d\n", ui.air_ch);
        shot("b53-wifi-channel");
        gtap((int)lroundf(rgx + 4.0f * rgp), GFX_PH - gu(50) + gu(17));   // again: let go
        gtap(GFX_PH * 465 / 1000, GFX_PH * 235 / 1000);   // the loudest one's wave
        air_listen(1, 0);
        printf("big wifi: the wave under the finger: %s\n", air_find(&air, ui.air_sel) ? air_find(&air, ui.air_sel)->ssid : "none");
        if (!ui.air_sel) {                           // the column's first row, the loudest
            gtap(cx + cw / 2, gu(122) + gu(36) + gu(14));
            printf("big wifi: the column's first row: %s\n", air_find(&air, ui.air_sel) ? air_find(&air, ui.air_sel)->ssid : "none");
        }
        shot("b54-wifi-card");
        gtap(cx + gu(10) + (cw - gu(20)) / 2, cy + ch - gu(44) + gu(17));   // FIND
        printf("big wifi: FIND, finding %d\n", ui.air_find);
        air_listen(9, -3.4f);
        air_listen(9, 3.6f);
        shot("b55-wifi-find-warmer");
        air_listen(6, -2.5f);
        shot("b56-wifi-find-colder");
        gtap(GFX_PH / 2, GFX_PH / 2);                // the picture: FIND stops
        printf("big wifi: the square tapped, finding %d\n", ui.air_find);
        gtap(cx + cw - gu(40) + gu(16), cy + gu(19));   // X
        printf("big wifi: X, picked %u\n", (unsigned)ui.air_sel);
        KEY(2);                                      // LIST
        air_listen(1, 0);
        shot("b57-wifi-list");
        drag(GFX_H / 2, GFX_H - 40, GFX_H / 2, 40);
        for (int f = 0; f < 60; f++) {               // till it stops coasting: a finger on a coasting list only stops it
            t_ms += 33u;
            ui_frame(&ui, t_ms);
        }
        printf("big wifi: LIST dragged, scroll %d of %d\n", ui.air_scroll, air_list_max(&ui));
        shot("b58-wifi-list-down");
        gtap(GFX_PH / 2, GFX_PH / 2);                // a row
        printf("big wifi: a row tapped: %s (hit %d, toast %s)\n", air_find(&air, ui.air_sel) ? air_find(&air, ui.air_sel)->ssid : "none", ui.t_hit, ui.toast);
        air_listen(1, 0);
        shot("b59-wifi-list-picked");
        gtap(cx + cw - gu(40) - gu(62) + gu(28), cy + gu(19));   // NEXT
        printf("big wifi: NEXT: %s\n", air_find(&air, ui.air_sel) ? air_find(&air, ui.air_sel)->ssid : "none");
        gtap(cx + cw - gu(40) + gu(16), cy + gu(19));   // X
        KEY(0);                                      // BUSY, in AMBER: its busiest a purple
        ui_set_theme(&ui, 2);
        ui.cfg.theme = 2;
        air_listen(1, 0);
        shot("b5a-wifi-busy-amber");
        ui_set_theme(&ui, 0);
        ui.cfg.theme = 0;
        gtap(bx + gu(23), ky);                       // the gear: SET's DATA, WIFI in sight
        printf("big wifi: the gear tapped, view %d tab %d scroll %d ret %d\n", ui.view, ui.setup_tab, ui.setup_scroll, ui.desk.ret);
        ui.view = VIEW_MAIN;                         // as SET's BACK leaves it
        ui_frame(&ui, t_ms);
        printf("big wifi: SET's BACK, view %d (WIFI SCAN %d)\n", ui.view, VIEW_AIR);
        gtap(bx + gu(23), gu(4) + gu(19));           // home
        printf("big wifi: home, view %d (desk %d)\n", ui.view, VIEW_DESK);
        ui.air = NULL;
        ui.view = VIEW_MAIN;
        ui_frame(&ui, t_ms);
#undef KEY
    }
#endif
    // the weather (ui_weather.c, its column the big face's own): its dial, the graphs behind it, another theme
    ui.cfg.look = LOOK_WEATHER;
    ui.toast_until = 0;
    t_ms += 1000u;
    shot("b40-weather");
    tap(100, 160);                                   // a tap on the dial: the graphs
    printf("big weather: the dial tapped, page %d\n", ui.wx_page);
    ui.toast_until = 0;
    t_ms += 2000u;
    shot("b41-weather-graphs");
    tap(100, 160);
    printf("big weather: the graphs tapped, page %d\n", ui.wx_page);
    ui.toast_until = 0;
    ui.cfg.theme = 2;
    ui_set_theme(&ui, 2);
    t_ms += 1000u;
    shot("b43-weather-theme");
    ui.cfg.theme = 0;
    ui_set_theme(&ui, 0);
    // SKY (ui_dome.c), its column the big face's own: UP NOW, its first row's card, NEXT, a star's, the night, turned
    ui.cfg.look = LOOK_RADAR;
    ui.view = VIEW_SKY;
    ui.toast_until = 0;
    t_ms += 1000u;
    shot("b44-sky");
    tap(400, 78);                                    // UP NOW's first row: its card
    printf("big sky: the first row tapped, picked %d\n", ui.dome_sel);
    t_ms += 400u;
    shot("b45-sky-card");
    for (int k = 0; k < 5; k++) tap(472, 63);         // NEXT, round to a star
    printf("big sky: NEXT five times, picked %d\n", ui.dome_sel);
    t_ms += 400u;
    shot("b46-sky-next");
    tap(509, 63);                                    // X: the list again
    printf("big sky: X, picked %d\n", ui.dome_sel);
    ui.net.utc = 1796839200u;                        // 2026-12-09 18:00 UTC: night, the moon new
    t_ms += 400u;
    shot("b47-sky-night");
    ui.net.utc = 1798059600u;                        // 2026-12-23 21:00 UTC: the moon full
    ui.dome_up = 90;
    t_ms += 400u;
    shot("b48-sky-turned");
    ui.dome_up = 0;
    ui.net.utc = 1796743200u;
    tap(514, 306);                                   // the gear: SET at the screen's tab
    printf("big sky: the gear tapped, view %d\n", ui.view);
    ui.view = VIEW_MAIN;                             // as SET's BACK leaves it: SKY again
    ui_frame(&ui, t_ms);
    printf("big sky: SET's BACK, view %d (SKY %d)\n", ui.view, VIEW_SKY);
    ui.view = VIEW_MAIN;
    ui.desk.ret = 0;

    {   // SET (ui_pages.c, the big face's at its end): each tab as the desk's gear leaves it, a row picked, its key, a word
        // under the window; the list dragged and a row picked further down; from SHIPS' gear with BACK; home
        const int top = gu(44), foot = GFX_PH - gu(8), gap = gu(6), th = (foot - top - gap * 5) / 6;
        const int lx = gu(8) + gu(156) + gu(8), pvx = GFX_PW - gu(8) - gu(236), lw = pvx - gu(8) - lx, rh = gu(56), rg = gu(5);
        const int pr = (gu(236) - gu(20)) / 2 - gu(6), under = top + gu(36) + 2 * pr + gu(56) + gu(16) + gu(14);
#define TAB(k) gtap(gu(8) + gu(78), top + (k) * (th + gap) + th / 2)
#define ROW(k) gtap(lx + gu(60), top + (k) * (rh + rg) + gu(44) - (int)lroundf((float)ui.setup_scroll * GFX_SCALE_F))
#define CHIP0() gtap(pvx + gu(20), under)
        static weather_t sw;
        const weather_t *wx0 = ui.wx;
        stormy_day(&sw, ui.net.utc);
        ui.wx = &sw;
        const int colours = RADAR_HAS_DIM ? (RADAR_BL_GPIO6 ? 4 : 3) : 1;   // SCREEN's rows: BACKLIGHT, NIGHT, DIMMING where there are
        ui.view = VIEW_SETUP;
        ui.desk.ret = 2;                             // as the desk's gear opens it: no BACK, home is the way
        ui.setup_tab = 0;
        ui.setup_pick = 0;
        ui.setup_scroll = 0;
        ui.toast_until = 0;
        shot("b60-set-screen");
        ROW(colours);
        printf("big set: COLOURS tapped, pick %d\n", ui.setup_pick);
        shot("b61-set-colours");
        TAB(1);
        printf("big set: RADAR tab, tab %d pick %d\n", ui.setup_tab, ui.setup_pick);
        shot("b62-set-radar");
        {
            const float r0 = ui.cfg.range;
            gtap(lx + lw - gu(10) - gu(8) - gu(14), top + gu(5) + gu(12));   // RANGE's +
            printf("big set: RANGE's + tapped, range %.0f -> %.0f\n", (double)r0, (double)ui.cfg.range);
            ui.cfg.range = r0;
        }
        drag(GFX_W / 2, GFX_H - 30, GFX_W / 2, 60);
        for (int f = 0; f < 60; f++) {               // till it stops coasting
            t_ms += 33u;
            ui_frame(&ui, t_ms);
        }
        printf("big set: RADAR dragged, scroll %d of %d\n", ui.setup_scroll, bigset_max(&ui));
        ROW(7);                                      // SWEEP
        printf("big set: a row further down tapped, pick %d\n", ui.setup_pick);
        {
            const int s0 = ui.opt.sweep;
            CHIP0();                                 // its first word: OFF
            printf("big set: the window's first word, sweep %d -> %d\n", s0, ui.opt.sweep);
            shot("b63-set-sweep-off");
            ui.opt.sweep = (uint8_t)s0;
        }
        TAB(2);
        shot("b64-set-planes");
        TAB(3);
        shot("b65-set-units");
        ROW(2);
        {
            const int t0 = ui.units.temp;
            gtap(pvx + gu(10) + gu(85), under);    // the second word
            printf("big set: TEMPERATURE's first word, unit %d -> %d\n", t0, ui.units.temp);
        }
        shot("b66-set-temperature");
        TAB(4);
        shot("b67-set-alarm");
        TAB(5);
        shot("b68-set-data");
        ROW(3);
        shot("b69-set-source");
        ROW(6);
        shot("b6a-set-about");
        ui_set_theme(&ui, 2);
        ui.cfg.theme = 2;
        TAB(1);
        shot("b6b-set-radar-amber");
        ui_set_theme(&ui, 0);
        ui.cfg.theme = 0;
        setup_open_ships(&ui);                       // SHIPS' gear: SHIPS AT in the middle, BACK
        ui.desk.ret = 0;
        printf("big set: from SHIPS, tab %d pick %d scroll %d\n", ui.setup_tab, ui.setup_pick, ui.setup_scroll);
        shot("b6c-set-from-ships");
        gtap(GFX_PW - gu(52) - gu(8) - gu(20), gu(23));   // BACK
        printf("big set: BACK, view %d (main %d)\n", ui.view, VIEW_MAIN);
        ui.view = VIEW_SETUP;
        gtap(GFX_PW - gu(52) + gu(23), gu(23));      // home
        printf("big set: home, view %d (desk %d)\n", ui.view, VIEW_DESK);
        ui.units.temp = 0;
        ui.wx = wx0;
        ui.view = VIEW_MAIN;
        ui.desk.ret = 0;
#undef TAB
#undef ROW
#undef CHIP0
    }
}
#endif
static void desk_shots(void)
{
#if RADAR_BIG
    big_desk_shots();
    return;
#endif
    static weather_t w;
    const float k = (float)(GFX_W < GFX_H ? GFX_W : GFX_H) / 240.0f;
    const float hx = GFX_W / 2.0f, hy = roundf(18.0f * k) + (GFX_H - roundf(18.0f * k)) / 2.0f;
    int rx, ry, wx, wy, mx, my, sx, sy;
    tile_at(1, 0, &rx, &ry);                         // RADAR
    tile_at(0, 0, &wx, &wy);                         // WEATHER
    tile_at(1, 1, &mx, &my);                         // MAP
    tile_at(0, 2, &sx, &sy);                         // SHIPS
    t_ms = 300u;
    render();
    t_ms = 3500u;                                    // just switched on, nothing asked yet: BOOT picks another screen
    shot("d00a-which-screen");
    ui.desk.shown = 0;
    ui.net.demo = 0;
    ui.net.configured = ui.net.wifi = 1;
    ui.net.rssi = -61;
    snprintf(ui.net.server, sizeof ui.net.server, "ADSB.LOL");
    ui.cfg.range = 50;
    ui.net.utc = 1796743200u;                        // 2026-12-08 15:20 UTC: dusk at home
    stormy_day(&w, ui.net.utc);
    ui.wx = &w;
    ui.net.bytes_in = 18400000u;
    ui.net.bytes_out = 1930000u;
    for (int s = 0; s < NSRCS; s++) { if (s == NSRC_FI || s == NSRC_OSM) continue; ask(s, t_ms); answer(s, 200, 240, 3000u); }
    t_ms = 3u * 3600000u + 12u * 60000u;             // up a while
    sail();                                          // the ships too, asked now: the SHIPS tile says how many, and an
    ui.sea = &sea;                                   // older table is not drawn under the planes
    fly(40);                                         // planes and their tracks
    render();                                        // the desk comes up: its first sweep starts 300 ms on
    t_ms += 1800u;
    shot("d00-first-sweep");
    t_ms += 3000u;
    fly(5);
    t_ms += 300u;
    render();
    ask(NSRC_METEO, t_ms);                           // the board asks the forecast: a dash runs out
    ask(NSRC_LOL, t_ms);
    render();
    t_ms += 350u;
    shot("d01-asking");
    answer(NSRC_LOL, 200, 310, 9000u);
    answer(NSRC_METEO, 429, 180, 200u);
    render();
    t_ms += 700u;
    shot("d02-answers");
    t_ms += 2000u;
    shot("d03-desk");
    desk_tap((int)hx, (int)hy);
    shot("d04-card-board");
    {   // its colours, five lamps under its six rows (ui_desk.c card_box): a tap on the second, PHOSPHOR
        const float bar = roundf(18.0f * k), lh = FONT_LINE_H(&FONT_MEDIUM) + 3 * k, head = FONT_LINE_H(&FONT_MEDIUM) + 11 * k;
        const float w = fminf(GFX_W - 16 * k, 280 * k), h = head + lh * 6 + 6 * k + 26 * k + 9 * k, y = bar + (GFX_H - bar - h) / 2;
        desk_tap((int)((GFX_W - w) / 2 + w * 1.5f / 5), (int)(y + head + lh * 6 + 6 * k + 13 * k));
        shot("d05-card-colours");
        ui.cfg.theme = 0;
        ui_set_theme(&ui, 0);
    }
    desk_tap(10, GFX_H / 2);                         // off the card: away
    desk_tap((int)hx, (int)(hy - (GFX_H - roundf(18.0f * k)) / 2.0f + 4 * k));   // the gold at the top of the ellipse: what it is
    shot("d06-gold-card");
    desk_tap(10, GFX_H / 2);
    tap(rx, ry);                                     // RADAR: its tile pressed, a frame, as a button
    shot("d07-radar-pressed");
    t_ms += 800u;
    fly(5);
    shot("d08-radar-with-home");
    desk_tap(GFX_W - 20, GFX_H / 2 + 40);            // the edge's band, well off the drawer's dots: out
    t_ms += 200u;
    shot("d08b-radar-drawer-out");
    ui.opt.frames = 1;                               // SET's FRAMES PLAIN: the buttons and corners thin, as up to 0.17
    shot("d08f-radar-frames-plain");
    ui.opt.frames = 0;
    {   // a power cut and back: it starts where it was, the radar with its panel out (issue #21)
        const int at = ui_start_now(&ui);
        ui_cmd_t c;
        memset(&c, 0, sizeof c);
        desk_home(&ui);                              // the board comes up on the desk, then the loop gives it this
        ui_start_at(&ui, &c, at);
        printf("it starts on %s%s: view %s, the panel %s\n", ui_app_word((at & ~START_PANEL) - 1), at & START_PANEL ? " with its panel" : "",
               ui.view == VIEW_MAIN ? "MAIN" : "other", panel_shown(&ui) ? "out" : "in");
        shot("d08g-radar-started-where-left");
    }
    desk_tap(TX + 20, 30);                           // a tap on the panel: its close beside the way home
    t_ms += 200u;
    shot("d08c-radar-close");
    printf("the panel's close: %s\n", close_shown(&ui) ? "shown" : "not shown");
    desk_tap(CLOSE_X + DESK_HOME_W / 2, DESK_HOME_Y + CLOSE_H / 2);   // the close: in again
    t_ms += 200u;
    printf("after the close: %s\n", panel_shown(&ui) ? "the panel still out" : "the panel in");
    shot("d08d-radar-drawer-in");
    t_ms += 5000u;                                   // its close gone by itself, the panel out again a while
    desk_tap(GFX_W - 20, GFX_H / 2 + 40);
    desk_tap(TX + 20, 30);
    t_ms += 5000u;
    shot("d08e-radar-close-gone");
    printf("the close a while after: %s\n", close_shown(&ui) ? "still shown" : "gone");
    desk_tap(CLOSE_X + DESK_HOME_W / 2, DESK_HOME_Y + CLOSE_H / 2);   // where it was: the radar's scope under it, nothing
    printf("a tap where it was: %s\n", panel_shown(&ui) ? "the panel stays" : "the panel went");
    desk_tap(TX + 20, 30);
    desk_tap(CLOSE_X + DESK_HOME_W / 2, DESK_HOME_Y + CLOSE_H / 2);
    desk_tap(GFX_W - 30, 34);                        // the corner, off the way home's button: home
    t_ms += 200u;
    shot("d09-home");
    t_ms += 600u;
    desk_tap(wx, wy);                                // WEATHER
    t_ms += 800u;
    shot("d10-weather-with-home");
    desk_tap(GFX_W - 4, GFX_H / 2);
    t_ms += 200u;
    shot("d10b-weather-drawer-out");
    desk_tap(GFX_W - 10, 10);
    t_ms += 800u;
    desk_tap(mx, my);                                // MAP
    t_ms += 800u;
    shot("d11-map-with-home");
    desk_tap(GFX_W - 4, GFX_H / 2);
    t_ms += 200u;
    shot("d11b-map-drawer-out");
    desk_tap(view_right(&ui) - 4 - DESK_HOME_W / 2, DESK_HOME_Y + DESK_HOME_H / 2);   // LIGHT, beside the drawer: CLASSIC
    t_ms += 200u;
    shot("d11d-classic-drawer-out");
    printf("map's button: look %d, light %d\n", ui.cfg.look, ui.map_light);
    desk_tap(GFX_W - 10, 10);
    t_ms += 800u;
    desk_tap(rx, ry);                                // the radar between: the MAP tile still opens the light map
    t_ms += 800u;
    desk_tap(GFX_W - 10, 10);
    t_ms += 800u;
    desk_tap(mx, my);
    t_ms += 800u;
    shot("d11c-classic-with-home");
    printf("MAP after RADAR: look %d, light %d\n", ui.cfg.look, ui.map_light);
    // the map's other button: the ships on it, the planes faint under them, light and dark
    const int by = DESK_HOME_Y + DESK_HOME_H / 2, hw = DESK_HOME_W / 2;
    ui.sea = &sea;
    t_ms += 3000u;
    desk_tap(desk_map_left(&ui) + hw, by);
    sail();
    t_ms += 3000u;
    shot("d11f-light-ships");
    desk_tap(GFX_W - 4, GFX_H / 2);                  // the drawer: the nearest ships
    t_ms += 200u;
    shot("d11g-light-ships-drawer");
    desk_tap(TX + 20, NEAR_Y0 + NEAR_H / 2);         // the nearest: its card
    t_ms += 200u;
    shot("d11h-light-ship-picked");
    desk_tap(GFX_W - 10, 10);
    t_ms += 800u;
    desk_tap(mx, my);                                // the tile opens it as it was left: the ships
    t_ms += 3000u;
    printf("MAP again: look %d, ships %d, on %d\n", ui.cfg.look, ui.map_ships, ui.sea_on);
    desk_tap(desk_map_left(&ui) + DESK_HOME_W + 4 + hw, by);   // DARK
    t_ms += 3000u;
    shot("d11i-dark-ships");
    desk_tap(desk_map_left(&ui) + DESK_HOME_W + 4 + hw, by);   // LIGHT again
    desk_tap(desk_map_left(&ui) + hw, by);           // and the planes
    t_ms += 3000u;
    printf("the planes back: look %d, ships %d, on %d\n", ui.cfg.look, ui.map_ships, ui.sea_on);
    shot("d11j-light-planes-again");
    desk_tap(GFX_W - 10, 10);
    t_ms += 800u;
    desk_tap(sx, sy);                                // SHIPS: the radar's scope, the ships on it
    t_ms += 800u;
    sail();
    shot("d12-ships");
    desk_tap(GFX_W - 20, GFX_H / 2 + 40);            // the drawer out: the nearest ships
    t_ms += 200u;
    shot("d12b-ships-drawer-out");
    desk_tap(TX + 20, NEAR_Y0 + NEAR_H / 2);         // the nearest: its card
    t_ms += 200u;
    shot("d12c-ship-picked");
    desk_tap(TX + 20, BTN_Y + BTN_H / 2);            // NEXT
    t_ms += 200u;
    shot("d12d-ship-next");
    desk_tap(TX - 3 + BTN2_W + 3 + 20, BTN_Y + BTN_H / 2);   // X: the list again
    t_ms += 200u;
    desk_tap(TX + 20, 30);                           // the drawer in: a tap on it, then its close
    desk_tap(CLOSE_X + DESK_HOME_W / 2, DESK_HOME_Y + CLOSE_H / 2);
    t_ms += 200u;
    {   // a ship picked on the scope itself: the moving tanker, a finger on its mark
        const float was = ui.cfg.range;
        ui.cfg.range = 2;                            // zoomed in on the harbour: a big ship drawn to scale
        sail();
        render();
        for (int k = 0; k < ui.sea_n; k++) {
            const vessel_t *v = &sea.v[ui.sea_order[k]];
            if (v->type == 80) { desk_tap(ui.sea_spot[ui.sea_order[k]].x, ui.sea_spot[ui.sea_order[k]].y); break; }
        }
        t_ms += 200u;
        shot("d12e-ships-close-picked");
        desk_tap(TX - 3 + BTN2_W + 3 + 20, BTN_Y + BTN_H / 2);   // X
        ui.cfg.range = was;
        sail();
    }
    {   // SET's SHIPS AT, a home far from the sea: the ships round a port of their own, its name in the corner, no
        // planes under them (they are round home). no map: the preview's tiles are home's alone, none fetched for this
        const sea_at_t was = ui.sea_at;
        static char sj[SEA_DEMO_BYTES];
        static sea_reader_t rd;
        ui.sea_at.lat = 51.95f;
        ui.sea_at.lon = 4.05f;
        ui.sea_at.own = 1;
        snprintf(ui.sea_at.place, sizeof ui.sea_at.place, "Rotterdam");
        snprintf(ui.sea_at.country, sizeof ui.sea_at.country, "Netherlands");
        const int n = sea_demo_json(sj, sizeof sj, ui.sea_at.lat, ui.sea_at.lon, range_km(&ui.cfg), t_ms);
        sea_read_begin(&rd, &sea, ui.sea_at.lat, ui.sea_at.lon, t_ms, 0);
        sea_read(&rd, sj, n);
        if (sea_read_end(&rd) < 0) printf("ships: parse failed\n");
        t_ms += 200u;
        shot("d12f-ships-own-point");
        ui.sea_at = was;
        sail();
    }
    desk_tap(GFX_W - 10, 10);                        // home
    t_ms += 800u;
    ui.net.utc = 1796765400u;                        // 21:30 UTC: night, the stars, the moon on the bezel
    ui.wx = NULL;
    fly(5);
    shot("d13-night");
    ui.net.utc = 1796725800u;                        // 10:30 UTC: day
    ui.wx = &w;
    shot("d14-day");
    ui.net.wifi = 0;                                 // the WiFi gone
    ui.net.rssi = 0;
    t_ms += 1000u;
    shot("d15-no-wifi");
    ui.net.wifi = 1;
    ui.net.rssi = -52;
    t_ms += 2u * 86400000u;                          // two days up: the gold round the spiral and on into the ellipse
    shot("d16-two-days-up");
    {   /* still the first home, New York's harbour: the owl's word says SET YOUR HOME, a tap on it opens the home's keys,
         * CANCEL shows SET's DATA with the HOME row, BACK the desk again */
        ui.cfg.lat = FIRST_LAT;
        ui.cfg.lon = FIRST_LON;
        t_ms += 1000u;
        shot("d17-set-your-home");
        int y0 = -1, y1 = -1;
        for (int y = (int)hy; y < GFX_H; y++) {
            if (desk_hit(&ui, (int)hx, y) == HIT_DESK + 12) {   /* ui_desk.c H_HOME */
                if (y0 < 0) y0 = y;
                y1 = y;
            }
        }
        if (y0 < 0) {
            printf("SET YOUR HOME: no tap for it under the owl\n");
        } else {
            desk_tap((int)hx, (y0 + y1) / 2);
            shot("d18-home-keys");
            tap(GFX_W / 4, (BAR_Y + GFX_H) / 2);     // CANCEL
            shot("d19-home-row");
            tap(GFX_W - (int)(12 * k), (BAR_Y + GFX_H) / 2);   // BACK
            render();
            shot("d19b-back-on-desk");
        }
        ui.cfg.lat = HOME_LAT;
        ui.cfg.lon = HOME_LON;
    }
    for (int t = 1; t < 5; t++) {
        ui_set_theme(&ui, t);
        char n[32];
        snprintf(n, sizeof n, "d2%d-theme-%d", t, t);
        shot(n);
    }
    ui_set_theme(&ui, 0);
    {   // SKY: the sky over home at four hours, the highest picked
        int kx, ky;
        tile_at(0, 1, &kx, &ky);
        ui.net.utc = 1796839200u;                    // 2026-12-09 18:00 UTC: night, the moon new
        desk_tap(kx, ky);
        t_ms += 800u;
        shot("d30-sky-night");
        desk_tap(TX + 20, DOME_LIST_Y0 + DOME_LIST_H / 2);   // the highest in the list: its card
        t_ms += 200u;
        shot("d31-sky-picked");
        desk_tap(TX - 3 + BTN2_W + 3 + 20, BTN_Y + BTN_H / 2);   // X
        desk_tap(TX + 20, DOME_LIST_Y0 + DOME_LIST_H * 4 + DOME_LIST_H / 2);   // a star in the list: its constellation lights
        t_ms += 200u;
        shot("d31b-sky-star");
        desk_tap(TX - 3 + BTN2_W + 3 + 20, BTN_Y + BTN_H / 2);
        desk_tap(SCX - SR / 8, SCY - SR / 12);       // and one under a finger, near the zenith
        t_ms += 200u;
        shot("d31c-sky-star-tapped");
        desk_tap(TX - 3 + BTN2_W + 3 + 20, BTN_Y + BTN_H / 2);
        t_ms += 200u;
        ui.net.utc = 1796743200u;                    // 2026-12-08 15:20 UTC: dusk
        shot("d32-sky-dusk");
        ui.net.utc = 1796725800u;                    // 10:30 UTC: day
        shot("d33-sky-day");
        ui.net.utc = 1798059600u;                    // 2026-12-23 21:00 UTC: the moon full
        shot("d34-sky-full-moon");
        drag(SCX, SCY - SR * 4 / 5, SCX + SR * 4 / 5, SCY);   // a finger a quarter round, clockwise: east to the top
        t_ms += 300u;
        printf("  the dome turned by a finger: up %d\n", ui.dome_up);
        shot("d35-sky-turned");
        ui.dome_up = 0;
        ui.net.utc = 1796839200u;                    // 2026-12-09 18:00 UTC again: the panel's SUN, MOON, NOW
        w.at = ui.net.utc;                           // a fresh forecast: the times in home's clock
        ui.wx = &w;
        desk_tap(TX - 3 + 1 * (BTN_W + 3) + BTN_W / 2, BTN_Y + BTN_H / 2);
        t_ms += 6000u;                               // the forecast's warning said and gone
        shot("d36-sky-sun");
        desk_tap(TX - 3 + 2 * (BTN_W + 3) + BTN_W / 2, BTN_Y + BTN_H / 2);
        t_ms += 200u;
        shot("d37-sky-moon");
        ui.net.utc = 1797451200u;                    // 2026-12-16 20:00 UTC: the first quarter, in UTC (the forecast old)
        shot("d38-sky-moon-quarter");
        ui.net.utc = 1796839200u;
        desk_tap(TX - 3 + BTN_W / 2, BTN_Y + BTN_H / 2);
        t_ms += 200u;
        desk_tap(GFX_W - 10, 10);                    // home
        t_ms += 800u;
    }
    {   // WIFI SCAN: the first moment, BUSY, WAVES, a channel, a network, FIND walking to it, LIST
        int kx, ky;
        const int by = BTN_Y + BTN_H / 2, b0 = TX - 3 + BTN_W / 2, b1 = b0 + BTN_W + 3, b2 = b1 + BTN_W + 3;
        tile_at(1, 2, &kx, &ky);
        desk_tap(kx, ky);
        shot("d50-wifi-opened");
        air_listen(1, 0);
        shot("d51-wifi-first-round");
        air_listen(20, 0);
        shot("d52-wifi-busy");
        desk_tap(b1, by);
        air_listen(2, 0);
        shot("d57-wifi-waves");
        desk_tap(PX - 34, GFX_H - 20);               // a channel's number
        air_listen(1, 0);
        printf("  the channel under the finger: %d\n", ui.air_ch);
        shot("d53-wifi-channel");
        desk_tap(PX - 34, GFX_H - 20);
        desk_tap(PX * 465 / 1000, GFX_H * 235 / 1000);   // the loudest one's wave
        air_listen(1, 0);
        printf("  the wave under the finger: %s\n", air_find(&air, ui.air_sel) ? air_find(&air, ui.air_sel)->ssid : "none");
        shot("d54-wifi-picked");
        desk_tap(b0, by);                            // FIND: off, closer to it, off again
        air_listen(9, -3.4f);
        air_listen(9, 3.6f);
        shot("d55-wifi-find-warmer");
        air_listen(6, -2.5f);
        shot("d56-wifi-find-colder");
        desk_tap(b2, by);                            // X
        desk_tap(b2, by);                            // LIST
        air_listen(1, 0);
        shot("d58-wifi-list");
        drag(60, GFX_H - 40, 60, 40);
        shot("d59-wifi-list-down");
        desk_tap(60, GFX_H / 2);
        air_listen(1, 0);
        shot("d60-wifi-list-picked");
        desk_tap(b2, by);
        desk_tap(b0, by);
        for (int t = 1; t < 5; t++) {
            char n[32];
            ui_set_theme(&ui, t);
            ui.air_page = (uint8_t)(t & 1);
            snprintf(n, sizeof n, "d6%d-wifi-theme-%d", t, t);
            shot(n);
        }
        ui_set_theme(&ui, 0);
        ui.air_page = AIRP_BUSY;
        desk_tap(GFX_W - 10, 10);                    // home
        ui.air = NULL;
        t_ms += 800u;
        render();
    }
    {   // SET's DATA: SHIPS AT under HOME, round home. CHANGE: the keyboard, a port typed
        const int tabs = 4 + (UI_EVENTS ? 1 : 0);
        desk_tap(GFX_W - 10, 10);                    // the desk's gear
        t_ms += 400u;
        press_bar(1, tabs + 1);                      // DATA
        t_ms += 400u;
        shot("d40-set-data");
        drag(GFX_W / 2, GFX_H - 60, GFX_W / 2, 60);
        t_ms += 400u;
        shot("d40b-set-ships-at");
        ships_open(&ui);
        static const int PORT[][2] = { { 3, 0 }, { 1, 3 }, { 1, 8 }, { 1, 4 }, { 1, 4 }, { 1, 2 }, { 1, 3 }, { 2, 2 }, { 2, 0 }, { 3, 7 } };   // shift R o t t e r d a m
        for (int k = 0; k < 10; k++) tap(PORT[k][1] * KB_CW + KB_CW / 2, KB_Y0 + PORT[k][0] * KB_RH + KB_RH / 2);
        printf("ships typed: %s\n", ui.home_text);
        ui.kb_typed = t_ms;
        shot("d41-ships-at-keyboard");
        press_bar(1, 3);                             // CANCEL: back to SET
        printf("after cancel: %s\n", ui.view == VIEW_SETUP ? "SET" : "?");
        press_bar(0, tabs + 1);                      // VIEW, its last rows: CARDS, FRAMES (issue #21)
        t_ms += 400u;
        for (int k = 0; k < 4; k++) drag(GFX_W / 2, GFX_H - 60, GFX_W / 2, 60);
        t_ms += 400u;
        shot("d40c-set-view-frames");
        press_bar(tabs, tabs + 1);                   // BACK
        t_ms += 800u;
    }
    {   // the desk with every server well, for the guide
        t_ms += 6000u;
        stormy_day(&w, ui.net.utc);
        ui.wx = &w;                                  // home's clock
        render();
        answer(NSRC_METEO, 200, 640, 9000u);
        answer(NSRC_LOL, 200, 310, 9000u);
        render();
        t_ms += 1500u;
        render();
        ui.toast_until = 0;                          // the forecast's warning said its word over the owl
        shot("d70-desk-well");
    }
    {   // SET's ON SCREEN: the owl's rim, then the way home on the dark and the light map
        memset(&ui.alert, 0, sizeof ui.alert);
        ui.alarm = LIGHT_SOS + 1;
        shot("d71-alarm-desk");
        ui.alarm = LIGHT_RANGE + 1;
        desk_tap(rx, ry);
        t_ms += 2500u;
        fly(3);
        shot("d72-alarm-radar");
        ui.alarm = LIGHT_NEAR + 1;
        ui.cfg.look = LOOK_CLASSIC;
        shot("d73-alarm-light-map");
        ui.alarm = 0;
        // the site has a newer version: its note under how the sky is, the drawer shut
        ui.cfg.look = LOOK_RADAR;
        snprintf(ui.newest, sizeof ui.newest, "9.99");
        shot("d74-new-version-radar");
        ui.newest[0] = 0;
    }
}
#endif
#endif

int main(int argc, char **argv)
{
    g_dir = argc > 1 ? argv[1] : ".";
    setvbuf(stdout, NULL, _IONBF, 0);                // what it said reaches the screen even if it falls
    crc_init();
    ui_init(&ui, 0);
    ui.cfg.lat = HOME_LAT;                             // a new board's own is New York's harbour (ui.h FIRST_LAT)
    ui.cfg.lon = HOME_LON;
    ui.cfg.range = 50;
    snprintf(ui.cfg.place, sizeof ui.cfg.place, "Trenčín");
    snprintf(ui.cfg.country, sizeof ui.cfg.country, "Slovakia");
#if UI_DESK
    const int desk = argc > 2 && !strcmp(argv[2], "desk");
    if (!desk) ui.view = VIEW_MAIN;                  // the radar's script starts on the radar
#endif
    ui_screen_name = "ILI9341 V2";                  // the 2.8" CYD offers its other screens; a new one starts as v2
    ui_version = FLIGHT_VERSION;                     // CHANGES.md's, BUILD.BAT passes it
    sky_init(&sky, HOME_LAT, HOME_LON);
    demo_init(&demo, range_km(&ui.cfg), 82);
    ui.net.demo = 1;
#if UI_DESK
#if RADAR_EPAPER
    if (desk) { paper_desk_shots(); return 0; }
#else
    if (desk) { desk_shots(); return 0; }
#endif
#endif

    fly(6);                                          // power on: the first planes, BOOT picks the screen
    shot("00-boot");
    fly(84);                                         // trails grow
    shot("01-demo-sky");
    press(1);                                        // LIST
    shot("04-list");
    press_bar(0, 2);                                 // ZOOM in the list: next range
    press_bar(1, 2);                                 // BACK

    // live: what it looks like with settings and WiFi
    ui.net.demo = 0;
    ui.net.configured = ui.net.wifi = 1;
    snprintf(ui.net.ssid, sizeof ui.net.ssid, "HomeNet");   // no real network's name in a shot (AGENTS.md rule 7)
    snprintf(ui.net.ip, sizeof ui.net.ip, "192.168.0.100");   // and no board's own address
    snprintf(ui.net.server, sizeof ui.net.server, "ADSB.LOL");
    ui.cfg.range = 50;
    fly(30);
    shot("02-live");
    ui.opt.vectors = ui.opt.beam_step = ui.opt.clock = ui.opt.block = ui.opt.autopilot = 1;   // the radar's options
    ui.net.utc = 14 * 3600 + 32 * 60;
    shot("42-radar-options");
    ui.opt.vectors = ui.opt.beam_step = ui.opt.clock = ui.opt.block = ui.opt.autopilot = 0;
    ui.opt.type = 1;                                 // TYPE: the labels say B738 where they said the height (issue #12)
    shot("46-radar-type");
    ui.opt.type = 0;
    pick("OWL77H");
    shot("03-picked-heavy");
    pick("OWL205");
    shot("05-picked-climbing");
    ui.sel = 0;
#if !RADAR_ROUND && RADAR_HAS_TOUCH
    tap(RDOTS_X + RDOTS_W / 2, LOOK_Y + LOOK_H / 2);    // the radar's three dots: the panel away, the scope in the middle
    printf("radar after the dots: %s\n", ui.bare ? "no panel" : "with its panel");
    shot("43-radar-bare");
    pick("OWL77H");                                  // a picked plane brings the panel back while it is picked
    shot("44-radar-bare-picked");
    tap(RDOTS_X + RDOTS_W / 2, LOOK_Y + LOOK_H / 2);    // the dots, lit: what is shown goes, and the plane is let go
    printf("the dots while picked: %s, %s\n", ui.bare ? "no panel" : "with its panel", ui.sel ? "still picked" : "let go");
    tap(RDOTS_X + RDOTS_W / 2, LOOK_Y + LOOK_H / 2);    // and again: the panel back, kept
    printf("radar after the dots again: %s\n", ui.bare ? "no panel" : "with its panel");
#endif

    ui.cfg.up = 90;                                  // the screen stands facing east
    fly(5);
    shot("06-east-up");
    ui.cfg.up = 0;

    ui.cfg.range = 25;
    fly(10);
    shot("07-range-25");
    ui.cfg.range = 50;

    demo.emergency = 1;
    fly(10);
    pick("OWL412");
    shot("08-emergency");
    demo.emergency = 0;
    ui.sel = 0;

    // FR24: its own format, with where the flight goes
    {
        static char fr[] = "{\"data\":[{\"fr24_id\":\"x\",\"flight\":\"OW123\",\"callsign\":\"OWL123\",\"lat\":48.30,\"lon\":17.30,"
                           "\"track\":95,\"alt\":31000,\"gspeed\":447,\"vspeed\":-64,\"squawk\":\"6011\",\"timestamp\":\"t\","
                           "\"source\":\"ADSB\",\"hex\":\"A0C123\",\"type\":\"A21N\",\"reg\":\"OW-FRA\",\"painted_as\":\"OWL\","
                           "\"operating_as\":\"OWL\",\"orig_iata\":\"VIE\",\"orig_icao\":\"LOWW\",\"dest_iata\":\"LHR\","
                           "\"dest_icao\":\"EGLL\",\"eta\":\"t\"}]}";
        int n = sky_parse_fr24(&sky, fr, (int)strlen(fr), t_ms);
        printf("FR24 sample: %d plane(s)\n", n);
        snprintf(ui.net.server, sizeof ui.net.server, "FLIGHTRADAR24");
        pick("OWL123");
        shot("09-fr24-route");
        ui.sel = 0;
        snprintf(ui.net.server, sizeof ui.net.server, "ADSB.LOL");
    }

    // the looks: the flat map with its grid, then OpenStreetMap's own colours, then the radar close up
#if RADAR_ROUND
    ui.menu_until = t_ms + ROUND_MENU_MS;
    tap(menu_x(1) + MENU_W / 2, MENU_Y + MENU_H / 2);   // the look's button in the row
    ui.menu_until = 0;
#else
    tap(PX - 30, 8);                                 // the look's button over the scope
#endif
    printf("look after a tap: %s\n", LOOK_NAME[ui.cfg.look]);
#if !RADAR_ROUND && LOOK_ARROW
    {
        /* the button's left half goes back: held, its arrow lights; let go, the look before. from the map, as
         * the tap above left it: back to the radar */
        const int bx = look_x(&ui) + 12, by = LOOK_Y + LOOK_H / 2;
        ui_cmd_t hc;
        memset(&hc, 0, sizeof hc);
        ui.snap = sky;
        ui_frame(&ui, t_ms);
        for (int k = 0; k < 4; k++) ui_touch(&ui, 1, bx, by, 0, 0, t_ms + k * 20u, &hc);
        shot("45-look-back-held");
        ui_touch(&ui, 0, bx, by, 0, 0, t_ms + 100u, &hc);
        apply(&hc);
        printf("look after a tap on the button's left half: %s\n", LOOK_NAME[ui.cfg.look]);
    }
#endif
    ui.cfg.look = LOOK_MAP;
    fly(5);
    shot("20-map");
    ui.cfg.range = 10;
    fly(5);
    shot("21-map-10");
    ui.cfg.look = LOOK_CLASSIC;
    shot("22-classic-10");
    ui.cfg.range = 50;
    shot("23-classic");
#if RADAR_EPAPER
    {
        // the paper's own screen (ui_paper.c) by its keys: the tab of the key pressed prints inverted
        ui_cmd_t kc;
        memset(&kc, 0, sizeof kc);
        ui_key(&ui, KEY_OK, &kc);                    // the dial pressed: the nearest plane
        shot("60-paper-picked");
        ui_key(&ui, KEY_OK_LONG, &kc);               // held: onto the watch list
        shot("61-paper-watched");
        ui_key(&ui, KEY_OK_LONG, &kc);               // and off it again
        ui_key(&ui, KEY_BACK, &kc);                  // EXIT: let go
        ui_key(&ui, KEY_UP, &kc);                    // the dial up: nearer, 25 km
        shot("62-paper-nearer");
        ui.cfg.range = 50;
        demo.emergency = 1;
        fly(10);
        shot("63-paper-emergency");
        demo.emergency = 0;
        ui.key_at = 0;
        ui.net.demo = 1;                             // no WiFi set and no tiles kept: the demo sky on white paper
        no_tiles = 1;
        shot("64-paper-no-wifi");
        no_tiles = 0;
        ui.net.demo = 0;
        paper_style = 0;                             // the sheet in the 4 inks and black and white patterns, to set beside 22 and 23
        ui.cfg.range = 10;
        fly(5);
        shot("65-paper-plain-10");
        ui.cfg.range = 50;
        fly(5);
        shot("66-paper-plain");
        paper_style = 1;
    }
#endif
#if RADAR_ROUND
    ui.menu_until = t_ms + ROUND_MENU_MS;            // the classic look's menu: paper buttons
    shot("28-classic-menu");
    ui.menu_until = 0;
#endif
#if !RADAR_ROUND
    tap(GFX_W - 18, 12);                             // the three dots: the panel slides in over the map
    printf("panel after the dots: %s\n", ui.panel_open ? "in" : "out");
    shot("26-panel");
    tap(GFX_W - 18, 12);                             // and out again
    pick("OWL77H");                                  // a plane picked: the panel comes by itself
    shot("27-panel-plane");
    ui.sel = 0;
#endif
    ui.cfg.up = 30;
    shot("24-classic-turned");
    ui.cfg.up = 0;
    ui.cfg.look = LOOK_RADAR;
    ui.cfg.range = 10;
    shot("25-radar-10");
#if RADAR_EPAPER
    ui.pend_kind = PEND_RANGE;                       // the dial turned twice further, not taken yet: its third says 50 KM
    ui.pend_key = KEY_DOWN;
    ui.pend_range = 50;
    ui.pend_at = 1;
    shot("26-paper-radar-gathering");
    ui.pend_kind = PEND_NONE;
#endif
    ui.cfg.range = 50;
    fly(5);

    {
        // a finger on the rim turns the map, inside the scope it zooms against home
        static int pts[24][2];
        int n = path(pts, 0, 60, SR - 8, SR - 8, 16);
        finger(pts, n, 0);
        shot("14-turning");
        finger(pts + n - 1, 1, 1);
        printf("turned: up %d\n", ui.cfg.up);
        shot("15-turned");
        n = path(pts, 60, 2, SR - 8, SR - 8, 16);    // and back near north: it snaps to it
        finger(pts, n, 1);
        printf("back: up %d\n", ui.cfg.up);
        n = path(pts, 135, 135, PR * 0.45f, PR * 0.9f, 14);   // spread away from home: zoom in
        finger(pts, n, 0);
        shot("16-zooming");
        finger(pts + n - 1, 1, 1);
        printf("zoomed: range %.1f\n", (double)ui.cfg.range);
        fly(5);
        shot("17-zoomed");
        n = path(pts, 135, 135, PR * 0.9f, PR * 0.28f, 14);   // pinch toward home: out again
        finger(pts, n, 1);
        printf("zoomed out: range %.1f\n", (double)ui.cfg.range);
        ui.cfg.range = 50;
#if RADAR_ROUND && UI_DESK
        ui_set_theme(&ui, 1);                        // the next colours: the desk has them on the owl's card, the row its house
#else
        press(0);                                    // HUE: the next colours
#endif
        shot("18-hue");
        ui_set_theme(&ui, 0);
        ui.cfg.theme = 0;
        fly(5);
    }

#if RADAR_ROUND
    ui.menu_until = t_ms + ROUND_MENU_MS;            // a tap on nothing: the row the panel has elsewhere
    shot("19-menu");
    ui.menu_until = 0;
#endif
    press(2);                                        // SET
    shot("10-setup");
    drag(120, 180, 120, 40);
    drag(120, 180, 120, 40);
    shot("11-setup-more");
    // the bar: VIEW DATA (UNITS RADAR) (LED, or ALARM with no LED) BACK. the round glass: its alarms under DATA
    const int tabs = RADAR_ROUND ? 2 : 4 + (UI_EVENTS ? 1 : 0);
    press_bar(1, tabs + 1);
    shot("10-setup-data");
#if RADAR_ROUND && UI_EVENTS
    for (int k = 0; k < 4; k++) drag(120, 180, 120, 40);
    shot("10-setup-data-more");
#endif
#if !RADAR_ROUND
    press_bar(3, tabs + 1);
    shot("10-setup-radar");
#endif
#if !RADAR_ROUND && UI_EVENTS
    press_bar(4, tabs + 1);
    shot("10-setup-led");
    drag(120, 180, 120, 40);
    drag(120, 180, 120, 40);
    shot("10-setup-led-more");
#endif
    press_bar(0, tabs + 1);                          // VIEW again, as it was
    press_bar(tabs, tabs + 1);                       // BACK

    ui.net.wifi = 0;
    shot("12-no-wifi");

    // the WiFi that is set is not there: the demo sky again, and it says why in big letters
    ui.net.demo = 1;
    fly(5);
    shot("30-demo-no-wifi");
#if UI_WIFI_PAGE
    {
        // SET UP WIFI: the networks it hears, then a password typed on the keyboard
        static const ap_t APS[] = {
            { "HomeNet", -48, 0 }, { "OWL-GUEST", -61, 1 }, { "Office-5G", -70, 0 }, { "Cafe Corner", -77, 0, 1 },
            { "DIRECT-7B-Printer", -83, 0 }, { "FreeWiFi Station", -88, 1 },
        };
        const demo_box_t d = demo_box(&ui);
        tap(d.bx + d.bw / 2, d.by + d.bh / 2);
        printf("demo card's button: %s\n", ui.view == VIEW_WIFI ? "the WiFi page" : "missed");
        ui.net.scan = SCAN_RUNNING;
        shot("31-wifi-looking");
        memcpy(ui.net.aps, APS, sizeof APS);
        ui.net.n_aps = (uint8_t)(sizeof APS / sizeof APS[0]);
        ui.net.scan = SCAN_DONE;
        shot("32-wifi-networks");
        tap(GFX_W / 2, LIST_Y0 + 2 * NET_H + NET_H / 2);  // Office-5G
        printf("picked %s: %s\n", ui.wifi_ssid, ui.view == VIEW_KEYS ? "the keyboard" : "no keyboard");
        static const int TYPE[][2] = { { 3, 0 }, { 1, 8 }, { 1, 1 }, { 2, 8 }, { 0, 8 }, { 0, 1 } };   // shift O w l 9 2: row, key
        for (int k = 0; k < 6; k++) tap(TYPE[k][1] * KB_CW + KB_CW / 2, KB_Y0 + TYPE[k][0] * KB_RH + KB_RH / 2);
        printf("typed %d letters\n", (int)strlen(ui.wifi_pass));
        ui.kb_typed = t_ms;                          // the last one still shows
        shot("33-wifi-password");
        tap(9 * KB_CW + KB_CW / 2, KB_Y0 + 3 * KB_RH + KB_RH / 2);   // #+=
        shot("34-wifi-signs");
        press_bar(0, 3);                             // SHOW
        shot("35-wifi-shown");
        press_bar(1, 3);                             // CANCEL: the password goes
        printf("after cancel: %s, %d letters kept\n", ui.view == VIEW_WIFI ? "the networks" : "?", (int)strlen(ui.wifi_pass));
        tap(GFX_W / 2, LIST_Y0 + 3 * NET_H + NET_H / 2);  // Cafe Corner, one the board remembers
        printf("picked %s, saved: %s\n", ui.wifi_ssid, ui.view == VIEW_MAIN ? "joins, no keyboard" : "the keyboard");
        ui.view = VIEW_WIFI;
        ui.toast_until = 0;                          // its JOINING THE WIFI would stay over the next pages' shots
        press_bar(1, 2);                             // BACK
        ui.net.n_aps = 0;
        ui.net.scan = SCAN_NONE;

        // SET, HOME: the same keyboard for a new home, a town typed
        home_open(&ui);
        static const int TOWN[][2] = { { 3, 0 }, { 1, 4 }, { 1, 3 }, { 1, 2 }, { 3, 6 }, { 3, 3 }, { 1, 7 }, { 3, 6 } };   // shift T r e n c i n
        for (int k = 0; k < 8; k++) tap(TOWN[k][1] * KB_CW + KB_CW / 2, KB_Y0 + TOWN[k][0] * KB_RH + KB_RH / 2);
        printf("home typed: %s\n", ui.home_text);
        shot("36-home");
        press_bar(0, 2);                             // CANCEL: back to SET
        press_bar(tabs, tabs + 1);                   // BACK

        // SET, WATCH: the planes to follow, on the same keyboard
        watch_set(&ui.watch, "EZY12AB");
        watch_open(&ui);
        snprintf(ui.watch_text, sizeof ui.watch_text, "EZY12AB, G-EUPT, 4CA7B4");   // as if typed
        shot("37-watch");
        press_bar(0, 2);                             // CANCEL
        press_bar(tabs, tabs + 1);                   // BACK
        watch_set(&ui.watch, "");
    }
#endif
    ui.net.demo = 0;
    ui.net.wifi = 1;

    for (int k = 0; k < UI_THEMES; k++) {
        char n[24];
        ui_set_theme(&ui, k);
        snprintf(n, sizeof n, "theme-%d", k);
        shot(n);
    }
    ui_set_theme(&ui, 0);

    // ABOUT: this version, the newest; then the site has a newer one, the note says so, a tap opens it
    snprintf(ui.newest, sizeof ui.newest, "%s", ui_version);
    about_open(&ui);
    shot("38-about");
    press_bar(0, 1);                                 // BACK
    {
        const char *dot = strrchr(ui_version, '.');  // the next one: the last number up by one
        int head = dot ? (int)(dot - ui_version) + 1 : 0;
        snprintf(ui.newest, sizeof ui.newest, "%.*s%d", head, ui_version, atoi(ui_version + head) + 1);
    }
    fly(2);
    shot("40-new-version");
    note_box_t nb;
    if (update_note_box(&ui, &nb)) tap(nb.x + nb.w / 2, nb.y + nb.h / 2);
    printf("the note %s: %s\n", ui.newest, ui.view == VIEW_ABOUT ? "ABOUT" : "missed");
    shot("39-about-new");
    press_bar(0, 1);                                 // BACK
#if !RADAR_ROUND
    ui.cfg.look = LOOK_MAP;                          // over the square map: a card under the town's
    fly(2);
    shot("41-new-version-map");
    ui.cfg.look = LOOK_RADAR;
#endif

    /* the weather's warnings: a stormy day. the toast when they come, the chip on every look (the note
     * of the newer version under it), a tap on the chip opens the WEATHER look, whose panel says them */
    {
        static weather_t wx;
        const uint32_t utc = 1763481600u;            // 16:00 UTC, 17:00 at home: the front comes in the evening
        stormy_day(&wx, utc);
        ui.wx = &wx;
        ui.net.utc = utc + 600u;
        fly(1);
        shot("50-alert-toast");
        fly(6);
        shot("51-alert-radar");
#if !RADAR_ROUND
        ui.cfg.look = LOOK_MAP;
        fly(2);
        shot("52-alert-map");
        ui.cfg.look = LOOK_CLASSIC;
        shot("53-alert-classic");
        ui.cfg.look = LOOK_RADAR;
        ui.bare = 1;                                 // the radar without its panel: the note under the chip
        shot("54-alert-bare");
        ui.bare = 0;
#endif
        note_box_t ab;
        if (alert_box(&ui, &ab)) tap(ab.x + ab.w / 2, ab.y + ab.h / 2);
        printf("the warning's chip: %s\n", ui.cfg.look == LOOK_WEATHER ? "WEATHER" : "missed");
        for (int k = 0; k < 7; k++) {                // the beam's first turn draws the day in: frames on the way
            fly(1);
            render();
        }
        shot("55-alert-weather");
        ui.alerts = WXA_ALL & ~(1u << WXA_PRESSURE); // SET's PRESSURE ALERT off: the storm alone
        fly(1);
        shot("56-alert-weather-storm");
        ui.alerts = WXA_ALL;
#if !RADAR_EPAPER
        for (int k = 0; k < WX_PAST; k++) {          // yesterday, as the paper's dial below has it
            const int hb = WX_PAST - k, lh = (17 - hb + 48) % 24;
            wx.past_t10[k] = (int16_t)(75 + 35 * cosf((float)(lh - 14) * 0.2618f));
            wx.past_hpa10[k] = (uint16_t)(10190 - k * 45 / 10);
            wx.past_rain10[k] = (uint16_t)(lh >= 6 && lh <= 9 ? 3 + (lh % 3) * 2 : 0);
            wx.past_kind[k] = (uint8_t)(lh >= 6 && lh <= 9 ? WX_RAIN : lh > 9 && lh < 15 ? WX_PARTLY : WX_CLOUDY);
        }
        ui.wx_page = WXP_DIAL;                       // the colour dial with the printed column beside it
        fly(1);
        shot("57-weather-hud");
#endif
#if RADAR_EPAPER
        ui.wx_page = WXP_DIAL;                       // the paper's own first page (ui_weather.c weather_paper)
        paper_style = 0;                             // the card of words before the dial
        fly(1);
        shot("67-paper-weather");
        ui.alerts = 0;                               // no warnings: the words, then the hours
        fly(1);
        shot("68-paper-weather-calm");
        ui.alerts = WXA_ALL;
        paper_style = 1;
        for (int k = 0; k < WX_PAST; k++) {          // yesterday: from 11 degrees, a night of 4, rain in the morning; the pressure falling
            const int hb = WX_PAST - k, lh = (17 - hb + 48) % 24;
            wx.past_t10[k] = (int16_t)(75 + 35 * cosf((float)(lh - 14) * 0.2618f));
            wx.past_hpa10[k] = (uint16_t)(10190 - k * 45 / 10);
            wx.past_rain10[k] = (uint16_t)(lh >= 6 && lh <= 9 ? 3 + (lh % 3) * 2 : 0);
            wx.past_kind[k] = (uint8_t)(lh >= 6 && lh <= 9 ? WX_RAIN : lh > 9 && lh < 15 ? WX_PARTLY : WX_CLOUDY);
        }
        fly(1);
        shot("71-paper-dial");                       // the printed dial: the coming day round a clock
        ui.alerts = 0;
        fly(1);
        shot("72-paper-dial-calm");
        ui.alerts = WXA_ALL;
        ui.wx_page = WXP_PRESSURE;                   // the graphs printed, the falling pressure warned
        fly(1);
        shot("69-paper-pressure");
        ui.wx_page = WXP_TEMP;
        fly(1);
        shot("70-paper-temp");
        ui.wx_page = WXP_DIAL;
#endif
        ui.cfg.look = LOOK_RADAR;
        ui.wx = NULL;
        fly(1);
    }
    ui.newest[0] = 0;

#if UI_SCREEN_ALARM
    /* the LED's events on the screen (ui_t.alarm, SET's ON SCREEN): the look's button lit in the event's colour on
     * each look, the round glass's rim; every theme with the green that PHOSPHOR is made of. no time passes */
    {
        static const char *const EV[LIGHT_EVENTS] = { "sos", "range", "up", "down", "near", "nodata", "weather" };
        static const uint8_t LOOKS_[] = { LOOK_RADAR, LOOK_MAP, LOOK_CLASSIC, LOOK_WEATHER };
        const int was_look = ui.cfg.look, was_theme = ui.theme;
        char name[48];
        for (int e = 0; e < LIGHT_EVENTS; e++) {
            ui.alarm = (uint8_t)(e + 1);
            snprintf(name, sizeof name, "80-alarm-%d-%s", e, EV[e]);
            shot(name);
        }
        ui.alarm = LIGHT_NEAR + 1;                   // white, and on the light map ink instead
        for (int k = 0; k < 4; k++) {
            ui.cfg.look = LOOKS_[k];
            snprintf(name, sizeof name, "81-alarm-near-%s", LOOK_NAME[LOOKS_[k]]);
            shot(name);
        }
        ui.cfg.look = LOOK_RADAR;
        ui.alarm = LIGHT_RANGE + 1;
        for (int t = 0; t < UI_THEMES; t++) {
            ui_set_theme(&ui, t);
            snprintf(name, sizeof name, "82-alarm-range-%s", UI_THEME[t].name);
            shot(name);
        }
        ui_set_theme(&ui, was_theme);
        ui.alarm = 0;
        ui.cfg.look = (uint8_t)was_look;
    }
#endif

    ui_start_calibration(&ui);
    shot("13-touch-align");
    printf("sky: %d planes, %d in the last answer\n", sky.n, sky.total);
    return 0;
}
