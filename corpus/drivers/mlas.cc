/* SPDX-License-Identifier: MIT */ // MLAS (MIT; microsoft/MLAS, the standalone copy of onnxruntime/core/mlas, built with BUILD_MLAS_NO_ONNXRUNTIME): element-wise
// and reduction kernels called by their specific names instead of through MlasPlatform's routine pointers. Generic kernels
// (compute.cpp, logistic.cpp, tanh.cpp, erf.cpp, quantize.cpp: MLAS_FLOAT32X4 = SSE2, FMA when the configuration has it),
// hand-written x86_64 assembly (FMA3 / AVX, identical in every configuration) and intrinsics files compiled with -mavx /
// -mavx2. platform.cpp and threading.cpp are not linked: the platform constructor and the thread dispatcher (reached only by the
// public wrappers) are trapping stubs, and the two vmaskmovps tables of platform.cpp are copied here. MlasComputeExpF32Kernel
// and MlasQLinearAddU8KernelAvx2 take a second branch per iteration in clang -O3 (one in gcc -O2).
#include "harness.h"
#include "mlasi.h"
#include <cmath>
#include <cstdint>

// MLAS_PLATFORM's constructor (platform.cpp) as a trapping stub, in assembly so that its member initialisers (which refer to
// the quantized-GEMM dispatch tables) are not instantiated
asm(".text\n.globl _ZN13MLAS_PLATFORMC1Ev\n.type _ZN13MLAS_PLATFORMC1Ev, @function\n_ZN13MLAS_PLATFORMC1Ev:\n\tud2\n");
void MlasExecuteThreaded(MLAS_THREADED_ROUTINE *, void *, ptrdiff_t, MLAS_THREADPOOL *) { __builtin_trap(); }
MLAS_INTERNAL_DATA MLAS_DECLSPEC_ALIGN(const uint32_t MlasMaskMoveAvx[8], 32) = {0, 1, 2, 3, 4, 5, 6, 7};
MLAS_INTERNAL_DATA MLAS_DECLSPEC_ALIGN(const uint32_t MlasMaskMoveTableAvx[16], 32) = {
  0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0, 0, 0, 0, 0, 0, 0, 0};

// floats in [-10, 10] in IN
static void prep_f(long n) {
  (void)n;
  float *x = (float *)IN;
  for (int i = 0; i < 6144; i++) x[i] = (float)((i * 37) % 2001 - 1000) * 0.01f;
}
static void prep_u8(long n) {
  (void)n;
  for (int i = 0; i < 16384; i++) IN[i] = (unsigned char)(i * 131 + (i >> 7) * 7 + 1), AUX[i] = (unsigned char)(i * 89 + 17);
}
#define F(p) ((float *)(p))
static const float negmax = -10.0f;
static void x_logistic(long n) { MlasLogisticKernel(F(IN), F(OUT), n), SINK += OUT[4 * n - 1]; }
static void x_tanh(long n) { MlasTanhKernel(F(IN), F(OUT), n), SINK += OUT[4 * n - 1]; }
static void x_erf(long n) { MlasErfKernel(F(IN), F(OUT), n), SINK += OUT[4 * n - 1]; }
static void x_exp(long n) { MlasComputeExpF32Kernel(F(IN), F(OUT), n), SINK += OUT[4 * n - 1]; }
static void x_sumexp(long n) { SINK += (uint64_t)MlasComputeSumExpF32Kernel(F(IN), F(OUT), n, &negmax); }
static void x_redmax(long n) { SINK += (uint64_t)MlasReduceMaximumF32Kernel(F(IN), n); }
static void x_quant_u8(long n) { MlasQuantizeLinearU8Kernel(F(IN), OUT, n, 0.08f, 128), SINK += OUT[n - 1]; }
static void f_logistic(long n) { MlasComputeLogisticF32KernelFma3(F(IN), F(OUT), n), SINK += OUT[4 * n - 1]; }
static void f_sumexp(long n) { SINK += (uint64_t)MlasComputeSumExpF32KernelFma3(F(IN), F(OUT), n, &negmax); }
static void v_redmax(long n) { SINK += (uint64_t)MlasReduceMaximumF32KernelAvx(F(IN), n); }
static void v_minmax(long n) {
  float mn = 1e30f, mx = -1e30f;
  MlasReduceMinimumMaximumF32KernelAvx(F(IN), &mn, &mx, n);
  SINK += (uint64_t)(mx - mn);
}
static void a2_qladd_u8(long n) {
  MlasQLinearAddU8KernelAvx2(IN, 0.05f, 120, AUX, 0.07f, 130, 0.1f, 125, OUT, n, false);
  SINK += OUT[n - 1];
}

const kernel KERNELS[] = {
  K("x_logistic", "MlasLogisticKernel", 4, 4, 1024, 2048, prep_f, x_logistic),
  K("x_tanh", "MlasTanhKernel", 4, 4, 1024, 2048, prep_f, x_tanh),
  K("x_erf", "MlasErfKernel", 4, 4, 1024, 2048, prep_f, x_erf),
  K("x_exp", "MlasComputeExpF32Kernel", 4, 4, 1024, 2048, prep_f, x_exp),
  K("x_sumexp", "MlasComputeSumExpF32Kernel", 4, 4, 1024, 2048, prep_f, x_sumexp),
  K("x_redmax", "MlasReduceMaximumF32Kernel", 4, 0, 2048, 4096, prep_f, x_redmax),
  K("x_quant_u8", "MlasQuantizeLinearU8Kernel", 4, 1, 2048, 4096, prep_f, x_quant_u8),
  K("f_logistic", "MlasComputeLogisticF32KernelFma3", 4, 4, 1024, 2048, prep_f, f_logistic),
  K("f_sumexp", "MlasComputeSumExpF32KernelFma3", 4, 4, 1024, 2048, prep_f, f_sumexp),
  K("v_redmax", "MlasReduceMaximumF32KernelAvx", 4, 0, 2048, 4096, prep_f, v_redmax),
  K("v_minmax", "MlasReduceMinimumMaximumF32KernelAvx", 4, 0, 2048, 4096, prep_f, v_minmax),
  K("a2_qladd_u8", "MlasQLinearAddU8KernelAvx2", 2, 1, 3072, 6144, prep_u8, a2_qladd_u8),
};
NK(KERNELS);
