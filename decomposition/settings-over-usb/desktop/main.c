/* the board's console on a PC, and every hard line it has to take: the core/ files as they are, with a pretend
 * cable (port_say keeps what the board says) and core/kv_mem.c for NVS (in memory, with NVS's rules). each check
 * prints ok or FAIL, and the run fails when one does */
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "console.h"
#include "json.h"
#include "kv.h"
#include "kv_mem.h"
#include "line.h"
#include "port.h"
#include "settings.h"

/* ---- the pretend cable: what the board said, line by line ---- */

#define SAID_MAX 4096
static char *s_said[SAID_MAX];
static int s_nsaid;

void port_say(const char *line)
{
    if (s_nsaid < SAID_MAX) {
        s_said[s_nsaid] = malloc(strlen(line) + 1);
        strcpy(s_said[s_nsaid], line);
        s_nsaid++;
    }
}

const char *port_build(void)
{
    return "pc";
}

void port_mac(char out[13])
{
    strcpy(out, "aa0000000001");                       /* made up, and looks it */
}

static char s_wifi_ssid[33], s_wifi_pass[64];
static int s_wifi_calls;

void port_wifi(const char *ssid, const char *pass)
{
    strcpy(s_wifi_ssid, ssid);
    strcpy(s_wifi_pass, pass);
    s_wifi_calls++;
}

const char *port_wifi_state(char *ip, size_t cap)
{
    (void)cap;
    ip[0] = 0;
    return s_wifi_ssid[0] ? "joining" : "off";
}

/* ---- feeding lines, as a port's task does ---- */

static line_t s_line;

static void feed_bytes(const char *b, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        line_take(&s_line, (unsigned char)b[i], console_line);
    }
}

static void feed(const char *text)
{
    feed_bytes(text, strlen(text));
}

/* what the board said since mark */
static int since(int mark)
{
    return s_nsaid - mark;
}

static const char *last(void)
{
    return s_nsaid ? s_said[s_nsaid - 1] : "";
}

/* the CFG line of a GET: its JSON, or "" */
static const char *cfg(void)
{
    feed("\nOWLOS GET\n");
    return !strncmp(last(), "OWLOS CFG ", 10) ? last() + 10 : "";
}

static double cfg_num(const char *key)
{
    double v = NAN;
    json_num(cfg(), key, &v);
    return v;
}

static const char *cfg_str(const char *key)
{
    static char v[256];
    if (json_str(cfg(), key, v, (int)sizeof v) != 1) {
        strcpy(v, "(none)");
    }
    return v;
}

static int s_checks, s_failed;

static void check(int ok, const char *what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
    }
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
}

/* a SET, and 1 when the answer was OK */
static int set_ok(const char *json)
{
    char line[1200];
    snprintf(line, sizeof line, "\nOWLOS SET %s\n", json);
    int mark = s_nsaid;
    feed(line);
    return since(mark) == 1 && !strcmp(last(), "OWLOS OK");
}

/* a SET, and 1 when the answer was one ERR that starts with why */
static int set_err(const char *json, const char *why)
{
    char line[1200], want[200];
    snprintf(line, sizeof line, "\nOWLOS SET %s\n", json);
    snprintf(want, sizeof want, "OWLOS ERR %s", why);
    int mark = s_nsaid;
    feed(line);
    return since(mark) == 1 && !strncmp(last(), want, strlen(want));
}

static int nowhere_said(const char *secret)
{
    for (int i = 0; i < s_nsaid; i++) {
        if (strstr(s_said[i], secret)) {
            return 0;
        }
    }
    return 1;
}

/* the settings hold what a SET could ever let in */
static int sound(const settings_t *s)
{
    size_t pl = strlen(s->sec.pass);
    return s->cfg.lat >= -90 && s->cfg.lat <= 90 && s->cfg.lon >= -180 && s->cfg.lon <= 180 && s->cfg.theme <= 3 &&
           s->cfg.units <= 1 && s->cfg.bright <= 4 && settings_every_ok(s->every) && s->cfg.name[0] &&
           strlen(s->cfg.name) < sizeof s->cfg.name && strlen(s->sec.ssid) < sizeof s->sec.ssid &&
           (pl == 0 || (pl >= 8 && pl < sizeof s->sec.pass)) && (s->sec.ssid[0] || !pl);
}

static void fuzz(void)
{
    static const char *const BITS[] = {
        "OWLOS SET ", "OWLOS SET ", "OWLOS GET", "{", "}", "[", "]", "\"", "\\", "\\u", "\\ud834", "\\udd1e", "d8",
        "00", ":", ",", " ", "-", "0", "7", "91", "1e999", "0x10", "NaN", "1.5", "\"name\"", "\"lat\"", "\"lon\"",
        "\"theme\"", "\"every\"", "\"ssid\"", "\"pass\"", "\"bright\"", "\"units\"", "\"OWL-TEST\"", "\"\"",
        "\"owls-fly-at-night\"", "\xc3\xa9", "\x01", "OWLOS ", "\r",
    };
    /* and SETs made of real fields, each with a value that is fine or not: most of these are whole, many taken */
    static const char *const KEYS[] = { "name", "lat", "lon", "theme", "units", "bright", "every", "ssid", "pass" };
    static const char *const VALUES[] = {
        "0", "1", "3", "4", "-1", "60", "7", "89.99999", "-180", "180.00001", "1.5", "NaN", "\"\"", "\"OWL-TEST\"",
        "\"owls-fly-at-night\"", "\"short\"", "\"\\u00e9\\u00e9\\u00e9\\u00e9\\u00e9\\u00e9\\u00e9\\u00e9\\u00e9\\u00e9"
        "\\u00e9\\u00e9\"", "\"\\ud834\\udd1e\"", "\"a\\\"b\"", "\"xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx\"", "true",
        "null", "[1]",
    };
    uint32_t r = 12345;
    int sets = 0, answered = 0, taken = 0, held = 1;
    for (int k = 0; k < 20000; k++) {
        char line[1100] = "";
        r = r * 1103515245u + 12345u;                  /* the same numbers every run: a failure can be run again */
        if ((r >> 8) % 3 == 0) {
            int parts = 1 + (int)((r >> 16) % 24);
            for (int p = 0; p < parts; p++) {
                r = r * 1103515245u + 12345u;
                const char *b = BITS[(r >> 8) % (sizeof BITS / sizeof BITS[0])];
                if (strlen(line) + strlen(b) < sizeof line - 2) {
                    strcat(line, b);
                }
            }
        } else {
            strcpy(line, "OWLOS SET {");
            int fields = 1 + (int)((r >> 16) % 3);
            for (int f = 0; f < fields; f++) {
                r = r * 1103515245u + 12345u;
                char one[200];
                snprintf(one, sizeof one, "%s\"%s\":%s", f ? "," : "", KEYS[(r >> 8) % 9],
                         VALUES[(r >> 16) % (sizeof VALUES / sizeof VALUES[0])]);
                strcat(line, one);
            }
            strcat(line, "}");
        }
        int mark = s_nsaid;
        feed("\n");
        feed(line);
        feed("\n");
        const char *at = strstr(line, "OWLOS ");
        int whole_line = !strchr(line, '\r') && strlen(line) <= CONSOLE_LINE_MAX;   /* as line_take passes it on */
        if (at && !strncmp(at, "OWLOS SET ", 10) && whole_line) {
            sets++;
            if (since(mark) == 1 && (!strcmp(last(), "OWLOS OK") || !strncmp(last(), "OWLOS ERR ", 10))) {
                answered++;
            }
            if (since(mark) == 1 && !strcmp(last(), "OWLOS OK")) {
                taken++;                               /* some must be taken, or the check below proves little */
            }
        }
        held = held && sound(console_settings());
        if (s_nsaid > SAID_MAX - 16) {                 /* the pretend cable keeps only so much */
            for (int i = 0; i < s_nsaid; i++) {
                free(s_said[i]);
            }
            s_nsaid = 0;
        }
    }
    char what[120];
    snprintf(what, sizeof what, "20000 random lines: each of the %d SETs answered by one OK or ERR (%d taken)",
             sets, taken);
    check(sets > 10000 && taken > 1000 && answered == sets, what);
    check(held, "and the settings never held a value a SET may not let in");
}

int main(void)
{
    char big[2000];
    const char *pass = "owls-fly-at-night";

    console_init();
    console_ready();
    check(!strcmp(last(), "OWLOS READY settings-over-usb 0.1 pc aa0000000001"),
          "power on: READY with the firmware's name, its version, the build and the MAC");

    int mark = s_nsaid;
    feed("\nOWLOS HELLO\n");
    check(since(mark) == 1 && !strncmp(last(), "OWLOS READY ", 12), "HELLO: READY again");

    check(json_whole(cfg()), "GET: one whole JSON object after OWLOS CFG");
    check(!strcmp(cfg_str("name"), "owl") && cfg_num("bright") == 2 && cfg_num("every") == 10 &&
          strstr(cfg(), "\"pass_kept\":false") && !strcmp(cfg_str("wifi"), "off"),
          "a new board says its defaults");

    check(set_ok("{\"name\":\"Kitchen\",\"bright\":4}") && !strcmp(cfg_str("name"), "Kitchen") &&
          cfg_num("bright") == 4 && cfg_num("theme") == 0, "SET takes what it has and keeps the rest as it was");

    check(set_ok("{\"name\":\"Sm\\u00f6r \\ud834\\udd1e\"}") && !strcmp(cfg_str("name"), "Sm\xc3\xb6r \xf0\x9d\x84\x9e"),
          "a letter written as its number, and a pair past 65536, come back as UTF-8");

    check(set_ok("{\"name\":\"a\\\"b\\\\c\\td\\u0001e\"}") && !strcmp(cfg_str("name"), "a\"b\\c\td\x01" "e"),
          "quotes, a backslash and control letters go out in CFG and read back the same");

    check(set_err("{\"ssid\":\"OWL-TEST\",\"pass\":\"owls-fl", "the settings came cut short") &&
          !strcmp(cfg_str("ssid"), ""), "a SET cut short inside the password: refused, nothing of it kept");
    check(set_err("{\"lat\":48.1", "the settings came cut short"), "a SET cut short after a number: refused");

    check(set_err("{\"name\":\"Moved\",\"lat\":91}", "home is not on Earth") && strcmp(cfg_str("name"), "Moved"),
          "a home not on Earth: refused, and the name sent with it not taken either");
    check(set_err("{\"lat\":NaN}", "home") && set_err("{\"lat\":-}", "home") && set_err("{\"lat\":0x10}", "home") &&
          set_err("{\"lon\":1e999}", "home") && set_err("{\"lat\":\"48\"}", "home") && cfg_num("lat") == 0,
          "NaN, a minus alone, hex, infinity and a number as text are not a place");
    check(set_ok("{\"lat\":-33.86882,\"lon\":151.20930}") && fabs(cfg_num("lat") + 33.86882) < 1e-4 &&
          fabs(cfg_num("lon") - 151.2093) < 1e-4, "a home on Earth is taken, to five places");

    check(set_err("{\"theme\":4}", "theme") && set_err("{\"units\":2}", "units") &&
          set_err("{\"bright\":1.5}", "bright") && set_err("{\"every\":7}", "every") &&
          set_err("{\"every\":1e9}", "every"), "each setting refuses what is not one of its values");
    check(set_ok("{\"every\":60}") && cfg_num("every") == 60, "every takes one of its steps");

    check(set_err("{\"ssid\":\"OWL-TEST\",\"pass\":\"short\"}", "pass") && !strcmp(cfg_str("ssid"), ""),
          "a password under 8 bytes: refused, the network sent with it not taken");
    check(set_err("{\"ssid\":\"xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx\"}", "ssid"), "a network name of 33 bytes: refused");
    check(set_err("{\"ssid\":\"\\u00e9\\u00e9\\u00e9\\u00e9\\u00e9\\u00e9\\u00e9\\u00e9\\u00e9\\u00e9"
                  "\\u00e9\\u00e9\\u00e9\\u00e9\\u00e9\\u00e9\\u00e9\"}", "ssid"),
          "a network name that would be cut inside a letter: refused, not cut");
    check(set_err("{\"pass\":\"owls-fly-at-night\"}", "a password needs a network"), "a password with no network: refused");

    int calls = s_wifi_calls;
    check(set_ok("{\"ssid\":\"OWL-TEST\",\"pass\":\"owls-fly-at-night\"}") && s_wifi_calls == calls + 1 &&
          !strcmp(s_wifi_ssid, "OWL-TEST") && !strcmp(s_wifi_pass, pass) && strstr(cfg(), "\"pass_kept\":true") &&
          !strcmp(cfg_str("wifi"), "joining"), "a network and its password: kept, and the WiFi told to join it");
    calls = s_wifi_calls;
    check(set_ok("{\"name\":\"Hall\"}") && s_wifi_calls == calls, "a SET without the WiFi does not restart the WiFi");
    check(!json_has(cfg(), "pass") && nowhere_said(pass), "the password is in no line the board said");
    int clean = 1;
    for (size_t i = 0; i < sizeof s_line.buf; i++) {
        clean = clean && s_line.buf[i] == 0;
    }
    check(clean, "and the line it came in is wiped once it is done");

    static const char junk[] = "\x13\xfe\x00\x7f" "junkOWLOS GET\n";
    mark = s_nsaid;
    feed_bytes(junk, sizeof junk - 1);
    check(since(mark) == 1 && !strncmp(last(), "OWLOS CFG ", 10), "the junk of a restart in front of a command: skipped");
    mark = s_nsaid;
    feed("\r\n\r\n\nOWLOS HELLO\r\n");
    check(since(mark) == 1 && !strncmp(last(), "OWLOS READY ", 12), "empty lines and CR LF: one answer, the right one");
    mark = s_nsaid;
    feed("I (312) wifi: a line of the log\nOWLOS PING\nowlos get\n");
    check(since(mark) == 0, "a line that is not a command gets no answer");

    memset(big, 'x', sizeof big);
    strcpy(big + 1100, " OWLOS SET {\"name\":\"Hidden\"}\n");
    mark = s_nsaid;
    feed(big);
    check(since(mark) == 1 && !strncmp(last(), "OWLOS ERR a line longer", 23) && strcmp(cfg_str("name"), "Hidden"),
          "a line too long: one ERR, and a SET at its end is not run");
    mark = s_nsaid;
    feed("OWLOS HELLO\n");
    check(since(mark) == 1, "and the line after it is a line again");

    {
        settings_t t;
        settings_defaults(&t);
        memset(t.cfg.name, 1, 23);                     /* 23 control letters: 138 bytes as \u0001 each */
        memset(t.sec.ssid, '"', 32);
        static char out[CONSOLE_LINE_MAX + 1];
        check(settings_json(&t, "joining", "", out, sizeof out - 10) && json_whole(out) && strlen(out) < 400,
              "the longest name and network still make one whole CFG line, well inside a line");
    }

    /* the store: a restart, an older version's blob, a newer version's, a value it does not know, a broken flash */
    const char *had = cfg();
    char before[CONSOLE_LINE_MAX + 1];
    strcpy(before, had);
    console_init();
    check(!strcmp(cfg(), before), "a restart: every setting read back from the store");

    cfg_t v1;
    memset(&v1, 0, sizeof v1);
    v1.version = 1;
    v1.theme = 3;
    v1.lat = 10.5f;
    strcpy(v1.name, "Old");
    kv_set_blob("cfg", &v1, offsetof(cfg_t, bright));  /* version 1: the 36 bytes up to bright */
    console_init();
    check(!strcmp(cfg_str("name"), "Old") && cfg_num("theme") == 3 && cfg_num("lat") == 10.5 && cfg_num("bright") == 2,
          "a version 1 blob: read over the defaults, bright gets its default");
    check(!strcmp(cfg_str("ssid"), "OWL-TEST") && cfg_num("every") == 60, "and the keys beside it are kept");

    unsigned char v3[48];
    memset(v3, 0, sizeof v3);
    v3[0] = 3;                                         /* a version 3 from a newer firmware, flashed back over */
    kv_set_blob("cfg", v3, sizeof v3);
    console_init();
    check(!strcmp(cfg_str("name"), "owl") && !strcmp(cfg_str("ssid"), "OWL-TEST") &&
          strstr(cfg(), "\"pass_kept\":true") && !strcmp(s_wifi_ssid, "OWL-TEST"),
          "a newer blob it cannot read: the defaults, but the WiFi stays and is joined");

    cfg_t odd;
    memset(&odd, 0, sizeof odd);
    odd.version = CFG_VERSION;
    odd.theme = 9;
    odd.bright = 200;
    odd.lat = NAN;
    strcpy(odd.name, "Odd");
    kv_set_blob("cfg", &odd, sizeof odd);
    console_init();
    check(!strcmp(cfg_str("name"), "Odd") && cfg_num("theme") == 0 && cfg_num("bright") == 2 && cfg_num("lat") == 0,
          "a kept value it does not know (a theme 9, a NaN home): back to the default, the rest kept");

    kv_mem_fail(1);
    check(set_err("{\"name\":\"Lost\"}", "the settings could not be kept") && !strcmp(cfg_str("name"), "Odd"),
          "a flash that does not take it: ERR, and the board goes on with what it had");
    kv_mem_fail(0);
    kv_mem_clear();
    console_init();
    check(!strcmp(cfg_str("name"), "owl") && !strcmp(cfg_str("ssid"), ""), "an erased flash: a new board again");

    fuzz();

    if (s_failed) {
        printf("%d of %d checks FAIL\n", s_failed, s_checks);
        return 1;
    }
    printf("all %d checks pass\n", s_checks);
    return 0;
}
