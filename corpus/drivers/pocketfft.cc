/* SPDX-License-Identifier: MIT */ // pocketfft (C++ header, BSD-3-Clause): single passes of the complex (cfftp) and real (rfftp) Cooley-Tukey plans, called
// with l1 = 1 and ido ~ n (the twiddle loop) or ido = 1, l1 = n (the twiddle-free loop). The pass templates are private members,
// so the standard headers are included first and then `private` is defined as `public`. Types: double, float and the
// GCC vector type vtype_t<double> (2, 4 or 8 lanes: SSE2, AVX, AVX-512) that pocketfft uses for multi-dimensional transforms.
#define POCKETFFT_NO_MULTITHREADING
#include <cmath>
#include <cstdlib>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <exception>
#include <stdexcept>
#include <memory>
#include <vector>
#include <complex>
#include <algorithm>
#include <limits>
#include <array>
#include <mutex>
#include <condition_variable>
#include <thread>
#include <queue>
#include <atomic>
#include <functional>
#include <new>
#include "harness.h"
#define private public
#include "pocketfft_hdronly.h"
#undef private
using namespace pocketfft::detail;
typedef cmplx<double> cd;
typedef cmplx<float> cf;
typedef cmplx<vtype_t<double>> cv;
static cfftp<double> *PD;
static cfftp<float> *PF;
static rfftp<double> *RD;
static rfftp<float> *RF;
#define FLAT __attribute__((noinline, used, flatten))
FLAT void k_pass2(size_t n) { PD->pass2<true>(1, n, (const cd *)IN, (cd *)OUT, (const cd *)AUX); }
FLAT void k_pass2_tw(size_t n) { PD->pass2<true>(n + 1, 1, (const cd *)IN, (cd *)OUT, (const cd *)AUX); }
FLAT void k_pass4_tw(size_t n) { PD->pass4<true>(n + 1, 1, (const cd *)IN, (cd *)OUT, (const cd *)AUX); }
FLAT void k_pass5_tw(size_t n) { PD->pass5<false>(n + 1, 1, (const cd *)IN, (cd *)OUT, (const cd *)AUX); }
FLAT void k_pass2_vec_tw(size_t n) { PD->pass2<true>(n + 1, 1, (const cv *)IN, (cv *)OUT, (const cd *)AUX); }
FLAT void k_pass4f_tw(size_t n) { PF->pass4<true>(n + 1, 1, (const cf *)IN, (cf *)OUT, (const cf *)AUX); }
FLAT void k_radf4_tw(size_t n) { RD->radf4(2 * n + 2, 1, (const double *)IN, (double *)OUT, (const double *)AUX); }
FLAT void k_radb4_tw(size_t n) { RD->radb4(2 * n + 2, 1, (const double *)IN, (double *)OUT, (const double *)AUX); }
FLAT void k_radb2f_tw(size_t n) { RF->radb2(2 * n + 2, 1, (const float *)IN, (float *)OUT, (const float *)AUX); }
static void prep_d(long n) {
  (void)n;
  if (!PD) PD = new cfftp<double>(16), PF = new cfftp<float>(16), RD = new rfftp<double>(16), RF = new rfftp<float>(16);
  double *in = (double *)IN, *a = (double *)AUX;
  for (int i = 0; i < 8192; i++) in[i] = 0.25 + (double)((i * 37) % 101) / 128.0;
  for (int i = 0; i < 4096; i++) a[i] = std::cos(0.001 * i + (i & 1) * 1.5707963);
}
static void prep_f(long n) {
  prep_d(n);
  float *in = (float *)IN, *a = (float *)AUX;
  for (int i = 0; i < 16384; i++) in[i] = 0.25f + (float)((i * 37) % 101) / 128.0f;
  for (int i = 0; i < 8192; i++) a[i] = std::cos(0.001f * i + (i & 1) * 1.5707963f);
}
#define R(f, k) static void f(long n) { k((size_t)n); SINK += *(uint32_t *)(OUT + 64); }
R(r1, k_pass2) R(r2, k_pass2_tw) R(r3, k_pass4_tw) R(r4, k_pass5_tw) R(r5, k_pass2_vec_tw) R(r6, k_pass4f_tw) R(r7, k_radf4_tw)
R(r8, k_radb4_tw) R(r9, k_radb2f_tw)
// unit: one loop iteration (bytes read from IN / written to OUT per iteration; twiddles extra)
const kernel KERNELS[] = {
  K("pass2", "k_pass2", 32, 32, 128, 256, prep_d, r1),
  K("pass2_tw", "k_pass2_tw", 32, 32, 128, 256, prep_d, r2),
  K("pass4_tw", "k_pass4_tw", 64, 64, 64, 128, prep_d, r3),
  K("pass5_tw", "k_pass5_tw", 80, 80, 32, 64, prep_d, r4),
  K("pass2_vec_tw", "k_pass2_vec_tw", (int)(2 * sizeof(cv)), (int)(2 * sizeof(cv)), 16, 32, prep_d, r5),
  K("pass4f_tw", "k_pass4f_tw", 32, 32, 128, 256, prep_f, r6),
  K("radf4_tw", "k_radf4_tw", 64, 64, 64, 128, prep_d, r7),
  K("radb4_tw", "k_radb4_tw", 64, 64, 64, 128, prep_d, r8),
  K("radb2f_tw", "k_radb2f_tw", 16, 16, 256, 512, prep_f, r9),
};
NK(KERNELS);
