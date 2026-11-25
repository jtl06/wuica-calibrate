/* SPDX-License-Identifier: MIT */ // zstd (BSD-3-Clause or GPLv2): HIST_count (byte histogram), decompression of a literals-only frame (Huffman decoding),
// compression of zeros (match length counting).
#define ZSTD_STATIC_LINKING_ONLY
#include "harness.h"
#include <stdlib.h>
#include <string.h>
#include "zstd.h"
#include "compress/hist.h"
static unsigned wk[HIST_WKSP_SIZE_U32], cnt[256];
// one frame per size the harness measures (0.5, 0.75, 1, 1.5, 2 x n1)
static const long SZ[5] = {2048, 3072, 4096, 6144, 8192};
static unsigned char F[5][20000];
static size_t f[5];
static ZSTD_DCtx *dctx; static ZSTD_CCtx *cctx;
static void prep(long n) {
  (void)n;
  uint64_t x = 88172645463325252ull;
  unsigned char tmp[8192];
  // skewed random bytes (no repeats worth a match): Huffman-coded literals
  for (int i = 0; i < 8192; i++) { x ^= x << 13; x ^= x >> 7; x ^= x << 17; unsigned v = (unsigned)x; tmp[i] = (unsigned char)((v & 15) + ((v >> 4) & 15) + ((v >> 8) & 7)); }
  for (int i = 0; i < 5; i++) f[i] = ZSTD_compress(F[i], sizeof F[i], tmp, SZ[i], 1);
  dctx = ZSTD_createDCtx(); cctx = ZSTD_createCCtx();
  memcpy(IN, tmp, 8192);
  memset(AUX, 0, 16384);
}
static void rh(long n) { unsigned mx = 255; SINK += HIST_count_wksp(cnt, &mx, IN, n, wk, sizeof wk); }
static void rd(long n) {
  int i = 0;
  while (i < 5 && SZ[i] != n) i++;
  if (i == 5) abort();
  SINK += ZSTD_decompressDCtx(dctx, OUT, 16384, F[i], f[i]);
}
static void rz(long n) { SINK += ZSTD_compressCCtx(cctx, OUT, 16384, AUX, n, 1); }
const kernel KERNELS[] = {
  K("hist", "HIST_count_wksp", 1, 0, 4096, 8192, prep, rh),
  K("decompress_huf", "ZSTD_decompressDCtx", 0, 1, 4096, 8192, prep, rd),
  K("compress_zeros", "ZSTD_compressCCtx", 1, 0, 4096, 8192, prep, rz),
};
NK(KERNELS);
