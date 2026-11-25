/* SPDX-License-Identifier: MIT */ // Speex codec (libspeex, BSD-3-Clause), float build with the SSE overrides (distinct from speexdsp): the order-10 SSE
// pole-zero, all-pole and order-8 all-zero filters of filters_sse.h (filter_mem16_10, iir_mem16_10, fir_mem16_8; stable
// coefficients, memory reset per call), the SSE inner product of ltp_sse.h, the encoder's biquad high-pass filter, signal
// scaling, RMS, LPC bandwidth expansion (bw_lpc with gamma = 1 over n coefficients), sanitize_values32 (values in range) and
// the stereo encoder's energy/downmix loop (speex_encode_stereo; its O(1) bit packing follows the loop, the bit buffer is
// reset per call). Each call: one loop of n samples.
#include "harness.h"
#include "config.h"
#include "arch.h"
#include "filters.h"
#include "ltp.h"
#include "speex/speex_bits.h"
#include "speex/speex_stereo.h"
void filter_mem16_10(const float *x, const float *num, const float *den, float *y, int N, int ord, float *mem);
void iir_mem16_10(const float *x, const float *den, float *y, int N, int ord, float *mem);
void fir_mem16_8(const float *x, const float *num, float *y, int N, int ord, float *mem);
static const float DEN[10] = {-0.4f, 0.2f, -0.1f, 0.05f, -0.02f, 0.01f, -0.005f, 0.002f, -0.001f, 0.0005f}; // sum |a| < 1
static const float NUM[10] = {0.3f, -0.2f, 0.1f, -0.05f, 0.03f, -0.02f, 0.01f, -0.005f, 0.002f, -0.001f};
static float *X, *Y;      // X: IN (n floats), Y: IN + 8 KiB (second input) ; outputs to OUT
static float LPC[2048];
static volatile float GAMMA = 1.0f;
static SpeexBits bits;
static void prep(long n) {
  (void)n;
  float *x = (float *)IN;
  for (int i = 0; i < 4096; i++) x[i] = 0.25f + (float)((i * 37) % 101) / 128.0f - 0.5f; // X and Y
  for (int i = 0; i < 2048; i++) LPC[i] = 0.5f - (float)((i * 53) % 97) / 128.0f;
  X = x, Y = x + 2048;
}
static void prep_stereo(long n) {
  (void)n;
  float *a = (float *)AUX;
  for (int i = 0; i < 4096; i++) a[i] = 0.25f + (float)((i * 37) % 101) / 128.0f;
  speex_bits_init(&bits);
}
static void r_filter10(long n) { float mem[10] = {0}; filter_mem16_10(X, NUM, DEN, (float *)OUT, (int)n, 10, mem); SINK += *(uint32_t *)OUT; }
static void r_iir10(long n) { float mem[10] = {0}; iir_mem16_10(X, DEN, (float *)OUT, (int)n, 10, mem); SINK += *(uint32_t *)OUT; }
static void r_fir8(long n) { float mem[8] = {0}; fir_mem16_8(X, NUM, (float *)OUT, (int)n, 8, mem); SINK += *(uint32_t *)OUT; }
static void r_inner(long n) { SINK += (uint64_t)(1000.f * inner_prod(X, Y, (int)n)); }
static void r_highpass(long n) { spx_mem_t mem[2] = {0, 0}; highpass(X, (float *)OUT, (int)n, 0, mem); SINK += *(uint32_t *)OUT; }
static void r_mul(long n) { signal_mul(X, (float *)OUT, 0.75f, (int)n); SINK += *(uint32_t *)OUT; }
static void r_rms(long n) { SINK += (uint64_t)(1000.f * compute_rms(X, (int)n)); }
static void r_bw(long n) { bw_lpc(GAMMA, LPC, (float *)OUT, (int)n); SINK += *(uint32_t *)OUT; }
static void r_sanitize(long n) { sanitize_values32(X, -10.f, 10.f, (int)n); SINK += *(uint32_t *)X; }
static void r_stereo(long n) { speex_bits_reset(&bits); speex_encode_stereo((float *)AUX, (int)n, &bits); SINK += *(uint32_t *)AUX; }
const kernel KERNELS[] = {
  K("filter_mem16_10_sse", "filter_mem16_10", 4, 4, 1024, 2048, prep, r_filter10),
  K("iir_mem16_10_sse", "iir_mem16_10", 4, 4, 1024, 2048, prep, r_iir10),
  K("fir_mem16_8_sse", "fir_mem16_8", 4, 4, 1024, 2048, prep, r_fir8),
  K("inner_prod_sse", "inner_prod", 8, 0, 1024, 2048, prep, r_inner),
  K("highpass", "highpass", 4, 4, 1024, 2048, prep, r_highpass),
  K("signal_mul", "signal_mul", 4, 4, 1024, 2048, prep, r_mul),
  K("compute_rms", "compute_rms", 4, 0, 1024, 2048, prep, r_rms),
  K("bw_lpc", "bw_lpc", 4, 4, 1024, 2048, prep, r_bw),
  K("sanitize_values32", "sanitize_values32", 4, 4, 1024, 2048, prep, r_sanitize),
  K("encode_stereo", "speex_encode_stereo", 8, 4, 1024, 2048, prep_stereo, r_stereo),
};
NK(KERNELS);
