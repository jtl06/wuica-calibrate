/* SPDX-License-Identifier: MIT */ // dSFMT (BSD-3-Clause, Saito & Matsumoto), MEXP 19937: the four dsfmt_fill_array_* functions (n doubles, n >= 2*DSFMT_N64 so
// that the state-copy loop is empty) in two builds of dSFMT.c: portable C (unrenamed) and SSE2 (HAVE_SSE2; cfg/dsfmt renames
// its symbols), called directly. Each fill's hot loop is its gen_rand_array_* third loop (recursion + range conversion of the
// element N behind; the first two loops and the last two run a fixed DSFMT_N iterations). (Dropped: a fill loop over the
// inline one-at-a-time dsfmt_genrand_close_open, which calls dsfmt_gen_rand_all every 382 outputs.)
#include "harness.h"
#include "dSFMT.h"
void dsfmt_sse2_fill_array_close1_open2(dsfmt_t *, double *, ptrdiff_t);
void dsfmt_sse2_fill_array_open_close(dsfmt_t *, double *, ptrdiff_t);
void dsfmt_sse2_fill_array_close_open(dsfmt_t *, double *, ptrdiff_t);
void dsfmt_sse2_fill_array_open_open(dsfmt_t *, double *, ptrdiff_t);
void dsfmt_sse2_chk_init_gen_rand(dsfmt_t *, uint32_t, int);

// each state 64-byte aligned (the SIMD builds load it with aligned 16-byte loads; sizeof(dsfmt_t) is not a multiple of 16)
static struct { dsfmt_t s; } __attribute__((aligned(64))) SA[7];
#define S(i) (&SA[i].s)

static void prep(long n) {
  (void)n;
  for (int i = 0; i < 3; i++) dsfmt_init_gen_rand(S(i), 1234 + i);
  for (int i = 3; i < 7; i++) dsfmt_sse2_chk_init_gen_rand(S(i), 1234 + i, DSFMT_MEXP);
}
#define OD ((double *)(void *)OUT)
#define O64 ((uint64_t *)(void *)OUT)
static void c12(long n) { dsfmt_fill_array_close1_open2(S(0), OD, n); SINK += O64[n - 1]; }
static void c01(long n) { dsfmt_fill_array_close_open(S(1), OD, n); SINK += O64[n - 1]; }
static void o01(long n) { dsfmt_fill_array_open_open(S(2), OD, n); SINK += O64[n - 1]; }
static void s12(long n) { dsfmt_sse2_fill_array_close1_open2(S(3), OD, n); SINK += O64[n - 1]; }
static void s01(long n) { dsfmt_sse2_fill_array_close_open(S(4), OD, n); SINK += O64[n - 1]; }
static void so1(long n) { dsfmt_sse2_fill_array_open_close(S(5), OD, n); SINK += O64[n - 1]; }
static void soo(long n) { dsfmt_sse2_fill_array_open_open(S(6), OD, n); SINK += O64[n - 1]; }
const kernel KERNELS[] = {
  K("dsfmt_fill_c1o2_c", "dsfmt_fill_array_close1_open2", 0, 8, 1024, 2048, prep, c12),
  K("dsfmt_fill_c0o1_c", "dsfmt_fill_array_close_open", 0, 8, 1024, 2048, prep, c01),
  K("dsfmt_fill_o0o1_c", "dsfmt_fill_array_open_open", 0, 8, 1024, 2048, prep, o01),
  K("dsfmt_fill_c1o2_sse2", "dsfmt_sse2_fill_array_close1_open2", 0, 8, 1024, 2048, prep, s12),
  K("dsfmt_fill_c0o1_sse2", "dsfmt_sse2_fill_array_close_open", 0, 8, 1024, 2048, prep, s01),
  K("dsfmt_fill_o0c1_sse2", "dsfmt_sse2_fill_array_open_close", 0, 8, 1024, 2048, prep, so1),
  K("dsfmt_fill_o0o1_sse2", "dsfmt_sse2_fill_array_open_open", 0, 8, 1024, 2048, prep, soo),
};
NK(KERNELS);
