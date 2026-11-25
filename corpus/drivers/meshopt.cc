/* SPDX-License-Identifier: MIT */ // meshoptimizer (MIT): vertex filters of vertexfilter.cpp (SSE paths, used whenever __SSE2__: identical code in every
// configuration; in place, as in the library) and the delta stages of the vertex codec (static templates: vertexcodec.cpp is
// included here, so the codec's runtime SSSE3 dispatch is bypassed; decodeDeltas4Simd is compiled with
// target("ssse3,popcnt") in the baseline configurations). FTZ/DAZ are set in prep so that repeated in-place float decoding
// cannot hit denormals.
#include "vertexcodec.cpp"
#include "harness.h"
#include <xmmintrin.h>

static void prep(long n) {
  _mm_setcsr(_mm_getcsr() | 0x8040); // FTZ | DAZ
  float *f = (float *)IN;            // unit vectors with positive components for encodeFilterOct (sign branches constant)
  for (long i = 0; i < 4 * n && i < 4096; i += 4)
    f[i] = 0.1f + 0.0007f * (float)(i % 1024), f[i + 1] = 0.9f - 0.0005f * (float)(i % 1024), f[i + 2] = 0.3f, f[i + 3] = 0.5f;
}
static void oct8(long n) { meshopt_decodeFilterOct(OUT, (size_t)n, 4), SINK += OUT[4 * n - 1]; }
static void oct16(long n) { meshopt_decodeFilterOct(OUT, (size_t)n, 8), SINK += OUT[8 * n - 1]; }
static void quat(long n) { meshopt_decodeFilterQuat(OUT, (size_t)n, 8), SINK += OUT[8 * n - 1]; }
static void expf_(long n) { meshopt_decodeFilterExp(OUT, (size_t)n, 4), SINK += OUT[4 * n - 1]; }
static void color8(long n) { meshopt_decodeFilterColor(OUT, (size_t)n, 4), SINK += OUT[4 * n - 1]; }
static void enc_oct(long n) { meshopt_encodeFilterOct(OUT, (size_t)n, 4, 8, (const float *)IN), SINK += OUT[4 * n - 1]; }
static unsigned char lastv[4] = {1, 2, 3, 4};
static void dec_d0(long n) {
  meshopt::decodeDeltas4Simd<0>(IN, OUT, (size_t)n, 4, lastv, 0), SINK += OUT[4 * n - 1];
}
static void dec_d2(long n) {
  meshopt::decodeDeltas4Simd<2>(IN, OUT, (size_t)n, 4, lastv, 3), SINK += OUT[4 * n - 1];
}
static void enc_d(long n) {
  meshopt::encodeDeltas4<unsigned char, false>(OUT, IN + 4, (size_t)n, 4, IN, 0), SINK += OUT[n - 1];
}

const kernel KERNELS[] = {
  K("dec_oct8", "", 4, 4, 1024, 2048, prep, oct8),
  K("dec_oct16", "", 8, 8, 1024, 2048, prep, oct16),
  K("dec_quat", "", 8, 8, 1024, 2048, prep, quat),
  K("dec_exp", "", 4, 4, 1024, 2048, prep, expf_),
  K("dec_color8", "", 4, 4, 1024, 2048, prep, color8),
  K("enc_oct", "meshopt_encodeFilterOct", 16, 4, 512, 1024, prep, enc_oct),
  K("dec_deltas_add8", "", 4, 4, 1024, 2048, prep, dec_d0),
  K("dec_deltas_xor", "", 4, 4, 1024, 2048, prep, dec_d2),
  K("enc_deltas", "", 4, 4, 128, 256, prep, enc_d),
};
NK(KERNELS);
