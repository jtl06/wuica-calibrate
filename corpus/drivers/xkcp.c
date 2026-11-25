/* SPDX-License-Identifier: MIT */ // XKCP (CC0): Keccak-p[1600] sponge absorb loops (KeccakF1600_FastLoop_Absorb and the 12-round variant of K12/TurboSHAKE) of
// the generic 64-bit optimized implementation (all rounds unrolled; included here so that the lane count is a constant), and the
// 4-way AVX2 parallel implementation (all rounds unrolled by cfg/xkcp/config.h; the 2-way SSSE3 one calls the permutation
// out of line, so it is not used). One unit = one block of
// laneCount*8 bytes per instance (per lane for the parallel ones).
#include "harness.h"
#include "KeccakP-1600-SnP.h"
size_t KeccakF1600_plain64_FastLoop_Absorb(KeccakP1600_plain64_state *, unsigned int, const unsigned char *, size_t)
    __attribute__((always_inline));
size_t KeccakP1600_12rounds_plain64_FastLoop_Absorb(KeccakP1600_plain64_state *, unsigned int, const unsigned char *, size_t)
    __attribute__((always_inline));
#include "KeccakP-1600-opt64.c"
#include "KeccakP-1600-times4-SnP.h"

static KeccakP1600_plain64_state st;
static KeccakP1600times4_SIMD256_states st4 __attribute__((aligned(64)));
NOINLINE size_t k_f1600_168(const unsigned char *d, size_t len) { return KeccakF1600_plain64_FastLoop_Absorb(&st, 21, d, len); }
NOINLINE size_t k_f1600_136(const unsigned char *d, size_t len) { return KeccakF1600_plain64_FastLoop_Absorb(&st, 17, d, len); }
NOINLINE size_t k_f1600_72(const unsigned char *d, size_t len) { return KeccakF1600_plain64_FastLoop_Absorb(&st, 9, d, len); }
NOINLINE size_t k_p1600_12r_168(const unsigned char *d, size_t len) { return KeccakP1600_12rounds_plain64_FastLoop_Absorb(&st, 21, d, len); }

static void prep(long n) { uint64_t x = 0x9E3779B97F4A7C15u; for (long i = 0; i < 24576; i++) x = x * 6364136223846793005u + 1442695040888963407u, IN[i] = x >> 56; }
static void r168(long n) { SINK += k_f1600_168(IN, n * 168) + st.A[0]; }
static void r136(long n) { SINK += k_f1600_136(IN, n * 136) + st.A[0]; }
static void r72(long n) { SINK += k_f1600_72(IN, n * 72) + st.A[0]; }
static void r12(long n) { SINK += k_p1600_12r_168(IN, n * 168) + st.A[0]; }
// parallel: instance i reads IN + i*n*168, one block of 168 bytes per instance and iteration
static void r4(long n) { SINK += KeccakF1600times4_FastLoop_Absorb(&st4, 21, n * 21, 21, IN, n * 4 * 168); }
static void r4_12(long n) { SINK += KeccakP1600times4_12rounds_FastLoop_Absorb(&st4, 21, n * 21, 21, IN, n * 4 * 168); }
const kernel KERNELS[] = {
  K("keccakf1600_absorb168", "k_f1600_168", 168, 0, 32, 64, prep, r168),
  K("keccakf1600_absorb136", "k_f1600_136", 136, 0, 32, 64, prep, r136),
  K("keccakf1600_absorb72", "k_f1600_72", 72, 0, 64, 128, prep, r72),
  K("keccakp1600_12r_absorb168", "k_p1600_12r_168", 168, 0, 32, 64, prep, r12),
  K("keccakf1600x4_avx2_absorb168", "KeccakF1600times4_AVX2_FastLoop_Absorb", 168, 0, 16, 32, prep, r4),
  K("keccakp1600x4_avx2_12r_absorb168", "KeccakP1600times4_12rounds_AVX2_FastLoop_Absorb", 168, 0, 16, 32, prep, r4_12),
};
NK(KERNELS);

