/* the settings on a board: the console on UART0 (a CH340 or CP210x on the board) and on the chip's own USB where
 * it has one, a line at a time into core/console.c, the settings in NVS, the WiFi joined with them */
#include <stdio.h>
#include "driver/uart.h"
#include "driver/uart_vfs.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "sdkconfig.h"
#include "soc/soc_caps.h"
#include "console.h"
#include "line.h"
#include "port.h"
#include "wifi.h"
#if SOC_USB_SERIAL_JTAG_SUPPORTED
#include "hal/usb_serial_jtag_ll.h"
#endif

static const char *TAG = "settings";
static SemaphoreHandle_t s_one;                        /* one line at a time, whichever port it came on */

/* the answers go out with plain printf. on chips with their own USB, the IDF's default also sends stdout there
 * (CONFIG_ESP_CONSOLE_SECONDARY_USB_SERIAL_JTAG), so a page on either port hears them */
void port_say(const char *line)
{
    printf("%s\n", line);
    fflush(stdout);
}

const char *port_build(void)
{
    return CONFIG_IDF_TARGET;                          /* "esp32", "esp32c3", "esp32s3" */
}

void port_mac(char out[13])
{
    uint8_t m[6] = { 0 };
    esp_read_mac(m, ESP_MAC_WIFI_STA);
    snprintf(out, 13, "%02x%02x%02x%02x%02x%02x", m[0], m[1], m[2], m[3], m[4], m[5]);
}

static void one_line(const char *line)
{
    xSemaphoreTake(s_one, portMAX_DELAY);              /* both ports' tasks may have a line at once */
    console_line(line);
    xSemaphoreGive(s_one);
}

#if CONFIG_ESP_CONSOLE_UART
static void uart_task(void *arg)
{
    (void)arg;
    static line_t l;                                   /* a buffer a port */
    for (;;) {
        uint8_t ch;
        if (uart_read_bytes(UART_NUM_0, &ch, 1, pdMS_TO_TICKS(1000)) == 1) {
            line_take(&l, ch, one_line);
        }
    }
}
#endif

#if SOC_USB_SERIAL_JTAG_SUPPORTED
/* the chip's own USB, read with the low-level functions and no driver: the driver would take the log's way out
 * too. the chip holds the host back while its 64 bytes are full, so looking every 10 ms loses nothing */
static void usb_task(void *arg)
{
    (void)arg;
    static line_t l;
    for (;;) {
        uint8_t buf[64];
        int n = usb_serial_jtag_ll_rxfifo_data_available() ? (int)usb_serial_jtag_ll_read_rxfifo(buf, sizeof buf) : 0;
        for (int i = 0; i < n; i++) {
            line_take(&l, buf[i], one_line);
        }
        if (n == 0) {
            vTaskDelay(pdMS_TO_TICKS(10));
        }
    }
}
#endif

void app_main(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());            /* the stock lines: these two erase the settings */
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
    s_one = xSemaphoreCreateMutex();
    wifi_init();
    console_init();                                    /* the settings from NVS, and the WiFi joined with them */

    const settings_t *s = console_settings();
    ESP_LOGI(TAG, "\"%s\", network \"%s\", %s", s->cfg.name, s->sec.ssid,
             s->sec.pass[0] ? "a password kept" : "no password");   /* the network's name, never its password */

#if CONFIG_ESP_CONSOLE_UART
    /* the receiving side only: the log keeps writing as it always did */
    if (uart_driver_install(UART_NUM_0, 2048, 0, 0, NULL, 0) == ESP_OK) {
        uart_vfs_dev_use_driver(UART_NUM_0);
        xTaskCreate(uart_task, "console", 4096, NULL, 3, NULL);
    } else {
        ESP_LOGE(TAG, "no UART driver: no settings from a page on UART0");
    }
#endif
#if SOC_USB_SERIAL_JTAG_SUPPORTED
    xTaskCreate(usb_task, "console usb", 4096, NULL, 3, NULL);
#endif
    /* READY is a promise that a SET will be taken: it comes last, when everything a SET needs is there. said
     * before the console's tasks, a SET sent the moment it came was lost */
    console_ready();
}
