/* ui_sea - the desk's SHIPS: the radar's scope with the ships round home on it in place of the planes, and the
 * panel's list and card for them. the same on the flat map, dark or light, by the map's own button (map_ships). the scope itself, its map, rings, beam, gestures and drawer are the radar's
 * (ui_scope.c, which calls in here where it would draw or list a plane); the ships come from sea.h, asked of
 * Open Waters AIS by the firmware while they are on the screen */
#include "ui_int.h"
#if RADAR_EPAPER
#include "paper.h"
#endif
#include <math.h>
#include <stdio.h>
#include <string.h>

#if DESK_SQUARE

#define SEA_VECTOR_PX ((float)PR / 80.0f)   /* a ship's speed line, pixels a knot: a quarter of the range at 20 knots. the
                                         * same at any zoom, as the planes' (VECTOR_PX): six minutes to scale ran across
                                         * the whole scope at 2 km */
#define SEA_HULL_K   1.2f         /* a hull longer on the screen than its mark by this is drawn as it is, to scale */
#define SEA_REACH    (HUD_BIG ? 22 : 18)   /* how near a finger has to come to a ship to pick it */
#define SEA_PAPER_LW 104                    /* paper: a label's name at most, its bold letters */

static float sea_size(void) { return (float)GFX_H / 240.0f; }

/* its colour, by what it carries: the radar's four of the height legend, in the same order (sea_legend). a
 * distress beacon, and a ship whose own beacon says so, the alarm's */
static uint32_t sea_colour(const vessel_t *v)
{
    if (v->kind == SEAK_SAR || ((v->has & SEA_NAV) && v->nav == 14)) return C_ALARM;
    switch (sea_class(v)) {
    case 1:  return C_LOW;
    case 2:  return C_PRIM;
    case 3:  return C_FOCUS;
    default: return C_DIM;
    }
}

const char *const *sea_legend(void)
{
    static const char *const L[4] = { "MISC", "TANK", "CARGO", "PAX" };   /* as short as the heights, or it finds no room */
    return L;
}

const char *sea_name(const vessel_t *v, char *buf, int sz)
{
    if (v->name[0]) return v->name;
    snprintf(buf, (size_t)sz, "%09u", (unsigned)v->mmsi);   // no name said yet: its radio's number
    return buf;
}

/* a label's second line: how fast it goes, or that it does not and why */
void sea_line(const vessel_t *v, char *buf, int sz)
{
    const char *nav = sea_nav_name(v);
    if (v->kind == SEAK_ATON) snprintf(buf, (size_t)sz, "%s", sea_type_name(v));
    else if (vessel_moving(v)) snprintf(buf, (size_t)sz, "%.1f KN", v->sog10 * 0.1);
    else if (nav && (v->nav == 1 || v->nav == 5 || v->nav == 6)) snprintf(buf, (size_t)sz, "%s", v->nav == 1 ? "ANCHOR" : nav);
    else snprintf(buf, (size_t)sz, "STOPPED");
}

const vessel_t *sea_picked(const ui_t *u)
{
    if (!u->sea_sel || !u->sea) return NULL;
    for (int i = 0; i < u->sea->n; i++) if (u->sea->v[i].mmsi == u->sea_sel) return &u->sea->v[i];
    return NULL;
}

int sea_count(const ui_t *u)
{
    int n = 0;
    if (!u->sea) return 0;
    const float range = range_km(&u->cfg);
    for (int i = 0; i < u->sea->n; i++) n += u->sea->v[i].kind != SEAK_ATON && u->sea->v[i].dist <= range;
    return n;
}

// the ships listed: the first of the order, before the buoys
int sea_ships(const ui_t *u)
{
    int n = 0;
    while (n < u->sea_n && u->sea->v[u->sea_order[n]].kind != SEAK_ATON) n++;
    return n;
}

void sea_status(const ui_t *u, char *buf, int sz, int *bad)
{
    const sea_t *s = u->sea;
    *bad = 0;
    if (u->net.demo) {
        snprintf(buf, (size_t)sz, u->net.configured ? "NO WIFI" : "NO SETUP YET");
    } else if (!u->net.wifi) {
        snprintf(buf, (size_t)sz, "NO WIFI");
        *bad = 1;
    } else if (!s || (s->status == SEA_WAIT && !s->updated)) {
        snprintf(buf, (size_t)sz, "OPEN WATERS...");
    } else if (s->status == SEA_OK) {
        snprintf(buf, (size_t)sz, "OPEN WATERS %uS", (unsigned)((u->now - s->updated) / 1000u));
    } else {
        if (s->http && s->http != 200) snprintf(buf, (size_t)sz, "OPEN WATERS %d", s->http);
        else snprintf(buf, (size_t)sz, s->status == SEA_PARSE ? "OPEN WATERS BAD ANSWER" : "OPEN WATERS NO ANSWER");
        *bad = 1;
    }
}

/* the table, if it was asked round the scope's middle (to the 0.01 degree the firmware rounds it to): a new home or
 * a new point, and the last answer is not drawn round it till the next one comes */
const sea_t *sea_here(const ui_t *u)
{
    const sea_t *s = u->sea;
    if (!s || fabsf(s->home_lat - mid_lat(u)) > 0.006f || fabsf(s->home_lon - mid_lon(u)) > 0.006f) return NULL;
    return s;
}

/* --- once a frame: where each is on the screen, nearest first, and their labels --- */

void sea_frame(ui_t *u)
{
    const sea_t *s = sea_here(u);
    u->sea_n = 0;
    if (!s) return;
    const float range = range_km(&u->cfg);
    for (int i = 0; i < s->n; i++) {
        const vessel_t *v = &s->v[i];
        sea_spot_t *sp = &u->sea_spot[i];
        float x, y, sx, sy;
        vessel_now(s, v, u->now, &x, &y);
        to_screen(u, x, y, &sx, &sy);
        sp->lw = 0;
        sp->x = sp->vx = (int16_t)lroundf(sx);
        sp->y = sp->vy = (int16_t)lroundf(sy);
        sp->vis = square_look(u) ? on_square(u, sx, sy) : sqrtf(x * x + y * y) <= range;   // on the map, or inside the ring
        if (!sp->vis) continue;
        if (vessel_moving(v) && (v->has & SEA_COG)) {  // its speed line: six minutes on along its course, to scale
            const float a = screen_ang(u, v->cog10 * 0.1f) * D2R;
            const float len = v->sog10 * 0.1f * SEA_VECTOR_PX;
            float ax = sx, ay = sy, bx = sx + len * sinf(a), by = sy - len * cosf(a);
            if (len >= 3.0f && (square_look(u) || clip_circle((float)view_cx(u), &ax, &ay, &bx, &by, (float)PR))) {
                sp->vx = (int16_t)lroundf(bx);
                sp->vy = (int16_t)lroundf(by);
            }
        }
        // nearest first, the ships before the buoys: the panel lists the ships, NEXT goes round them
        const int buoy = v->kind == SEAK_ATON;
        int j = u->sea_n++;
        while (j > 0) {
            const vessel_t *o = &s->v[u->sea_order[j - 1]];
            const int ob = o->kind == SEAK_ATON;
            if (ob < buoy || (ob == buoy && o->dist <= v->dist)) break;
            u->sea_order[j] = u->sea_order[j - 1];
            j--;
        }
        u->sea_order[j] = (uint8_t)i;
    }

    /* labels, the planes' way (scope_frame): the picked one first, then the nearest ships, each tries six places
     * round it and takes the first that covers nothing. a buoy only when picked: they mark the fairway, the ships
     * are what is watched. in the planes' scratch: they are not placed in this mode */
    _Static_assert(SEA_MAX * 2 + SCOPE_BOXES <= SCOPE_USED, "the ships' labels in the planes' scratch");
    box_t *const used = scope_used;
    int nu = scope_boxes(u, used), sel = -1;
    for (int k = 0; k < u->sea_n; k++) {
        const int i = u->sea_order[k];
        const sea_spot_t *sp = &u->sea_spot[i];
        used[nu++] = (box_t){ sp->x - 6, sp->y - 6, 12, 12 };
        if (s->v[i].mmsi == u->sea_sel) sel = i;
    }
    const int most = GFX_H > 240 ? 9 : 6;              // a bigger scope has room for more
    const int budget = u->cfg.labels ? 1 : (sel >= 0 ? most - 1 : most);
    int placed = 0;
    for (int j = -1; j < u->sea_n && placed < budget; j++) {
        const int i = j < 0 ? sel : u->sea_order[j];
        if (i < 0 || (j >= 0 && i == sel)) continue;
        if (i != sel && (u->cfg.labels || s->v[i].kind == SEAK_ATON)) continue;
        sea_spot_t *sp = &u->sea_spot[i];
        char nb[12], l2[24];
#if RADAR_EPAPER                                       /* paper: the name alone, in its bold letters (sea_paper) */
        int w = font_width(&FONT_PAPER_S, sea_name(&s->v[i], nb, sizeof nb));
        if (w > SEA_PAPER_LW) w = SEA_PAPER_LW;
        (void)l2;
#else
        int w = font_width(LABEL_F, sea_name(&s->v[i], nb, sizeof nb));
        if (w > LABEL_W) w = LABEL_W;
        sea_line(&s->v[i], l2, sizeof l2);
        if (hud_width(l2) > w) w = hud_width(l2);
#endif
        w += 5;
        const int mid = HUD_BIG ? -13 : -9;
        const int cand[6][2] = { { 8, mid }, { -8 - w, mid }, { 5, -LABEL_H - 5 }, { 5, 6 }, { -5 - w, -LABEL_H - 5 }, { -5 - w, 6 } };
        for (int t = 0; t < 6; t++) {
            const box_t r = { sp->x + cand[t][0], sp->y + cand[t][1], w, LABEL_H };
            if (r.x < 3 || r.x + r.w > view_right(u) - 5 || r.y < 3 || r.y + r.h > GFX_H - 3) continue;
#if RADAR_EPAPER
            if (r.x + r.w > paper_free_x(u, r.y, r.y + r.h) - 8) continue;   // the radar's column is the list's
#endif
            int clash = 0;
            for (int q = 0; q < nu && !clash; q++) {
                const box_t *o = &used[q];
                if (o->x == sp->x - 6 && o->y == sp->y - 6 && o->w == 12) continue;   // its own ship may touch
                clash = overlap(r, *o);
            }
            if (clash) continue;
            sp->lx = (int16_t)r.x;
            sp->ly = (int16_t)r.y;
            sp->lw = (int16_t)r.w;
            if (nu < SCOPE_USED) used[nu++] = r;
            placed++;
            break;
        }
    }
}

int sea_pick(const ui_t *u, int x, int y)
{
    int best = -1, bd = SEA_REACH * SEA_REACH;
    if (!u->sea) return -1;
    for (int k = 0; k < u->sea_n; k++) {
        const int i = u->sea_order[k];
        const sea_spot_t *sp = &u->sea_spot[i];
        const int dx = sp->x - x, dy = sp->y - y, d = dx * dx + dy * dy;
        if (d < bd) { bd = d; best = i; }
    }
    if (best >= 0) return best;
    for (int k = 0; k < u->sea_n; k++) {               // its label: the name a finger goes for
        const int i = u->sea_order[k];
        const sea_spot_t *sp = &u->sea_spot[i];
        if (sp->lw && x >= sp->lx - 2 && x < sp->lx + sp->lw + 2 && y >= sp->ly - 2 && y < sp->ly + LABEL_H + 2) return i;
    }
    return -1;
}

/* --- on the scope --- */

/* a hull long enough on the screen to be seen as one: its outline to scale, round where its receiver stands
 * (to_bow, to_port), a pointed bow. a = where the bow points on the screen, radians */
static void hull(canvas_t *cv, const vessel_t *v, float x, float y, float a, float kpm, uint32_t col, int alpha)
{
    const float L = v->len, B = v->beam;
    const float tb = v->to_bow >= 0 ? v->to_bow : L / 2.0f, tp = v->to_port >= 0 ? v->to_port : B / 2.0f;
    const float sh = L - B * 1.2f > L * 0.6f ? B * 1.2f : L * 0.4f;   // the bow's taper, back from its tip
    const float fx = sinf(a), fy = -cosf(a), rx = cosf(a), ry = sinf(a);
    const float P[5][2] = { { tb - L, -tp }, { tb - L, B - tp }, { tb - sh, B - tp }, { tb, B / 2.0f - tp }, { tb - sh, -tp } };
    float X[5], Y[5];
    for (int i = 0; i < 5; i++) {
        X[i] = x + (P[i][0] * fx + P[i][1] * rx) * kpm;
        Y[i] = y + (P[i][0] * fy + P[i][1] * ry) * kpm;
    }
    gfx_tri(cv, X[0], Y[0], X[1], Y[1], X[2], Y[2], col, alpha / 3);
    gfx_tri(cv, X[0], Y[0], X[2], Y[2], X[4], Y[4], col, alpha / 3);
    gfx_tri(cv, X[4], Y[4], X[2], Y[2], X[3], Y[3], col, alpha / 3);
    for (int i = 0; i < 5; i++) gfx_line(cv, X[i], Y[i], X[(i + 1) % 5], Y[(i + 1) % 5], 1.2f, col, alpha);
}

/* the mark of a ship: a long triangle along its bow, filled under way, an outline standing still; a ring when
 * it has said neither its heading nor a course. a buoy a small diamond, a distress beacon a cross in a ring */
static void mark(ui_t *u, canvas_t *cv, const vessel_t *v, const sea_spot_t *sp, uint32_t col)
{
    const float s = sea_size(), x = sp->x, y = sp->y;
    if (v->kind == SEAK_ATON) {
        const float r = 3.2f * s;
        gfx_line(cv, x, y - r, x + r, y, 1.0f, col, 220);
        gfx_line(cv, x + r, y, x, y + r, 1.0f, col, 220);
        gfx_line(cv, x, y + r, x - r, y, 1.0f, col, 220);
        gfx_line(cv, x - r, y, x, y - r, 1.0f, col, 220);
        return;
    }
    if (v->kind == SEAK_SAR) {
        const float r = 4.5f * s;
        const int on = (int)((u->now / 500u) & 1u);   // it blinks, twice a second
        gfx_ring(cv, x, y, r + 2.0f, 1.2f, col, on ? 240 : 120);
        gfx_line(cv, x - r, y, x + r, y, 1.4f, col, 250);
        gfx_line(cv, x, y - r, x, y + r, 1.4f, col, 250);
        return;
    }
    const float hd = vessel_head(v);
    if (hd < 0.0f) {
        gfx_ring(cv, x, y, 3.0f * s, 1.2f, col, 230);
        return;
    }
    const float a = screen_ang(u, hd) * D2R, kpm = k_px(u) / 1000.0f;
    if ((v->has & SEA_DIM) && v->len * kpm >= 11.0f * sea_size() * SEA_HULL_K) {   // the mark is 11 long (below)
        hull(cv, v, x, y, a, kpm, col, 230);
        return;
    }
    const float fx = sinf(a), fy = -cosf(a), rx = cosf(a), ry = sinf(a);
    const float L = 6.5f * s, T = 4.5f * s, W = 3.4f * s;   // its bow out front, its stern back, half its beam
    const float ax = x + fx * L, ay = y + fy * L;
    const float bx = x - fx * T + rx * W, by = y - fy * T + ry * W;
    const float cx = x - fx * T - rx * W, cy = y - fy * T - ry * W;
    if (vessel_moving(v)) {
        gfx_tri(cv, ax, ay, bx, by, cx, cy, RADAR_EPAPER ? col : gfx_mix(col, C_FOCUS, 60), 255);   // paper: its ink alone
    } else {
        gfx_line(cv, ax, ay, bx, by, 1.2f, col, 235);
        gfx_line(cv, bx, by, cx, cy, 1.2f, col, 235);
        gfx_line(cv, cx, cy, ax, ay, 1.2f, col, 235);
    }
}

/* on the light map, under its mark: the same shape larger and dark, as the planes have there */
static void mark_edge(ui_t *u, canvas_t *cv, const vessel_t *v, const sea_spot_t *sp)
{
    const float s = sea_size(), x = sp->x, y = sp->y, hd = vessel_head(v);
    if (v->kind == SEAK_ATON || v->kind == SEAK_SAR || hd < 0.0f) {
        gfx_disc(cv, x, y, (v->kind == SEAK_SAR ? 6.5f : 4.6f) * s, CL_EDGE, 200);
        return;
    }
    const float a = screen_ang(u, hd) * D2R, kpm = k_px(u) / 1000.0f;
    if ((v->has & SEA_DIM) && v->len * kpm >= 11.0f * s * SEA_HULL_K) {
        hull(cv, v, x, y, a, kpm, CL_EDGE, 255);       // its plan, and dark lines wider than its own
        hull(cv, v, x, y, a, kpm, CL_EDGE, 255);
        return;
    }
    const float fx = sinf(a), fy = -cosf(a), rx = cosf(a), ry = sinf(a), L = 9.5f * s, T = 6.2f * s, W = 5.4f * s;
    gfx_tri(cv, x + fx * L, y + fy * L, x - fx * T + rx * W, y - fy * T + ry * W, x - fx * T - rx * W, y - fy * T - ry * W, CL_EDGE, 200);
}

void sea_draw(ui_t *u, canvas_t *cv)
{
    const int classic = u->cfg.look == LOOK_CLASSIC;
    const sea_t *s = u->sea;
    if (!s || !gfx_touches(cv, SCY - RQ - 20, SCY + RQ + 20)) return;
    for (int q = u->sea_n - 1; q >= 0; q--) {          // farthest first, the nearest on top
        const int i = u->sea_order[q];
        const vessel_t *v = &s->v[i];
        const sea_spot_t *sp = &u->sea_spot[i];
        const int picked = v->mmsi == u->sea_sel;
        if (!picked) {                                 // its rows: none in this strip, none of the work (planes())
            int ya = sp->y - 26, yb = sp->y + 26;
            if (sp->vy - 2 < ya) ya = sp->vy - 2;
            if (sp->vy + 2 > yb) yb = sp->vy + 2;
            if (!gfx_touches(cv, ya, yb)) continue;
        }
        const uint32_t col = sea_colour(v);
        const int line = sp->vx != sp->x || sp->vy != sp->y;
        if (picked) {
            gfx_line(cv, (float)view_cx(u), SCY, sp->x, sp->y, 1.0f, C_FOCUS, 60);   // home to it
            gfx_glow(cv, sp->x, sp->y, 16.0f, C_FOCUS, 100);
        }
        if (line) gfx_line(cv, sp->x, sp->y, sp->vx, sp->vy, classic ? 1.4f : 1.0f, classic ? gfx_mix(col, CL_EDGE, 150) : picked ? C_FOCUS : col,
                           classic ? 220 : picked ? 170 : 130);
        if (!gfx_touches(cv, sp->y - 26, sp->y + 26)) continue;
        if (classic) mark_edge(u, cv, v, sp);          // light ground: light does not show
        else if (v->kind != SEAK_ATON) gfx_glow(cv, sp->x, sp->y, 8.0f * sea_size(), col, 90);
        mark(u, cv, v, sp, col);
        if (picked) {                                  // four arcs turning round it, once in 3 s: the planes' own
            const float rot = (float)(u->now % 3000u) * (360.0f / 3000.0f);
            for (int a4 = 0; a4 < 4; a4++)
                gfx_arc(cv, sp->x, sp->y, 12.0f, rot + a4 * 90.0f - 20.0f, rot + a4 * 90.0f + 20.0f, 1.4f, C_FOCUS, 230);
        }
    }
    // labels on top of every ship: a card in its colour (label_card), a line to it
    for (int k = 0; k < u->sea_n; k++) {
        const int i = u->sea_order[k];
        const vessel_t *v = &s->v[i];
        const sea_spot_t *sp = &u->sea_spot[i];
        if (!sp->lw) continue;
        const int ta = sp->ly < sp->y ? sp->ly : sp->y, tb = sp->ly + LABEL_H > sp->y ? sp->ly + LABEL_H : sp->y;
        if (!gfx_touches(cv, ta - 2, tb + 2)) continue;
        const uint32_t col = sea_colour(v);
        char nb[12], l2[24];
        const label_ink_t ink = label_card(u, cv, sp->lx, sp->ly, sp->lw, col, v->mmsi == u->sea_sel);
        font_text_clip(cv, LABEL_F, sp->lx + 3, sp->ly, sea_name(v, nb, sizeof nb), ink.name, 255, LABEL_W);
        sea_line(v, l2, sizeof l2);
        hud_text(cv, sp->lx + 3, sp->ly + LABEL_DY, l2, ink.dim, 230);
        const float nx = clampf((float)sp->x, (float)sp->lx, (float)(sp->lx + sp->lw - 1));
        const float ny = clampf((float)sp->y, (float)sp->ly, (float)(sp->ly + LABEL_H - 1));
        const float dx = nx - sp->x, dy = ny - sp->y, l = sqrtf(dx * dx + dy * dy);
        if (l > 7.0f) gfx_line(cv, sp->x + dx / l * 5.5f, sp->y + dy / l * 5.5f, nx, ny, 1.0f, ink.line, ink.line_a);
    }
}

#if RADAR_EPAPER
/* paper's SHIPS (ui_paper.c, the radar printed): the marks black on a white ground of their own, as the planes are
 * there, filled under way and an outline standing still; the picked one in a ring. no colour for what a ship carries:
 * the column says it in words. a label the name alone, a white card */
void sea_paper(ui_t *u, canvas_t *cv)
{
    const sea_t *s = sea_here(u);
    if (!s) return;
    const float k = sea_size();
    for (int q = u->sea_n - 1; q >= 0; q--) {          // farthest first, the nearest on top
        const int i = u->sea_order[q];
        const vessel_t *v = &s->v[i];
        const sea_spot_t *sp = &u->sea_spot[i];
        const int ya = (sp->vy < sp->y ? sp->vy : sp->y) - 16, yb = (sp->vy > sp->y ? sp->vy : sp->y) + 16;
        if (!sp->vis || !gfx_touches(cv, ya, yb)) continue;
        if (sp->vx != sp->x || sp->vy != sp->y) gfx_line(cv, sp->x, sp->y, sp->vx, sp->vy, 1.2f, P_BLACK, 255);
        gfx_disc(cv, sp->x, sp->y, 7.5f * k, P_WHITE, 255);
        mark(u, cv, v, sp, P_BLACK);
        if (v->mmsi == u->sea_sel) gfx_ring(cv, sp->x, sp->y, 11.0f * k, 2.0f, P_BLACK, 255);
    }
    for (int q = 0; q < u->sea_n; q++) {
        const int i = u->sea_order[q];
        const vessel_t *v = &s->v[i];
        const sea_spot_t *sp = &u->sea_spot[i];
        if (!sp->lw) continue;
        const int ta = sp->ly < sp->y ? sp->ly : sp->y, tb = sp->ly + LABEL_H > sp->y ? sp->ly + LABEL_H : sp->y;
        if (!gfx_touches(cv, ta - 2, tb + 2)) continue;
        const int inv = v->mmsi == u->sea_sel;
        const uint32_t bg = inv ? P_BLACK : P_WHITE, fg = inv ? P_WHITE : P_BLACK;
        const float nx = clampf((float)sp->x, (float)sp->lx, (float)(sp->lx + sp->lw - 1));
        const float ny = clampf((float)sp->y, (float)sp->ly, (float)(sp->ly + LABEL_H - 1));
        const float dx = nx - sp->x, dy = ny - sp->y, l = sqrtf(dx * dx + dy * dy);
        if (l > 9.0f) gfx_line(cv, sp->x + dx / l * 7.0f, sp->y + dy / l * 7.0f, nx, ny, 1.0f, P_BLACK, 255);
        gfx_fill(cv, sp->lx, sp->ly, sp->lw, LABEL_H, bg, 255);
        char nb[12];
        font_text_clip(cv, &FONT_PAPER_S, sp->lx + 3, sp->ly + (LABEL_H - FONT_LINE_H(&FONT_PAPER_S)) / 2, sea_name(v, nb, sizeof nb), fg, 255, sp->lw - 5);
    }
}

static void sea_select(ui_t *u, int i);

/* the keys: a press the nearest ship, then the next, after the last none, as the planes go (ui.c step_plane) */
void sea_step(ui_t *u)
{
    const int ns = u->sea ? sea_ships(u) : 0;
    int at = -1;
    for (int k = 0; k < ns; k++) if (u->sea->v[u->sea_order[k]].mmsi == u->sea_sel) at = k;
    sea_select(u, at + 1 < ns ? u->sea_order[at + 1] : -1);
}
#endif

/* --- RADAR and MAP, SHIPS looking round home: the ships faint under the planes. a mark each in one quiet colour, as
 * the radar's own colours there say how high a plane flies: no names, no buoys, nothing a finger picks --- */

/* the table under the planes: round home, and only while SHIPS looks there too. one older than SEA_GHOST_MS is not
 * drawn: where the board has no room to ask under the planes (the 2.8"'s MAP), the ships would stand where they were */
#define SEA_GHOST_MS (4u * SEA_EVERY_MS)
const sea_t *sea_under(const ui_t *u)
{
    const sea_t *s = u->sea_at.own ? NULL : sea_here(u);
    return s && s->updated && u->now - s->updated <= SEA_GHOST_MS ? s : NULL;
}

void sea_ghost_frame(ui_t *u)
{
    const sea_t *s = sea_under(u);
    const float range = range_km(&u->cfg);
    for (int i = 0; s && i < s->n; i++) {
        const vessel_t *v = &s->v[i];
        sea_spot_t *sp = &u->sea_spot[i];
        float x, y, sx, sy;
        vessel_now(s, v, u->now, &x, &y);
        to_screen(u, x, y, &sx, &sy);
        sp->lw = 0;
        sp->x = sp->vx = (int16_t)lroundf(sx);
        sp->y = sp->vy = (int16_t)lroundf(sy);
        sp->vis = square_look(u) ? on_square(u, sx, sy) : sqrtf(x * x + y * y) <= range;
        sp->vis = sp->vis && v->kind != SEAK_ATON;
    }
}

void sea_ghosts(ui_t *u, canvas_t *cv)
{
    const sea_t *s = sea_under(u);
    const float z = sea_size() * 0.85f;
    const uint32_t c = ghost_col(u);
    for (int i = 0; s && i < s->n; i++) {
        const vessel_t *v = &s->v[i];
        const sea_spot_t *sp = &u->sea_spot[i];
        if (!sp->vis || !gfx_touches(cv, sp->y - 10, sp->y + 10)) continue;
        const float x = sp->x, y = sp->y, hd = vessel_head(v);
        if (hd < 0.0f) {                               // neither its heading nor a course: a ring
            gfx_ring(cv, x, y, 2.6f * z, 1.0f, c, 120);
            continue;
        }
        const float a = screen_ang(u, hd) * D2R, fx = sinf(a), fy = -cosf(a), rx = cosf(a), ry = sinf(a);
        const float ax = x + fx * 6.5f * z, ay = y + fy * 6.5f * z;   // the ship's own mark, smaller and faint
        const float bx = x - fx * 4.5f * z + rx * 3.4f * z, by = y - fy * 4.5f * z + ry * 3.4f * z;
        const float cx = x - fx * 4.5f * z - rx * 3.4f * z, cy = y - fy * 4.5f * z - ry * 3.4f * z;
        if (vessel_moving(v)) gfx_tri(cv, ax, ay, bx, by, cx, cy, c, 90);
        gfx_line(cv, ax, ay, bx, by, 1.0f, c, 130);
        gfx_line(cv, bx, by, cx, cy, 1.0f, c, 130);
        gfx_line(cv, cx, cy, ax, ay, 1.0f, c, 130);
    }
}

/* --- the panel --- */

// the two buttons of a picked ship, NEXT and X, each as wide as one and a half of the radar's three
static void sea_buttons(ui_t *u, canvas_t *cv)
{
    if (!gfx_touches(cv, BTN_Y - 1, BTN_Y + BTN_H + 1)) return;
    button(cv, TX - 3, BTN_Y, BTN2_W, BTN_H, "NEXT", ui_pressing(u) && u->t_hit == HIT_BTN + 1 ? 2 : 0);
    button(cv, TX - 3 + BTN2_W + 3, BTN_Y, BTN2_W, BTN_H, "X", ui_pressing(u) && u->t_hit == HIT_BTN + 2 ? 2 : 0);
}

// the nearest ships, the radar's list with the speed where it has the height
static void sea_overview(ui_t *u, canvas_t *cv)
{
    char buf[32], d[16];
    const int wide = PANEL_WIDE, ns = u->sea ? sea_ships(u) : 0;
    if (!ui_update(u) || square_look(u)) panel_title(u, cv, "SHIPS", NULL);   // a newer version: over the radar its note is the title (main_draw)
    if (gfx_touches(cv, 19, 47)) {                     // how many, in what range
        snprintf(buf, sizeof buf, "%d", sea_count(u));
        font_text(cv, &FONT_LARGE, TX - 1, 19, buf, C_FOCUS, 255);
        const int w = font_width(&FONT_LARGE, buf);
        fmt_dist(u, range_km(&u->cfg), d, sizeof d);
        snprintf(buf, sizeof buf, "IN %s", d);
        if (wide) {
            font_text(cv, &FONT_SMALL, TX + w + 6, 21, "SHIPS", C_PRIM, 245);
            font_text(cv, &FONT_SMALL, TX + w + 6, 33, buf, C_DIM, 240);
        } else {
            micro_text(cv, TX + w + 4, 27, "SHIPS", C_PRIM, 240, 1);
            micro_text(cv, TX + w + 4, 35, buf, C_DIM, 230, 1);
        }
    }
    const int cy = wide ? 48 : 41, py = wide ? 64 : 52;   // the town is in the corner: its country and the point here
    if (mid_country(u)[0] && gfx_touches(cv, cy, cy + (wide ? 14 : 10)))   // SHIPS' own point: its own
        font_text_clip(cv, wide ? &FONT_MEDIUM : &FONT_SMALL, TX, cy, mid_country(u), C_DIM, 235, TX2 - TX);
    if (gfx_touches(cv, py, py + (wide ? 10 : 6))) {
        home_coords(u, buf, sizeof buf);
        if (wide) font_text(cv, &FONT_SMALL, TX, py, buf, C_QUIET, 240);
        else micro_text(cv, TX, py, buf, C_QUIET, 230, 1);
    }
    const int hy = wide ? 79 : 60;
    if (gfx_touches(cv, hy - 3, hy + 9)) {
        hud_text(cv, TX, hy, "NEAREST", C_QUIET, 230);
        if (wide) {
            const char *du = unit_name(u->cfg.dist_unit);
            if (NEAR_TYPE) hud_text(cv, NEAR_TYPE_X, hy, "TYPE", C_QUIET, 230);
            hud_text(cv, NEAR_ALT_R - hud_width("KN"), hy, "KN", C_QUIET, 230);
            hud_text(cv, NEAR_DIST_R - hud_width(du), hy, du, C_QUIET, 230);
        }
        gfx_hline(cv, TX, TX2, hy + (HUD_BIG ? 9 : 7), C_QUIET, 110);
    }
    const int ny = (NEAR_H - 14) / 2;
    for (int k = 0; k < NEAR_N && k < ns; k++) {
        const vessel_t *v = &u->sea->v[u->sea_order[k]];
        const int y = NEAR_Y0 + k * NEAR_H;
        if (!gfx_touches(cv, y - 1, y + NEAR_H - 2)) continue;
        if (ui_pressing(u) && u->t_hit == HIT_ROW + k) gfx_fill(cv, TX - 2, y - 1, TX2 - TX + 4, NEAR_H - 1, C_PRIM, 60);
        char nb[12];
        fmt_dist(u, v->dist, d, sizeof d);
        char *sp = strchr(d, ' ');
        if (sp) *sp = 0;                               // just the number: the unit is over the column
        if (!wide) {
            gfx_disc(cv, TX + 2.5f, y + 6.0f, 2.2f, sea_colour(v), 255);
            font_text_clip(cv, &FONT_SMALL, TX + 8, y + 1, sea_name(v, nb, sizeof nb), C_FOCUS, 245, TX2 - micro_width(d, 1) - 4 - (TX + 8));
            micro_text(cv, TX2 - micro_width(d, 1), y + 3, d, C_DIM, 230, 1);
            continue;
        }
        // a ship's name is longer than a callsign: it runs on to the speed's own left edge, not the column's
        if (vessel_moving(v)) snprintf(buf, sizeof buf, "%.1f", v->sog10 * 0.1);
        else snprintf(buf, sizeof buf, "-");
        const int sw = font_width(&FONT_SMALL, buf);
        gfx_disc(cv, TX + 3.0f, y + NEAR_H / 2.0f - 0.5f, 2.8f, sea_colour(v), 255);
        font_text_clip(cv, &FONT_MEDIUM, TX + 10, y + ny, sea_name(v, nb, sizeof nb), C_FOCUS, 250,
                       (NEAR_TYPE ? NEAR_TYPE_X : NEAR_ALT_R - sw) - 6 - (TX + 10));
        if (NEAR_TYPE) font_text_clip(cv, &FONT_SMALL, NEAR_TYPE_X, y + ny + 3, sea_type_name(v), C_DIM, 235, 60);
        font_text(cv, &FONT_SMALL, NEAR_ALT_R - sw, y + ny + 3, buf, C_DIM, 240);
        font_text(cv, &FONT_SMALL, NEAR_DIST_R - font_width(&FONT_SMALL, d), y + ny + 3, d, C_DIM, 240);
    }
    if (!ns && gfx_touches(cv, NEAR_Y0 + 4, NEAR_Y0 + 14)) {
        const char *s = u->sea && u->sea->updated ? "NO SHIPS IN RANGE" : "WAITING";
        if (wide) font_text(cv, &FONT_SMALL, TX, NEAR_Y0 + 4, s, C_DIM, 240);
        else micro_text(cv, TX, NEAR_Y0 + 4, s, C_DIM, 230, 1);
    }
    // where the radar has its buttons: whose ships these are, as Open Waters asks
    const int ay = BTN_Y + BTN_H / 2 - (wide ? 6 : 3);
    if (gfx_touches(cv, ay - 2, ay + 12)) {
        const char *a = "AIS: OPEN WATERS";
        if (wide) font_text(cv, &FONT_SMALL, TX, ay, a, C_QUIET, 235);
        else micro_text(cv, TX, ay, a, C_QUIET, 230, 1);
    }
}

// the picked ship's card: what it is, how it goes, where to, how big; the radar's card's shape
static void sea_card(ui_t *u, canvas_t *cv, const vessel_t *v)
{
    char buf[40], b2[16], nb[12];
    const int wide = PANEL_WIDE, dest = v->dest[0] != 0, moving = vessel_moving(v);
    const uint32_t col = sea_colour(v);
    const char *nav = sea_nav_name(v);
    if (!wide) panel_title(u, cv, sea_type_name(v), NULL);   // the 2.8": what it is, the corner has the way home
    else panel_title(u, cv, "TRACKING", sea_type_name(v));
    const int y0 = (wide ? 52 : 46) + (dest ? 14 : 0), vy = y0 + (wide ? 12 : 9);   // the speed's caption, and the speed
    if (gfx_touches(cv, 19, vy + 26)) {
        font_text_clip(cv, &FONT_MEDIUM, TX, wide ? 19 : 21, sea_name(v, nb, sizeof nb), C_FOCUS, 255, PW - 10);
        snprintf(buf, sizeof buf, "%s%s%09u", v->flag, v->flag[0] ? " " : "", (unsigned)v->mmsi);
        font_text_clip(cv, wide ? &FONT_MEDIUM : &FONT_SMALL, TX, wide ? 36 : 34, buf, C_DIM, 235, PW - 10);
        if (dest) {
            snprintf(buf, sizeof buf, "> %s", v->dest);
            const int big = micro_width(buf, 2) <= PW - 10;   // the longest is 20 letters
            micro_text(cv, TX, y0 - (big ? 13 : 11), buf, C_PRIM, 240, big ? 2 : 1);
        }
        // under way its speed, big; else what it is doing instead, as its crew set it: MOORED, AT ANCHOR. a buoy neither
        if (v->kind != SEAK_ATON) {
            const char *cap = moving ? "SPEED, KN" : "STATUS";
            if (wide) font_text(cv, &FONT_SMALL, TX, y0 + 1, cap, C_QUIET, 240);
            else micro_text(cv, TX, y0 + 2, cap, C_QUIET, 230, 1);
            if (moving) {
                snprintf(buf, sizeof buf, "%.1f", v->sog10 * 0.1);
                font_text(cv, &FONT_LARGE, TX - 1, vy, buf, col, 255);
            } else {
                const char *st = nav && v->nav ? nav : (v->has & SEA_SOG) ? "STOPPED" : "NO DATA";
                const int sc = micro_width(st, 2) <= TX2 - TX ? 2 : 1;   // NOT UNDER COMMAND: small, or it runs off
                micro_text(cv, TX, vy + 3, st, col, 245, sc);
            }
        }
    }
    int y = y0 + (wide ? 42 : 38);                     // what is known of it, most wanted first
    if (nav && moving && v->nav)                       // standing still it is said big above; under way by engine goes without saying
        y = panel_row(cv, y, "NAV", nav, v->nav == 14 || v->nav == 2 || v->nav == 6 ? C_ALARM : C_PRIM);
    if (v->has & SEA_COG && vessel_moving(v)) {
        snprintf(buf, sizeof buf, "%03d\xC2\xB0", (int)lroundf(v->cog10 * 0.1f) % 360);
        y = panel_row(cv, y, "COG", buf, C_PRIM);
    }
    if (v->has & SEA_HDG) {
        snprintf(buf, sizeof buf, "%03d\xC2\xB0", (int)v->heading);
        y = panel_row(cv, y, "HDG", buf, C_PRIM);
    }
    if (v->has & SEA_DIM) {
        snprintf(buf, sizeof buf, "%u X %u M", (unsigned)v->len, (unsigned)v->beam);
        y = panel_row(cv, y, "SIZE", buf, C_PRIM);
    }
    if (v->has & SEA_DRAUGHT) {
        snprintf(buf, sizeof buf, "%.1f M", v->draught10 * 0.1);
        y = panel_row(cv, y, "DRFT", buf, C_PRIM);
    }
    fmt_dist(u, v->dist, b2, sizeof b2);
    const float brg = wrap360(atan2f(v->x, v->y) / D2R);
    snprintf(buf, sizeof buf, "%s %03d\xC2\xB0", b2, (int)lroundf(brg) % 360);
    y = panel_row(cv, y, "DIST", buf, C_PRIM);
    const uint32_t age = (u->now - v->seen) / 1000u;   // as old as Open Waters said when it was asked, and older since
    if (age < 90u) snprintf(buf, sizeof buf, "%uS AGO", (unsigned)age);
    else if (age < 5400u) snprintf(buf, sizeof buf, "%u MIN AGO", (unsigned)(age / 60u));
    else snprintf(buf, sizeof buf, "%u H AGO", (unsigned)(age / 3600u));
    y = panel_row(cv, y, "SEEN", buf, age < 600u ? C_DIM : C_LOW);
    const char *via = sea_src_name(v->src);            // whose receivers heard it: Open Waters' terms ask it said
    if (via) panel_row(cv, y, "VIA", via, C_DIM);
    sea_buttons(u, cv);
}

void sea_panel(ui_t *u, canvas_t *cv)
{
    const vessel_t *v = sea_picked(u);
    if (v) sea_card(u, cv, v);
    else sea_overview(u, cv);
}

/* --- taps --- */

int sea_hit(const ui_t *u, int x, int y)
{
    if (y >= BTN_Y - 2) return u->sea_sel ? btn_hit(x, 1) : HIT_NONE;   // NEXT, X; the list's line there is only words
    if (!u->sea_sel && y >= NEAR_Y0 && y < NEAR_Y0 + NEAR_N * NEAR_H) {
        const int k = (y - NEAR_Y0) / NEAR_H;
        return u->sea && k < sea_ships(u) ? HIT_ROW + k : HIT_NONE;
    }
    return HIT_PANEL;
}

static void sea_select(ui_t *u, int i) { u->sea_sel = i >= 0 && u->sea ? u->sea->v[i].mmsi : 0u; }

int sea_act(ui_t *u, int hit, int x, int y)
{
    if (hit == HIT_SCOPE) {
        sea_select(u, sea_pick(u, x, y));
        return 1;
    }
    if (hit >= HIT_ROW && hit < HIT_ROW + SEA_MAX) {
        const int k = hit - HIT_ROW;
        if (u->sea && k < sea_ships(u)) sea_select(u, u->sea_order[k]);
        return 1;
    }
    if (u->sea_sel && (hit == HIT_BTN + 1 || hit == HIT_PANEL)) {   // NEXT: the next nearest ship, round again
        const int ns = u->sea ? sea_ships(u) : 0;
        int at = -1;
        for (int k = 0; k < ns; k++) if (u->sea->v[u->sea_order[k]].mmsi == u->sea_sel) at = k;
        if (ns) sea_select(u, u->sea_order[(at + 1) % ns]);
        return 1;
    }
    if (hit == HIT_BTN + 2) {
        u->sea_sel = 0;
        return 1;
    }
    return 0;
}

#endif
