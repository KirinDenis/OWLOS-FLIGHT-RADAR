/* keys: see keys.h. new here: Flight Radar takes its networks from its site over the cable */
#include "keys.h"
#include <stdio.h>
#include <string.h>
#include "driver/uart.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "net.h"
#include "nvs.h"

static const char *TAG = "keys";

void keys_load(char *ssid, int ssid_cap, char *pass, int pass_cap)
{
    ssid[0] = pass[0] = 0;
    nvs_handle_t h;
    if (nvs_open("wifi", NVS_READONLY, &h) != ESP_OK) {
        return;
    }
    size_t n = (size_t)ssid_cap;
    if (nvs_get_str(h, "ssid", ssid, &n) != ESP_OK) {
        ssid[0] = 0;
    }
    n = (size_t)pass_cap;
    if (nvs_get_str(h, "pass", pass, &n) != ESP_OK) {
        pass[0] = 0;
    }
    nvs_close(h);
}

static void keep(const char *ssid, const char *pass)
{
    nvs_handle_t h;
    if (nvs_open("wifi", NVS_READWRITE, &h) != ESP_OK) {
        return;
    }
    if (ssid[0]) {
        nvs_set_str(h, "ssid", ssid);
        nvs_set_str(h, "pass", pass);
    } else {
        nvs_erase_all(h);
    }
    nvs_commit(h);
    nvs_close(h);
}

/* a line from the serial monitor, its letters echoed (or stars), ended by Enter. 0: nothing typed */
static int read_line(char *out, int cap, int secret)
{
    int n = 0;
    static int last_cr;
    for (;;) {
        uint8_t ch;
        if (uart_read_bytes(UART_NUM_0, &ch, 1, portMAX_DELAY) != 1) {
            continue;
        }
        if (ch == '\n' && last_cr) {             /* CR and LF from one Enter: one line */
            last_cr = 0;
            continue;
        }
        last_cr = ch == '\r';
        if (ch == '\r' || ch == '\n') {
            printf("\n");
            out[n] = 0;
            return n;
        }
        if ((ch == 8 || ch == 127) && n > 0) {   /* backspace */
            n--;
            printf("\b \b");
        } else if (ch >= 32 && ch < 127 && n < cap - 1) {
            out[n++] = (char)ch;
            printf("%c", secret ? '*' : ch);
        }
        fflush(stdout);
    }
}

static void keys_task(void *arg)
{
    (void)arg;
    char line[80], ssid[33], pass[65];
    printf("\ntype wifi and Enter to set the network, forget to forget it\n");
    for (;;) {
        read_line(line, sizeof line, 0);
        if (!strcmp(line, "wifi")) {
            printf("the network's name: ");
            fflush(stdout);
            if (!read_line(ssid, sizeof ssid, 0)) {
                printf("no name, nothing changed\n");
                continue;
            }
            printf("its password, nothing for an open network: ");
            fflush(stdout);
            read_line(pass, sizeof pass, 1);
            keep(ssid, pass);
            ESP_LOGI(TAG, "network \"%s\" kept, %s", ssid, pass[0] ? "with a password" : "open");
            net_join(ssid, pass);
            memset(pass, 0, sizeof pass);
        } else if (!strcmp(line, "forget")) {
            keep("", "");
            net_join("", "");
            ESP_LOGI(TAG, "the network is forgotten");
        } else if (line[0]) {
            printf("wifi or forget\n");
        }
    }
}

void keys_start(void)
{
    /* the console's own UART: the log goes out on it as before, and now it is read too */
    ESP_ERROR_CHECK(uart_driver_install(UART_NUM_0, 256, 0, 0, NULL, 0));
    xTaskCreate(keys_task, "keys", 3072, NULL, 2, NULL);
}
