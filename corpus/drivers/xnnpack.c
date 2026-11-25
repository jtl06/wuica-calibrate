/* SPDX-License-Identifier: MIT */ // XNNPACK (BSD-3-Clause): generated f32 / qs8 micro-kernels, each source file compiled standalone (per-file ISA flags in the
// build line, so every configuration runs the named variant; no dispatch). Elementwise kernels: batch in bytes, n a multiple of
// the unroll (no tails). GEMM 1x8: one output block (nc = 8), kc = 4n, packed weights = 8 bias + 8n floats.
#include "harness.h"
#include <stddef.h>
#include <stdint.h>

struct xnn_f32_default_params { char _; };
struct xnn_f32_minmax_params { struct { float min, max; } scalar; };
struct xnn_qs8_add_minmax_params {
  struct {
    int8_t a_zero_point, b_zero_point;
    int32_t bias, a_multiplier, b_multiplier, shift;
    int16_t output_zero_point;
    int8_t output_min, output_max;
  } scalar;
};
#define VBIN(nm) void nm(size_t, const float *, const float *, float *, const struct xnn_f32_default_params *)
VBIN(xnn_f32_vadd_ukernel__scalar_u4);
VBIN(xnn_f32_vmul_ukernel__sse_u8);
VBIN(xnn_f32_vadd_ukernel__avx_u16);
void xnn_f32_vclamp_ukernel__avx_u16(size_t, const float *, float *, const struct xnn_f32_minmax_params *);
#define VSIG(nm) void nm(size_t, const float *, float *, const struct xnn_f32_default_params *)
VSIG(xnn_f32_vsigmoid_ukernel__avx2_rr1_p5_nr2fma_u16);
VSIG(xnn_f32_vsigmoid_ukernel__sse2_rr2_p5_div_u8);
#define RADD(nm) void nm(size_t, const float *, const float *, float *, float *, const void *)
RADD(xnn_f32_raddstoreexpminusmax_ukernel__avx2_rr1_p5_u32_acc2);
RADD(xnn_f32_raddstoreexpminusmax_ukernel__scalar_rr2_p5_u4_acc2);
#define QADD(nm) void nm(size_t, const int8_t *, const int8_t *, int8_t *, const struct xnn_qs8_add_minmax_params *)
QADD(xnn_qs8_vadd_minmax_ukernel__avx2_mul32_ld64_u16);
QADD(xnn_qs8_vadd_minmax_ukernel__sse41_mul16_ld64_u16);
#define GEMM(nm)                                                                                                             \
  void nm(size_t, size_t, size_t, const float *, size_t, const float *, float *, size_t, size_t,                            \
          const struct xnn_f32_minmax_params *)
GEMM(xnn_f32_gemm_minmax_ukernel_1x8__fma3_broadcast);
GEMM(xnn_f32_gemm_minmax_ukernel_1x8__sse_load1);

static const struct xnn_f32_default_params dp;
static const struct xnn_f32_minmax_params relu = {{0.0f, __builtin_inff()}};
static const struct xnn_f32_minmax_params mm = {{-1e30f, 1e30f}};
static const struct xnn_qs8_add_minmax_params qp = {{3, -5, -(3 * (1 << 19)) + 5 * (3 << 18), 1 << 19, 3 << 18, 20, 1, -128, 127}};

// floats in [-10, 10] in IN, [-1, 1] in AUX (6144 floats each = 24 KiB; kernels use at most 1536 + 1536 or 512 + 4104)
static void prep_f32(long n) {
  (void)n;
  float *a = (float *)IN, *b = (float *)AUX;
  for (int i = 0; i < 6144; i++) a[i] = (float)((i * 37) % 2001 - 1000) * 0.01f, b[i] = (float)((i * 53) % 2001 - 1000) * 0.001f;
}
static void prep_i8(long n) {
  (void)n;
  for (int i = 0; i < 8192; i++) IN[i] = (unsigned char)(i * 131 + (i >> 7)), AUX[i] = (unsigned char)(i * 89 + 17);
}
#define F(p) ((float *)(p))
static void s_vadd(long n) { xnn_f32_vadd_ukernel__scalar_u4(n * 4, F(IN), F(AUX), F(OUT), &dp), SINK += OUT[4 * n - 1]; }
static void x_vmul(long n) { xnn_f32_vmul_ukernel__sse_u8(n * 4, F(IN), F(AUX), F(OUT), &dp), SINK += OUT[4 * n - 1]; }
static void a_vadd(long n) { xnn_f32_vadd_ukernel__avx_u16(n * 4, F(IN), F(AUX), F(OUT), &dp), SINK += OUT[4 * n - 1]; }
static void a_relu(long n) { xnn_f32_vclamp_ukernel__avx_u16(n * 4, F(IN), F(OUT), &relu), SINK += OUT[4 * n - 1]; }
static void a2_sigmoid(long n) { xnn_f32_vsigmoid_ukernel__avx2_rr1_p5_nr2fma_u16(n * 4, F(IN), F(OUT), &dp), SINK += OUT[4 * n - 1]; }
static void x2_sigmoid(long n) { xnn_f32_vsigmoid_ukernel__sse2_rr2_p5_div_u8(n * 4, F(IN), F(OUT), &dp), SINK += OUT[4 * n - 1]; }
static const float vmax = 10.0f;
static void a2_raddexp(long n) {
  float s;
  xnn_f32_raddstoreexpminusmax_ukernel__avx2_rr1_p5_u32_acc2(n * 4, F(IN), &vmax, F(OUT), &s, 0);
  SINK += (uint64_t)(s * 1000.0f);
}
static void s_raddexp(long n) {
  float s;
  xnn_f32_raddstoreexpminusmax_ukernel__scalar_rr2_p5_u4_acc2(n * 4, F(IN), &vmax, F(OUT), &s, 0);
  SINK += (uint64_t)(s * 1000.0f);
}
static void a2_qs8add(long n) {
  xnn_qs8_vadd_minmax_ukernel__avx2_mul32_ld64_u16(n, (const int8_t *)IN, (const int8_t *)AUX, (int8_t *)OUT, &qp);
  SINK += OUT[n - 1];
}
static void x41_qs8add(long n) {
  xnn_qs8_vadd_minmax_ukernel__sse41_mul16_ld64_u16(n, (const int8_t *)IN, (const int8_t *)AUX, (int8_t *)OUT, &qp);
  SINK += OUT[n - 1];
}
static void f_gemm1x8(long n) {
  xnn_f32_gemm_minmax_ukernel_1x8__fma3_broadcast(1, 8, n * 4, F(IN), n * 4, F(AUX), F(OUT), 32, 32, &mm);
  SINK += OUT[0];
}
static void x_gemm1x8(long n) {
  xnn_f32_gemm_minmax_ukernel_1x8__sse_load1(1, 8, n * 4, F(IN), n * 4, F(AUX), F(OUT), 32, 32, &mm);
  SINK += OUT[0];
}

const kernel KERNELS[] = {
  K("s_vadd", "xnn_f32_vadd_ukernel__scalar_u4", 8, 4, 768, 1536, prep_f32, s_vadd),
  K("x_vmul", "xnn_f32_vmul_ukernel__sse_u8", 8, 4, 768, 1536, prep_f32, x_vmul),
  K("a_vadd", "xnn_f32_vadd_ukernel__avx_u16", 8, 4, 768, 1536, prep_f32, a_vadd),
  K("a_relu", "xnn_f32_vclamp_ukernel__avx_u16", 4, 4, 768, 1536, prep_f32, a_relu),
  K("a2_sigmoid", "xnn_f32_vsigmoid_ukernel__avx2_rr1_p5_nr2fma_u16", 4, 4, 768, 1536, prep_f32, a2_sigmoid),
  K("x2_sigmoid", "xnn_f32_vsigmoid_ukernel__sse2_rr2_p5_div_u8", 4, 4, 768, 1536, prep_f32, x2_sigmoid),
  K("a2_raddexp", "xnn_f32_raddstoreexpminusmax_ukernel__avx2_rr1_p5_u32_acc2", 4, 4, 768, 1536, prep_f32, a2_raddexp),
  K("s_raddexp", "xnn_f32_raddstoreexpminusmax_ukernel__scalar_rr2_p5_u4_acc2", 4, 4, 768, 1536, prep_f32, s_raddexp),
  K("a2_qs8add", "xnn_qs8_vadd_minmax_ukernel__avx2_mul32_ld64_u16", 2, 1, 3072, 6144, prep_i8, a2_qs8add),
  K("x41_qs8add", "xnn_qs8_vadd_minmax_ukernel__sse41_mul16_ld64_u16", 2, 1, 3072, 6144, prep_i8, x41_qs8add),
  K("f_gemm1x8", "xnn_f32_gemm_minmax_ukernel_1x8__fma3_broadcast", 36, 0, 256, 512, prep_f32, f_gemm1x8),
  K("x_gemm1x8", "xnn_f32_gemm_minmax_ukernel_1x8__sse_load1", 36, 0, 256, 512, prep_f32, x_gemm1x8),
};
NK(KERNELS);
