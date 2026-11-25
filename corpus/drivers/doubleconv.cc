/* SPDX-License-Identifier: MIT */ // double-conversion (BSD-3-Clause): the Bignum loops (bignum.cc, 28-bit bigits in uint32, at most kBigitCapacity = 128 bigits)
// whose trip count is the number of bigits. Not used: BigitsShiftLeft (vectorized by clang -O3, too few bigits for its stride),
// StringToDouble's leading-zero loops (gcc -O2 never inlines Advance: a call per character; clang inlines it
// only in the integer-part loop), ToHexString (7-trip inner loop),
// AssignDecimalString and Square (nested loops), AssignHexString (taken branch every 7 characters). The driver sets the bignums' bigits
// directly (private members made public in this translation unit only) and resets used_bigits_ / the top bigit after each
// mutating call, O(1), so the values stay n bigits long; the top bigits are pinned before each call so that
// the carry/borrow tails after the loops run a fixed number of times (mul: 1 or 2 appended bigits, add/sub: none). Units: bigits (4 bytes); n2 <= 96 for the operations that may append a
// bigit, 128 for Compare/PlusCompare; 64 for AddBignum and SubtractTimes. These loops are short: on Zen 3 the loop exit is
// sometimes predicted at the smaller size only (dmiss = 1 per call in some configurations). Compare/PlusCompare see equal operands (no early exit); DivideModuloIntBignum runs
// one SubtractTimes pass (quotient estimate 15, then the early return; never inlined, in gcc -O3 its loop
// is in the clone SubtractTimes.part.0; at gcc -O2 the multiply loops are in MultiplyByUInt32/64.part.0).
#include "harness.h"
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cassert>
#include <climits>
#define private public
#include "double-conversion/bignum.h"
#undef private
using double_conversion::Bignum;
static Bignum A, B, C;
static const uint32_t M = (1u << 28) - 1;
static uint64_t st = 0x9E3779B97F4A7C15u;
static uint32_t rnd() { st = st * 6364136223846793005u + 1442695040888963407u; return (uint32_t)(st >> 36); }
static void set(Bignum &x, long n, uint32_t mask) {
  for (long i = 0; i < n; i++) x.bigits_buffer_[i] = rnd() & mask;
  x.bigits_buffer_[n - 1] |= 1u << 20;
  x.used_bigits_ = (int16_t)n, x.exponent_ = 0;
}
static void prep_rand(long n) { st = 0x9E3779B97F4A7C15u; set(A, n, M), set(B, n, M); }
static void prep_eq(long n) { st = 0x9E3779B97F4A7C15u; set(A, n, M); for (long i = 0; i < n; i++) B.bigits_buffer_[i] = A.bigits_buffer_[i]; B.used_bigits_ = A.used_bigits_, B.exponent_ = 0; }
static void prep_plus(long n) {  // c = a + b bigit by bigit, without carries
  st = 0x9E3779B97F4A7C15u;
  set(A, n, M >> 1), set(B, n, M >> 1);
  for (long i = 0; i < n; i++) C.bigits_buffer_[i] = A.bigits_buffer_[i] + B.bigits_buffer_[i];
  C.used_bigits_ = (int16_t)n, C.exponent_ = 0;
}
static void use(long n) { A.used_bigits_ = B.used_bigits_ = C.used_bigits_ = (int16_t)n; }
static void r_cmp(long n) { use(n); SINK += Bignum::Compare(A, B) + 2; }
static void r_pcmp(long n) { use(n); SINK += Bignum::PlusCompare(A, B, C) + 2; }
static void r_mul32(long n) { use(n); A.bigits_buffer_[n - 1] = 1; A.MultiplyByUInt32(0x9E3779B1u); A.used_bigits_ = (int16_t)n; SINK += A.bigits_buffer_[0]; }
static void r_mul64(long n) { use(n); A.bigits_buffer_[n - 1] = 1; A.MultiplyByUInt64(0x9E3779B97F4A7C15u); A.used_bigits_ = (int16_t)n; SINK += A.bigits_buffer_[0]; }
static void r_add(long n) { use(n); A.bigits_buffer_[n - 1] = B.bigits_buffer_[n - 1] = 1; A.AddBignum(B); A.used_bigits_ = (int16_t)n; SINK += A.bigits_buffer_[0]; }
static void r_sub(long n) {
  use(n); A.bigits_buffer_[n - 1] = M, B.bigits_buffer_[n - 1] = 1;
  A.SubtractBignum(B); A.used_bigits_ = (int16_t)n; SINK += A.bigits_buffer_[0];
}
static void r_div(long n) {
  use(n); A.bigits_buffer_[n - 1] = M, B.bigits_buffer_[n - 1] = 1u << 24;
  SINK += A.DivideModuloIntBignum(B) + A.bigits_buffer_[0];
}
#define BN(s) "_ZN17double_conversion6Bignum" s
const kernel KERNELS[] = {
  K("bignum_compare", BN("7CompareERKS0_S2_"), 4, 0, 64, 128, prep_eq, r_cmp),
  K("bignum_plus_compare", BN("11PlusCompareERKS0_S2_S2_"), 4, 0, 64, 128, prep_plus, r_pcmp),
  K("bignum_mul_u32", BN("16MultiplyByUInt32Ej"), 4, 4, 48, 96, prep_rand, r_mul32),
  K("bignum_mul_u64", BN("16MultiplyByUInt64Em"), 4, 4, 48, 96, prep_rand, r_mul64),
  K("bignum_add", BN("9AddBignumERKS0_"), 4, 4, 32, 64, prep_rand, r_add),
  K("bignum_sub", BN("14SubtractBignumERKS0_"), 4, 4, 48, 96, prep_rand, r_sub),
  K("bignum_divmod_subtract_times", BN("13SubtractTimesERKS0_i"), 4, 4, 32, 64, prep_rand, r_div),
};
NK(KERNELS);
