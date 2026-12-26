/* the settings kept and read back, over kv.h. the keys: "cfg" (the blob), "ssid" and "pass" (texts), "every" */
#pragma once
#include "settings.h"

/* all of them as kept: an older blob is taken over the defaults, a newer one it cannot read gives the defaults, and
 * the secrets and "every" are read by their keys whatever happened to the blob */
void store_load(settings_t *s);

/* all of them. 1: every one kept */
int store_save(const settings_t *s);
