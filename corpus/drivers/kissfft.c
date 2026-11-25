/* SPDX-License-Identifier: MIT */ // kissfft (BSD-3-Clause), float build: the radix-2/3/4/5 butterflies of kiss_fft.c (static, so the .c files are included) with
// m = n and fstride = 1, and the real-FFT split loops of kiss_fftr / kiss_fftri. Butterflies run in place on OUT with zero
// twiddles (keeps the values finite and normal over millions of calls); the kiss_fftr(i) substate is a hand-made 2-point FFT
// whose nfft field is set to 2n per call, so the call costs O(1) plus the n-iteration split loop.
#include "harness.h"
#include <stdlib.h>
#include <string.h>
#include "kiss_fft.c"
#include "kiss_fftr.c"
#define PI_ 3.14159265358979323846
#define FLAT __attribute__((noinline, used, flatten))
static kiss_fft_cfg tw0;                      // zero twiddles, room for 4 * 256
static kiss_fft_cfg sub_f, sub_i;             // 2-point substates (factors {2,1})
static struct kiss_fftr_state rf, ri;
FLAT void k_bfly2(kiss_fft_cpx *f, int m) { kf_bfly2(f, 1, tw0, m); }
FLAT void k_bfly3(kiss_fft_cpx *f, size_t m) { kf_bfly3(f, 1, tw0, m); }
FLAT void k_bfly4(kiss_fft_cpx *f, size_t m) { kf_bfly4(f, 1, tw0, m); }
FLAT void k_bfly5(kiss_fft_cpx *f, int m) { kf_bfly5(f, 1, tw0, m); }
FLAT void k_fftr(int n) { sub_f->nfft = 2 * n; kiss_fftr(&rf, (const kiss_fft_scalar *)(AUX + 8192), (kiss_fft_cpx *)OUT); }
FLAT void k_fftri(int n) { sub_i->nfft = 2 * n; kiss_fftri(&ri, (const kiss_fft_cpx *)IN, (kiss_fft_scalar *)(AUX + 8192)); }
static kiss_fft_cfg mksub(int inverse) {
  kiss_fft_cfg s = (kiss_fft_cfg)calloc(1, sizeof(struct kiss_fft_state) + 4 * sizeof(kiss_fft_cpx));
  s->nfft = 2, s->inverse = inverse, s->factors[0] = 2, s->factors[1] = 1;
  kf_cexp(&s->twiddles[0], 0.0);
  kf_cexp(&s->twiddles[1], -PI_ / 2);
  return s;
}
static void prep(long n) {
  (void)n;
  if (!tw0) {
    tw0 = (kiss_fft_cfg)calloc(1, sizeof(struct kiss_fft_state) + 4 * 256 * sizeof(kiss_fft_cpx));
    sub_f = mksub(0), sub_i = mksub(1);
  }
  float *in = (float *)IN, *out = (float *)OUT, *aux = (float *)AUX;
  for (int i = 0; i < 4096; i++) in[i] = 0.25f + (float)((i * 37) % 101) / 64.0f, out[i] = 1.0f - (float)((i * 53) % 97) / 128.0f;
  for (int i = 0; i < 1024; i++) {
    kiss_fft_cpx *t = (kiss_fft_cpx *)AUX + i;
    kf_cexp(t, -PI_ * ((double)(i + 1) / 2048 + 0.5));
  }
  for (int i = 0; i < 64; i++) aux[2048 + i] = 0.5f + i / 64.0f; // time data (AUX + 8192), 2 values used
  rf.substate = sub_f, rf.tmpbuf = (kiss_fft_cpx *)IN, rf.super_twiddles = (kiss_fft_cpx *)AUX;
  ri.substate = sub_i, ri.tmpbuf = (kiss_fft_cpx *)OUT, ri.super_twiddles = (kiss_fft_cpx *)AUX;
}
static void r2(long n) { k_bfly2((kiss_fft_cpx *)OUT, (int)n); SINK += *(uint32_t *)OUT; }
static void r3(long n) { k_bfly3((kiss_fft_cpx *)OUT, (size_t)n); SINK += *(uint32_t *)OUT; }
static void r4(long n) { k_bfly4((kiss_fft_cpx *)OUT, (size_t)n); SINK += *(uint32_t *)OUT; }
static void r5(long n) { k_bfly5((kiss_fft_cpx *)OUT, (int)n); SINK += *(uint32_t *)OUT; }
static void rr(long n) { k_fftr((int)n); SINK += *(uint32_t *)(OUT + 8); }
static void ri_(long n) { k_fftri((int)n); SINK += *(uint32_t *)(OUT + 8); }
// unit = one loop iteration: bfly p touches p complex values (8 B each) of OUT; the split loops read 2 and write 2 complex values
const kernel KERNELS[] = {
  K("bfly2", "k_bfly2", 0, 16, 256, 512, prep, r2), K("bfly3", "k_bfly3", 0, 24, 256, 512, prep, r3),
  K("bfly4", "k_bfly4", 0, 32, 128, 256, prep, r4), K("bfly5", "k_bfly5", 0, 40, 128, 256, prep, r5),
  K("fftr_split", "k_fftr", 16, 16, 256, 512, prep, rr), K("fftri_split", "k_fftri", 16, 16, 256, 512, prep, ri_),
};
NK(KERNELS);
