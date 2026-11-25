/* SPDX-License-Identifier: MIT */ // minimp3 (CC0-1.0), float-output build (MINIMP3_FLOAT_OUTPUT): the layer-3 loops whose trip count is a band or sample count
// that can be set to n. minimp3.h is included twice: at global scope as on x86-64 (SSE2 intrinsics, MINIMP3_ONLY_SIMD, so
// have_simd() is the constant 1 and nothing is dispatched at run time) and inside namespace nosimd with MINIMP3_NO_SIMD (the
// portable C paths; the compiler may still vectorize them). Kernels: mp3dec_f32_to_s16 (SSE2 and C), L3_midside_stereo (SSE2
// and C; in place, run on zero data since sum/difference doubles the values every two calls), L3_intensity_stereo_band,
// L3_antialias (SSE2 and C; in-place butterflies with unit-norm coefficients, stable), L3_imdct36 (SSE2) and L3_imdct_short
// over nbands = n, and L12_apply_scf_384 over total_bands = n (stereo_bands = total_bands, so its leading memcpy has size 0;
// scale factors 1.0). The IMDCTs run in place on zero data: with real data their feedback through grbuf/overlap overflows to
// inf within ~1000 calls, and zeros cost the same as normal values on x86. The band loops have short fixed inner loops
// (4, 2x4, 3, 12 iterations) that gcc -O2 keeps as loops; gcc -O3 and clang unroll them into one block per band. The C
// L3_imdct36 is not a kernel (inner loop in gcc/clang -O2, branches in the gcc -O3 loop).
#include "harness.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <immintrin.h>
#define MINIMP3_IMPLEMENTATION
#define MINIMP3_FLOAT_OUTPUT
#include "minimp3.h"
#undef MINIMP3_H
#undef _MINIMP3_IMPLEMENTATION_GUARD
#undef HAVE_SIMD
#undef HAVE_SSE
#undef MINIMP3_ONLY_SIMD
#define MINIMP3_NO_SIMD
#define mp3dec_init nosimd_mp3dec_init
#define mp3dec_decode_frame nosimd_mp3dec_decode_frame
#define mp3dec_f32_to_s16 nosimd_mp3dec_f32_to_s16
namespace nosimd {
#include "minimp3.h"
}
#undef mp3dec_init
#undef mp3dec_decode_frame
#undef mp3dec_f32_to_s16
#define FLAT extern "C" __attribute__((noinline, used, flatten))
static const float WIN[18] = {0.99904822f, 0.99144486f, 0.97629601f, 0.95371695f, 0.92387953f, 0.88701083f,
                              0.84339145f, 0.79335334f, 0.73727734f, 0.04361938f, 0.13052619f, 0.21643961f,
                              0.30070580f, 0.38268343f, 0.46174861f, 0.53729961f, 0.60876143f, 0.67559021f};
static L12_scale_info SCI;
FLAT void k_f32_to_s16_sse(const float *in, int16_t *out, int n) { mp3dec_f32_to_s16(in, out, n); }
FLAT void k_f32_to_s16_c(const float *in, int16_t *out, int n) { nosimd::nosimd_mp3dec_f32_to_s16(in, out, n); }
FLAT void k_midside_sse(float *left, int n) { L3_midside_stereo(left, n); }
FLAT void k_midside_c(float *left, int n) { nosimd::L3_midside_stereo(left, n); }
FLAT void k_intensity(float *left, int n, float kl, float kr) { L3_intensity_stereo_band(left, n, kl, kr); }
FLAT void k_antialias_sse(float *g, int n) { L3_antialias(g, n); }
FLAT void k_antialias_c(float *g, int n) { nosimd::L3_antialias(g, n); }
FLAT void k_imdct36_sse(float *g, float *o, int n) { L3_imdct36(g, o, WIN, n); }
FLAT void k_imdct_short(float *g, float *o, int n) { L3_imdct_short(g, o, n); }
FLAT void k_apply_scf(L12_scale_info *sci, const float *scf, float *dst, int n) {
  sci->total_bands = sci->stereo_bands = (uint8_t)n;
  L12_apply_scf_384(sci, scf, dst);
}
static volatile float KL = 1.0f, KR = 0.75f;
static void prep(long n) {
  (void)n;
  float *in = (float *)IN, *out = (float *)OUT, *aux = (float *)AUX;
  for (int i = 0; i < 4096; i++) in[i] = (float)((i * 37) % 101 - 50) / 64.0f; // f32_to_s16 input, within [-0.79, 0.79]: no clipping
  for (int i = 0; i < 4096; i++) out[i] = 0.25f + (float)((i * 53) % 97) / 128.0f - (float)(i & 1) * 0.6f;
  for (int i = 0; i < 4096; i++) aux[i] = 0.5f + (float)((i * 29) % 89) / 256.0f;
  for (int i = 0; i < 1024; i++) aux[4096 + i] = 1.0f;                     // AUX + 16384: scale factors
  for (int i = 0; i < 6144; i++) ((float *)(AUX + 24576))[i] = 0.0f;      // AUX + 24576: IMDCT grbuf, overlap (zero)
}
static float *IMG() { return (float *)(AUX + 24576); }
static float *IMO() { return (float *)(AUX + 24576 + 12288); }
static void r1(long n) { k_f32_to_s16_sse((const float *)IN, (int16_t *)(OUT + 16384), (int)n * 8); SINK += *(uint32_t *)(OUT + 16448); }
static void r2(long n) { k_f32_to_s16_c((const float *)IN, (int16_t *)(OUT + 20480), (int)n); SINK += *(uint32_t *)(OUT + 20544); }
static void r3(long n) { k_intensity((float *)AUX, (int)n, KL, KR); SINK += *(uint32_t *)(AUX + 2304); }
static void r4(long n) { k_antialias_sse((float *)OUT, (int)n); SINK += *(uint32_t *)(OUT + 72); }
static void r5(long n) { k_antialias_c((float *)OUT, (int)n); SINK += *(uint32_t *)(OUT + 72); }
static void r6(long n) { k_imdct36_sse(IMG(), IMO(), (int)n); SINK += *(uint32_t *)IMG(); }
static void r8(long n) { k_imdct_short(IMG(), IMO(), (int)n); SINK += *(uint32_t *)IMG(); }
static void r10(long n) { k_midside_sse(IMG(), (int)n); SINK += *(uint32_t *)IMG(); }
static void r11(long n) { k_midside_c(IMG(), (int)n); SINK += *(uint32_t *)IMG(); }
static void r9(long n) { k_apply_scf(&SCI, (const float *)(AUX + 16384), (float *)OUT, (int)n); SINK += *(uint32_t *)OUT; }
// units: f32_to_s16_sse one SIMD iteration (8 samples), f32_to_s16_c, midside and intensity one sample, the others one band (18 floats
// of grbuf; overlap 9 floats; apply_scf also the band's 18 floats 576 floats further on and 6 scale factors)
const kernel KERNELS[] = {
  K("f32_to_s16_sse", "k_f32_to_s16_sse", 32, 16, 128, 256, prep, r1),
  K("f32_to_s16_c", "k_f32_to_s16_c", 4, 2, 1024, 2048, prep, r2),
  K("midside_stereo_sse", "k_midside_sse", 0, 8, 256, 512, prep, r10),
  K("midside_stereo_c", "k_midside_c", 0, 8, 256, 512, prep, r11),
  K("intensity_stereo_band", "k_intensity", 0, 8, 256, 512, prep, r3),
  K("antialias_sse", "k_antialias_sse", 0, 72, 64, 128, prep, r4),
  K("antialias_c", "k_antialias_c", 0, 72, 64, 128, prep, r5),
  K("imdct36_sse", "k_imdct36_sse", 0, 108, 64, 128, prep, r6),
  K("imdct_short", "k_imdct_short", 0, 108, 64, 128, prep, r8),
  K("l12_apply_scf_384", "k_apply_scf", 24, 144, 64, 128, prep, r9),
};
NK(KERNELS);
