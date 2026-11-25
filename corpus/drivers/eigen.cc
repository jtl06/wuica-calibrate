/* SPDX-License-Identifier: MIT */ // Eigen (MPL-2.0): level-1 vector kernels and vectorized elementary functions on Map'ed float/double arrays; the loops are in
// the k_* functions of this file (header-only library).
#include "harness.h"
#include <Eigen/Core>
using namespace Eigen;
typedef Map<ArrayXf> AF; typedef Map<ArrayXd> AD; typedef Map<VectorXf> VF; typedef Map<VectorXd> VD;
#define FIN(n) VF((float *)IN, n)
#define FAUX(n) VF((float *)AUX, n)
#define FOUT(n) VF((float *)OUT, n)
extern "C" {
NOINLINE float k_dot_f(long n) { return FIN(n).dot(FAUX(n)); }
NOINLINE double k_dot_d(long n) { return VD((double *)IN, n).dot(VD((double *)AUX, n)); }
NOINLINE float k_sum_f(long n) { return FIN(n).sum(); }
NOINLINE float k_sqnorm_f(long n) { return FIN(n).squaredNorm(); }
NOINLINE void k_axpy_f(long n) { FOUT(n) += 1.5f * FIN(n); }
NOINLINE void k_axpy_d(long n) { VD((double *)OUT, n) += 1.5 * VD((double *)IN, n); }
NOINLINE float k_maxabs_f(long n) { return FIN(n).cwiseAbs().maxCoeff(); }
NOINLINE void k_exp_f(long n) { AF((float *)OUT, n) = AF((float *)AUX, n).exp(); }
NOINLINE void k_log_f(long n) { AF((float *)OUT, n) = AF((float *)AUX, n).log(); }
NOINLINE void k_tanh_f(long n) { AF((float *)OUT, n) = AF((float *)AUX, n).tanh(); }
NOINLINE void k_sin_f(long n) { AF((float *)OUT, n) = AF((float *)AUX, n).sin(); }
NOINLINE void k_exp_d(long n) { AD((double *)OUT, n) = AD((double *)AUX, n).exp(); }
NOINLINE void k_sqrt_f(long n) { AF((float *)OUT, n) = AF((float *)AUX, n).sqrt(); }
NOINLINE void k_cwmul_f(long n) { AF((float *)OUT, n) = AF((float *)IN, n) * AF((float *)AUX, n) + 2.0f; }
}
static void prep(long n) {
  (void)n;
  float *a = (float *)AUX, *b = (float *)IN;
  for (int i = 0; i < 4096; i++) a[i] = 0.25f + (i % 97) * 0.03125f, b[i] = 1.0f + (i % 13) * 0.125f;
}
static void prepd(long n) {
  (void)n;
  double *a = (double *)AUX, *b = (double *)IN;
  for (int i = 0; i < 2048; i++) a[i] = 0.25 + (i % 97) * 0.03125, b[i] = 1.0 + (i % 13) * 0.125;
}
static void r0(long n) { SINK += (uint64_t)k_dot_f(n); } static void r1(long n) { SINK += (uint64_t)k_dot_d(n); }
static void r2(long n) { SINK += (uint64_t)k_sum_f(n); } static void r3(long n) { SINK += (uint64_t)k_sqnorm_f(n); }
static void r4(long n) { k_axpy_f(n); } static void r5(long n) { k_axpy_d(n); }
static void r6(long n) { SINK += (uint64_t)k_maxabs_f(n); } static void r7(long n) { k_exp_f(n); }
static void r8(long n) { k_log_f(n); } static void r9(long n) { k_tanh_f(n); } static void r10(long n) { k_sin_f(n); }
static void r11(long n) { k_exp_d(n); } static void r12(long n) { k_sqrt_f(n); } static void r13(long n) { k_cwmul_f(n); }
const kernel KERNELS[] = {
  K("dot_f", "k_dot_f", 4, 0, 1024, 2048, prep, r0), K("dot_d", "k_dot_d", 8, 0, 512, 1024, prepd, r1),
  K("sum_f", "k_sum_f", 4, 0, 1024, 2048, prep, r2), K("sqnorm_f", "k_sqnorm_f", 4, 0, 1024, 2048, prep, r3),
  K("axpy_f", "k_axpy_f", 4, 4, 1024, 2048, prep, r4), K("axpy_d", "k_axpy_d", 8, 8, 512, 1024, prepd, r5),
  K("maxabs_f", "k_maxabs_f", 4, 0, 1024, 2048, prep, r6), K("exp_f", "k_exp_f", 4, 4, 1024, 2048, prep, r7),
  K("log_f", "k_log_f", 4, 4, 1024, 2048, prep, r8), K("tanh_f", "k_tanh_f", 4, 4, 1024, 2048, prep, r9),
  K("sin_f", "k_sin_f", 4, 4, 1024, 2048, prep, r10), K("exp_d", "k_exp_d", 8, 8, 512, 1024, prepd, r11),
  K("sqrt_f", "k_sqrt_f", 4, 4, 1024, 2048, prep, r12), K("cwmul_f", "k_cwmul_f", 4, 4, 1024, 2048, prep, r13),
};
NK(KERNELS);
