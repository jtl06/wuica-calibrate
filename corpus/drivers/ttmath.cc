/* SPDX-License-Identifier: MIT */ // TTMath (BSD-3-Clause; the copy vendored in Firebird's extern/ttmath): UInt<>::AddVector / SubVector, the only TTMath word loops
// with a run-time length (used by its Karatsuba multiplication), on n 64-bit words. Two builds of the same functions: the x86-64
// GCC inline-assembly version (adc/sbb loop with inc/dec counters; the same instructions under every compiler) and the portable
// TTMATH_NOASM version (AddTwoWords / SubTwoWords with carry tests). The header is included twice: first with TTMATH_NOASM and
// the namespace renamed to ttmath_noasm, then normally. Not used: the UInt<N> operations (Add, Sub, Rcl, Mul, Div...: trip count
// fixed by the template size N).
// Inputs: a in [2^62, 2^63), b < 2^62 per word, so no word produces a carry or borrow: gcc compiles AddTwoWords / SubTwoWords
// with a branch on the incoming carry, which then always goes the same way (random words would make it data-dependent).
#include "harness.h"
#define TTMATH_NOASM
#define ttmath ttmath_noasm
#include "ttmathuint.h"
#undef ttmath
#undef TTMATH_NOASM
#undef headerfilettmathuint
#undef headerfilettmathtypes
#undef headerfilettmathmisc
#undef headerfilettmathuint_noasm
#undef headerfilettmathuint_x86_64
#undef headerfilettmathuint_x86
#include "ttmathuint.h"
#ifdef TTMATH_NOASM
#error "expected the assembly version for the second include"
#endif

#define KF extern "C" NOINLINE
typedef ttmath::uint W;
KF W k_add_asm(const W *a, const W *b, W *r, long n) { return ttmath::UInt<1>::AddVector(a, b, n, n, r); }
KF W k_sub_asm(const W *a, const W *b, W *r, long n) { return ttmath::UInt<1>::SubVector(a, b, n, n, r); }
KF W k_add_noasm(const W *a, const W *b, W *r, long n) { return ttmath_noasm::UInt<1>::AddVector(a, b, n, n, r); }
KF W k_sub_noasm(const W *a, const W *b, W *r, long n) { return ttmath_noasm::UInt<1>::SubVector(a, b, n, n, r); }

#define N2 512
static W *A() { return (W *)IN; }
static W *B() { return (W *)IN + N2; }
static W *R() { return (W *)OUT; }
static void prep(long n) {
  uint64_t s = 0x9E3779B97F4A7C15u;
  for (int i = 0; i < N2; i++) {
    s = s * 6364136223846793005u + 1442695040888963407u, A()[i] = ((s ^ (s >> 29)) | (W)1 << 62) & ~((W)1 << 63);
    s = s * 6364136223846793005u + 1442695040888963407u, B()[i] = (s ^ (s >> 29)) & ~((W)3 << 62);
  }
}
static void radd(long n) { SINK += k_add_asm(A(), B(), R(), n) + R()[n / 2]; }
static void rsub(long n) { SINK += k_sub_asm(A(), B(), R(), n) + R()[n / 2]; }
static void raddn(long n) { SINK += k_add_noasm(A(), B(), R(), n) + R()[n / 2]; }
static void rsubn(long n) { SINK += k_sub_noasm(A(), B(), R(), n) + R()[n / 2]; }
const kernel KERNELS[] = {
  K("addvector_asm", "k_add_asm", 16, 8, 256, 512, prep, radd),
  K("subvector_asm", "k_sub_asm", 16, 8, 256, 512, prep, rsub),
  K("addvector_noasm", "k_add_noasm", 16, 8, 256, 512, prep, raddn),
  K("subvector_noasm", "k_sub_noasm", 16, 8, 256, 512, prep, rsubn),
};
NK(KERNELS);
