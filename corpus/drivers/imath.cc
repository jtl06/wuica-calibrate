/* SPDX-License-Identifier: MIT */ // Imath (BSD-3-Clause): half <-> float conversion from half.h (header-only; loops in NOINLINE driver functions). Without F16C
// (baseline configs) these are the bit-manipulation paths (no lookup table: IMATH_HALF_USE_LOOKUP_TABLE undefined); with
// -march=x86-64-v3/v4 half.h uses the F16C instructions. Inputs keep every branch on one side: normal values, or values that
// all take the denormal path.
#include "harness.h"
#include "half.h"
using Imath::half;
typedef imath_half_bits_t hb;
NOINLINE void k_h2f(const hb *h, float *f, long n) { for (long i = 0; i < n; i++) f[i] = imath_half_to_float(h[i]); }
NOINLINE void k_f2h(const float *f, hb *h, long n) { for (long i = 0; i < n; i++) h[i] = imath_float_to_half(f[i]); }
NOINLINE float k_hdot(const half *a, const half *b, long n) {
  float s = 0;
  for (long i = 0; i < n; i++) s += float(a[i]) * float(b[i]);
  return s;
}
NOINLINE void k_quantize(const float *f, float *o, long n) { for (long i = 0; i < n; i++) o[i] = float(half(f[i])); }
NOINLINE void k_round(const half *a, half *o, long n) { for (long i = 0; i < n; i++) o[i] = a[i].round(6); }
static hb *H, *HD; // normal halves (IN), denormal halves (IN + 4 KiB)
static float *F, *FS; // floats in the normal half range (IN + 8 KiB), in the denormal half range (IN + 16 KiB)
static void prep(long n) {
  (void)n;
  H = (hb *)IN, HD = (hb *)(IN + 4096), F = (float *)(IN + 8192), FS = (float *)(IN + 16384);
  for (int i = 0; i < 2048; i++) {
    H[i] = (hb)(0x3000 + ((i * 37) % 0x1800) + ((i & 1) << 15)); // exponents 12..17, both signs
    HD[i] = (hb)(1 + (i * 37) % 0x3fe);                             // exponent 0, mantissa != 0
    F[i] = (0.25f + (float)((i * 37) % 101) / 16.0f) * ((i & 2) ? -1.0f : 1.0f);
    FS[i] = (float)(1 + (i * 53) % 1000) * 0x1p-24f;              // exact denormal halves: the rounding branch is never taken
  }
}
static void r_h2f(long n) { k_h2f(H, (float *)OUT, n); SINK += *(uint32_t *)OUT; }
static void r_h2f_den(long n) { k_h2f(HD, (float *)OUT, n); SINK += *(uint32_t *)OUT; }
static void r_f2h(long n) { k_f2h(F, (hb *)OUT, n); SINK += *(uint16_t *)OUT; }
static void r_f2h_den(long n) { k_f2h(FS, (hb *)OUT, n); SINK += *(uint16_t *)OUT; }
static void r_hdot(long n) { SINK += (uint64_t)k_hdot((const half *)H, (const half *)H + 1024, n); }
static void r_quant(long n) { k_quantize(F, (float *)OUT, n); SINK += *(uint32_t *)OUT; }
static void r_round(long n) { k_round((const half *)H, (half *)OUT, n); SINK += *(uint16_t *)OUT; }
// unit: one value
const kernel KERNELS[] = {
  K("half_to_float", "k_h2f", 2, 4, 1024, 2048, prep, r_h2f),
  K("half_to_float_denormal", "k_h2f", 2, 4, 1024, 2048, prep, r_h2f_den),
  K("float_to_half", "k_f2h", 4, 2, 1024, 2048, prep, r_f2h),
  K("float_to_half_denormal", "k_f2h", 4, 2, 1024, 2048, prep, r_f2h_den),
  K("half_dot", "k_hdot", 4, 0, 512, 1024, prep, r_hdot),
  K("float_half_float", "k_quantize", 4, 4, 1024, 2048, prep, r_quant),
  K("half_round", "k_round", 2, 2, 1024, 2048, prep, r_round),
};
NK(KERNELS);
