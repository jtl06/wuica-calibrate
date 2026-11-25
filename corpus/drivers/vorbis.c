/* SPDX-License-Identifier: MIT */ // libvorbis (BSD-3-Clause), float build: MDCT stages of mdct.c (static, so the .c is included): the first-stage and generic
// butterflies called with points = 16n (zero twiddles, so the in-place values reach a fixed point), the 32-point butterfly over
// n blocks (the last loop of mdct_butterflies, on zeros) and the bit-reverse/rotate pass on a hand-filled lookup with N = 16n;
// floor1's line renderer render_line (static, from floor1.c) on a flat line at the top of the dB table (factor 1.0, so the in-
// place product is stable); the psychoacoustic _vp_offset_and_mix (AoTuV path, offset_select 1, m_val 0 so the MDCT scale is
// exactly 1) and the lag-0 autocorrelation of vorbis_lpc_from_data (m = 0) from psy.c / lpc.c. libogg is used for its headers
// only (ogg/ogg.h, os_types.h; config_types.h hand-written); the bitpacker and codebook functions floor1.c's encoder/decoder
// entry points reference are never called and are stubbed below so that the link works.
#include "harness.h"
#include "mdct.c"
#include "floor1.c"
#include "psy.h"
#include "lpc.h"
long oggpack_read(oggpack_buffer *b, int bits) { (void)b, (void)bits; return 0; }
void oggpack_write(oggpack_buffer *b, unsigned long v, int bits) { (void)b, (void)v, (void)bits; }
int ov_ilog(ogg_uint32_t v) { (void)v; return 0; }
void *_vorbis_block_alloc(vorbis_block *vb, long bytes) { (void)vb, (void)bytes; return 0; }
long vorbis_book_decode(dec_codebook *book, oggpack_buffer *b) { (void)book, (void)b; return 0; }
int vorbis_book_encode(codebook *book, int a, oggpack_buffer *b) { (void)book, (void)a, (void)b; return 0; }

#define FLAT __attribute__((noinline, used, flatten))
static float trigbuf[128 * 16 + 128 * 4]; // bitreverse twiddles: trig + N, N = 16n
static int bitrev[128 * 4];
static mdct_lookup L;
static vorbis_info_psy vi;
static vorbis_look_psy P;
static float *noiseoff[P_NOISECURVES];
static float lpci[1];
FLAT void k_bfly_first(int n) { mdct_butterfly_first((float *)AUX, (float *)OUT, 16 * n); }
FLAT void k_bfly_generic(int n) { mdct_butterfly_generic((float *)AUX, (float *)OUT, 16 * n, 8); }
// the last loop of mdct_butterflies, written out here: called through mdct_butterflies (log2n = 5), clang does not inline
// mdct_butterfly_32 into the flattened wrapper
FLAT void k_bfly_32(int n) { float *x = (float *)OUT; for (int j = 0; j < 32 * n; j += 32) mdct_butterfly_32(x + j); }
FLAT void k_bitreverse(int n) { L.n = 16 * n; mdct_bitreverse(&L, (float *)IN); }
FLAT void k_render_line(int n, int y0, int y1) { render_line(n, 0, n, y0, y1, (float *)OUT); }
static void prep(long n) {
  (void)n;
  float *a = (float *)AUX, *o = (float *)OUT, *x = (float *)IN;
  for (int i = 0; i < 4096; i++) a[i] = 0.f, o[i] = 0.f;
  for (int i = 0; i < 4096; i++) x[i] = 0.25f + (float)((i * 37) % 101) / 128.0f;
  for (int i = 0; i < (int)(sizeof trigbuf / sizeof *trigbuf); i++) trigbuf[i] = 0.5f - (float)((i * 53) % 97) / 128.0f;
  for (int i = 0; i < 128 * 4; i++) bitrev[i] = (int)(((unsigned)i * 2654435761u >> 7) % 1024) & ~1; // even, < 1024
  L.trig = trigbuf, L.bitrev = bitrev, L.log2n = 0;
}
static void prep_render(long n) {
  (void)n;
  float *o = (float *)OUT;
  for (int i = 0; i < 4096; i++) o[i] = 0.25f + (float)((i * 37) % 101) / 128.0f;
}
// _vp_offset_and_mix: noise IN, tone IN + 4 KiB, noise offsets IN + 8 KiB, logmdct IN + 12 KiB, logmask OUT, mdct AUX
static void prep_psy(long n) {
  (void)n;
  float *x = (float *)IN, *m = (float *)AUX;
  for (int i = 0; i < 1024; i++) {
    x[i] = -12.f - (float)(i % 3);              // noise
    x[1024 + i] = -30.f + (float)((i * 37) % 11); // tone
    x[2048 + i] = 1.f + (float)(i % 3);          // noise offset
    x[3072 + i] = 0.5f * (float)(i % 5);         // logmdct (val - logmdct > -17.2 always)
    m[i] = 0.25f + (float)((i * 37) % 101) / 128.0f;
  }
  for (int i = 0; i < P_NOISECURVES; i++) noiseoff[i] = x + 2048, vi.tone_masteratt[i] = 3.f;
  vi.noisemaxsupp = -9.f;
  P.vi = &vi, P.noiseoffset = noiseoff, P.m_val = 0.f;
}
static void r_first(long n) { k_bfly_first((int)n); SINK += *(uint32_t *)OUT; }
static void r_generic(long n) { k_bfly_generic((int)n); SINK += *(uint32_t *)OUT; }
static void r_b32(long n) { k_bfly_32((int)n); SINK += *(uint32_t *)OUT; }
static void r_bitrev(long n) { k_bitreverse((int)n); SINK += *(uint32_t *)IN; }
static void r_render(long n) { k_render_line((int)n, 255, 255); SINK += *(uint32_t *)OUT; }
static void r_mix(long n) {
  float *x = (float *)IN;
  P.n = (int)n;
  _vp_offset_and_mix(&P, x, x + 1024, 1, (float *)OUT, (float *)AUX, x + 3072);
  SINK += *(uint32_t *)OUT;
}
static void r_lpc(long n) { SINK += (uint64_t)vorbis_lpc_from_data((float *)IN, lpci, (int)n, 0); }
const kernel KERNELS[] = {
  // unit: one butterfly iteration (16 floats of x, 16 or 32 twiddle floats) / one 32-point butterfly / one bit-reverse
  // iteration (4 outputs from 16 floats) / one sample
  K("mdct_butterfly_first", "k_bfly_first", 64, 64, 64, 128, prep, r_first),
  K("mdct_butterfly_generic", "k_bfly_generic", 128, 64, 48, 96, prep, r_generic),
  K("mdct_butterfly_32", "k_bfly_32", 0, 128, 32, 64, prep, r_b32),
  K("mdct_bitreverse", "k_bitreverse", 16, 32, 64, 128, prep, r_bitrev),
  K("floor1_render_line", "k_render_line", 0, 4, 1024, 2048, prep_render, r_render),
  K("psy_offset_and_mix", "_vp_offset_and_mix", 16, 8, 512, 1024, prep_psy, r_mix),
  K("lpc_from_data_autocorr", "vorbis_lpc_from_data", 4, 0, 1024, 2048, prep, r_lpc),
};
NK(KERNELS);
