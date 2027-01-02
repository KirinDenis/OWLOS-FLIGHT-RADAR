/* tiles - OpenStreetMap's map tiles, downloaded by the board and kept in a flash partition of
 * their own ("tiles", partitions.csv): the PNG files as they came, one after another round the
 * partition, the oldest written over first. OSM's tile policy asks for exactly this: a
 * program that names itself, only the tiles it shows, each kept at least a week (these stay
 * till the room is needed) */
#pragma once
#include "map.h"

int  tiles_init(void);                       /* finds the partition and what it keeps: 0 = none */
#if RADAR_BIG || RADAR_DESK3D
#include "esp_partition.h"
/* the picture's header and its camera with the ground's grid (deskpic.c kept_t, deskpic_small.c head_t), before its packed
 * frame: 5 sectors */
#define DESK_HEAD 20480u
/* the desk keeps its picture (deskpic.c) in the partition's last sectors, out of the ring's way: the
 * partition, where the room starts in it and its bytes. NULL: none (no partition, or too small for both) */
const esp_partition_t *tiles_desk_room(uint32_t *off, uint32_t *size);
#endif
int  tiles_have(const tile_id_t *t);
/* a kept tile that would not read: forgotten for good, so the next tiles_fetch asks for it again */
void tiles_drop(const tile_id_t *t);
#if RADAR_TUBE
/* a kept tile's whole PNG in the PSRAM, from any task; the caller frees it. NULL: not kept, or no memory */
uint8_t *tiles_copy(const tile_id_t *t, uint8_t *room, uint32_t size, uint32_t *len);     // in room, or past its size a malloc of its own
#endif
/* downloads those of these not kept yet, over one connection. how many are kept now. next: asked before each one with how many
 * are there, 0: the rest are not wanted any more. NULL: all of them */
int  tiles_fetch(const tile_id_t *t, int n, int (*next)(int got));

/* one kept tile read for png_decode: tiles_open, then tiles_read as its png_read_fn */
typedef struct { uint32_t off, len, at; } tile_src_t;
int  tiles_open(const tile_id_t *t, tile_src_t *s);
int  tiles_read(void *src, uint8_t *buf, int cap);
