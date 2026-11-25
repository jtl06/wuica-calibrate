/* SPDX-License-Identifier: MIT */ // lz4 (BSD-2-Clause): compression of zeros (match length counting), decompression of a literal run and of a
// 64-byte-period sequence (match copies).
// One compressed stream per measured size: n = 0.5, 0.75, 1, 1.5, 2 x n1 (the default RL_PAIRS); any other n aborts.
#include "harness.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lz4.h"
#define N1 4096
#define NS 5
static const long SZ[NS] = {N1 / 2, 3 * N1 / 4, N1, 3 * N1 / 2, 2 * N1};
static unsigned char CS[2][NS][9000];  // kinds: 0 literals (random bytes), 1 period 64
static int CL[2][NS];
static int slot(long n) {
  for (int s = 0; s < NS; s++)
    if (SZ[s] == n) return s;
  fprintf(stderr, "no compressed stream for n = %ld\n", n);
  abort();
}
static void prep(long n) {
  (void)n;
  uint64_t x = 88172645463325252ull;
  static unsigned char tmp[2][8192];
  for (int i = 0; i < 8192; i++) { x ^= x << 13; x ^= x >> 7; x ^= x << 17; tmp[0][i] = tmp[1][i] = (unsigned char)x; }
  for (int i = 64; i < 8192; i++) tmp[1][i] = tmp[1][i - 64];
  for (int k = 0; k < 2; k++)
    for (int s = 0; s < NS; s++) CL[k][s] = LZ4_compress_default((char *)tmp[k], (char *)CS[k][s], (int)SZ[s], 9000);
  memset(AUX, 0, 16384);
}
static void rz(long n) { SINK += LZ4_compress_default((char *)AUX, (char *)OUT, n, 30000); }
static void rd(int k, long n) { int s = slot(n); SINK += LZ4_decompress_safe((char *)CS[k][s], (char *)OUT, CL[k][s], 16384); }  // capacity > n: the end of a long match stays on the fast path
static void rdl(long n) { rd(0, n); }
static void rdr(long n) { rd(1, n); }
const kernel KERNELS[] = {
  K("compress_zeros", "LZ4_compress_default", 1, 0, N1, 2 * N1, prep, rz),
  K("decompress_literals", "LZ4_decompress_safe", 0, 1, N1, 2 * N1, prep, rdl),
  K("decompress_rep64", "LZ4_decompress_safe", 0, 1, N1, 2 * N1, prep, rdr),
};
NK(KERNELS);
