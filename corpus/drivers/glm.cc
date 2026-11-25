/* SPDX-License-Identifier: MIT */ // GLM (MIT): OpenGL Mathematics, header-only; loops over arrays of GLM types written in this driver (the k_* functions). The
// default (packed, highp) types use GLM's generic C++ code (vectorized or not by the compiler); the *_simd kernels use the
// aligned types (gtc/type_aligned.hpp), whose operators and inverse are the glm/simd intrinsics code enabled by
// GLM_FORCE_INTRINSICS (SSE2/SSE4.1/AVX variants follow the compiler flags of each configuration).
//  xform_vec4   out[i] = M * v[i]            (mat4 * vec4)
//  mul_mat4     out[i] = A * B[i]            (mat4 * mat4)
//  inverse_mat4 out[i] = inverse(B[i])     (glm::inverse is a wrapper of compute_inverse::call, called directly)
//  normalize3   out[i] = normalize(v[i])     (vec3)
//  cross3       out[i] = cross(a[i], b[i])   (vec3)
//  quat_rot3    out[i] = q * v[i]            (quat * vec3)
//  dot4_sum     s += dot(a[i], b[i])         (vec4)
//  mix4         out[i] = mix(a[i], b[i], 0.25f) (vec4)
//  xform_mat3   out[i] = N * v[i]            (mat3 * vec3)
//  xform_vec4_simd, mul_mat4_simd, inverse_mat4_simd: xform_vec4, mul_mat4, inverse_mat4 on aligned_vec4 / aligned_mat4
// flatten: GLM operators and inverse() are inlined at -O2 too.
#define GLM_FORCE_INTRINSICS
#include "harness.h"
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_aligned.hpp>
using namespace glm;
static mat4 M, A;
static mat3 N;
static aligned_mat4 MA, AA;
static quat Q;
extern "C" {
NOINLINE __attribute__((flatten)) void k_xform_vec4(vec4 *o, const vec4 *v, long n) { for (long i = 0; i < n; i++) o[i] = M * v[i]; }
NOINLINE __attribute__((flatten)) void k_mul_mat4(mat4 *o, const mat4 *b, long n) { for (long i = 0; i < n; i++) o[i] = A * b[i]; }
NOINLINE __attribute__((flatten)) void k_inverse_mat4(mat4 *o, const mat4 *b, long n) {
  for (long i = 0; i < n; i++) {
#ifdef __clang__
    [[clang::always_inline]] // clang's flatten leaves the call to compute_inverse::call
#endif
    o[i] = detail::compute_inverse<4, 4, float, defaultp, detail::is_aligned<defaultp>::value>::call(b[i]);
  }
}
NOINLINE __attribute__((flatten)) void k_normalize3(vec3 *o, const vec3 *v, long n) { for (long i = 0; i < n; i++) o[i] = normalize(v[i]); }
NOINLINE __attribute__((flatten)) void k_cross3(vec3 *o, const vec3 *a, const vec3 *b, long n) { for (long i = 0; i < n; i++) o[i] = cross(a[i], b[i]); }
NOINLINE __attribute__((flatten)) void k_quat_rot3(vec3 *o, const vec3 *v, long n) { for (long i = 0; i < n; i++) o[i] = Q * v[i]; }
NOINLINE __attribute__((flatten)) float k_dot4_sum(const vec4 *a, const vec4 *b, long n) {
  float s = 0;
  for (long i = 0; i < n; i++) s += dot(a[i], b[i]);
  return s;
}
NOINLINE __attribute__((flatten)) void k_mix4(vec4 *o, const vec4 *a, const vec4 *b, long n) { for (long i = 0; i < n; i++) o[i] = mix(a[i], b[i], 0.25f); }
NOINLINE __attribute__((flatten)) void k_xform_vec4_simd(aligned_vec4 *o, const aligned_vec4 *v, long n) { for (long i = 0; i < n; i++) o[i] = MA * v[i]; }
NOINLINE __attribute__((flatten)) void k_mul_mat4_simd(aligned_mat4 *o, const aligned_mat4 *b, long n) { for (long i = 0; i < n; i++) o[i] = AA * b[i]; }
NOINLINE __attribute__((flatten)) void k_inverse_mat4_simd(aligned_mat4 *o, const aligned_mat4 *b, long n) {
  for (long i = 0; i < n; i++) {
#ifdef __clang__
    [[clang::always_inline]]
#endif
    o[i] = detail::compute_inverse<4, 4, float, aligned_highp, detail::is_aligned<aligned_highp>::value>::call(b[i]);
  }
}
NOINLINE __attribute__((flatten)) void k_xform_mat3(vec3 *o, const vec3 *v, long n) { for (long i = 0; i < n; i++) o[i] = N * v[i]; }
}
static void prep(long n) {
  (void)n;
  float *a = (float *)IN, *b = (float *)AUX;
  for (int i = 0; i < 4096; i++) a[i] = 0.25f + (i % 97) * 0.0078125f, b[i] = 1.0f + (i % 13) * 0.125f;
  // well-conditioned matrices for inverse: diagonally dominant
  mat4 *m = (mat4 *)IN;
  for (int k = 0; k < 256; k++) for (int c = 0; c < 4; c++) m[k][c][c] += 4.0f;
  M = rotate(translate(mat4(1.0f), vec3(1, 2, 3)), 0.5f, vec3(0, 0, 1));
  A = scale(M, vec3(2, 3, 4));
  N = mat3(A);
  MA = aligned_mat4(M);
  AA = aligned_mat4(A);
  Q = angleAxis(0.7f, normalize(vec3(1, 2, 3)));
}
static void r0(long n) { k_xform_vec4((vec4 *)OUT, (const vec4 *)IN, n); }
static void r1(long n) { k_mul_mat4((mat4 *)OUT, (const mat4 *)IN, n); }
static void r2(long n) { k_inverse_mat4((mat4 *)OUT, (const mat4 *)IN, n); }
static void r3(long n) { k_normalize3((vec3 *)OUT, (const vec3 *)IN, n); }
static void r4(long n) { k_cross3((vec3 *)OUT, (const vec3 *)IN, (const vec3 *)AUX, n); }
static void r5(long n) { k_quat_rot3((vec3 *)OUT, (const vec3 *)IN, n); }
static void r6(long n) { SINK += (uint64_t)k_dot4_sum((const vec4 *)IN, (const vec4 *)AUX, n); }
static void r7(long n) { k_mix4((vec4 *)OUT, (const vec4 *)IN, (const vec4 *)AUX, n); }
static void r8(long n) { k_xform_mat3((vec3 *)OUT, (const vec3 *)IN, n); }
static void r9(long n) { k_xform_vec4_simd((aligned_vec4 *)OUT, (const aligned_vec4 *)IN, n); }
static void r10(long n) { k_mul_mat4_simd((aligned_mat4 *)OUT, (const aligned_mat4 *)IN, n); }
static void r11(long n) { k_inverse_mat4_simd((aligned_mat4 *)OUT, (const aligned_mat4 *)IN, n); }
const kernel KERNELS[] = {
  K("xform_vec4", "k_xform_vec4", 16, 16, 256, 512, prep, r0),
  K("mul_mat4", "k_mul_mat4", 64, 64, 64, 128, prep, r1),
  K("inverse_mat4", "k_inverse_mat4", 64, 64, 64, 128, prep, r2),
  K("normalize3", "k_normalize3", 12, 12, 256, 512, prep, r3),
  K("cross3", "k_cross3", 12, 12, 256, 512, prep, r4),
  K("quat_rot3", "k_quat_rot3", 12, 12, 256, 512, prep, r5),
  K("dot4_sum", "k_dot4_sum", 16, 0, 256, 512, prep, r6),
  K("mix4", "k_mix4", 16, 16, 256, 512, prep, r7),
  K("xform_mat3", "k_xform_mat3", 12, 12, 256, 512, prep, r8),
  K("xform_vec4_simd", "k_xform_vec4_simd", 16, 16, 256, 512, prep, r9),
  K("mul_mat4_simd", "k_mul_mat4_simd", 64, 64, 64, 128, prep, r10),
  K("inverse_mat4_simd", "k_inverse_mat4_simd", 64, 64, 64, 128, prep, r11),
};
NK(KERNELS);
