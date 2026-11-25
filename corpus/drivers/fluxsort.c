/* SPDX-License-Identifier: MIT */ // fluxsort (Unlicense): branchless stable quicksort, header-only (fluxsort.h includes quadsort.c and fluxsort.c once per
// element type). The primitive instantiations (_int32/_uint32/_int64/_uint64: cmp is a macro, no comparison call) are called
// directly; one more instantiation for double is made in cfg/fluxsort/flux_f64.h the same way the header makes the integer ones (VAR, FUNC, cmp).
//  partition_*  flux_default_partition: the 8x unrolled branchless partition of n elements from IN around a pivot (gcc:
//               "swap[-m] = array[m] = *ptx++; m += val"; clang: pointer select) into OUT (<= pivot) and AUX (> pivot).
//               Input alternates below/above the pivot, so the run check never fires and the function returns after the
//               loop (and a pointer-select compiled as a branch would be predictable).
#include "harness.h"
#include "fluxsort.h"
#include "flux_f64.h"
#define FL NOINLINE __attribute__((flatten))
typedef long long ll;
typedef unsigned long long ull;
#define KF(T, S) \
  FL long k_partition_##S(T *in, T *out, T *aux, T *piv, long n) { return flux_default_partition_##S(out, aux, in, piv, n, NULL); }
KF(int, int32)
KF(unsigned, uint32)
KF(ll, int64)
KF(ull, uint64)
KF(double, f64)
static int piv_i = 1 << 20;
static unsigned piv_u = 3u << 30;
static ll piv_l = 1LL << 40;
static ull piv_ul = 9ULL << 60;
static double piv_d = 0.5;
static void p_i(long n) { int *a = (int *)IN; for (long i = 0; i < n; i++) a[i] = (i & 1) ? piv_i + 1 + (int)(i * 53 % 99991) : (int)(i * 37 % 99991) - 5000; }
static void p_u(long n) { unsigned *a = (unsigned *)IN; for (long i = 0; i < n; i++) a[i] = (i & 1) ? piv_u + 1 + (unsigned)(i * 7919) : (unsigned)(i * 104729); }
static void p_l(long n) { ll *a = (ll *)IN; for (long i = 0; i < n; i++) a[i] = (i & 1) ? piv_l + 1 + i * 1000003LL : -(ll)(i * 7919) + 77; }
static void p_ul(long n) { ull *a = (ull *)IN; for (long i = 0; i < n; i++) a[i] = (i & 1) ? piv_ul + 1 + (ull)i * 0x9E3779B9ULL : (ull)i * 0x7F4A7C15ULL; }
static void p_d(long n) { double *a = (double *)IN; for (long i = 0; i < n; i++) a[i] = (i & 1) ? 0.75 + (i % 97) * 0.001 : 0.25 - (i % 89) * 0.001; }
static void r_i(long n) { SINK += k_partition_int32((int *)IN, (int *)OUT, (int *)AUX, &piv_i, n); }
static void r_u(long n) { SINK += k_partition_uint32((unsigned *)IN, (unsigned *)OUT, (unsigned *)AUX, &piv_u, n); }
static void r_l(long n) { SINK += k_partition_int64((ll *)IN, (ll *)OUT, (ll *)AUX, &piv_l, n); }
static void r_ul(long n) { SINK += k_partition_uint64((ull *)IN, (ull *)OUT, (ull *)AUX, &piv_ul, n); }
static void r_d(long n) { SINK += k_partition_f64((double *)IN, (double *)OUT, (double *)AUX, &piv_d, n); }
const kernel KERNELS[] = {
  K("partition_i32", "k_partition_int32", 4, 4, 1024, 2048, p_i, r_i),
  K("partition_u32", "k_partition_uint32", 4, 4, 1024, 2048, p_u, r_u),
  K("partition_i64", "k_partition_int64", 8, 8, 512, 1024, p_l, r_l),
  K("partition_u64", "k_partition_uint64", 8, 8, 512, 1024, p_ul, r_ul),
  K("partition_f64", "k_partition_f64", 8, 8, 512, 1024, p_d, r_d),
};
NK(KERNELS);
