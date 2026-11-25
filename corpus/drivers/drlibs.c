/* SPDX-License-Identifier: MIT */ // dr_libs (Unlicense OR MIT-0): dr_wav's sample format conversions (s24 -> f32, f32 -> s16 and f64 -> s32 with their NaN /
// clip branches, A-law table lookup -> f32, s16 -> f32) and dr_flac's stereo decorrelation loops (the static per-variant
// functions: s32 left-side scalar, s32 mid-side SSE2, s16 right-side SSE2, s16 mid-side scalar, f32 mid-side SSE2), called
// directly instead of through the drflac__gIsSSE2Supported checks; SSE2 is baseline on x86-64, so no target attributes are
// needed. dr_mp3 is not used (derived from minimp3). Header-only: both implementations are compiled into this driver and each
// kernel is a flattened NOINLINE wrapper. Inputs stay in range (no clipping taken); the FLAC frames are 16-bit (s16, s32:
// unusedBitsPerSample = 16) and 24-bit (f32: unusedBitsPerSample = 8) with no wasted bits, passed in a static drflac.
#include "harness.h"
#define DR_WAV_IMPLEMENTATION
#include "dr_wav.h"
#define DR_FLAC_IMPLEMENTATION
#include "dr_flac.h"
#define FLAT __attribute__((noinline, used, flatten))
typedef const drflac_int32 *CI;
FLAT void k_wav_s24_to_f32(float *o, const drwav_uint8 *i, size_t n) { drwav_s24_to_f32(o, i, n); }
FLAT void k_wav_f32_to_s16(drwav_int16 *o, const float *i, size_t n) { drwav_f32_to_s16(o, i, n); }
FLAT void k_wav_f64_to_s32(drwav_int32 *o, const double *i, size_t n) { drwav_f64_to_s32(o, i, n); }
FLAT void k_wav_alaw_to_f32(float *o, const drwav_uint8 *i, size_t n) { drwav_alaw_to_f32(o, i, n); }
FLAT void k_wav_s16_to_f32(float *o, const drwav_int16 *i, size_t n) { drwav_s16_to_f32(o, i, n); }
FLAT void k_flac_s32_left_side_scalar(drflac *f, drflac_uint64 n, drflac_uint32 u, CI a, CI b, drflac_int32 *o) {
  drflac_read_pcm_frames_s32__decode_left_side__scalar(f, n, u, a, b, o);
}
FLAT void k_flac_s32_mid_side_sse2(drflac *f, drflac_uint64 n, drflac_uint32 u, CI a, CI b, drflac_int32 *o) {
  drflac_read_pcm_frames_s32__decode_mid_side__sse2(f, n, u, a, b, o);
}
FLAT void k_flac_s16_right_side_sse2(drflac *f, drflac_uint64 n, drflac_uint32 u, CI a, CI b, drflac_int16 *o) {
  drflac_read_pcm_frames_s16__decode_right_side__sse2(f, n, u, a, b, o);
}
FLAT void k_flac_s16_mid_side_scalar(drflac *f, drflac_uint64 n, drflac_uint32 u, CI a, CI b, drflac_int16 *o) {
  drflac_read_pcm_frames_s16__decode_mid_side__scalar(f, n, u, a, b, o);
}
FLAT void k_flac_f32_mid_side_sse2(drflac *f, drflac_uint64 n, drflac_uint32 u, CI a, CI b, float *o) {
  drflac_read_pcm_frames_f32__decode_mid_side__sse2(f, n, u, a, b, o);
}
static drflac F16, F24;
static volatile drflac_uint32 U16 = 16, U24 = 8;
static void prep(long n) {
  (void)n;
  for (int i = 0; i < 16384; i++) IN[i] = (unsigned char)(i * 131u + (i >> 7)); // bytes: s24, A-law, s16
  F16.currentFLACFrame.header.bitsPerSample = 16, F24.currentFLACFrame.header.bitsPerSample = 24;
}
// float / double inputs (IN + 16384) are written per kernel family in its own prep, as they share the region
static void prep_f32(long n) { prep(n); float *f = (float *)(IN + 16384); for (int i = 0; i < 4096; i++) f[i] = (float)((i * 37) % 201 - 100) / 128.0f; }
static void prep_f64(long n) { prep(n); double *d = (double *)(IN + 16384); for (int i = 0; i < 2048; i++) d[i] = (double)((i * 37) % 201 - 100) / 128.0; }
static void prep_i16(long n) { // two channels of 16-bit samples as int32 (IN + 16384, IN + 24576)
  prep(n);
  drflac_int32 *a = (drflac_int32 *)(IN + 16384), *b = (drflac_int32 *)(IN + 24576);
  for (int i = 0; i < 2048; i++) a[i] = (i * 2731) % 65536 - 32768, b[i] = (i * 1931) % 32768 - 16384;
}
static void prep_i24(long n) {
  prep(n);
  drflac_int32 *a = (drflac_int32 *)(IN + 16384), *b = (drflac_int32 *)(IN + 24576);
  for (int i = 0; i < 2048; i++) a[i] = (i * 702011) % 16777216 - 8388608, b[i] = (i * 494317) % 8388608 - 4194304;
}
#define CA (CI)(IN + 16384)
#define CB (CI)(IN + 24576)
static void r1(long n) { k_wav_s24_to_f32((float *)OUT, IN, (size_t)n); SINK += *(uint32_t *)(OUT + 64); }
static void r2(long n) { k_wav_f32_to_s16((drwav_int16 *)OUT, (const float *)(IN + 16384), (size_t)n); SINK += *(uint32_t *)(OUT + 64); }
static void r3(long n) { k_wav_f64_to_s32((drwav_int32 *)OUT, (const double *)(IN + 16384), (size_t)n); SINK += *(uint32_t *)(OUT + 64); }
static void r4(long n) { k_wav_alaw_to_f32((float *)OUT, IN, (size_t)n); SINK += *(uint32_t *)(OUT + 64); }
static void r5(long n) { k_wav_s16_to_f32((float *)OUT, (const drwav_int16 *)IN, (size_t)n); SINK += *(uint32_t *)(OUT + 64); }
static void r6(long n) { k_flac_s32_left_side_scalar(&F16, (drflac_uint64)n, U16, CA, CB, (drflac_int32 *)OUT); SINK += *(uint32_t *)(OUT + 64); }
static void r7(long n) { k_flac_s32_mid_side_sse2(&F16, (drflac_uint64)n, U16, CA, CB, (drflac_int32 *)OUT); SINK += *(uint32_t *)(OUT + 64); }
static void r8(long n) { k_flac_s16_right_side_sse2(&F16, (drflac_uint64)n, U16, CA, CB, (drflac_int16 *)OUT); SINK += *(uint32_t *)(OUT + 64); }
static void r9(long n) { k_flac_s16_mid_side_scalar(&F16, (drflac_uint64)n, U16, CA, CB, (drflac_int16 *)OUT); SINK += *(uint32_t *)(OUT + 64); }
static void r10(long n) { k_flac_f32_mid_side_sse2(&F24, (drflac_uint64)n, U24, CA, CB, (float *)OUT); SINK += *(uint32_t *)(OUT + 64); }
// units: one sample (dr_wav) or one stereo frame (dr_flac: one int32 from each channel in, an interleaved pair out; the
// loops handle 4 frames per iteration, n is a multiple of 4 so the scalar tails do not run)
const kernel KERNELS[] = {
  K("wav_s24_to_f32", "k_wav_s24_to_f32", 3, 4, 1024, 2048, prep, r1),
  K("wav_f32_to_s16", "k_wav_f32_to_s16", 4, 2, 1024, 2048, prep_f32, r2),
  K("wav_f64_to_s32", "k_wav_f64_to_s32", 8, 4, 512, 1024, prep_f64, r3),
  K("wav_alaw_to_f32", "k_wav_alaw_to_f32", 1, 4, 1024, 2048, prep, r4),
  K("wav_s16_to_f32", "k_wav_s16_to_f32", 2, 4, 1024, 2048, prep, r5),
  K("flac_s32_left_side_scalar", "k_flac_s32_left_side_scalar", 8, 8, 512, 1024, prep_i16, r6),
  K("flac_s32_mid_side_sse2", "k_flac_s32_mid_side_sse2", 8, 8, 512, 1024, prep_i16, r7),
  K("flac_s16_right_side_sse2", "k_flac_s16_right_side_sse2", 8, 4, 512, 1024, prep_i16, r8),
  K("flac_s16_mid_side_scalar", "k_flac_s16_mid_side_scalar", 8, 4, 512, 1024, prep_i16, r9),
  K("flac_f32_mid_side_sse2", "k_flac_f32_mid_side_sse2", 8, 8, 512, 1024, prep_i24, r10),
};
NK(KERNELS);
