/* SPDX-License-Identifier: MIT */ // BitMagic (Apache-2.0): bit-block kernels of the SSE2/SSE4.2 (bmsse_util.h, bmsse4.h; BMSSE42OPT, 64-bit popcnt path) and
// AVX2 (bmavx2.h) back ends, called directly on array ranges [p, p + n) (the functions that take an end pointer; the build
// line adds -mavx2 -msse4.2 -mpopcnt to every file), plus two scalar array helpers of bmfunc.h. Header-only: the loops are
// inlined into the k_* functions. Units are bytes (kernels on bit blocks) or 32-bit words (min_delta, count_nz).
#include "harness.h"
#define BMSSE42OPT
#include "bmsse4.h"
#include "bmavx2.h"
#include "bmfunc.h"
#define V256(p) ((__m256i *)(p))
#define V128(p) ((__m128i *)(p))
extern "C" {
NOINLINE __attribute__((flatten)) unsigned k_avx2_bit_count(const unsigned char *a, long n) { return bm::avx2_bit_count(V256(a), V256(a + n)); }
NOINLINE __attribute__((flatten)) unsigned k_avx2_count_and(const unsigned char *a, const unsigned char *b, long n) {
  return bm::avx2_bit_count_and(V256(a), V256(a + n), V256(b));
}
NOINLINE __attribute__((flatten)) unsigned k_avx2_count_xor(const unsigned char *a, const unsigned char *b, long n) {
  return bm::avx2_bit_count_xor(V256(a), V256(a + n), V256(b));
}
NOINLINE __attribute__((flatten)) void k_avx2_xor_mask(unsigned char *d, const unsigned char *s, long n) { bm::avx2_xor_arr_2_mask(V256(d), V256(s), V256(s + n), 0x5a5a5a5au); }
NOINLINE __attribute__((flatten)) unsigned k_avx2_and_unal(unsigned char *d, const unsigned char *s, long n) { return bm::avx2_and_arr_unal(V256(d), V256(s), V256(s + n)); }
NOINLINE __attribute__((flatten)) bool k_avx2_or_unal(unsigned char *d, const unsigned char *s, long n) { return bm::avx2_or_arr_unal(V256(d), V256(s), V256(s + n)); }
NOINLINE __attribute__((flatten)) unsigned k_sse4_bit_count(const unsigned char *a, long n) { return bm::sse4_bit_count(V128(a), V128(a + n)); }
NOINLINE __attribute__((flatten)) unsigned k_sse4_count_xor(const unsigned char *a, const unsigned char *b, long n) {
  return bm::sse4_bit_count_op(V128(a), V128(a + n), V128(b), bm::sse2_xor);
}
NOINLINE __attribute__((flatten)) void k_sse2_andnot_mask(unsigned char *d, const unsigned char *s, long n) { bm::sse2_andnot_arr_2_mask(V128(d), V128(s), V128(s + n), 0x0f0f0f0fu); }
NOINLINE __attribute__((flatten)) unsigned k_min_delta_u32(const unsigned *a, long n) { return bm::min_delta_u32(a, (size_t)n); }
NOINLINE __attribute__((flatten)) size_t k_count_nz_u32(const unsigned *a, long n) { return bm::count_nz(a, (size_t)n); }
}
static void prep_sorted(long n) { unsigned *a = (unsigned *)AUX; for (long i = 0; i < n; i++) a[i] = (unsigned)(i * 7 + (i % 5)); }
static void prep_nz(long n) { unsigned *a = (unsigned *)AUX; for (long i = 0; i < n; i++) a[i] = (i % 3 == 0) ? 0 : (unsigned)i; }
static void r0(long n) { SINK += k_avx2_bit_count(IN, n); }
static void r1(long n) { SINK += k_avx2_count_and(IN, AUX, n); }
static void r2(long n) { SINK += k_avx2_count_xor(IN, AUX, n); }
static void r3(long n) { k_avx2_xor_mask(OUT, IN, n); }
static void r4(long n) { SINK += k_avx2_and_unal(OUT, IN + 4, n); }
static void r5(long n) { SINK += k_avx2_or_unal(OUT, IN + 4, n); }
static void r6(long n) { SINK += k_sse4_bit_count(IN, n); }
static void r7(long n) { SINK += k_sse4_count_xor(IN, AUX, n); }
static void r8(long n) { k_sse2_andnot_mask(OUT, IN, n); }
static void r9(long n) { SINK += k_min_delta_u32((unsigned *)AUX, n); }
static void r10(long n) { SINK += k_count_nz_u32((unsigned *)AUX, n); }
const kernel KERNELS[] = {
  K("avx2_bit_count", "k_avx2_bit_count", 1, 0, 8192, 16384, 0, r0),
  K("avx2_count_and", "k_avx2_count_and", 1, 0, 4096, 8192, 0, r1),
  K("avx2_count_xor", "k_avx2_count_xor", 1, 0, 4096, 8192, 0, r2),
  K("avx2_xor_mask", "k_avx2_xor_mask", 1, 1, 4096, 8192, 0, r3),
  K("avx2_and_unal", "k_avx2_and_unal", 1, 1, 4096, 8192, 0, r4),
  K("avx2_or_unal", "k_avx2_or_unal", 1, 1, 4096, 8192, 0, r5),
  K("sse4_bit_count", "k_sse4_bit_count", 1, 0, 8192, 16384, 0, r6),
  K("sse4_count_xor", "k_sse4_count_xor", 1, 0, 4096, 8192, 0, r7),
  K("sse2_andnot_mask", "k_sse2_andnot_mask", 1, 1, 4096, 8192, 0, r8),
  K("min_delta_u32", "k_min_delta_u32", 4, 0, 2048, 4096, prep_sorted, r9),
  K("count_nz_u32", "k_count_nz_u32", 4, 0, 2048, 4096, prep_nz, r10),
};
NK(KERNELS);
