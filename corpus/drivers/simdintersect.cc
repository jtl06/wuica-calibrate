/* SPDX-License-Identifier: MIT */ // SIMDCompressionAndIntersection (Apache-2.0): sorted-list intersection (src/intersection.cpp), scalar integrated (delta)
// bit packing (src/integratedbitpacking.cpp) and the SIMD delta/prefix-sum helpers of include/deltatemplates.h. The sources
// are included so that each kernel's loop is flattened into its NOINLINE wrapper. intersection.cpp is compiled with
// target("sse4.2,popcnt") (its SSE code needs SSSE3/SSE4.1/POPCNT; deltatemplates.h too, for palignr); its AVX2 functions
// exist only in -march=x86-64-v3/v4 builds (v1_avx2 kernel only there). intersection.cpp's static IntersectionFactory map is constructed at start-up (unused).
//  hs_intersect_sse   highlyscalable_intersect_SIMD: branch-free 4x4 compare, shuffle-table store, popcnt advance (gcc
//                     turns one advance into a branch; the input makes it alternate).
//  v1_sse/v1_avx2     v1: the ADVANCE_RARE loop compares each "rare" value with 8 "freq" values. Input: freq[7] is above every
//                     rare value, so the loop runs over all rare values without advancing freq (exit taken once).
//  iunpack/ipack      __integratedfastunpackB / __integratedfastpackB (32 values per block, straight-line), looped over
//                     blocks with the previous block's last value as offset.
//  prefix_*/delta_*   SIMDDeltaProcessor<Helper, 8>::runPrefixSum (Delta2, DeltaM4) / runDelta (Delta2, DeltaM4, Delta1):
//                     one 8-value block per call, looped over the array (prefix sums forward, deltas backward, in place).
// The iunpack/ipack/prefix/delta loops are written in the driver around the library's block functions.
// Not taken (covered by the simdcomp/FastPFor/streamvbyte drivers or unsuitable): simdbitpacking/usimdbitpacking (same
// generated code as simdcomp), streamvbyte.c, delta.h (same loops as FastPFor's deltautil.h), RegularDeltaSIMD::PrefixSum (same
// intrinsics as FastPFor's fastinverseDelta2); scalar/match_scalar,
// lemire_highlyscalable, v3, SIMDgalloping, galloping (data-dependent branches); for.c (unpack through a function-pointer
// table per block); varintdecode.c / VarIntG8IU / varintgb (data-dependent table lookups and lengths).
#include "harness.h"
#include "common.h"
#include "intersection.h"
#include "integratedbitpacking.h"
#ifdef __clang__
#pragma clang attribute push(__attribute__((target("sse4.2,popcnt"))), apply_to = function)
#else
#pragma GCC push_options
#pragma GCC target("sse4.2,popcnt")
#endif
#include "intersection.cpp"
#include "deltatemplates.h"
#ifdef __clang__
#pragma clang attribute pop
#else
#pragma GCC pop_options
#endif
#include "integratedbitpacking.cpp"
using namespace SIMDCompressionLib;

#define FL NOINLINE __attribute__((flatten))
#define FLS NOINLINE __attribute__((flatten, target("sse4.2,popcnt")))
#define U32 uint32_t
template <class H> static inline __m128i rl_prefix(U32 *d, size_t n) {
  __m128i o = _mm_setzero_si128();
  for (size_t i = 0; i < n; i += 8) o = SIMDDeltaProcessor<H, 8>::runPrefixSum(o, d + i);
  return o;
}
template <class H> static inline void rl_delta(U32 *d, size_t n) {
  for (size_t i = n - 8; i > 0; i -= 8) SIMDDeltaProcessor<H, 8>::runDelta(_mm_loadu_si128((const __m128i *)(d + i - 4)), d + i);
  SIMDDeltaProcessor<H, 8>::runDelta(_mm_setzero_si128(), d);
}
extern "C" {
FLS size_t k_hs_intersect(const U32 *a, size_t na, const U32 *b, size_t nb, U32 *o) {
  return highlyscalable_intersect_SIMD(a, na, b, nb, o);
}
FLS size_t k_v1(const U32 *r, size_t nr, const U32 *f, size_t nf, U32 *o) { return v1(r, nr, f, nf, o); }
#ifdef __AVX2__
FLS size_t k_v1_avx2(const U32 *r, size_t nr, const U32 *f, size_t nf, U32 *o) { return v1_avx2(r, nr, f, nf, o); }
#endif
FL void k_iunpack5(const U32 *in, U32 *out, size_t nb) {
  U32 off = 7;
  for (size_t b = 0; b < nb; b++) __integratedfastunpack5(off, in + 5 * b, out + 32 * b), off = out[32 * b + 31];
}
FL void k_iunpack13(const U32 *in, U32 *out, size_t nb) {
  U32 off = 7;
  for (size_t b = 0; b < nb; b++) __integratedfastunpack13(off, in + 13 * b, out + 32 * b), off = out[32 * b + 31];
}
FL void k_ipack11(const U32 *in, U32 *out, size_t nb) {
  U32 off = in[0];
  for (size_t b = 0; b < nb; b++) __integratedfastpack11(off, in + 32 * b + 1, out + 11 * b), off = in[32 * b + 32];
}
FLS __m128i k_prefix_d2(U32 *d, size_t n) { return rl_prefix<CoarseDelta2SIMD>(d, n); }
FLS __m128i k_prefix_m4(U32 *d, size_t n) { return rl_prefix<Max4DeltaSIMD>(d, n); }
FLS void k_delta_d2(U32 *d, size_t n) { rl_delta<CoarseDelta2SIMD>(d, n); }
FLS void k_delta_m4(U32 *d, size_t n) { rl_delta<Max4DeltaSIMD>(d, n); }
FLS void k_delta_d1(U32 *d, size_t n) { rl_delta<RegularDeltaSIMD>(d, n); }
}

#define N2 2048
#define A ((U32 *)(void *)IN)
#define B (A + N2)
#define O ((U32 *)(void *)OUT)
static U32 lcg = 1;
static U32 rnd(void) { return lcg = lcg * 1103515245u + 12345u, lcg >> 16; }
// intersection: A sorted with random gaps 1-3, B = A + 1 (IN, 8 KiB each): about a third of the values are common, and the
// a_max/b_max comparison alternates (A advances, then B), so gcc's branch for it is predictable
static void prep_is(long n) {
  (void)n;
  U32 x = 0;
  lcg = 1;
  for (int i = 0; i < N2; i++) x += 1 + rnd() % 3, A[i] = x, B[i] = x + 1;
}
// v1: rare = A (sorted, below 2^24); freq = B: 0..6, 2^31, then 2^31 + i (only the first block's max matters)
static void prep_v1(long n) {
  (void)n;
  U32 x = 0;
  lcg = 2;
  for (int i = 0; i < N2; i++) x += 1 + rnd() % 3, A[i] = x;
  for (int i = 0; i < N2; i++) B[i] = i < 7 ? (U32)i : 0x80000000u + i;
}
// bit packing: IN holds packed bits (any) for the unpackers, increasing values with small gaps for the packer
static void prep_bp(long n) {
  (void)n;
  U32 x = 0;
  lcg = 3;
  for (int i = 0; i < 4160; i++) x += rnd() % 1000, A[i] = x;
}
static void prep_d(long n) {
  (void)n;
  lcg = 4;
  for (int i = 0; i < N2; i++) O[i] = rnd();
}
static void is(long n) { SINK += k_hs_intersect(A, n, B, n, O); }
static void r1(long n) { SINK += k_v1(A, n, B, n, O); }
#ifdef __AVX2__
static void r1a(long n) { SINK += k_v1_avx2(A, n, B, n, O); }
#endif
static void u5(long n) { k_iunpack5(A, O, n); SINK += O[7]; }
static void u13(long n) { k_iunpack13(A, O, n); SINK += O[7]; }
static void p11(long n) { k_ipack11(A, O, n); SINK += O[7]; }
static void pd2(long n) { SINK += (U32)_mm_cvtsi128_si32(k_prefix_d2(O, n)); }
static void pm4(long n) { SINK += (U32)_mm_cvtsi128_si32(k_prefix_m4(O, n)); }
static void dd2(long n) { k_delta_d2(O, n); SINK += O[3]; }
static void dm4(long n) { k_delta_m4(O, n); SINK += O[3]; }
static void dd1(long n) { k_delta_d1(O, n); SINK += O[3]; }
const kernel KERNELS[] = {
  K("hs_intersect_sse", "k_hs_intersect", 8, 0, 1024, 2048, prep_is, is),
  K("v1_sse", "k_v1", 4, 0, 1024, 2048, prep_v1, r1),
#ifdef __AVX2__
  K("v1_avx2", "k_v1_avx2", 4, 0, 1024, 2048, prep_v1, r1a),
#endif
  K("iunpack_b5", "k_iunpack5", 20, 128, 64, 128, prep_bp, u5),
  K("iunpack_b13", "k_iunpack13", 52, 128, 64, 128, prep_bp, u13),
  K("ipack_b11", "k_ipack11", 128, 44, 64, 128, prep_bp, p11),
  K("prefix_delta2", "k_prefix_d2", 4, 4, 1024, 2048, prep_d, pd2),
  K("prefix_deltam4", "k_prefix_m4", 4, 4, 1024, 2048, prep_d, pm4),
  K("delta_delta2", "k_delta_d2", 4, 4, 1024, 2048, prep_d, dd2),
  K("delta_deltam4", "k_delta_m4", 4, 4, 1024, 2048, prep_d, dm4),
  K("delta_delta1", "k_delta_d1", 4, 4, 1024, 2048, prep_d, dd1),
};
NK(KERNELS);
