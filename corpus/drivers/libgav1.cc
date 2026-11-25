/* SPDX-License-Identifier: MIT */ // libgav1 (Apache-2.0): dsp C and SSE4.1 functions, 8 bits per component. Each implementation is installed once by its own
// *Init_C / *Init_SSE4_1 function (no CPU detection: DspInit and the run-time dispatch are not compiled) into a driver-owned
// table and its pointer saved before the next Init overwrites the entry; the kernels call those saved pointers.
// LIBGAV1_ENABLE_ALL_DSP_FUNCTIONS=1 makes the C Init install the C functions even in -march=x86-64-v3 builds.
#include "src/dsp/average_blend.h"
#include "src/dsp/distance_weighted_blend.h"
#include "src/dsp/dsp.h"
#include "src/dsp/super_res.h"
#include "src/dsp/x86/average_blend_sse4.h"
#include "src/dsp/x86/distance_weighted_blend_sse4.h"
#include "src/dsp/x86/mask_blend_sse4.h"
#include "src/dsp/x86/motion_vector_search_sse4.h"
#include "src/dsp/x86/super_res_sse4.h"
#include "harness.h"

namespace libgav1 {
namespace dsp_internal {
dsp::Dsp *GetWritableDspTable(int /*bitdepth*/) { // replaces dsp.cc: one table, 8 bpc only (LIBGAV1_MAX_BITDEPTH=8)
  static dsp::Dsp table;
  return &table;
}
} // namespace dsp_internal
} // namespace libgav1

using namespace libgav1;
using namespace libgav1::dsp;

static AverageBlendFunc c_avg, s_avg;
static DistanceWeightedBlendFunc c_dw, s_dw;
static MaskBlendFunc s_mask;
static SuperResFunc c_sr, s_sr;
static SuperResCoefficientsFunc s_sr_coef;
static MvProjectionCompoundFunc s_mvp;

static void init(void) {
  static bool done;
  if (done) return;
  done = true;
  Dsp *d = libgav1::dsp_internal::GetWritableDspTable(8);
  AverageBlendInit_C(), c_avg = d->average_blend;
  AverageBlendInit_SSE4_1(), s_avg = d->average_blend;
  DistanceWeightedBlendInit_C(), c_dw = d->distance_weighted_blend;
  DistanceWeightedBlendInit_SSE4_1(), s_dw = d->distance_weighted_blend;
  MaskBlendInit_SSE4_1(), s_mask = d->mask_blend[0][0];
  SuperResInit_C(), c_sr = d->super_res;
  SuperResInit_SSE4_1(), s_sr = d->super_res, s_sr_coef = d->super_res_coefficients;
  MotionVectorSearchInit_SSE4_1(), s_mvp = d->mv_projection_compound[0];
}

// super-resolution 2x upscale: n units = n source pixels -> 2n output pixels
static const int SR_STEP = 1 << (kSuperResScaleBits - 1), SR_X0 = 1 << (kSuperResExtraBits - 1);
#define SR_SRC (IN + 64)
#define SR_COEF (AUX + 16384)
#define T1 ((const int16_t *)(IN + 16384))
#define T2 ((const int16_t *)(IN + 16384 + 8192))
#define MVS ((const MotionVector *)(IN + 16384))
#define MVOFF ((const int8_t *)(IN + 8192))

static void prep(long n) {
  init();
  for (long i = 0; i < 16384; i++) IN[i] = (unsigned char)(i * 7 + (i >> 5));
  int16_t *t = (int16_t *)(IN + 16384); // compound predictions; also motion vectors (int16 pairs)
  for (long i = 0; i < 8192; i++) t[i] = (int16_t)((i * 997) % 16000 - 4000);
  int8_t *o = (int8_t *)MVOFF; // temporal reference offsets in [1, 31]
  for (long i = 0; i < 4096; i++) o[i] = (int8_t)(1 + (i * 7) % 31);
  for (long i = 0; i < 8192; i++) AUX[i] = (unsigned char)((i * 5) % 65); // blend masks: [0, 64]
  (void)n;
}
static void prep_sr(long n) {
  prep(n);
  s_sr_coef(2 * (int)n, SR_X0, SR_STEP, SR_COEF); // SSE4.1 upscale filter per output pixel (8 bytes), largest width
}

static void c_avg_blend(long n) { c_avg(T1, T2, (int)n, 1, OUT, n), SINK += OUT[n - 1]; }
static void s_avg_blend(long n) { s_avg(T1, T2, (int)n / 2, 2, OUT, n / 2), SINK += OUT[n - 1]; }
static void c_dw_blend(long n) { c_dw(T1, T2, 9, 7, (int)n, 1, OUT, n), SINK += OUT[n - 1]; }
static void s_dw_blend(long n) { s_dw(T1, T2, 9, 7, (int)n / 2, 2, OUT, n / 2), SINK += OUT[n - 1]; }
static void s_mask_blend(long n) { s_mask(T1, T2, n, AUX, n, (int)n, 1, OUT, n), SINK += OUT[n - 1]; }
static void c_superres(long n) {
  c_sr(nullptr, SR_SRC, 0, 1, (int)n, 2 * (int)n, SR_X0, SR_STEP, OUT, 0), SINK += OUT[2 * n - 1];
}
static void s_superres(long n) {
  s_sr(SR_COEF, SR_SRC, 0, 1, (int)n, 2 * (int)n, SR_X0, SR_STEP, OUT, 0), SINK += OUT[2 * n - 1];
}
static void s_mvproj(long n) {
  static const int offs[2] = {3, -5};
  s_mvp(MVS, MVOFF, offs, (int)n, (CompoundMotionVector *)OUT), SINK += OUT[8 * n - 1];
}

const kernel KERNELS[] = {
  K("c_avg_blend", "", 4, 1, 2048, 4096, prep, c_avg_blend),
  K("s_avg_blend", "", 4, 1, 2048, 4096, prep, s_avg_blend),
  K("c_dw_blend", "", 4, 1, 2048, 4096, prep, c_dw_blend),
  K("s_dw_blend", "", 4, 1, 2048, 4096, prep, s_dw_blend),
  K("s_mask_blend", "", 5, 1, 2048, 4096, prep, s_mask_blend),
  K("c_superres", "", 1, 2, 2048, 4096, prep, c_superres),
  K("s_superres", "", 17, 2, 512, 1024, prep_sr, s_superres),
  K("s_mvproj", "", 5, 8, 512, 1024, prep, s_mvproj),
};
NK(KERNELS);
