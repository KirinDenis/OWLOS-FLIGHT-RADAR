#include "store.h"
#include <stddef.h>
#include <string.h>
#include "kv.h"

/* version 1 was this blob up to `name`: 36 bytes. its fields are the first bytes of version 2, so its 36 bytes read
 * over the defaults give `bright` its default and keep the rest. the number is written out, not taken from the struct:
 * someone who moves a field gets this error instead of boards that lose their settings.
 * the next field (version 3) cannot do the same: version 2 is kept as sizeof(cfg_t), 40 bytes with the padding at its
 * end, while a field added after `bright` starts at 37. read version 2 at 40 then, from a typedef of this layout */
_Static_assert(offsetof(cfg_t, bright) == 36, "version 1 settings are the first 36 bytes");
_Static_assert(sizeof(cfg_t) == 40, "version 2 settings are kept as 40 bytes");

static void load_cfg(cfg_t *c, const settings_t *defaults)
{
    cfg_t t;
    if (kv_get_blob("cfg", &t, sizeof t) && t.version == CFG_VERSION) {
        *c = t;
        return;
    }
    /* the defaults go in AFTER the read that failed: it may have left a part of a smaller blob in t */
    t = defaults->cfg;
    if (kv_get_blob("cfg", &t, offsetof(cfg_t, bright)) && t.version == 1) {
        t.name[sizeof t.name - 1] = 0;
        t.version = CFG_VERSION;                       /* in flash it stays version 1 till the next save */
        *c = t;
        return;
    }
    *c = defaults->cfg;                                /* none, or one this version cannot read (a newer one) */
}

void store_load(settings_t *s)
{
    settings_t d;
    settings_defaults(&d);
    *s = d;
    load_cfg(&s->cfg, &d);
    /* the values a blob brought are checked as a SET would check them: a newer version may have kept one this
     * version does not know, and the device must still show something it knows */
    if (s->cfg.theme > 3) {
        s->cfg.theme = d.cfg.theme;
    }
    if (s->cfg.units > 1) {
        s->cfg.units = d.cfg.units;
    }
    if (s->cfg.bright > 4) {
        s->cfg.bright = d.cfg.bright;
    }
    if (!(s->cfg.lat >= -90 && s->cfg.lat <= 90 && s->cfg.lon >= -180 && s->cfg.lon <= 180)) {
        s->cfg.lat = d.cfg.lat;                        /* written so that a NaN fails it too */
        s->cfg.lon = d.cfg.lon;
    }
    s->cfg.name[sizeof s->cfg.name - 1] = 0;
    if (!s->cfg.name[0]) {
        strcpy(s->cfg.name, d.cfg.name);
    }

    /* by key, whatever the blob was: the WiFi survives a firmware that cannot read the blob */
    kv_get_str("ssid", s->sec.ssid, sizeof s->sec.ssid);
    kv_get_str("pass", s->sec.pass, sizeof s->sec.pass);
    if (!s->sec.ssid[0]) {
        s->sec.pass[0] = 0;
    }

    uint16_t every = EVERY_DEFAULT;                    /* never kept: the default, as a new board has it */
    if (kv_get_blob("every", &every, sizeof every) && settings_every_ok(every)) {
        s->every = every;
    }
}

int store_save(const settings_t *s)
{
    cfg_t c = s->cfg;
    c.version = CFG_VERSION;
    int ok = kv_set_blob("cfg", &c, sizeof c);
    ok = kv_set_str("ssid", s->sec.ssid) && ok;
    ok = kv_set_str("pass", s->sec.pass) && ok;
    ok = kv_set_blob("every", &s->every, sizeof s->every) && ok;
    return ok;
}
