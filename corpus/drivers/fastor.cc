/* SPDX-License-Identifier: MIT */ // Fastor (MIT): small fixed-size tensor algebra, header-only (expression templates over its own SIMD vectors: SSE at x86-64,
// AVX/AVX2 at x86-64-v3, AVX-512 at x86-64-v4). Each k_* function of this driver applies one Fastor expression to every
// element of an array of small tensors, mapped from IN/AUX/OUT with TensorMap (one unit = one tensor or tensor pair).
// Inputs: matrices with entries in [0.5, 2) plus a dominant diagonal (well-conditioned, nonzero determinants).
// Note: the 3x3 float kernels stage rows through the stack with overlapping 16-byte stores and loads (Fastor's 3-wide
// rows in 4-wide vectors), so store-forwarding stalls dominate matmul33 (about 55-70 cycles per matrix on Zen 3).
#include "harness.h"
#include <Fastor/Fastor.h>
using namespace Fastor;
typedef TensorMap<float, 3, 3> M3;
typedef TensorMap<double, 4, 4> M4d;
typedef TensorMap<float, 4, 4> M4;
extern "C" {
// C = A B (3x3 float)
NOINLINE __attribute__((flatten)) void k_matmul33(float *c, float *a, float *b, long n) {
  for (long i = 0; i < n; i++) {
    M3 A(a + 9 * i), B(b + 9 * i), C(c + 9 * i);
    C = matmul(A, B);
  }
}
// C = A B (4x4 double)
NOINLINE __attribute__((flatten)) void k_matmul44d(double *c, double *a, double *b, long n) {
  for (long i = 0; i < n; i++) {
    M4d A(a + 16 * i), B(b + 16 * i), C(c + 16 * i);
    C = matmul(A, B);
  }
}
// d = det(A) (3x3 float)
NOINLINE __attribute__((flatten)) void k_det33(float *d, float *a, long n) {
  for (long i = 0; i < n; i++) {
    M3 A(a + 9 * i);
    d[i] = determinant(A);
  }
}
// C = inv(A) (3x3 float)
NOINLINE __attribute__((flatten)) void k_inv33(float *c, float *a, long n) {
  for (long i = 0; i < n; i++) {
    M3 A(a + 9 * i), C(c + 9 * i);
    C = inverse(A);
  }
}
// C = A x B, the tensor cross product of two 3x3 tensors (float)
NOINLINE __attribute__((flatten)) void k_cross33(float *c, float *a, float *b, long n) {
  for (long i = 0; i < n; i++) {
    M3 A(a + 9 * i), B(b + 9 * i), C(c + 9 * i);
    C = cross(A, B);
  }
}
// C = A^T (4x4 float)
NOINLINE __attribute__((flatten)) void k_trans44(float *c, float *a, long n) {
  for (long i = 0; i < n; i++) {
    M4 A(a + 16 * i), C(c + 16 * i);
    C = transpose(A);
  }
}
// s += A : B, the double contraction (3x3 float), with einsum
NOINLINE __attribute__((flatten)) float k_ddot33(float *a, float *b, long n) {
  enum { I, J };
  float s = 0;
  for (long i = 0; i < n; i++) {
    M3 A(a + 9 * i), B(b + 9 * i);
    s += einsum<Index<I, J>, Index<I, J>>(A, B).toscalar();
  }
  return s;
}
// s += |A| + tr(A) (3x3 float): Frobenius norm and trace
NOINLINE __attribute__((flatten)) float k_normtr33(float *a, long n) {
  float s = 0;
  for (long i = 0; i < n; i++) {
    M3 A(a + 9 * i);
    s += norm(A) + trace(A);
  }
  return s;
}
// C = 2 A - 0.5 B + A .* B (element-wise expression, 4x4 double)
NOINLINE __attribute__((flatten)) void k_expr44d(double *c, double *a, double *b, long n) {
  for (long i = 0; i < n; i++) {
    M4d A(a + 16 * i), B(b + 16 * i), C(c + 16 * i);
    C = 2.0 * A - 0.5 * B + A * B;
  }
}
}
template <class T> static void fill(T *a, int dim, int cnt) {
  for (int m = 0; m < cnt; m++)
    for (int r = 0; r < dim; r++)
      for (int c = 0; c < dim; c++)
        a[(m * dim + r) * dim + c] = (T)(0.5 + 1.5 * (((m * 7 + r * dim + c) * 37) % 97) / 97.0) + (r == c ? (T)dim * 2 : (T)0);
}
// float 3x3: A in AUX, B in IN (192 matrices each); double 4x4: A in AUX, B in IN (32 each); float 4x4: A in AUX (128)
static void pf(long) { fill((float *)AUX, 3, 192), fill((float *)IN, 3, 192); }
static void pd(long) { fill((double *)AUX, 4, 32), fill((double *)IN, 4, 32); }
static void pf4(long) { fill((float *)AUX, 4, 128); }
static void r_matmul33(long n) { k_matmul33((float *)OUT, (float *)AUX, (float *)IN, n); }
static void r_matmul44d(long n) { k_matmul44d((double *)OUT, (double *)AUX, (double *)IN, n); }
static void r_det33(long n) { k_det33((float *)OUT, (float *)AUX, n); }
static void r_inv33(long n) { k_inv33((float *)OUT, (float *)AUX, n); }
static void r_cross33(long n) { k_cross33((float *)OUT, (float *)AUX, (float *)IN, n); }
static void r_trans44(long n) { k_trans44((float *)OUT, (float *)AUX, n); }
static void r_ddot33(long n) { SINK += (uint64_t)k_ddot33((float *)AUX, (float *)IN, n); }
static void r_normtr33(long n) { SINK += (uint64_t)k_normtr33((float *)AUX, n); }
static void r_expr44d(long n) { k_expr44d((double *)OUT, (double *)AUX, (double *)IN, n); }
const kernel KERNELS[] = {
  K("matmul33", "k_matmul33", 72, 36, 96, 192, pf, r_matmul33),
  K("matmul44d", "k_matmul44d", 256, 128, 16, 32, pd, r_matmul44d),
  K("det33", "k_det33", 36, 4, 96, 192, pf, r_det33),
  K("inv33", "k_inv33", 36, 36, 96, 192, pf, r_inv33),
  K("cross33", "k_cross33", 72, 36, 96, 192, pf, r_cross33),
  K("trans44", "k_trans44", 64, 64, 64, 128, pf4, r_trans44),
  K("ddot33", "k_ddot33", 72, 0, 96, 192, pf, r_ddot33),
  K("normtr33", "k_normtr33", 36, 0, 96, 192, pf, r_normtr33),
  K("expr44d", "k_expr44d", 256, 128, 16, 32, pd, r_expr44d),
};
NK(KERNELS);
