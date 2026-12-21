/* what the tube's side shows, see tube_facts.h */
#include "tube_facts.h"

#if RADAR_TUBE
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "tube_six.h"
#include "tube_ship.h"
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

void tube_status(const ui_t *u, const sea_t *sea, int n, side_status_t *s)
{
    const int planes = n;
    memset(s, 0, sizeof *s);
    s->hh = -1;
    if (u->net.utc) {                                              // home's clock, as the desk's
        const uint32_t t = (uint32_t)((int64_t)u->net.utc + (u->wx ? u->wx->utc_min * 60 : 0));
        s->hh = (int)(t / 3600u % 24u);
        s->mm = (int)(t / 60u % 60u);
    }
    if (u->net.demo) {
        snprintf(s->say, sizeof s->say, SEA_ON(u) ? "DEMO SEA" : "DEMO SKY");
    } else if (!u->net.wifi) {
        snprintf(s->say, sizeof s->say, "NO WIFI");
    } else if (SEA_ON(u) && !n && (!sea || !sea->updated)) {
        snprintf(s->say, sizeof s->say, sea && sea->status >= SEA_HTTP ? "NO ANSWER" : "ASKING");
    } else if (SEA_ON(u)) {
        snprintf(s->say, sizeof s->say, n == 1 ? "%d SHIP" : "%d SHIPS", n);
    } else {
        snprintf(s->say, sizeof s->say, planes == 1 ? "%d PLANE" : "%d PLANES", planes);
    }
    if (u->toast_until && u->toast[0]) {                           // what the radar has to say, for its few seconds
        upper(u->toast, s->place, sizeof s->place);
    } else if (SEA_AWAY(u) && !u->sea_at.place[0]) {               // a point of the sea has no name: its numbers
        snprintf(s->place, sizeof s->place, "%.2f %.2f", (double)u->sea_at.lat, (double)u->sea_at.lon);
    } else {
        upper(SEA_AWAY(u) ? u->sea_at.place : u->cfg.place[0] ? u->cfg.place : "HOME", s->place, sizeof s->place);
    }
}

void tube_sky(const ui_t *u, side_sky_t *s)
{
    memset(s, 0, sizeof *s);
    s->minute = u->net.utc / 60u;
    s->lat = SEA_AWAY(u) ? u->sea_at.lat : u->cfg.lat;
    s->lon = SEA_AWAY(u) ? u->sea_at.lon : u->cfg.lon;
    s->utc_min = u->wx ? u->wx->utc_min : 0;                       // home's clock, as the time over it
}

void tube_weather(const ui_t *u, side_weather_t *w)
{
    static const char *const KIND[WX_KINDS] = { "CLEAR", "PARTLY CLOUDY", "CLOUDY", "FOG", "DRIZZLE", "RAIN", "SNOW", "THUNDER" };
    static const char *const WIND[WIND_UNITS] = { "KMH", "KMH", "M/S", "MPH", "KT" };
    memset(w, 0, sizeof *w);
    const weather_t *f = SEA_AWAY(u) ? u->sea_wx : u->wx;          // SHIPS at a point of its own: the weather there
    if (!f || !f->at) {
        return;
    }
    const int utc_min = u->wx ? u->wx->utc_min : f->utc_min;       // by home's clock, as the time over it
    w->have = 1;
    int k0 = u->net.utc > f->at ? (int)((u->net.utc - f->at) / 3600u) : 0;     // the hour now, of the forecast's
    k0 = k0 > WX_HOURS - 1 ? WX_HOURS - 1 : k0;
    w->hour = (int)((((int64_t)f->at + utc_min * 60) / 3600 + k0) % 24);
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

/* --- the ships --- */

const sea_t *tube_sea(const ui_t *u, int under) { return under ? sea_under(u) : sea_here(u); }

void tube_sea_middle(const ui_t *u, float *lat, float *lon)
{
    *lat = SEA_AWAY(u) ? u->sea_at.lat : u->cfg.lat;
    *lon = SEA_AWAY(u) ? u->sea_at.lon : u->cfg.lon;
}

void tube_sea_via(const sea_t *s, const vessel_t *v, char *b, int sz)
{
    const char *by = v ? sea_src_name(v->src) : NULL;
    if (s->demo) {
        snprintf(b, (size_t)sz, "MADE UP: NO WIFI");
    } else if (by && v->src != SEAS_OPENWATERS) {
        snprintf(b, (size_t)sz, "AIS: OPEN WATERS, %s", by);
    } else {
        snprintf(b, (size_t)sz, "AIS: OPEN WATERS");
    }
}

void tube_ship_name(const vessel_t *v, char *b, int sz)
{
    char num[24];
    const char *s = v->name[0] || sz > 13 ? sea_name(v, num, sizeof num) : sea_type_name(v);
    upper(s, b, sz);
    size_t n = strlen(b);
    if (strlen(s) > n && s[n] != ' ') {                // too long: whole words of it, if they say enough
        for (size_t k = n; k > 4; k--) {
            if (b[k - 1] == ' ') {
                n = k - 1;
                break;
            }
        }
    }
    for (; n > 0 && b[n - 1] == ' '; n--) {
    }
    b[n] = 0;
}

void tube_ship_what(const vessel_t *v, char *b, int sz)
{
    char to[sizeof v->dest];
    int n = 0;
    upper(v->dest, to, sizeof to);
    for (int i = 0; to[i]; i++) {                      // BEZEE<>GBPFT, there and back: the letters have no < and >
        const char c = to[i] == '<' || to[i] == '>' ? '-' : to[i];
        if (c != '-' || !n || to[n - 1] != '-') {
            to[n++] = c;
        }
    }
    to[n] = 0;
    snprintf(b, (size_t)(sz < 25 ? sz : 25), "%s%s%s", sea_type_name(v), to[0] ? "  " : "", to);       // what the column has room for
}

int tube_ship_kind(const vessel_t *v)
{
    const int t = v->type;
    if ((t >= 40 && t <= 49) || (t >= 60 && t <= 69)) {
        return SK_PASSENGER;
    }
    if (t >= 80 && t <= 89) {
        return SK_TANKER;
    }
    if (t >= 70 && t <= 79) {
        return SK_CARGO;
    }
    if (t == 30) {
        return SK_FISHING;
    }
    if (t == 31 || t == 32 || t == 52) {
        return SK_TUG;
    }
    if (t == 36) {
        return SK_SAIL;
    }
    if (t == 50) {
        return SK_PILOT;
    }
    return v->has & SEA_DIM && v->len >= 90 ? SK_CARGO : SK_OTHER;  // it did not say: so long a one has a ship's shape, not a boat's
}

int tube_ship_hue(const vessel_t *v)
{
    const int c = sea_class(v);
    return v->kind == SEAK_SAR || c == 1 ? 0 : c == 3 ? 2 : 1;
}

/* what a ship says of itself. AIS says no more than this: no depth under it, no rudder, no engine */
#define SILENT_MS (20u * 60u * 1000u)
void tube_ship(const sea_t *s, const vessel_t *v, uint32_t now, side_ship_t *g)
{
    memset(g, 0, sizeof *g);
    g->nav = g->bow = g->port = -1;
    if (!v) {
        return;
    }
    float x, y;
    const float head = vessel_head(v);
    vessel_now(s, v, now, &x, &y);
    g->have = 1;
    g->id = v->mmsi;
    tube_ship_name(v, g->name, sizeof g->name);
    upper(sea_type_name(v), g->type, sizeof g->type);
    g->kind = tube_ship_kind(v);
    g->nav = v->has & SEA_NAV ? v->nav : -1;
    g->moving = vessel_moving(v);
    g->has_head = head >= 0;
    g->has_cog = (v->has & SEA_COG) != 0;
    g->kt = v->has & SEA_SOG ? (float)v->sog10 * 0.1f : 0.0f;
    g->head = head >= 0 ? head : 0.0f;
    g->cog = g->has_cog ? (float)v->cog10 * 0.1f : g->head;
    g->us = atan2f(-x, -y) * 57.29578f;
    if (v->has & SEA_DIM) {
        g->len = (float)v->len;
        g->beam = (float)v->beam;
        g->bow = v->to_bow;
        g->port = v->to_port;
    }
    g->draught = v->has & SEA_DRAUGHT ? (float)v->draught10 * 0.1f : 0.0f;
    static const int8_t LAMP[9] = { -1, SL_ANCHOR, SL_NOCMD, SL_LIMITED, SL_LIMITED, SL_MOORED, SL_AGROUND, SL_FISHING, -1 };
    if (g->nav >= 0 && g->nav < 9 && LAMP[g->nav] >= 0) {
        g->lamps |= 1 << LAMP[g->nav];
    }
    g->lamps |= g->moving ? 1 << SL_MOVING : 0;
    g->lamps |= (int32_t)(now - v->seen) > (int32_t)SILENT_MS ? 1 << SL_SILENT : 0;
}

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
