/* SPDX-License-Identifier: MIT */ // gemmlowp (Apache-2.0): fixed-point arithmetic of fixedpoint/ (as used by quantized softmax and the requantizing output
// stage), header-only; the loops over n values are NOINLINE (flattened) driver functions. s_* use FixedPoint<int32_t>, x_* the
// SSE4.1 specialisations (fixedpoint_sse.h; the build line adds -msse4.1 to all files, as gemmlowp selects them at compile
// time), a_* the AVX2 ones (fixedpoint_avx.h, enabled by -DGEMMLOWP_ENABLE_AVX2): those exist only in -march=x86-64-v3/v4
// builds (the generic templates cannot take __m256i without AVX). Requantized values stay inside [0, 255] (no clamping).
// logistic() and tanh() are left out: their 3-step Newton-Raphson loop (one_over_one_plus_x_for_x_in_0_1) stays a loop in
// gcc -O2 and clang -O3.
#include "harness.h"
#include "fixedpoint/fixedpoint.h"
#include <cstdint>

using namespace gemmlowp;

static const std::int32_t kMult = 1518500250, kShift = 7, kOffset = 3; // requantization: x * 0.7071 / 2^7 + 3, clamped to u8

// exp(x) for x <= 0 in Q5.26 (as in quantized softmax)
NOINLINE __attribute__((flatten)) void x_exp(const std::int32_t *x, std::int32_t *y, long n) {
  for (long i = 0; i < n; i += 4) {
    __m128i v = _mm_loadu_si128((const __m128i *)(x + i));
    v = _mm_sub_epi32(_mm_setzero_si128(), _mm_and_si128(v, _mm_set1_epi32(0x7fffffff)));
    _mm_storeu_si128((__m128i *)(y + i), exp_on_negative_values(FixedPoint<__m128i, 5>::FromRaw(v)).raw());
  }
}
NOINLINE __attribute__((flatten)) void s_exp(const std::int32_t *x, std::int32_t *y, long n) {
  for (long i = 0; i < n; i++) {
    std::int32_t v = -(x[i] & 0x7fffffff);
    y[i] = exp_on_negative_values(FixedPoint<std::int32_t, 5>::FromRaw(v)).raw();
  }
}
#ifdef GEMMLOWP_AVX2
NOINLINE __attribute__((flatten)) void a_exp(const std::int32_t *x, std::int32_t *y, long n) {
  for (long i = 0; i < n; i += 8) {
    __m256i v = _mm256_loadu_si256((const __m256i *)(x + i));
    v = _mm256_sub_epi32(_mm256_setzero_si256(), _mm256_and_si256(v, _mm256_set1_epi32(0x7fffffff)));
    _mm256_storeu_si256((__m256i *)(y + i), exp_on_negative_values(FixedPoint<__m256i, 5>::FromRaw(v)).raw());
  }
}
#endif
// int16 (Q3.12 -> Q0.15) exp on 8 lanes (int16x8_m128i)
NOINLINE __attribute__((flatten)) void x_exp16(const std::int16_t *x, std::int16_t *y, long n) {
  for (long i = 0; i < n; i += 8) {
    __m128i v = _mm_loadu_si128((const __m128i *)(x + i));
    v = _mm_sub_epi16(_mm_setzero_si128(), _mm_and_si128(v, _mm_set1_epi16(0x7fff)));
    int16x8_m128i r = exp_on_negative_values(FixedPoint<int16x8_m128i, 3>::FromRaw(to_int16x8_m128i(v))).raw();
    _mm_storeu_si128((__m128i *)(y + i), r.v);
  }
}
// requantize int32 accumulators to uint8: rounding doubling high multiply, rounding shift (gemmlowp), offset, clamp / pack and
// store (driver code). gemmlowp's own output pipeline (internal/output.h) is not used: in -march=x86-64-v3 builds
// (GEMMLOWP_AVX2) its register blocks are scalar, and StoreFinalOutput of a uint8 block is a per-row loop.
NOINLINE __attribute__((flatten)) void s_requant(const std::int32_t *x, std::uint8_t *y, long n) {
  for (long i = 0; i < n; i++) {
    std::int32_t v = RoundingDivideByPOT(SaturatingRoundingDoublingHighMul(x[i], kMult), kShift) + kOffset;
    y[i] = (std::uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v);
  }
}
NOINLINE __attribute__((flatten)) void x_requant(const std::int32_t *x, std::uint8_t *y, long n) {
  const __m128i m = _mm_set1_epi32(kMult), o = _mm_set1_epi32(kOffset);
  for (long i = 0; i < n; i += 8) {
    __m128i a = _mm_loadu_si128((const __m128i *)(x + i)), b = _mm_loadu_si128((const __m128i *)(x + i + 4));
    a = _mm_add_epi32(RoundingDivideByPOT(SaturatingRoundingDoublingHighMul(a, m), kShift), o);
    b = _mm_add_epi32(RoundingDivideByPOT(SaturatingRoundingDoublingHighMul(b, m), kShift), o);
    __m128i w = _mm_packs_epi32(a, b);
    _mm_storel_epi64((__m128i *)(y + i), _mm_packus_epi16(w, w));
  }
}
#ifdef GEMMLOWP_AVX2
NOINLINE __attribute__((flatten)) void a_requant(const std::int32_t *x, std::uint8_t *y, long n) {
  const __m256i m = _mm256_set1_epi32(kMult), o = _mm256_set1_epi32(kOffset);
  for (long i = 0; i < n; i += 16) {
    __m256i a = _mm256_loadu_si256((const __m256i *)(x + i)), b = _mm256_loadu_si256((const __m256i *)(x + i + 8));
    a = _mm256_add_epi32(RoundingDivideByPOT(SaturatingRoundingDoublingHighMul(a, m), kShift), o);
    b = _mm256_add_epi32(RoundingDivideByPOT(SaturatingRoundingDoublingHighMul(b, m), kShift), o);
    __m256i w = _mm256_permute4x64_epi64(_mm256_packs_epi32(a, b), 0xd8);
    __m128i u = _mm_packus_epi16(_mm256_castsi256_si128(w), _mm256_extracti128_si256(w, 1));
    _mm_storeu_si128((__m128i *)(y + i), u);
  }
}
#endif

// int32 / int16 values spread over the whole range (the exp kernels use -|x|)
static void prep(long n) {
  (void)n;
  std::int32_t *x = (std::int32_t *)IN;
  for (int i = 0; i < 4096; i++) x[i] = (std::int32_t)((std::uint32_t)i * 2654435761u);
}
// accumulators in [0, 45000): requantized to [3, 251], no clamping
static void prep_rq(long n) {
  (void)n;
  std::int32_t *x = (std::int32_t *)IN;
  for (int i = 0; i < 4096; i++) x[i] = (i * 9973) % 45000;
}
#define I32(p) ((std::int32_t *)(p))
static void r_x_exp(long n) { x_exp(I32(IN), I32(OUT), n), SINK += OUT[4 * n - 1]; }
static void r_s_exp(long n) { s_exp(I32(IN), I32(OUT), n), SINK += OUT[4 * n - 1]; }
#ifdef GEMMLOWP_AVX2
static void r_a_exp(long n) { a_exp(I32(IN), I32(OUT), n), SINK += OUT[4 * n - 1]; }
#endif
static void r_x_exp16(long n) { x_exp16((const std::int16_t *)IN, (std::int16_t *)OUT, n), SINK += OUT[2 * n - 1]; }
static void r_s_requant(long n) { s_requant(I32(IN), OUT, n), SINK += OUT[n - 1]; }
static void r_x_requant(long n) { x_requant(I32(IN), OUT, n), SINK += OUT[n - 1]; }
#ifdef GEMMLOWP_AVX2
static void r_a_requant(long n) { a_requant(I32(IN), OUT, n), SINK += OUT[n - 1]; }
#endif

const kernel KERNELS[] = {
  K("s_exp", "_Z5s_expPKiPil", 4, 4, 1024, 2048, prep, r_s_exp),
  K("x_exp", "_Z5x_expPKiPil", 4, 4, 1024, 2048, prep, r_x_exp),
#ifdef GEMMLOWP_AVX2
  K("a_exp", "_Z5a_expPKiPil", 4, 4, 1024, 2048, prep, r_a_exp),
#endif
  K("x_exp16", "_Z7x_exp16PKsPsl", 2, 2, 2048, 4096, prep, r_x_exp16),
  K("s_requant", "_Z9s_requantPKiPhl", 4, 1, 2048, 4096, prep_rq, r_s_requant),
  K("x_requant", "_Z9x_requantPKiPhl", 4, 1, 2048, 4096, prep_rq, r_x_requant),
#ifdef GEMMLOWP_AVX2
  K("a_requant", "_Z9a_requantPKiPhl", 4, 1, 2048, 4096, prep_rq, r_a_requant),
#endif
};
NK(KERNELS);
