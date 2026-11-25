/* SPDX-License-Identifier: MIT */ // pdqsort (Zlib): pattern-defeating quicksort, header-only; pdqsort_detail building blocks called on controlled input, the
// loops inlined into the k_* functions:
//  partial_ins_*     partial_insertion_sort on sorted data: the "already in place" check loop (shift branch and limit exit
//                    never taken).
//  scan_left_i32     partition_left with every element greater than the pivot: the "while (comp(pivot, *--last))" scan runs
//                    over the whole array, nothing moves.
//  scan_right_u64    partition_right_branchless with every element below the pivot but a sentinel at the end: the
//                    "while (comp(*++first, pivot))" scan, then "already partitioned"; run() restores the two moved elements.
#include "harness.h"
#include "pdqsort.h"
#include <functional>
using namespace pdqsort_detail;
extern "C" {
NOINLINE __attribute__((flatten)) long k_partial_ins_i32(int32_t *a, long n) { return partial_insertion_sort(a, a + n, std::less<int32_t>()); }
NOINLINE __attribute__((flatten)) long k_partial_ins_f64(double *a, long n) { return partial_insertion_sort(a, a + n, std::less<double>()); }
NOINLINE __attribute__((flatten)) long k_scan_left_i32(int32_t *a, long n) { return partition_left(a, a + n, std::less<int32_t>()) - a; }
NOINLINE __attribute__((flatten)) long k_scan_right_u64(uint64_t *a, long n) {
  return partition_right_branchless(a, a + n, std::less<uint64_t>()).first - a;
}
}
static void prep_ins(long n) {
  int32_t *a = (int32_t *)IN;
  for (long i = 0; i < n; i++) a[i] = (int32_t)(i * 3);
}
static void prep_pins(long n) {
  double *a = (double *)IN;
  for (long i = 0; i < n; i++) a[i] = 0.5 * i;
}
static void prep_left(long n) {
  int32_t *a = (int32_t *)IN;
  a[0] = 100;
  for (long i = 1; i < n; i++) a[i] = 1000 + (int32_t)(i % 777);
}
static void set_right(long n) { uint64_t *a = (uint64_t *)IN; a[0] = 1000; a[n - 2] = 3; a[n - 1] = 5000; }
static void prep_right(long n) {
  uint64_t *a = (uint64_t *)IN;
  for (long i = 1; i < 2048; i++) a[i] = i % 991;
  (void)n;
}
// the sentinels depend on n: when the size changes (once per trial, absorbed by the warm-up calls), refill the whole array
static long last_r;
static void r0(long n) { SINK += k_partial_ins_i32((int32_t *)IN, n); }
static void r1(long n) { SINK += k_partial_ins_f64((double *)IN, n); }
static void r2(long n) { SINK += k_scan_left_i32((int32_t *)IN, n); }
static void r3(long n) { if (n != last_r) prep_right(0), last_r = n; set_right(n); SINK += k_scan_right_u64((uint64_t *)IN, n); }
const kernel KERNELS[] = {
  K("partial_ins_i32", "k_partial_ins_i32", 4, 0, 2048, 4096, prep_ins, r0),
  K("partial_ins_f64", "k_partial_ins_f64", 8, 0, 1024, 2048, prep_pins, r1),
  K("scan_left_i32", "k_scan_left_i32", 4, 0, 2048, 4096, prep_left, r2),
  K("scan_right_u64", "k_scan_right_u64", 8, 0, 1024, 2048, prep_right, r3),
};
NK(KERNELS);
