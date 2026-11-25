/* SPDX-License-Identifier: MIT */ // FastLZ (MIT): fastlz.c is included here so that its static compressor helpers are called directly: flz_cmp (match length,
// the byte-compare loop the compressors run on a long match) and flz_literals (literal-run emission in 32-byte chunks, which
// the compressors run on incompressible input). Each loop is in a NOINLINE wrapper.
// Dropped: fastlz1/2_compress (32 KiB hash table on the stack, cleared on every call: above the 24 KiB budget);
// fastlz1/2_decompress (per-chunk memcpy/memmove call, or with FASTLZ_USE_MEMMOVE=0 a nested byte-copy loop of <= 32 or
// <= 264 iterations per instruction).
#include "harness.h"
#include <fastlz.c>  // angle brackets: not this driver (tools/drivers/fastlz.c)
#define FL NOINLINE __attribute__((flatten))
FL uint32_t k_cmp(const uint8_t *p, const uint8_t *q, const uint8_t *r) { return flz_cmp(p, q, r); }
FL uint8_t *k_literals(uint32_t runs, const uint8_t *src, uint8_t *dst) { return flz_literals(runs, src, dst); }

static void prep(long n) {
  (void)n;
  uint64_t x = 88172645463325252ull;
  for (int i = 0; i < 16384; i++) { x ^= x << 13; x ^= x >> 7; x ^= x << 17; IN[i] = (unsigned char)x; }
  for (int i = 0; i < 16384; i++) AUX[i] = 0;
}
// match of n bytes between AUX and AUX + 64 (zeros): the compressor's call flz_cmp(ref + 3, ip + 3, ip_bound)
static void rc(long n) { SINK += k_cmp(AUX, AUX + 64, AUX + 64 + n); }
static void rl(long n) { SINK += (uintptr_t)k_literals((uint32_t)n, IN, OUT); }
const kernel KERNELS[] = {
  K("match_len", "k_cmp", 1, 0, 4096, 8192, prep, rc),
  K("literals", "k_literals", 1, 1, 4096, 8192, prep, rl),
};
NK(KERNELS);
