/* net: see net.h. cut from OWLOS Flight Radar's firmware/main/net.c (MIT): on_event, retry and get_raw are its,
 * made smaller */
#include "net.h"
#include <stdio.h>
#include <string.h>
#include "esp_crt_bundle.h"
#include "esp_event.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "screen.h"

static const char *TAG = "net";

static volatile int s_up, s_why;          /* joined; and if not, the last reason it gave, NET_* */
static int          s_have_ssid;
static char         s_name[33];
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;   /* the name: written on one task, read on another */
static esp_timer_handle_t s_retry;

/* the driver joins this one from now on */
static void apply(const char *ssid, const char *pass)
{
    static wifi_config_t wc;                  /* off the stack: the event task comes here too */
    memset(&wc, 0, sizeof wc);
    /* the driver's fields need no ending zero when full: a 32 letter name fills all 32 */
    memcpy(wc.sta.ssid, ssid, strnlen(ssid, sizeof wc.sta.ssid));
    memcpy(wc.sta.password, pass, strnlen(pass, sizeof wc.sta.password));
    /* WPA2 and up: with less, any access point of that name with any security is taken, one set up beside the
     * router too. no password: an open network */
    wc.sta.threshold.authmode = pass[0] ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
    /* a network served by several access points: look on every channel and join the strongest. ESP-IDF's default
     * takes the first it hears, the lowest channel, which in the radar's first report was one far off (-85 dBm) with
     * another 3 m away (-47 dBm) */
    wc.sta.scan_method = WIFI_ALL_CHANNEL_SCAN;
    wc.sta.sort_method = WIFI_CONNECT_AP_BY_SIGNAL;
    s_have_ssid = ssid[0] != 0;
    esp_wifi_set_config(WIFI_IF_STA, &wc);
    s_why = NET_JOINING;
    taskENTER_CRITICAL(&s_mux);
    snprintf(s_name, sizeof s_name, "%s", ssid);
    taskEXIT_CRITICAL(&s_mux);
}

/* the next try after the WiFi was lost, 2 s on: the router gets a breath. on a timer of its own, not a wait in
 * on_event: that would hold the event task, and the address and everything else behind it */
static void retry(void *arg)
{
    (void)arg;
    if (s_have_ssid && !s_up) {
        esp_wifi_connect();
    }
}

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        if (s_have_ssid) {
            esp_wifi_connect();
        }
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        s_up = 0;
        const wifi_event_sta_disconnected_t *d = data;
        const int reason = d ? d->reason : -1;
        /* the password is wrong, or there is nobody of that name: the screen says which */
        s_why = reason == WIFI_REASON_AUTH_FAIL || reason == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT ||
                reason == WIFI_REASON_HANDSHAKE_TIMEOUT ? NET_WRONG_PASSWORD :
                reason == WIFI_REASON_ASSOC_LEAVE ? NET_JOINING : NET_NOT_FOUND;
        ESP_LOGW(TAG, "WiFi lost (reason %d), trying again in 2 s", reason);
        if (s_retry) {
            esp_timer_stop(s_retry);              /* one pending at most */
            esp_timer_start_once(s_retry, 2000000);
        }
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        const ip_event_got_ip_t *e = data;
        s_up = 1;
        s_why = NET_UP;
        ESP_LOGI(TAG, "WiFi up, " IPSTR, IP2STR(&e->ip_info.ip));
    }
}

void net_start(const char *ssid, const char *pass)
{
    const esp_timer_create_args_t a = { .callback = retry, .name = "wifi_retry" };
    ESP_ERROR_CHECK(esp_timer_create(&a, &s_retry));
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL));
    /* this firmware's NVS keeps the network (keys.c), not the driver's own copy of it */
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    apply(ssid, pass);
    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_LOGI(TAG, "WiFi started%s", s_have_ssid ? "" : ", no network set");
}

void net_join(const char *ssid, const char *pass)
{
    esp_timer_stop(s_retry);
    esp_wifi_disconnect();                        /* reason ASSOC_LEAVE: the board's own doing */
    apply(ssid, pass);
    if (s_have_ssid) {
        esp_wifi_connect();
    }
}

int net_state(void)
{
    if (!s_have_ssid) {
        return NET_NONE_SET;
    }
    return s_up ? NET_UP : s_why;
}

void net_name(char *buf, int cap)
{
    taskENTER_CRITICAL(&s_mux);
    snprintf(buf, (size_t)cap, "%s", s_name);
    taskEXIT_CRITICAL(&s_mux);
}

int net_rssi(void)
{
    wifi_ap_record_t ap;
    return s_up && esp_wifi_sta_get_ap_info(&ap) == ESP_OK ? ap.rssi : 0;
}

/* a connection for each question: one kept open would hold TLS's memory between questions, and a board with no PSRAM
 * has none to spare for it */
int net_get(const char *url, answer_t *a, int *status)
{
    static char buf[1024];                        /* one piece; the fetch task is the only caller */
    *status = 0;
    if (!s_up) {
        return -1;
    }
    esp_http_client_config_t c = {
        .url = url,
        .crt_bundle_attach = esp_crt_bundle_attach,   /* the common root certificates, in the firmware */
        .timeout_ms = 9000,
        .user_agent = NET_USER_AGENT,
        .buffer_size = 2048,
        .buffer_size_tx = 1024,
    };
    esp_http_client_handle_t h = esp_http_client_init(&c);
    if (!h) {
        return -1;
    }
    esp_http_client_set_header(h, "Accept", "application/json");
    int len = -1;
    if (esp_http_client_open(h, 0) == ESP_OK) {   /* the connection and the TLS handshake: the most memory */
        esp_http_client_fetch_headers(h);
        *status = esp_http_client_get_status_code(h);
        len = 0;
        int r = 0;
        while (*status == 200) {
            r = esp_http_client_read(h, buf, sizeof buf);
            if (r <= 0) {
                break;
            }
            answer_add(a, buf, r);
            len += r;
        }
        /* an answer that broke off in the middle is no answer: the reading only stopped, and part of it was taken
         * for all of it (a review of the radar, 2026-12-12). how long it is comes with it, its length or its chunks;
         * one with neither is taken as it came */
        if (*status == 200 && (r < 0 || ((esp_http_client_is_chunked_response(h) ||
                                          esp_http_client_get_content_length(h) >= 0) &&
                                         !esp_http_client_is_complete_data_received(h)))) {
            ESP_LOGW(TAG, "the answer broke off after %d bytes", len);
            *status = 0;
            len = -1;
        }
    }
    esp_http_client_close(h);
    esp_http_client_cleanup(h);
    return len;
}
