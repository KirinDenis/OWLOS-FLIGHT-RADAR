/* the scene: the four demos, the look, the column. see scene.h */
#include "scene.h"
#include "demo.h"
#include "hud.h"

static const demo_t *const DEMOS[] = { &DEMO_VECTOR, &DEMO_STARS, &DEMO_PLASMA, &DEMO_FIRE };
#define NDEMOS ((int)(sizeof DEMOS / sizeof DEMOS[0]))

static glow_t s_glow;
static uint16_t (*s_col)[1024];
static int s_demo, s_look, s_knob;
static int s_pressed = KEY_NONE;       /* a key let go on itself, done at the next frame */
static unsigned s_changed, s_next;     /* this frame's parts; what touch and scene_all add for the next */
static int s_finger;                   /* where the press that is down began: 1 the window, 2 the column */

static void choose(int k)
{
    s_demo = (k % NDEMOS + NDEMOS) % NDEMOS;
    s_knob = DEMOS[s_demo]->knob_start;
    DEMOS[s_demo]->start(&s_glow);
}

void scene_init(uint8_t *glow, uint16_t (*col)[1024])
{
    s_glow = (glow_t){ glow, DEMO_W, SCREEN_H };
    s_col = col;
    s_look = LOOK_SCIFI;
    look_make(s_col, s_look);
    hud_start();
    choose(0);
    s_next = (1u << PARTS) - 1;
}

void scene_all(void)
{
    s_next = (1u << PARTS) - 1;
}

void scene_frame(uint32_t now_ms, uint32_t took_ms)
{
    unsigned c = s_next | 1u << PART_DEMO;
    s_next = 0;
    switch (s_pressed) {
    case KEY_DEMO:
        choose(s_demo + 1);
        c |= 1u << PART_KEYS;
        break;
    case KEY_LOOK:
        s_look = (s_look + 1) % LOOKS;
        look_make(s_col, s_look);
        c = (1u << PARTS) - 1;                         /* every colour on the glass is another now */
        break;
    case KEY_LESS:
    case KEY_MORE: {
        const int k = s_knob + (s_pressed == KEY_MORE ? 1 : -1);
        s_knob = k < KNOB_MIN ? KNOB_MIN : k > KNOB_MAX ? KNOB_MAX : k;
        c |= 1u << PART_KEYS;
        break;
    }
    default:
        break;
    }
    s_pressed = KEY_NONE;
    DEMOS[s_demo]->frame(&s_glow, now_ms, s_knob);
    c |= hud_frame(now_ms, took_ms);
    s_changed = c;
}

unsigned scene_changed(void)
{
    return s_changed;
}

void scene_draw(light_t *lt)
{
    if (lt->x0 < DEMO_W) {
        DEMOS[s_demo]->draw(&s_glow, lt, s_knob);
        return;
    }
    const hud_says_t says = { DEMOS[s_demo]->name, look_name(s_look), DEMOS[s_demo]->knob, s_knob };
    hud_draw(lt, &says);
}

void scene_pack(const light_t *lt, uint16_t *out, int swap)
{
    look_pack(s_col, lt, out, swap);
}

void scene_touch(int x, int y, int down)
{
    if (down && !s_finger) {
        s_finger = x < DEMO_W ? 1 : 2;
    }
    if (s_finger == 1) {
        const int wx = x < 0 ? 0 : x >= DEMO_W ? DEMO_W - 1 : x;
        DEMOS[s_demo]->touch(wx, y, down);
    } else if (s_finger == 2) {
        const int k = hud_touch(x, y, down, &s_next);
        if (k != KEY_NONE) {
            s_pressed = k;
        }
    }
    if (!down) {
        s_finger = 0;
    }
}

const char *scene_demo(void) { return DEMOS[s_demo]->name; }
const char *scene_look(void) { return look_name(s_look); }
int scene_knob(void) { return s_knob; }
