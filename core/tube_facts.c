/* what the tube's side shows, see tube_facts.h */
#include "tube_facts.h"

#if RADAR_TUBE
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "air.h"
#include "tube_air.h"
#include "tube_left.h"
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
    if (u->view == VIEW_SKY) {
        snprintf(s->say, sizeof s->say, "%s", tube_daypart());
    } else if (u->view == VIEW_AIR) {
        snprintf(s->say, sizeof s->say, "%d FOUND", u->air ? u->air->nets : 0);
    } else if (u->cfg.look == LOOK_WEATHER && (u->net.demo || u->net.wifi)) {
        snprintf(s->say, sizeof s->say, wx_alert_worst(&u->alert) >= 0 ? "WARNING" : "WEATHER");
    } else if (u->net.demo) {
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
    if (u->alarm_lit > 0 && u->alarm_lit <= LIGHT_EVENTS) {        // an alarm (light.h): the side's lamp, SET's LAMP page
        static const char *const WORD[LIGHT_EVENTS] = {
            [LIGHT_SOS] = "SOS", [LIGHT_RANGE] = "IN VIEW", [LIGHT_UP] = "TAKEOFF", [LIGHT_DOWN] = "LANDING",
            [LIGHT_NEAR] = "NEAR", [LIGHT_NODATA] = "NO DATA", [LIGHT_WEATHER] = "WEATHER",
        };
        const int ev = u->alarm_lit - 1;
        snprintf(s->lamp, sizeof s->lamp, "%s", WORD[ev]);
        if (ev != LIGHT_NEAR) {                                    // the LED's white is the look's own colour here
            light_screen_rgb(ev, s->rgb);
        }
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

static uint8_t *unit_of(wx_units_t *q, int which) { return which == 0 ? &q->temp : which == 1 ? &q->pres : &q->wind; }

int tube_unit(const ui_t *u, int which) { return wx_unit(u, which == 0 ? WXU_TEMP : which == 1 ? WXU_PRES : WXU_WIND) - 1; }

int tube_unit_set(const ui_t *u, int which)
{
    wx_units_t q = u->units;
    return *unit_of(&q, which) != 0;
}

void tube_unit_key(ui_t *u, int which, int unit)
{
    uint8_t *q = unit_of(&u->units, which);
    *q = (uint8_t)(*q == unit + 1 ? 0 : unit + 1);
}

void tube_net_tap(ui_t *u, int x, int y)
{
    air_page_act(u, HIT_SCOPE, (int)lroundf(((float)(x - LEFT_DX) - 0.25f) / GFX_SCALE_F), (int)lroundf(((float)y - 0.25f) / GFX_SCALE_F));
}

int tube_list_most(const ui_t *u) { return air_list_max(u); }

/* --- the networks --- */

static const char *lock_name(int sec)
{
    static const char *const S[] = { "OPEN", "WEP", "WPA", "WPA2", "WPA3" };
    return S[sec <= AIR_WPA3 ? sec : AIR_WPA2];
}

static void net_name_of(const air_net_t *n, char *b, int sz)       // its name in the letters there are
{
    int at = 0, seen = 0;
    for (const char *c = n->ssid; *c && at < sz - 1; c++) {
        if (*c >= ' ' && *c < 127) {
            b[at++] = *c;
            seen += *c != ' ';
        }
    }
    b[at] = 0;
    if (!seen) {
        snprintf(b, (size_t)sz, n->ssid[0] ? "NO NAME" : "HIDDEN");
    }
}

static void far_of(const ui_t *u, float level, char *b, int sz)    // how far it may be: very rough (air.h)
{
    const int ft = u->cfg.dist_unit == DIST_MI;
    const float m = air_metres(level) * (ft ? 3.281f : 1.0f);
    snprintf(b, (size_t)sz, ft ? "~%d FT" : "~%d M", m < 10.0f ? (int)lroundf(fmaxf(m, 1.0f)) : (int)lroundf(m / 5.0f) * 5);
}

static const air_net_t *net_shown(const ui_t *u)       // the one picked, else the loudest. NULL: none yet
{
    const air_t *a = u->air;
    const air_net_t *n = a && u->air_sel ? air_find(a, u->air_sel) : NULL;
    return n ? n : a && a->nets ? &a->net[a->order[0]] : NULL;
}

void tube_net(const ui_t *u, uint16_t id[3], side_net_t *s)
{
    const air_t *a = u->air;
    const air_net_t *n = net_shown(u);
    memset(s, 0, sizeof *s);
    memset(id, 0, 3 * sizeof id[0]);
    s->lit = -1;
    if (!n) {
        return;
    }
    s->have = 1;
    s->picked = u->air_sel && n->id == u->air_sel;
    s->mine = n == air_mine(a);
    s->dbm = (int)lroundf(n->level);
    s->ch = n->ch;
    net_name_of(n, s->name, sizeof s->name);
    int at = snprintf(s->what, sizeof s->what, "%s", lock_name(n->sec));
    if (n->gen >= 4) {
        at += snprintf(s->what + at, sizeof s->what - (size_t)at, ", WIFI %d", n->gen);
    }
    if (n->side) {
        snprintf(s->what + at, sizeof s->what - (size_t)at, ", 40 MHZ");
    }
    if (n->devices >= 0) {
        snprintf(s->last, sizeof s->last, "%d", n->devices);
        snprintf(s->last_k, sizeof s->last_k, n->devices == 1 ? "DEVICE" : "DEVICES");
    } else {
        far_of(u, n->slow, s->last, sizeof s->last);
        snprintf(s->last_k, sizeof s->last_k, "FAR");
    }
    for (int k = 0; k < 3 && k < a->nets; k++) {
        const air_net_t *q = &a->net[a->order[k]];
        id[k] = q->id;
        net_name_of(q, s->p[k].name, sizeof s->p[k].name);
        s->p[k].dbm = (int16_t)lroundf(q->level);
        s->p[k].ch = q->ch;
        s->p[k].mine = q == air_mine(a);
        s->lit = q == n ? k : s->lit;
        s->n++;
    }
}

void tube_channels(const ui_t *u, side_channels_t *s)
{
    const air_t *a = u->air;
    memset(s, 0, sizeof *s);
    if (!a) {
        return;
    }
    const air_net_t *mine = air_mine(a);
    s->best = air_quietest(a);
    s->mine = mine ? mine->ch : 0;
    for (int c = 1; c <= AIR_CH && c < SIDE_CH; c++) {
        s->busy[c] = (uint8_t)lroundf(a->busy[c] * 100.0f);
        s->known[c] = a->known[c] != 0;
    }
}

void tube_talk(const ui_t *u, side_talk_t *s)
{
    const air_t *a = u->air;
    const air_net_t *p[SIDE_NT] = { 0 };
    memset(s, 0, sizeof *s);
    for (int k = 0; a && k < a->nets; k++) {           // the ones who take the most, the first the most of all
        const air_net_t *q = &a->net[k];
        int at = s->n;
        if (q->share < 0.0005f) {
            continue;
        }
        for (; at > 0 && p[at - 1]->share < q->share; at--) {
            if (at < SIDE_NT) {
                p[at] = p[at - 1];
            }
        }
        if (at < SIDE_NT) {
            p[at] = q;
            s->n += s->n < SIDE_NT;
        }
    }
    for (int k = 0; k < s->n; k++) {
        net_name_of(p[k], s->p[k].name, sizeof s->p[k].name);
        s->p[k].tenth = (int16_t)lroundf(p[k]->share * 1000.0f);
        s->p[k].mine = p[k] == air_mine(a);
    }
}

void tube_all(const ui_t *u, side_all_t *s)
{
    static const int CH3[3] = { 1, 6, 11 };
    const air_t *a = u->air;
    memset(s, 0, sizeof *s);
    if (!a) {
        return;
    }
    s->nets = a->nets;
    for (int k = 0; k < a->nets; k++) {
        const air_net_t *n = &a->net[k];
        s->fresh += air_new(a, n, u->now) != 0;
        s->open += n->sec == AIR_OPEN;
        s->old += n->sec == AIR_WEP || n->sec == AIR_WPA;
        s->hidden += !n->ssid[0];
        s->six += n->gen >= 6;
        s->say += n->devices >= 0;
        s->devices += n->devices > 0 ? n->devices : 0;
    }
    for (int k = 0; k < 3; k++) {
        s->on[k] = air_on_channel(a, CH3[k]);
    }
}

void tube_radio(const ui_t *u, side_radio_t *s)
{
    _Static_assert(AIR_HIST == SIDE_MIN && AIR_NONE == -128, "a minute, as the instrument has it");
    const air_t *a = u->air;
    const air_net_t *n = net_shown(u), *mine = a ? air_mine(a) : NULL;
    memset(s, 0, sizeof *s);
    memset(s->hist, AIR_NONE, sizeof s->hist);
    if (!n) {
        return;
    }
    s->have = 1;
    s->ch = n->ch;
    s->own = mine ? mine->ch : 0;
    s->head = n->head;
    s->dbm = n->level;
    s->slow = n->slow;
    s->trend = air_trend(n);
    s->busy = n->ch <= AIR_CH ? a->busy[n->ch] : 0;
    memcpy(s->hist, n->hist, sizeof s->hist);
    net_name_of(n, s->name, sizeof s->name);
    snprintf(s->lock, sizeof s->lock, "%s", lock_name(n->sec));
    far_of(u, n->slow, s->far, sizeof s->far);
    s->lamps = (n->sec == AIR_OPEN ? 1 << AL_OPEN : n->sec <= AIR_WPA ? 1 << AL_OLD : n->sec == AIR_WPA2 ? 1 << AL_WPA2 : 1 << AL_WPA3) |
               (n->ssid[0] ? 0 : 1 << AL_HIDDEN) | (n == mine ? 1 << AL_YOURS : 0) | (n->gen >= 6 ? 1 << AL_WIFI6 : 0) | (n->side ? 1 << AL_WIDE : 0);
}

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
