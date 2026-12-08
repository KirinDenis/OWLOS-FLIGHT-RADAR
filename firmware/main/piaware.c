#include "piaware.h"
#if RADAR_PIAWARE                                      // the other boards: nothing here
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/sockets.h"
#include "net.h"
#include "store.h"

static const char *TAG = "piaware";
static char s_url[64];

/* where a receiver serves its planes. PiAware's dump1090-fa: at 8080, and under /skyaware at 80. readsb's
 * tar1090 under /tar1090, the dump1090s before them under their own names */
static const struct { uint16_t port; const char *path; } PLACE[] = {
    { 8080, "/data/aircraft.json" },
    { 80,   "/skyaware/data/aircraft.json" },
    { 80,   "/tar1090/data/aircraft.json" },
    { 80,   "/dump1090-fa/data/aircraft.json" },
    { 80,   "/dump1090/data/aircraft.json" },
};
#define PLACES (int)(sizeof PLACE / sizeof PLACE[0])
static const uint16_t PORT[2] = { 8080, 80 };          // knocked on: bit 0 and bit 1 of a neighbour's open[]

/* sockets open at once: lwIP has 10 (CONFIG_LWIP_MAX_SOCKETS), and the fetch task, the only other one using
 * them on these boards, is the one looking. a neighbour that is there answers in a few ms, a WiFi one asleep
 * in a few hundred; an address nobody has never answers, and is given up at KNOCK_MS. 254 neighbours, two
 * ports each: 64 rounds, half a minute at most */
#define KNOCKS   8
#define KNOCK_MS 400

void piaware_start(void) { store_load_piaware(s_url, sizeof s_url); }

const char *piaware_url(void) { return s_url; }

void piaware_forget(void)
{
    ESP_LOGW(TAG, "%s stopped answering: the board looks for it again", s_url);
    s_url[0] = 0;                                      // the flash keeps it till another is found
}

// which of the two ports take a call on hosts first..last of the network: open[host], bit 0 8080, bit 1 80
static void knock(uint32_t net, uint32_t self, int first, int last, uint8_t *open)
{
    const int probes = (last - first + 1) * 2;
    int starved = 0;
    for (int i = 0; i < probes;) {
        int fd[KNOCKS], host[KNOCKS], bit[KNOCKS], n = 0, top = -1;
        while (n < KNOCKS && i < probes) {
            const int h = first + i / 2, b = i % 2;
            if ((uint32_t)h == self) { i++; continue; }
            const int s = socket(AF_INET, SOCK_STREAM, IPPROTO_IP);
            if (s < 0) break;                          // none free just now: a smaller round, this one in the next
            i++;
            fcntl(s, F_SETFL, O_NONBLOCK);
            struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(PORT[b]) };
            a.sin_addr.s_addr = htonl(net | (uint32_t)h);
            if (connect(s, (struct sockaddr *)&a, sizeof a) == 0) {
                open[h] |= (uint8_t)(1 << b);          // took it at once
                close(s);
                continue;
            }
            if (errno != EINPROGRESS) { close(s); continue; }
            fd[n] = s;
            host[n] = h;
            bit[n] = b;
            n++;
            if (s > top) top = s;
        }
        if (!n) {
            if (i >= probes) break;
            if (++starved > 20) {                      // two seconds with no socket at all: given up
                ESP_LOGW(TAG, "no socket free: the look stops at %d of %d", i, probes);
                return;
            }
            vTaskDelay(pdMS_TO_TICKS(100));
            continue;
        }
        starved = 0;
        const int64_t until = esp_timer_get_time() + KNOCK_MS * 1000;
        int left = n;
        while (left) {
            const int64_t wait = until - esp_timer_get_time();
            if (wait <= 0) break;
            fd_set w;
            FD_ZERO(&w);
            for (int k = 0; k < n; k++) {
                if (fd[k] >= 0) FD_SET(fd[k], &w);
            }
            struct timeval tv = { .tv_sec = 0, .tv_usec = (long)wait };
            if (select(top + 1, NULL, &w, NULL, &tv) <= 0) break;
            for (int k = 0; k < n; k++) {
                if (fd[k] < 0 || !FD_ISSET(fd[k], &w)) continue;
                int err = 0;
                socklen_t len = sizeof err;
                getsockopt(fd[k], SOL_SOCKET, SO_ERROR, &err, &len);
                if (!err) open[host[k]] |= (uint8_t)(1 << bit[k]);   // it took the call: something listens there
                close(fd[k]);                          // or it said no at once: a neighbour, not that
                fd[k] = -1;
                left--;
            }
        }
        for (int k = 0; k < n; k++) {
            if (fd[k] >= 0) close(fd[k]);              // no answer: nobody at that address
        }
    }
}

/* what is served there starts as a receiver's list does: { "now" : 1733600000.1, "messages" : 123,
 * "aircraft" : [ ... only its first bytes are read */
static int ask(const char *url)
{
    esp_http_client_config_t c = {
        .url = url,
        .timeout_ms = 2000,
        .user_agent = NET_USER_AGENT,
        .buffer_size = 1024,
        .buffer_size_tx = 512,
    };
    esp_http_client_handle_t h = esp_http_client_init(&c);
    if (!h) return 0;
    static char head[200];
    int n = 0;
    if (esp_http_client_open(h, 0) == ESP_OK) {
        esp_http_client_fetch_headers(h);
        if (esp_http_client_get_status_code(h) == 200) {
            while (n < (int)sizeof head - 1) {
                const int r = esp_http_client_read(h, head + n, (int)sizeof head - 1 - n);
                if (r <= 0) break;
                n += r;
            }
        }
    }
    head[n] = 0;
    esp_http_client_close(h);
    esp_http_client_cleanup(h);
    return strstr(head, "\"now\"") && strstr(head, "\"aircraft\"");
}

int piaware_find(void)
{
    uint32_t ip, mask;
    if (!net_ip4(&ip, &mask)) return 0;
    if (mask < 0xFFFFFF00u) mask = 0xFFFFFF00u;          // a network wider than 256: the board's own 254 neighbours
    const uint32_t net = ip & mask;
    const int last = (int)(~mask) - 1;                  // 0 is the network itself, the top one everybody
    static uint8_t open[256];
    memset(open, 0, sizeof open);
    const int64_t t0 = esp_timer_get_time();
    knock(net, ip & ~mask, 1, last, open);
    int doors = 0;
    for (int h = 1; h <= last; h++) doors += open[h] != 0;
    ESP_LOGI(TAG, "%d of %d neighbours take a call at 8080 or 80, %d ms", doors, last - 1,
             (int)((esp_timer_get_time() - t0) / 1000));
    for (int h = 1; h <= last; h++) {
        if (!open[h]) continue;
        const uint32_t a = net | (uint32_t)h;
        for (int p = 0; p < PLACES; p++) {
            if (!(open[h] & (PLACE[p].port == PORT[0] ? 1 : 2))) continue;
            char url[sizeof s_url];
            if (PLACE[p].port == 80) {
                snprintf(url, sizeof url, "http://%u.%u.%u.%u%s", (unsigned)(a >> 24), (unsigned)(a >> 16 & 255u),
                         (unsigned)(a >> 8 & 255u), (unsigned)(a & 255u), PLACE[p].path);
            } else {
                snprintf(url, sizeof url, "http://%u.%u.%u.%u:%u%s", (unsigned)(a >> 24), (unsigned)(a >> 16 & 255u),
                         (unsigned)(a >> 8 & 255u), (unsigned)(a & 255u), (unsigned)PLACE[p].port, PLACE[p].path);
            }
            if (ask(url)) {
                memcpy(s_url, url, sizeof s_url);
                store_save_piaware(s_url);
                ESP_LOGI(TAG, "found: %s, %d ms in all", s_url, (int)((esp_timer_get_time() - t0) / 1000));
                return 1;
            }
        }
    }
    ESP_LOGW(TAG, "none found: nothing on this network serves a receiver's aircraft.json");
    return 0;
}
#endif
