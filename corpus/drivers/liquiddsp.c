/* SPDX-License-Identifier: MIT */ // liquid-dsp (MIT): dot products (real/real, complex input with real taps, complex/complex) in the portable, SSE and AVX
// variants (target attributes; called directly, not through the run-time selection), the AVX-512 ones under __AVX512F__, and
// the sum of squares (portable, SSE and AVX files, the last two renamed in the build line). One object per type is made at 2048
// taps in prep; its tap count is set to n before each call (mirror of struct dotprod_*_s from dotprod.proto.c).
#include "harness.h"
#include <complex.h>
#include "liquid.h"
struct rq { float *h; unsigned int n; void *ex; };           // dotprod_rrrf_s, dotprod_crcf_s
struct cq { float *hi, *hq; unsigned int n; void *ex; };     // dotprod_cccf_s
int dotprod_rrrf_execute_sse(dotprod_rrrf, float *, float *);
int dotprod_rrrf_execute_avx(dotprod_rrrf, float *, float *);
int dotprod_rrrf_execute_avx512(dotprod_rrrf, float *, float *);
int dotprod_crcf_execute_port(dotprod_crcf, float complex *, float complex *);
int dotprod_crcf_execute_sse(dotprod_crcf, float complex *, float complex *);
int dotprod_crcf_execute_avx(dotprod_crcf, float complex *, float complex *);
int dotprod_crcf_execute_avx512(dotprod_crcf, float complex *, float complex *);
int dotprod_cccf_execute_port(dotprod_cccf, float complex *, float complex *);
int dotprod_cccf_execute_avx(dotprod_cccf, float complex *, float complex *);
float lsse_sumsqf(float *, unsigned int);
float lavx_sumsqf(float *, unsigned int);
static dotprod_rrrf qr;
static dotprod_crcf qc;
static dotprod_cccf qcc;
static float *X; // IN
static void prep(long n) {
  (void)n;
  static float h[4096];
  float *x = (float *)IN;
  X = x;
  for (int i = 0; i < 4096; i++) x[i] = 0.25f + (float)((i * 37) % 101) / 128.0f;
  for (int i = 0; i < 4096; i++) h[i] = 0.5f - (float)((i * 53) % 97) / 128.0f;
  if (!qr) qr = dotprod_rrrf_create(h, 2048), qc = dotprod_crcf_create(h, 2048), qcc = dotprod_cccf_create((float complex *)h, 2048);
}
#define NR(q, n) (((struct rq *)(q))->n = (unsigned)(n))
#define NC(q, n) (((struct cq *)(q))->n = (unsigned)(n))
static float y;
static float complex yc;
static void r_run4(long n) { dotprod_rrrf_run4((float *)AUX, X, (unsigned)n, &y); SINK += (uint64_t)y; }
static void r_rsse(long n) { NR(qr, n); dotprod_rrrf_execute_sse(qr, X, &y); SINK += (uint64_t)y; }
static void r_ravx(long n) { NR(qr, n); dotprod_rrrf_execute_avx(qr, X, &y); SINK += (uint64_t)y; }
static void r_cport(long n) { NR(qc, n); dotprod_crcf_execute_port(qc, (float complex *)X, &yc); SINK += (uint64_t)crealf(yc); }
static void r_csse(long n) { NR(qc, n); dotprod_crcf_execute_sse(qc, (float complex *)X, &yc); SINK += (uint64_t)crealf(yc); }
static void r_cavx(long n) { NR(qc, n); dotprod_crcf_execute_avx(qc, (float complex *)X, &yc); SINK += (uint64_t)crealf(yc); }
static void r_ccport(long n) { NC(qcc, n); dotprod_cccf_execute_port(qcc, (float complex *)X, &yc); SINK += (uint64_t)crealf(yc); }
static void r_ccavx(long n) { NC(qcc, n); dotprod_cccf_execute_avx(qcc, (float complex *)X, &yc); SINK += (uint64_t)crealf(yc); }
static void r_sqsse(long n) { SINK += (uint64_t)lsse_sumsqf(X, (unsigned)n); }
static void r_sqavx(long n) { SINK += (uint64_t)lavx_sumsqf(X, (unsigned)n); }
#ifdef __AVX512F__
static void r_r512(long n) { NR(qr, n); dotprod_rrrf_execute_avx512(qr, X, &y); SINK += (uint64_t)y; }
static void r_c512(long n) { NR(qc, n); dotprod_crcf_execute_avx512(qc, (float complex *)X, &yc); SINK += (uint64_t)crealf(yc); }
#endif
static void prep_aux(long n) { prep(n); for (int i = 0; i < 2048; i++) ((float *)AUX)[i] = 0.5f - (float)((i * 53) % 97) / 128.0f; }
// unit: one tap (bytes of input samples read per tap; the taps themselves are extra)
const kernel KERNELS[] = {
  K("rrrf_run4", "dotprod_rrrf_run4", 4, 0, 1024, 2048, prep_aux, r_run4),
  K("rrrf_sse", "dotprod_rrrf_execute_sse_4", 4, 0, 1024, 2048, prep, r_rsse),
  K("rrrf_avx", "dotprod_rrrf_execute_avx_4", 4, 0, 1024, 2048, prep, r_ravx),
  K("crcf_port", "dotprod_crcf_execute_port", 8, 0, 512, 1024, prep, r_cport),
  K("crcf_sse", "dotprod_crcf_execute_sse_4", 8, 0, 512, 1024, prep, r_csse),
  K("crcf_avx", "dotprod_crcf_execute_avx_4", 8, 0, 512, 1024, prep, r_cavx),
  K("cccf_port", "dotprod_cccf_execute_port", 8, 0, 256, 512, prep, r_ccport),
  K("cccf_avx", "dotprod_cccf_execute_avx_4", 8, 0, 256, 512, prep, r_ccavx),
  K("sumsqf_sse", "liquid_sumsqf_sse_4", 4, 0, 1024, 2048, prep, r_sqsse),
  K("sumsqf_avx", "liquid_sumsqf_avxu", 4, 0, 1024, 2048, prep, r_sqavx),
#ifdef __AVX512F__
  K("rrrf_avx512", "dotprod_rrrf_execute_avx512", 4, 0, 1024, 2048, prep, r_r512),
  K("crcf_avx512", "dotprod_crcf_execute_avx512", 8, 0, 512, 1024, prep, r_c512),
#endif
};
NK(KERNELS);
