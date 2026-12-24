/* the board's ESP-IDF and FreeRTOS, as much of them as firmware/main/tube.c and tube_page.c call, for the 7"'s radar in the
 * site's page (the twin of RADAR_DISPLAY 15: web/BUILD.BAT, pages.yml). the headers beside this one have the ESP-IDF's names
 * and only bring this in.
 *
 * the page has one thread: no task is made (tube.c does their work itself where RADAR_WEB says), a lock is always free, a
 * delay moves the clock on (web/tube_web.c), memory is the heap's, and the DMA that copies a strip into a frame copies it at
 * once. ESP_PLATFORM stays undefined: core/gfx.h puts nothing in the board's RAM or PSRAM then */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* --- FreeRTOS: freertos/FreeRTOS.h, task.h, semphr.h, idf_additions.h --- */
typedef int BaseType_t;
typedef unsigned UBaseType_t;
typedef uint32_t TickType_t;
typedef struct web_task *TaskHandle_t;
typedef struct web_lock *SemaphoreHandle_t;
typedef void (*TaskFunction_t)(void *);
typedef int portMUX_TYPE;
#define pdPASS 1
#define pdFAIL 0
#define pdTRUE 1
#define pdFALSE 0
#define portMAX_DELAY 0xFFFFFFFFu
#define tskNO_AFFINITY 0x7FFFFFFF
#define portMUX_INITIALIZER_UNLOCKED 0
#define pdMS_TO_TICKS(ms) ((TickType_t)(ms))          // a tick a millisecond, as the board has it (sdkconfig.defaults)
#define portENTER_CRITICAL(mux) ((void)(mux))
#define portEXIT_CRITICAL(mux) ((void)(mux))

void vTaskDelay(TickType_t ticks);                     // the clock goes on by them (tube_web.c)
/* made as if: pdPASS, and nothing runs. tube.c does a task's work itself in the page (RADAR_WEB) */
BaseType_t xTaskCreatePinnedToCore(TaskFunction_t fn, const char *name, uint32_t stack, void *arg, UBaseType_t prio,
                                   TaskHandle_t *made, BaseType_t core);
BaseType_t xTaskCreatePinnedToCoreWithCaps(TaskFunction_t fn, const char *name, uint32_t stack, void *arg, UBaseType_t prio,
                                           TaskHandle_t *made, BaseType_t core, uint32_t caps);
SemaphoreHandle_t xSemaphoreCreateBinary(void);        // never NULL
SemaphoreHandle_t xSemaphoreCreateMutex(void);
#define xSemaphoreGive(s) ((void)(s), pdTRUE)
#define xSemaphoreTake(s, ticks) ((void)(s), (void)(ticks), pdTRUE)   // nobody else is there to hold it

/* --- esp_attr.h, esp_heap_caps.h, esp_timer.h, esp_cpu.h, esp_task_wdt.h, esp_log.h --- */
typedef int esp_err_t;
#define ESP_OK 0
#define ESP_FAIL (-1)
#define IRAM_ATTR
#define DRAM_ATTR
#define EXT_RAM_BSS_ATTR
#define MALLOC_CAP_8BIT (1u << 2)
#define MALLOC_CAP_DMA (1u << 3)
#define MALLOC_CAP_SPIRAM (1u << 10)
#define MALLOC_CAP_INTERNAL (1u << 11)
#define heap_caps_malloc(n, caps) malloc(n)
#define heap_caps_calloc(k, n, caps) calloc(k, n)
#define heap_caps_free(p) free(p)
#define heap_caps_get_free_size(caps) ((size_t)64 << 20)            // the page's heap grows as it is asked: room for all of it
#define heap_caps_get_largest_free_block(caps) ((size_t)64 << 20)
#define esp_ptr_internal(p) ((void)(p), 1)
int64_t esp_timer_get_time(void);                      // microseconds, the clock of tube_web.c
#define esp_cpu_get_cycle_count() ((uint32_t)esp_timer_get_time() * 240u)
#define esp_task_wdt_reset() ((void)0)
void web_log(const char *tag, const char *fmt, ...);   // a line in the page's console
void web_log_off(const char *tag, const char *fmt, ...);
#define ESP_LOGE(tag, ...) web_log(tag, __VA_ARGS__)
#define ESP_LOGW(tag, ...) web_log(tag, __VA_ARGS__)
#define ESP_LOGI(tag, ...) web_log_off(tag, __VA_ARGS__) // the board's 10 s log stays the board's

/* --- esp_private/gdma.h, hal/dma_types.h: the copies of a strip into a frame (tube.c strip_send), done as they start --- */
typedef struct web_dma *gdma_channel_handle_t;
typedef enum { GDMA_CHANNEL_DIRECTION_TX, GDMA_CHANNEL_DIRECTION_RX } gdma_channel_direction_t;
typedef struct {
    gdma_channel_handle_t sibling_chan;
    gdma_channel_direction_t direction;
    struct {
        uint32_t reserve_sibling : 1;
    } flags;
} gdma_channel_alloc_config_t;
typedef struct {
    int periph;
    int instance_id;
} gdma_trigger_t;
#define GDMA_TRIG_PERIPH_M2M 0
#define GDMA_MAKE_TRIGGER(peri, id) ((gdma_trigger_t){ .periph = (peri), .instance_id = (id) })
typedef struct {
    bool owner_check;
    bool auto_update_desc;
} gdma_strategy_config_t;
typedef struct {
    size_t max_data_burst_size;
    bool access_ext_mem;
} gdma_transfer_config_t;
esp_err_t gdma_new_ahb_channel(const gdma_channel_alloc_config_t *config, gdma_channel_handle_t *made);
esp_err_t gdma_get_free_m2m_trig_id_mask(gdma_channel_handle_t chan, uint32_t *mask);
esp_err_t gdma_connect(gdma_channel_handle_t chan, gdma_trigger_t trig);
esp_err_t gdma_apply_strategy(gdma_channel_handle_t chan, const gdma_strategy_config_t *config);
esp_err_t gdma_config_transfer(gdma_channel_handle_t chan, const gdma_transfer_config_t *config);
esp_err_t gdma_start(gdma_channel_handle_t chan, intptr_t desc);   // RX first, then TX: the TX one copies along both lists

typedef struct dma_descriptor_s dma_descriptor_t;
struct dma_descriptor_s {
    struct {
        uint32_t size : 12;
        uint32_t length : 12;
        uint32_t reversed24_27 : 4;
        uint32_t err_eof : 1;
        uint32_t reserved29 : 1;
        uint32_t suc_eof : 1;
        uint32_t owner : 1;
    } dw0;
    void *buffer;
    dma_descriptor_t *next;
};
#define DMA_DESCRIPTOR_BUFFER_OWNER_CPU 0
#define DMA_DESCRIPTOR_BUFFER_OWNER_DMA 1

/* --- esp_partition.h: only named, by firmware/main/tiles.h --- */
typedef struct esp_partition_t esp_partition_t;
