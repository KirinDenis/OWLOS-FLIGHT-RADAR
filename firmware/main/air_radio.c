/* air_radio - listening only. a visit to a channel is the driver's own passive scan of that one channel: the board is
 * on its network, so the driver must not be tuned away by hand, and its scan tells the router to keep what comes
 * meanwhile. the scan's own list is thrown away: with the promiscuous callback on, every frame of the visit comes here,
 * the beacons and the traffic, and that says how busy the channel is and who keeps it so.
 * between two visits the radio is home for HOME_MS, longer while a server is asked: the planes and the weather come in
 * as ever, only slower */
#include "air_radio.h"

#if DESK_SQUARE && RADAR_AIR_LISTEN
#include <string.h>
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "net.h"

static const char *TAG = "air";

#define HOME_MS   80                       /* home between two visits */
#define ASK_MS    260                      /* and while a server's answer comes. with HOME_MS then too some took 15 s, some never came */
#define RING      3                        /* visits: one filled, the others waiting for the screen */

static volatile uint8_t s_on, s_away, s_listening;   // wanted; a scan of ours runs; frames are taken in
static volatile uint8_t s_w, s_r;          // the ring: the visit being filled, the oldest the screen has not taken
static volatile uint8_t s_stay, s_much, s_asking;
static air_visit_t      *s_v;              // the ring, in the heap while it runs
static SemaphoreHandle_t s_lock;           // between a frame coming in and the visit it goes to changing
static esp_timer_handle_t s_next;
static uint8_t          s_ch, s_turn;      // the round's channel; how many visits since the last one of the round
static int64_t          s_t0;
static uint32_t         s_lost;            // frames that came while the visit changed, and visits the screen had no room for

/* on the WiFi's task: short */
static void on_frame(void *buf, wifi_promiscuous_pkt_type_t type)
{
    (void)type;
    if (!s_listening) return;
    const wifi_promiscuous_pkt_t *f = buf;
    const int len = (int)f->rx_ctrl.sig_len, held = len < 1500 ? len : 1500;   // what is read of it: the driver's buffers are 1600
    if (xSemaphoreTake(s_lock, 0) != pdTRUE) { s_lost++; return; }
    if (s_listening && s_v && f->rx_ctrl.channel == s_v[s_w].ch) {
#if CONFIG_SOC_WIFI_HE_SUPPORT
        // the newer chips say the frame's kind otherwise; of the fast ones no rate, 65 Mbit/s stands for it
        const int slow = f->rx_ctrl.cur_bb_format == RX_BB_FORMAT_11B || f->rx_ctrl.cur_bb_format == RX_BB_FORMAT_11G;
        const uint32_t us = air_time(len, !slow, f->rx_ctrl.rate, 7, 0, 0, 0);
#else
        const uint32_t us = air_time(len, f->rx_ctrl.sig_mode, f->rx_ctrl.rate, f->rx_ctrl.mcs, f->rx_ctrl.cwb,
                                     f->rx_ctrl.sgi, f->rx_ctrl.aggregation);
#endif
        air_frame(&s_v[s_w], f->payload, held - 4, f->rx_ctrl.rssi, f->rx_ctrl.timestamp, us, f->rx_ctrl.rx_state == 0);
    }
    xSemaphoreGive(s_lock);
}

static void again(uint32_t ms)
{
    if (s_on) esp_timer_start_once(s_next, ms * 1000u);
}

/* on the timer's task: off to the next channel */
static void go(void *arg)
{
    (void)arg;
    if (!s_on || s_away) return;
    if (net_scanning()) { again(250); return; }        // the WiFi page's own scan: two at once end each other
    int ch = s_stay, last = 0;
    if (!ch || ++s_turn > (s_much ? 3 : 1)) {          // the round goes on
        s_turn = 0;
        s_ch = (uint8_t)(s_ch % AIR_CH + 1);
        ch = s_ch;
        last = ch == AIR_CH;
    }
    air_visit_t *v = &s_v[s_w];
    air_visit_begin(v, ch);                            // nothing writes to it: s_listening is 0
    v->last = (uint8_t)last;
    const wifi_scan_config_t sc = {
        .channel = (uint8_t)ch, .show_hidden = true, .scan_type = WIFI_SCAN_TYPE_PASSIVE, .scan_time.passive = AIR_LISTEN_MS,
    };
    s_away = 1;
    s_t0 = esp_timer_get_time();
    s_listening = 1;
    if (esp_wifi_scan_start(&sc, false) == ESP_OK) return;
    s_listening = 0;                                   // it joins a network just now: later, the same channel
    s_away = 0;
    if (!s_turn) s_ch = (uint8_t)(s_ch > 1 ? s_ch - 1 : AIR_CH);
    again(250);
}

int air_radio_away(void) { return s_away; }

void air_radio_asking(int on) { s_asking = (uint8_t)on; }

/* on the event task, whose stack is small: no log here */
int air_radio_back(int ok)
{
    if (!s_away) return 0;
    const uint32_t ms = (uint32_t)((esp_timer_get_time() - s_t0) / 1000);
    esp_wifi_clear_ap_list();
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_listening = 0;
    if (ok && s_on) {
        s_v[s_w].ms = (uint16_t)ms;
        const uint8_t n = (uint8_t)((s_w + 1) % RING);
        if (n != s_r) s_w = n;                         // the screen is behind: this one is filled again
        else s_lost++;
    }
    xSemaphoreGive(s_lock);
    s_away = 0;
    again(s_asking ? ASK_MS : HOME_MS);
    return 1;
}

void air_radio_stay(int ch, int much)
{
    s_stay = (uint8_t)(ch >= 1 && ch <= AIR_CH ? ch : 0);
    s_much = (uint8_t)much;
}

const air_visit_t *air_radio_next(void) { return s_v && s_r != s_w ? &s_v[s_r] : NULL; }

void air_radio_taken(void) { s_r = (uint8_t)((s_r + 1) % RING); }

void air_radio_run(int on)
{
    static uint8_t said;
    if (s_away && esp_timer_get_time() - s_t0 > 4000000) {
        ESP_LOGW(TAG, "a visit never ended");          // not seen; but while s_away is set nothing joins a network
        s_listening = 0;
        s_away = 0;
        again(HOME_MS);
    }
    if (on && !s_on) {
        if (s_away) return;                            // the last visit of the time before is not over yet
        if (!s_lock) s_lock = xSemaphoreCreateMutex();
        if (!s_next) {
            const esp_timer_create_args_t a = { .callback = go, .name = "air" };
            if (esp_timer_create(&a, &s_next) != ESP_OK) s_next = NULL;
        }
        if (!s_v) s_v = heap_caps_malloc(RING * sizeof *s_v, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
        if (!s_lock || !s_next || !s_v) return;        // no memory just now: the next frame asks again
        s_w = s_r = 0;
        s_ch = s_turn = 0;
        s_lost = 0;
        const wifi_promiscuous_filter_t all = {
            .filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT | WIFI_PROMIS_FILTER_MASK_DATA | WIFI_PROMIS_FILTER_MASK_CTRL
        };
        const wifi_promiscuous_filter_t ctrl = { .filter_mask = WIFI_PROMIS_CTRL_FILTER_MASK_ALL };
        esp_wifi_set_promiscuous_filter(&all);
        esp_wifi_set_promiscuous_ctrl_filter(&ctrl);
        esp_wifi_set_promiscuous_rx_cb(on_frame);
        const esp_err_t e = esp_wifi_set_promiscuous(true);
        if (e != ESP_OK) {                             // the WiFi is not started yet
            if (!said) ESP_LOGW(TAG, "cannot listen: %s", esp_err_to_name(e));
            said = 1;                                  // asked again each frame, said once
            return;
        }
        said = 0;
        s_on = 1;
        again(20);
        ESP_LOGI(TAG, "listening, heap %u", (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT));
    } else if (!on && s_on) {
        s_on = 0;
        esp_timer_stop(s_next);
        esp_wifi_set_promiscuous(false);
        if (s_away) esp_wifi_scan_stop();              // its end comes as an event, air_radio_back
    } else if (!on && s_v && !s_away) {
        xSemaphoreTake(s_lock, portMAX_DELAY);         // a frame on its way in has seen s_listening by now
        heap_caps_free(s_v);
        s_v = NULL;
        xSemaphoreGive(s_lock);
        ESP_LOGI(TAG, "not listening, %u lost, heap %u", (unsigned)s_lost, (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT));
    }
}
#elif DESK_SQUARE
/* the P4 boards (config.h RADAR_AIR_LISTEN): their WiFi is a C6 beside the P4, reached through ESP-Hosted, which
 * passes no listening on. WIFI SCAN says so, and the radio is never taken off its network */
void air_radio_run(int on) { (void)on; }
void air_radio_stay(int ch, int much) { (void)ch; (void)much; }
const air_visit_t *air_radio_next(void) { return NULL; }
void air_radio_taken(void) {}
int  air_radio_away(void) { return 0; }
void air_radio_asking(int on) { (void)on; }
int  air_radio_back(int ok) { (void)ok; return 0; }
#endif
