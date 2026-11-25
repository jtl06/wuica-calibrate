/* SPDX-License-Identifier: MIT */ // parasail (Battelle BSD-style licence): pairwise sequence alignment, score-only kernels called by their ISA-specific names
// (no dispatcher; per-file -msse4.1 / -mavx2 in the build line). Random DNA (ACGT, match 2, mismatch -3, gap open 10,
// extend 1: low local scores, so no saturation exits and the striped lazy-F loop leaves at its first test).
// Striped and scan kernels: n = query length (the inner loop runs over the query segments, segLen = n / lanes), the target
// is fixed at T = 256 rows, and the query profile is built once per distinct n (prep builds the four sizes the harness uses;
// any other size is built on first use and cached, never inside a measured call). Diagonal kernels take no profile: there
// n = target length (the inner loop runs over the target) and the query is fixed at 128 residues (16 SSE / 8 AVX2 stripes).
// The scan kernels have two n-trip loops per row (E/H pass and final-H pass) in one symbol. NW striped is not used: with the
// query longer than the target its lazy-F loop does data-dependent work (measured: 150-400 extra mispredictions per call).
// SW striped with 32-bit lanes is not used either: measured 7-41 mispredictions per call and 284-322 cycles per query residue
// across the size pairs (not linear in n).
#include "harness.h"
#include <stdio.h>
#include <stdlib.h>
#include "parasail.h"

#define T 256   // target rows for striped / scan
#define Q 128   // query length for diag
#define OPEN 10
#define EXT 1
static const parasail_matrix_t *M;
static const char *QS, *TS; // query (IN), target (IN + 2048)

enum { P8S, P16S, P32S, P16A };
static struct { int kind; long n; parasail_profile_t *p; } cache[64];
static int ncache;
static parasail_profile_t *prof(int kind, long n) {
  for (int i = 0; i < ncache; i++)
    if (cache[i].kind == kind && cache[i].n == n) return cache[i].p;
  parasail_profile_t *p = 0;
  switch (kind) {
  case P8S: p = parasail_profile_create_sse_128_8(QS, (int)n, M); break;
  case P16S: p = parasail_profile_create_sse_128_16(QS, (int)n, M); break;
  case P16A: p = parasail_profile_create_avx_256_16(QS, (int)n, M); break;
  }
  if (!p || ncache == 64) exit(4);
  cache[ncache].kind = kind, cache[ncache].n = n, cache[ncache].p = p, ncache++;
  return p;
}
static void init(void) {
  if (M) return;
  M = parasail_matrix_create("ACGT", 2, -3);
  uint64_t x = 0x9e3779b97f4a7c15ull;
  for (int i = 0; i < 4096; i++) x = x * 6364136223846793005ull + 1442695040888963407ull, IN[i] = "ACGT"[x >> 62];
  QS = (const char *)IN, TS = (const char *)IN + 2048;
}
static void check(parasail_result_t *r) {
  if (!r || parasail_result_is_saturated(r)) {
    fprintf(stderr, "parasail: saturated\n");
    exit(5);
  }
  parasail_result_free(r);
}
#define PREP(nm, kind, call)                                                                                                 \
  static void prep_##nm(long n2) {                                                                                           \
    init();                                                                                                                  \
    for (int k = 1; k <= 4; k++) {                                                                                           \
      long n = n2 * k / 4;                                                                                                   \
      const parasail_profile_t *P = prof(kind, n);                                                                           \
      check(call);                                                                                                           \
    }                                                                                                                        \
  }                                                                                                                          \
  static void run_##nm(long n) {                                                                                             \
    const parasail_profile_t *P = prof(kind, n);                                                                             \
    parasail_result_t *r = call;                                                                                             \
    SINK += (uint64_t)r->score;                                                                                              \
    parasail_result_free(r);                                                                                                 \
  }
PREP(sw_striped_sse41_16, P16S, parasail_sw_striped_profile_sse41_128_16(P, TS, T, OPEN, EXT))
PREP(sw_striped_sse41_8, P8S, parasail_sw_striped_profile_sse41_128_8(P, TS, T, OPEN, EXT))
PREP(sw_striped_avx2_16, P16A, parasail_sw_striped_profile_avx2_256_16(P, TS, T, OPEN, EXT))
PREP(nw_scan_sse41_16, P16S, parasail_nw_scan_profile_sse41_128_16(P, TS, T, OPEN, EXT))
PREP(nw_scan_avx2_16, P16A, parasail_nw_scan_profile_avx2_256_16(P, TS, T, OPEN, EXT))
PREP(sw_scan_avx2_16, P16A, parasail_sw_scan_profile_avx2_256_16(P, TS, T, OPEN, EXT))

static void prep_diag(long n2) {
  init();
  check(parasail_sw_diag_sse41_128_16(QS, Q, TS, (int)n2, OPEN, EXT, M));
  check(parasail_nw_diag_avx2_256_16(QS, Q, TS, (int)n2, OPEN, EXT, M));
}
static void run_sw_diag_sse41_16(long n) {
  parasail_result_t *r = parasail_sw_diag_sse41_128_16(QS, Q, TS, (int)n, OPEN, EXT, M);
  SINK += (uint64_t)r->score;
  parasail_result_free(r);
}
static void run_nw_diag_avx2_16(long n) {
  parasail_result_t *r = parasail_nw_diag_avx2_256_16(QS, Q, TS, (int)n, OPEN, EXT, M);
  SINK += (uint64_t)r->score;
  parasail_result_free(r);
}

// unit: one query residue (striped / scan; T target rows each) or one target residue (diag; Q query rows each)
const kernel KERNELS[] = {
  K("sw_striped_sse41_16", "parasail_sw_striped_profile_sse41_128_16", 1, 0, 256, 512, prep_sw_striped_sse41_16, run_sw_striped_sse41_16),
  K("sw_striped_sse41_8", "parasail_sw_striped_profile_sse41_128_8", 1, 0, 512, 1024, prep_sw_striped_sse41_8, run_sw_striped_sse41_8),
  K("sw_striped_avx2_16", "parasail_sw_striped_profile_avx2_256_16", 1, 0, 256, 512, prep_sw_striped_avx2_16, run_sw_striped_avx2_16),
  K("nw_scan_sse41_16", "parasail_nw_scan_profile_sse41_128_16", 1, 0, 256, 512, prep_nw_scan_sse41_16, run_nw_scan_sse41_16),
  K("nw_scan_avx2_16", "parasail_nw_scan_profile_avx2_256_16", 1, 0, 256, 512, prep_nw_scan_avx2_16, run_nw_scan_avx2_16),
  K("sw_scan_avx2_16", "parasail_sw_scan_profile_avx2_256_16", 1, 0, 256, 512, prep_sw_scan_avx2_16, run_sw_scan_avx2_16),
  K("sw_diag_sse41_16", "parasail_sw_diag_sse41_128_16", 1, 0, 512, 1024, prep_diag, run_sw_diag_sse41_16),
  K("nw_diag_avx2_16", "parasail_nw_diag_avx2_256_16", 1, 0, 512, 1024, prep_diag, run_nw_diag_avx2_16),
};
NK(KERNELS);
