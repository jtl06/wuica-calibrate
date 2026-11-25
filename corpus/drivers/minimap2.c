/* SPDX-License-Identifier: MIT */ // minimap2 (MIT): ksw_ll_i16 (ksw2_ll_sse.c), the SSE2 striped (Farrar) 16-bit local alignment, score and end position only.
// n = query length: the inner striped loop runs slen = n / 8 times per target row; the target is fixed at T = 256 rows. The
// query structure (ksw_ll_qinit: profile plus the H / E / Hmax arrays) is built once per distinct n (prep builds the four sizes
// the harness uses; other sizes are built on first use and cached). Random DNA, match 2, mismatch -3, gap open 10, extend 1:
// low scores, so the lazy-F loop leaves at its first test. Per call there are also three memsets and a scalar end-position scan
// (each about n/8 vectors or n elements, against T n/8 inner iterations) and a memcpy of n/8 vectors whenever a row reaches
// the running maximum.
#include "harness.h"
#include <stdio.h>
#include <stdlib.h>
#include "ksw2.h"

#define T 256
static int8_t MAT[25];
static const uint8_t *QR, *TG; // query (IN), target (IN + 2048), values 0..3
static struct { long n; void *q; } cache[16];
static int ncache;
static void *qinit(long n) {
  for (int i = 0; i < ncache; i++)
    if (cache[i].n == n) return cache[i].q;
  if (ncache == 16) exit(4);
  void *q = ksw_ll_qinit(0, 2, (int)n, QR, 5, MAT);
  cache[ncache].n = n, cache[ncache].q = q, ncache++;
  return q;
}
static void prep(long n2) {
  for (int i = 0; i < 5; i++)
    for (int j = 0; j < 5; j++) MAT[i * 5 + j] = (i == 4 || j == 4) ? 0 : i == j ? 2 : -3;
  uint64_t x = 0x9e3779b97f4a7c15ull;
  for (int i = 0; i < 4096; i++) x = x * 6364136223846793005ull + 1442695040888963407ull, IN[i] = (unsigned char)(x >> 62);
  QR = IN, TG = IN + 2048;
  for (int k = 1; k <= 4; k++) qinit(n2 * k / 4);
}
static void r_ll(long n) {
  int qe, te;
  SINK += (uint64_t)ksw_ll_i16(qinit(n), T, TG, 10, 1, &qe, &te) + (uint64_t)qe;
}

// unit: one query residue (T target rows each)
const kernel KERNELS[] = {
  K("ksw_ll_i16", "ksw_ll_i16", 1, 0, 256, 512, prep, r_ll),
};
NK(KERNELS);
