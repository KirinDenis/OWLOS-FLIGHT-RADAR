/* the desktop's pictures cut from the drawing, as light (desk_icons.c, made by tools/IconBake): a byte a pixel,
 * row by row, the low 7 bits how bright (0..127), the top bit set where the light is warm (amber) */
#pragma once
#include <stdint.h>

#define DESK_ICON_N 64

extern const uint8_t DESK_ICON_SCAN[DESK_ICON_N * DESK_ICON_N];    /* WIFI SCAN: the radio tower */
extern const uint8_t DESK_ICON_SHIPS[DESK_ICON_N * DESK_ICON_N];   /* SHIPS: the ship on the waves */
extern const uint8_t DESK_ICON_MAP[DESK_ICON_N * DESK_ICON_N];     /* MAP: the land with home pinned on it */
