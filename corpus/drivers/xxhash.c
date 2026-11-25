/* SPDX-License-Identifier: MIT */ // xxHash (BSD-2-Clause): XXH32, XXH64, XXH3 64-bit and 128-bit, from xxhash.c built with the configuration's flags.
#include "harness.h"
#include "xxhash.h"
static void r32(long n) { SINK += XXH32(IN, n, 1); }
static void r64(long n) { SINK += XXH64(IN, n, 1); }
static void r3(long n) { SINK += XXH3_64bits(IN, n); }
static void r3_128(long n) { SINK += XXH3_128bits(IN, n).low64; }
const kernel KERNELS[] = {
  K("xxh32", "XXH32", 1, 0, 4096, 8192, 0, r32),
  K("xxh64", "XXH64", 1, 0, 4096, 8192, 0, r64),
  K("xxh3_64", "XXH3_hashLong_64b", 1, 0, 4096, 8192, 0, r3),
  K("xxh3_128", "XXH3_hashLong_128b", 1, 0, 4096, 8192, 0, r3_128),
};
NK(KERNELS);
