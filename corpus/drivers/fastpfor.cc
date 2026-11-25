/* SPDX-License-Identifier: MIT */ // FastPFor (Apache-2.0): the delta coding and prefix-sum loops of deltautil.h (class Delta; scalar and SSE2), header-only.
// Tried and dropped: VByte/VariableByte (several taken branches per value), the scalar bit packing of src/bitpacking.cpp (its
// Unroller templates are not fully inlined by clang, and gcc -O2 keeps __fastunpack4/8/16's nested constant-trip loops).
// Each kernel's loop is flattened into a NOINLINE wrapper. The delta kernels work in place on OUT.
#include "harness.h"
#include "common.h"
// ztimer.h (included by deltautil.h) opens namespace FastPForLib only under _WIN32 but always closes it: open it here
namespace FastPForLib {
#include "ztimer.h"
#include "deltautil.h"
using namespace FastPForLib;
#define FL NOINLINE __attribute__((flatten))
#define U32 uint32_t
extern "C" {
FL void k_delta(U32 *d, size_t n) { Delta::delta(d, n); }
FL void k_fast_delta(U32 *d, size_t n) { Delta::fastDelta(d, n); }
FL void k_delta_simd(U32 *d, size_t n) { Delta::deltaSIMD(d, n); }
FL void k_inv_delta_simd(U32 *d, size_t n) { Delta::inverseDeltaSIMD(d, n); }
FL void k_fast_inv_delta(U32 *d, size_t n) { Delta::fastinverseDelta(d, n); }
FL void k_fast_inv_delta2(U32 *d, size_t n) { Delta::fastinverseDelta2(d, n); }
FL void k_inv_delta(U32 *d, size_t n) { Delta::inverseDelta(d, n); }
}

// OUT: delta data (in place)
static void prep(long n) {
  (void)n;
  U32 x = 7, *o = (U32 *)(void *)OUT;
  for (int i = 0; i < 4096; i++) {
    x = x * 1103515245u + 12345u;
    o[i] = x >> 8;
  }
}
#define O ((U32 *)(void *)OUT)
static void dl(long n) { k_delta(O, n); SINK += O[3]; }
static void fd(long n) { k_fast_delta(O, n); SINK += O[3]; }
static void ds(long n) { k_delta_simd(O, n); SINK += O[3]; }
static void ids(long n) { k_inv_delta_simd(O, n); SINK += O[3]; }
static void fid(long n) { k_fast_inv_delta(O, n); SINK += O[3]; }
static void fid2(long n) { k_fast_inv_delta2(O, n); SINK += O[3]; }
static void id(long n) { k_inv_delta(O, n); SINK += O[3]; }
const kernel KERNELS[] = {
  K("delta_scalar", "k_delta", 4, 4, 1024, 2048, prep, dl),
  K("fast_delta_sse", "k_fast_delta", 4, 4, 1024, 2048, prep, fd),
  K("delta_simd", "k_delta_simd", 4, 4, 1024, 2048, prep, ds),
  K("inverse_delta_simd", "k_inv_delta_simd", 4, 4, 1024, 2048, prep, ids),
  K("fast_inverse_delta", "k_fast_inv_delta", 4, 4, 1024, 2048, prep, fid),
  K("fast_inverse_delta2", "k_fast_inv_delta2", 4, 4, 1024, 2048, prep, fid2),
  K("inverse_delta", "k_inv_delta", 4, 4, 1024, 2048, prep, id),
};
NK(KERNELS);
