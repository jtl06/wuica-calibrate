/* SPDX-License-Identifier: MIT */ // SFMT (BSD-3-Clause, Saito & Matsumoto), MEXP 19937: sfmt_fill_array32 (n 32-bit outputs, n >= 2*SFMT_N32 so that the
// state-copy loop is empty) in three builds of SFMT.c: portable C (unrenamed), SSE2 (SFMT-sse2.h) and AVX2 (SFMT-avx256.h,
// -mavx2), called directly (cfg/sfmt renames the SIMD builds' symbols). The fill's hot loop is gen_rand_array's third loop
// (i < size - SFMT_N; the first two and the last run a fixed SFMT_N iterations), which some builds do not inline into
// sfmt_*fill_array32: it is then the static sfmt_{c,sse2,avx2}_gen_rand_array (renamed by cfg/sfmt).
// (Dropped: fill loops over the inline one-at-a-time sfmt_genrand_uint32 / sfmt_genrand_res53, which call sfmt_gen_rand_all
// every 624 / 312 outputs: the refill's own loops are a large share of the time and ~6.5 mispredicts per call difference.)
#include "harness.h"
// (-include immintrin.h for all files: SFMT.h declares a __m256i view of the state whenever __AVX2__ is defined, but includes
// immintrin.h only with HAVE_SSE2, so the portable build fails under -march=x86-64-v3 without it.)
#include "SFMT.h"
void sfmt_sse2_fill_array32(sfmt_t *, uint32_t *, int);
void sfmt_sse2_init_gen_rand(sfmt_t *, uint32_t);
void sfmt_avx2_fill_array32(sfmt_t *, uint32_t *, int);
void sfmt_avx2_init_gen_rand(sfmt_t *, uint32_t);

// each state 64-byte aligned (the SIMD builds load it with aligned 16-byte loads; sizeof(sfmt_t) is not a multiple of 16)
static struct { sfmt_t s; } __attribute__((aligned(64))) SA[3];
#define S(i) (&SA[i].s)

static void prep(long n) {
  (void)n;
  sfmt_init_gen_rand(S(0), 1234);
  sfmt_sse2_init_gen_rand(S(1), 1234);
  sfmt_avx2_init_gen_rand(S(2), 1234);
}
#define O32 ((uint32_t *)(void *)OUT)
static void fc(long n) { sfmt_fill_array32(S(0), O32, n); SINK += O32[n - 1]; }
static void fs(long n) { sfmt_sse2_fill_array32(S(1), O32, n); SINK += O32[n - 1]; }
static void fa(long n) { sfmt_avx2_fill_array32(S(2), O32, n); SINK += O32[n - 1]; }
const kernel KERNELS[] = {
  K("sfmt_fill32_c", "sfmt_fill_array32", 0, 4, 2048, 4096, prep, fc),
  K("sfmt_fill32_sse2", "sfmt_sse2_fill_array32", 0, 4, 2048, 4096, prep, fs),
  K("sfmt_fill32_avx2", "sfmt_avx2_fill_array32", 0, 4, 2048, 4096, prep, fa),
};
NK(KERNELS);
