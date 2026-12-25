/* one LZ4 block unpacked, the standard block format with no frame round it. each block stands alone: no ring, no
 * dictionary */
#pragma once
#include <stdint.h>

/* src_len bytes of a block into dst, at most dst_cap: the bytes written, or -1 if the block is broken */
int lz4_block_decompress(const uint8_t *src, int src_len, uint8_t *dst, int dst_cap);
