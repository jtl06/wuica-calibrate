/* SPDX-License-Identifier: MIT */ // Jolt Physics (MIT): its SIMD math library (Jolt/Math, header-only; SSE2/SSE4.1/AVX/AVX2/FMA/F16C/AVX-512 code paths are
// chosen at compile time from each configuration's flags, no runtime dispatch) over arrays, in loops written in this driver
// (the k_* functions, flattened so that Jolt's JPH_INLINE operators are inlined at -O2 too), plus the library's own loop
// HashBytes (FNV-1a over a byte buffer, Jolt/Core/HashCombine.h).
//  xform_vec3     out[i] = M * v[i]                        (Mat44 * Vec3, Float3 in/out)
//  mul_mat44      out[i] = A * B[i]                        (Mat44 * Mat44)
//  inverse_mat44  out[i] = B[i].Inversed()                 (general 4x4 inverse)
//  rot_trans      out[i] = Mat44::sRotationTranslation(q[i], t)  (quaternion to matrix)
//  quat_rotate    out[i] = q[i] * v[i]                     (Quat * Vec3)
//  sincos4        s[i], c[i] = Vec4(x[i]).SinCos           (vectorized range reduction + polynomials)
//  atan2_4        out[i] = Vec4::sATan2(y[i], x[i])
//  half_to_float  out[i] = HalfFloatConversion::ToFloatFallback(4 halves)  (the integer-SIMD conversion)
//  dmat_xform     out[i] = D * dv[i]                       (DMat44 * DVec3, double precision; AVX path with -mavx)
//  hash_bytes     HashBytes(IN, n)
#include <Jolt/Jolt.h>
#include <Jolt/Core/HashCombine.h>
#include <Jolt/Math/HalfFloat.h>
#include <Jolt/Math/DMat44.h>
#include "harness.h"
using namespace JPH;

#define FL __attribute__((flatten))
static Mat44 M, A;
static DMat44 D;
static Vec3 T;

static void prep(long n) {
  M = Mat44::sRotationTranslation(Quat::sRotation(Vec3(0.267f, 0.535f, 0.802f), 0.7f), Vec3(1.0f, -2.0f, 3.0f));
  A = M * Mat44::sScale(Vec3(1.5f, 0.5f, 2.0f));
  D = DMat44(Mat44::sRotation(Quat::sRotation(Vec3(0.0f, 1.0f, 0.0f), 0.3f)), DVec3(1000.5, -20.25, 3.125));
  T = Vec3(0.5f, 1.5f, -2.5f);
  float *f = (float *)IN, *g = (float *)AUX;
  for (long i = 0; i < 16 * n && i < 6144; i++) { // 24 KiB of floats: matrices invertible (diagonal dominant), angles in +-3
    f[i] = 0.25f + 0.001f * (float)(i % 97) + ((i % 17) == 0 ? 2.0f : 0.0f);
    g[i] = -3.0f + 0.0009f * (float)(i % 6007);
  }
}
static void prep_mat(long n) {
  prep(n);
  float *f = (float *)IN;
  for (long i = 0; i < n; i++)
    for (int c = 0; c < 4; c++) f[16 * i + 5 * c] += 3.0f; // diagonal
}
static void prep_quat(long n) {
  prep(n);
  for (long i = 0; i < n; i++) {
    Vec3 ax = Vec3(0.3f, 0.4f + 0.001f * (float)(i % 50), 0.5f).Normalized();
    Quat::sRotation(ax, 0.01f * (float)(i % 300)).GetXYZW().StoreFloat4((Float4 *)IN + i);
  }
}
static void prep_dbl(long n) {
  prep(n);
  double *d = (double *)AUX;
  for (long i = 0; i < 3 * n; i++) d[i] = -50.0 + 0.37 * (double)(i % 311);
}
static void prep_half(long n) {
  prep(n);
  uint16_t *h = (uint16_t *)IN; // normal half floats of both signs (denormal/inf paths are selects, not branches)
  for (long i = 0; i < 4 * n; i++) h[i] = (uint16_t)(0x3000 + (i * 37) % 0x4000) | (uint16_t)((i & 1) << 15);
}

extern "C" {
NOINLINE FL void k_xform_vec3(Float3 *o, const Float3 *v, long n) {
  for (long i = 0; i < n; i++) (M * Vec3(v[i])).StoreFloat3(o + i);
}
NOINLINE FL void k_mul_mat44(Mat44 *o, const Mat44 *b, long n) {
  for (long i = 0; i < n; i++) o[i] = A * b[i];
}
NOINLINE FL void k_inverse_mat44(Mat44 *o, const Mat44 *b, long n) {
  for (long i = 0; i < n; i++) o[i] = b[i].Inversed();
}
NOINLINE FL void k_rot_trans(Mat44 *o, const Float4 *q, long n) {
  for (long i = 0; i < n; i++) o[i] = Mat44::sRotationTranslation(Quat(q[i]), T);
}
NOINLINE FL void k_quat_rotate(Float3 *o, const Float4 *q, const Float3 *v, long n) {
  for (long i = 0; i < n; i++) (Quat(q[i]) * Vec3(v[i])).StoreFloat3(o + i);
}
NOINLINE FL void k_sincos4(Float4 *s, Float4 *c, const Float4 *x, long n) {
  for (long i = 0; i < n; i++) {
    Vec4 vs, vc;
    Vec4::sLoadFloat4(x + i).SinCos(vs, vc);
    vs.StoreFloat4(s + i), vc.StoreFloat4(c + i);
  }
}
NOINLINE FL void k_atan2_4(Float4 *o, const Float4 *y, const Float4 *x, long n) {
  for (long i = 0; i < n; i++) Vec4::sATan2(Vec4::sLoadFloat4(y + i), Vec4::sLoadFloat4(x + i)).StoreFloat4(o + i);
}
NOINLINE FL void k_half_to_float(Float4 *o, const uint64_t *h, long n) {
  for (long i = 0; i < n; i++) {
    UVec4 v = UVec4((uint32_t)h[i], (uint32_t)(h[i] >> 32), 0, 0);
    HalfFloatConversion::ToFloatFallback(v).StoreFloat4(o + i);
  }
}
NOINLINE FL void k_dmat_xform(Double3 *o, const Double3 *v, long n) {
  for (long i = 0; i < n; i++) (D * DVec3(v[i])).StoreDouble3(o + i);
}
NOINLINE uint64 k_hash_bytes(const void *p, long n) { return HashBytes(p, (uint)n); }
}

static void xform(long n) { k_xform_vec3((Float3 *)OUT, (const Float3 *)IN, n), SINK += OUT[12 * n - 1]; }
static void mulm(long n) { k_mul_mat44((Mat44 *)OUT, (const Mat44 *)IN, n), SINK += OUT[64 * n - 1]; }
static void invm(long n) { k_inverse_mat44((Mat44 *)OUT, (const Mat44 *)IN, n), SINK += OUT[64 * n - 1]; }
static void rott(long n) { k_rot_trans((Mat44 *)OUT, (const Float4 *)IN, n), SINK += OUT[64 * n - 1]; }
static void qrot(long n) { k_quat_rotate((Float3 *)OUT, (const Float4 *)IN, (const Float3 *)AUX, n), SINK += OUT[12 * n - 1]; }
static void sinc(long n) { k_sincos4((Float4 *)OUT, (Float4 *)(OUT + 16 * n), (const Float4 *)AUX, n), SINK += OUT[32 * n - 1]; }
static void atn(long n) { k_atan2_4((Float4 *)OUT, (const Float4 *)AUX, (const Float4 *)IN, n), SINK += OUT[16 * n - 1]; }
static void h2f(long n) { k_half_to_float((Float4 *)OUT, (const uint64_t *)IN, n), SINK += OUT[16 * n - 1]; }
static void dx(long n) { k_dmat_xform((Double3 *)OUT, (const Double3 *)AUX, n), SINK += OUT[24 * n - 1]; }
static void hb(long n) { SINK += k_hash_bytes(IN, n); }

const kernel KERNELS[] = {
  K("xform_vec3", "k_xform_vec3", 12, 12, 256, 512, prep, xform),
  K("mul_mat44", "k_mul_mat44", 64, 64, 64, 128, prep, mulm),
  K("inverse_mat44", "k_inverse_mat44", 64, 64, 64, 128, prep_mat, invm),
  K("rot_trans", "k_rot_trans", 16, 64, 128, 256, prep_quat, rott),
  K("quat_rotate", "k_quat_rotate", 28, 12, 256, 512, prep_quat, qrot),
  K("sincos4", "k_sincos4", 16, 32, 128, 256, prep, sinc),
  K("atan2_4", "k_atan2_4", 32, 16, 128, 256, prep, atn),
  K("half_to_float", "k_half_to_float", 8, 16, 256, 512, prep_half, h2f),
  K("dmat_xform", "k_dmat_xform", 24, 24, 128, 256, prep_dbl, dx),
  K("hash_bytes", "k_hash_bytes", 1, 0, 4096, 8192, prep, hb),
};
NK(KERNELS);
