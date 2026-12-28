#include "net.h"
#include "air_radio.h"
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "esp_crt_bundle.h"
#include "esp_event.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_idf_version.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "mbedtls/platform.h"

static const char *TAG = "net";
/* only where mbedTLS's memory is the chip's own: the boards that keep it in the PSRAM have no such hole, and need the chip's */
#define TLS_HOLD (DESK_SQUARE && !CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC)
#if TLS_HOLD
static void tls_memory(void);                         // the record's memory held through an answer, below
#endif
static volatile int s_up, s_why;
static char s_ip[16];
/* no answer from any server while joined (deaf_note, below): since when, and how many asked meanwhile */
static volatile uint32_t s_heard_at;
static volatile int      s_unheard;
static int s_started, s_have_ssid;

/* the networks it remembers and the one it tries now. the event task goes round them, the site
 * and the screen change them: both hold the lock, for the list and for the driver's settings */
static SemaphoreHandle_t s_lock;
static nets_t s_nets;
static int    s_at;
static char   s_name[33];
/* the name and the address are written on the event task and read by the screen's: copied under this, a name half
 * changed was never read (a review of 2026-12-12) */
static portMUX_TYPE s_str_mux = portMUX_INITIALIZER_UNLOCKED;
/* a network whose access point has only WEP or the first WPA: it is let in at that, for as long as the board runs.
 * the others are joined at WPA2 and up, so one of the same name and weaker security beside them is not taken */
static uint8_t s_weak[NETS_KEPT];

/* looking round for networks, for the screen's WiFi page. the driver will not look while it is
 * joining, and with a network set that is not there it joins every two seconds: the joining
 * waits while it looks */
static volatile int s_scan, s_scan_started;       // SCAN_*
static uint32_t     s_scan_asked, s_scan_try;
static ap_t         s_aps[UI_APS];
static int          s_naps;
static portMUX_TYPE s_scan_mux = portMUX_INITIALIZER_UNLOCKED;

static void scan_collect(int ok)
{
    /* off the stack: this runs on the event task, 2.5 KB, and the log line below wants most of
     * that. with these 650 bytes on it the log of a board that writes to two ports ran past the
     * stack's end into the event queue's lock, and the next event hung the core for good (a
     * viewer's 5", 2026-11-05: its core dump has the lock 12 bytes under the stack) */
    static ap_t got[UI_APS];
    static wifi_ap_record_t r;
    int ng = 0;
    uint16_t n = 0;
    if (ok) esp_wifi_scan_get_ap_num(&n);
    while (n-- && esp_wifi_scan_get_ap_record(&r) == ESP_OK) {   // one at a time: no list of them all in the heap
        const char *name = (const char *)r.ssid;
        if (!name[0]) continue;                                   // a hidden one
        int k = 0;
        while (k < ng && strcmp(got[k].ssid, name)) k++;
        if (k == ng) {
            if (ng < UI_APS) ng++;
            else if (r.rssi <= got[k = ng - 1].rssi) continue;    // full: only a stronger one in place of the weakest
            snprintf(got[k].ssid, sizeof got[k].ssid, "%s", name);
            got[k].rssi = r.rssi;
            got[k].open = r.authmode == WIFI_AUTH_OPEN;
        } else if (r.rssi > got[k].rssi) {
            got[k].rssi = r.rssi;                                 // the same name twice: the nearer one
        }
        while (k > 0 && got[k - 1].rssi < got[k].rssi) {         // strongest first
            ap_t t = got[k]; got[k] = got[k - 1]; got[k - 1] = t;
            k--;
        }
    }
    esp_wifi_clear_ap_list();
    taskENTER_CRITICAL(&s_scan_mux);
    if (ok) {
        memcpy(s_aps, got, sizeof got);
        s_naps = ng;
    }
    s_scan = ok ? SCAN_DONE : SCAN_FAILED;
    s_scan_started = 0;
    taskEXIT_CRITICAL(&s_scan_mux);
    ESP_LOGI(TAG, "looked round: %d networks%s", ng, ok ? "" : ", the scan failed");
}

// the driver joins this one from now on. false: it is in the middle of something, nothing changed
static int apply(int at)
{
    static wifi_config_t wc;                          // off the stack: the event task comes here too, see scan_collect
    const net_kept_t *n = &s_nets.n[at];
    memset(&wc, 0, sizeof wc);
    // the driver's fields need no ending zero when full: a 32 letter name fills all 32
    memcpy(wc.sta.ssid, n->ssid, strnlen(n->ssid, sizeof wc.sta.ssid));
    memcpy(wc.sta.password, n->pass, strnlen(n->pass, sizeof wc.sta.password));
    /* WPA2 and up: WEP took any access point of that name with any security, one set up beside the router too (a
     * review of 2026-12-12). a router that has only WEP or WPA answers 211, and retry lets it in at that */
    wc.sta.threshold.authmode = !n->pass[0] ? WIFI_AUTH_OPEN : s_weak[at] ? WIFI_AUTH_WEP : WIFI_AUTH_WPA2_PSK;
    /* a network served by several access points (chipguyhere, every board): look on every channel and
     * join the strongest. ESP-IDF's default takes the first it hears, the lowest channel, which here was
     * one far off (-85 dBm) with another 3 m away (-47 dBm) */
    wc.sta.scan_method = WIFI_ALL_CHANNEL_SCAN;
    wc.sta.sort_method = WIFI_CONNECT_AP_BY_SIGNAL;
    s_have_ssid = n->ssid[0] != 0;
    if (esp_wifi_set_config(WIFI_IF_STA, &wc) != ESP_OK) return 0;
    s_why = WHY_NONE;                                 // a new network: nothing known about it yet
    s_at = at;
    taskENTER_CRITICAL(&s_str_mux);
    memcpy(s_name, n->ssid, sizeof s_name);
    taskEXIT_CRITICAL(&s_str_mux);
    return 1;
}

/* this one did not answer: on to the next, round and round, and the one in reach comes up. with
 * one network nothing changes. under s_lock */
static void next_network(void)
{
    if (s_nets.count > 1 && apply((s_at + 1) % s_nets.count)) ESP_LOGI(TAG, "on to network \"%s\"", s_name);
}

/* the next try after a lost WiFi, 2 s on: the router gets a breath. on a timer of its own, not a vTaskDelay in
 * on_event: that held the event task, and DHCP, GOT_IP and the scans waited behind it, with a network out of
 * reach most of the time (the 2026-11-27 review) */
static esp_timer_handle_t s_retry;
static volatile int       s_retry_reason;

/* a join. the driver may refuse it at once (an error of its own): then no DISCONNECTED comes, and nothing would ask
 * again till a scan or a new setting. so the timer asks again in 2 s, as after a lost WiFi */
static void join(void)
{
    const esp_err_t e = esp_wifi_connect();
    if (e != ESP_OK) {
        ESP_LOGW(TAG, "the WiFi driver would not join: %s, again in 2 s", esp_err_to_name(e));
        if (s_retry) {
            esp_timer_stop(s_retry);
            esp_timer_start_once(s_retry, 2000000);
        }
    }
}

/* on the esp_timer task, every timer of the system behind it: the lock is not waited for. it is net_reconnect's
 * while that changes the network, and it connects by itself after. waiting held the timer task; and the connect
 * made outside the lock could land between its disconnect and its new settings, which the driver then refused,
 * the old network kept (the review of 2026-12-02) */
static void retry(void *arg)
{
    (void)arg;
#if DESK_SQUARE
    if (air_radio_away()) {                            // WIFI SCAN listens on another channel just now: after that
        esp_timer_start_once(s_retry, 200000);
        return;
    }
#endif
    if (xSemaphoreTake(s_lock, 0) != pdTRUE) return;
    if (s_have_ssid && s_scan != SCAN_RUNNING && !s_up) {
        const int weak = s_retry_reason == WIFI_REASON_NO_AP_FOUND_IN_AUTHMODE_THRESHOLD ||
                         s_retry_reason == WIFI_REASON_NO_AP_FOUND_W_COMPATIBLE_SECURITY;
        if (weak && s_nets.n[s_at].pass[0] && !s_weak[s_at]) {   // the router is there, with an older security
            s_weak[s_at] = 1;
            ESP_LOGW(TAG, "network %d of %d has only WEP or the first WPA: joined at that", s_at + 1, s_nets.count);
            apply(s_at);
        } else if (s_retry_reason != WIFI_REASON_ASSOC_LEAVE) {
            next_network();                            // ASSOC_LEAVE is the board's own doing
        }
        join();
    }
    xSemaphoreGive(s_lock);
}

#if CONFIG_IDF_TARGET_ESP32P4 && CONFIG_ESP_HOSTED_HOST_TRANSPORT_BUS_SDIO && CONFIG_ESP_HOSTED_HOST_SDIO_RX_STREAMING_MODE
/* the P4 boards' WiFi is a C6 over SDIO, ESP-Hosted 3.x on our side. a C6 with an older firmware tells no version at
 * the start (coprocessor=0.0.0: lenswerks' three Tab5s out of the box, issue #23) and does not say how it sends
 * either. the host then takes one frame, 1536 bytes, for the most a read brings, and holds to it. that C6 sends
 * several frames at once: its first read of 2560 bytes was thrown away, and from then on it answered nothing, the
 * WiFi up and no DNS, no data. so a C6 that tells no version gets room for what ESP-Hosted's own C6 firmware keeps in
 * flight, 14 frames: two buffers of 21 KB of the internal RAM. a C6 that tells its version is left as it is.
 * not run here: no such Tab5. the two are ESP-Hosted's own, not in its public headers */
extern uint32_t eh_host_mcu_transport_get_fw_version(void);
extern void eh_host_bus_sdio_set_rx_staging_target(uint32_t target_size);
#define OLD_C6_READ (14u * 1536u)

static void old_c6_room(void)
{
    if (eh_host_mcu_transport_get_fw_version() != 0) return;
    eh_host_bus_sdio_set_rx_staging_target(OLD_C6_READ);
    ESP_LOGW(TAG, "the C6 tells no version, an older firmware: reads of up to %u bytes taken from it", OLD_C6_READ);
}
#endif

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        if (s_have_ssid) join();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        s_up = 0;
        taskENTER_CRITICAL(&s_str_mux);
        s_ip[0] = 0;
        taskEXIT_CRITICAL(&s_str_mux);
        const wifi_event_sta_disconnected_t *d = data;
        int reason = d ? d->reason : -1;
        // the password is wrong, or there is nobody of that name. the screen says which
        s_why = reason == WIFI_REASON_AUTH_FAIL || reason == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT ||
                reason == WIFI_REASON_HANDSHAKE_TIMEOUT ? WHY_PASSWORD : WHY_NOT_FOUND;
        ESP_LOGW(TAG, "WiFi lost (reason %d), trying again", reason);
        if (!s_retry) {
            const esp_timer_create_args_t a = { .callback = retry, .name = "wifi_retry" };
            if (esp_timer_create(&a, &s_retry) != ESP_OK) s_retry = NULL;
        }
        s_retry_reason = reason;
        if (s_retry) {
            esp_timer_stop(s_retry);                   // one pending at most: the newest reason
            esp_timer_start_once(s_retry, 2000000);
        } else if (s_have_ssid && s_scan != SCAN_RUNNING) {
            join();                                    // no timer: at once, as a last resort
        }
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_SCAN_DONE) {
        const wifi_event_sta_scan_done_t *e = data;
#if DESK_SQUARE
        if (air_radio_back(e && e->status == 0)) return;   // WIFI SCAN's, not the WiFi page's
#endif
        scan_collect(e && e->status == 0);
        if (s_have_ssid && !s_up) join();              // back to joining
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        const ip_event_got_ip_t *e = data;
        char ip[sizeof s_ip];
        snprintf(ip, sizeof ip, IPSTR, IP2STR(&e->ip_info.ip));
        taskENTER_CRITICAL(&s_str_mux);
        memcpy(s_ip, ip, sizeof s_ip);
        taskEXIT_CRITICAL(&s_str_mux);
        s_up = 1;
        s_why = WHY_NONE;
        s_heard_at = (uint32_t)(esp_timer_get_time() / 1000) | 1u;   // a join starts the count afresh (deaf_note)
        s_unheard = 0;
        ESP_LOGI(TAG, "WiFi up, %s, network \"%s\"", s_ip, s_name);
    }
}

void net_scan_request(uint32_t now)
{
    taskENTER_CRITICAL(&s_scan_mux);
    s_scan = SCAN_RUNNING;                            // what it found before stays till the new list
    s_scan_started = 0;
    s_scan_asked = now;
    s_scan_try = now - 1000u;
    taskEXIT_CRITICAL(&s_scan_mux);
}

void net_scan_poll(uint32_t now)
{
    if (s_scan != SCAN_RUNNING) return;
    if (s_scan_started) {
        if (now - s_scan_asked > 20000u) {            // its answer never came
            s_scan = SCAN_FAILED;
            s_scan_started = 0;
            if (s_have_ssid && !s_up) join();
        }
        return;
    }
    if (now - s_scan_try < 300u) return;
    s_scan_try = now;
#if DESK_SQUARE
    if (air_radio_away()) return;                     // WIFI SCAN's last visit is not over: one scan at a time
#endif
    if (!s_up) esp_wifi_disconnect();                 // a join in the way: stop it, it comes back after
    wifi_scan_config_t sc = { .show_hidden = false };
    esp_err_t e = esp_wifi_scan_start(&sc, false);
    if (e == ESP_OK) s_scan_started = 1;
    else if (now - s_scan_asked > 8000u) {
        s_scan = SCAN_FAILED;
        ESP_LOGW(TAG, "could not look round: %s", esp_err_to_name(e));
        if (s_have_ssid && !s_up) join();
    }
}

int net_scanning(void) { return s_scan == SCAN_RUNNING; }

int net_scan_get(ap_t *out, int *n)
{
    taskENTER_CRITICAL(&s_scan_mux);
    memcpy(out, s_aps, sizeof s_aps);
    *n = s_naps;
    int st = s_scan;
    taskEXIT_CRITICAL(&s_scan_mux);
    return st;
}

int net_why(void) { return s_have_ssid && !s_up ? s_why : WHY_NONE; }

void net_start(const nets_t *l)
{
    if (s_started) return;
    s_started = 1;
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(6, 0, 0) && !defined(CONFIG_MBEDTLS_CERTIFICATE_BUNDLE_CROSS_SIGNED_VERIFY)
    /* an sdkconfig left from an older configure never reads the new default, and ADSB.FI
     * then fails with "No matching trusted root certificate found" */
    ESP_LOGW(TAG, "delete sdkconfig and build again: a cross-signed certificate cannot be checked");
#endif
    s_lock = xSemaphoreCreateMutex();
    s_nets = *l;
    memset(s_weak, 0, sizeof s_weak);
#if TLS_HOLD
    tls_memory();
#endif
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));    // our NVS keeps the settings, not the driver's
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    apply(0);
    ESP_ERROR_CHECK(esp_wifi_start());
#if CONFIG_IDF_TARGET_ESP32P4 && CONFIG_ESP_HOSTED_HOST_TRANSPORT_BUS_SDIO && CONFIG_ESP_HOSTED_HOST_SDIO_RX_STREAMING_MODE
    old_c6_room();                                     // the C6 has said who it is by now: the WiFi could not start without it
#endif
#if RADAR_OVERLAY || RADAR_DISPLAY == DISPLAY_TAB5_1280x720
    /* the Waveshare 7/7B (chipguyhere): no modem sleep. their antenna sits behind a 7" panel and its
     * backlight, the signal is weak (-77 to -85 dBm seen), and a radio that sleeps between beacons there
     * missed DNS answers and lost the network. the boards run from a wall supply.
     * the Tab5 too since 0.18 (issue #23): one joined, had its address and never had a DNS answer, every
     * lookup given up after 7 s. its radio is the C6 over ESP-Hosted, which may refuse the call: said in the log */
    const esp_err_t ps = esp_wifi_set_ps(WIFI_PS_NONE);
    if (ps != ESP_OK) ESP_LOGW(TAG, "the radio's sleep stays on: %s", esp_err_to_name(ps));
    else ESP_LOGI(TAG, "the radio does not sleep");
#endif
    ESP_LOGI(TAG, "WiFi started, network \"%s\", %d kept", s_name, s_nets.count);
}

void net_reconnect(const nets_t *l)
{
    if (!s_started) { net_start(l); return; }
    xSemaphoreTake(s_lock, portMAX_DELAY);
    if (s_retry) esp_timer_stop(s_retry);              // a try for the old network pending: this one replaces it
    esp_wifi_disconnect();
    s_nets = *l;
    memset(s_weak, 0, sizeof s_weak);                  // another list: each network is asked for WPA2 again
    if (!apply(0)) ESP_LOGW(TAG, "the WiFi driver did not take the new settings");
    xSemaphoreGive(s_lock);
    if (s_have_ssid) join();
    ESP_LOGI(TAG, "WiFi settings changed, network \"%s\", %d kept", s_name, s_nets.count);
}

int net_up(void) { return s_up; }

void net_ssid(char *buf, int cap)
{
    char name[sizeof s_name];
    taskENTER_CRITICAL(&s_str_mux);
    memcpy(name, s_name, sizeof name);
    taskEXIT_CRITICAL(&s_str_mux);
    name[sizeof name - 1] = 0;
    snprintf(buf, (size_t)cap, "%s", name);
}

void net_ip(char *buf, int cap)
{
    char ip[sizeof s_ip];
    taskENTER_CRITICAL(&s_str_mux);
    memcpy(ip, s_ip, sizeof ip);
    taskEXIT_CRITICAL(&s_str_mux);
    ip[sizeof ip - 1] = 0;
    snprintf(buf, (size_t)cap, "%s", ip);
}

void net_time_start(void)
{
    static int started;
    if (started) return;
    started = 1;
    esp_sntp_config_t c = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
    esp_netif_sntp_init(&c);
    ESP_LOGI(TAG, "asking for the time");
}

uint32_t net_utc(void)
{
    time_t t = time(NULL);
    return t > 1700000000 ? (uint32_t)t : 0;          // not set yet, it counts from 1970
}

#if RADAR_OVERLAY
/* (chipguyhere, 2026-11-14) one connection kept open between requests: the planes are asked every 5 s,
 * and a TLS handshake each time (seen at 6.5 s on the JC8012) kept the first core and the PSRAM busy. only
 * esp_http_client_perform reuses a connection (the open/read calls never write a second request line), so
 * the body comes through its ON_DATA event. a request to another host closes it (esp_http_client_set_url);
 * a kept connection the server has closed meanwhile fails and is asked again on a new one. the fetch task
 * is the only caller */
typedef struct { net_sink_fn sink; void *ctx; int len; } net_body_t;
static net_body_t               s_body;
/* one kept a host, two at most, the one asked longest ago going for a third: the planes' server and the other one
 * the watch list asks (main.c watch_lookup, the other on purpose: both on one, adsb.lol said 429). with one kept,
 * every watch lookup moved it to the other host and back, two handshakes each 15 s (the 2026-11-27 review). TLS
 * takes its memory from the PSRAM on these boards */
#define KEEP_N 2
static struct { esp_http_client_handle_t h; char host[48]; uint32_t used; } s_keep[KEEP_N];
static uint32_t                 s_keep_tick;
static uint32_t                 s_reused, s_fresh;     // requests on a kept connection / connections made, for the log

static void host_of(const char *url, char *host, size_t cap)
{
    const char *p = strstr(url, "://");
    p = p ? p + 3 : url;
    size_t n = strcspn(p, "/:?");
    if (n >= cap) n = cap - 1;
    memcpy(host, p, n);
    host[n] = 0;
}

static esp_err_t on_http(esp_http_client_event_t *e)
{
    if (e->event_id == HTTP_EVENT_ON_CONNECTED) s_fresh++;
    if (e->event_id == HTTP_EVENT_ON_DATA && e->data_len > 0 && esp_http_client_get_status_code(e->client) == 200) {
        s_body.sink(s_body.ctx, (const char *)e->data, e->data_len);
        s_body.len += e->data_len;
    }
    return ESP_OK;
}

static void keep_none(void)
{
    for (int i = 0; i < KEEP_N; i++) {
        if (s_keep[i].h) {
            esp_http_client_cleanup(s_keep[i].h);
            s_keep[i].h = NULL;
        }
    }
}

#if RADAR_TUBE
void net_let_go(void) { keep_none(); }
#endif

void net_get_stats(uint32_t *reused, uint32_t *fresh) { *reused = s_reused; *fresh = s_fresh; s_reused = s_fresh = 0; }

static int get_raw(const char *url, const char *bearer, net_sink_fn sink, void *ctx, int *status)
{
    *status = 0;
    if (!s_up) {
        keep_none();
        return -1;
    }
    char host[48] = "";                                 // all 48 copied below, the end after the name too
    host_of(url, host, sizeof host);
    int k = -1, old = 0;
    for (int i = 0; i < KEEP_N; i++) {
        if (s_keep[i].h && !strcmp(s_keep[i].host, host)) { k = i; break; }
        if (!s_keep[i].h || (s_keep[old].h && s_keep[i].used < s_keep[old].used)) old = i;
    }
    if (k < 0) {                                       // a host not kept: a new one, in place of the one asked longest ago
        k = old;
        if (s_keep[k].h) { esp_http_client_cleanup(s_keep[k].h); s_keep[k].h = NULL; }
        esp_http_client_config_t c = {
            .url = url,
            .crt_bundle_attach = esp_crt_bundle_attach,
            .timeout_ms = 9000,
            .user_agent = NET_USER_AGENT,
            .buffer_size = 2048,
            .buffer_size_tx = 1024,
            .event_handler = on_http,
            .keep_alive_enable = true,
        };
        s_keep[k].h = esp_http_client_init(&c);
        if (!s_keep[k].h) return -1;
        memcpy(s_keep[k].host, host, sizeof host);
    } else if (esp_http_client_set_url(s_keep[k].h, url) != ESP_OK) {   // the same host: the connection stays
        esp_http_client_cleanup(s_keep[k].h);
        s_keep[k].h = NULL;
        return -1;
    }
    s_keep[k].used = ++s_keep_tick;
    esp_http_client_handle_t h = s_keep[k].h;
    esp_http_client_set_header(h, "Accept", "application/json");
    if (bearer && bearer[0]) {
        static char auth[640];
        snprintf(auth, sizeof auth, "Bearer %s", bearer);
        esp_http_client_set_header(h, "Authorization", auth);
        esp_http_client_set_header(h, "Accept-Version", "v1");
    } else {
        esp_http_client_delete_header(h, "Authorization");
        esp_http_client_delete_header(h, "Accept-Version");
    }
    s_body = (net_body_t){ sink, ctx, 0 };
    for (int attempt = 0; attempt < 2; attempt++) {
        const uint32_t fresh0 = s_fresh;
        if (esp_http_client_perform(h) == ESP_OK) {
            *status = esp_http_client_get_status_code(h);
            if (s_fresh == fresh0) s_reused++;
            /* an answer broken off is ESP_OK too, and its connection is kept as a good one. when it broke for want of
             * memory, TLS has no buffer left in it, and the next request on it crashed the 7" (LoadProhibited, 2026-12-21).
             * so a new connection next time, and no answer this time, as on the boards below */
            if ((esp_http_client_is_chunked_response(h) || esp_http_client_get_content_length(h) >= 0) &&
                !esp_http_client_is_complete_data_received(h)) {
                ESP_LOGW(TAG, "the answer broke off after %d bytes", s_body.len);
                esp_http_client_close(h);
                *status = 0;
                return -1;
            }
            return *status == 200 ? s_body.len : 0;
        }
        esp_http_client_close(h);                     // gone stale, or the request failed: a new connection
        if (s_body.len) break;                         // part of a body is in the sink already: not twice
    }
    return -1;
}
#else
#if TLS_HOLD
/* the memory TLS reads a record into, up to 16.7 KB in one piece, held from an answer's first big record to its end.
 * mbedTLS gives it back after every record and asks for it again: on the map, with 42 KB free, the WiFi's own buffers
 * had landed in the hole by then, and one ships' answer in four broke off in the middle (the 2.8", 2026-12-10). the
 * fetch task asks one server at a time, so one is enough. only that task is given it: the WiFi uses mbedTLS too */
#define REC_MIN   8192u                                /* the first one this big takes it */
#define REC_SMALL 1024u                                /* and once it is held the smaller ones are read into it too */
#define REC_BYTES 16752u
static uint8_t *s_rec;                                // NULL: none held
static uint8_t  s_rec_used;                           // in mbedTLS's hands now
static TaskHandle_t s_rec_task;                       // who reads an answer now, NULL: nobody

static void *tls_calloc(size_t n, size_t size)
{
    const size_t want = n * size;
    if (s_rec_task && s_rec_task == xTaskGetCurrentTaskHandle() && want >= (s_rec ? REC_SMALL : REC_MIN) &&
        want <= REC_BYTES && !s_rec_used) {
        if (!s_rec) s_rec = heap_caps_malloc(REC_BYTES, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
        if (s_rec) {
            s_rec_used = 1;
            return memset(s_rec, 0, want);
        }
    }
    return heap_caps_calloc(n, size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);   // as IDF's own (esp_mem.c)
}

static void tls_free(void *p)
{
    if (p && p == s_rec) s_rec_used = 0;
    else heap_caps_free(p);
}

static void tls_memory(void) { mbedtls_platform_set_calloc_free(tls_calloc, tls_free); }

static void rec_hold(int on)
{
    s_rec_task = on ? xTaskGetCurrentTaskHandle() : NULL;
    if (on || s_rec_used) return;                     // still used after the connection's end: never, but not freed then
    heap_caps_free(s_rec);
    s_rec = NULL;
}
#endif

/* the other boards: a connection for each request, as before. one kept open would hold TLS's
 * memory between requests, and the boards without PSRAM have none to spare for it */
static int get_raw(const char *url, const char *bearer, net_sink_fn sink, void *ctx, int *status)
{
    static char buf[1024];                            // one piece; the fetch task is the only caller
    *status = 0;
    if (!s_up) return -1;
    esp_http_client_config_t c = {
        .url = url,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .timeout_ms = 9000,
        .user_agent = NET_USER_AGENT,
        .buffer_size = 2048,
        .buffer_size_tx = 1024,
    };
    esp_http_client_handle_t h = esp_http_client_init(&c);
    if (!h) return -1;
    esp_http_client_set_header(h, "Accept", "application/json");
    if (bearer && bearer[0]) {
        static char auth[640];
        snprintf(auth, sizeof auth, "Bearer %s", bearer);
        esp_http_client_set_header(h, "Authorization", auth);
        esp_http_client_set_header(h, "Accept-Version", "v1");
    }
    int len = -1;
#if TLS_HOLD
    rec_hold(1);
#endif
    if (esp_http_client_open(h, 0) == ESP_OK) {
        esp_http_client_fetch_headers(h);
        *status = esp_http_client_get_status_code(h);
        len = 0;
        int r = 0;
        while (*status == 200) {
            r = esp_http_client_read(h, buf, sizeof buf);
            if (r <= 0) break;
            sink(ctx, buf, r);
            len += r;
        }
        /* an answer that broke off in the middle is no answer, as on the boards above: the reading only stopped, and
         * part of the planes or of the weather was taken for all of it (a review of 2026-12-12). how long it is comes
         * with it, its length or its chunks; one with neither is taken as it came */
        if (*status == 200 && (r < 0 || ((esp_http_client_is_chunked_response(h) || esp_http_client_get_content_length(h) >= 0) &&
                                         !esp_http_client_is_complete_data_received(h)))) {
            ESP_LOGW(TAG, "the answer broke off after %d bytes", len);
            *status = 0;
            len = -1;
        }
    }
    esp_http_client_close(h);
    esp_http_client_cleanup(h);
#if TLS_HOLD
    rec_hold(0);
#endif
    return len;
}
#endif

/* --- each server: when it was last asked and how it answered, for the desktop's lines (ui.h nsrc_t). and the
 * bytes since power on: the answers' bodies that came, the questions as written (their lines and headers, near
 * enough; TLS's own bytes are not counted). written here on the fetch task, read by the screen's --- */
static nsrc_t   s_src[NSRCS];
static uint32_t s_bytes_in, s_bytes_out;

static uint32_t ms_now(void) { return (uint32_t)(esp_timer_get_time() / 1000); }

static int src_of(const char *url)
{
    if (strstr(url, "adsb.lol/")) return NSRC_LOL;
    if (strstr(url, "adsb.fi/")) return NSRC_FI;
    if (strstr(url, "open-meteo.com/")) return NSRC_METEO;
    if (strstr(url, "openwaters.io/")) return NSRC_SEA;
    if (strstr(url, "/version.json")) return NSRC_SITE;
    return -1;
}

uint32_t net_note_ask(int src, int bytes)
{
    const uint32_t t = ms_now() ? ms_now() : 1u;
    if (src >= 0 && src < NSRCS) s_src[src].asked = t;
    s_bytes_out += (uint32_t)bytes;
    return t;
}

/* a network that lets the board in and then answers nothing: joined, an address, and every name asked of its DNS
 * fails (getaddrinfo 202), every connection times out. a Tab5 had 154 planes for 20 s and then this for good, its
 * WiFi through the C6 beside it (issue #23); the WiFi said it was up, so nothing joined again. now after
 * DEAF_MS with no answer from any server, three asked at least, the board leaves the network and the retry joins
 * it again in 2 s (on_event, reason 8: the same network), and asks the router for its address and DNS again. the next time no sooner
 * than twice the wait before, up to half an hour: a network whose way out is down is not left every two minutes.
 * an answer of any status is an answer. net_get and the tiles say each one here */
#define DEAF_MS     120000u
#define DEAF_MAX_MS (30u * 60u * 1000u)
static uint32_t s_deaf_wait = DEAF_MS;

static void deaf_note(int status)
{
    const uint32_t t = ms_now() | 1u;
    if (status > 0) {
        s_heard_at = t;
        s_unheard = 0;
        s_deaf_wait = DEAF_MS;
        return;
    }
    if (!s_up) return;                                 // not joined: the retry is at it already
    if (!s_heard_at) s_heard_at = t;
    s_unheard++;
    if (s_unheard < 3 || t - s_heard_at < s_deaf_wait || s_scan == SCAN_RUNNING) return;
#if DESK_SQUARE
    if (air_radio_away()) return;                      // WIFI SCAN on another channel just now: the next one
#endif
    ESP_LOGW(TAG, "no answer from any server for %u s, %d asked, the WiFi up: leaving the network and joining it "
                  "again", (unsigned)((t - s_heard_at) / 1000u), s_unheard);
    s_heard_at = t;
    s_unheard = 0;
    s_deaf_wait = s_deaf_wait * 2u < DEAF_MAX_MS ? s_deaf_wait * 2u : DEAF_MAX_MS;
    esp_wifi_disconnect();
}

void net_note_answer(int src, int status, int bytes, uint32_t asked)
{
    deaf_note(status);
    s_bytes_in += bytes > 0 ? (uint32_t)bytes : 0u;
    if (src < 0 || src >= NSRCS) return;
    const uint32_t t = ms_now() ? ms_now() : 1u, ms = t - asked;
    s_src[src].http = (int16_t)status;
    s_src[src].ms = (uint16_t)(ms > 65535u ? 65535u : ms);
    s_src[src].at = t;                                 // last: the screen sees the answer by this
}

void net_sources(nsrc_t *src, uint32_t *in, uint32_t *out)
{
    memcpy(src, s_src, sizeof s_src);
    *in = s_bytes_in;
    *out = s_bytes_out;
}

/* the signal of the network it is on: asked of the driver every 2 s at most, by the tasks that ask the servers
 * (net_get), never by the screen's. on the P4 boards the driver is ESP-Hosted and each question goes to the C6 over
 * SDIO: a C6 gone quiet held it 5 s, and the Tab5's screen stood still 5 s in every 7, its taps lost (issue #23) */
static volatile int8_t s_rssi;
static uint32_t s_rssi_at;

static void rssi_refresh(void)
{
    const uint32_t now = ms_now();
    if (s_rssi_at && now - s_rssi_at < 2000u) return;
    s_rssi_at = now ? now : 1u;
    wifi_ap_record_t ap;
    if (esp_wifi_sta_get_ap_info(&ap) == ESP_OK) s_rssi = ap.rssi;
}

int net_rssi(void)
{
    return s_up ? s_rssi : 0;                          // the screen's: the last one heard, no question to the driver
}

int net_bssid(uint8_t *out)
{
    wifi_ap_record_t ap;
    memset(out, 0, 6);
    if (!s_up || esp_wifi_sta_get_ap_info(&ap) != ESP_OK) return 0;
    memcpy(out, ap.bssid, 6);
    return 1;
}

int net_get(const char *url, const char *bearer, net_sink_fn sink, void *ctx, int *status)
{
    if (!s_up) return get_raw(url, bearer, sink, ctx, status);
    rssi_refresh();                                    // the desktop's bars: asked here, off the screen's task
    const int src = src_of(url);
    // GET, the path, Host, User-Agent, Accept, the key's two lines when there is one
    const int out = (int)strlen(url) + (int)strlen(NET_USER_AGENT) + 80 + (bearer && bearer[0] ? (int)strlen(bearer) + 48 : 0);
    const uint32_t asked = net_note_ask(src, out);
#if DESK_SQUARE
    air_radio_asking(1);                               // WIFI SCAN on the screen: its radio longer at home meanwhile
#endif
    const int r = get_raw(url, bearer, sink, ctx, status);
#if DESK_SQUARE
    air_radio_asking(0);
#endif
    net_note_answer(src, *status, r, asked);
    return r;
}

int net_post_json(const char *url, const char *body, int *status)
{
    *status = 0;
    if (!s_up) return -1;
    esp_http_client_config_t c = {
        .url = url,
        .method = HTTP_METHOD_POST,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .timeout_ms = 4000,                           // a server that is down holds the planes up this long, no more
        .user_agent = NET_USER_AGENT,
        .buffer_size = 512,
        .buffer_size_tx = 512,
    };
    esp_http_client_handle_t h = esp_http_client_init(&c);
    if (!h) return -1;
    esp_http_client_set_header(h, "Content-Type", "application/json");
    const int len = (int)strlen(body);
    int r = -1;
    net_note_ask(-1, (int)strlen(url) + (int)strlen(NET_USER_AGENT) + 100 + len);   // counted in OUT, no line of its own
    if (esp_http_client_open(h, len) == ESP_OK && esp_http_client_write(h, body, len) == len) {
        esp_http_client_fetch_headers(h);
        *status = esp_http_client_get_status_code(h);
        r = 0;
    }
    esp_http_client_close(h);
    esp_http_client_cleanup(h);
    return r;
}
