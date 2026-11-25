/* SPDX-License-Identifier: MIT */ // Boost.Sort (BSL-1.0): header-only; the boost/ headers it needs from other Boost libraries are minimal stand-ins in
// cfg/boostsort. Only Boost.Sort's own detail functions are called (its pdqsort is the orlp/pdqsort code, already in the set);
// the loops are inlined into the k_* functions:
//  extremes_sorted_i32  spreadsort::detail::is_sorted_or_find_extremes (integer, operator<) on sorted data: the
//                       "while (!(*(current + 1) < *current))" scan to the end (returns true).
//  extremes_minmax_u64  the same function with the first pair out of order: the min/max loop over the rest (increasing data,
//                       so "*max < *current" always holds).
//  extremes_float_f32 / _f64  spreadsort's float version (cast_float_iter to a same-size integer, sorted &= ..., integer
//                       min/max) on increasing data.
//  merge_i32 / merge_f64  common::util::merge of two interleaving sorted halves (n/2 each) into OUT ("! comp ? *buf1++ :
//                       *buf2++"). clang builds only: clang selects with cmov (one block, two exits); gcc makes a two-path
//                       loop whose branch alternates every element (checked in all 11 configurations).
//  insert_sort_u64      insert_sort on sorted data: the outer loop, the shifting loop exits at once.
//  is_rev_sorted_f32    common::is_reverse_stable_sorted_forward on decreasing data.
#include "harness.h"
#include <boost/sort/spreadsort/detail/float_sort.hpp>
#include <boost/sort/common/util/merge.hpp>
#include <boost/sort/insert_sort/insert_sort.hpp>
#include <boost/sort/common/sort_basic.hpp>
#include <functional>
namespace sd = boost::sort::spreadsort::detail;
namespace cu = boost::sort::common::util;
typedef unsigned long long ull;
#define FL NOINLINE __attribute__((flatten))
extern "C" {
FL long k_extremes_sorted_i32(int *a, long n) { int *mx, *mn; return sd::is_sorted_or_find_extremes(a, a + n, mx, mn) + (mx - mn); }
FL long k_extremes_minmax_u64(ull *a, long n) { ull *mx, *mn; return sd::is_sorted_or_find_extremes(a, a + n, mx, mn) + (mx - mn); }
FL long k_extremes_float_f32(float *a, long n) {
  int32_t mx, mn;
  return sd::is_sorted_or_find_extremes<float *, int32_t>(a, a + n, mx, mn) + mx - mn;
}
FL long k_extremes_float_f64(double *a, long n) {
  int64_t mx, mn;
  return sd::is_sorted_or_find_extremes<double *, int64_t>(a, a + n, mx, mn) + mx - mn;
}
FL int *k_merge_i32(int *s, int *d, long n) { return cu::merge(s, s + n / 2, s + n / 2, s + n, d, std::less<int>()); }
FL double *k_merge_f64(double *s, double *d, long n) { return cu::merge(s, s + n / 2, s + n / 2, s + n, d, std::less<double>()); }
FL void k_insert_sort_u64(ull *a, long n) { boost::sort::insert_sort(a, a + n, std::less<ull>()); }
FL float *k_is_rev_sorted_f32(float *a, long n) { return boost::sort::common::is_reverse_stable_sorted_forward(a, a + n, std::less<float>()); }
}
static void p_sorted_i32(long n) { int *a = (int *)IN; for (long i = 0; i < n; i++) a[i] = (int)(i * 5) - 7000 + (int)(i % 3); }
static void p_mm_u64(long n) { ull *a = (ull *)IN; for (long i = 0; i < n; i++) a[i] = 1000 + (ull)i * 1000003ULL + (i % 7); a[0] = a[1] + 1; }
static void p_f32(long n) { float *a = (float *)IN; for (long i = 0; i < n; i++) a[i] = 0.001f * (float)i + 1.0f; }
static void p_f64(long n) { double *a = (double *)IN; for (long i = 0; i < n; i++) a[i] = 1e-3 * (double)i + 1.0; }
static void p_ins_u64(long n) { ull *a = (ull *)IN; for (long i = 0; i < n; i++) a[i] = (ull)i * 0x10001ULL + 5; }
static void p_rev_f32(long n) { float *a = (float *)IN; for (long i = 0; i < n; i++) a[i] = 1000.0f - 0.25f * (float)i; }
// merge input for size n: halves 0, 2, 4, ... and 1, 3, 5, ...; refilled when n changes (once per trial, absorbed by the
// warm-up calls)
static long lm0, lm1;
static void p_m_i32(long n) { int *a = (int *)IN; for (long i = 0; i < n / 2; i++) a[i] = (int)(6 * i), a[n / 2 + i] = (int)(6 * i + 3); lm0 = n; }
static void p_m_f64(long n) { double *a = (double *)IN; for (long i = 0; i < n / 2; i++) a[i] = 0.5 * i, a[n / 2 + i] = 0.5 * i + 0.25; lm1 = n; }
static void r0(long n) { SINK += k_extremes_sorted_i32((int *)IN, n); }
static void r1(long n) { SINK += k_extremes_minmax_u64((ull *)IN, n); }
static void r2(long n) { SINK += k_extremes_float_f32((float *)IN, n); }
static void r3(long n) { SINK += k_extremes_float_f64((double *)IN, n); }
static void r4(long n) { if (n != lm0) p_m_i32(n); SINK += k_merge_i32((int *)IN, (int *)OUT, n) - (int *)OUT; }
static void r5(long n) { if (n != lm1) p_m_f64(n); SINK += k_merge_f64((double *)IN, (double *)OUT, n) - (double *)OUT; }
static void r6(long n) { k_insert_sort_u64((ull *)IN, n); SINK += IN[9]; }
static void r7(long n) { SINK += k_is_rev_sorted_f32((float *)IN, n) - (float *)IN; }
const kernel KERNELS[] = {
  K("extremes_sorted_i32", "k_extremes_sorted_i32", 4, 0, 2048, 4096, p_sorted_i32, r0),
  K("extremes_minmax_u64", "k_extremes_minmax_u64", 8, 0, 1024, 2048, p_mm_u64, r1),
  K("extremes_float_f32", "k_extremes_float_f32", 4, 0, 2048, 4096, p_f32, r2),
  K("extremes_float_f64", "k_extremes_float_f64", 8, 0, 1024, 2048, p_f64, r3),
#ifdef __clang__
  K("merge_i32", "k_merge_i32", 4, 4, 1024, 2048, p_m_i32, r4),
  K("merge_f64", "k_merge_f64", 8, 8, 512, 1024, p_m_f64, r5),
#endif
  K("insert_sort_u64", "k_insert_sort_u64", 8, 0, 1024, 2048, p_ins_u64, r6),
  K("is_rev_sorted_f32", "k_is_rev_sorted_f32", 4, 0, 2048, 4096, p_rev_f32, r7),
};
NK(KERNELS);
