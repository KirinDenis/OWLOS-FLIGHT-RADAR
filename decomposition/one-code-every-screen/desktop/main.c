/* the PC: the card of one board, built at that board's screen size (BUILD.BAT builds this once for every line of
 * boards.txt), its shots written as PNG files and each thing checked saying ok or FAIL. the run fails on a FAIL.
 *
 *   desktop.exe <board> <chip> <driver> <shots folder> <title>
 *
 * what it checks, on every board's screen:
 *   - the card comes out the same in 24, 16 and 7-row strips and whole: the boards draw it in strips of their own
 *   - every word is on the glass (on a round one inside the circle), and none lies over another
 *   - the BOOT card's words too, where the glass has one (not on paper)
 *   - on paper: the black step prints black, the white one white, and each step no darker than the one before
 * the shot shows what the glass shows: on a round screen the corners black, on paper the four greys as printed */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "card.h"
#include "paper.h"
#include "png.h"
#ifdef _WIN32
#include <direct.h>
#define make_dir(p) _mkdir(p)
#else
#include <sys/stat.h>
#define make_dir(p) mkdir((p), 0755)
#endif

static uint32_t s_ref[GFX_W * GFX_H];       /* the frame in one strip */
static uint32_t s_try[GFX_W * GFX_H];
static uint8_t  s_rgba[GFX_W * GFX_H * 4];
static uint8_t  s_paper[PAPER_STRIDE * GFX_H];
static const char *s_name;
static int s_bad, s_checks;

static void say(int ok, const char *what)
{
    printf("%s %s: %s\n", ok ? "ok  " : "FAIL", s_name, what);
    s_checks++;
    if (!ok) {
        s_bad++;
    }
}

static void draw(uint32_t *px, int rows)
{
    for (int y0 = 0; y0 < GFX_H; y0 += rows) {
        canvas_t cv = { px + y0 * GFX_W, y0, y0 + rows <= GFX_H ? rows : GFX_H - y0 };
        card_strip(&cv);
    }
}

static int on_glass(const card_box_t *b)
{
    if (b->x < 0 || b->y < 0 || b->x + b->w > GFX_W || b->y + b->h > GFX_H) {
        return 0;
    }
#if GFX_ROUND
    const float c = GFX_W * 0.5f, r = GFX_W * 0.5f - 3.0f;   /* inside the ring at the edge */
    const int xs[2] = { b->x, b->x + b->w }, ys[2] = { b->y, b->y + b->h };
    for (int i = 0; i < 2; i++) {
        for (int j = 0; j < 2; j++) {
            const float dx = (float)xs[i] - c, dy = (float)ys[j] - c;
            if (dx * dx + dy * dy > r * r) {
                return 0;
            }
        }
    }
#endif
    return 1;
}

static int over(const card_box_t *a, const card_box_t *b)
{
    return a->x < b->x + b->w && b->x < a->x + a->w && a->y < b->y + b->h && b->y < a->y + a->h;
}

/* this frame's words: on the glass, and apart */
static void check_words(const char *which)
{
    const card_box_t *b;
    const int n = card_words(&b);
    int off = -1, a = -1, c = -1;
    for (int i = 0; i < n && off < 0; i++) {
        if (!on_glass(&b[i])) {
            off = i;
        }
    }
    for (int i = 0; i < n && a < 0; i++) {
        for (int j = i + 1; j < n; j++) {
            if (b[i].layer == b[j].layer && over(&b[i], &b[j])) {
                a = i;
                c = j;
                break;
            }
        }
    }
    char line[160];
    if (off >= 0) {
        snprintf(line, sizeof line, "%s: word %d at %d,%d %dx%d is off the glass", which, off, b[off].x, b[off].y,
                 b[off].w, b[off].h);
    } else if (a >= 0) {
        snprintf(line, sizeof line, "%s: words %d and %d lie over each other", which, a, c);
    } else {
        snprintf(line, sizeof line, "%s: all %d words on the glass, none over another", which, n);
    }
    say(off < 0 && a < 0, line);
}

static void check_strips(const char *which)
{
    static const int ROWS[] = { 24, 16, 7 };
    draw(s_ref, GFX_H);
    int same = 1;
    for (int k = 0; k < 3; k++) {
        memset(s_try, 0x55, sizeof s_try);
        draw(s_try, ROWS[k]);
        if (memcmp(s_try, s_ref, sizeof s_ref) != 0) {
            same = 0;
        }
    }
    char line[160];
    snprintf(line, sizeof line, "%s: the same in 24, 16 and 7-row strips and whole", which);
    say(same, line);
}

/* the frame in s_ref as the glass shows it, into a PNG */
static void shot(const char *folder, const char *file)
{
#if GFX_PAPER
    const canvas_t cv = { s_ref, 0, GFX_H };
    paper_pack(&cv, s_paper);
    for (int y = 0; y < GFX_H; y++) {
        for (int x = 0; x < GFX_W; x++) {
            const int code = s_paper[y * PAPER_STRIDE + (x >> 2)] >> (6 - 2 * (x & 3)) & 3;
            uint8_t *o = s_rgba + (y * GFX_W + x) * 4;
            o[0] = o[1] = o[2] = (uint8_t)paper_grey(code);
            o[3] = 255;
        }
    }
#else
    const canvas_t cv = { s_ref, 0, GFX_H };
    gfx_rgba(&cv, s_rgba);
#if GFX_ROUND
    for (int y = 0; y < GFX_H; y++) {             /* the corners: no glass there */
        for (int x = 0; x < GFX_W; x++) {
            const float dx = x + 0.5f - GFX_W * 0.5f, dy = y + 0.5f - GFX_H * 0.5f;
            if (dx * dx + dy * dy > GFX_W * GFX_W * 0.25f) {
                uint8_t *o = s_rgba + (y * GFX_W + x) * 4;
                o[0] = o[1] = o[2] = 0;
            }
        }
    }
#endif
#endif
    char path[512];
    snprintf(path, sizeof path, "%s/%s.png", folder, file);
    if (!png_write(path, s_rgba, GFX_W, GFX_H)) {
        say(0, "a shot could not be written");
    }
}

#if GFX_PAPER
/* the card's eight grey steps, black to white (card.c), as paper.c prints them */
static void check_steps(void)
{
    static uint32_t row[GFX_W * 1];
    for (int x = 0; x < GFX_W; x++) {
        const int v = (x * 8 / GFX_W) * 255 / 7;
        row[x] = RGB(v, v, v);
    }
    const canvas_t cv = { row, 0, 1 };
    paper_pack(&cv, s_paper);
    int codes[8], rising = 1;
    for (int i = 0; i < 8; i++) {
        const int x = (2 * i + 1) * GFX_W / 16;
        codes[i] = s_paper[x >> 2] >> (6 - 2 * (x & 3)) & 3;
        if (i > 0 && codes[i] < codes[i - 1]) {
            rising = 0;
        }
    }
    char line[160];
    snprintf(line, sizeof line, "the steps print as %d %d %d %d %d %d %d %d: black first, white last, none darker than "
             "the one before", codes[0], codes[1], codes[2], codes[3], codes[4], codes[5], codes[6], codes[7]);
    say(codes[0] == 0 && codes[7] == 3 && rising, line);
}
#endif

int main(int argc, char **argv)
{
    if (argc < 6) {
        fprintf(stderr, "desktop.exe <board> <chip> <driver> <shots folder> <title>\n");
        return 2;
    }
    s_name = argv[1];
    const char *folder = argv[4];
    make_dir(folder);
    card_init(argv[5], argv[2], argv[3]);

    /* where a board writes the screen start-up it uses, the PC writes PC; it knows no frames a second either */
#if GFX_PAPER
    card_frame(1234, 1, "PC", 0);
#else
    card_frame(1234, -1, "PC", 0);
#endif
    check_strips("the card");
    check_words("the card");
    shot(folder, s_name);
#if GFX_PAPER
    check_steps();
#else
    /* the BOOT card with the longest name a driver here has, the 2.8"'s first; on a board only the 2.8" CYD and
     * the 5" show it, the boards with more than one screen start-up */
    card_frame(1234, -1, "ILI9341 V2", 5200);
    check_strips("with the BOOT card");
    check_words("with the BOOT card");
    char file[128];
    snprintf(file, sizeof file, "%s-boot", s_name);
    shot(folder, file);
#endif
    return s_bad ? 1 : 0;
}
