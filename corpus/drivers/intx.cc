/* SPDX-License-Identifier: MIT */ // intx (Apache-2.0): the word-array helpers behind intx's fixed-width uint<N> arithmetic, called with dynamic-extent spans of n
// 64-bit words (each in a NOINLINE wrapper; header-only). internal::add (x += y), internal::submul (r = x - y * m, the Knuth
// division's inner loop), shl / shr by 13 bits, internal::udivrem_by1 (division by one word via a 2-by-1 reciprocal: no div
// instruction) and internal::udivrem_by2 (division by two words via a 3-by-2 reciprocal). Not used: udivrem_knuth_normalized
// (in place on the numerator, which would have to be copied back each call), the uint<N> operators (fixed trip counts).
#include "harness.h"
#include <intx/intx.hpp>
#include <span>
using std::span;
#define KF extern "C" NOINLINE __attribute__((flatten))
KF bool k_add(uint64_t *x, const uint64_t *y, long n) { return intx::internal::add(x, span<const uint64_t>(y, n)); }
KF uint64_t k_submul(uint64_t *r, const uint64_t *x, const uint64_t *y, long n, uint64_t m) {
  return intx::internal::submul(r, x, span<const uint64_t>(y, n), m);
}
KF void k_shl(uint64_t *r, const uint64_t *x, long n) { intx::shl(span<uint64_t>(r, n + 1), span<const uint64_t>(x, n), 13); }
KF void k_shr(uint64_t *r, const uint64_t *x, long n) { intx::shr(span<uint64_t>(r, n), span<const uint64_t>(x, n), 13); }
KF uint64_t k_divrem1(uint64_t *q, const uint64_t *u, long n, uint64_t d) {
  return intx::internal::udivrem_by1(span<uint64_t>(q, n), span<const uint64_t>(u, n), d);
}
KF uint64_t k_divrem2(uint64_t *q, const uint64_t *u, long n, uint64_t d0, uint64_t d1) {
  intx::uint128 r = intx::internal::udivrem_by2(span<uint64_t>(q, n - 1), span<const uint64_t>(u, n), intx::uint128{d0, d1});
  return r[0] ^ r[1];
}

#define N2 512
static uint64_t *X() { return (uint64_t *)IN; }
static uint64_t *Y() { return (uint64_t *)IN + N2; }
static uint64_t *R() { return (uint64_t *)OUT; }
static void prep(long n) {
  uint64_t s = 0x9E3779B97F4A7C15u;
  for (int i = 0; i < 2 * N2; i++) s = s * 6364136223846793005u + 1442695040888963407u, X()[i] = s ^ (s >> 29);
}
static void radd(long n) { SINK += k_add(X(), Y(), n) + X()[n / 2]; }
static void rsubmul(long n) { SINK += k_submul(R(), X(), Y(), n, 0x9E3779B97F4A7C15u) + R()[n / 2]; }
static void rshl(long n) { k_shl(R(), X(), n); SINK += R()[n / 2]; }
static void rshr(long n) { k_shr(R(), X(), n); SINK += R()[n / 2]; }
static void rdiv1(long n) { SINK += k_divrem1(R(), X(), n, 0x0123456789ABCDEFu) + R()[n / 2]; }
static void rdiv2(long n) { SINK += k_divrem2(R(), X(), n, 0xFEDCBA9876543210u, 0x0123456789ABCDEFu) + R()[n / 2]; }
const kernel KERNELS[] = {
  K("add", "k_add", 16, 8, 256, 512, prep, radd),
  K("submul", "k_submul", 16, 8, 256, 512, prep, rsubmul),
  K("shl", "k_shl", 8, 8, 256, 512, prep, rshl),
  K("shr", "k_shr", 8, 8, 256, 512, prep, rshr),
  K("udivrem_by1", "k_divrem1", 8, 8, 256, 512, prep, rdiv1),
  K("udivrem_by2", "k_divrem2", 8, 8, 256, 512, prep, rdiv2),
};
NK(KERNELS);
