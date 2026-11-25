/* SPDX-License-Identifier: MIT */ // PCG (Apache-2.0 OR MIT, M. O'Neill): pcg-c (pcg_variants.h) and pcg-cpp (pcg_random.hpp), both header-only. Each kernel fills
// an array of n outputs with one generator's step inlined into a k_* loop; the C generators work on a local copy of the state.
// pcg-c: pcg32 (setseq_64_xsh_rr_32), pcg32_fast (mcg_64_xsh_rs_32), pcg64 (setseq_128_xsl_rr_64), pcg64_fast
// (mcg_128_xsl_rr_64), oneseq_64_rxs_m_xs_64, setseq_32_xsh_rr_16 (16-bit outputs), pcg32_boundedrand_r (bound 1000: a
// modulo per output, rejection loop practically never repeats). pcg-cpp: cm_setseq_dxsm_128_64 (the "cheap multiplier" DXSM
// generator) and pcg32_k64 (extended generator: 64-entry table XORed in; its table advance, a call with its own loop, runs once
// every 2^16 outputs, i.e. about once per 16-32 calls).
#include "harness.h"
#include "pcg_variants.h"
#include "pcg_random.hpp"

extern "C" {
#define CFILL(name, T, ST, fn) \
  NOINLINE void name(T *o, long n, ST *g) { ST r = *g; for (long i = 0; i < n; i++) o[i] = fn(&r); *g = r; }
CFILL(k_pcg32, uint32_t, pcg_state_setseq_64, pcg_setseq_64_xsh_rr_32_random_r)
CFILL(k_pcg32_fast, uint32_t, pcg_state_64, pcg_mcg_64_xsh_rs_32_random_r)
CFILL(k_pcg64, uint64_t, pcg_state_setseq_128, pcg_setseq_128_xsl_rr_64_random_r)
CFILL(k_pcg64_fast, uint64_t, pcg_state_128, pcg_mcg_128_xsl_rr_64_random_r)
CFILL(k_rxs_m_xs64, uint64_t, pcg_state_64, pcg_oneseq_64_rxs_m_xs_64_random_r)
CFILL(k_pcg16, uint16_t, pcg_state_setseq_32, pcg_setseq_32_xsh_rr_16_random_r)
NOINLINE void k_pcg32_bounded(uint32_t *o, long n, pcg_state_setseq_64 *g) {
  pcg_state_setseq_64 r = *g;
  for (long i = 0; i < n; i++) o[i] = pcg_setseq_64_xsh_rr_32_boundedrand_r(&r, 1000);
  *g = r;
}
NOINLINE void k_dxsm(uint64_t *o, long n, pcg_engines::cm_setseq_dxsm_128_64 &g) { for (long i = 0; i < n; i++) o[i] = g(); }
NOINLINE void k_pcg32_k64(uint32_t *o, long n, pcg32_k64 &g) { for (long i = 0; i < n; i++) o[i] = g(); }
}

static pcg_state_setseq_64 G32, GB;
static pcg_state_64 GF, GX;
static pcg_state_setseq_128 G64;
static pcg_state_128 G64F;
static pcg_state_setseq_32 G16;
static pcg_engines::cm_setseq_dxsm_128_64 GD(42u, 54u);
static pcg32_k64 GK(42u, 54u);
static void prep(long) {
  pcg_setseq_64_srandom_r(&G32, 42u, 54u);
  pcg_setseq_64_srandom_r(&GB, 43u, 54u);
  pcg_mcg_64_srandom_r(&GF, 42u);
  pcg_oneseq_64_srandom_r(&GX, 42u);
  pcg_setseq_128_srandom_r(&G64, PCG_128BIT_CONSTANT(1, 42), PCG_128BIT_CONSTANT(2, 54));
  pcg_mcg_128_srandom_r(&G64F, PCG_128BIT_CONSTANT(1, 42));
  pcg_setseq_32_srandom_r(&G16, 42u, 54u);
}
#define O16 ((uint16_t *)(void *)OUT)
#define O32 ((uint32_t *)(void *)OUT)
#define O64 ((uint64_t *)(void *)OUT)
static void r1(long n) { k_pcg32(O32, n, &G32); SINK += O32[n - 1]; }
static void r2(long n) { k_pcg32_fast(O32, n, &GF); SINK += O32[n - 1]; }
static void r3(long n) { k_pcg64(O64, n, &G64); SINK += O64[n - 1]; }
static void r4(long n) { k_pcg64_fast(O64, n, &G64F); SINK += O64[n - 1]; }
static void r5(long n) { k_rxs_m_xs64(O64, n, &GX); SINK += O64[n - 1]; }
static void r6(long n) { k_pcg16(O16, n, &G16); SINK += O16[n - 1]; }
static void r7(long n) { k_pcg32_bounded(O32, n, &GB); SINK += O32[n - 1]; }
static void r8(long n) { k_dxsm(O64, n, GD); SINK += O64[n - 1]; }
static void r9(long n) { k_pcg32_k64(O32, n, GK); SINK += O32[n - 1]; }
const kernel KERNELS[] = {
  K("pcg32", "k_pcg32", 0, 4, 2048, 4096, prep, r1),
  K("pcg32_fast", "k_pcg32_fast", 0, 4, 2048, 4096, prep, r2),
  K("pcg64", "k_pcg64", 0, 8, 1024, 2048, prep, r3),
  K("pcg64_fast", "k_pcg64_fast", 0, 8, 1024, 2048, prep, r4),
  K("pcg_oneseq_rxs_m_xs64", "k_rxs_m_xs64", 0, 8, 1024, 2048, prep, r5),
  K("pcg16", "k_pcg16", 0, 2, 4096, 8192, prep, r6),
  K("pcg32_bounded", "k_pcg32_bounded", 0, 4, 2048, 4096, prep, r7),
  K("pcg64_dxsm", "k_dxsm", 0, 8, 1024, 2048, prep, r8),
  K("pcg32_k64", "k_pcg32_k64", 0, 4, 2048, 4096, prep, r9),
};
NK(KERNELS);
