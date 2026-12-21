/* sea - the ships round home, read from Open Waters AIS's GeoJSON (sea.h) */
#include "sea.h"
#include "sky.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define D2R_F 0.017453293f

void sea_url(char *url, int cap, float lat, float lon, float km_e, float km_n)
{
    float dlat = km_n / 110.574f;
    const float c = cosf(lat * D2R_F);
    float dlon = km_e / (111.320f * (c > 0.05f ? c : 0.05f));
    const float area = 4.0f * dlat * dlon;             // square degrees: Open Waters takes 100 without a token
    if (area > 90.0f) {
        const float f = sqrtf(90.0f / area);
        dlat *= f;
        dlon *= f;
    }
    const float s = fmaxf(lat - dlat, -90.0f), n = fminf(lat + dlat, 90.0f);
    const float w = fmaxf(lon - dlon, -180.0f), e = fminf(lon + dlon, 180.0f);
    snprintf(url, (size_t)cap, "https://ais.openwaters.io/v1/vessels?bbox=%.3f,%.3f,%.3f,%.3f&kind=vessel,aton,sar&max_age=" SEA_AGE,
             (double)s, (double)w, (double)n, (double)e);
}

/* --- reading the answer --- */

// "2026-12-09T11:34:31Z" in seconds since 1970, 0: not that
static uint32_t iso_utc(const char *t)
{
    int y, mo, d, h, mi, s;
    if (sscanf(t, "%4d-%2d-%2dT%2d:%2d:%2d", &y, &mo, &d, &h, &mi, &s) != 6) return 0;
    if (y < 2000 || y > 2200 || mo < 1 || mo > 12 || d < 1 || d > 31 || h > 23 || mi > 59 || s > 60) return 0;
    y -= mo <= 2;                                      // the days from 1970 (H. Hinnant's days_from_civil)
    const int era = y / 400, yoe = y - era * 400;
    const int doy = (153 * (mo + (mo > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const long days = era * 146097L + yoe * 365L + yoe / 4 - yoe / 100 + doy - 719468L;
    return (uint32_t)(days * 86400L + h * 3600L + mi * 60L + s);
}

// a name as the screen's letters have it: capitals, nothing past ASCII, no AIS padding at its end
static void copy_up(char *dst, int cap, const char *src)
{
    int n = 0;
    while (*src == ' ') src++;
    for (; *src && n < cap - 1; src++) {
        char ch = *src;
        if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32);
        if ((unsigned char)ch < 32 || (unsigned char)ch > 126) ch = '?';
        dst[n++] = ch;
    }
    while (n && (dst[n - 1] == ' ' || dst[n - 1] == '@')) n--;
    dst[n] = 0;
}

/* --- writing a ship back (sea_feature_json) --- */

// seconds since 1970 as "2026-12-09T11:34:31Z", iso_utc's way back (H. Hinnant's civil_from_days)
static void iso_of(uint32_t t, char *out, int cap)
{
    const long z = (long)(t / 86400u) + 719468L;
    const long era = z / 146097L;
    const long doe = z - era * 146097L;
    const long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const long mp = (5 * doy + 2) / 153;
    const long d = doy - (153 * mp + 2) / 5 + 1;
    const long m = mp < 10 ? mp + 3 : mp - 9;
    const long y = yoe + era * 400 + (m <= 2);
    const uint32_t s = t % 86400u;
    // each in its own width, so the compiler sees it fits (format-truncation): 1970..2106 for uint32_t seconds
    snprintf(out, (size_t)cap, "%04u-%02u-%02uT%02u:%02u:%02uZ", (unsigned)y % 10000u, (unsigned)m % 13u, (unsigned)d % 32u,
             (unsigned)(s / 3600u) % 24u, (unsigned)(s / 60u % 60u), (unsigned)(s % 60u));
}

// ,"key":"text" with its " and \ escaped. the names are ASCII already (copy_up). nothing said: nothing written
static int put_str(char *buf, int cap, int n, const char *key, const char *s)
{
    if (!s[0] || n < 0 || n >= cap) return n;
    n += snprintf(buf + n, (size_t)(cap - n), ",\"%s\":\"", key);
    for (; *s && n < cap - 2; s++) {
        if (*s == '"' || *s == '\\') buf[n++] = '\\';
        buf[n++] = *s;
    }
    return n < cap - 1 ? n + snprintf(buf + n, (size_t)(cap - n), "\"") : cap;
}

int sea_feature_json(char *buf, int cap, const vessel_t *v, uint32_t now, uint32_t utc)
{
    static const char *const KIND[] = { "vessel", "aton", "sar" };                 /* SEAK_* */
    static const char *const SRC[] = { "other", "station", "aishub", "aisstream", "barentswatch", "digitraffic" };   /* SEAS_* */
    int n = snprintf(buf, (size_t)cap, "{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\",\"coordinates\":[%.5f,%.5f]},"
                     "\"properties\":{\"mmsi\":%u,\"kind\":\"%s\",\"type\":%d,\"source\":\"%s\"",
                     (double)v->lon, (double)v->lat, (unsigned)v->mmsi, KIND[v->kind < 3 ? v->kind : 0], v->type,
                     SRC[v->src < 6 ? v->src : 0]);
    n = put_str(buf, cap, n, "name", v->name);
    n = put_str(buf, cap, n, "destination", v->dest);
    n = put_str(buf, cap, n, "flag", v->flag);
    char more[200] = "";                              // a buoy says none of these
    int m = 0;
    if (v->has & SEA_NAV) m += snprintf(more + m, sizeof more - (size_t)m, ",\"nav_status\":%d", v->nav);
    if (v->has & SEA_SOG) m += snprintf(more + m, sizeof more - (size_t)m, ",\"sog\":%.1f", v->sog10 / 10.0);
    if (v->has & SEA_COG) m += snprintf(more + m, sizeof more - (size_t)m, ",\"cog\":%.1f", v->cog10 / 10.0);
    if (v->has & SEA_HDG) m += snprintf(more + m, sizeof more - (size_t)m, ",\"heading\":%d", v->heading);
    if (v->len) m += snprintf(more + m, sizeof more - (size_t)m, ",\"length\":%d", v->len);
    if (v->beam) m += snprintf(more + m, sizeof more - (size_t)m, ",\"beam\":%d", v->beam);
    if (v->to_bow >= 0) m += snprintf(more + m, sizeof more - (size_t)m, ",\"to_bow\":%d", v->to_bow);
    if (v->to_port >= 0) m += snprintf(more + m, sizeof more - (size_t)m, ",\"to_port\":%d", v->to_port);
    if (v->has & SEA_DRAUGHT) m += snprintf(more + m, sizeof more - (size_t)m, ",\"draught\":%.1f", v->draught10 / 10.0);
    if (utc) {
        char t[24];
        iso_of(utc - (now - v->seen) / 1000u, t, sizeof t);
        m += snprintf(more + m, sizeof more - (size_t)m, ",\"seen\":\"%s\"", t);
    }
    if (n < 0 || n >= cap) return -1;
    n += snprintf(buf + n, (size_t)(cap - n), "%s}}", more);
    return n < cap ? n : -1;
}

static uint8_t src_of(const char *s)
{
    if (!strcmp(s, "aishub")) return SEAS_AISHUB;
    if (!strcmp(s, "aisstream")) return SEAS_AISSTREAM;
    if (!strcmp(s, "barentswatch")) return SEAS_BARENTSWATCH;
    if (!strcmp(s, "digitraffic")) return SEAS_DIGITRAFFIC;
    if (!strncmp(s, "station", 7) || !strncmp(s, "udp", 3) || !strncmp(s, "mqtt", 4) || !strncmp(s, "http", 4)) return SEAS_OPENWATERS;
    return SEAS_OTHER;
}

/* one of a Feature's properties. AIS writes "not said" as numbers of its own (102.3 knots, 360 and 511 degrees):
 * Open Waters leaves those out, and they are kept out here too */
static void prop(vessel_t *v, const char *k, const jv_t *x, uint32_t *seen, int *skip)
{
    const double n = x->num;                           // a number past jv_t's ten million (an MMSI) is read, not is_num
    if (!strcmp(k, "mmsi")) { if (n > 0 && n < 1e9) v->mmsi = (uint32_t)n; }
    else if (!strcmp(k, "name")) { if (x->is_str) copy_up(v->name, sizeof v->name, x->s); }
    else if (!strcmp(k, "destination")) { if (x->is_str) copy_up(v->dest, sizeof v->dest, x->s); }
    else if (!strcmp(k, "flag")) { if (x->is_str) copy_up(v->flag, sizeof v->flag, x->s); }
    else if (!strcmp(k, "kind")) {
        if (!strcmp(x->s, "aton")) v->kind = SEAK_ATON;
        else if (!strcmp(x->s, "sar")) v->kind = SEAK_SAR;
        else if (strcmp(x->s, "vessel")) *skip = 1;    // base stations and fishing gear: not asked for, not kept
    }
    else if (!strcmp(k, "type")) { if (x->is_num && n >= 0 && n < 100) v->type = (uint8_t)n; }
    else if (!strcmp(k, "nav_status")) { if (x->is_num && n >= 0 && n < 16) { v->nav = (uint8_t)n; v->has |= SEA_NAV; } }
    else if (!strcmp(k, "sog")) { if (x->is_num && n >= 0 && n < 102.25) { v->sog10 = (uint16_t)lround(n * 10.0); v->has |= SEA_SOG; } }
    else if (!strcmp(k, "cog")) { if (x->is_num && n >= 0 && n < 360) { v->cog10 = (uint16_t)(lround(n * 10.0) % 3600); v->has |= SEA_COG; } }
    else if (!strcmp(k, "heading")) { if (x->is_num && n >= 0 && n < 360) { v->heading = (int16_t)n; v->has |= SEA_HDG; } }
    else if (!strcmp(k, "length")) { if (x->is_num && n >= 1 && n < 1023) v->len = (uint16_t)lround(n); }
    else if (!strcmp(k, "beam")) { if (x->is_num && n >= 1 && n < 255) v->beam = (uint8_t)lround(n); }
    else if (!strcmp(k, "to_bow")) { if (x->is_num && n >= 0 && n < 1023) v->to_bow = (int16_t)lround(n); }
    else if (!strcmp(k, "to_port")) { if (x->is_num && n >= 0 && n < 255) v->to_port = (int16_t)lround(n); }
    else if (!strcmp(k, "draught")) {
        if (x->is_num && n > 0 && n < 100) { v->draught10 = n >= 25.5 ? 255 : (uint8_t)lround(n * 10.0); v->has |= SEA_DRAUGHT; }
    }
    else if (!strcmp(k, "seen")) { if (x->is_str) *seen = iso_utc(x->s); }
    else if (!strcmp(k, "source")) { if (x->is_str) v->src = src_of(x->s); }
}

// the next key of an object whose { is behind: 1 with c at its value, 0 at its } (passed) or at nonsense
static int next_key(jc_t *c, char *key, int cap)
{
    for (;;) {
        jc_ws(c);
        if (c->p >= c->end) return 0;
        if (*c->p == ',') { c->p++; continue; }
        if (*c->p == '}') { c->p++; return 0; }
        if (!jc_str(c, key, cap)) return 0;
        jc_ws(c);
        if (c->p >= c->end || *c->p != ':') return 0;
        c->p++;
        jc_ws(c);
        return 1;
    }
}

// [lon, lat] or [lon, lat, height]: c on its [
static int coords(jc_t *c, float *lon, float *lat)
{
    jv_t a, b;
    c->p++;
    if (!jc_value(c, &a)) return 0;
    jc_ws(c);
    if (c->p < c->end && *c->p == ',') c->p++;
    if (!jc_value(c, &b)) return 0;
    for (;;) {                                         // past the rest of it
        jc_ws(c);
        if (c->p >= c->end) return 0;
        if (*c->p == ']') { c->p++; break; }
        if (*c->p != ',') return 0;
        c->p++;
        if (!jc_skip(c)) return 0;
    }
    if (!a.is_num || !b.is_num) return 0;
    *lon = (float)a.num;
    *lat = (float)b.num;
    return 1;
}

static int feature(sea_reader_t *r, vessel_t *v)
{
    jc_t c = { r->obj + 1, r->obj + r->objn };         // past its {
    char key[16];
    float lat = 0, lon = 0;
    int got = 0, skip = 0;
    uint32_t seen = 0, id = 0;
    memset(v, 0, sizeof *v);
    v->to_bow = v->to_port = -1;
    while (next_key(&c, key, sizeof key)) {
        if (!strcmp(key, "geometry") && c.p < c.end && *c.p == '{') {
            c.p++;
            while (next_key(&c, key, sizeof key)) {
                if (!strcmp(key, "coordinates") && c.p < c.end && *c.p == '[') got = coords(&c, &lon, &lat);
                else if (!jc_skip(&c)) return 0;
            }
        } else if (!strcmp(key, "properties") && c.p < c.end && *c.p == '{') {
            c.p++;
            while (next_key(&c, key, sizeof key)) {
                jv_t x;
                if (!jc_value(&c, &x)) return 0;
                prop(v, key, &x, &seen, &skip);
            }
        } else if (!strcmp(key, "id")) {
            jv_t x;
            if (!jc_value(&c, &x)) return 0;
            if (x.num > 0 && x.num < 1e9) id = (uint32_t)x.num;
        } else if (!jc_skip(&c)) {
            return 0;
        }
    }
    if (!v->mmsi) v->mmsi = id;
    if (skip || !got || !v->mmsi || !(fabsf(lat) <= 90.0f) || !(fabsf(lon) <= 180.0f)) return 0;
    v->lat = lat;
    v->lon = lon;
    if (v->len && v->beam && v->len <= SEA_LONGEST) v->has |= SEA_DIM;
    if (v->to_bow > v->len) v->to_bow = -1;            // a receiver off the hull it says it has: the hull drawn round its middle
    if (v->to_port > v->beam) v->to_port = -1;
    // as much older than the question as the server says: a guess moves it on from where it really was then
    uint32_t age = seen && r->utc > seen ? r->utc - seen : 0;
    if (age > 7u * 86400u) age = 7u * 86400u;
    v->seen = r->now - age * 1000u;
    geo_offset(r->s->home_lat, r->s->home_lon, lat, lon, &v->x, &v->y);
    v->dist = sqrtf(v->x * v->x + v->y * v->y);
    return 1;
}

#if RADAR_TUBE
/* which goes when the table is full: the one that lies closest to another. a port has a thousand in the scope's reach
 * (Rotterdam, 2026-12-21: 1433), and the nearest hundred all lie at the nearest quay. a ship that sails or a long one is
 * let stand closer, a buoy less close; the eight nearest home and a distress beacon stay */
static float worth(const vessel_t *v, float gap)
{
    const float w = v->kind == SEAK_ATON ? 0.4f : (vessel_moving(v) ? 3.0f : 1.0f) * (1.0f + (v->has & SEA_DIM ? (float)v->len * 0.01f : 0.0f));
    return gap * w;
}

static float apart(const vessel_t *a, const vessel_t *b) { return hypotf(a->x - b->x, a->y - b->y); }

static void gap_of(sea_reader_t *r, int i)             // the one nearest to the table's i
{
    const sea_t *s = r->s;
    r->gap[i] = 1e9f;
    for (int k = 0; k < s->n; k++) {
        const float d = k == i ? 1e9f : apart(&s->v[i], &s->v[k]);
        if (d < r->gap[i]) {
            r->gap[i] = d;
            r->by[i] = (uint8_t)k;
        }
    }
}

static void keep(sea_reader_t *r, const vessel_t *v)
{
    _Static_assert(SEA_MAX <= 256, "a table's place in a byte");
    sea_t *s = r->s;
    int at = s->n;
    if (s->n == SEA_MAX) {
        float near[8], own = 1e9f;
        int n = 0;
        for (int i = 0; i < s->n; i++) {               // how far the eighth nearest home is
            const float d = s->v[i].dist;
            int k = n < 8 ? n++ : 8;
            for (; k > 0 && near[k - 1] > d; k--) {
                if (k < 8) {
                    near[k] = near[k - 1];
                }
            }
            if (k < 8) {
                near[k] = d;
            }
        }
        for (int i = 0; i < s->n; i++) {
            own = fminf(own, apart(v, &s->v[i]));
        }
        float least = v->kind == SEAK_SAR || v->dist < near[7] ? 1e9f : worth(v, own);
        at = -1;
        for (int i = 0; i < s->n; i++) {
            const vessel_t *o = &s->v[i];
            if (o->kind != SEAK_SAR && o->dist > near[7] && worth(o, r->gap[i]) < least) {
                least = worth(o, r->gap[i]);
                at = i;
            }
        }
        if (at < 0) {
            return;
        }
    } else {
        s->n++;
    }
    s->v[at] = *v;
    gap_of(r, at);
    for (int i = 0; i < s->n; i++) {
        if (i == at) {
            continue;
        }
        const float d = apart(v, &s->v[i]);
        if (d < r->gap[i]) {
            r->gap[i] = d;
            r->by[i] = (uint8_t)at;
        } else if (r->by[i] == at) {                   // the one that went was its nearest
            gap_of(r, i);
        }
    }
}
#else
/* which goes when the table is full: the farthest, a buoy counted three times as far (the ships are what is
 * watched, the buoys round them only say where the fairway is), a distress beacon never */
static float rank(const vessel_t *v) { return v->kind == SEAK_SAR ? 0.0f : v->kind == SEAK_ATON ? v->dist * 3.0f : v->dist; }

static void keep(sea_reader_t *r, const vessel_t *v)
{
    sea_t *s = r->s;
    int at = s->n;
    if (s->n == SEA_MAX) {
        at = 0;
        for (int i = 1; i < s->n; i++) if (rank(&s->v[i]) > rank(&s->v[at])) at = i;
        if (rank(v) >= rank(&s->v[at])) return;
    } else {
        s->n++;
    }
    s->v[at] = *v;
}
#endif

void sea_read_begin(sea_reader_t *r, sea_t *s, float lat, float lon, uint32_t now, uint32_t utc)
{
    memset(r, 0, sizeof *r);
    r->s = s;
    r->now = now;
    r->utc = utc;
    s->n = s->total = s->in_lens = 0;
    s->truncated = s->demo = 0;
    s->home_lat = lat;
    s->home_lon = lon;
}

/* a character machine, the planes' (sky_read): strings and their escapes, the depth of {}[]. the list starts at the
 * [ after "features" at the top level, each { at depth 3 is a Feature, copied out till its } and read then */
void sea_read(sea_reader_t *r, const char *data, int len)
{
    for (int i = 0; i < len; i++) {
        const char ch = data[i];
        if (r->state == 1 && r->depth >= 3) {
            if (r->objn < SEA_OBJ - 1) r->obj[r->objn++] = ch;
            else r->too_long = 1;
        }
        if (r->in_str) {
            if (r->esc) r->esc = 0;
            else if (ch == '\\') r->esc = 1;
            else if (ch == '"') r->in_str = 0;
            else if (r->depth == 1 && r->keyn < (int)sizeof r->key - 1) r->key[r->keyn++] = ch;
            continue;
        }
        if (ch == '"') {
            r->in_str = 1;
            if (r->depth == 1) { r->keyn = 0; memset(r->key, 0, sizeof r->key); }
            continue;
        }
        if (r->depth == 1 && ch == 't' && !strcmp(r->key, "truncated")) r->s->truncated = 1;   // "truncated":true
        if (ch == '{' || ch == '[') {
            if (r->state == 0 && r->depth == 1 && ch == '[' && !strcmp(r->key, "features")) r->state = 1;
            r->depth++;
            if (r->state == 1 && r->depth == 3 && ch == '{') {   // a Feature begins
                r->obj[0] = ch;
                r->objn = 1;
                r->too_long = 0;
            }
        } else if (ch == '}' || ch == ']') {
            r->depth--;
            if (r->state == 1 && r->depth == 2 && ch == '}') {   // and ends
                vessel_t v;
                r->obj[r->objn] = 0;
                r->s->total++;
                if (!r->too_long && feature(r, &v)) {
                    r->s->in_lens += v.kind != SEAK_ATON && v.dist <= r->s->lens_km;
                    keep(r, &v);
                }
            } else if (r->state == 1 && r->depth == 1) {
                r->state = 2;
            }
        }
    }
}

/* whole only with its list closed. a stream cut in the middle of it (the heap short: 36858 bytes of 102 KB, HTTP 200,
 * on both CYDs, 2026-12-09) held the ships of its first part, not the nearest: the table before stays, said to be old */
int sea_read_end(sea_reader_t *r)
{
    if (r->state != 2) return -1;
    r->s->updated = r->now ? r->now : 1u;
    r->s->status = SEA_OK;
    r->s->http = 200;
    return r->s->n;
}

/* --- what is known of a ship --- */

int vessel_moving(const vessel_t *v)
{
    if (v->kind == SEAK_ATON || !(v->has & SEA_SOG) || v->sog10 < 5) return 0;   // a search and rescue plane moves too
    return !(v->has & SEA_NAV) || (v->nav != 1 && v->nav != 5 && v->nav != 6);
}

float vessel_head(const vessel_t *v)
{
    if (v->has & SEA_HDG) return (float)v->heading;
    if ((v->has & SEA_COG) && vessel_moving(v)) return v->cog10 * 0.1f;   // the course of one standing still says nothing
    return -1.0f;
}

void vessel_now(const sea_t *s, const vessel_t *v, uint32_t now, float *x, float *y)
{
    *x = v->x;
    *y = v->y;
    float dt = (float)(int32_t)(now - v->seen) / 1000.0f;
    if (dt > (float)SEA_GUESS_S) dt = (float)SEA_GUESS_S;
    if (dt > 0.0f && vessel_moving(v) && (v->has & SEA_COG)) {
        const float km = v->sog10 * 0.1f * 1.852f * dt / 3600.0f, a = v->cog10 * 0.1f * D2R_F;
        *x += km * sinf(a);
        *y += km * cosf(a);
    }
    const uint32_t t = now - s->glided;
    if ((v->gx || v->gy) && t < SEA_GLIDE_MS) {        // the way still to go, eased at both ends
        const float q = (float)t / (float)SEA_GLIDE_MS, left = 1.0f - q * q * (3.0f - 2.0f * q);
        *x += v->gx * 0.001f * left;
        *y += v->gy * 0.001f * left;
    }
}

void sea_glide(sea_t *to, const sea_t *from, uint32_t now)
{
    to->glided = now;
    for (int i = 0; i < to->n; i++) to->v[i].gx = to->v[i].gy = 0;
    // another home: the places are counted from another point, nothing to slide from
    if (!from || from->home_lat != to->home_lat || from->home_lon != to->home_lon) return;
    for (int i = 0; i < to->n; i++) {
        vessel_t *v = &to->v[i];
        for (int k = 0; k < from->n; k++) {
            if (from->v[k].mmsi != v->mmsi) continue;
            float ox, oy, nx, ny;
            vessel_now(from, &from->v[k], now, &ox, &oy);
            vessel_now(to, v, now, &nx, &ny);
            const float dx = (ox - nx) * 1000.0f, dy = (oy - ny) * 1000.0f;
            if (fabsf(dx) < 20000.0f && fabsf(dy) < 20000.0f) {   // farther is a new place, not a way there
                v->gx = (int16_t)lroundf(dx);
                v->gy = (int16_t)lroundf(dy);
            }
            break;
        }
    }
}

int sea_class(const vessel_t *v)
{
    if (v->kind != SEAK_VESSEL) return 0;
    if ((v->type >= 60 && v->type <= 69) || (v->type >= 40 && v->type <= 49)) return 3;
    if (v->type >= 70 && v->type <= 79) return 2;
    if (v->type >= 80 && v->type <= 89) return 1;
    return 0;
}

const char *sea_type_name(const vessel_t *v)
{
    const int t = v->type;
    if (v->kind == SEAK_SAR) return "SEARCH AND RESCUE";
    if (v->kind == SEAK_ATON) {                         // ITU-R M.1371's aids to navigation
        if (t >= 20 && t <= 23) return "CARDINAL BUOY";
        if (t == 24) return "PORT BUOY";
        if (t == 25) return "STARBOARD BUOY";
        if (t == 26 || t == 27) return "CHANNEL BUOY";
        if (t == 28) return "DANGER BUOY";
        if (t == 29) return "SAFE WATER BUOY";
        if (t == 30) return "SPECIAL BUOY";
        if (t == 31) return "LIGHT VESSEL";
        if (t >= 9 && t <= 19) return "BEACON";
        if (t >= 5 && t <= 8) return "LIGHT";
        if (t == 2) return "RACON";
        if (t == 3) return "STRUCTURE";
        return "AID TO NAVIGATION";
    }
    if (t >= 20 && t <= 29) return "WING IN GROUND";
    if (t >= 40 && t <= 49) return "HIGH SPEED CRAFT";
    if (t >= 60 && t <= 69) return "PASSENGER";
    if (t >= 70 && t <= 79) return "CARGO";
    if (t >= 80 && t <= 89) return "TANKER";
    switch (t) {
    case 30: return "FISHING";
    case 31:
    case 32: return "TOWING";
    case 33: return "DREDGER";
    case 34: return "DIVING";
    case 35: return "MILITARY";
    case 36: return "SAILING";
    case 37: return "PLEASURE CRAFT";
    case 50: return "PILOT";
    case 51: return "SEARCH AND RESCUE";
    case 52: return "TUG";
    case 53: return "PORT TENDER";
    case 54: return "ANTI-POLLUTION";
    case 55: return "LAW ENFORCEMENT";
    case 58: return "MEDICAL";
    default: return "VESSEL";
    }
}

const char *sea_nav_name(const vessel_t *v)
{
    static const char *const N[16] = { "UNDER WAY", "AT ANCHOR", "NOT UNDER COMMAND", "RESTRICTED", "CONSTRAINED", "MOORED",
                                       "AGROUND", "FISHING", "SAILING", NULL, NULL, NULL, NULL, NULL, "AIS-SART ACTIVE", NULL };
    return v->has & SEA_NAV ? N[v->nav & 15] : NULL;
}

const char *sea_src_name(int src)
{
    switch (src) {
    case SEAS_OPENWATERS:   return "OPEN WATERS";
    case SEAS_AISHUB:       return "AISHUB";
    case SEAS_AISSTREAM:    return "AISSTREAM";
    case SEAS_BARENTSWATCH: return "BARENTSWATCH";
    case SEAS_DIGITRAFFIC:  return "DIGITRAFFIC";
    default:                return NULL;
    }
}

/* --- the made-up sea: no WiFi, the PC preview and the twin. owls of every kind, at fractions of the scope's
 * radius from home when the clock was 0, each going its own way and coming in again on the other side --- */

static const struct {
    const char *name, *dest, *flag;
    uint8_t kind, type, nav;
    float sog, cog;
    int16_t heading;
    uint16_t len;
    uint8_t beam;
    float draught, fx, fy;
} FLEET[] = {
    { "SNOWY OWL", "NL RTM", "NO", SEAK_VESSEL, 70, 0, 13.8f, 62.0f, 63, 189, 28, 9.6f, -0.55f, -0.30f },
    { "BARN OWL", "DE HAM", "LR", SEAK_VESSEL, 80, 0, 11.2f, 244.0f, 242, 228, 32, 12.1f, 0.60f, 0.25f },
    { "OWL EXPRESS", "OWL ISLAND", "DK", SEAK_VESSEL, 60, 0, 19.6f, 318.0f, 318, 124, 22, 5.2f, 0.20f, -0.50f },
    { "EAGLE OWL", "", "NL", SEAK_VESSEL, 52, 0, 7.9f, 105.0f, 104, 32, 11, 4.4f, -0.18f, 0.12f },
    { "TAWNY", "", "SE", SEAK_VESSEL, 36, 8, 5.4f, 200.0f, 203, 12, 4, 1.8f, 0.10f, 0.42f },
    { "LITTLE OWL", "", "NO", SEAK_VESSEL, 37, 5, 0.0f, 0.0f, 300, 11, 4, 0.0f, 0.05f, -0.08f },
    { "OWL STAR", "SG SIN", "MT", SEAK_VESSEL, 70, 1, 0.1f, 0.0f, 220, 160, 26, 8.9f, -0.38f, 0.48f },
    { "HAWK OWL", "", "FO", SEAK_VESSEL, 30, 7, 3.1f, 140.0f, 138, 24, 7, 3.0f, 0.45f, -0.62f },
    { "OWL PILOT", "", "NO", SEAK_VESSEL, 50, 0, 15.5f, 20.0f, 21, 18, 5, 1.6f, -0.05f, -0.30f },
    { "GREAT GREY", "", "PA", SEAK_VESSEL, 80, 5, 0.0f, 0.0f, 75, 183, 32, 10.4f, 0.12f, 0.10f },
    { "OWL SPIRIT", "OWL ISLAND", "NO", SEAK_VESSEL, 40, 0, 27.0f, 95.0f, 95, 42, 11, 1.9f, -0.70f, 0.05f },
    { "FAIRWAY 1", "", "", SEAK_ATON, 24, 15, 0.0f, 0.0f, -1, 0, 0, 0.0f, -0.25f, -0.05f },
    { "FAIRWAY 2", "", "", SEAK_ATON, 25, 15, 0.0f, 0.0f, -1, 0, 0, 0.0f, -0.22f, 0.02f },
};

static float wrap_in(float v, float h)
{
    const float w = 2.0f * h;
    v = fmodf(v + h, w);
    if (v < 0.0f) v += w;
    return v - h;
}

int sea_demo_json(char *buf, int cap, float lat, float lon, float km, uint32_t now)
{
    const float t = (float)(now % 86400000u) / 1000.0f, edge = km * 1.25f;
    const float kx = 111.320f * cosf(lat * D2R_F);
    int n = snprintf(buf, (size_t)cap, "{\"type\":\"FeatureCollection\",\"features\":[");
    for (int i = 0; i < (int)(sizeof FLEET / sizeof FLEET[0]) && n < cap - 600; i++) {
        const float v = FLEET[i].sog * 1.852f / 3600.0f, a = FLEET[i].cog * D2R_F;   // km a second, its course
        const float x = wrap_in(FLEET[i].fx * km + v * sinf(a) * t, edge), y = wrap_in(FLEET[i].fy * km + v * cosf(a) * t, edge);
        n += snprintf(buf + n, (size_t)(cap - n), "%s{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\",\"coordinates\":[%.5f,%.5f]},"
                      "\"properties\":{\"name\":\"%s\",\"kind\":\"%s\",\"type\":%d,\"source\":\"demo\"",
                      i ? "," : "", (double)(lon + x / kx), (double)(lat + y / 110.574f), FLEET[i].name,
                      FLEET[i].kind == SEAK_ATON ? "aton" : "vessel", FLEET[i].type);
        if (FLEET[i].kind == SEAK_ATON) {
            n += snprintf(buf + n, (size_t)(cap - n), ",\"mmsi\":%u}}", 992570001u + (unsigned)i);
            continue;
        }
        n += snprintf(buf + n, (size_t)(cap - n), ",\"mmsi\":%u,\"nav_status\":%d,\"sog\":%.1f,\"cog\":%.1f,\"heading\":%d,"
                      "\"length\":%d,\"beam\":%d,\"draught\":%.1f,\"flag\":\"%s\",\"destination\":\"%s\"}}",
                      257000100u + (unsigned)i, FLEET[i].nav, (double)FLEET[i].sog, (double)FLEET[i].cog, FLEET[i].heading,
                      FLEET[i].len, FLEET[i].beam, (double)FLEET[i].draught, FLEET[i].flag, FLEET[i].dest);
    }
    n += snprintf(buf + n, (size_t)(cap - n), "]}");
    return n < cap ? n : cap - 1;
}
