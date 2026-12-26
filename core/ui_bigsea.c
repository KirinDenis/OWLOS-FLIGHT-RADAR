/* the big face's SHIPS (0.19): the desk's SHIPS on the S3 boards with an RGB panel of 800x480 and more (config.h
 * RADAR_BIG). the mock's (radar-big-mock, ships.js): the radar's own scope as tall as the glass on the left, its rings and
 * compass, SHIPS' point in its middle and the map round it in the desk's light (by day the site's map's colours, by night
 * the theme's: ui_bigdesk.c bigdesk_frame works them out every frame); the ships on it in place of the planes, as ui_sea.c
 * draws them: a mark along the bow, filled under way, an outline standing still, its hull to scale when it is long enough,
 * its speed line ahead of it. on the right a column: the clock, how many ships there are and of what kind, or a picked
 * one's card, then a strip for each of the nearest. drawn in the glass's own pixels, uu() the mock's u().
 * on the boards with the moving layer (RADAR_OVERLAY) the background is drawn on the other core from a copy of ui_t: the
 * glass, the map, the rings, the compass and the column. the ships, their speed lines and their labels are the moving
 * layer's, placed once a frame here (bigsea_frame) on the UI's own task; the panel adds the sweep itself */
#include "ui_big.h"

#if BIG_OWN && DESK_SQUARE                             /* not on the tube's board (ui_int.h) */

#define LUT_N    (BIGR_R * BIGR_R / 64 + 2)
#define DAY_EDGE RGB(23, 50, 79)                        /* the day map's dark (ui_bigdesk.c): the marks' rims by day */
#define DUSK     RGB(255, 146, 64)                      /* the low sun's warmth */

static CORE_BIG struct {                                /* (in PSRAM where the UI is: the internal RAM is short) */
    int     ready;
    int     sc, r;                                      /* the scope's middle (x and y), its range ring */
    box_t   col, over, card, home, gear, next, close;   /* the column, the overview, a picked ship's card, its keys */
    int     strip_h, strip_gap, strip_end;
    float   mark;                                       /* a ship's mark, times (ui_sea.c sea_size) */
    uint8_t lut[LUT_N];                                 /* how far out on the scope, 255 the ring, by the distance squared / 64 */
} L;

static void lay(void)
{
    if (L.ready) return;
    L.sc = BH / 2;
    L.r = BIGR_R;
    const int cx = BH + uu(16);
    L.col = (box_t){ cx, 0, BW - cx - uu(8), BH };
    L.over = (box_t){ cx, uu(40), L.col.w, uu(150) };
    L.card = (box_t){ cx, uu(40), L.col.w, uu(244) };
    const int right = L.card.x + L.card.w - uu(12);
    L.close = (box_t){ right - uu(28), L.card.y + uu(6), uu(32), uu(24) };
    L.next = (box_t){ L.close.x - uu(62), L.card.y + uu(6), uu(56), uu(24) };
    L.strip_h = uu(37);
    L.strip_gap = uu(3);
    L.strip_end = BH - uu(42);
    L.home = (box_t){ BW - uu(52), uu(4), uu(46), uu(38) };
    L.gear = (box_t){ BW - uu(52), BH - uu(38), uu(46), uu(34) };
    L.mark = 1.4f * BS;
    for (int i = 0; i < LUT_N; i++) {
        const float d = sqrtf((float)i * 64.0f + 32.0f) / (float)L.r;
        L.lut[i] = (uint8_t)(clampf(d, 0, 1) * 255.0f);
    }
    L.ready = 1;
}

/* a ship on the scope this frame, the nearest first: bigsea_frame's, on the UI's own task; the moving layer reads it */
typedef struct {
    uint32_t mmsi;
    uint8_t  i;                                         /* its place in the table */
    float    x, y, vx, vy;                              /* where it is on the glass, and where its speed line ends */
    int16_t  lx, ly, lw;                                /* its label's box, lw 0: none, no room for it */
    char     l2[24];                                    /* its label's second line */
} seaspot_t;
static CORE_BIG seaspot_t s_sp[SEA_MAX];
static int s_n;

static int turning(const ui_t *u) { return u->t_down && u->t_turn == 1 && u->t_moved; }

static float range_unit(const ui_t *u) { return range_km(&u->cfg) / unit_km(u->cfg.dist_unit); }

static void range_value(float v, char *b, int sz)
{
    if (fabsf(v - roundf(v)) < 0.05f) snprintf(b, (size_t)sz, "%d", (int)lroundf(v));
    else snprintf(b, (size_t)sz, v < 100 ? "%.1f" : "%.0f", (double)v);
}

/* its colour, by what it carries (ui_sea.c sea_colour): a distress beacon, and a ship whose own says so, the alarm's */
static uint32_t colour(const vessel_t *v)
{
    if (v->kind == SEAK_SAR || ((v->has & SEA_NAV) && v->nav == 14)) return C_ALARM;
    switch (sea_class(v)) {
    case 1:  return C_LOW;
    case 2:  return C_PRIM;
    case 3:  return C_FOCUS;
    default: return C_DIM;
    }
}

/* ink on the scope: the theme's by night, the day map's dark by day, as the light map has its marks */
static uint32_t ink(const ui_t *u, uint32_t c) { return mixc(c, DAY_EDGE, smooth(0.35f, 0.75f, u->big.day)); }

static int by_day(const ui_t *u) { return u->big.day > 0.55f; }

static const vessel_t *by_mmsi(const ui_t *u, uint32_t mmsi, int *at)
{
    const sea_t *s = u->sea;
    for (int i = 0; s && mmsi && i < s->n; i++) {
        if (s->v[i].mmsi == mmsi) {
            if (at) *at = i;
            return &s->v[i];
        }
    }
    return NULL;
}

/* --- once a frame, on the UI's own task: the ships on the scope and their labels, the strips' order --- */
void bigsea_frame(ui_t *u)
{
    lay();
    bigsea_t *b = &u->bigs;
    if (turning(u)) b->turned_at = u->now | 1u;
    const sea_t *s = u->sea;
    s_n = 0;
    if (!s || !u->sea_n) {                             // sea_frame (ui_scope.c) found none round the point, or no table
        b->nkeep = 0;
        return;
    }
    // the strips keep their places a while: rows that jump cannot be read. the ships alone, the buoys are not listed
    if (!b->nkeep || u->now - b->kept_at >= 3000u) {
        b->kept_at = u->now;
        b->nkeep = 0;
        for (int q = 0; q < u->sea_n; q++) {
            const vessel_t *v = &s->v[u->sea_order[q]];
            if (v->kind != SEAK_ATON) b->keep[b->nkeep++] = v->mmsi;
        }
    }
    const float rk = range_km(&u->cfg), k = (float)L.r / rk, C = (float)L.sc, R = (float)L.r;
    const float cu = cosf((float)u->cfg.up * D2R), su = sinf((float)u->cfg.up * D2R);
    for (int q = 0; q < u->sea_n; q++) {               // nearest first, in range (sea_frame), the ships before the buoys
        const int i = u->sea_order[q];
        const vessel_t *v = &s->v[i];
        seaspot_t *sp = &s_sp[s_n++];
        float x, y;
        vessel_now(s, v, u->now, &x, &y);
        sp->mmsi = v->mmsi;
        sp->i = (uint8_t)i;
        sp->x = sp->vx = C + (x * cu - y * su) * k;
        sp->y = sp->vy = C - (x * su + y * cu) * k;
        sp->lw = 0;
        if (vessel_moving(v) && (v->has & SEA_COG)) {  // its speed line: a quarter of the range at 20 knots, at any range
            const float a = (v->cog10 * 0.1f - (float)u->cfg.up) * D2R, len = v->sog10 * 0.1f * R / 80.0f;
            float ex = sp->x + sinf(a) * len, ey = sp->y - cosf(a) * len;
            const float dx = ex - C, dy = ey - C, d = sqrtf(dx * dx + dy * dy);
            if (d > R) {                               // short of the ring: where the line crosses it
                const float px = sp->x - C, py = sp->y - C, lx = ex - sp->x, ly = ey - sp->y;
                const float A = lx * lx + ly * ly, B = px * lx + py * ly, Q = px * px + py * py - R * R;
                const float disc = B * B - A * Q, t = A > 0.0f && disc >= 0.0f ? (-B + sqrtf(disc)) / A : 0.0f;
                ex = sp->x + lx * clampf(t, 0, 1);
                ey = sp->y + ly * clampf(t, 0, 1);
            }
            if (len >= 3.0f) {
                sp->vx = ex;
                sp->vy = ey;
            }
        }
    }
    // each label where it covers no ship, no other label, nor the compass's letters or the corners' words, the picked
    // one's first; none where there is no room: the strips name it. the buoys only from 5 km in, where they are seen
    static CORE_BIG box_t box[2 * SEA_MAX + 8];
    int nb = 0;
    for (int d = 0; d < 360; d += 90) {
        const float a = ((float)d - (float)u->cfg.up) * D2R;
        const float x = C + sinf(a) * (R + (float)uu(12)), y = C - cosf(a) * (R + (float)uu(12));
        box[nb++] = (box_t){ (int)x - uu(10), (int)y - uu(11), uu(20), uu(22) };
    }
    box[nb++] = (box_t){ 0, 0, uu(140), uu(52) };
    box[nb++] = (box_t){ 0, BH - uu(46), uu(120), uu(46) };
    box[nb++] = (box_t){ BH - uu(70), BH - uu(52), uu(70), uu(52) };
    box[nb++] = (box_t){ BH - uu(84), 0, uu(84), uu(30) };
    for (int j = 0; j < s_n; j++) box[nb++] = (box_t){ (int)s_sp[j].x - uu(9), (int)s_sp[j].y - uu(9), uu(18), uu(18) };
    for (int pass = 0; pass < 2; pass++) {
        for (int j = 0; j < s_n; j++) {
            seaspot_t *sp = &s_sp[j];
            const vessel_t *v = &s->v[sp->i];
            const int me = v->mmsi == u->sea_sel;
            if (me != (pass == 0)) continue;
            if (!me && v->kind == SEAK_ATON && rk > 5.0f) continue;
            char nb2[12];
            sea_line(v, sp->l2, sizeof sp->l2);
            const int bw = imx(tw(&FONT_SMALL, sea_name(v, nb2, sizeof nb2), 0), tw(&FONT_SMALL, sp->l2, 0)) + uu(10), bh = uu(36), o = uu(16);
            const int TRY[6][2] = { { o, -bh - uu(4) }, { o, uu(4) }, { -o - bw, -bh - uu(4) }, { -o - bw, uu(4) },
                                    { -bw / 2, -bh - uu(18) }, { -bw / 2, uu(18) } };
            int at = -1;
            for (int t = 0; t < 6 && at < 0; t++) {
                const box_t c = { (int)sp->x + TRY[t][0], (int)sp->y + TRY[t][1], bw, bh };
                if (c.x < 0 || c.y < 0 || c.y + bh > BH || c.x + bw > L.col.x - uu(4)) continue;   // on the glass, short of the column
                const float mx = (float)c.x + (float)bw / 2.0f - C, my = (float)c.y + (float)bh / 2.0f - C;
                if (mx * mx + my * my > (R - (float)uu(8)) * (R - (float)uu(8))) continue;
                int hit = 0;
                for (int e = 0; e < nb && !hit; e++) {
                    hit = c.x < box[e].x + box[e].w && box[e].x < c.x + c.w && c.y < box[e].y + box[e].h && box[e].y < c.y + c.h;
                }
                if (!hit) at = t;
            }
            if (at < 0) {
                if (!me) continue;
                at = 0;
            }
            sp->lx = (int16_t)((int)sp->x + TRY[at][0]);
            sp->ly = (int16_t)((int)sp->y + TRY[at][1]);
            sp->lw = (int16_t)bw;
            if (nb < (int)(sizeof box / sizeof box[0])) box[nb++] = (box_t){ sp->lx, sp->ly, bw, bh };
        }
    }
}

/* --- the background: the glass, the grid, the scope with the map under it in the desk's light --- */

static const map_t *scope_map(const ui_t *u)
{
    const map_t *m = u->map;
    if (!m || !m->ready || !m->tiles || !u->cfg.map || m->lat != mid_lat(u) || m->lon != mid_lon(u)) return NULL;
    int w, h, disc;
    ui_ground_size(&u->cfg, &w, &h, &disc);
    return m->w == w && m->h == h ? m : NULL;          // the look just changed: its map is still being made
}

static inline int wet(int k) { return k == M_WATER || k == M_TEXT || k == M_SOFT || k == M_HALO || k == M_NONE; }

static void ground(const ui_t *u, canvas_t *cv)
{
    const bigdesk_t *b = &u->big;
    const int g = uu(24), R = L.r, sc = L.sc;
    const map_t *m = scope_map(u);
    float gk = 0, cu = 1, su = 0;
    int32_t du = 0, dv = 0, mu = 0, mv = 0;
    if (m) {                                           // which texel under a pixel: north up, a texel a pixel at its range
        gk = m->kpx / ((float)R / range_km(&u->cfg));
        cu = cosf((float)u->cfg.up * D2R);
        su = sinf((float)u->cfg.up * D2R);
        du = (int32_t)lroundf(cu * gk * 65536.0f);
        dv = (int32_t)lroundf(su * gk * 65536.0f);
        mu = m->w * 32768;
        mv = m->h * 32768;
    }
    const uint32_t gl = C_GLASS, pn = C_PANEL;
    const int dusk = b->glow > 0.02f;                  // the low sun's warmth on its side of the scope
    const float sa = (b->az - (float)u->cfg.up) * D2R, sdx = sinf(sa), sdy = -cosf(sa);
    for (int r = 0; r < cv->h; r++) {
        const int y = cv->y0 + r;
        uint32_t *row = cv->px + r * GFX_PW;
        const uint32_t bg = mixc(C_BG0, C_BG1, (float)y / (float)(BH - 1)), line = blend(bg, C_PRIM, 12);   // the grid: .045
        if (y % g == 0) {
            for (int x = 0; x < BW; x++) row[x] = line | GFX_OPAQUE;
        } else {
            for (int x = 0; x < BW; x++) row[x] = (x % g == 0 ? line : bg) | GFX_OPAQUE;
        }
        const int dy = y - sc;
        if (dy <= -R || dy >= R) continue;
        const int half = (int)sqrtf((float)(R * R - dy * dy)), xa = sc - half, xb = sc + half;
        int32_t gu = 0, gv = 0;
        if (m) {
            const float right = (float)(xa - sc), up = (float)-dy;
            gu = mu + (int32_t)lroundf((right * cu + up * su) * gk * 65536.0f);
            gv = mv - (int32_t)lroundf((up * cu - right * su) * gk * 65536.0f);
        }
        for (int x = xa; x <= xb; x++, gu += du, gv += dv) {
            const int dx = x - sc;
            const uint32_t t = L.lut[(uint32_t)(dx * dx + dy * dy) >> 6];
            uint32_t c = blend(row[x], blend(gl, pn, t), 192u + (t * 26u >> 8));   // the glass: .75 in the middle, .85 at the ring
            if (m) {
                const int iu = (int)(gu >> 16), iv = (int)(gv >> 16);
                if (iu >= 0 && iu < m->w && iv >= 0 && iv < m->h) {
                    const int kd = map_at(m, iu, iv);
                    c = b->sea_pal[kd];
                    if (kd == M_WATER) {               // where the water meets the land: its edge in light
                        const int l = iu > 0 ? map_at(m, iu - 1, iv) : kd, rt = iu < m->w - 1 ? map_at(m, iu + 1, iv) : kd;
                        const int a = iv > 0 ? map_at(m, iu, iv - 1) : kd, bl = iv < m->h - 1 ? map_at(m, iu, iv + 1) : kd;
                        if (!wet(l) || !wet(rt) || !wet(a) || !wet(bl)) c = b->shore;
                    }
                }
            }
            if (dusk) {                                // 0 on the sun's side, 1 on the other; screened over, never darker
                const float p = 0.5f - ((float)dx * sdx + (float)dy * sdy) / (2.0f * (float)R);
                float a = p < 0.45f ? 0.55f - 0.37f * p / 0.45f : p < 0.85f ? 0.18f * (1.0f - (p - 0.45f) / 0.4f) : 0.0f;
                a *= b->glow;
                if (a > 0.004f) {
                    const int ai = (int)(a * 256.0f);
                    int cr = chn(c, 16), cg = chn(c, 8), cb = chn(c, 0);
                    cr += ((255 * ai >> 8) * (255 - cr)) >> 8;
                    cg += ((146 * ai >> 8) * (255 - cg)) >> 8;
                    cb += ((64 * ai >> 8) * (255 - cb)) >> 8;
                    c = RGB(cr, cg, cb);
                }
            }
            row[x] = c | GFX_OPAQUE;
        }
    }
}

/* the rings, the range ring, the point, whose map it is, the words in the scope's corners */
static void scope_still(const ui_t *u, canvas_t *cv, int has_map)
{
    const float C = (float)L.sc, R = (float)L.r, rk = range_unit(u);
    char t[48], v[16];
    for (int j = 1; j < 5; j++) dash_ring(cv, C, C, R * (float)j / 5.0f, (float)uu(3), (float)uu(5), ink(u, C_QUIET), al(0.65f));
    for (int j = 1; j < 5; j++) {                      // the rings' distances, down the 120 degree line
        const float x = C + sinf(120.0f * D2R) * R * (float)j / 5.0f, y = C - cosf(120.0f * D2R) * R * (float)j / 5.0f;
        range_value(rk * (float)j / 5.0f, v, sizeof v);
        const int w = imx(uu(20), tw(&FONT_SMALL, v, 0) + uu(6));
        fill(cv, (int)lroundf(x) - w / 2, (int)lroundf(y) - uu(8), w, uu(15), C_BG0, al(0.7f));
        txt(cv, &FONT_SMALL, v, x, y + (float)uu(5), C_DIM, 255, T_CENTRE, 0);
    }
    gfx_ring(cv, C, C, R, lw(1.5f), C_PRIM, al(0.85f));
    gfx_ring(cv, C, C, (float)uu(5), lw(1.5f), ink(u, C_FOCUS), al(0.95f));   // the point: where SHIPS asks round
    gfx_disc(cv, C, C, 1.6f * BS, ink(u, C_FOCUS), 255);
    if (has_map) {                                     // whose map it is: its licence asks for that, and for the name to be read
        const int cw = tw(&FONT_SMALL, CREDIT, 0), cy = L.sc + L.r - uu(24);
        fill(cv, (int)lroundf(C - (float)cw / 2.0f) - uu(4), cy, cw + uu(8), uu(18), C_BG0, al(0.6f));
        txt(cv, &FONT_SMALL, CREDIT, C, (float)(cy + uu(14)), C_DIM, al(0.95f), T_CENTRE, 0);
    }
    // the corners: the point and where the ships come from, which way is up, how the fingers work it, the range
    const char *name = u->net.demo ? "DEMO SEA" : mid_place(u)[0] ? mid_place(u) : "HOME";
    const font_t *nf = tw(&FONT_MEDIUM, name, 0) > uu(150) ? &FONT_SMALL : &FONT_MEDIUM;
    if (gfx_touches(cv, 0, uu(60))) font_text_clip(cv, nf, uu(8), uu(24) - nf->ascent, name, C_FOCUS, 255, uu(150));
    int bad;
    char st[48];
    sea_status(u, st, sizeof st, &bad);
    const char *last = strrchr(st, ' ');
    if (bad || !last) {
        txt(cv, &FONT_SMALL, st, (float)uu(8), (float)uu(46), bad ? C_ALARM : C_QUIET, 255, T_LEFT, 0);
    } else {
        snprintf(t, sizeof t, "%.*s", (int)(last - st + 1), st);
        const int w = txt(cv, &FONT_SMALL, t, (float)uu(8), (float)uu(46), C_QUIET, 255, T_LEFT, 0);
        txt(cv, &FONT_SMALL, last + 1, (float)(uu(8) + w), (float)uu(46), C_FOCUS, 255, T_LEFT, 0);
    }
    if (u->cfg.up) snprintf(t, sizeof t, "UP %03d" DEG, u->cfg.up);
    txt(cv, &FONT_SMALL, u->cfg.up ? t : "NORTH UP", (float)(BH - uu(4)), (float)uu(22), u->cfg.up ? C_FOCUS : C_QUIET, 255, T_RIGHT, 0);
    txt(cv, &FONT_SMALL, "TAP: A SHIP", (float)uu(8), (float)(BH - uu(28)), C_DIM, al(0.8f), T_LEFT, 0);
    txt(cv, &FONT_SMALL, "DRAG: ZOOM", (float)uu(8), (float)(BH - uu(10)), C_DIM, al(0.8f), T_LEFT, 0);
    txt(cv, &FONT_SMALL, "RANGE", (float)(BH - uu(4)), (float)(BH - uu(34)), C_QUIET, 255, T_RIGHT, 0);
    range_value(rk, v, sizeof v);
    snprintf(t, sizeof t, "%s %s", v, unit_name(u->cfg.dist_unit));
    txt(cv, &FONT_MEDIUM, t, (float)(BH - uu(4)), (float)(BH - uu(10)), C_FOCUS, 255, T_RIGHT, 0);
}

/* the compass round the scope: the background's, and the moving layer's while a finger turns it (the radar's) */
static void compass(const ui_t *u, canvas_t *cv)
{
    const float C = (float)L.sc, R = (float)L.r, up = (float)u->cfg.up;
    gfx_ring(cv, C, C, R + (float)uu(17), 1.0f, C_QUIET, al(0.7f));
    for (int d = 0; d < 360; d += 5) {
        const float a = ((float)d - up) * D2R, s = sinf(a), c = cosf(a);
        const float r0 = R + (float)uu(2), r1 = R + (float)uu((float)(d % 30 == 0 ? 9 : d % 10 == 0 ? 6 : 4));
        gfx_line(cv, C + s * r0, C - c * r0, C + s * r1, C - c * r1, 1.0f, d % 30 == 0 ? C_PRIM : C_QUIET, d % 30 == 0 ? al(0.95f) : al(0.8f));
    }
    static const char *const NESW[4] = { "N", "E", "S", "W" };
    for (int d = 0; d < 360; d += 90) {
        const float a = ((float)d - up) * D2R;
        const float x = C + sinf(a) * (R + (float)uu(12)), y = C - cosf(a) * (R + (float)uu(12));
        fill(cv, (int)lroundf(x) - uu(9), (int)lroundf(y) - uu(10), uu(18), uu(20), C_BG0, 255);
        txt(cv, &FONT_MEDIUM, NESW[d / 90], x, y + (float)uu(7), C_FOCUS, 255, T_CENTRE, 0);
    }
}

/* --- the column --- */

static void column_top(const ui_t *u, canvas_t *cv)
{
    if (!gfx_touches(cv, 0, uu(36))) return;
    const int cw = txt(cv, &FONT_MEDIUM, u->big.clock, (float)(L.col.x + uu(2)), (float)uu(29), C_FOCUS, 255, T_LEFT, 0);
    const int wx = L.col.x + uu(2) + cw + uu(8);
    big_bars(cv, wx, uu(27), u->big.bars);            // the WiFi's bars
    if (!u->net.utc) return;
    static const char *const WD[7] = { "SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT" };
    const int off = u->wx ? u->wx->utc_min * 60 : 0;  // home's clock, as the desk's
    char d[24], s[32];
    date_of(u->net.utc, off, d, sizeof d);
    char *yr = strrchr(d, ' ');
    if (yr) *yr = 0;                                   // the day and the month: the year needs no saying here
    snprintf(s, sizeof s, "%s %s", WD[(((int64_t)u->net.utc + off) / 86400 + 4) % 7], d);   // the days from 1970, a Thursday
    txt(cv, &FONT_SMALL, s, (float)(wx + uu(34)), (float)uu(29), C_DIM, 255, T_LEFT, 0);
}

static void pair(canvas_t *cv, const char *n, const char *v, float x, float y, uint32_t c)
{
    const int w = txt(cv, &FONT_SMALL, n, x, y, C_QUIET, 255, T_LEFT, 0);
    txt(cv, &FONT_SMALL, v, x + (float)w, y, c, 255, T_LEFT, 0);
}

static void pair_right(canvas_t *cv, const char *n, const char *v, float right, float y, uint32_t c)
{
    const int w = txt(cv, &FONT_SMALL, v, right, y, c, 255, T_RIGHT, 0);
    txt(cv, &FONT_SMALL, n, right - (float)w, y, C_QUIET, 255, T_RIGHT, 0);
}

/* the scope's mark with its bow to the right, for the overview's rows: filled under way, an outline standing */
static void mark_right(canvas_t *cv, float x, float y, uint32_t col, int filled)
{
    const float s = L.mark;
    const float ax = x + 6.5f * s, ay = y, bx = x - 4.5f * s, by = y - 3.4f * s, cx = x - 4.5f * s, cy = y + 3.4f * s;
    if (filled) {
        gfx_tri(cv, ax, ay, bx, by, cx, cy, mixc(col, C_FOCUS, 0.24f), 255);
    } else {
        gfx_line(cv, ax, ay, bx, by, lw(1.2f), col, al(0.92f));
        gfx_line(cv, bx, by, cx, cy, lw(1.2f), col, al(0.92f));
        gfx_line(cv, cx, cy, ax, ay, lw(1.2f), col, al(0.92f));
    }
}

/* how many, and of what kind: a row a kind, a mark a ship, filled under way, an outline standing, as on the scope */
static void overview(const ui_t *u, canvas_t *cv)
{
    const box_t *o = &L.over;
    if (!gfx_touches(cv, o->y - 1, o->y + o->h + 1)) return;
    big_panel(cv, o->x, o->y, o->w, o->h, uu(8), 0);
    const sea_t *s = u->sea;
    const float rk = range_km(&u->cfg);
    int n = 0, going = 0;
    for (int i = 0; s && i < s->n; i++) {
        const vessel_t *v = &s->v[i];
        if (v->kind == SEAK_ATON || v->dist > rk) continue;
        n++;
        going += vessel_moving(v);
    }
    const int x = o->x + uu(12), right = o->x + o->w - uu(12);
    char t[24], v[16];
    snprintf(t, sizeof t, "%d", n);
    const int nw = txt(cv, &FONT_LARGE, t, (float)x, (float)(o->y + uu(46)), C_FOCUS, 255, T_LEFT, 0);
    txt(cv, &FONT_SMALL, "SHIPS", (float)(x + nw + uu(10)), (float)(o->y + uu(27)), C_QUIET, 255, T_LEFT, 0);
    range_value(range_unit(u), v, sizeof v);
    snprintf(t, sizeof t, "IN %s %s", v, unit_name(u->cfg.dist_unit));
    txt(cv, &FONT_SMALL, t, (float)(x + nw + uu(10)), (float)(o->y + uu(45)), C_DIM, 255, T_LEFT, 0);
    snprintf(t, sizeof t, "%d", going);
    pair_right(cv, "UNDER WAY ", t, (float)right, (float)(o->y + uu(27)), C_FOCUS);
    snprintf(t, sizeof t, "%d", n - going);
    pair_right(cv, "STANDING ", t, (float)right, (float)(o->y + uu(45)), C_FOCUS);
    fill(cv, o->x + uu(10), o->y + uu(58), o->w - uu(20), 1, C_QUIET, al(0.45f));
    static const int CLS[4] = { 2, 1, 3, 0 };          // the big ones first
    static const char *const NAME[4] = { "CARGO", "TANK", "PAX", "MISC" };
    int y = o->y + uu(80);
    for (int k = 0; k < 4; k++, y += uu(19)) {
        const uint32_t col = CLS[k] == 1 ? C_LOW : CLS[k] == 2 ? C_PRIM : CLS[k] == 3 ? C_FOCUS : C_DIM;
        txt(cv, &FONT_SMALL, NAME[k], (float)x, (float)y, C_DIM, 255, T_LEFT, 0);
        int of = 0;
        float mx = (float)(o->x + uu(84));
        for (int pass = 1; pass >= 0; pass--) {        // under way first
            for (int i = 0; s && i < s->n; i++) {
                const vessel_t *e = &s->v[i];
                if (e->kind == SEAK_ATON || e->dist > rk || sea_class(e) != CLS[k] || !!vessel_moving(e) != pass) continue;
                of++;
                if (mx + 7.0f * L.mark < (float)(right - uu(26))) mark_right(cv, mx, (float)(y - uu(5)), col, pass);
                mx += (float)uu(17);
            }
        }
        snprintf(t, sizeof t, "%d", of);
        txt(cv, &FONT_SMALL, t, (float)right, (float)y, C_FOCUS, 255, T_RIGHT, 0);
    }
}

/* a small key in the card, its word in the middle: lit while a finger is on it */
static void key(canvas_t *cv, const box_t *b, const char *s, int lit)
{
    big_glass(cv, b->x, b->y, b->w, b->h, uu(5), lit);
    txt(cv, &FONT_SMALL, s, (float)b->x + (float)b->w / 2.0f, (float)b->y + (float)b->h / 2.0f + 5.5f * BS, lit ? C_FOCUS : C_PRIM, 255,
        T_CENTRE, 0);
}

/* its plan from above, bow to the right, to one scale for every ship: a tug a speck, a tanker the box's width */
static void plan(canvas_t *cv, const vessel_t *v, int x, int y, int w, int h, uint32_t col)
{
    const float kpm = (float)(w - uu(4)) / 250.0f;    // pixels a metre: 250 m the box
    const float len = fminf((float)v->len * kpm, (float)(w - uu(4))), B = fmaxf((float)v->beam * kpm, 2.0f);
    const float cy = (float)y + (float)h / 2.0f - (float)uu(6), sh = fminf(B * 1.2f, len * 0.4f), X = (float)x;
    const float q[10] = { X, cy - B / 2.0f, X + len - sh, cy - B / 2.0f, X + len, cy, X + len - sh, cy + B / 2.0f, X, cy + B / 2.0f };
    gfx_poly(cv, q, 5, col, al(0.3f));
    for (int i = 0; i < 5; i++) gfx_line(cv, q[2 * i], q[2 * i + 1], q[(2 * i + 2) % 10], q[(2 * i + 3) % 10], 1.0f, col, al(0.95f));
    const int sy = y + h - uu(4);                      // the scale under it: a tick each 50 m
    fill(cv, x, sy, (int)lroundf(250.0f * kpm) + 1, 1, C_DIM, al(0.7f));
    for (int m = 0; m <= 250; m += 50) {
        const int tl = uu(m % 100 == 0 ? 5.0f : 3.0f);
        fill(cv, x + (int)lroundf((float)m * kpm), sy - tl, 1, tl, C_DIM, al(0.7f));
    }
    txt(cv, &FONT_TINY, "100 M", X + 100.0f * kpm, (float)(sy - uu(8)), C_DIM, 255, T_CENTRE, 0);
}

/* a picked ship's card, ui_sea.c's sea_card at this size: its name and number, where it is going, its speed big
 * (standing still, what it is doing instead), its plan to scale, then what it says of itself */
static void card(const ui_t *u, canvas_t *cv, const vessel_t *v)
{
    const box_t *c = &L.card;
    if (!gfx_touches(cv, c->y - 1, c->y + c->h + 1)) return;
    big_panel(cv, c->x, c->y, c->w, c->h, uu(8), 1);
    const uint32_t col = colour(v);
    const int x = c->x + uu(12), right = c->x + c->w - uu(12), moving = vessel_moving(v);
    const char *nav = sea_nav_name(v);
    char t[48], nb[12];
    const int tw0 = txt(cv, &FONT_SMALL, "TRACKING ", (float)x, (float)(c->y + uu(21)), C_QUIET, 255, T_LEFT, 0);
    if (gfx_touches(cv, c->y + uu(8), c->y + uu(26)))
        font_text_clip(cv, &FONT_SMALL, x + tw0, c->y + uu(21) - FONT_SMALL.ascent, sea_type_name(v), C_DIM, 255, L.next.x - uu(6) - x - tw0);
    key(cv, &L.next, "NEXT", ui_pressing(u) && u->t_hit == HIT_BTN + 1);
    key(cv, &L.close, "X", ui_pressing(u) && u->t_hit == HIT_BTN + 2);
    if (gfx_touches(cv, c->y + uu(34), c->y + uu(58)))
        font_text_clip(cv, &FONT_MEDIUM, x, c->y + uu(52) - FONT_MEDIUM.ascent, sea_name(v, nb, sizeof nb), C_FOCUS, 255, right - x);
    snprintf(t, sizeof t, "%s%s%09u", v->flag, v->flag[0] ? " " : "", (unsigned)v->mmsi);
    const int iw = txt(cv, &FONT_SMALL, t, (float)x, (float)(c->y + uu(72)), C_DIM, 255, T_LEFT, 0);
    if (v->dest[0] && gfx_touches(cv, c->y + uu(58), c->y + uu(78))) {   // where to, at the edge, as much as there is room for
        snprintf(t, sizeof t, "> %s", v->dest);
        const int room = right - x - iw - uu(10), w = imn(tw(&FONT_SMALL, t, 0), room);
        if (room > uu(30)) font_text_clip(cv, &FONT_SMALL, right - w, c->y + uu(72) - FONT_SMALL.ascent, t, C_PRIM, 255, w);
    }
    if (v->kind != SEAK_ATON) {                        // under way its speed, big; else what it is doing instead. a buoy neither
        txt(cv, &FONT_SMALL, moving ? "SPEED, KN" : "STATUS", (float)x, (float)(c->y + uu(96)), C_QUIET, 255, T_LEFT, 0);
        if (moving) {
            snprintf(t, sizeof t, "%.1f", v->sog10 * 0.1);
            txt(cv, &FONT_LARGE, t, (float)(x - uu(1)), (float)(c->y + uu(130)), col, 255, T_LEFT, 0);
        } else if (gfx_touches(cv, c->y + uu(104), c->y + uu(130))) {
            const char *st = nav && v->nav ? nav : (v->has & SEA_SOG) ? "STOPPED" : "NO DATA";
            font_text_clip(cv, &FONT_MEDIUM, x, c->y + uu(124) - FONT_MEDIUM.ascent, st, col, 255, c->x + uu(144) - x);
        }
        if ((v->has & SEA_DIM) && v->len) plan(cv, v, c->x + uu(150), c->y + uu(84), right - c->x - uu(150), uu(50), col);
    }
    // what is known of it, most wanted first: two to a row where they fit, the second to the edge
    const char *rn[8];
    char rv[8][24];
    uint32_t rc[8];
    int n = 0;
#define ROW(N, C) do { rn[n] = (N); rc[n] = (C); n++; } while (0)
    if (moving && v->nav && nav) {
        snprintf(rv[n], sizeof rv[n], "%s", nav);
        ROW("NAV", v->nav == 14 || v->nav == 2 || v->nav == 6 ? C_ALARM : C_FOCUS);
    }
    if (moving && (v->has & SEA_COG)) {
        snprintf(rv[n], sizeof rv[n], "%03d" DEG, (int)lroundf(v->cog10 * 0.1f) % 360);
        ROW("COG", C_FOCUS);
    }
    if (v->has & SEA_HDG) {
        snprintf(rv[n], sizeof rv[n], "%03d" DEG, (int)v->heading % 360);
        ROW("HDG", C_FOCUS);
    }
    if (v->has & SEA_DIM) {
        snprintf(rv[n], sizeof rv[n], "%u X %u M", (unsigned)v->len, (unsigned)v->beam);
        ROW("SIZE", C_FOCUS);
    }
    if (v->has & SEA_DRAUGHT) {
        snprintf(rv[n], sizeof rv[n], "%.1f M", v->draught10 * 0.1);
        ROW("DRFT", C_FOCUS);
    }
    {
        char d[16];
        float ex, ny;
        vessel_now(u->sea, v, u->now, &ex, &ny);
        dist_text(u, sqrtf(ex * ex + ny * ny), d, sizeof d);
        snprintf(rv[n], sizeof rv[n], "%s %03d" DEG, d, (int)lroundf(wrap360(atan2f(ex, ny) / D2R)) % 360);
        ROW("DIST", C_FOCUS);
    }
    const uint32_t age = (u->now - v->seen) / 1000u;   // as old as Open Waters said when it was asked, and older since
    if (age < 90u) snprintf(rv[n], sizeof rv[n], "%uS AGO", (unsigned)age);
    else if (age < 5400u) snprintf(rv[n], sizeof rv[n], "%u MIN AGO", (unsigned)(age / 60u));
    else snprintf(rv[n], sizeof rv[n], "%u H AGO", (unsigned)(age / 3600u));
    ROW("SEEN", age < 600u ? C_FOCUS : C_LOW);
    const char *via = sea_src_name(v->src);            // whose receivers heard it: Open Waters' terms ask it said
    if (via) {
        snprintf(rv[n], sizeof rv[n], "%s", via);
        ROW("VIA", C_FOCUS);
    }
#undef ROW
    int y = c->y + uu(156), k = 0;
    for (int line = 0; line < 5 && k < n; line++, y += uu(19)) {
        char nm[8];
        snprintf(nm, sizeof nm, "%s ", rn[k]);
        const int w1 = tw(&FONT_SMALL, nm, 0) + tw(&FONT_SMALL, rv[k], 0);
        pair(cv, nm, rv[k], (float)x, (float)y, rc[k]);
        if (k + 1 < n) {
            char n2[8];
            snprintf(n2, sizeof n2, "%s ", rn[k + 1]);
            if (w1 + tw(&FONT_SMALL, n2, 0) + tw(&FONT_SMALL, rv[k + 1], 0) + uu(14) <= right - x) {
                pair_right(cv, n2, rv[k + 1], (float)right, (float)y, rc[k + 1]);
                k++;
            }
        }
        k++;
    }
}

/* the strips' ships, nearest first as kept, the picked one not again: where each strip is */
static int strip_list(const ui_t *u, int *idx, int *ys)
{
    const int top = (u->sea_sel && sea_picked(u) ? L.card.y + L.card.h : L.over.y + L.over.h) + uu(8);
    int n = 0, y = top;
    for (int k = 0; k < u->bigs.nkeep && n < SEA_MAX; k++) {
        int i;
        if (u->bigs.keep[k] == u->sea_sel || !by_mmsi(u, u->bigs.keep[k], &i)) continue;
        if (y + L.strip_h > L.strip_end) break;
        idx[n] = i;
        ys[n] = y;
        n++;
        y += L.strip_h + L.strip_gap;
    }
    return n;
}

/* a ship's strip: its name and how far, what it is, and how fast it goes or that it does not */
static void strip(const ui_t *u, canvas_t *cv, const vessel_t *v, int y, int lit_up)
{
    const int x = L.col.x, w = L.col.w, h = L.strip_h;
    if (!gfx_touches(cv, y - 1, y + h + 1)) return;
    const uint32_t col = colour(v);
    big_panel(cv, x, y, w, h, uu(6), lit_up);
    fill(cv, x + uu(4), y + uu(5), uu(3), h - uu(10), col, 255);
    const int c1 = x + uu(14), right = x + w - uu(10), l1 = y + uu(20), l2 = y + uu(33);
    char t[24], d[16], nb[12];
    float ex, ny;
    vessel_now(u->sea, v, u->now, &ex, &ny);
    const float dd = sqrtf(ex * ex + ny * ny) / unit_km(u->cfg.dist_unit);
    if (dd < 10.0f) snprintf(d, sizeof d, "%.1f", (double)dd);
    else snprintf(d, sizeof d, "%d", (int)lroundf(dd));
    snprintf(t, sizeof t, " %s", unit_name(u->cfg.dist_unit));
    const int uw = txt(cv, &FONT_SMALL, t, (float)right, (float)l1, C_DIM, 255, T_RIGHT, 0);
    const int dw = txt(cv, &FONT_MEDIUM, d, (float)(right - uw), (float)l1, C_FOCUS, 255, T_RIGHT, 0);
    if (gfx_touches(cv, l1 - FONT_MEDIUM.ascent - 1, l1 + 4))
        font_text_clip(cv, &FONT_MEDIUM, c1, l1 - FONT_MEDIUM.ascent, sea_name(v, nb, sizeof nb), C_FOCUS, 255, right - uw - dw - uu(8) - c1);
    sea_line(v, t, sizeof t);
    const int sw = txt(cv, &FONT_SMALL, t, (float)right, (float)l2, col, 255, T_RIGHT, 0);
    if (gfx_touches(cv, l2 - FONT_SMALL.ascent - 1, l2 + 4))
        font_text_clip(cv, &FONT_SMALL, c1, l2 - FONT_SMALL.ascent, sea_type_name(v), C_DIM, 255, right - sw - uu(8) - c1);
}

static void strips(const ui_t *u, canvas_t *cv)
{
    int idx[SEA_MAX], ys[SEA_MAX];
    const int n = u->sea ? strip_list(u, idx, ys) : 0;
    for (int k = 0; k < n; k++) strip(u, cv, &u->sea->v[idx[k]], ys[k], ui_pressing(u) && u->t_hit == HIT_ROW + k);
    if (!gfx_touches(cv, BH - uu(30), BH)) return;
    char t[24];
    const int w = txt(cv, &FONT_SMALL, "NEAREST ", (float)(L.col.x + uu(2)), (float)(BH - uu(14)), C_QUIET, 255, T_LEFT, 0);
    snprintf(t, sizeof t, "%d OF %d", n, sea_count(u));
    txt(cv, &FONT_SMALL, t, (float)(L.col.x + uu(2) + w), (float)(BH - uu(14)), C_FOCUS, 255, T_LEFT, 0);
}

/* --- what moves: the ships, their speed lines and labels; the compass while a finger turns it --- */

static void sweep(const ui_t *u, canvas_t *cv)       /* where the panel does not add it itself */
{
    if (u->opt.sweep == SWEEP_OFF) return;
    const float C = (float)L.sc, r = (float)L.r - 1.0f, edge = u->beam;
    const int dim = u->opt.sweep == SWEEP_DIM, lv = sweep_bright(u->opt.sweep);
    const float ta = dim ? 30.0f : lv == 2 ? 192.0f : lv == 1 ? 144.0f : 77.0f;
    const uint32_t p = ink(u, C_PRIM), f = ink(u, C_FOCUS);
    for (int i = 0; i < 11; i++) {                     // its trail, 55 degrees, fading behind it
        const float a0 = (edge - 55.0f + (float)i * 5.0f) * D2R, a1 = (edge - 50.0f + (float)i * 5.0f) * D2R;
        gfx_tri(cv, C, C, C + sinf(a0) * r, C - cosf(a0) * r, C + sinf(a1) * r, C - cosf(a1) * r, p, (int)((float)(i + 1) / 11.0f * ta));
    }
    gfx_line(cv, C, C, C + sinf(edge * D2R) * r, C - cosf(edge * D2R) * r, lw(1.5f), f, dim ? 90 : lv == 2 ? 255 : lv == 1 ? 235 : 191);
}

/* a finger on the scope: on the rim the compass ring lit, it turns; inside a ring under it and the range it zooms to */
static void gesture(const ui_t *u, canvas_t *cv)
{
    if (!u->t_down || !u->t_moved || (u->t_turn != 1 && u->t_turn != 2)) return;
    const float C = (float)L.sc;
    if (u->t_turn == 1) {
        gfx_ring(cv, C, C, (float)(L.r + uu(17)), lw(2.0f), C_FOCUS, 220);
        return;
    }
    const float fx = GFX_PX((float)u->t_x), fy = GFX_PX((float)u->t_y), r = sqrtf((fx - C) * (fx - C) + (fy - C) * (fy - C));
    dash_ring(cv, C, C, r, (float)uu(4), (float)uu(4), C_FOCUS, 220);
    char v[16], t[24];
    range_value(range_unit(u), v, sizeof v);
    snprintf(t, sizeof t, "%s %s", v, unit_name(u->cfg.dist_unit));
    txt(cv, &FONT_MEDIUM, t, fx, fy - (float)uu(26), C_FOCUS, 255, T_CENTRE, T_SHADOW);
}

/* its outline to scale, round where its receiver stands, a pointed bow (ui_sea.c's hull). a: where the bow points on
 * the glass, radians; kpm pixels a metre */
static void hull(canvas_t *cv, const vessel_t *v, float x, float y, float a, float kpm, uint32_t col, int alpha, float w)
{
    const float Lm = v->len, B = v->beam;
    const float tb = v->to_bow >= 0 ? v->to_bow : Lm / 2.0f, tp = v->to_port >= 0 ? v->to_port : B / 2.0f;
    const float sh = Lm - B * 1.2f > Lm * 0.6f ? B * 1.2f : Lm * 0.4f;   // the bow's taper, back from its tip
    const float fx = sinf(a), fy = -cosf(a), rx = cosf(a), ry = sinf(a);
    const float P[5][2] = { { tb - Lm, -tp }, { tb - Lm, B - tp }, { tb - sh, B - tp }, { tb, B / 2.0f - tp }, { tb - sh, -tp } };
    float X[5], Y[5];
    for (int i = 0; i < 5; i++) {
        X[i] = x + (P[i][0] * fx + P[i][1] * rx) * kpm;
        Y[i] = y + (P[i][0] * fy + P[i][1] * ry) * kpm;
    }
    gfx_tri(cv, X[0], Y[0], X[1], Y[1], X[2], Y[2], col, alpha / 3);
    gfx_tri(cv, X[0], Y[0], X[2], Y[2], X[4], Y[4], col, alpha / 3);
    gfx_tri(cv, X[4], Y[4], X[2], Y[2], X[3], Y[3], col, alpha / 3);
    for (int i = 0; i < 5; i++) gfx_line(cv, X[i], Y[i], X[(i + 1) % 5], Y[(i + 1) % 5], w, col, alpha);
}

static float kpm_of(const ui_t *u) { return (float)L.r / range_km(&u->cfg) / 1000.0f; }

static int to_scale(const ui_t *u, const vessel_t *v) { return (v->has & SEA_DIM) && (float)v->len * kpm_of(u) >= 11.0f * L.mark * 1.2f; }

/* the mark of a ship: a long triangle along its bow, filled under way, an outline standing still; a ring when it has said
 * neither its heading nor a course; long enough on the glass, its hull. a buoy a small diamond, a distress a cross */
static void mark(const ui_t *u, canvas_t *cv, const vessel_t *v, float x, float y, uint32_t col)
{
    const float s = L.mark;
    if (v->kind == SEAK_ATON) {
        const float r = 3.2f * s;
        gfx_line(cv, x, y - r, x + r, y, lw(1.0f), col, al(0.86f));
        gfx_line(cv, x + r, y, x, y + r, lw(1.0f), col, al(0.86f));
        gfx_line(cv, x, y + r, x - r, y, lw(1.0f), col, al(0.86f));
        gfx_line(cv, x - r, y, x, y - r, lw(1.0f), col, al(0.86f));
        return;
    }
    if (v->kind == SEAK_SAR) {
        const float r = 4.5f * s;
        const int on = (int)((u->now / 500u) & 1u);   // it blinks, twice a second
        gfx_ring(cv, x, y, r + 2.0f * BS, lw(1.2f), col, on ? 240 : 120);
        gfx_line(cv, x - r, y, x + r, y, lw(1.4f), col, 250);
        gfx_line(cv, x, y - r, x, y + r, lw(1.4f), col, 250);
        return;
    }
    const float hd = vessel_head(v);
    if (hd < 0.0f) {
        gfx_ring(cv, x, y, 3.0f * s, lw(1.2f), col, al(0.9f));
        return;
    }
    const float a = (hd - (float)u->cfg.up) * D2R;
    if (to_scale(u, v)) {
        hull(cv, v, x, y, a, kpm_of(u), col, al(0.9f), lw(1.2f));
        return;
    }
    const float fx = sinf(a), fy = -cosf(a), rx = cosf(a), ry = sinf(a);
    const float Lb = 6.5f * s, T = 4.5f * s, W = 3.4f * s;   // its bow out front, its stern back, half its beam
    const float ax = x + fx * Lb, ay = y + fy * Lb, bx = x - fx * T + rx * W, by = y - fy * T + ry * W, cx = x - fx * T - rx * W, cy = y - fy * T - ry * W;
    if (vessel_moving(v)) {
        gfx_tri(cv, ax, ay, bx, by, cx, cy, mixc(col, C_FOCUS, 0.24f), 255);
    } else {
        gfx_line(cv, ax, ay, bx, by, lw(1.2f), col, al(0.92f));
        gfx_line(cv, bx, by, cx, cy, lw(1.2f), col, al(0.92f));
        gfx_line(cv, cx, cy, ax, ay, lw(1.2f), col, al(0.92f));
    }
}

/* on the light map, under its mark: the same shape larger and dark (ui_sea.c's mark_edge) */
static void mark_edge(const ui_t *u, canvas_t *cv, const vessel_t *v, float x, float y)
{
    const float s = L.mark, hd = vessel_head(v);
    if (v->kind == SEAK_ATON || v->kind == SEAK_SAR || hd < 0.0f) {
        gfx_disc(cv, x, y, 4.6f * s, DAY_EDGE, al(0.78f));
        return;
    }
    const float a = (hd - (float)u->cfg.up) * D2R;
    if (to_scale(u, v)) {
        hull(cv, v, x, y, a, kpm_of(u), DAY_EDGE, 255, lw(4.0f));
        return;
    }
    const float fx = sinf(a), fy = -cosf(a), rx = cosf(a), ry = sinf(a), Lb = 9.5f * s, T = 6.2f * s, W = 5.4f * s;
    gfx_tri(cv, x + fx * Lb, y + fy * Lb, x - fx * T + rx * W, y - fy * T + ry * W, x - fx * T - rx * W, y - fy * T - ry * W, DAY_EDGE, al(0.78f));
}

static void ship(const ui_t *u, canvas_t *cv, const vessel_t *v, const seaspot_t *sp, int me)
{
    const float C = (float)L.sc, e = fmaxf((float)uu(26), (float)v->len * kpm_of(u) + (float)uu(6));   // its hull may reach that far
    if (!gfx_touches(cv, (int)(fminf(sp->y, sp->vy) - e), (int)(fmaxf(sp->y, sp->vy) + e)) && !me) return;
    const int light = by_day(u);
    const uint32_t col = colour(v);
    if (me) gfx_line(cv, C, C, sp->x, sp->y, 1.0f, ink(u, C_FOCUS), al(0.3f));   // the point to it
    if (sp->vx != sp->x || sp->vy != sp->y)
        gfx_line(cv, sp->x, sp->y, sp->vx, sp->vy, light ? lw(1.4f) : 1.0f, light ? mixc(col, DAY_EDGE, 0.55f) : me ? C_FOCUS : col,
                 light ? al(0.86f) : me ? al(0.7f) : al(0.55f));
    if (!gfx_touches(cv, (int)(sp->y - e), (int)(sp->y + e))) return;
    if (light) {
        mark_edge(u, cv, v, sp->x, sp->y);             // light ground: the mark on a dark one
    } else if (v->kind != SEAK_ATON) {
        const float g = 8.0f * L.mark;                 // a glow round it: three discs, the inner the brighter
        for (int k = 0; k < 3; k++) gfx_disc(cv, sp->x, sp->y, g * (1.0f - (float)k / 3.0f), col, 30);
    }
    mark(u, cv, v, sp->x, sp->y, col);
}

static void scope_moving(const ui_t *u, canvas_t *cv)
{
    const sea_t *s = u->sea;
    if (!s) return;
    const seaspot_t *pk = NULL;
    for (int j = s_n - 1; j >= 0; j--) {               // the farthest first, the nearest over them, the picked one last
        const seaspot_t *sp = &s_sp[j];
        if (sp->i >= s->n || s->v[sp->i].mmsi != sp->mmsi) continue;
        if (sp->mmsi == u->sea_sel) {
            pk = sp;
            continue;
        }
        ship(u, cv, &s->v[sp->i], sp, 0);
    }
    if (pk) ship(u, cv, &s->v[pk->i], pk, 1);
    const int light = by_day(u);
    for (int j = 0; j < s_n; j++) {                    // the labels over every ship
        const seaspot_t *sp = &s_sp[j];
        if (!sp->lw || sp->i >= s->n || s->v[sp->i].mmsi != sp->mmsi) continue;
        const int bh = uu(36);
        if (!gfx_touches(cv, imn(sp->ly, (int)sp->y) - 2, imx(sp->ly + bh, (int)sp->y) + 2)) continue;
        const vessel_t *v = &s->v[sp->i];
        const int me = v->mmsi == u->sea_sel;
        const uint32_t col = colour(v);
        fill(cv, sp->lx, sp->ly, sp->lw, bh, C_BG0, me ? al(0.9f) : al(0.72f));
        fill(cv, sp->lx, sp->ly, uu(2), bh, me ? C_FOCUS : col, me ? 255 : al(0.85f));
        const float nx = clampf(sp->x, (float)sp->lx, (float)(sp->lx + sp->lw)), nyy = clampf(sp->y, (float)sp->ly, (float)(sp->ly + bh));
        const float dx = nx - sp->x, dy = nyy - sp->y, dl = fmaxf(sqrtf(dx * dx + dy * dy), 1.0f);
        if (dl > (float)uu(11)) gfx_line(cv, sp->x + dx / dl * (float)uu(10), sp->y + dy / dl * (float)uu(10), nx, nyy, 1.0f, light ? DAY_EDGE : col, al(0.6f));
        const int r1 = sp->ly + uu(15) - FONT_SMALL.ascent, r2 = sp->ly + uu(31) - FONT_SMALL.ascent;   // the words: in their bands alone
        char nb[12];
        if (gfx_touches(cv, r1 - 3, r1 + FONT_SMALL.line_h + 3))
            txt(cv, &FONT_SMALL, sea_name(v, nb, sizeof nb), (float)(sp->lx + uu(6)), (float)(sp->ly + uu(15)), me ? C_FOCUS : col, 255, T_LEFT, 0);
        if (gfx_touches(cv, r2 - 3, r2 + FONT_SMALL.line_h + 3))
            txt(cv, &FONT_SMALL, sp->l2, (float)(sp->lx + uu(6)), (float)(sp->ly + uu(31)), C_DIM, 255, T_LEFT, 0);
    }
    if (pk) {                                          // the picked one's corners, the radar's
        const float e = (float)uu(5), kk = (float)uu(15), w = lw(1.5f);
        for (int sx = -1; sx <= 1; sx += 2) {
            for (int sy = -1; sy <= 1; sy += 2) {
                const float x = pk->x + (float)sx * kk, y = pk->y + (float)sy * kk;
                gfx_line(cv, x, pk->y + (float)sy * (kk - e), x, y, w, C_FOCUS, 255);
                gfx_line(cv, x, y, pk->x + (float)sx * (kk - e), y, w, C_FOCUS, 255);
            }
        }
    }
    gesture(u, cv);
}

void bigsea_draw(ui_t *u, canvas_t *cv)
{
    lay();
#if RADAR_OVERLAY
    const int bg_only = cv->layer == UI_LAYER_BG;
#else
    const int bg_only = 0;
#endif
    canvas_t g = *cv;
    g.glass = 1;
    ground(u, &g);
    ui_lap(u, cv, 1);
    scope_still(u, &g, scope_map(u) != NULL);
    if (!bg_only) {
        sweep(u, &g);
        compass(u, &g);
        scope_moving(u, &g);
    } else if (!turning(u)) {
        compass(u, &g);                                // still: the background's, the moving layer light
    }
    ui_lap(u, cv, 3);
    column_top(u, &g);
    big_home(&g, &L.home, ui_pressing(u) && u->t_hit == HIT_DESK_HOME);
    const vessel_t *pk = sea_picked(u);
    if (pk) card(u, &g, pk);
    else overview(u, &g);
    strips(u, &g);
    big_gear(&g, &L.gear, ui_pressing(u) && u->t_hit == HIT_GEAR);
}

#if RADAR_OVERLAY
void bigsea_top(ui_t *u, canvas_t *cv)
{
    lay();
    canvas_t g = *cv;
    g.glass = 1;
    // the compass while a finger turns it, and a while after: till the background drawn since has it
    if (turning(u) || (u->bigs.turned_at && u->now - u->bigs.turned_at < 2500u)) compass(u, &g);
    if (turning(u)) {                                  // the ring alone, every pass: the ships catch up when it lets go
        gesture(u, &g);
        return;
    }
    scope_moving(u, &g);
}

void bigsea_top_info(const ui_t *u, ui_top_t *t)
{
    lay();
    memset(t, 0, sizeof *t);
    t->beam = u->opt.sweep != SWEEP_OFF;               // the panel's own sweep, in the light's ink
    t->cx = L.sc;
    t->cy = L.sc;
    t->r = L.r;
    const uint32_t p = ink(u, C_PRIM), f = ink(u, C_FOCUS);
    t->prim = u->opt.sweep == SWEEP_DIM ? gfx_scale(p, SWEEP_DIM_K) : p;
    t->focus = u->opt.sweep == SWEEP_DIM ? gfx_scale(f, SWEEP_DIM_K) : f;
    t->bright = sweep_bright(u->opt.sweep);
    t->turn_ms = beam_turn_ms(u);
    t->clip_x = GFX_PW;
    t->any = 1;
    t->ring_only = turning(u);
    if (ui_until(u->toast_until, u->now)) {            // what stands over the scope, drawn on the background
        const int w = font_width(&FONT_MEDIUM, u->toast) + 20;
        t->hx0[0] = GFX_Z((GFX_W - w) / 2);
        t->hy0[0] = GFX_Z(GFX_H / 2 - 16);
        t->hx1[0] = t->hx0[0] + GFX_Z(w);
        t->hy1[0] = t->hy0[0] + GFX_Z(26);
        t->holes = 1;
    }
    t->x0 = 0;
    t->y0 = 0;
    t->x1 = imn(L.col.x, GFX_PW);                      // the column stands still
    t->y1 = GFX_PH;
}
#endif

/* --- taps: the layout's pixels as the touch has them, on the glass's --- */
int bigsea_hit(const ui_t *u, int x, int y)
{
    lay();
    const int gx = (int)GFX_PX((float)x), gy = (int)GFX_PX((float)y);
    if (big_in(&L.home, gx, gy, uu(6))) return HIT_DESK_HOME;
    if (big_in(&L.gear, gx, gy, uu(6))) return HIT_GEAR;
    if (u->sea_sel && sea_picked(u)) {
        if (big_in(&L.next, gx, gy, uu(4))) return HIT_BTN + 1;
        if (big_in(&L.close, gx, gy, uu(4))) return HIT_BTN + 2;
    }
    int idx[SEA_MAX], ys[SEA_MAX];
    const int n = u->sea ? strip_list(u, idx, ys) : 0;
    for (int k = 0; k < n; k++)
        if (gx >= L.col.x && gx < L.col.x + L.col.w && gy >= ys[k] && gy < ys[k] + L.strip_h) return HIT_ROW + k;
    const int dx = gx - L.sc, dy = gy - L.sc, rr = L.r + uu(24);
    if (dx * dx + dy * dy <= rr * rr) return HIT_SCOPE;
    return HIT_SIDE;
}

int bigsea_act(ui_t *u, int hit, int x, int y)
{
    lay();
    const sea_t *s = u->sea;
    if (hit >= HIT_ROW && hit < HIT_ROW + SEA_MAX) {   // a strip: its ship
        int idx[SEA_MAX], ys[SEA_MAX];
        const int n = s ? strip_list(u, idx, ys) : 0, k = hit - HIT_ROW;
        if (k < n) u->sea_sel = s->v[idx[k]].mmsi;
        return 1;
    }
    if (hit == HIT_SCOPE) {                            // the ship nearest the finger, a buoy only where no ship is as near; or none
        const float gx = GFX_PX((float)x), gy = GFX_PX((float)y), reach = (float)uu(22);
        float best = reach;
        uint32_t pick = 0;
        for (int j = 0; s && j < s_n; j++) {
            const seaspot_t *sp = &s_sp[j];
            if (sp->i >= s->n || s->v[sp->i].mmsi != sp->mmsi) continue;
            const float d = sqrtf((sp->x - gx) * (sp->x - gx) + (sp->y - gy) * (sp->y - gy)) + (s->v[sp->i].kind == SEAK_ATON ? reach / 3.0f : 0.0f);
            if (d < best) {
                best = d;
                pick = sp->mmsi;
            }
        }
        u->sea_sel = pick;
        return 1;
    }
    if (hit == HIT_BTN + 1) {                          // NEXT: the next farther, round to the nearest
        const bigsea_t *b = &u->bigs;
        int at = -1;
        for (int k = 0; k < b->nkeep; k++) if (b->keep[k] == u->sea_sel) at = k;
        if (b->nkeep) u->sea_sel = b->keep[(at + 1) % b->nkeep];
        return 1;
    }
    if (hit == HIT_BTN + 2) {
        u->sea_sel = 0;
        return 1;
    }
    return hit == HIT_SIDE;                            // the column's empty glass: nothing
}

#endif
