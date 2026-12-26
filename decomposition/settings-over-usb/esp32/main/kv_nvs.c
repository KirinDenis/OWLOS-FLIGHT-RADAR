/* kv.h on NVS: one namespace for this firmware. the rules kv.h states are NVS's own, so these are one call each */
#include "kv.h"
#include "nvs.h"

#define NS "settings"                                  /* a namespace a firmware: another firmware's are left alone */

int kv_get_blob(const char *key, void *p, size_t len)
{
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READONLY, &h) != ESP_OK) {
        return 0;                                      /* nothing kept yet: the namespace is made at the first save */
    }
    size_t got = len;
    esp_err_t e = nvs_get_blob(h, key, p, &got);       /* a smaller blob: read, and got says how much */
    nvs_close(h);
    return e == ESP_OK && got == len;
}

int kv_set_blob(const char *key, const void *p, size_t len)
{
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READWRITE, &h) != ESP_OK) {
        return 0;
    }
    esp_err_t e = nvs_set_blob(h, key, p, len);
    if (e == ESP_OK) {
        e = nvs_commit(h);
    }
    nvs_close(h);
    return e == ESP_OK;
}

int kv_get_str(const char *key, char *out, size_t cap)
{
    nvs_handle_t h;
    out[0] = 0;
    if (nvs_open(NS, NVS_READONLY, &h) != ESP_OK) {
        return 0;
    }
    size_t len = cap;
    esp_err_t e = nvs_get_str(h, key, out, &len);
    nvs_close(h);
    if (e != ESP_OK) {
        out[0] = 0;
    }
    return e == ESP_OK;
}

int kv_set_str(const char *key, const char *s)
{
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READWRITE, &h) != ESP_OK) {
        return 0;
    }
    esp_err_t e = nvs_set_str(h, key, s);
    if (e == ESP_OK) {
        e = nvs_commit(h);
    }
    nvs_close(h);
    return e == ESP_OK;
}
