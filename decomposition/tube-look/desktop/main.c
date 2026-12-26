/* the PC: the scene through a fixed session, taps and drags at set times, its shots written as PNG files, and each
 * thing checked says ok or FAIL. the run fails on a FAIL.
 *
 *   desktop.exe              shots into shots\
 *   desktop.exe <folder>     shots there
 *
 * what it checks:
 *   - the parts that were not sent were right to stay: every frame the whole screen is drawn again in full and
 *     compared with what was sent, part by part, the way a board sends it. a part that changed without saying so
 *     shows up here
 *   - a part comes out the same in 24-row strips (the CYD's), 12-row halves (its two cores'), 7-row strips (a
 *     height nothing else uses) and whole
 *   - the keys do what they say, stop at the knob's ends, and do nothing when the finger slides off
 *   - each look's light gets brighter all the way up, in steps too small to see
 *   - the numbers: the frames a second of a known run
 *   - the same session twice gives the same pixels
 *
 * the PC makes the board's frame times up, so that the chart has something to show and its pictures repeat: a
 * frame takes 30 to 40 ms, now and then 25 ms more, as a CYD does */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "scene.h"
#include "hud.h"
#include "demo.h"
#include "png.h"
#ifdef _WIN32
#include <direct.h>
#define make_dir(p) _mkdir(p)
#else
#include <sys/stat.h>
#define make_dir(p) mkdir((p), 0755)
#endif

#define STRIP 24

static uint8_t      s_glow[SCENE_GLOW_BYTES];
static look_table_t s_col;
static uint16_t     s_light[SCREEN_W * SCREEN_H];      /* a piece's light, as big as it can be */
static uint16_t     s_glass[SCREEN_W * SCREEN_H];      /* what was sent: the panel's own memory */
static uint16_t     s_truth[SCREEN_W * SCREEN_H];      /* the whole screen drawn again */
static uint16_t     s_way[SCREEN_W * SCREEN_H];        /* a part drawn another way */
static uint16_t     s_piece[SCREEN_W * SCREEN_H];
static uint8_t      s_rgb[SCREEN_W * SCREEN_H * 4];

static uint32_t s_now, s_took, s_frames, s_seed;
static int s_fails, s_checks, s_quiet;
static uint32_t s_hash;
static const char *s_dir = "shots";
static int s_held, s_hx, s_hy;                         /* a finger on the glass */
static int s_constant;                                 /* a frame time to use instead of the made-up ones */
static int s_dishonest;                                /* frames where an unsent part was wrong */
static char s_first_wrong[96];

static void check(int ok, const char *what)
{
    s_checks += !s_quiet;                              /* the second run's checks count only when they fail */
    if (!ok) {
        s_fails++;
    }
    if (!s_quiet || !ok) {
        printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    }
}

/* a part drawn in strips of `rows`, into a whole-screen picture */
static void draw_part(int p, int rows, uint16_t *to)
{
    const rect_t *r = &PART_AT[p];
    for (int y = r->y; y < r->y + r->h; y += rows) {
        light_t lt = { s_light, r->x, y, r->w, y + rows <= r->y + r->h ? rows : r->y + r->h - y };
        scene_draw(&lt);
        scene_pack(&lt, s_piece, 0);
        for (int j = 0; j < lt.h; j++) {
            memcpy(to + (y + j) * SCREEN_W + r->x, s_piece + j * lt.w, (size_t)lt.w * 2);
        }
    }
}

static int same_part(int p, const uint16_t *a, const uint16_t *b, int *row)
{
    const rect_t *r = &PART_AT[p];
    for (int y = r->y; y < r->y + r->h; y++) {
        if (memcmp(a + y * SCREEN_W + r->x, b + y * SCREEN_W + r->x, (size_t)r->w * 2)) {
            *row = y;
            return 0;
        }
    }
    return 1;
}

static const char *PART_NAME[PARTS] = { "the demo", "the numbers", "the chart", "the keys" };

/* a frame, as a board makes it: the scene moves on, the parts that changed are drawn and sent. then the whole
 * screen is drawn again and must be what the glass shows */
static void frame(void)
{
    uint32_t took = s_constant;
    if (!took) {
        s_seed = s_seed * 1103515245u + 12345u;
        took = 30 + (s_seed >> 16) % 11 + ((s_frames % 97) == 50 ? 25 : 0);
    }
    s_now += took;
    s_frames++;
    scene_frame(s_now, s_took);
    s_took = took;
    const unsigned changed = scene_changed();
    for (int p = 0; p < PARTS; p++) {
        if (changed & 1u << p) {
            draw_part(p, STRIP, s_glass);
        }
    }
    for (int p = 0; p < PARTS; p++) {
        draw_part(p, SCREEN_H, s_truth);
        int row;
        if (!same_part(p, s_glass, s_truth, &row)) {
            if (!s_dishonest++) {
                snprintf(s_first_wrong, sizeof s_first_wrong, "%s at %u ms, row %d", PART_NAME[p], s_now, row);
            }
            memcpy(s_glass, s_truth, sizeof s_glass);   /* so one miss is counted once */
        }
    }
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
        s_hash = (s_hash ^ s_glass[i]) * 16777619u;
    }
}

static void run_to(uint32_t t)
{
    while (s_now < t) {
        frame();
    }
}

/* a finger: down at x, y, held while time goes on, lifted */
static void finger(int x, int y)
{
    s_held = 1;
    s_hx = x;
    s_hy = y;
    scene_touch(x, y, 1);
}

static void lift(void)
{
    scene_touch(s_hx, s_hy, 0);
    s_held = 0;
}

static void tap_key(int k)
{
    int x, y;
    hud_key_middle(k, &x, &y);
    finger(x, y);
    run_to(s_now + 90);
    lift();
    run_to(s_now + 60);
}

static void drag(int x0, int y0, int x1, int y1, uint32_t ms)
{
    finger(x0, y0);
    const uint32_t t0 = s_now;
    while (s_now - t0 < ms) {
        frame();
        const float f = (float)(s_now - t0) / (float)ms;
        s_hx = x0 + (int)((float)(x1 - x0) * f);
        s_hy = y0 + (int)((float)(y1 - y0) * f);
        scene_touch(s_hx, s_hy, 1);
    }
    lift();
}

static void hold(int x, int y, uint32_t ms)
{
    finger(x, y);
    run_to(s_now + ms);
    lift();
}

/* a shot: each part drawn three more ways must be what was sent; then the PNG */
static void shot(const char *name)
{
    static const int WAYS[] = { 12, 7, 1 << 16 };
    int all = 1;
    for (int w = 0; w < 3; w++) {
        for (int p = 0; p < PARTS; p++) {
            draw_part(p, WAYS[w] > SCREEN_H ? SCREEN_H : WAYS[w], s_way);
            int row;
            if (!same_part(p, s_way, s_glass, &row)) {
                char t[128];
                snprintf(t, sizeof t, "%s: %s in %d-row strips differs at row %d", name, PART_NAME[p], WAYS[w], row);
                check(0, t);
                all = 0;
            }
        }
    }
    if (!s_quiet) {
        for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
            const uint16_t c = s_glass[i];
            s_rgb[i * 4 + 0] = (uint8_t)((c >> 11) * 255 / 31);
            s_rgb[i * 4 + 1] = (uint8_t)((c >> 5 & 63) * 255 / 63);
            s_rgb[i * 4 + 2] = (uint8_t)((c & 31) * 255 / 31);
            s_rgb[i * 4 + 3] = 255;
        }
        char path[256];
        snprintf(path, sizeof path, "%s/%s.png", s_dir, name);
        if (!png_write(path, s_rgb, SCREEN_W, SCREEN_H)) {
            printf("FAIL could not write %s\n", path);
            s_fails++;
        }
    }
    char t[128];
    snprintf(t, sizeof t, "%s: %s %s, every part the same in 24, 12 and 7-row strips and whole", name, scene_demo(), scene_look());
    if (all) {
        check(1, t);
    }
}

static void start(void)
{
    memset(s_glow, 0, sizeof s_glow);
    memset(s_glass, 0, sizeof s_glass);
    s_now = 1000;
    s_took = 0;
    s_frames = 0;
    s_seed = 1;
    s_hash = 2166136261u;
    s_dishonest = 0;
    s_constant = 0;
    scene_init(s_glow, s_col);
}

/* the session: every demo, every look, the keys, a finger in each demo */
static uint32_t session(void)
{
    start();
    run_to(4000);
    drag(60, 150, 150, 90, 700);                       /* turning the cube by hand */
    run_to(7000);
    shot("1-vector");
    tap_key(KEY_MORE);
    check(scene_knob() == 3, "+ turns the knob up: SPIN 3");

    tap_key(KEY_DEMO);
    check(!strcmp(scene_demo(), "STARS"), "the demo key: VECTOR, then STARS");
    run_to(s_now + 2500);
    shot("2-stars");
    hold(40, 60, 1500);                                /* steering up and left */
    run_to(s_now + 300);
    shot("2-stars-steered");

    tap_key(KEY_DEMO);
    run_to(s_now + 3000);
    shot("3-plasma");
    tap_key(KEY_LOOK);
    check(!strcmp(scene_look(), "EMERALD"), "the look key: SCI-FI, then EMERALD");
    run_to(s_now + 1500);
    shot("4-plasma-emerald");

    tap_key(KEY_DEMO);
    tap_key(KEY_LOOK);
    check(!strcmp(scene_demo(), "FIRE") && !strcmp(scene_look(), "AMBER"), "FIRE, in AMBER");
    run_to(s_now + 3000);
    hold(110, 150, 900);                               /* sparks */
    run_to(s_now + 400);
    shot("5-fire-amber");

    for (int i = 0; i < 4; i++) {
        tap_key(KEY_MORE);
    }
    check(scene_knob() == KNOB_MAX, "+ stops at 5");
    for (int i = 0; i < 6; i++) {
        tap_key(KEY_LESS);
    }
    check(scene_knob() == KNOB_MIN, "- stops at 1");

    int x, y;                                          /* a press on the demo key, slid off it before the lift */
    hud_key_middle(KEY_DEMO, &x, &y);
    finger(x, y);
    run_to(s_now + 100);
    s_hx = 60;
    s_hy = 60;
    scene_touch(s_hx, s_hy, 1);
    run_to(s_now + 100);
    lift();
    run_to(s_now + 100);
    check(!strcmp(scene_demo(), "FIRE"), "a press slid off a key does nothing");

    tap_key(KEY_LOOK);
    tap_key(KEY_DEMO);
    check(!strcmp(scene_demo(), "VECTOR") && !strcmp(scene_look(), "SCI-FI"), "both keys go round: VECTOR and SCI-FI again");
    check(scene_knob() == 2, "a demo chosen again starts with its own knob");

    s_constant = 25;                                   /* a known frame time: the numbers must say it */
    run_to(s_now + 2600);
    check(hud_fps10() == 400 && hud_ms() == 25, "25 ms a frame: the numbers say 40.0 FPS and 25 MS");
    s_constant = 0;
    run_to(s_now + 4000);
    shot("6-vector-again");

    char t[160];
    if (s_dishonest) {
        snprintf(t, sizeof t, "%u frames: a part that was not sent changed in %d of them, first %s", s_frames, s_dishonest, s_first_wrong);
    } else {
        snprintf(t, sizeof t, "%u frames: every part that was not sent was right to stay", s_frames);
    }
    check(!s_dishonest, t);
    return s_hash;
}

static void check_looks(void)
{
    static look_table_t tab;
    for (int k = 0; k < LOOKS; k++) {
        look_make(tab, k);
        float worst = 0, last = -1;
        int down = 0;
        for (int v = 0; v <= LIGHT_MAX; v++) {
            const uint32_t c = look_rgb(tab, v);
            const float luma = 0.2126f * (float)(c >> 16) + 0.7152f * (float)(c >> 8 & 255) + 0.0722f * (float)(c & 255);
            if (last >= 0) {
                down |= luma < last - 0.75f;           /* a dither's mean may wobble by a rounding */
                worst = fmaxf(worst, luma - last);
            }
            last = luma;
        }
        char t[128];
        snprintf(t, sizeof t, "%s: brighter all the way up, the largest step %.1f of 255", look_name(k), worst);
        check(!down && worst < 3.0f, t);
    }
}

static void check_layout(void)
{
    char t[200];
    snprintf(t, sizeof t, "the golden section: demo %d of %d (%.3f), numbers %d and chart %d (%.3f), the column's upper %d of %d (%.3f)",
             DEMO_W, SCREEN_W, (double)DEMO_W / SCREEN_W, HUD_H, CHART_H, (double)HUD_H / CHART_H, UPPER_H, SCREEN_H,
             (double)UPPER_H / SCREEN_H);
    const double a = (double)DEMO_W / SCREEN_W, b = (double)HUD_H / CHART_H, c = (double)UPPER_H / SCREEN_H;
    check(fabs(a - 0.618) < 0.01 && fabs(b - 0.618) < 0.03 && fabs(c - 0.618) < 0.01, t);
    int small = 0;
    for (int k = 0; k < KEYS; k++) {
        int x, y;
        hud_key_middle(k, &x, &y);
        small |= hud_key_at(x - 16, y - 19) != k || hud_key_at(x + 16, y + 19) != k;   /* 33 x 39 at least: a fingertip */
    }
    check(!small, "every key is at least 33 x 39 pixels, 6 x 7 mm on the 2.8\" glass");
}

int main(int argc, char **argv)
{
    if (argc > 1) {
        s_dir = argv[1];
    }
    make_dir(s_dir);
    check_layout();
    check_looks();
    const uint32_t a = session();
    s_quiet = 1;
    const int before = s_fails;
    const uint32_t b = session();
    s_quiet = 0;
    check(a == b && s_fails == before, "the same session twice: the same pixels in every frame");
    if (s_fails) {
        printf("%d of %d checks FAIL\n", s_fails, s_checks);
        return 1;
    }
    printf("all %d checks pass, the shots in %s\n", s_checks, s_dir);
    return 0;
}
