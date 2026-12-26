#include "kv_mem.h"
#include <string.h>
#include "kv.h"
#include "line.h"

typedef struct {
    char key[16];                                      /* NVS takes keys of up to 15 letters */
    int text;                                          /* kept by kv_set_str */
    size_t len;
    unsigned char v[128];
} item_t;

static item_t s_items[16];
static int s_n;
static int s_fail;

void kv_mem_fail(int on)
{
    s_fail = on;
}

void kv_mem_clear(void)
{
    line_wipe(s_items, sizeof s_items);                /* a password among them */
    s_n = 0;
}

static item_t *find(const char *key)
{
    for (int i = 0; i < s_n; i++) {
        if (!strcmp(s_items[i].key, key)) {
            return &s_items[i];
        }
    }
    return NULL;
}

static int put(const char *key, int text, const void *p, size_t len)
{
    if (s_fail || len > sizeof s_items[0].v || strlen(key) > 15) {
        return 0;
    }
    item_t *it = find(key);
    if (!it) {
        if (s_n == (int)(sizeof s_items / sizeof s_items[0])) {
            return 0;
        }
        it = &s_items[s_n++];
        strcpy(it->key, key);
    }
    line_wipe(it->v, sizeof it->v);
    it->text = text;
    it->len = len;
    memcpy(it->v, p, len);
    return 1;
}

int kv_get_blob(const char *key, void *p, size_t len)
{
    item_t *it = find(key);
    if (!it || it->text) {
        return 0;
    }
    if (it->len > len) {
        return 0;                                      /* ESP_ERR_NVS_INVALID_LENGTH: nothing read */
    }
    memcpy(p, it->v, it->len);                         /* a smaller one is read all the same */
    return it->len == len;
}

int kv_set_blob(const char *key, const void *p, size_t len)
{
    return put(key, 0, p, len);
}

int kv_get_str(const char *key, char *out, size_t cap)
{
    item_t *it = find(key);
    out[0] = 0;
    if (!it || !it->text || it->len > cap) {
        return 0;
    }
    memcpy(out, it->v, it->len);                       /* kept with its zero */
    return 1;
}

int kv_set_str(const char *key, const char *s)
{
    return put(key, 1, s, strlen(s) + 1);
}
