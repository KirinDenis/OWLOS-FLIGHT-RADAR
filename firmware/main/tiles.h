/* tiles - OpenStreetMap's map tiles, downloaded by the board and kept in a flash partition of
 * their own ("tiles", partitions.csv): the PNG files as they came, one after another round the
 * partition, the oldest written over first. OSM's tile policy asks for exactly this: a
 * program that names itself, only the tiles it shows, each kept at least a week (these stay
 * till the room is needed) */
#pragma once
#include "map.h"

int  tiles_init(void);                       /* finds the partition and what it keeps: 0 = none */
int  tiles_have(const tile_id_t *t);
/* a kept tile that would not read: forgotten for good, so the next tiles_fetch asks for it again */
void tiles_drop(const tile_id_t *t);
#if RADAR_TUBE
/* a kept tile's whole PNG in the PSRAM, from any task; the caller frees it. NULL: not kept, or no memory */
uint8_t *tiles_copy(const tile_id_t *t, uint8_t *room, uint32_t size, uint32_t *len);     // in room, or past its size a malloc of its own
#endif
/* downloads those of these not kept yet, over one connection. how many are kept now */
int  tiles_fetch(const tile_id_t *t, int n);

/* one kept tile read for png_decode: tiles_open, then tiles_read as its png_read_fn */
typedef struct { uint32_t off, len, at; } tile_src_t;
int  tiles_open(const tile_id_t *t, tile_src_t *s);
int  tiles_read(void *src, uint8_t *buf, int cap);
