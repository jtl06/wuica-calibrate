/* SPDX-License-Identifier: MIT */ // lzav (MIT): header-only LZ compressor (format 4). Kernels: compression of zeros (lzav_match_len, 8 bytes per step, inlined
// into lzav_compress), and decompression (lzav_decompress_4) of three kinds of streams: one long reference at distance 64 (the
// 4x16-byte copy loop), one long run reference at distance 1 (the RLE 4x8-byte copy loop) and one long literal block (the
// 4x16-byte literal copy loop); each reference ends >= 64 bytes before the end of the output, so the decoder stays in its fast
// loops. The compressor is in a NOINLINE flattened wrapper; the decoder is lzav's own noinline
// lzav_decompress_4. The compressor gets an 8 KiB external hash table, so its size (and its per-call initialisation) is the
// same for every n >= 2048.
// Dropped: compression of incompressible data (lzav_compress's skip acceleration makes the step data-dependent and the time
// non-linear in n); lzav_compress_hi (same match-length loop as lzav_compress); the format-3 decoder (legacy format).
#include "harness.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lzav.h"
#define FL NOINLINE __attribute__((flatten))
static uint32_t HT[2048];
FL int k_compress(const void *src, void *dst, int n, int cap) { return lzav_compress(src, dst, n, cap, HT, sizeof HT, 5); }
// lzav_decompress_4 is noinline in lzav.h: called through a volatile pointer so that gcc keeps it unspecialised (no .isra clone)
static int (*volatile DEC4)(const void *, void *, int, int, int *) = lzav_decompress_4;
static int k_decompress(const void *src, void *dst, int srclen, int dstlen) { int wl; return DEC4(src, dst, srclen, dstlen, &wl); }

// compressed streams for n = 0.5, 0.75, 1, 1.5, 2 x n1 (kinds: 0 period 64, 1 zeros, 2 long literal block)
#define N1 4096
#define NS 5  // measured sizes per kernel (see SZ)
static unsigned char CS[3][NS][9000];
static int CL[3][NS];
static unsigned char SRC[3][8192];
// one precompressed stream per measured size: n = 0.5, 0.75, 1, 1.5, 2 x n1 (the default RL_PAIRS); any other n aborts
static const long SZ[NS] = {N1 / 2, 3 * N1 / 4, N1, 3 * N1 / 2, 2 * N1};
static int slot(long n) {
  for (int s = 0; s < NS; s++)
    if (SZ[s] == n) return s;
  fprintf(stderr, "no precompressed stream for n = %ld\n", n);
  abort();
}
static void prep(long n) {
  (void)n;
  uint64_t x = 88172645463325252ull;
  for (int i = 0; i < 8192; i++) { x ^= x << 13; x ^= x >> 7; x ^= x << 17; SRC[0][i] = SRC[2][i] = (unsigned char)x; SRC[1][i] = 0; }
  for (int i = 64; i < 8192; i++) SRC[0][i] = SRC[0][i - 64];
  for (int s = 0; s < NS; s++) {
    int m = SZ[s];
    unsigned char t[8192];
    memcpy(t, SRC[2], m);
    memcpy(t + m - 600, SRC[2], 512);  // long literal block, then a 512-byte reference to its start, then 88 literals
    CL[2][s] = lzav_compress_default(t, CS[2][s], m, 9000);
    // the long reference must end >= 64 bytes before the end (else the decoder takes its end-of-buffer 16-byte copy loop):
    // 128 random bytes after the periodic / zero part
    for (int k = 0; k < 2; k++) {
      memcpy(t, SRC[k], m);
      memcpy(t + m - 128, SRC[2] + 4096, 128);
      CL[k][s] = lzav_compress_default(t, CS[k][s], m, 9000);
    }
  }
  memset(AUX, 0, 16384);
}
static void rz(long n) { SINK += k_compress(AUX, OUT, (int)n, 16384); }
static void rd(int k, long n) { int s = slot(n); SINK += k_decompress(CS[k][s], OUT, CL[k][s], (int)n); }
static void rr(long n) { rd(0, n); }
static void rl(long n) { rd(1, n); }
static void rt(long n) { rd(2, n); }
const kernel KERNELS[] = {
  K("compress_zeros", "k_compress", 1, 0, N1, 2 * N1, prep, rz),
  K("decompress_rep64", "lzav_decompress_4", 0, 1, N1, 2 * N1, prep, rr),
  K("decompress_rle", "lzav_decompress_4", 0, 1, N1, 2 * N1, prep, rl),
  K("decompress_literals", "lzav_decompress_4", 0, 1, N1, 2 * N1, prep, rt),
};
NK(KERNELS);
