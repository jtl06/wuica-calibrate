/* SPDX-License-Identifier: MIT */ // x86-simd-sort (BSD-3-Clause): the AVX2 code paths (avx2_vector<T>), header-only, called directly (no CPU dispatch; the build
// line adds -mavx2 to every file, as the library's own build does for its AVX2 file). Kernels:
//  nearconst_*     get_pivot_near_constant on a constant array (what xss_qsort runs when its pivot sample is constant): scans
//                  the whole array for a value != the common value (vector compare + movemask, exit never taken), "sorted".
//  partition_*     partition / partition_unrolled with every element below the pivot (all go left; the array is rotated by a
//                  vector per call, the values stay below the pivot; the side-selection branch always picks the left side).
// flatten: the library's static helpers are inlined so that each loop is in its k_* function.
#include "harness.h"
#include "xss-common-includes.h"
#include "xss-common-qsort.h"
#include "xss-common-argsort.h"
#include "xss-common-keyvaluesort.hpp"
#include "avx2-32bit-qsort.hpp"
#include "avx2-64bit-qsort.hpp"
typedef avx2_vector<int32_t> vi32; typedef avx2_vector<float> vf32; typedef avx2_vector<int64_t> vi64;
typedef avx2_vector<double> vf64;
extern "C" {
NOINLINE __attribute__((flatten)) long k_nearconst_i32(int32_t *a, long n) { return get_pivot_near_constant<vi32, Comparator<vi32, false>, int32_t>(a, 7, 0, n - 1).pivot; }
NOINLINE __attribute__((flatten)) double k_nearconst_f64(double *a, long n) { return get_pivot_near_constant<vf64, Comparator<vf64, false>, double>(a, 7.5, 0, n - 1).pivot; }
NOINLINE __attribute__((flatten)) long k_partition_i32(int32_t *a, long n) {
  int32_t s = vi32::type_max(), b = vi32::type_min();
  return partition<vi32, Comparator<vi32, false>>(a, 0, n, 1 << 30, &s, &b) + s + b;
}
NOINLINE __attribute__((flatten)) long k_partition_unr_i32(int32_t *a, long n) {
  int32_t s = vi32::type_max(), b = vi32::type_min();
  return partition_unrolled<vi32, Comparator<vi32, false>, vi32::partition_unroll_factor>(a, 0, n, 1 << 30, &s, &b) + s + b;
}
NOINLINE __attribute__((flatten)) long k_partition_unr_f64(double *a, long n) {
  double s = vf64::type_max(), b = vf64::type_min();
  return partition_unrolled<vf64, Comparator<vf64, false>, vf64::partition_unroll_factor>(a, 0, n, 1e30, &s, &b) + (long)(s + b);
}
}
static void prep_i32(long n) { for (long i = 0; i < n; i++) ((int32_t *)IN)[i] = 7; for (long i = 0; i < n; i++) ((int32_t *)AUX)[i] = (int32_t)((i * 2654435761u) >> 8); }
static void prep_f64(long n) { for (long i = 0; i < n; i++) ((double *)IN)[i] = 7.5; for (long i = 0; i < n; i++) ((double *)AUX)[i] = 0.5 + (i % 97) * 0.25; }
static void r0(long n) { SINK += k_nearconst_i32((int32_t *)IN, n); }
static void r3(long n) { SINK += (uint64_t)k_nearconst_f64((double *)IN, n); }
static void r6(long n) { SINK += k_partition_i32((int32_t *)AUX, n); }
static void r7(long n) { SINK += k_partition_unr_i32((int32_t *)AUX, n); }
static void r8(long n) { SINK += k_partition_unr_f64((double *)AUX, n); }
const kernel KERNELS[] = {
  K("nearconst_i32", "k_nearconst_i32", 4, 0, 1024, 2048, prep_i32, r0),
  K("nearconst_f64", "k_nearconst_f64", 8, 0, 512, 1024, prep_f64, r3),
  K("partition_i32", "k_partition_i32", 4, 4, 1024, 2048, prep_i32, r6),
  K("partition_unr_i32", "k_partition_unr_i32", 4, 4, 1024, 2048, prep_i32, r7),
  K("partition_unr_f64", "k_partition_unr_f64", 8, 8, 512, 1024, prep_f64, r8),
};
NK(KERNELS);
