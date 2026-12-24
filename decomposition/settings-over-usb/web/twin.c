/* the board in the page: core/ as the board runs it, built for WebAssembly. what a board has and a page has not
 * (a cable, a flash, a WiFi, a MAC) is pretended here; the console, the settings and the store are the board's own
 * code, so the page talks to the twin exactly as to a board, and a page that works with the twin works with a board */
#include <emscripten.h>
#include <stdio.h>
#include <string.h>
#include "console.h"
#include "kv_mem.h"
#include "line.h"
#include "port.h"

/* the board's bytes, as a cable carries them: the page's pretend port puts them in its stream */
EM_JS(void, js_say, (const char *p, int n), {
    Module.onBytes(HEAPU8.slice(p, p + n));
});

void port_say(const char *line)
{
    static char out[CONSOLE_LINE_MAX + 3];
    int n = snprintf(out, sizeof out, "%s\r\n", line); /* CR LF, as the IDF's console writes a line */
    js_say(out, n < (int)sizeof out ? n : (int)sizeof out - 1);
}

const char *port_build(void)
{
    return "twin";
}

void port_mac(char out[13])
{
    strcpy(out, "aa0000000001");                       /* made up, and looks it */
}

/* ---- the twin's WiFi: two pretend networks, and every other name is not found ---- */

static const struct {
    const char *ssid, *pass;
} NETS[] = {
    { "OWL-TEST", "owls-fly-at-night" },
    { "OWL-OPEN", "" },
};

static double s_now;                                   /* ms, from the page's clock */
static double s_due;                                   /* when the WiFi's next news is due, 0 none */
static int s_reason;                                   /* what joining ends in: 0 up, else the reason it goes down */
static const char *s_state = "off";

void port_wifi(const char *ssid, const char *pass)
{
    s_due = 0;
    if (!ssid[0]) {
        s_state = "off";
        console_wifi("OFF", NULL);
        return;
    }
    s_reason = 201;                                    /* NO_AP_FOUND, as a board says for a name it cannot see */
    for (size_t i = 0; i < sizeof NETS / sizeof NETS[0]; i++) {
        if (!strcmp(ssid, NETS[i].ssid)) {
            s_reason = strcmp(pass, NETS[i].pass) ? 15 : 0;   /* 15: the four-way handshake failed, a wrong password */
        }
    }
    s_state = "joining";
    s_due = s_now + 1500;                              /* a board takes a second or two */
    console_wifi("JOINING", NULL);
}

const char *port_wifi_state(char *ip, size_t cap)
{
    snprintf(ip, cap, "%s", strcmp(s_state, "up") ? "" : "192.168.4.20");
    return s_state;
}

/* ---- what the page calls ---- */

static line_t s_line;
static unsigned char s_in[256];

static void power_on(void)
{
    memset(&s_line, 0, sizeof s_line);
    port_say("I (24) boot: the twin, a pretend board in this page: its flash is the page's memory");
    console_init();
    const settings_t *s = console_settings();
    char line[160];
    snprintf(line, sizeof line, "I (31) settings: \"%s\", network \"%s\", %s", s->cfg.name, s->sec.ssid,
             s->sec.pass[0] ? "a password kept" : "no password");
    port_say(line);
    console_ready();
}

EMSCRIPTEN_KEEPALIVE void twin_start(double now)
{
    s_now = now;
    power_on();
}

/* the power out and in: what was kept stays, the rest starts again */
EMSCRIPTEN_KEEPALIVE void twin_restart(double now)
{
    s_now = now;
    s_due = 0;
    s_state = "off";
    power_on();
}

/* an erased flash, then the power on: a new board */
EMSCRIPTEN_KEEPALIVE void twin_erase(double now)
{
    kv_mem_clear();
    twin_restart(now);
}

/* where the page puts the bytes it sends, 256 at a time */
EMSCRIPTEN_KEEPALIVE unsigned char *twin_buf(void)
{
    return s_in;
}

EMSCRIPTEN_KEEPALIVE void twin_bytes(int n)
{
    for (int i = 0; i < n && i < (int)sizeof s_in; i++) {
        line_take(&s_line, s_in[i], console_line);
    }
    line_wipe(s_in, sizeof s_in);
}

/* the page's clock, every 100 ms: the WiFi's news when it is due */
EMSCRIPTEN_KEEPALIVE void twin_tick(double now)
{
    s_now = now;
    if (!s_due || now < s_due) {
        return;
    }
    if (!strcmp(s_state, "joining") && !s_reason) {
        s_state = "up";
        s_due = 0;
        console_wifi("UP", "192.168.4.20");
    } else if (!strcmp(s_state, "joining")) {
        char reason[8];
        snprintf(reason, sizeof reason, "%d", s_reason);
        s_state = "down";
        s_due = now + 5000;                            /* again in 5 s, for ever, as the board does */
        console_wifi("DOWN", reason);
    } else {
        s_state = "joining";                           /* the board tries again and says nothing till it knows */
        s_due = now + 1500;
    }
}
