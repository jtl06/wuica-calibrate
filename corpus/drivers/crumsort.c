/* SPDX-License-Identifier: MIT */ // crumsort (Unlicense): branchless in-place quicksort, header-only (crumsort.h includes quadsort.c and crumsort.c once per
// element type); primitive instantiations (cmp is a macro) called directly.
//  default_* / reverse_*  fulcrum_default_partition / fulcrum_reverse_partition: the in-place fulcrum partition of n elements
//                         of IN (16 elements per step from the left or the right end; "ptl[m] = ptr[m] = *pta++; m += val").
//                         Every element is on the "left" side of the pivot, so the fulcrum's side choice follows the same
//                         path on every call whatever the permutation left by the previous call (in place, no restore).
//                         Loop shape depends on the build: the -O3 builds (gcc and clang) unroll the 16-element step, so the
//                         hot loop is one 124-128 instruction block with two rarely taken exits; the -O2 builds (gcc-O2,
//                         gcc-O2-v3, clang-O2, clang-O2-v3) keep a 16-trip inner loop nested in the outer loop (do not use
//                         those builds as one-block kernels).
#include "harness.h"
#include "crumsort.h"
#define FL NOINLINE __attribute__((flatten))
typedef long long ll;
typedef unsigned long long ull;
FL long k_default_i32(int *a, int *sw, int *piv, long n) { return fulcrum_default_partition_int32(a, sw, a, piv, 64, n, NULL); }
FL long k_default_u64(ull *a, ull *sw, ull *piv, long n) { return fulcrum_default_partition_uint64(a, sw, a, piv, 64, n, NULL); }
FL long k_reverse_u32(unsigned *a, unsigned *sw, unsigned *piv, long n) { return fulcrum_reverse_partition_uint32(a, sw, a, piv, 64, n, NULL); }
FL long k_reverse_i64(ll *a, ll *sw, ll *piv, long n) { return fulcrum_reverse_partition_int64(a, sw, a, piv, 64, n, NULL); }
// default: elements <= pivot; reverse: elements < pivot
static int piv_i = 1 << 30;
static ull piv_ul = ~0ULL;
static unsigned piv_u = ~0u;
static ll piv_l = 1LL << 62;
static void p_i(long n) { int *a = (int *)IN; for (long i = 0; i < n; i++) a[i] = (int)(i * 2654435761u % 1000003) - 500000; }
static void p_ul(long n) { ull *a = (ull *)IN; for (long i = 0; i < n; i++) a[i] = (ull)i * 0x9E3779B97F4A7C15ULL >> 1; }
static void p_u(long n) { unsigned *a = (unsigned *)IN; for (long i = 0; i < n; i++) a[i] = (unsigned)(i * 2654435761u) >> 1; }
static void p_l(long n) { ll *a = (ll *)IN; for (long i = 0; i < n; i++) a[i] = (ll)((ull)i * 0x9E3779B97F4A7C15ULL >> 2) - (1LL << 60); }
static void r_i(long n) { SINK += k_default_i32((int *)IN, (int *)AUX, &piv_i, n); }
static void r_ul(long n) { SINK += k_default_u64((ull *)IN, (ull *)AUX, &piv_ul, n); }
static void r_u(long n) { SINK += k_reverse_u32((unsigned *)IN, (unsigned *)AUX, &piv_u, n); }
static void r_l(long n) { SINK += k_reverse_i64((ll *)IN, (ll *)AUX, &piv_l, n); }
const kernel KERNELS[] = {
  K("default_i32", "k_default_i32", 4, 0, 2048, 4096, p_i, r_i),
  K("default_u64", "k_default_u64", 8, 0, 1024, 2048, p_ul, r_ul),
  K("reverse_u32", "k_reverse_u32", 4, 0, 2048, 4096, p_u, r_u),
  K("reverse_i64", "k_reverse_i64", 8, 0, 1024, 2048, p_l, r_l),
};
NK(KERNELS);
