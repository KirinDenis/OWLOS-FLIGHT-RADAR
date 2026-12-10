#include "air.h"
#include <math.h>
#include <string.h>

#define GONE_MS 90000u             /* not heard this long: gone. in FIND the others are listened for every 10 s only */
#define FAST_MS 1500.0f
#define SLOW_MS 10000.0f

/* signed: a time a moment after now would look 49 days old */
static int32_t since(uint32_t now, uint32_t t) { return (int32_t)(now - t); }

/* --- a visit --- */

void air_visit_begin(air_visit_t *v, int ch)
{
    v->ch = (uint8_t)ch;
    v->nets = 0;
    v->ms = 0;
    v->frames = 0;
    v->busy = 0;
    v->timed = 0;
    v->last = 0;
}

uint32_t air_time(int len, int ht, int rate, int mcs, int wide, int sgi, int more)
{
    if (ht) {                                          // the data bits of a 4 us symbol, one stream
        static const uint16_t N20[8] = { 26, 52, 78, 104, 156, 208, 234, 260 }, N40[8] = { 54, 108, 162, 216, 324, 432, 486, 540 };
        const uint32_t bits = (uint32_t)(wide ? N40 : N20)[mcs & 7] * (1u + (((uint32_t)mcs >> 3) & 3u));
        const uint32_t sym = ((uint32_t)len * 8u + 22u + bits - 1u) / bits;
        return (more ? 0u : 42u) + (sgi ? sym * 18u / 5u : sym * 4u);
    }
    static const uint8_t CCK[4] = { 10, 20, 55, 110 };     // 100 kbit/s: 1, 2, 5.5, 11
    static const uint8_t OFDM[8] = { 192, 96, 48, 24, 216, 144, 72, 36 };   // bits a symbol: 48, 24, 12, 6, 54, 36, 18, 9 Mbit/s
    if (rate < 8) return (rate & 4 ? 96u : 192u) + (uint32_t)len * 80u / CCK[rate & 3];
    const uint32_t bits = OFDM[rate & 7];
    return 26u + ((uint32_t)len * 8u + 22u + bits - 1u) / bits * 4u;
}

static air_heard_t *heard(air_visit_t *v, const uint8_t *bssid)
{
    for (int i = 0; i < v->nets; i++) if (!memcmp(v->h[i].bssid, bssid, 6)) return &v->h[i];
    if (v->nets >= AIR_HEARD) return NULL;
    air_heard_t *h = &v->h[v->nets++];
    memset(h, 0, sizeof *h);
    memcpy(h->bssid, bssid, 6);
    h->devices = h->load = -1;
    return h;
}

// its RSN tag: WPA2, or WPA3 when one of the ways in it offers is (SAE, OWE)
static int rsn(const uint8_t *d, int n)
{
    int at = 6;                                        // past its version and the group's cipher
    if (at + 2 > n) return AIR_WPA2;
    at += 2 + 4 * (d[at] | d[at + 1] << 8);
    if (at + 2 > n) return AIR_WPA2;
    int ways = d[at] | d[at + 1] << 8;
    for (at += 2; ways-- > 0 && at + 4 <= n; at += 4) {
        if (d[at] != 0x00 || d[at + 1] != 0x0F || d[at + 2] != 0xAC) continue;
        const int t = d[at + 3];
        if (t == 8 || t == 9 || t == 18 || t == 24 || t == 25) return AIR_WPA3;
    }
    return AIR_WPA2;
}

static void beacon(air_heard_t *h, const uint8_t *p, int len)
{
    const int caps = p[34] | p[35] << 8;
    int sec = -1, wpa = 0, real = 0;
    h->beacon = 1;
    h->gen = 3;
    for (int at = 36; at + 2 <= len;) {
        const int id = p[at], n = p[at + 1];
        const uint8_t *d = p + at + 2;
        if (at + 2 + n > len) break;                   // cut short, or not a tag
        if (id == 0 && n <= 32) {
            for (int i = 0; i < n; i++) if (d[i]) real = 1;   // a hidden one sends none, or that many zeros
            if (real) {
                memcpy(h->ssid, d, (size_t)n);
                h->ssid_len = (uint8_t)n;
            }
        } else if (id == 3 && n >= 1) {
            h->ch = d[0];
        } else if (id == 11 && n >= 3) {               // how many devices are on it, how busy its channel is: some say
            h->devices = (int16_t)((d[0] | d[1] << 8) & 0x7FFF);
            h->load = d[2];
        } else if (id == 45 && h->gen < 4) {
            h->gen = 4;
        } else if (id == 48) {
            sec = rsn(d, n);
        } else if (id == 61 && n >= 2) {               // its channel again, and the half beside it
            if (!h->ch) h->ch = d[0];
            h->side = (int8_t)((d[1] & 3) == 1 ? 1 : (d[1] & 3) == 3 ? -1 : 0);
        } else if (id == 221 && n >= 4 && d[0] == 0x00 && d[1] == 0x50 && d[2] == 0xF2 && d[3] == 1) {
            wpa = 1;
        } else if (id == 255 && n >= 1) {
            if (d[0] == 35 && h->gen < 6) h->gen = 6;
            if (d[0] == 108) h->gen = 7;
        }
        at += 2 + n;
    }
    h->sec = (uint8_t)(sec >= 0 ? sec : wpa ? AIR_WPA : caps & 0x0010 ? AIR_WEP : AIR_OPEN);
}

void air_frame(air_visit_t *v, const uint8_t *p, int len, int rssi, uint32_t at, uint32_t us, int good)
{
    if (len < 10) return;
    if (v->frames < 65535) v->frames++;
    /* how long the channel is taken: the frame, and after it what its header keeps the channel for (the answers to it,
     * and the fast frames behind a CTS that this radio cannot read itself). such spans lie over one another: each
     * counts from where the last one ended */
    uint32_t keep = good ? (uint32_t)(p[2] | p[3] << 8) : 0u;
    if (keep >= 32768u) keep = 0;                      // not a time: a station's number
    if (keep > 8000u) keep = 8000u;
    const uint32_t end = at + keep;
    uint32_t from = at - us;
    if (v->timed && (int32_t)(v->until - from) > 0) from = v->until;
    if ((int32_t)(end - from) > 0) {
        v->busy += end - from;
        v->until = end;
        v->timed = 1;
    }
    if (!good || len < 24) return;
    const int type = (p[0] >> 2) & 3, sub = p[0] >> 4, way = p[1] & 3;
    const uint8_t *bssid;
    int own = 0;                                       // the network's own frame: how loud it is
    if (type == 0) {
        if (sub != 8 && sub != 5) return;
        if (len < 36) return;
        bssid = p + 16;
        own = 1;
    } else if (type == 2 && way != 3) {
        bssid = way == 1 ? p + 4 : way == 2 ? p + 10 : p + 16;
        own = way == 2;
    } else {
        return;
    }
    if (bssid[0] & 1) return;                          // everybody's, nobody's
    air_heard_t *h = heard(v, bssid);
    if (!h) return;
    h->us += us;
    if (type == 0) beacon(h, p, len);
    if (own && h->n < 65535) {
        h->level += rssi;
        h->n++;
    }
}

/* --- the air --- */

void air_begin(air_t *a, uint32_t now)
{
    memset(a, 0, sizeof *a);
    a->next_id = 1;
    a->scale = 1.0f;
    a->hist_s = now / 1000u;
    a->began = now;
}

int air_new(const air_t *a, const air_net_t *n, uint32_t now)
{
    return since(n->first, a->began) > 60000 && since(now, n->first) < 60000;   // a faint one is heard only now and then
}

const air_net_t *air_find(const air_t *a, uint16_t id)
{
    for (int i = 0; id && i < a->nets; i++) if (a->net[i].id == id) return &a->net[i];
    return NULL;
}

const air_net_t *air_mine(const air_t *a)
{
    static const uint8_t none[6];
    if (!memcmp(a->mine, none, 6)) return NULL;
    for (int i = 0; i < a->nets; i++) if (!memcmp(a->net[i].bssid, a->mine, 6)) return &a->net[i];
    return NULL;
}

/* a new one: full, in place of the quietest or the longest not heard, never the board's own. or not at all */
static air_net_t *add(air_t *a, const air_heard_t *h, float level, uint32_t now)
{
    air_net_t *n = NULL;
    if (a->nets < AIR_NETS) {
        a->order[a->nets] = a->nets;
        n = &a->net[a->nets++];
    } else {
        float worst = level;
        for (int i = 0; i < a->nets; i++) {
            const float s = a->net[i].slow - (float)since(now, a->net[i].last) * 0.001f;
            if (s < worst && memcmp(a->net[i].bssid, a->mine, 6)) { worst = s; n = &a->net[i]; }
        }
        if (!n) return NULL;
    }
    memset(n, 0, sizeof *n);
    n->id = a->next_id++;
    if (!a->next_id) a->next_id = 1;
    memcpy(n->bssid, h->bssid, 6);
    n->level = n->slow = level;
    n->first = n->last = now;
    n->devices = n->load = -1;
    memset(n->hist, AIR_NONE, sizeof n->hist);
    return n;
}

static void sort(air_t *a)
{
    for (int i = 1; i < a->nets; i++) {
        const uint8_t k = a->order[i];
        int j = i - 1;
        while (j >= 0 && a->net[a->order[j]].slow < a->net[k].slow) { a->order[j + 1] = a->order[j]; j--; }
        a->order[j + 1] = k;
    }
}

/* what the routers on a channel say of it, the near ones more than the far ones. -1: none does. some say 0 always */
static float said(const air_t *a, int ch)
{
    float sum = 0, w = 0;
    for (int i = 0; i < a->nets; i++) {
        const air_net_t *n = &a->net[i];
        if (n->ch != ch || n->load <= 0) continue;
        const float k = fmaxf(n->slow + 98.0f, 3.0f);
        sum += k * (float)n->load / 255.0f;
        w += k;
    }
    return w > 0 ? sum / w : -1.0f;
}

static void weigh(air_t *a)
{
    float s[AIR_CH + 1], theirs = 0, ours = 0;
    for (int c = 1; c <= AIR_CH; c++) {
        s[c] = a->known[c] ? said(a, c) : -1.0f;
        if (s[c] < 0) continue;
        theirs += s[c];
        ours += a->heard[c];
    }
    if (theirs > 0) a->scale = fminf(fmaxf(theirs / fmaxf(ours, 0.01f), 1.0f), 5.0f);
    for (int c = 1; c <= AIR_CH; c++) a->busy[c] = fminf(fmaxf(s[c] >= 0 ? s[c] : a->heard[c] * a->scale, a->heard[c]), 1.0f);
}

void air_take(air_t *a, const air_visit_t *v, uint32_t now)
{
    if (v->ch < 1 || v->ch > AIR_CH || !v->ms) return;
    const float all = (float)v->ms * 1000.0f;
    const float busy = fminf((float)v->busy / all, 1.0f);
    a->frames += v->frames;
    a->heard[v->ch] += (busy - a->heard[v->ch]) * (a->known[v->ch] ? 0.3f : 1.0f);
    a->known[v->ch] = 1;
    for (int i = 0; i < a->nets; i++) {                // on this channel and silent: its share goes down as well
        if (a->net[i].ch == v->ch) a->net[i].share *= 0.7f;
    }
    for (int i = 0; i < v->nets; i++) {
        const air_heard_t *h = &v->h[i];
        const float level = h->n ? (float)h->level / h->n : -100.0f;
        air_net_t *n = NULL;
        for (int k = 0; k < a->nets && !n; k++) if (!memcmp(a->net[k].bssid, h->bssid, 6)) n = &a->net[k];
        if (!n) {                                      // only a beacon says what it is: without one it waits
            if (!h->beacon || !h->n || !(n = add(a, h, level, now))) continue;
        }
        if (h->beacon) {
            if (h->ssid_len) {
                memcpy(n->ssid, h->ssid, h->ssid_len);
                n->ssid[h->ssid_len] = 0;
            }
            n->ch = h->ch >= 1 && h->ch <= AIR_CH ? h->ch : v->ch;
            n->sec = h->sec;
            n->gen = h->gen;
            n->side = h->side;
            n->devices = h->devices;
            n->load = h->load;
        }
        /* the channels lie over one another: a near network on 6 is heard on 5 and on 4 too, weaker. only on its own
         * channel is its level its own */
        if (n->ch != v->ch) continue;
        n->share += 0.3f * fminf((float)h->us / all, 1.0f);
        if (!h->n) continue;
        const float dt = (float)since(now, n->last) + 1.0f;
        n->level += (level - n->level) * dt / (FAST_MS + dt);
        n->slow += (level - n->slow) * dt / (SLOW_MS + dt);
        n->last = now;
    }
    weigh(a);
    if (v->last) {                                     // once round: a row of BUSY, and the list in its new order
        for (int c = 1; c <= AIR_CH; c++) a->row[a->row_at][c] = (uint8_t)lroundf(a->busy[c] * 255.0f);
        a->row_at = (uint8_t)((a->row_at + 1) % AIR_ROWS);
        if (a->rows < AIR_ROWS) a->rows++;
        a->rounds++;
        sort(a);
    }
    a->ch = v->ch;
}

void air_tick(air_t *a, uint32_t now)
{
    const uint32_t s = now / 1000u;
    for (int step = 0; a->hist_s != s && step < AIR_HIST; step++) {
        a->hist_s++;
        for (int i = 0; i < a->nets; i++) {
            air_net_t *n = &a->net[i];
            n->hist[n->head] = since(now, n->last) < 8000 ? (int8_t)lroundf(n->level) : AIR_NONE;
            n->head = (uint8_t)((n->head + 1) % AIR_HIST);
        }
    }
    a->hist_s = s;
    for (int i = 0; i < a->nets;) {
        if (since(now, a->net[i].last) <= (int32_t)GONE_MS) { i++; continue; }
        const int end = a->nets - 1;                   // the last one takes its place, in the list as well
        int k = 0;
        for (int j = 0; j < a->nets; j++) if (a->order[j] != i) a->order[k++] = a->order[j];
        for (int j = 0; j < end; j++) if (a->order[j] == end) a->order[j] = (uint8_t)i;
        a->net[i] = a->net[end];
        a->nets--;
    }
}

// the slope of the last ten seconds, least squares
float air_trend(const air_net_t *n)
{
    float sx = 0, sy = 0, sxx = 0, sxy = 0;
    int c = 0;
    for (int i = 0; i < 10; i++) {
        const int8_t v = n->hist[(n->head + AIR_HIST - 1 - i) % AIR_HIST];
        if (v == AIR_NONE) continue;
        sx -= (float)i; sy += v; sxx += (float)(i * i); sxy -= (float)(i * v);
        c++;
    }
    const float den = (float)c * sxx - sx * sx;
    return c < 6 || den < 0.001f ? 0.0f : ((float)c * sxy - sx * sy) / den * 10.0f;
}

// -38 dBm a metre away, and 28 dB for each ten times further: a flat with walls
float air_metres(float level) { return powf(10.0f, (-38.0f - level) / 28.0f); }

// a network takes its own channel and two each side, a 40 MHz one four more on its wide side
int air_reaches(const air_net_t *n, int ch)
{
    const int lo = n->ch - 2 - (n->side < 0 ? 4 : 0), hi = n->ch + 2 + (n->side > 0 ? 4 : 0);
    return ch >= lo && ch <= hi;
}

int air_on_channel(const air_t *a, int ch)
{
    int c = 0;
    for (int i = 0; i < a->nets; i++) c += air_reaches(&a->net[i], ch);
    return c;
}

/* what a network put on ch would have to share: how busy the channels under it are, the nearer the more, and the
 * networks that reach in, a loud one more than a faint one. the board's own is not counted: it would move */
float air_load(const air_t *a, int ch)
{
    static const float W[3] = { 1.0f, 0.6f, 0.3f };
    const air_net_t *mine = air_mine(a);
    float sum = 0, w = 0;
    for (int c = ch - 2; c <= ch + 2; c++) {
        if (c < 1 || c > AIR_CH || !a->known[c]) continue;
        const float k = W[c < ch ? ch - c : c - ch];
        float b = a->busy[c];
        if (mine && mine->ch == c) b = fmaxf(b - mine->share, 0);
        sum += k * b;
        w += k;
    }
    float load = w > 0 ? sum / w : 0;
    for (int i = 0; i < a->nets; i++) {
        const air_net_t *n = &a->net[i];
        if (n != mine && air_reaches(n, ch)) load += 0.04f * fminf(fmaxf((n->slow + 95.0f) / 45.0f, 0.1f), 1.0f);
    }
    return load;
}

int air_quietest(const air_t *a)
{
    static const uint8_t C[3] = { 1, 6, 11 };
    if (a->rounds < 2) return 0;
    const air_net_t *mine = air_mine(a);
    int best = 0;
    float bl = 1e9f;
    for (int i = 0; i < 3; i++) {                      // the board's own a little ahead: a change has to be worth it
        const float l = air_load(a, C[i]) - (mine && mine->ch == C[i] ? 0.03f : 0);
        if (l < bl) { bl = l; best = C[i]; }
    }
    return best;
}
