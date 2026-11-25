/* SPDX-License-Identifier: MIT */ // c-blosc2 (BSD-3-Clause): byte shuffle of 4-byte elements (generic, SSE2, AVX2: shuffle_generic / shuffle_sse2 /
// shuffle_avx2, the per-ISA entry points, not shuffle.c's dispatcher), unshuffle (SSE2, AVX2; the generic one is left out: its
// inner loop runs over the 4 bytes of an element) and the bit transpose within bytes, the single-pass core of bitshuffle
// (bshuf_trans_bit_byte_scal / _SSE / _AVX, 4-byte elements).
#include "harness.h"
#include "shuffle-generic.h"
#include "shuffle-sse2.h"
#include "shuffle-avx2.h"
int64_t bshuf_trans_bit_byte_scal(const void *in, void *out, const size_t size, const size_t elem_size);
int64_t bshuf_trans_bit_byte_SSE(const void *in, void *out, const size_t size, const size_t elem_size);
int64_t bshuf_trans_bit_byte_AVX(const void *in, void *out, const size_t size, const size_t elem_size);
static void prep(long n) { for (long i = 0; i < n; i++) IN[i] = (unsigned char)(i * 131u + (i >> 7)); }
#define S(fn, f) static void fn(long n) { f(4, (int32_t)n, IN, OUT); SINK += OUT[n - 1]; }
S(sg, shuffle_generic) S(ss, shuffle_sse2) S(sa, shuffle_avx2) S(us, unshuffle_sse2) S(ua, unshuffle_avx2)
#define B(fn, f) static void fn(long n) { SINK += f(IN, OUT, (size_t)n / 4, 4) + OUT[n - 1]; }
B(bg, bshuf_trans_bit_byte_scal) B(bs, bshuf_trans_bit_byte_SSE) B(ba, bshuf_trans_bit_byte_AVX)
const kernel KERNELS[] = {
  K("shuffle4_generic", "shuffle_generic", 1, 1, 4096, 8192, prep, sg),
  K("shuffle4_sse2", "shuffle_sse2", 1, 1, 4096, 8192, prep, ss),
  K("shuffle4_avx2", "shuffle_avx2", 1, 1, 4096, 8192, prep, sa),
  K("unshuffle4_sse2", "unshuffle_sse2", 1, 1, 4096, 8192, prep, us),
  K("unshuffle4_avx2", "unshuffle_avx2", 1, 1, 4096, 8192, prep, ua),
  K("bittrans_byte_scal", "bshuf_trans_bit_byte_scal", 1, 1, 4096, 8192, prep, bg),
  K("bittrans_byte_sse2", "bshuf_trans_bit_byte_SSE", 1, 1, 4096, 8192, prep, bs),
  K("bittrans_byte_avx2", "bshuf_trans_bit_byte_AVX", 1, 1, 4096, 8192, prep, ba),
};
NK(KERNELS);
