/* SPDX-License-Identifier: MIT */ // SIMDe (MIT): portable implementations of x86 SSE2..AVX2/FMA intrinsics, header-only, compiled with -DSIMDE_NO_NATIVE so that
// its portable fallbacks (GCC/clang vector extensions and per-lane loops, which the compiler may vectorize again) are what
// runs in every configuration. Loops over byte/int/float arrays written with simde_mm*_ intrinsics in this driver (the k_*
// functions).
#include "harness.h"
#include <simde/x86/avx2.h>
#include <simde/x86/fma.h>
#include <simde/x86/sse4.1.h>
#include <simde/x86/ssse3.h>
// sum of absolute differences of two byte streams (SSE2 psadbw)
NOINLINE uint64_t k_sad_epu8(const uint8_t *a, const uint8_t *b, long n) {
  simde__m128i s = simde_mm_setzero_si128();
  for (long i = 0; i < n; i += 16)
    s = simde_mm_add_epi64(s, simde_mm_sad_epu8(simde_mm_load_si128((const simde__m128i *)(a + i)),
                                                simde_mm_load_si128((const simde__m128i *)(b + i))));
  return (uint64_t)simde_mm_cvtsi128_si64(s) + (uint64_t)simde_mm_extract_epi16(s, 4);
}
// population count of a byte stream with nibble lookups (SSSE3 pshufb), bytes summed with psadbw
NOINLINE uint64_t k_popcnt_pshufb(const uint8_t *a, long n) {
  const simde__m128i lut = simde_mm_setr_epi8(0, 1, 1, 2, 1, 2, 2, 3, 1, 2, 2, 3, 2, 3, 3, 4), m = simde_mm_set1_epi8(15);
  simde__m128i s = simde_mm_setzero_si128();
  for (long i = 0; i < n; i += 16) {
    simde__m128i x = simde_mm_load_si128((const simde__m128i *)(a + i));
    simde__m128i c = simde_mm_add_epi8(simde_mm_shuffle_epi8(lut, simde_mm_and_si128(x, m)),
                                       simde_mm_shuffle_epi8(lut, simde_mm_and_si128(simde_mm_srli_epi16(x, 4), m)));
    s = simde_mm_add_epi64(s, simde_mm_sad_epu8(c, simde_mm_setzero_si128()));
  }
  return (uint64_t)simde_mm_cvtsi128_si64(s) + (uint64_t)simde_mm_extract_epi16(s, 4);
}
// int16 dot product (SSE2 pmaddwd)
NOINLINE int32_t k_madd_epi16(const int16_t *a, const int16_t *b, long n) {
  simde__m128i s = simde_mm_setzero_si128();
  for (long i = 0; i < n; i += 8)
    s = simde_mm_add_epi32(s, simde_mm_madd_epi16(simde_mm_load_si128((const simde__m128i *)(a + i)),
                                                   simde_mm_load_si128((const simde__m128i *)(b + i))));
  return simde_mm_cvtsi128_si32(s) + simde_mm_extract_epi32(s, 1) + simde_mm_extract_epi32(s, 2) + simde_mm_extract_epi32(s, 3);
}
// o = a * b + c, int32 (SSE4.1 pmulld)
NOINLINE void k_mullo_epi32(int32_t *o, const int32_t *a, const int32_t *b, long n) {
  const simde__m128i k = simde_mm_set1_epi32(12345);
  for (long i = 0; i < n; i += 4)
    simde_mm_store_si128((simde__m128i *)(o + i),
                         simde_mm_add_epi32(simde_mm_mullo_epi32(simde_mm_load_si128((const simde__m128i *)(a + i)),
                                                                 simde_mm_load_si128((const simde__m128i *)(b + i))), k));
}
// sum of the byte-equality masks of a byte stream against one value (SSE2 pcmpeqb + pmovmskb)
NOINLINE uint64_t k_cmpeq_movemask(const uint8_t *a, long n) {
  const simde__m128i x = simde_mm_set1_epi8(0x41);
  uint64_t s = 0;
  for (long i = 0; i < n; i += 16) s += (uint32_t)simde_mm_movemask_epi8(simde_mm_cmpeq_epi8(simde_mm_load_si128((const simde__m128i *)(a + i)), x));
  return s;
}
// y = a * x + y, float (AVX2/FMA vfmadd)
NOINLINE void k_fmadd_ps(float *y, const float *x, long n) {
  const simde__m256 a = simde_mm256_set1_ps(1.5f);
  for (long i = 0; i < n; i += 8)
    simde_mm256_store_ps(y + i, simde_mm256_fmadd_ps(a, simde_mm256_load_ps(x + i), simde_mm256_load_ps(y + i)));
}
// o = clamp(a, lo, hi) * k, float (SSE minps/maxps)
NOINLINE void k_clamp_ps(float *o, const float *a, long n) {
  const simde__m128 lo = simde_mm_set1_ps(-1.0f), hi = simde_mm_set1_ps(1.0f), k = simde_mm_set1_ps(127.0f);
  for (long i = 0; i < n; i += 4)
    simde_mm_store_ps(o + i, simde_mm_mul_ps(simde_mm_min_ps(simde_mm_max_ps(simde_mm_load_ps(a + i), lo), hi), k));
}
// average of two byte streams, then widen to int16 and pack back with unsigned saturation after scaling (SSE2 pavgb,
// punpck*, pmullw, packuswb)
NOINLINE void k_avg_pack_epu8(uint8_t *o, const uint8_t *a, const uint8_t *b, long n) {
  const simde__m128i z = simde_mm_setzero_si128(), k = simde_mm_set1_epi16(3);
  for (long i = 0; i < n; i += 16) {
    simde__m128i v = simde_mm_avg_epu8(simde_mm_load_si128((const simde__m128i *)(a + i)), simde_mm_load_si128((const simde__m128i *)(b + i)));
    simde__m128i lo = simde_mm_srli_epi16(simde_mm_mullo_epi16(simde_mm_unpacklo_epi8(v, z), k), 1);
    simde__m128i hi = simde_mm_srli_epi16(simde_mm_mullo_epi16(simde_mm_unpackhi_epi8(v, z), k), 1);
    simde_mm_store_si128((simde__m128i *)(o + i), simde_mm_packus_epi16(lo, hi));
  }
}
// o = (a >> (b & 31)) ^ a, int32 per-lane variable shifts (AVX2 vpsrlvd)
NOINLINE void k_srlv_epi32(uint32_t *o, const uint32_t *a, const uint32_t *b, long n) {
  const simde__m256i m = simde_mm256_set1_epi32(31);
  for (long i = 0; i < n; i += 8) {
    simde__m256i x = simde_mm256_load_si256((const simde__m256i *)(a + i));
    simde_mm256_store_si256((simde__m256i *)(o + i),
                            simde_mm256_xor_si256(simde_mm256_srlv_epi32(x, simde_mm256_and_si256(simde_mm256_load_si256((const simde__m256i *)(b + i)), m)), x));
  }
}
// o = permute(a, idx) within each 8 x int32 vector (AVX2 vpermd)
NOINLINE void k_permutevar8x32(int32_t *o, const int32_t *a, long n) {
  const simde__m256i idx = simde_mm256_setr_epi32(3, 7, 1, 5, 0, 4, 2, 6);
  for (long i = 0; i < n; i += 8)
    simde_mm256_store_si256((simde__m256i *)(o + i), simde_mm256_permutevar8x32_epi32(simde_mm256_load_si256((const simde__m256i *)(a + i)), idx));
}
static void prep(long n) {
  (void)n;
  for (int i = 0; i < 8192; i++) IN[i] = (uint8_t)((i * 2654435761u) >> 13), AUX[i] = (uint8_t)((i * 40503u) >> 5);
}
static void prepf(long n) {
  (void)n;
  float *a = (float *)AUX;
  for (int i = 0; i < 2048; i++) a[i] = -2.0f + 4.0f * (float)(i % 97) / 97.0f;
}
static void r_sad(long n) { SINK += k_sad_epu8(IN, AUX, n); }
static void r_pop(long n) { SINK += k_popcnt_pshufb(IN, n); }
static void r_madd(long n) { SINK += (uint32_t)k_madd_epi16((const int16_t *)IN, (const int16_t *)AUX, n); }
static void r_mullo(long n) { k_mullo_epi32((int32_t *)OUT, (const int32_t *)IN, (const int32_t *)AUX, n); }
static void r_cmpeq(long n) { SINK += k_cmpeq_movemask(IN, n); }
static void r_fmadd(long n) { k_fmadd_ps((float *)OUT, (const float *)AUX, n); }
static void r_clamp(long n) { k_clamp_ps((float *)OUT, (const float *)AUX, n); }
static void r_avg(long n) { k_avg_pack_epu8(OUT, IN, AUX, n); }
static void r_srlv(long n) { k_srlv_epi32((uint32_t *)OUT, (const uint32_t *)IN, (const uint32_t *)AUX, n); }
static void r_perm(long n) { k_permutevar8x32((int32_t *)OUT, (const int32_t *)IN, n); }
const kernel KERNELS[] = {
  K("sad_epu8", "k_sad_epu8", 2, 0, 4096, 8192, prep, r_sad),
  K("popcnt_pshufb", "k_popcnt_pshufb", 1, 0, 4096, 8192, prep, r_pop),
  K("madd_epi16", "k_madd_epi16", 4, 0, 2048, 4096, prep, r_madd),
  K("mullo_epi32", "k_mullo_epi32", 8, 4, 512, 1024, prep, r_mullo),
  K("cmpeq_movemask", "k_cmpeq_movemask", 1, 0, 4096, 8192, prep, r_cmpeq),
  K("fmadd_ps", "k_fmadd_ps", 4, 4, 1024, 2048, prepf, r_fmadd),
  K("clamp_ps", "k_clamp_ps", 4, 4, 1024, 2048, prepf, r_clamp),
  K("avg_pack_epu8", "k_avg_pack_epu8", 2, 1, 2048, 4096, prep, r_avg),
  K("srlv_epi32", "k_srlv_epi32", 8, 4, 512, 1024, prep, r_srlv),
  K("permutevar8x32", "k_permutevar8x32", 4, 4, 1024, 2048, prep, r_perm),
};
NK(KERNELS);
