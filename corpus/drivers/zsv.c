/* SPDX-License-Identifier: MIT */ // zsv (MIT): the library TU src/zsv.c is included here (its scanners are static); the scanners are called directly (no mode
// dispatch) on a caller buffer holding one long unquoted CSV cell (n a multiple of 64, so the scalar tails never run): the
// fast engine's 64-byte block loop in skip-cells (row counting) mode (zsv_scan_delim_fast: SSE2 without AVX2, AVX2 with;
// prefix-XOR quote state, no row ends; one block except in gcc-O2/gcc-O2-v3, which keep the SSE2 4x16-byte loop rolled), the compat engine's vec_delims loop (zsv_scan_delim; 16-byte vectors without AVX2,
// 32 with); zsv_strencode_validate and zsv_strencode (in place, replacement '?') on ASCII, flattened into NOINLINE wrappers.
// Not used: the fast engine's cell-storing loop on an unquoted cell and inside a quoted cell (a taken forward jump per block
// in gcc-O2, gcc-O3 and clang-O3-v3; with delimiters, a nested per-delimiter loop), zsv_scan_delim_pull and zsv_scan_fixed (the same
// vec_delims loop).
#include <zsv.c>
#include "harness.h"
#define UNQ (IN)              // ASCII letters
static zsv_parser P;
static void prep(long n) {
  for (long i = 0; i < n + 64; i++) UNQ[i] = (unsigned char)('a' + i % 23);
  if (!P) {
    struct zsv_opts o;
    memset(&o, 0, sizeof o);
    o.delimiter = ',';
    P = zsv_new(&o);
  }
}
static void reset(struct zsv_scanner *s, int skip) {
  s->partial_row_length = 0, s->quoted = 0, s->cell_start = 0, s->row_start = 0, s->row.used = 0, s->have_cell = 0;
  s->abort = 0, s->nonstandard = 0, s->scanned_length = 0, s->old_bytes_read = 0, s->last = 0, s->skip_cells = skip;
}
NOINLINE enum zsv_status k_scan_fast(struct zsv_scanner *s, unsigned char *b, size_t n) { return zsv_scan_delim_fast(s, b, n); }
NOINLINE enum zsv_status k_scan_compat(struct zsv_scanner *s, unsigned char *b, size_t n) { return zsv_scan_delim(s, b, n); }
static void rfs(long n) { reset(P, 1); SINK += k_scan_fast(P, UNQ, (size_t)n) + P->scanned_length + P->data_row_count; }
static void rcu(long n) { reset(P, 0); SINK += k_scan_compat(P, UNQ, (size_t)n) + P->scanned_length; }
NOINLINE __attribute__((flatten)) size_t k_validate(const unsigned char *s, size_t n) {
  return zsv_strencode_validate(s, n, NULL, NULL);
}
NOINLINE __attribute__((flatten)) size_t k_encode(unsigned char *s, size_t n) { return zsv_strencode(s, n, '?', NULL, NULL); }
static void rva(long n) { SINK += k_validate(UNQ, (size_t)n); }
static void ren(long n) { SINK += k_encode(UNQ, (size_t)n); }
const kernel KERNELS[] = {
  K("fast_skip_cells", "zsv_scan_delim_fast", 1, 0, 6144, 12288, prep, rfs),
  K("compat_unquoted", "zsv_scan_delim", 1, 0, 6144, 12288, prep, rcu),
  K("strencode_validate_ascii", "k_validate", 1, 0, 6144, 12288, prep, rva),
  K("strencode_ascii", "k_encode", 1, 0, 6144, 12288, prep, ren),
};
NK(KERNELS);
