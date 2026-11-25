/* SPDX-License-Identifier: MIT */ // libwebp (BSD-3-Clause): src/dsp row functions: lossless predictor add / add-green / inverse color transform / BGRA->RGB,
// ARGB->Y conversion, alpha-plane unfilters. C, SSE2, SSE4.1 and AVX2 variants are obtained without CPU detection: the generic
// init runs with VP8GetCPUInfo = NULL (C pointers only), then each per-ISA init (files compiled with -msse4.1 / -mavx2) is called
// and the pointer it installs is copied into a driver static. All three measurement machines have AVX2.
#include "harness.h"
#include "src/dsp/dsp.h"
#include "src/dsp/lossless.h"
#include "src/dsp/cpu.h"

extern VP8CPUInfo VP8GetCPUInfo;
extern void VP8LDspInitSSE2(void), VP8LDspInitSSE41(void), VP8LDspInitAVX2(void);
extern void WebPInitConvertARGBToYUVSSE2(void), WebPInitConvertARGBToYUVSSE41(void);
extern void VP8FiltersInitSSE2(void);

static VP8LPredictorAddSubFunc c_padd1_f, a_padd1_f, c_padd13_f, s_padd13_f;
static VP8LProcessDecBlueAndRedFunc c_addg_f, a_addg_f;
static VP8LTransformColorInverseFunc c_cinv_f, s_cinv_f;
static VP8LConvertFunc c_torgb_f, s41_torgb_f;
static void (*c_argbtoy_f)(const uint32_t *, uint8_t *, int), (*s_argbtoy_f)(const uint32_t *, uint8_t *, int);
static WebPUnfilterFunc c_gunf_f, s_gunf_f, s_hunf_f;
static int inited;

static void init(void) {
  if (inited) return;
  inited = 1;
  VP8GetCPUInfo = NULL; // generic inits install the C functions only
  VP8LDspInit();
  WebPInitConvertARGBToYUV();
  VP8FiltersInit();
  c_padd1_f = VP8LPredictorsAdd_C[1], c_padd13_f = VP8LPredictorsAdd_C[13];
  c_addg_f = VP8LAddGreenToBlueAndRed, c_cinv_f = VP8LTransformColorInverse, c_torgb_f = VP8LConvertBGRAToRGB;
  c_argbtoy_f = WebPConvertARGBToY, c_gunf_f = WebPUnfilters[WEBP_FILTER_GRADIENT];
  VP8LDspInitSSE2();
  s_padd13_f = VP8LPredictorsAdd_SSE[13], s_cinv_f = VP8LTransformColorInverse;
  VP8LDspInitSSE41();
  s41_torgb_f = VP8LConvertBGRAToRGB;
  VP8LDspInitAVX2();
  a_padd1_f = VP8LPredictorsAdd[1], a_addg_f = VP8LAddGreenToBlueAndRed;
  WebPInitConvertARGBToYUVSSE2();
  s_argbtoy_f = WebPConvertARGBToY;
  VP8FiltersInitSSE2();
  s_gunf_f = WebPUnfilters[WEBP_FILTER_GRADIENT], s_hunf_f = WebPUnfilters[WEBP_FILTER_HORIZONTAL];
  if (!c_padd1_f || !a_padd1_f || !c_padd13_f || !s_padd13_f || !c_addg_f || !a_addg_f || !c_cinv_f || !s_cinv_f ||
      !c_torgb_f || !s41_torgb_f || !c_argbtoy_f || !s_argbtoy_f || !c_gunf_f || !s_gunf_f || !s_hunf_f || a_padd1_f == c_padd1_f ||
      s_cinv_f == c_cinv_f || s41_torgb_f == c_torgb_f || s_argbtoy_f == c_argbtoy_f || s_gunf_f == c_gunf_f)
    __builtin_trap();
}
// gradient unfilters: previous row = zeros and residuals alternating +1/-1, so that the output alternates 1, 0 and the C
// predictor's clamp branch is never taken
#define ZERO (AUX + 16384)
#define RES (AUX + 32768)
static void prep(long n) {
  init();
  for (long i = 0; i < n + 64; i++) ZERO[i] = 0, RES[i] = (i & 1) ? 255 : 1;
}

static const VP8LMultipliers mul = {37, 201, 90};
#define IN32 ((const uint32_t *)IN)
#define OUT32 ((uint32_t *)(OUT + 64)) // out[-1] is read by the predictors
#define UP32 ((const uint32_t *)(AUX + 64))
static void c_padd1(long n) { c_padd1_f(IN32, UP32, (int)n, OUT32), SINK += OUT32[n - 1]; }
static void a_padd1(long n) { a_padd1_f(IN32, UP32, (int)n, OUT32), SINK += OUT32[n - 1]; }
static void c_addg(long n) { c_addg_f(IN32, (int)n, OUT32), SINK += OUT32[n - 1]; }
static void a_addg(long n) { a_addg_f(IN32, (int)n, OUT32), SINK += OUT32[n - 1]; }
static void c_cinv(long n) { c_cinv_f(&mul, IN32, (int)n, OUT32), SINK += OUT32[n - 1]; }
static void c_torgb(long n) { c_torgb_f(IN32, (int)n, OUT), SINK += OUT[3 * n - 1]; }
static void s41_torgb(long n) { s41_torgb_f(IN32, (int)n, OUT), SINK += OUT[3 * n - 1]; }
static void c_argbtoy(long n) { c_argbtoy_f(IN32, OUT, (int)n), SINK += OUT[n - 1]; }
static void c_gunf(long n) { c_gunf_f(ZERO, RES, OUT, (int)n), SINK += OUT[n - 1]; }
static void s_gunf(long n) { s_gunf_f(ZERO, RES, OUT, (int)n), SINK += OUT[n - 1]; }

const kernel KERNELS[] = {
  K("c_padd1", "PredictorAdd1_C", 4, 4, 1024, 2048, prep, c_padd1),
  K("a_padd1", "PredictorAdd1_AVX2", 4, 4, 1024, 2048, prep, a_padd1),
  K("c_addgreen", "VP8LAddGreenToBlueAndRed_C", 4, 4, 1024, 2048, prep, c_addg),
  K("a_addgreen", "AddGreenToBlueAndRed_AVX2", 4, 4, 1024, 2048, prep, a_addg),
  K("c_colorinv", "VP8LTransformColorInverse_C", 4, 4, 1024, 2048, prep, c_cinv),
  K("c_torgb", "VP8LConvertBGRAToRGB_C", 4, 3, 1024, 2048, prep, c_torgb),
  K("s41_torgb", "ConvertBGRAToRGB_SSE41", 4, 3, 1024, 2048, prep, s41_torgb),
  K("c_argbtoy", "ConvertARGBToY_C", 4, 1, 1024, 2048, prep, c_argbtoy),
  K("c_gradunf", "GradientUnfilter_C", 1, 1, 4096, 8192, prep, c_gunf),
  K("s_gradunf", "GradientUnfilter_SSE2", 1, 1, 4096, 8192, prep, s_gunf),
};
NK(KERNELS);
