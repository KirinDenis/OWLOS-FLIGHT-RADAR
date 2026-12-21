/* what the tube's side shows, see tube_facts.h */
#include "tube_facts.h"

#if RADAR_TUBE
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "tube_six.h"
#include "ui_int.h"

#define KT_MS  0.514444f
#define FPM_MS 0.00508f

static void upper(const char *from, char *to, int sz)              // capitals, what the letters have; the rest left out
{
    int n = 0;
    for (; *from && n < sz - 1; from++) {
        const char c = *from;
        if (c >= ' ' && c < 127) {
            to[n++] = (char)(c >= 'a' && c <= 'z' ? c - 32 : c);
        }
    }
    to[n] = 0;
}

void tube_status(const ui_t *u, int planes, side_status_t *s)
{
    memset(s, 0, sizeof *s);
    s->hh = -1;
    if (u->net.utc) {                                              // home's clock, as the desk's
        const uint32_t t = (uint32_t)((int64_t)u->net.utc + (u->wx ? u->wx->utc_min * 60 : 0));
        s->hh = (int)(t / 3600u % 24u);
        s->mm = (int)(t / 60u % 60u);
    }
    if (u->net.demo) {
        snprintf(s->say, sizeof s->say, "DEMO SKY");
    } else if (!u->net.wifi) {
        snprintf(s->say, sizeof s->say, "NO WIFI");
    } else {
        snprintf(s->say, sizeof s->say, planes == 1 ? "%d PLANE" : "%d PLANES", planes);
    }
    if (u->toast_until && u->toast[0]) {                           // what the radar has to say, for its few seconds
        upper(u->toast, s->place, sizeof s->place);
    } else {
        upper(u->cfg.place[0] ? u->cfg.place : "HOME", s->place, sizeof s->place);
    }
}

void tube_sky(const ui_t *u, side_sky_t *s)
{
    memset(s, 0, sizeof *s);
    s->minute = u->net.utc / 60u;
    s->lat = u->cfg.lat;
    s->lon = u->cfg.lon;
    s->utc_min = u->wx ? u->wx->utc_min : 0;
}

void tube_weather(const ui_t *u, side_weather_t *w)
{
    static const char *const KIND[WX_KINDS] = { "CLEAR", "PARTLY CLOUDY", "CLOUDY", "FOG", "DRIZZLE", "RAIN", "SNOW", "THUNDER" };
    static const char *const WIND[WIND_UNITS] = { "KMH", "KMH", "M/S", "MPH", "KT" };
    memset(w, 0, sizeof *w);
    const weather_t *f = u->wx;
    if (!f || !f->at) {
        return;
    }
    w->have = 1;
    int k0 = u->net.utc > f->at ? (int)((u->net.utc - f->at) / 3600u) : 0;     // the hour now, of the forecast's
    k0 = k0 > WX_HOURS - 1 ? WX_HOURS - 1 : k0;
    w->hour = (int)((((int64_t)f->at + f->utc_min * 60) / 3600 + k0) % 24);
    const int warm = wx_unit(u, WXU_TEMP) == TEMP_F;
    w->deg = warm ? 'F' : 'C';
#define IN_DEG(t) (warm ? (t) * 9 / 5 + 320 : (t))
    w->t10 = IN_DEG(f->now_t10);
    for (int k = 0; k <= 24; k++) {
        const wx_hour_t *h = &f->hour[k0 + k < WX_HOURS ? k0 + k : WX_HOURS - 1];
        w->t[k] = (int16_t)IN_DEG(h->t10);
        w->rain10[k] = (uint8_t)(h->rain10 > 255 ? 255 : h->rain10);
    }
#undef IN_DEG
    const char *kind = KIND[f->now_kind < WX_KINDS ? f->now_kind : 0];
    int from = -1;
    for (int k = 1; k < WX_HOURS - k0 && from < 0; k++) {
        from = w->rain10[k] ? k : from;
    }
    if (f->now_kind >= WX_DRIZZLE) {
        snprintf(w->say, sizeof w->say, "%s NOW", kind);
    } else if (from > 0) {
        snprintf(w->say, sizeof w->say, "RAIN FROM %02d:00", (w->hour + from) % 24);
    } else {
        snprintf(w->say, sizeof w->say, "%s, DRY", kind);
    }
    w->from = f->wind_from;
    w->humid = f->humidity;
    const int wu = wx_unit(u, WXU_WIND);
    const float kmh = (float)f->wind_kmh;
    const float wind = wu == WIND_MS ? kmh / 3.6f : wu == WIND_MPH ? kmh * 0.621371f : wu == WIND_KN ? kmh * 0.539957f : kmh;
    snprintf(w->wind, sizeof w->wind, "%d", (int)lroundf(wind) % 1000);
    snprintf(w->wind_k, sizeof w->wind_k, "%s", WIND[wu >= 0 && wu < WIND_UNITS ? wu : 0]);
    const int pu = wx_unit(u, WXU_PRES);
    const float hpa = (float)f->now_hpa10 * 0.1f;
    if (pu == PRES_INHG) {
        snprintf(w->pres, sizeof w->pres, "%.2f", (double)(hpa * 0.02953f));
        snprintf(w->pres_k, sizeof w->pres_k, "INHG");
    } else {
        snprintf(w->pres, sizeof w->pres, "%d", (int)lroundf(pu == PRES_MMHG ? hpa * 0.750062f : hpa) % 10000);
        snprintf(w->pres_k, sizeof w->pres_k, pu == PRES_MMHG ? "MMHG" : "HPA");
    }
}

void tube_name(const plane_t *p, char *b, int sz)
{
    if (p->flight[0]) {
        snprintf(b, (size_t)sz, "%s", p->flight);
    } else if (p->reg[0]) {
        snprintf(b, (size_t)sz, "%s", p->reg);
    } else {
        snprintf(b, (size_t)sz, "%06X", (unsigned)p->icao);
    }
}

void tube_what(const plane_t *p, char *b, int sz)
{
    const char *say[3] = { p->type, p->flight[0] ? p->reg : "", "" };
    char way[10] = "";
    if (p->orig[0] && p->dest[0]) {
        snprintf(way, sizeof way, "%s-%s", p->orig, p->dest);
    }
    say[2] = way;
    int n = 0;
    b[0] = 0;
    for (int k = 0; k < 3; k++) {
        if (say[k][0] && n < sz) {
            n += snprintf(b + n, (size_t)(sz - n), "%s%s", n ? "  " : "", say[k]);
        }
    }
    if (!n) {
        upper(kind_name(p->kind), b, sz);
    }
}

int tube_shows(const ui_t *u, const plane_t *p) { return in_band(u, p); }

int tube_shape(const plane_t *p)
{
    return p->kind == KIND_HEAVY ? 1 : p->kind == KIND_LIGHT || p->kind == KIND_GLIDER || p->kind == KIND_DRONE || p->kind == KIND_HELI ||
           p->kind == KIND_BALLOON ? 2 : 0;
}

/* what the plane says of itself; what nobody sends, the nose and the bank, out of its climb and its turn, as the site's
 * instruments have it (ui_bigsix.c) */
void tube_gauges(const ui_t *u, const plane_t *p, uint32_t now, side_gauges_t *g)
{
    memset(g, 0, sizeof *g);
    if (!p) {
        return;
    }
    g->have = 1;
    tube_name(p, g->flight, sizeof g->flight);
    snprintf(g->type, sizeof g->type, "%s", p->type);
    const int lost = plane_lost(u, p);
    int on = 0;
    on |= p->squawk == 7700 ? 1 << L_7700 | 1 << L_WARNING : 0;
    on |= p->squawk == 7500 ? 1 << L_7500 | 1 << L_WARNING : 0;
    on |= p->squawk == 7600 ? 1 << L_7600 | 1 << L_CAUTION : 0;
    on |= lost ? 1 << L_LOST | 1 << L_CAUTION : 0;
    on |= p->ground ? 1 << L_GROUND : 0;
    g->lamps = on;
    g->alt = p->has_alt ? (float)p->alt : 0.0f;
    g->head = plane_track(&u->snap, p, now);
    g->vs = (float)p->vrate;
    // its speed through the air: what it said, else over the ground with the wind it met taken off
    g->kt = !p->has_spd ? 0.0f : p->wind_kt ? fmaxf(0, p->gs + (float)p->wind_kt * cosf(((float)p->wind_dir - p->track) * 0.01745329f)) : p->gs;
    g->ias = (float)p->ias;
    g->mach = (float)p->mach / 1000.0f;
    six_said(g);
    if (lost) {                                                    // the gyro runs down: the ball comes to rest
        g->pitch = -7.0f;
        g->roll = 21.0f;
        return;
    }
    if (p->ground) {
        return;
    }
    const float ms = g->kt * KT_MS;
    const float bank = atanf((float)p->turn * 0.1f * 0.01745329f * ms / 9.81f) * 57.29578f;
    g->roll = bank > 45.0f ? 45.0f : bank < -45.0f ? -45.0f : bank;
    const float path = atan2f(g->vs * FPM_MS, fmaxf(ms, 20.0f)) * 57.29578f;
    const float cruise = p->kind == KIND_HEAVY ? 300.0f : p->kind == KIND_JET || p->kind == KIND_FAST ? 290.0f :
                         p->kind == KIND_BIZJET ? 240.0f : p->kind == KIND_LIGHT || p->kind == KIND_GLIDER ? 110.0f : 0.0f;
    if (cruise > 0.0f) {                                           // the angle a wing flies at: more as it goes slower
        const float k = cruise / fmaxf(g->ias, 0.45f * cruise);
        g->pitch = path + fminf(12.0f, 2.5f * k * k / cosf(g->roll * 0.01745329f));
    } else {                                                       // a rotor leant forward to go: the nose a little down
        g->pitch = path - (p->kind == KIND_HELI || p->kind == KIND_DRONE ? fminf(5.0f, g->ias / 25.0f) : 0.0f);
    }
}
#endif
