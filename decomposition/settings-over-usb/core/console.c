#include "console.h"
#include <stdio.h>
#include <string.h>
#include "json.h"
#include "line.h"
#include "port.h"
#include "store.h"

static settings_t s_set;
static char s_out[CONSOLE_LINE_MAX + 1];               /* a CFG line: static, a console task's stack is small */

void console_init(void)
{
    store_load(&s_set);
    port_wifi(s_set.sec.ssid, s_set.sec.pass);
}

const settings_t *console_settings(void)
{
    return &s_set;
}

void console_ready(void)
{
    char mac[13];
    port_mac(mac);
    snprintf(s_out, sizeof s_out, "OWLOS READY %s %s %s %s", FIRMWARE, FIRMWARE_VERSION, port_build(), mac);
    port_say(s_out);
}

void console_wifi(const char *what, const char *detail)
{
    char line[80];                                     /* its own: the WiFi's task says this, not the console's */
    if (detail && detail[0]) {
        snprintf(line, sizeof line, "OWLOS WIFI %s %s", what, detail);
    } else {
        snprintf(line, sizeof line, "OWLOS WIFI %s", what);
    }
    port_say(line);
}

static void say_cfg(void)
{
    char ip[16] = "";
    const char *wifi = port_wifi_state(ip, sizeof ip);
    strcpy(s_out, "OWLOS CFG ");
    if (!settings_json(&s_set, wifi, ip, s_out + 10, sizeof s_out - 10)) {
        strcpy(s_out, "OWLOS ERR the settings do not fit in a line");   /* cannot happen with these sizes */
    }
    port_say(s_out);
}

static void on_set(const char *json)
{
    /* all of it or none: a SET cut short (a tab closed, a cable pulled while it went) must not be run as if whole.
     * the reader takes a field wherever it stands, so {"lat":48.1 would move home and keep the old longitude */
    if (!json_whole(json)) {
        port_say("OWLOS ERR the settings came cut short, send them again");
        return;
    }
    const char *why;
    static settings_t t;                               /* the new settings, before they are the ones in use */
    t = s_set;
    if (!settings_apply(&t, json, &why)) {
        snprintf(s_out, sizeof s_out, "OWLOS ERR %s", why);
        port_say(s_out);
    } else if (!store_save(&t)) {                      /* kept first, then used, then OK: OK means it is in flash */
        port_say("OWLOS ERR the settings could not be kept");
    } else {
        int wifi = strcmp(t.sec.ssid, s_set.sec.ssid) || strcmp(t.sec.pass, s_set.sec.pass);
        s_set = t;
        if (wifi) {
            port_wifi(s_set.sec.ssid, s_set.sec.pass);
        }
        port_say("OWLOS OK");
    }
    line_wipe(&t.sec, sizeof t.sec);
}

void console_line(const char *line)
{
    if (!strcmp(line, "OWLOS HELLO")) {
        console_ready();
    } else if (!strcmp(line, "OWLOS GET")) {
        say_cfg();
    } else if (!strncmp(line, "OWLOS SET ", 10)) {
        on_set(line + 10);
    }
    /* anything else: no answer */
}
