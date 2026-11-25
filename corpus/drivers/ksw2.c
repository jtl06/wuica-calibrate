/* SPDX-License-Identifier: MIT */ // ksw2 (MIT): the scalar row-wise DP kernels, score only (no CIGAR, no band: w = -1; Z-drop off: zdrop = -1), called directly
// (built without KSW_CPU_DISPATCH). ksw_gg: global alignment; ksw_extz: extension (NW-like) with max tracking. n = query length (the inner loop runs over the whole query for each target row); the
// target is fixed at T = 128 rows. Random DNA, match 2, mismatch -3, linear gaps (gap open 0, extend 2): with an open cost
// of 0 the gap-continuation tests (e > h, f > h) are never true, so the branches clang emits for them are never taken (gcc
// uses cmov throughout). ksw_extd (dual affine) is not used: clang emits data-dependent branches for h >= f / h >= e2 in its
// loop (about 900-3000 mispredictions per call between n1 and n2). Each call also builds its query profile (5 n bytes) and
// fills one row (n cells), about 1-2% of the n-proportional work. The anti-diagonal SSE kernels (ksw_extz2_sse etc.) are not
// used: their inner trip count is the anti-diagonal length, bounded by min(qlen, tlen), which cannot grow with n in linear time.
#include "harness.h"
#include <stdlib.h>
#include "ksw2.h"

#define T 128
static int8_t MAT[25];
static const uint8_t *QR, *TG; // query (IN), target (IN + 2048), values 0..3
static void prep(long n) {
  (void)n;
  for (int i = 0; i < 5; i++)
    for (int j = 0; j < 5; j++) MAT[i * 5 + j] = (i == 4 || j == 4) ? 0 : i == j ? 2 : -3;
  uint64_t x = 0x9e3779b97f4a7c15ull;
  for (int i = 0; i < 4096; i++) x = x * 6364136223846793005ull + 1442695040888963407ull, IN[i] = (unsigned char)(x >> 62);
  QR = IN, TG = IN + 2048;
}
static void r_gg(long n) { SINK += (uint64_t)ksw_gg(0, (int)n, QR, T, TG, 5, MAT, 0, 2, -1, 0, 0, 0); }
static void r_extz(long n) {
  ksw_extz_t ez;
  ksw_extz(0, (int)n, QR, T, TG, 5, MAT, 0, 2, -1, -1, KSW_EZ_SCORE_ONLY, &ez);
  SINK += (uint64_t)ez.max + (uint64_t)ez.mte + (uint64_t)ez.max_q;
}

// unit: one query residue (T target rows each)
const kernel KERNELS[] = {
  K("ksw_gg", "ksw_gg", 1, 0, 256, 512, prep, r_gg),
  K("ksw_extz", "ksw_extz", 1, 0, 256, 512, prep, r_extz),
};
NK(KERNELS);
