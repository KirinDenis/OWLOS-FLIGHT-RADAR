/* one LZ4 block unpacked, the standard block format with no frame round it: ViewOwl's own decoder
 * (C:\Source\Repos\ViewOwl, ViewOwl.ESP32.Client/main/lz4_block.c, MIT, Copyright (c) 2025-2026 Denys Kirin and ViewOwl
 * contributors), as it is but for its comments in plain ASCII. each block stands alone: no ring, no dictionary */
#pragma once
#include <stdint.h>

/* src_len bytes of a block into dst, at most dst_cap: the bytes written, or -1 if the block is broken */
int lz4_block_decompress(const uint8_t *src, int src_len, uint8_t *dst, int dst_cap);
