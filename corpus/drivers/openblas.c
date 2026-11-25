/* SPDX-License-Identifier: MIT */ // OpenBLAS (BSD-3-Clause): level-1/2 C kernels of kernel/x86_64 with their x86 microkernels (inline assembly: Haswell
// AVX2+FMA, Sandy Bridge AVX, Nehalem SSE2; selected per object by -DHASWELL etc. in the build line and renamed with -DCNAME),
// compiled outside the make build with a stub common.h (cfg/openblas). Unit stride; n a multiple of 32 so the microkernel
// does all the work (the scalar tail loops do not run).
#include "harness.h"
typedef long BL;
int daxpy_haswell(BL, BL, BL, double, double *, BL, double *, BL, double *, BL);
int daxpy_sandy(BL, BL, BL, double, double *, BL, double *, BL, double *, BL);
int daxpy_nehalem(BL, BL, BL, double, double *, BL, double *, BL, double *, BL);
int saxpy_haswell(BL, BL, BL, float, float *, BL, float *, BL, float *, BL);
double ddot_haswell(BL, double *, BL, double *, BL);
double ddot_nehalem(BL, double *, BL, double *, BL);
float sdot_haswell(BL, float *, BL, float *, BL);
int dscal_haswell(BL, BL, BL, double, double *, BL, double *, BL, double *, BL, int);
int dgemv_t_haswell(BL, BL, BL, double, double *, BL, double *, BL, double *, BL, double *);
int sgemv_t_haswell(BL, BL, BL, float, float *, BL, float *, BL, float *, BL, float *);
static double *DX, *DY; // IN, OUT
static float *FX, *FY;
static double dbuf[8192] __attribute__((aligned(64)));
static float fbuf[8192] __attribute__((aligned(64)));
static void prep_d(long n) {
  (void)n;
  DX = (double *)IN, DY = (double *)OUT;
  for (int i = 0; i < 2048; i++) DX[i] = 0.25 + (double)((i * 37) % 101) / 128.0, DY[i] = 0.5;
}
static void prep_f(long n) {
  (void)n;
  FX = (float *)IN, FY = (float *)OUT;
  for (int i = 0; i < 4096; i++) FX[i] = 0.25f + (float)((i * 37) % 101) / 128.0f, FY[i] = 0.5f;
}
// y += a x grows y by a bounded amount per call (a tiny), so y stays finite and normal
static void r_daxpy_h(long n) { daxpy_haswell(n, 0, 0, 1e-9, DX, 1, DY, 1, 0, 0); SINK += *(uint64_t *)DY; }
static void r_daxpy_s(long n) { daxpy_sandy(n, 0, 0, 1e-9, DX, 1, DY, 1, 0, 0); SINK += *(uint64_t *)DY; }
static void r_daxpy_n(long n) { daxpy_nehalem(n, 0, 0, 1e-9, DX, 1, DY, 1, 0, 0); SINK += *(uint64_t *)DY; }
static void r_saxpy_h(long n) { saxpy_haswell(n, 0, 0, 1e-6f, FX, 1, FY, 1, 0, 0); SINK += *(uint32_t *)FY; }
static void r_ddot_h(long n) { SINK += (uint64_t)ddot_haswell(n, DX, 1, DY, 1); }
static void r_ddot_n(long n) { SINK += (uint64_t)ddot_nehalem(n, DX, 1, DY, 1); }
static void r_sdot_h(long n) { SINK += (uint64_t)sdot_haswell(n, FX, 1, FY, 1); }
// x *= 1 + 2^-52 alternately with its inverse would drift; scale by 1.0 (not 0, which takes a separate zeroing path)
static void r_dscal_h(long n) { dscal_haswell(n, 0, 0, 1.0, DY, 1, 0, 0, 0, 0, 0); SINK += *(uint64_t *)DY; }
// y = alpha A^T x with A n x 4 (column major, lda = n), x of length n: the microkernel loops over the n rows
static void r_dgemv_t(long n) { dgemv_t_haswell(n, 4, 0, 1.0, (double *)AUX, n, DX, 1, DY, 1, dbuf); SINK += *(uint64_t *)DY; }
// float y = alpha A^T x, A n x 4 (lda = n)
static void r_sgemv_t(long n) { sgemv_t_haswell(n, 4, 0, 1.0f, (float *)AUX, n, FX, 1, FY, 1, fbuf); SINK += *(uint32_t *)FY; }
static void prep_gd(long n) { prep_d(n); for (int i = 0; i < 2048; i++) ((double *)AUX)[i] = 0.5 - (double)((i * 53) % 97) / 128.0; }
static void prep_gf(long n) { prep_f(n); for (int i = 0; i < 4096; i++) ((float *)AUX)[i] = 0.5f - (float)((i * 53) % 97) / 128.0f; }
// unit: one element (one row for gemv: 4 matrix elements + 1 vector element)
const kernel KERNELS[] = {
  K("daxpy_haswell", "daxpy_kernel_8", 8, 8, 1024, 2048, prep_d, r_daxpy_h),
  K("daxpy_sandy", "daxpy_kernel_8", 8, 8, 1024, 2048, prep_d, r_daxpy_s),
  K("daxpy_nehalem", "daxpy_kernel_8", 8, 8, 1024, 2048, prep_d, r_daxpy_n),
  K("saxpy_haswell", "saxpy_kernel_16", 4, 4, 2048, 4096, prep_f, r_saxpy_h),
  K("ddot_haswell", "ddot_kernel_8", 16, 0, 1024, 2048, prep_d, r_ddot_h),
  K("ddot_nehalem", "ddot_kernel_8", 16, 0, 1024, 2048, prep_d, r_ddot_n),
  K("sdot_haswell", "sdot_kernel_16", 8, 0, 2048, 4096, prep_f, r_sdot_h),
  K("dscal_haswell", "dscal_kernel_8", 8, 8, 1024, 2048, prep_d, r_dscal_h),
  K("dgemv_t_haswell", "dgemv_kernel_4x4", 40, 0, 256, 512, prep_gd, r_dgemv_t),
  K("sgemv_t_haswell", "sgemv_kernel_4x4", 20, 0, 512, 1024, prep_gf, r_sgemv_t),
};
NK(KERNELS);
