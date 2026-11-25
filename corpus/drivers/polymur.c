/* SPDX-License-Identifier: MIT */ // polymur-hash (Zlib): polymur_hash of a buffer, header-only; the loop is the 49-byte block loop of polymur_hash_poly611
// (seven 56-bit words, four 64x64->128 products, reduction mod 2^61-1) inlined into k_polymur. One unit = one 49-byte block.
// gcc -O2 -march=x86-64-v3 keeps the 7-word load loop as an inner loop; flat in the other builds.
#include "harness.h"
#include "polymur-hash.h"
static PolymurHashParams P;
NOINLINE uint64_t k_polymur(const uint8_t *p, size_t n) { return polymur_hash(p, n, &P, 7); }
static void prep(long n) { polymur_init_params_from_seed(&P, 0x9E3779B97F4A7C15ull); }
static void r(long n) { SINK += k_polymur(IN, (size_t)n * 49); }
const kernel KERNELS[] = { K("polymur", "k_polymur", 49, 0, 128, 256, prep, r) };
NK(KERNELS);
