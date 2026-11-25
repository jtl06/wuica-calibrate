/* SPDX-License-Identifier: MIT */ // SSW, Complete-Striped-Smith-Waterman-Library (MIT): the SSE2 striped Smith-Waterman kernels sw_sse2_byte (16 x 8-bit lanes)
// and sw_sse2_word (8 x 16-bit lanes), forward pass, score and end position only. They are static in ssw.c, which is included
// here (SSE2 only: compiles at baseline x86-64); NOINLINE flatten wrappers pin each kernel into one symbol in every build.
// n = read (query) length: the inner striped loop runs segLen = n / lanes times per reference row; the reference is fixed at
// T = 256 rows. The query profile (qP_byte / qP_word) is built once per distinct n (prep builds the four sizes the harness
// uses; other sizes are built on first use and cached). Random DNA, match 2, mismatch -3, gap open 10, extend 1: low scores,
// so the byte kernel's overflow exit and the terminate test (-1, as ssw_align passes it) are never taken, and the lazy-F loop
// leaves at its first test.
#include "harness.h"
#include <ssw.c> // angle brackets: not this file

#define T 256
#define GO 10
#define GE 1
static int8_t MAT[25];
static const int8_t *RD, *RF; // read (IN), reference (IN + 2048), values 0..3
static uint8_t BIAS;

NOINLINE __attribute__((flatten)) alignment_end *k_ssw_byte(const __m128i *p, int32_t readLen) {
  return sw_sse2_byte(RF, 0, T, readLen, GO, GE, p, (uint8_t)-1, BIAS, readLen / 2);
}
NOINLINE __attribute__((flatten)) alignment_end *k_ssw_word(const __m128i *p, int32_t readLen) {
  return sw_sse2_word(RF, 0, T, readLen, GO, GE, p, (uint16_t)-1, readLen / 2);
}

static struct { int word; long n; __m128i *p; } cache[32];
static int ncache;
static const __m128i *prof(int word, long n) {
  for (int i = 0; i < ncache; i++)
    if (cache[i].word == word && cache[i].n == n) return cache[i].p;
  if (ncache == 32) exit(4);
  __m128i *p = word ? qP_word(RD, MAT, (int32_t)n, 5) : qP_byte(RD, MAT, (int32_t)n, 5, BIAS);
  cache[ncache].word = word, cache[ncache].n = n, cache[ncache].p = p, ncache++;
  return p;
}
static void init(void) {
  if (RD) return;
  for (int i = 0; i < 5; i++)
    for (int j = 0; j < 5; j++) MAT[i * 5 + j] = (i == 4 || j == 4) ? 0 : i == j ? 2 : -3;
  BIAS = 3;
  uint64_t x = 0x9e3779b97f4a7c15ull;
  for (int i = 0; i < 4096; i++) x = x * 6364136223846793005ull + 1442695040888963407ull, IN[i] = (unsigned char)(x >> 62);
  RD = (const int8_t *)IN, RF = (const int8_t *)IN + 2048;
}
static void prep(int word, long n2) {
  init();
  for (int k = 1; k <= 4; k++) {
    long n = n2 * k / 4;
    alignment_end *b = word ? k_ssw_word(prof(word, n), (int32_t)n) : k_ssw_byte(prof(word, n), (int32_t)n);
    if (b[0].score >= 200 || b[0].ref < 0) {
      fprintf(stderr, "ssw: unexpected score %d\n", b[0].score);
      exit(5);
    }
    free(b);
  }
}
static void prep_byte(long n2) { prep(0, n2); }
static void prep_word(long n2) { prep(1, n2); }
static void run_byte(long n) {
  alignment_end *b = k_ssw_byte(prof(0, n), (int32_t)n);
  SINK += b[0].score + b[0].read;
  free(b);
}
static void run_word(long n) {
  alignment_end *b = k_ssw_word(prof(1, n), (int32_t)n);
  SINK += b[0].score + b[0].read;
  free(b);
}

// unit: one read residue (T reference rows each)
const kernel KERNELS[] = {
  K("sw_sse2_byte", "k_ssw_byte", 1, 0, 512, 1024, prep_byte, run_byte),
  K("sw_sse2_word", "k_ssw_word", 1, 0, 256, 512, prep_word, run_word),
};
NK(KERNELS);
