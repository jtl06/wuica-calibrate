/* SPDX-License-Identifier: MIT */ // simdcomp (BSD-3-Clause): bit packing of 128-integer blocks (SSE2: plain, delta-integrated "d1", frame-of-reference) and
// 256-integer blocks (AVX2), for several bit widths. The sources are included so that the per-width block functions (static)
// are called directly; each kernel loops over n blocks with the block function flattened into its NOINLINE wrapper.
// Unit = one block (128 integers for SSE, 256 for AVX2); unpack input is arbitrary packed bits (branch-free).
#include "harness.h"
#include "simdbitpacking.c"
#include "simdintegratedbitpacking.c"
#undef Delta
#undef PrefixSum
#include "simdfor.c"
#ifndef __AVX2__
#define __AVX2__ 1
#define RL_FAKE_AVX2
#endif
#ifdef __clang__
#pragma clang attribute push(__attribute__((target("avx2"))), apply_to = function)
#else
#pragma GCC push_options
#pragma GCC target("avx2")
#endif
#include "avxbitpacking.c"
#ifdef __clang__
#pragma clang attribute pop
#else
#pragma GCC pop_options
#endif
#ifdef RL_FAKE_AVX2
#undef __AVX2__
#endif

#define FL NOINLINE __attribute__((flatten))
#define AVX NOINLINE __attribute__((target("avx2"), flatten))
#define M128 const __m128i *
FL void k_unpack5(M128 in, uint32_t *out, long nb) { for (long b = 0; b < nb; b++) __SIMD_fastunpack5_32(in + 5 * b, out + 128 * b); }
FL void k_unpack13(M128 in, uint32_t *out, long nb) { for (long b = 0; b < nb; b++) __SIMD_fastunpack13_32(in + 13 * b, out + 128 * b); }
FL void k_pack9(const uint32_t *in, __m128i *out, long nb) { for (long b = 0; b < nb; b++) __SIMD_fastpack9_32(in + 128 * b, out + 9 * b); }
FL void k_packwm20(const uint32_t *in, __m128i *out, long nb) { for (long b = 0; b < nb; b++) __SIMD_fastpackwithoutmask20_32(in + 128 * b, out + 20 * b); }
FL __m128i k_unpackd1_6(M128 in, uint32_t *out, long nb) {
  __m128i o = _mm_set1_epi32(3);
  for (long b = 0; b < nb; b++) o = iunpack6(o, in + 6 * b, out + 128 * b);
  return o;
}
FL void k_packd1_10(const uint32_t *in, __m128i *out, long nb) {
  for (long b = 0; b < nb; b++) ipack10(_mm_loadu_si128((M128)(in + 128 * b) - 1), in + 128 * b, out + 10 * b);
}
FL void k_unpackfor8(M128 in, uint32_t *out, long nb) {
  __m128i o = _mm_set1_epi32(1000);
  for (long b = 0; b < nb; b++) iunpackFOR8(o, in + 8 * b, out + 128 * b);
}
AVX void k_avx_unpack7(const __m256i *in, uint32_t *out, long nb) { for (long b = 0; b < nb; b++) avxunpackblock7(in + 7 * b, out + 256 * b); }
AVX void k_avx_unpack12(const __m256i *in, uint32_t *out, long nb) { for (long b = 0; b < nb; b++) avxunpackblock12(in + 12 * b, out + 256 * b); }
AVX void k_avx_pack11(const uint32_t *in, __m256i *out, long nb) { for (long b = 0; b < nb; b++) avxpackblockmask11(in + 256 * b, out + 11 * b); }

// IN: 32-bit values below 2^20, increasing by small steps (for the d1 packer; the masked packers take any values) at offset 64
// (so that the d1 packer may read the 4 values before a block); for unpackers IN is read as packed bits.
static void prep(long n) {
  (void)n;
  uint32_t *v = (uint32_t *)(void *)IN, x = 1, acc = 0;
  for (int i = 0; i < 4096 + 16; i++) x = x * 1103515245u + 12345u, acc += (x >> 22) & 511, v[i] = acc & 0xFFFFF;
}
#define VIN ((const uint32_t *)(void *)IN + 16)
#define OUTV ((uint32_t *)(void *)OUT)
static void u5(long n) { k_unpack5((M128)IN, OUTV, n); SINK += OUT[7]; }
static void u13(long n) { k_unpack13((M128)IN, OUTV, n); SINK += OUT[7]; }
static void p9(long n) { k_pack9(VIN, (__m128i *)OUT, n); SINK += OUT[7]; }
static void p20(long n) { k_packwm20(VIN, (__m128i *)OUT, n); SINK += OUT[7]; }
static void ud6(long n) { __m128i o = k_unpackd1_6((M128)IN, OUTV, n); SINK += (uint32_t)_mm_cvtsi128_si32(o); }
static void pd10(long n) { k_packd1_10(VIN, (__m128i *)OUT, n); SINK += OUT[7]; }
static void uf8(long n) { k_unpackfor8((M128)IN, OUTV, n); SINK += OUT[7]; }
static void au7(long n) { k_avx_unpack7((const __m256i *)IN, OUTV, n); SINK += OUT[7]; }
static void au12(long n) { k_avx_unpack12((const __m256i *)IN, OUTV, n); SINK += OUT[7]; }
static void ap11(long n) { k_avx_pack11(VIN, (__m256i *)OUT, n); SINK += OUT[7]; }
const kernel KERNELS[] = {
  K("unpack_b5", "k_unpack5", 80, 512, 12, 24, prep, u5),
  K("unpack_b13", "k_unpack13", 208, 512, 12, 24, prep, u13),
  K("pack_b9", "k_pack9", 512, 144, 12, 24, prep, p9),
  K("pack_nomask_b20", "k_packwm20", 512, 320, 12, 24, prep, p20),
  K("unpack_d1_b6", "k_unpackd1_6", 96, 512, 12, 24, prep, ud6),
  K("pack_d1_b10", "k_packd1_10", 512, 160, 12, 24, prep, pd10),
  K("unpack_for_b8", "k_unpackfor8", 128, 512, 12, 24, prep, uf8),
  K("avx2_unpack_b7", "k_avx_unpack7", 224, 1024, 8, 16, prep, au7),
  K("avx2_unpack_b12", "k_avx_unpack12", 384, 1024, 8, 16, prep, au12),
  K("avx2_pack_b11", "k_avx_pack11", 1024, 352, 8, 16, prep, ap11),
};
NK(KERNELS);
