/* SPDX-License-Identifier: MIT */ // libmorton (MIT): 2D/3D Morton encode/decode, header-only; each kernel converts n points (or codes) with one specific method
// (never the morton.h stubs, which pick a method per configuration), the method inlined into the k_* loop:
//  *_bmi       BMI2 pdep/pext (morton_BMI.h; compiled with a bmi2 target attribute so the baseline -O2 builds have it too)
//  *_magic     magic-bits shift/mask split and gather (morton2D/3D.h)
//  *_comb32    m2D_e/d_magicbits_combined (x and y split/merged together in one 64-bit word)
// Not kernels: the LUT methods (gcc -O2 keeps their 4- or 7-trip per-byte loop, nested in the point loop), the 32-bit-code
// magicbits methods (they reinterpret uint_fast32_t mask arrays as uint32_t, which reads wrong masks on LP64: gcc folds 3D
// decode to zero stores), the for/ET methods (per-bit loops, data-dependent trip counts) and AVX512BITALG (not in x86-64-v4).
#include "harness.h"
#include <immintrin.h>
#include "morton2D.h"
#include "morton3D.h"
#ifndef __BMI2__ // morton_BMI.h is guarded by __BMI2__ || __AVX2__; the intrinsics are usable under a bmi2 target attribute
#define __BMI2__ 1
#define RL_FAKE_BMI2
#endif
#ifdef __clang__
#pragma clang attribute push(__attribute__((target("bmi2"))), apply_to = function)
#else
#pragma GCC push_options
#pragma GCC target("bmi2")
#endif
#include "morton_BMI.h"
#ifdef __clang__
#pragma clang attribute pop
#else
#pragma GCC pop_options
#endif
#ifdef RL_FAKE_BMI2
#undef __BMI2__
#endif
using namespace libmorton;

#define FL NOINLINE __attribute__((flatten))
#define BMI NOINLINE __attribute__((target("bmi2"), flatten))
extern "C" {
BMI void k_e2_bmi(const uint32_t *x, const uint32_t *y, uint64_t *o, long n) {
  for (long i = 0; i < n; i++) o[i] = m2D_e_BMI<uint64_t, uint32_t>(x[i], y[i]);
}
BMI void k_d2_bmi(const uint64_t *m, uint32_t *x, uint32_t *y, long n) {
  for (long i = 0; i < n; i++) m2D_d_BMI<uint64_t, uint32_t>(m[i], x[i], y[i]);
}
BMI void k_e3_bmi32(const uint16_t *x, const uint16_t *y, const uint16_t *z, uint32_t *o, long n) {
  for (long i = 0; i < n; i++) o[i] = m3D_e_BMI<uint32_t, uint16_t>(x[i], y[i], z[i]);
}
BMI void k_d3_bmi(const uint64_t *m, uint32_t *x, uint32_t *y, uint32_t *z, long n) {
  for (long i = 0; i < n; i++) m3D_d_BMI<uint64_t, uint32_t>(m[i], x[i], y[i], z[i]);
}
FL void k_e2_magic(const uint32_t *x, const uint32_t *y, uint64_t *o, long n) {
  for (long i = 0; i < n; i++) o[i] = m2D_e_magicbits<uint64_t, uint32_t>(x[i], y[i]);
}
FL void k_d2_magic(const uint64_t *m, uint32_t *x, uint32_t *y, long n) {
  for (long i = 0; i < n; i++) m2D_d_magicbits<uint64_t, uint32_t>(m[i], x[i], y[i]);
}
FL void k_e3_magic(const uint32_t *x, const uint32_t *y, const uint32_t *z, uint64_t *o, long n) {
  for (long i = 0; i < n; i++) o[i] = m3D_e_magicbits<uint64_t, uint32_t>(x[i], y[i], z[i]);
}
FL void k_d3_magic(const uint64_t *m, uint32_t *x, uint32_t *y, uint32_t *z, long n) {
  for (long i = 0; i < n; i++) m3D_d_magicbits<uint64_t, uint32_t>(m[i], x[i], y[i], z[i]);
}
FL void k_e2_comb32(const uint16_t *x, const uint16_t *y, uint32_t *o, long n) {
  for (long i = 0; i < n; i++) o[i] = (uint32_t)m2D_e_magicbits_combined(x[i], y[i]);
}
FL void k_d2_comb32(const uint32_t *m, uint16_t *x, uint16_t *y, long n) {
  for (long i = 0; i < n; i++) {
    uint_fast16_t a, b;
    m2D_d_magicbits_combined(m[i], a, b);
    x[i] = (uint16_t)a, y[i] = (uint16_t)b;
  }
}
}

// IN: coordinates or codes (pseudo-random bits; 3D coordinates below 2^21 / 2^10 so codes fit)
static void prep(long n) {
  (void)n;
  uint32_t *w = (uint32_t *)(void *)IN, s = 12345;
  for (int i = 0; i < 4096; i++) s = s * 1103515245u + 12345u, w[i] = s ^ (s >> 15) * 2654435761u;
}
static void prep3(long n) { // 3 x n2 coordinates of 21 bits (64-bit codes)
  prep(n);
  uint32_t *w = (uint32_t *)(void *)IN;
  for (int i = 0; i < 4096; i++) w[i] &= 0x1FFFFF;
}
static void prep3s(long n) { // 3 x n2 coordinates of 10 bits (32-bit codes)
  prep(n);
  uint16_t *h = (uint16_t *)(void *)IN;
  for (int i = 0; i < 8192; i++) h[i] &= 0x3FF;
}
#define U32(p) ((uint32_t *)(void *)(p))
#define U16(p) ((uint16_t *)(void *)(p))
#define U64(p) ((uint64_t *)(void *)(p))
static void re2b(long n) { k_e2_bmi(U32(IN), U32(IN) + n, U64(OUT), n); SINK += OUT[9]; }
static void rd2b(long n) { k_d2_bmi(U64(IN), U32(OUT), U32(OUT) + n, n); SINK += OUT[9]; }
static void re3b(long n) { k_e3_bmi32(U16(IN), U16(IN) + n, U16(IN) + 2 * n, U32(OUT), n); SINK += OUT[9]; }
static void rd3b(long n) { k_d3_bmi(U64(IN), U32(OUT), U32(OUT) + n, U32(OUT) + 2 * n, n); SINK += OUT[9]; }
static void re2m(long n) { k_e2_magic(U32(IN), U32(IN) + n, U64(OUT), n); SINK += OUT[9]; }
static void rd2m(long n) { k_d2_magic(U64(IN), U32(OUT), U32(OUT) + n, n); SINK += OUT[9]; }
static void re3m(long n) { k_e3_magic(U32(IN), U32(IN) + n, U32(IN) + 2 * n, U64(OUT), n); SINK += OUT[9]; }
static void rd3m(long n) { k_d3_magic(U64(IN), U32(OUT), U32(OUT) + n, U32(OUT) + 2 * n, n); SINK += OUT[9]; }
static void re2c(long n) { k_e2_comb32(U16(IN), U16(IN) + n, U32(OUT), n); SINK += OUT[9]; }
static void rd2c(long n) { k_d2_comb32(U32(IN), U16(OUT), U16(OUT) + n, n); SINK += OUT[9]; }
// unit = one point / code
const kernel KERNELS[] = {
  K("e2_bmi", "k_e2_bmi", 8, 8, 512, 1024, prep, re2b),
  K("d2_bmi", "k_d2_bmi", 8, 8, 512, 1024, prep, rd2b),
  K("e3_bmi32", "k_e3_bmi32", 6, 4, 1024, 2048, prep3s, re3b),
  K("d3_bmi", "k_d3_bmi", 8, 12, 512, 1024, prep, rd3b),
  K("e2_magic", "k_e2_magic", 8, 8, 512, 1024, prep, re2m),
  K("d2_magic", "k_d2_magic", 8, 8, 512, 1024, prep, rd2m),
  K("e3_magic", "k_e3_magic", 12, 8, 512, 1024, prep3, re3m),
  K("d3_magic", "k_d3_magic", 8, 12, 512, 1024, prep, rd3m),
  K("e2_comb32", "k_e2_comb32", 4, 4, 1024, 2048, prep, re2c),
  K("d2_comb32", "k_d2_comb32", 4, 4, 1024, 2048, prep, rd2c),
};
NK(KERNELS);
