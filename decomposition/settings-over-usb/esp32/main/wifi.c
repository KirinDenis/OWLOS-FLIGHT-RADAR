#include "wifi.h"
#include <stdio.h>
#include <string.h>
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "console.h"
#include "line.h"
#include "port.h"

static const char *TAG = "wifi";
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
static const char *s_state = "off";                    /* what GET says, with s_ip; set from the WiFi's task */
static char s_ip[16];
static volatile int s_wanted;                          /* a network is set: join it and keep trying */
static int s_started;
static esp_timer_handle_t s_again;

static void set_state(const char *state, const char *ip)
{
    portENTER_CRITICAL(&s_mux);
    s_state = state;
    strlcpy(s_ip, ip, sizeof s_ip);
    portEXIT_CRITICAL(&s_mux);
}

const char *port_wifi_state(char *ip, size_t cap)
{
    portENTER_CRITICAL(&s_mux);
    const char *state = s_state;
    strlcpy(ip, s_ip, cap);
    portEXIT_CRITICAL(&s_mux);
    return state;
}

static void again(void *arg)
{
    (void)arg;
    if (s_wanted) {
        set_state("joining", "");
        esp_wifi_connect();
    }
}

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        if (s_wanted) {
            esp_wifi_connect();
        }
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        const wifi_event_sta_disconnected_t *d = data;
        /* 8, ASSOC_LEAVE: we left it ourselves, to join another or none. not news for the page */
        if (!s_wanted || d->reason == WIFI_REASON_ASSOC_LEAVE) {
            return;
        }
        char reason[8];
        snprintf(reason, sizeof reason, "%d", d->reason);
        set_state("down", "");
        console_wifi("DOWN", reason);                  /* the page tells the person why: 15 and 202 the password,
                                                          201 and 210 no such network on 2.4 GHz */
        esp_timer_stop(s_again);
        esp_timer_start_once(s_again, 5 * 1000 * 1000);   /* again in 5 s, for ever: a router may come back */
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        const ip_event_got_ip_t *e = data;
        char ip[16];
        snprintf(ip, sizeof ip, IPSTR, IP2STR(&e->ip_info.ip));
        set_state("up", ip);
        console_wifi("UP", ip);
    }
}

void wifi_init(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    /* the driver keeps no copy of the network in its own NVS: the password lives in one place, our "pass" key */
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL));
    const esp_timer_create_args_t t = { .callback = again, .name = "wifi again" };
    ESP_ERROR_CHECK(esp_timer_create(&t, &s_again));
}

void port_wifi(const char *ssid, const char *pass)
{
    s_wanted = 0;
    esp_timer_stop(s_again);                           /* not running is fine */
    if (s_started) {
        esp_wifi_disconnect();
    }
    if (!ssid[0]) {
        set_state("off", "");
        console_wifi("OFF", NULL);
        return;
    }
    wifi_config_t c;
    memset(&c, 0, sizeof c);
    memcpy(c.sta.ssid, ssid, strlen(ssid));            /* up to 32 bytes, settings.c saw to it; no zero needed at 32 */
    memcpy(c.sta.password, pass, strlen(pass));
    /* with a password, not below WPA2: an open network of the same name is not joined in its place */
    c.sta.threshold.authmode = pass[0] ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
    esp_err_t e = esp_wifi_set_config(WIFI_IF_STA, &c);
    line_wipe(&c, sizeof c);
    if (e != ESP_OK) {
        ESP_LOGE(TAG, "the driver did not take the network: %s", esp_err_to_name(e));
        set_state("down", "");
        console_wifi("DOWN", "0");
        return;
    }
    s_wanted = 1;
    set_state("joining", "");
    console_wifi("JOINING", NULL);
    if (!s_started) {
        s_started = 1;
        esp_wifi_start();                              /* its STA_START event joins */
    } else {
        esp_wifi_connect();
    }
}
