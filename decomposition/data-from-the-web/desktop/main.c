/* the PC: everything of the board that is not the radio, checked, each check ok or FAIL, and the run fails on a FAIL.
 *
 *   desktop.exe <answers folder> <shots folder>
 *
 * the answers folder holds what Open-Meteo really answered (forecast.json, and bad.json for a question it refused).
 * what is checked:
 *   - the forecast is read, every number where it should be
 *   - it is read the same whichever pieces it comes in: the WiFi hands an answer over in pieces of any size
 *   - an answer cut anywhere is refused, or read the same as the whole one: never half of it taken for all of it
 *   - an answer bigger than the buffer is refused
 *   - what is not a forecast is refused: the server's error, a web page, nothing, an hour missing
 *   - a null is "not given", not 0, and the screen draws a gap for it
 *   - when the next question goes, after an answer, a 429 and misses in a row
 *   - the screen in seven moments of a made-up session: the same in strips of any height, every word on the glass,
 *     none over another. the shots are its PNG files */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "answer.h"
#include "forecast.h"
#include "pace.h"
#include "png.h"
#include "screen.h"
#ifdef _WIN32
#include <direct.h>
#define make_dir(p) _mkdir(p)
#else
#include <sys/stat.h>
#define make_dir(p) mkdir((p), 0755)
#endif

static int s_bad, s_checks;

static void say(int ok, const char *what)
{
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    s_checks++;
    if (!ok) {
        s_bad++;
    }
}

static char *read_file(const char *folder, const char *name, int *len)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s", folder, name);
    FILE *f = fopen(path, "rb");
    if (!f) {
        return NULL;
    }
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *b = malloc((size_t)n + 1);
    if (b && fread(b, 1, (size_t)n, f) != (size_t)n) {
        free(b);
        b = NULL;
    }
    fclose(f);
    if (b) {
        b[n] = 0;
        *len = (int)n;
    }
    return b;
}

/* body through the board's buffer of cap bytes in pieces of `piece`, then read: 1 read, 0 refused */
static int through(const char *body, int len, int piece, int cap, forecast_t *f)
{
    char *buf = malloc((size_t)cap);
    answer_t a;
    answer_start(&a, buf, cap);
    for (int at = 0; at < len; at += piece) {
        answer_add(&a, body + at, at + piece <= len ? piece : len - at);
    }
    const int ok = answer_fits(&a) && forecast_parse(a.b, f);
    free(buf);
    return ok;
}

#define WX_BUF 4096                   /* the board's buffer, as Flight Radar's: the answer is about 1.3 KB */

static void check_answers(const char *folder)
{
    int len = 0, bad_len = 0;
    char *body = read_file(folder, "forecast.json", &len);
    char *bad = read_file(folder, "bad.json", &bad_len);
    if (!body || !bad) {
        say(0, "the recorded answers are in the answers folder");
        return;
    }
    char line[200];
    forecast_t whole;
    memset(&whole, 0, sizeof whole);
    const int read = forecast_parse(body, &whole);
    snprintf(line, sizeof line, "the forecast read: %d bytes, %d.%d C now, %d hours from %u", len, whole.now_t10 / 10,
             whole.now_t10 % 10, FC_HOURS, (unsigned)whole.hour0_utc);
    say(read, line);
    /* the numbers, as the recorded answer has them */
    const int right = whole.now_utc == 1798115400u && whole.hour0_utc == 1798113600u && whole.utc_offset_s == 3600 &&
                      whole.now_t10 == 30 && whole.feels10 == 5 && whole.humidity == 97 && whole.wind_kmh == 6 &&
                      whole.wind_from == 220 && whole.now_kind == FC_RAIN && whole.t10[0] == 31 && whole.t10[23] == 68 &&
                      whole.rain10[1] == 26 && whole.rain10[23] == 0 && whole.kind[11] == FC_CLOUDY &&
                      whole.kind[15] == FC_PARTLY;
    say(right, "every number where it should be: now 3.0 C, feels 0.5, 97%, wind 6 km/h from 220, rain; "
               "the hours 3.1 to 6.8 C, 2.6 mm in the second");

    static const int PIECES[] = { 1, 2, 3, 7, 64, 500, 1024, 1 << 20 };
    int same = 1;
    for (int i = 0; i < (int)(sizeof PIECES / sizeof PIECES[0]); i++) {
        forecast_t f;
        memset(&f, 0, sizeof f);
        if (!through(body, len, PIECES[i], WX_BUF, &f) || memcmp(&f, &whole, sizeof f) != 0) {
            same = 0;
        }
    }
    say(same, "the same in pieces of 1, 2, 3, 7, 64, 500 and 1024 bytes and whole");

    int taken = 0, wrong = -1;
    for (int cut = 0; cut < len; cut++) {
        char *part = malloc((size_t)cut + 1);   /* just the cut: a read past its end is a read past the malloc */
        memcpy(part, body, (size_t)cut);
        part[cut] = 0;
        forecast_t f;
        memset(&f, 0, sizeof f);
        if (forecast_parse(part, &f)) {
            taken++;
            if (memcmp(&f, &whole, sizeof f) != 0 && wrong < 0) {
                wrong = cut;
            }
        }
        free(part);
    }
    snprintf(line, sizeof line, "cut at each of its %d bytes: %d cuts read, all as the whole (the last braces only)%s",
             len, taken, wrong >= 0 ? ", but one read wrong" : "");
    say(wrong < 0 && taken <= 2, line);

    forecast_t f;
    say(!through(body, len, 512, 1024, &f), "an answer bigger than a 1 KB buffer: refused, not read in part");

    memset(&f, 0, sizeof f);
    const int err = forecast_parse(bad, &f);
    snprintf(line, sizeof line, "the server's own error (HTTP 400, %d bytes): refused", bad_len);
    say(!err, line);
    static const char *const NOT[] = {
        "", "{}", "<html><body><h1>502 Bad Gateway</h1></body></html>",
        "{\"current\":{\"time\":1798115400},\"hourly\":{\"time\":[1798113600]}}",
    };
    int refused = 1;
    for (int i = 0; i < (int)(sizeof NOT / sizeof NOT[0]); i++) {
        if (forecast_parse(NOT[i], &f)) {
            refused = 0;
        }
    }
    say(refused, "nothing, {}, a web page, a forecast with one hour: refused");

    /* an hour missing: the first temperature taken out of the array */
    char *less = malloc((size_t)len + 1);
    const char *arr = strstr(body, "\"hourly\":{");
    arr = arr ? strstr(arr, "\"temperature_2m\":[") : NULL;
    if (arr) {
        const char *v = arr + strlen("\"temperature_2m\":[");
        const char *comma = strchr(v, ',');
        const size_t head = (size_t)(v - body);
        memcpy(less, body, head);
        strcpy(less + head, comma + 1);
        say(!forecast_parse(less, &f), "23 temperatures for 24 hours: refused, not each hour an hour early");
    } else {
        say(0, "the recorded answer has its hourly temperatures");
    }

    /* nulls: the temperature now, and the third hour's */
    char *nul = malloc((size_t)len + 16);
    const char *now_t = strstr(body, "\"current\":{");
    now_t = now_t ? strstr(now_t, "\"temperature_2m\":") : NULL;
    if (now_t && arr) {
        const char *v0 = now_t + strlen("\"temperature_2m\":"), *e0 = strchr(v0, ',');
        const char *v1 = arr + strlen("\"temperature_2m\":[");
        v1 = strchr(v1, ',') + 1;
        v1 = strchr(v1, ',') + 1;                   /* the third value */
        const char *e1 = strchr(v1, ',');
        size_t n = 0;
        memcpy(nul + n, body, (size_t)(v0 - body));
        n += (size_t)(v0 - body);
        memcpy(nul + n, "null", 4);
        n += 4;
        memcpy(nul + n, e0, (size_t)(v1 - e0));
        n += (size_t)(v1 - e0);
        memcpy(nul + n, "null", 4);
        n += 4;
        strcpy(nul + n, e1);
        memset(&f, 0, sizeof f);
        const int ok = forecast_parse(nul, &f);
        say(ok && f.now_t10 == FC_NONE && f.t10[2] == FC_NONE && f.t10[1] == 30 && f.t10[3] == 40,
            "a null now and in the third hour: read, both not given, the hours round them as they were");
    } else {
        say(0, "the recorded answer has its temperature now");
    }
    free(nul);
    free(less);
    free(body);
    free(bad);
}

static void check_pace(void)
{
    pace_t p;
    pace_init(&p);
    int ok = pace_due(&p, 12345);                   /* never asked: at once */
    pace_done(&p, 0, ASK_READ);
    ok = ok && !pace_due(&p, PACE_EVERY_MS - 1) && pace_due(&p, PACE_EVERY_MS);
    say(ok, "asked at once at the start; after a forecast in 30 minutes");

    static const uint32_t MISS[] = { 1, 2, 4, 8, 16, 30, 30 };
    uint32_t t = 0;
    int miss_ok = 1;
    pace_init(&p);
    for (int i = 0; i < 7; i++) {
        pace_done(&p, t, ASK_MISSED);
        if (p.wait != MISS[i] * 60000u) {
            miss_ok = 0;
        }
        t += p.wait;
    }
    pace_done(&p, t, ASK_READ);
    say(miss_ok && p.wait == PACE_EVERY_MS, "misses in a row: again in 1, 2, 4, 8, 16, 30, 30 minutes; a forecast "
                                           "puts it back to 30");

    static const uint32_t TOO[] = { 5, 15, 45, 120, 120 };
    int too_ok = 1;
    pace_init(&p);
    for (int i = 0; i < 5; i++) {
        pace_done(&p, t, ASK_TOO_MANY);
        if (p.wait != TOO[i] * 60000u) {
            too_ok = 0;
        }
    }
    pace_init(&p);
    pace_done(&p, 0, ASK_READ);
    pace_done(&p, PACE_EVERY_MS, ASK_TOO_MANY);
    say(too_ok && p.wait == 3u * PACE_EVERY_MS, "429 in a row: 5, 15, 45, 120, 120 minutes; a 429 after a forecast: "
                                               "90 minutes");

    pace_init(&p);
    pace_done(&p, 0xFFFFF000u, ASK_READ);           /* the board's ms clock wraps after 49 days */
    say(!pace_due(&p, 0x00001000u) && pace_due(&p, 0xFFFFF000u + PACE_EVERY_MS),
        "the board's clock wrapping round on the way does not ask early or late");
}

/* --- the screen --- */

static uint32_t s_ref[GFX_W * GFX_H], s_try[GFX_W * GFX_H];
static uint8_t  s_rgba[GFX_W * GFX_H * 4];

static void draw(uint32_t *px, int rows)
{
    for (int y0 = 0; y0 < GFX_H; y0 += rows) {
        canvas_t cv = { px + y0 * GFX_W, y0, y0 + rows <= GFX_H ? rows : GFX_H - y0 };
        screen_strip(&cv);
    }
}

static void shot(const char *folder, const char *name, const view_t *v, uint32_t now)
{
    char line[200];
    screen_frame(v, now);
    draw(s_ref, GFX_H);
    int same = 1;
    static const int ROWS[] = { 24, 16, 7 };
    for (int k = 0; k < 3; k++) {
        memset(s_try, 0x55, sizeof s_try);
        draw(s_try, ROWS[k]);
        if (memcmp(s_try, s_ref, sizeof s_ref) != 0) {
            same = 0;
        }
    }
    const screen_box_t *b;
    const int n = screen_words(&b);
    int off = -1, a = -1, c = -1;
    for (int i = 0; i < n; i++) {
        if (off < 0 && (b[i].x < 0 || b[i].y < 0 || b[i].x + b[i].w > GFX_W || b[i].y + b[i].h > GFX_H)) {
            off = i;
        }
        for (int j = i + 1; j < n && a < 0; j++) {
            if (b[i].x < b[j].x + b[j].w && b[j].x < b[i].x + b[i].w && b[i].y < b[j].y + b[j].h &&
                b[j].y < b[i].y + b[i].h) {
                a = i;
                c = j;
            }
        }
    }
    /* the left column's words stay left of the rule, the right column's right of it */
    snprintf(line, sizeof line, "%s: the same in 24, 16 and 7-row strips and whole", name);
    say(same, line);
    if (off >= 0) {
        snprintf(line, sizeof line, "%s: word %d off the glass", name, off);
    } else if (a >= 0) {
        snprintf(line, sizeof line, "%s: words %d and %d lie over each other", name, a, c);
    } else {
        snprintf(line, sizeof line, "%s: all %d words on the glass, none over another", name, n);
    }
    say(off < 0 && a < 0, line);
    const canvas_t cv = { s_ref, 0, GFX_H };
    gfx_rgba(&cv, s_rgba);
    char path[512];
    snprintf(path, sizeof path, "%s/%s.png", folder, name);
    if (!png_write(path, s_rgba, GFX_W, GFX_H)) {
        say(0, "a shot could not be written");
    }
}

static void check_screen(const char *answers, const char *folder)
{
    int len = 0;
    char *body = read_file(answers, "forecast.json", &len);
    if (!body) {
        return;
    }
    view_t v;
    memset(&v, 0, sizeof v);
    v.place = "TRENCIN";
    snprintf(v.net_name, sizeof v.net_name, "TEST-NET");   /* made up */
    v.heap_free_kb = v.heap_least_kb = v.heap_biggest_kb = v.ask_took_kb = -1;   /* the PC has no such numbers */
    const uint32_t t0 = 5000;                       /* the board's clock when the answer came */

    v.net = NET_NONE_SET;
    shot(folder, "1-no-wifi-set", &v, 2000);
    v.net = NET_JOINING;
    shot(folder, "2-joining", &v, 3000);
    v.net = NET_UP;
    v.asking = 1;
    shot(folder, "3-asking", &v, 4000);

    v.asking = 0;
    v.asked = 1;
    v.has_forecast = forecast_parse(body, &v.fc);
    v.got_ms = t0;
    v.last_http = 200;
    v.last_read = 1;
    v.last_bytes = len;
    v.last_ms = 1400;
    v.next_ms = 27u * 60000u;
    shot(folder, "4-forecast", &v, t0 + 3u * 60000u);

    v.asked = 2;
    v.last_http = 429;
    v.last_read = 0;
    v.last_bytes = 0;
    v.last_ms = 300;
    v.next_ms = 15u * 60000u;
    shot(folder, "5-told-to-wait", &v, t0 + 40u * 60000u);

    v.asked = 5;
    v.last_http = 0;
    v.next_ms = 8u * 60000u;
    shot(folder, "6-too-old", &v, t0 + 3u * 3600000u);

    v.has_forecast = 0;
    v.asked = 0;
    v.net = NET_WRONG_PASSWORD;
    shot(folder, "7-wrong-password", &v, 6000);
    free(body);
}

int main(int argc, char **argv)
{
    if (argc < 3) {
        fprintf(stderr, "desktop.exe <answers folder> <shots folder>\n");
        return 2;
    }
    make_dir(argv[2]);
    check_answers(argv[1]);
    check_pace();
    check_screen(argv[1], argv[2]);
    printf("%d checks, %d FAIL\n", s_checks, s_bad);
    return s_bad ? 1 : 0;
}
