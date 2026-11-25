/* SPDX-License-Identifier: MIT */ // meow_fft (0BSD, header-only, float): the forward radix-2/3/4/5/8 butterflies (meow_radix_*_dit; the _i inverse twins
// compile to the same loops and are left out) called directly with
// count = n, and the real-FFT split loops meow_mixer / meow_mixer_i with N/2 = 2n (n iterations). The butterflies run in place
// on OUT with zero twiddles (the loop is then a fixed point: every twiddled input becomes 0); the untwiddled butterfly 0 at
// out[k * count] would grow every call, so run() rewrites those radix values before each call (O(1)). The mixers run out of
// place (IN -> OUT) with unit twiddles in AUX. The header uses bare C99 `inline` helpers, made static here.
#include "harness.h"
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#define inline static inline
#define MEOW_FFT_IMPLEMENTATION
#include "meow_fft.h"
#undef inline
#define FLAT __attribute__((noinline, used, flatten))
typedef Meow_FFT_Complex C;
#define W ((const C *)AUX)
FLAT void k_radix2(C *o, unsigned n) { meow_radix_2_dit(W, o, n); }
FLAT void k_radix3(C *o, unsigned n) { meow_radix_3_dit(W, o, n); }
FLAT void k_radix4(C *o, unsigned n) { meow_radix_4_dit(W, o, n); }
FLAT void k_radix5(C *o, unsigned n) { meow_radix_5_dit(W, o, n); }
FLAT void k_radix8(C *o, unsigned n) { meow_radix_8_dit(W, o, n); }
FLAT void k_mixer(unsigned n) { meow_mixer(2 * n, W, (const C *)IN, (C *)OUT); }
FLAT void k_mixer_i(unsigned n) { meow_mixer_i(2 * n, W, (const C *)IN, (C *)OUT); }
static void fill_out(void) {
  float *out = (float *)OUT;
  for (int i = 0; i < 8192; i++) out[i] = 1.0f - (float)((i * 53) % 97) / 128.0f;
}
static void prep_bf(long n) { // zero twiddles
  (void)n;
  float *aux = (float *)AUX;
  for (int i = 0; i < 8192; i++) aux[i] = 0.0f;
  fill_out();
}
static void prep_mx(long n) { // unit twiddles, input spectrum
  (void)n;
  float *in = (float *)IN, *aux = (float *)AUX;
  for (int i = 0; i < 4096; i++) in[i] = 0.25f + (float)((i * 37) % 101) / 64.0f;
  for (int i = 0; i < 2048; i++) aux[2 * i] = cosf(0.0015f * i), aux[2 * i + 1] = -sinf(0.0015f * i);
  fill_out();
}
static inline void head(int radix, long n) { // reset butterfly 0 (the untwiddled one, in place)
  C *o = (C *)OUT;
  for (int k = 0; k < radix; k++) o[k * n].r = 0.5f + 0.125f * k, o[k * n].j = 0.75f - 0.0625f * k;
}
#define RB(f, k, r) static void f(long n) { head(r, n); k((C *)OUT, (unsigned)n); SINK += *(uint32_t *)(OUT + 8); }
RB(r2, k_radix2, 2) RB(r3, k_radix3, 3) RB(r4, k_radix4, 4) RB(r5, k_radix5, 5) RB(r8, k_radix8, 8)
static void rm(long n) { k_mixer((unsigned)n); SINK += *(uint32_t *)(OUT + 8); }
static void rmi(long n) { k_mixer_i((unsigned)n); SINK += *(uint32_t *)(OUT + 8); }
// unit = one loop iteration: a radix-p butterfly reads and writes p complex values (8 B each) of OUT (twiddles: (p-1) * 8 B of
// AUX); a mixer iteration reads 2 complex values of IN and writes 2 of OUT
const kernel KERNELS[] = {
  K("radix2", "k_radix2", 0, 16, 256, 512, prep_bf, r2),  K("radix3", "k_radix3", 0, 24, 256, 512, prep_bf, r3),
  K("radix4", "k_radix4", 0, 32, 128, 256, prep_bf, r4),  K("radix5", "k_radix5", 0, 40, 128, 256, prep_bf, r5),
  K("radix8", "k_radix8", 0, 64, 64, 128, prep_bf, r8),
  K("mixer", "k_mixer", 16, 16, 256, 512, prep_mx, rm),   K("mixer_inv", "k_mixer_i", 16, 16, 256, 512, prep_mx, rmi),
};
NK(KERNELS);
