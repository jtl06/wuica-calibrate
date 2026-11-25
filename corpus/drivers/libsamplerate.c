/* SPDX-License-Identifier: MIT */ // libsamplerate (BSD-2-Clause), built with -DNDEBUG (no asserts) like the CMake Release build: the sinc converter's
// calc_output_single/stereo/quad/hex from src_sinc.c (static, so the .c is included) on a hand-filled SINC_FILTER whose
// coeff_half_len scales with n (increment 1.5 table steps, so the left and right tap loops run about n/2 times each), and the
// linear and zero-order-hold converters through src_process (mono, ratio 0.9, n output frames per call).
#include "harness.h"
#include "src_sinc.c"
#define FLAT __attribute__((noinline, used, flatten))
#define INC (3 << (SHIFT_BITS - 1)) // 1.5 in fixed point
#define START 1000
static SINC_FILTER f;
static float outv[8];
static void setf(int n, int bc) { f.coeff_half_len = 3 * n / 4, f.b_current = bc; }
FLAT double k_single(int n) { setf(n, 1040); return calc_output_single(&f, INC, START); }
FLAT void k_stereo(int n) { setf(n, 1040); calc_output_stereo(&f, 2, INC, START, 0.5, outv); }
FLAT void k_quad(int n) { setf(n, 1040); calc_output_quad(&f, 4, INC, START, 0.5, outv); }
FLAT void k_hex(int n) { setf(n, 1044); calc_output_hex(&f, 6, INC, START, 0.5, outv); }
static SRC_STATE *lin, *zoh;
static void prep(long n) {
  (void)n;
  float *c = (float *)IN, *b = (float *)AUX;
  for (int i = 0; i < 4096; i++) c[i] = 0.5f - (float)((i * 53) % 97) / 128.0f; // coefficients (sinc) / input (linear, zoh)
  for (int i = 0; i < 2200; i++) b[i] = 0.25f + (float)((i * 37) % 101) / 128.0f;
  f.coeffs = c, f.buffer = b, f.b_len = f.b_end = f.b_real_end = 2200;
  int e;
  if (!lin) lin = src_new(SRC_LINEAR, 1, &e), zoh = src_new(SRC_ZERO_ORDER_HOLD, 1, &e);
}
static void conv(SRC_STATE *s, long n) {
  SRC_DATA d = {(const float *)IN, (float *)OUT, 2 * n + 16, n, 0, 0, 0, 0.9};
  src_process(s, &d);
  SINK += (uint64_t)d.output_frames_gen + *(uint32_t *)OUT;
}
static void r1(long n) { SINK += (uint64_t)k_single((int)n); }
static void r2(long n) { k_stereo((int)n); SINK += *(uint32_t *)outv; }
static void r3(long n) { k_quad((int)n); SINK += *(uint32_t *)outv; }
static void r4(long n) { k_hex((int)n); SINK += *(uint32_t *)outv; }
static void r5(long n) { conv(lin, n); }
static void r6(long n) { conv(zoh, n); }
// unit: one tap (sinc; bytes of buffer samples per tap, coefficients extra) or one output frame (linear, zoh)
const kernel KERNELS[] = {
  K("sinc_mono", "k_single", 4, 0, 1024, 2048, prep, r1),
  K("sinc_stereo", "k_stereo", 8, 0, 512, 1024, prep, r2),
  K("sinc_quad", "k_quad", 16, 0, 256, 512, prep, r3),
  K("sinc_hex", "k_hex", 24, 0, 128, 256, prep, r4),
  K("linear_mono", "linear_vari_process", 4, 4, 1024, 2048, prep, r5),
  K("zoh_mono", "zoh_vari_process", 4, 4, 1024, 2048, prep, r6),
};
NK(KERNELS);
