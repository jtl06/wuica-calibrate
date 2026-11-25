/* SPDX-License-Identifier: MIT */ // reedsolomon-c (jannson; MIT, on Luigi Rizzo's fec.c, BSD-2-Clause): Reed-Solomon (Vandermonde, GF(2^8)) region kernels:
// addmul1 (dst ^= c * src) and mul1 (dst = c * src), 16x unrolled lookups in one 256-byte row of the multiplication table.
// They are static in rs.c, so rs.c is included here and they are wrapped in NOINLINE functions. The rest of rs.c is matrix
// setup (O(k^3), not linear in n) and per-shard loops that call these two.
#include "harness.h"
#include <rs.c> // angle brackets: this driver is also named rs.c
NOINLINE void k_addmul1(gf *d, gf *s, gf c, int n) { slow_addmul1(d, s, c, n); }
NOINLINE void k_mul1(gf *d, gf *s, gf c, int n) { slow_mul1(d, s, c, n); }
static void prep(long n) {
  (void)n;
  if (!fec_initialized) fec_init();
  for (int i = 0; i < 16384; i++) IN[i] = (uint8_t)(i * 37 + (i >> 8) * 101), OUT[i] = (uint8_t)i;
}
static void ra(long n) { k_addmul1(OUT, IN, 0x8e, (int)n); SINK += OUT[0]; }
static void rm(long n) { k_mul1(OUT, IN, 0x8e, (int)n); SINK += OUT[0]; }
const kernel KERNELS[] = {
  K("addmul1", "k_addmul1", 1, 1, 4096, 8192, prep, ra), K("mul1", "k_mul1", 1, 1, 4096, 8192, prep, rm),
};
NK(KERNELS);
