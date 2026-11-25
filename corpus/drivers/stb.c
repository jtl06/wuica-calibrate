/* SPDX-License-Identifier: MIT */ // stb_image (MIT or public domain): YCbCr to RGB rows (C and SSE2) and 2x horizontal / 2x2 chroma upsampling (C and SSE2),
// the static functions of stb_image.h called directly.
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#include "harness.h"
#include "stb_image.h"
static void prep(long n) { (void)n; }
static void ry(long n) { stbi__YCbCr_to_RGB_row(OUT, IN, IN + 4096, AUX, (int)n, 4); }
#ifdef STBI_SSE2
static void rys(long n) { stbi__YCbCr_to_RGB_simd(OUT, IN, IN + 4096, AUX, (int)n, 4); }
static void rhv2s(long n) { SINK += (uintptr_t)stbi__resample_row_hv_2_simd(OUT, IN, AUX, (int)n, 2); }
#endif
static void rh2(long n) { SINK += (uintptr_t)stbi__resample_row_h_2(OUT, IN, AUX, (int)n, 2); }
static void rhv2(long n) { SINK += (uintptr_t)stbi__resample_row_hv_2(OUT, IN, AUX, (int)n, 2); }
const kernel KERNELS[] = {
  K("ycbcr_rgb", "stbi__YCbCr_to_RGB_row", 1, 4, 1024, 2048, prep, ry),
  K("resample_h2", "stbi__resample_row_h_2", 1, 2, 2048, 4096, prep, rh2),
  K("resample_hv2", "stbi__resample_row_hv_2", 1, 2, 2048, 4096, prep, rhv2),
#ifdef STBI_SSE2
  K("ycbcr_rgb_sse2", "stbi__YCbCr_to_RGB_simd", 1, 4, 1024, 2048, prep, rys),
  K("resample_hv2_sse2", "stbi__resample_row_hv_2_simd", 1, 2, 2048, 4096, prep, rhv2s),
#endif
};
NK(KERNELS);
