/* SPDX-License-Identifier: MIT */ // rapidhash (MIT): header-only; rapidhash (224-byte block loop), rapidhashMicro (80-byte loop) and rapidhashNano (48-byte
// loop) of a buffer, each inlined into a k_* function of this file.
#include "harness.h"
#include "rapidhash.h"
NOINLINE uint64_t k_rapidhash(const void *p, size_t n) { return rapidhash(p, n); }
NOINLINE uint64_t k_micro(const void *p, size_t n) { return rapidhashMicro(p, n); }
NOINLINE uint64_t k_nano(const void *p, size_t n) { return rapidhashNano(p, n); }
static void r(long n) { SINK += k_rapidhash(IN, n); }
static void rm(long n) { SINK += k_micro(IN, n); }
static void rn(long n) { SINK += k_nano(IN, n); }
const kernel KERNELS[] = {
  K("rapidhash", "k_rapidhash", 1, 0, 7168, 14336, 0, r),
  K("rapidhash_micro", "k_micro", 1, 0, 5120, 10240, 0, rm),
  K("rapidhash_nano", "k_nano", 1, 0, 6144, 12288, 0, rn),
};
NK(KERNELS);
