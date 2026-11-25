/* SPDX-License-Identifier: CC0-1.0 OR Apache-2.0 */
/* hold-out drivers (force-included into the BLAKE3 implementation files): inline the one-block compression into the per-block
   loop of hash_one_* (gcc keeps it out of line otherwise). */
#include <stdint.h>
#define B3_INL(s) void blake3_compress_in_place_##s(uint32_t cv[8], const uint8_t block[64], uint8_t block_len, uint64_t counter, \
                                                    uint8_t flags) __attribute__((always_inline));
B3_INL(portable)
B3_INL(sse2)
B3_INL(sse41)
B3_INL(avx512)
#undef B3_INL
