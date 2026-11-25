/* SPDX-License-Identifier: MIT */ // r8brain-free-src (MIT), default configuration (Ooura FFT, SSE2 on x86-64): the half-band 2x upsampler and downsampler
// convolution loops (CDSPHBUpsampler / CDSPHBDownsampler::convolveK, K = filter half-length, generated SSE2 code; private
// statics, so `private` is defined as `public` around the headers), the fractional-delay interpolator's whole-stepping loop
// (CDSPFracInterpolator::convolve0<fltlen>, 32 -> 48 kHz: 1.5 outputs per input sample), and the spectrum loops of
// CDSPRealFFT (multiplyBlocks out of place, multiplyBlocksZP in place by +-1.0, convertToZP in place, idempotent) with the
// object's Len set per call. Half-band and interpolator loops are FIR filters (out of place, no feedback).
// NOTE frac_conv0_*: gcc -O2 (gcc-O2, gcc-O2-v3) keeps the fixed tap loop, so the loop is nested there; it is one block in the
// other configurations (fully unrolled taps). Use those builds only.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <new>
#include <pthread.h>
#include <emmintrin.h>
#include "harness.h"
#define private public
#include "CDSPHBDownsampler.h"
#include "CDSPRealFFT.h"
#include "CDSPFracInterpolator.h"
#undef private
using namespace r8b;
#define FLAT extern "C" __attribute__((noinline, used, flatten))
#define D(p) ((double *)(p))
static double TAPS[16] __attribute__((aligned(64)));
static CDSPRealFFT *FFT;
static CDSPFracInterpolator *FI12, *FI30;
static const double *RP() { return D(IN) + 16; } // reads rp[-13 .. 14] around each position
// half-band upsampler: n input samples -> 2n output samples (op += 2, rp++)
FLAT void k_hbup4(long n) { CDSPHBUpsampler::convolve4(D(OUT), D(OUT) + 2 * n, TAPS, RP()); }
FLAT void k_hbup7(long n) { CDSPHBUpsampler::convolve7(D(OUT), D(OUT) + 2 * n, TAPS, RP()); }
FLAT void k_hbup14(long n) { CDSPHBUpsampler::convolve14(D(OUT), D(OUT) + 2 * n, TAPS, RP()); }
// half-band downsampler: n output samples, each from rp1[0] (odd phase) and a window of the even phase BufLenPad - 1 later
FLAT void k_hbdown5(long n) { CDSPHBDownsampler::convolve5(D(OUT), D(OUT) + n, TAPS, RP()); }
FLAT void k_hbdown12(long n) { CDSPHBDownsampler::convolve12(D(OUT), D(OUT) + n, TAPS, RP()); }
// fractional interpolator, whole stepping 2:3: n input samples consumed, 1.5n outputs
static inline void frac_reset(CDSPFracInterpolator *f, long n) { f->BufLeft = (int)n + f->fl2, f->ReadPos = 0, f->InPosFracW = 0; }
FLAT void k_frac12(long n) { frac_reset(FI12, n); FI12->convolve0<12>(D(OUT)); }
FLAT void k_frac30(long n) { frac_reset(FI30, n); FI30->convolve0<30>(D(OUT)); }
// spectrum loops
FLAT void k_mulblocks(long n) { FFT->Len = (int)(2 * n + 2); FFT->multiplyBlocks(D(IN), D(AUX), D(OUT)); }
FLAT void k_mulzp(long n) { FFT->Len = (int)(8 * n); FFT->multiplyBlocksZP(D(IN), D(OUT)); }
FLAT void k_tozp(long n) { FFT->Len = (int)(2 * n + 2); FFT->convertToZP(D(OUT)); }

static CDSPFracInterpolator *mkfrac(double att, int len) {
  CDSPFracInterpolator *f = new CDSPFracInterpolator(32000.0, 48000.0, att, false, 0.0);
  if (!f->IsWhole || f->FilterLen != len || f->InStep != 2 || f->OutStep != 3) {
    fprintf(stderr, "r8brain: interpolator att %.1f: whole %d len %d step %d/%d\n", att, (int)f->IsWhole, f->FilterLen,
            f->InStep, f->OutStep);
    exit(3);
  }
  for (int i = 0; i < CDSPFracInterpolator::BufLen + 29; i++) f->Buf[i] = 0.25 + (double)((i * 37) % 101) / 128.0;
  return f;
}
static void prep(long n) {
  (void)n;
  if (!FFT) {
    FFT = new CDSPRealFFT(new CDSPRealFFTSetup(10));
    FI12 = mkfrac(96.0, 12), FI30 = mkfrac(220.0, 30);
  }
  for (int i = 0; i < 16; i++) TAPS[i] = (i & 1 ? -0.05 : 0.6) / (1 + i);
  double *in = D(IN), *out = D(OUT), *aux = D(AUX);
  for (int i = 0; i < 4096; i++) in[i] = 0.25 + (double)((i * 37) % 101) / 128.0, out[i] = 0.5 + (double)((i * 53) % 97) / 256.0;
  for (int i = 0; i < 4096; i++) aux[i] = std::cos(0.001 * i + (i & 1) * 1.5707963);
}
static void prep_zp(long n) { // in-place multiply by exactly +-1.0: the state never drifts
  prep(n);
  double *in = D(IN);
  for (int i = 0; i < 2048; i++) in[i] = (i * 7) % 5 == 0 ? -1.0 : 1.0;
}
#define R(f, k) static void f(long n) { k(n); SINK += *(uint64_t *)(OUT + 64); }
R(r1, k_hbup4) R(r2, k_hbup7) R(r3, k_hbup14) R(r4, k_hbdown5) R(r5, k_hbdown12) R(r6, k_frac12) R(r7, k_frac30)
R(r8, k_mulblocks) R(r9, k_mulzp) R(r10, k_tozp)
// unit: one loop iteration, except frac (one input sample, 1.5 output samples); bytes of doubles read / written per unit
const kernel KERNELS[] = {
  K("hbup_conv4", "k_hbup4", 8, 16, 256, 512, prep, r1),
  K("hbup_conv7", "k_hbup7", 8, 16, 256, 512, prep, r2),
  K("hbup_conv14", "k_hbup14", 8, 16, 256, 512, prep, r3),
  K("hbdown_conv5", "k_hbdown5", 16, 8, 256, 512, prep, r4),
  K("hbdown_conv12", "k_hbdown12", 16, 8, 256, 512, prep, r5),
  K("frac_conv0_12", "k_frac12", 8, 12, 256, 512, prep, r6),
  K("frac_conv0_30", "k_frac30", 8, 12, 256, 512, prep, r7),
  K("fft_mulblocks", "k_mulblocks", 32, 16, 128, 256, prep, r8),
  K("fft_mulblocks_zp", "k_mulzp", 64, 64, 64, 128, prep_zp, r9),
  K("fft_convert_zp", "k_tozp", 0, 16, 256, 512, prep, r10),
};
NK(KERNELS);
