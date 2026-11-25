/* SPDX-License-Identifier: MIT */ // Random123 (BSD-3-Clause, D. E. Shaw Research): counter-based generators, header-only C API. Each kernel fills an array of n
// output blocks (one block per counter value i, fixed key): Philox 4x32/2x32/4x64/2x64 (10 rounds), Threefry 4x64/2x64/4x32
// (20 rounds), ARS-7 and AES-NI (aesni4x32, 10 rounds) with -maes for this file (Random123 enables them from __AES__), and
// Philox4x32 converted to floats in [0,1) with u01fixedpt.h. The rounds are fully unrolled; the loop is the counter loop.
#include "harness.h"
#include <Random123/philox.h>
#include <Random123/threefry.h>
#include <Random123/ars.h>
#include <Random123/aes.h>
#include <Random123/u01fixedpt.h>

NOINLINE void k_philox4x32(philox4x32_ctr_t *o, long n, philox4x32_key_t k) {
  for (long i = 0; i < n; i++) { philox4x32_ctr_t c = {{(uint32_t)i, 7, 0, 0}}; o[i] = philox4x32(c, k); }
}
NOINLINE void k_philox2x32(philox2x32_ctr_t *o, long n, philox2x32_key_t k) {
  for (long i = 0; i < n; i++) { philox2x32_ctr_t c = {{(uint32_t)i, 7}}; o[i] = philox2x32(c, k); }
}
NOINLINE void k_philox4x64(philox4x64_ctr_t *o, long n, philox4x64_key_t k) {
  for (long i = 0; i < n; i++) { philox4x64_ctr_t c = {{(uint64_t)i, 7, 0, 0}}; o[i] = philox4x64(c, k); }
}
NOINLINE void k_philox2x64(philox2x64_ctr_t *o, long n, philox2x64_key_t k) {
  for (long i = 0; i < n; i++) { philox2x64_ctr_t c = {{(uint64_t)i, 7}}; o[i] = philox2x64(c, k); }
}
NOINLINE void k_threefry4x64(threefry4x64_ctr_t *o, long n, threefry4x64_key_t k) {
  for (long i = 0; i < n; i++) { threefry4x64_ctr_t c = {{(uint64_t)i, 7, 0, 0}}; o[i] = threefry4x64(c, k); }
}
NOINLINE void k_threefry2x64(threefry2x64_ctr_t *o, long n, threefry2x64_key_t k) {
  for (long i = 0; i < n; i++) { threefry2x64_ctr_t c = {{(uint64_t)i, 7}}; o[i] = threefry2x64(c, k); }
}
NOINLINE void k_threefry4x32(threefry4x32_ctr_t *o, long n, threefry4x32_key_t k) {
  for (long i = 0; i < n; i++) { threefry4x32_ctr_t c = {{(uint32_t)i, 7, 0, 0}}; o[i] = threefry4x32(c, k); }
}
NOINLINE void k_ars4x32(ars4x32_ctr_t *o, long n, ars4x32_key_t k) {
  for (long i = 0; i < n; i++) { ars4x32_ctr_t c = {{(uint32_t)i, 7, 0, 0}}; o[i] = ars4x32(c, k); }
}
NOINLINE void k_aesni4x32(aesni4x32_ctr_t *o, long n, const aesni4x32_key_t *k) {
  for (long i = 0; i < n; i++) { aesni4x32_ctr_t c = {{(uint32_t)i, 7, 0, 0}}; o[i] = aesni4x32(c, *k); }
}
NOINLINE void k_philox4x32_u01(float *o, long n, philox4x32_key_t k) {
  for (long i = 0; i < n; i += 4) {
    philox4x32_ctr_t c = {{(uint32_t)i, 7, 0, 0}}, r = philox4x32(c, k);
    o[i] = u01fixedpt_closed_open_32_float(r.v[0]), o[i + 1] = u01fixedpt_closed_open_32_float(r.v[1]);
    o[i + 2] = u01fixedpt_closed_open_32_float(r.v[2]), o[i + 3] = u01fixedpt_closed_open_32_float(r.v[3]);
  }
}

static aesni4x32_key_t AK;
static void prep(long n) {
  (void)n;
  aesni4x32_ukey_t uk = {{0x01234567, 0x89abcdef, 0xdeadbeef, 0x31415926}};
  AK = aesni4x32keyinit(uk);
}
#define O32 ((uint32_t *)(void *)OUT)
static void p432(long n) { philox4x32_key_t k = {{0x12345678, 0x9abcdef0}}; k_philox4x32((philox4x32_ctr_t *)(void *)OUT, n, k); SINK += O32[5]; }
static void p232(long n) { philox2x32_key_t k = {{0x12345678}}; k_philox2x32((philox2x32_ctr_t *)(void *)OUT, n, k); SINK += O32[5]; }
static void p464(long n) { philox4x64_key_t k = {{0x123456789abcdef0u, 0x0fedcba987654321u}}; k_philox4x64((philox4x64_ctr_t *)(void *)OUT, n, k); SINK += O32[5]; }
static void p264(long n) { philox2x64_key_t k = {{0x123456789abcdef0u}}; k_philox2x64((philox2x64_ctr_t *)(void *)OUT, n, k); SINK += O32[5]; }
static void t464(long n) { threefry4x64_key_t k = {{1, 2, 3, 4}}; k_threefry4x64((threefry4x64_ctr_t *)(void *)OUT, n, k); SINK += O32[5]; }
static void t264(long n) { threefry2x64_key_t k = {{1, 2}}; k_threefry2x64((threefry2x64_ctr_t *)(void *)OUT, n, k); SINK += O32[5]; }
static void t432(long n) { threefry4x32_key_t k = {{1, 2, 3, 4}}; k_threefry4x32((threefry4x32_ctr_t *)(void *)OUT, n, k); SINK += O32[5]; }
static void ars(long n) { ars4x32_key_t k = {{1, 2, 3, 4}}; k_ars4x32((ars4x32_ctr_t *)(void *)OUT, n, k); SINK += O32[5]; }
static void aes(long n) { k_aesni4x32((aesni4x32_ctr_t *)(void *)OUT, n, &AK); SINK += O32[5]; }
static void pu01(long n) { philox4x32_key_t k = {{0x12345678, 0x9abcdef0}}; k_philox4x32_u01((float *)(void *)OUT, 4 * n, k); SINK += O32[5]; }
const kernel KERNELS[] = {
  K("philox4x32", "k_philox4x32", 0, 16, 512, 1024, prep, p432),
  K("philox2x32", "k_philox2x32", 0, 8, 1024, 2048, prep, p232),
  K("philox4x64", "k_philox4x64", 0, 32, 256, 512, prep, p464),
  K("philox2x64", "k_philox2x64", 0, 16, 512, 1024, prep, p264),
  K("threefry4x64", "k_threefry4x64", 0, 32, 256, 512, prep, t464),
  K("threefry2x64", "k_threefry2x64", 0, 16, 512, 1024, prep, t264),
  K("threefry4x32", "k_threefry4x32", 0, 16, 512, 1024, prep, t432),
  K("ars4x32", "k_ars4x32", 0, 16, 512, 1024, prep, ars),
  K("aesni4x32", "k_aesni4x32", 0, 16, 512, 1024, prep, aes),
  K("philox4x32_u01", "k_philox4x32_u01", 0, 16, 512, 1024, prep, pu01),
};
NK(KERNELS);
