/* SPDX-License-Identifier: MIT */ // libjxl (BSD-3-Clause): the self-contained float pixel loops of lib/jxl/alpha.cc (alpha blending, weighted add, multiply
// blending, (un)premultiplication), which do not use Highway (the rest of libjxl's pixel code is Highway with dynamic dispatch
// and is not used). One row of n pixels, planar float channels. PerformAlphaBlending is called with clamp = false: its
// clamp test sits inside the loop, and gcc -O2 branches around the clamp on every pixel when it is true.
#include "lib/jxl/alpha.h"
#include "harness.h"

using namespace jxl;

// float planes of up to 1024 pixels each: IN holds 8 planes (bg r g b a, fg r g b a), AUX 4 planes, OUT 4 planes
static float *plane(unsigned char *base, int i) { return (float *)(base + 4096 * i); }

static void prep(long n) {
  for (int p = 0; p < 8; p++)
    for (long i = 0; i < 1024; i++) {
      float v = (float)((i * 37 + p * 101) % 1000) / 1000.f;
      plane(IN, p)[i] = (p == 3 || p == 7) ? 0.05f + 0.9f * v : v; // alpha planes in [0.05, 0.95]
    }
  for (int p = 0; p < 4; p++)
    for (long i = 0; i < 1024; i++) plane(AUX, p)[i] = p == 3 ? 1.f : (float)((i * 13 + p) % 997) / 997.f;
  (void)n;
}

static void blend_premul(long n) {
  AlphaBlendingInputLayer bg = {plane(IN, 0), plane(IN, 1), plane(IN, 2), plane(IN, 3)};
  AlphaBlendingInputLayer fg = {plane(IN, 4), plane(IN, 5), plane(IN, 6), plane(IN, 7)};
  AlphaBlendingOutput out = {plane(OUT, 0), plane(OUT, 1), plane(OUT, 2), plane(OUT, 3)};
  PerformAlphaBlending(bg, fg, out, (size_t)n, true, false), SINK += OUT[4 * n - 1];
}
static void blend_straight(long n) {
  AlphaBlendingInputLayer bg = {plane(IN, 0), plane(IN, 1), plane(IN, 2), plane(IN, 3)};
  AlphaBlendingInputLayer fg = {plane(IN, 4), plane(IN, 5), plane(IN, 6), plane(IN, 7)};
  AlphaBlendingOutput out = {plane(OUT, 0), plane(OUT, 1), plane(OUT, 2), plane(OUT, 3)};
  PerformAlphaBlending(bg, fg, out, (size_t)n, false, false), SINK += OUT[4 * n - 1];
}
static void blend_plane(long n) { // one colour plane, straight alpha
  PerformAlphaBlending(plane(IN, 0), plane(IN, 3), plane(IN, 4), plane(IN, 7), plane(OUT, 0), (size_t)n, false, false);
  SINK += OUT[4 * n - 1];
}
static void weighted_add(long n) {
  PerformAlphaWeightedAdd(plane(IN, 0), plane(IN, 4), plane(IN, 7), plane(OUT, 0), (size_t)n, true);
  SINK += OUT[4 * n - 1];
}
static void mul_blend(long n) { PerformMulBlending(plane(IN, 0), plane(IN, 4), plane(OUT, 0), (size_t)n, true), SINK += OUT[4 * n - 1]; }
// in place on AUX planes with alpha 1 (values stay finite and normal however often it runs)
static void premul(long n) {
  PremultiplyAlpha(plane(AUX, 0), plane(AUX, 1), plane(AUX, 2), plane(AUX, 3), (size_t)n), SINK += AUX[4 * n - 1];
}
static void unpremul(long n) {
  UnpremultiplyAlpha(plane(AUX, 0), plane(AUX, 1), plane(AUX, 2), plane(AUX, 3), (size_t)n), SINK += AUX[4 * n - 1];
}

const kernel KERNELS[] = {
  K("blend_premul", "_ZN3jxl20PerformAlphaBlendingERKNS_23AlphaBlendingInputLayerES2_RKNS_19AlphaBlendingOutputEmbb", 32, 16, 256, 512, prep, blend_premul),
  K("blend_straight", "_ZN3jxl20PerformAlphaBlendingERKNS_23AlphaBlendingInputLayerES2_RKNS_19AlphaBlendingOutputEmbb", 32, 16, 256, 512, prep, blend_straight),
  K("blend_plane", "_ZN3jxl20PerformAlphaBlendingEPKfS1_S1_S1_Pfmbb", 16, 4, 512, 1024, prep, blend_plane),
  K("weighted_add", "_ZN3jxl23PerformAlphaWeightedAddEPKfS1_S1_Pfmb", 12, 4, 512, 1024, prep, weighted_add),
  K("mul_blend", "_ZN3jxl18PerformMulBlendingEPKfS1_Pfmb", 8, 4, 512, 1024, prep, mul_blend),
  K("premul", "_ZN3jxl16PremultiplyAlphaEPfS0_S0_PKfm", 16, 12, 512, 1024, prep, premul),
  K("unpremul", "_ZN3jxl18UnpremultiplyAlphaEPfS0_S0_PKfm", 16, 12, 512, 1024, prep, unpremul),
};
NK(KERNELS);
