/* SPDX-License-Identifier: MIT */ // LZSSE (BSD-2-Clause): the SSE4.1 decoders LZSSE2_Decompress, LZSSE4_Decompress and LZSSE8_Decompress (compiled with
// -msse4.1 per file; no dispatch) on data with a fixed mix of literals and 16-byte matches (stationary, so time is linear in n) compressed with the optimal
// parser (level 16).
// Their main loop is the unrolled control-word loop with only rarely taken exits (match underflow and buffer-end checks).
// Dropped: the compressors (LZSSE4/8_CompressFast: hash-chain search with per-position data-dependent branches; the optimal
// parsers: nested search loops).
#include "harness.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdlib.h>
#include "lzsse2/lzsse2.h"
#include "lzsse4/lzsse4.h"
#include "lzsse8/lzsse8.h"

// compressed streams for n = 0.5, 0.75, 1, 1.5, 2 x n1 (kinds: lzsse2, lzsse4, lzsse8)
#define N1 4096
#define NS 5  // measured sizes per kernel (see SZ)
static unsigned char CS[3][NS][12000];
static size_t CL[3][NS];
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
  static unsigned char src[8192 + 64];
  // stationary data: 1 KiB of random letters, then 32-byte blocks of 16 random letters + 16 bytes copied from 64..1023 bytes back
  uint64_t x = 88172645463325252ull;
#define NX() (x ^= x << 13, x ^= x >> 7, x ^= x << 17, x)
  for (int p = 0; p < 8192; p++) src[p] = (unsigned char)('a' + NX() % 26);
  for (int p = 1024; p < 8192; p += 32) {
    int d = 64 + (int)(NX() % 960);
    for (int i = 16; i < 32; i++) src[p + i] = src[p + i - d];
  }
  LZSSE2_OptimalParseState *s2 = LZSSE2_MakeOptimalParseState(8192);
  LZSSE4_OptimalParseState *s4 = LZSSE4_MakeOptimalParseState(8192);
  LZSSE8_OptimalParseState *s8 = LZSSE8_MakeOptimalParseState(8192);
  for (int s = 0; s < NS; s++) {
    size_t m = (size_t)SZ[s];
    CL[0][s] = LZSSE2_CompressOptimalParse(s2, src, m, CS[0][s], sizeof CS[0][s], 16);
    CL[1][s] = LZSSE4_CompressOptimalParse(s4, src, m, CS[1][s], sizeof CS[1][s], 16);
    CL[2][s] = LZSSE8_CompressOptimalParse(s8, src, m, CS[2][s], sizeof CS[2][s], 16);
  }
  LZSSE2_FreeOptimalParseState(s2), LZSSE4_FreeOptimalParseState(s4), LZSSE8_FreeOptimalParseState(s8);
}
static void r2(long n) { int s = slot(n); SINK += LZSSE2_Decompress(CS[0][s], CL[0][s], OUT, n); }
static void r4(long n) { int s = slot(n); SINK += LZSSE4_Decompress(CS[1][s], CL[1][s], OUT, n); }
static void r8(long n) { int s = slot(n); SINK += LZSSE8_Decompress(CS[2][s], CL[2][s], OUT, n); }
const kernel KERNELS[] = {
  K("lzsse2_decompress", "LZSSE2_Decompress", 0, 1, N1, 2 * N1, prep, r2),
  K("lzsse4_decompress", "LZSSE4_Decompress", 0, 1, N1, 2 * N1, prep, r4),
  K("lzsse8_decompress", "LZSSE8_Decompress", 0, 1, N1, 2 * N1, prep, r8),
};
NK(KERNELS);
