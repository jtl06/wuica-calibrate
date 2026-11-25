/* SPDX-License-Identifier: MIT */ // quadsort (Unlicense): branchless merge sort, header-only (quadsort.h includes quadsort.c once per element type). The
// primitive instantiations (_int32/_uint32/_int64/_uint64: cmp is a macro, no comparison call) are called directly; the loops
// are inlined into the k_* functions:
//  parity_merge_*  parity_merge: the bidirectional branchless merge ("while (--left)" with head_branchless_merge and
//                  tail_branchless_merge) of two sorted halves of n/2 into OUT; the halves interleave (evens and odds).
//  reversal_*      quad_reversal: in-place reversal of n elements, two swaps per iteration (8/16-bit from the comparison-
//                  function instantiations, which do not compare in this function).
#include "harness.h"
#include "quadsort.h"
#define FL NOINLINE __attribute__((flatten))
FL void k_parity_merge_i32(int *d, int *s, long n) { parity_merge_int32(d, s, n / 2, n / 2, NULL); }
FL void k_parity_merge_i64(long long *d, long long *s, long n) { parity_merge_int64(d, s, n / 2, n / 2, NULL); }
FL void k_parity_merge_u64(unsigned long long *d, unsigned long long *s, long n) { parity_merge_uint64(d, s, n / 2, n / 2, NULL); }
FL void k_reversal_i8(char *a, long n) { quad_reversal8(a, a + n - 1); }
FL void k_reversal_i16(short *a, long n) { quad_reversal16(a, a + n - 1); }
FL void k_reversal_i32(int *a, long n) { quad_reversal_int32(a, a + n - 1); }
FL void k_reversal_i64(long long *a, long n) { quad_reversal_int64(a, a + n - 1); }

// merge input for size n: first half 0, 2, 4, ..., second half 1, 3, 5, ... (scaled); refilled when n changes (once per
// trial, absorbed by the warm-up calls)
#define FILL(T, M)                                                                                                            \
  static void fill_##T(long n) {                                                                                              \
    T *a = (T *)IN;                                                                                                           \
    for (long i = 0; i < n / 2; i++) a[i] = (T)(2 * i) * M, a[n / 2 + i] = (T)(2 * i + 1) * M;                                \
  }
typedef long long ll;
typedef unsigned long long ull;
FILL(int, 3)
FILL(ll, 1000003LL)
FILL(ull, 0x100000001ULL)
static long l0, l1, l2;
static void p0(long n) { fill_int(n), l0 = n; }
static void p1(long n) { fill_ll(n), l1 = n; }
static void p2(long n) { fill_ull(n), l2 = n; }
static void r0(long n) { if (n != l0) p0(n); k_parity_merge_i32((int *)OUT, (int *)IN, n); SINK += OUT[5]; }
static void r1(long n) { if (n != l1) p1(n); k_parity_merge_i64((long long *)OUT, (long long *)IN, n); SINK += OUT[5]; }
static void r2(long n) { if (n != l2) p2(n); k_parity_merge_u64((ull *)OUT, (ull *)IN, n); SINK += OUT[5]; }
static void prev(long n) { (void)n; for (long i = 0; i < 16384; i++) IN[i] = (unsigned char)(i * 7); }
static void r3(long n) { k_reversal_i8((char *)IN, n); SINK += IN[3]; }
static void r4(long n) { k_reversal_i16((short *)IN, n); SINK += IN[3]; }
static void r5(long n) { k_reversal_i32((int *)IN, n); SINK += IN[3]; }
static void r6(long n) { k_reversal_i64((long long *)IN, n); SINK += IN[3]; }
const kernel KERNELS[] = {
  K("parity_merge_i32", "k_parity_merge_i32", 4, 4, 1024, 2048, p0, r0),
  K("parity_merge_i64", "k_parity_merge_i64", 8, 8, 512, 1024, p1, r1),
  K("parity_merge_u64", "k_parity_merge_u64", 8, 8, 512, 1024, p2, r2),
  K("reversal_i8", "k_reversal_i8", 1, 0, 8192, 16384, prev, r3),
  K("reversal_i16", "k_reversal_i16", 2, 0, 4096, 8192, prev, r4),
  K("reversal_i32", "k_reversal_i32", 4, 0, 2048, 4096, prev, r5),
  K("reversal_i64", "k_reversal_i64", 8, 0, 1024, 2048, prev, r6),
};
NK(KERNELS);
