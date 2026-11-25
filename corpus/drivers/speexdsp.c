/* SPDX-License-Identifier: MIT */ // speexdsp (BSD-3-Clause), float build: the resampler's direct and interpolating filter kernels from resample.c (static, so
// the .c is included) on a hand-filled state with filt_len = n and one output sample per call (the tap loop is the n loop),
// the SSE/SSE2 inner products of resample_sse.h (included under renamed names), and echo-canceller helpers of mdf.c (inner
// product, power-spectrum accumulate, weighted conjugate spectral product, DC notch filter with its memory reset per call).
#include "harness.h"
#include "config.h"
#include "resample.c"
#include "mdf.c"
#define inner_product_single sse_inner_product_single
#define interpolate_product_single sse_interpolate_product_single
#define inner_product_double sse_inner_product_double
#define interpolate_product_double sse_interpolate_product_double
#define USE_SSE2
#include "resample_sse.h"
#define FLAT __attribute__((noinline, used, flatten))
#define OS 8
static SpeexResamplerState st;
static spx_int32_t lsamp[1];
static spx_uint32_t sfrac[1];
static float *T, *X, *Y; // sinc table (AUX), input (IN), second input (IN + 8 KiB)
static float interp[4] = {0.1f, 0.6f, 0.25f, 0.05f};
static void setst(int n) { st.filt_len = (spx_uint32_t)n, lsamp[0] = 0, sfrac[0] = 0; }
FLAT int k_direct_single(int n) { spx_uint32_t il = 1, ol = 1; setst(n); return resampler_basic_direct_single(&st, 0, X, &il, (float *)OUT, &ol); }
FLAT int k_direct_double(int n) { spx_uint32_t il = 1, ol = 1; setst(n); return resampler_basic_direct_double(&st, 0, X, &il, (float *)OUT, &ol); }
FLAT int k_interp_single(int n) { spx_uint32_t il = 1, ol = 1; setst(n); return resampler_basic_interpolate_single(&st, 0, X, &il, (float *)OUT, &ol); }
FLAT float k_sse_inner_single(int n) { return sse_inner_product_single(T, X, (unsigned)n); }
FLAT double k_sse2_inner_double(int n) { return sse_inner_product_double(T, X, (unsigned)n); }
FLAT float k_sse_interp_single(int n) { return sse_interpolate_product_single(X, T + 2, (unsigned)n, OS, interp); }
FLAT float k_mdf_inner_prod(int n) { return mdf_inner_prod(X, Y, 2 * n); }
FLAT void k_power_spectrum_accum(int n) { power_spectrum_accum(X, (float *)OUT, 2 * n + 2); }
FLAT void k_weighted_spectral_mul_conj(int n) { weighted_spectral_mul_conj(T, 0.7f, X, Y, (float *)OUT, 2 * n + 2); }
FLAT void k_dc_notch(int n) { spx_mem_t mem[2] = {0, 0}; filter_dc_notch16((const spx_int16_t *)(IN + 16384), 0.982f, (float *)OUT, n, mem, 1); }
static void prep(long n) {
  (void)n;
  float *a = (float *)AUX, *x = (float *)IN, *o = (float *)OUT;
  for (int i = 0; i < 4096; i++) x[i] = 0.25f + (float)((i * 37) % 101) / 128.0f; // X, Y
  for (int i = 0; i < 4200; i++) a[i] = 0.5f - (float)((i * 53) % 97) / 128.0f;
  for (int i = 0; i < 4096; i++) o[i] = 0;
  spx_int16_t *s = (spx_int16_t *)(IN + 16384);
  for (int i = 0; i < 2048; i++) s[i] = (spx_int16_t)((((unsigned)i * 2654435761u) >> 19) & 0x3fff) - 0x2000;
  T = a, X = x, Y = x + 2048;
  st.last_sample = lsamp, st.samp_frac_num = sfrac, st.sinc_table = T, st.out_stride = 1, st.int_advance = 1;
  st.frac_advance = 0, st.den_rate = 1, st.oversample = OS, st.nb_channels = 1;
}
static void r1(long n) { SINK += k_direct_single((int)n) + *(uint32_t *)OUT; }
static void r2(long n) { SINK += k_direct_double((int)n) + *(uint32_t *)OUT; }
static void r3(long n) { SINK += k_interp_single((int)n) + *(uint32_t *)OUT; }
static void r4(long n) { SINK += (uint64_t)k_sse_inner_single((int)n); }
static void r5(long n) { SINK += (uint64_t)k_sse2_inner_double((int)n); }
static void r6(long n) { SINK += (uint64_t)k_sse_interp_single((int)n); }
static void r7(long n) { SINK += (uint64_t)k_mdf_inner_prod((int)n); }
static void r8(long n) { k_power_spectrum_accum((int)n); SINK += *(uint32_t *)OUT; }
static void r9(long n) { k_weighted_spectral_mul_conj((int)n); SINK += *(uint32_t *)OUT; }
static void r10(long n) { k_dc_notch((int)n); SINK += *(uint32_t *)OUT; }
// unit: one tap / one sample / one complex bin (bytes of the streamed input / output per unit; tables extra)
const kernel KERNELS[] = {
  K("resampler_direct_single", "k_direct_single", 4, 0, 1024, 2048, prep, r1),
  K("resampler_direct_double", "k_direct_double", 4, 0, 1024, 2048, prep, r2),
  K("resampler_interp_single", "k_interp_single", 4, 0, 256, 512, prep, r3),
  K("sse_inner_product_single", "k_sse_inner_single", 4, 0, 1024, 2048, prep, r4),
  K("sse2_inner_product_double", "k_sse2_inner_double", 4, 0, 1024, 2048, prep, r5),
  K("sse_interpolate_product", "k_sse_interp_single", 4, 0, 256, 512, prep, r6),
  K("mdf_inner_prod", "k_mdf_inner_prod", 8, 0, 512, 1024, prep, r7),
  K("power_spectrum_accum", "k_power_spectrum_accum", 8, 4, 512, 1024, prep, r8),
  K("weighted_spectral_mul_conj", "k_weighted_spectral_mul_conj", 8, 8, 256, 512, prep, r9),
  K("filter_dc_notch16", "k_dc_notch", 2, 4, 1024, 2048, prep, r10),
};
NK(KERNELS);
