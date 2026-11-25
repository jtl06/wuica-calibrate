/* SPDX-License-Identifier: MIT */ // brotli (MIT): encoder loops. enc/compress_fragment.c is included here (it is not in the build line) so that its static
// helpers are NOINLINE flattened wrappers: BuildAndStoreLiteralPrefixCode (the byte histogram of the input, then a
// constant-size Huffman build) and EmitLiterals (one BrotliWriteBits per literal, with the code built from the same data).
// Also FindMatchLengthWithLimit (enc/find_match_length.h, 8 bytes per step) on a match of n bytes and BrotliIsMostlyUTF8
// (enc/utf8_util.c; one BrotliParseAsUTF8 per character) on ASCII text.
// Dropped: the decoder (ProcessCommands: a state machine; the one-shot API also copies the ring buffer out with memcpy),
// RingBufferWrite (memcpy), the hashers' StoreRange loops (tables of 2^14..2^17 entries, far above 24 KiB),
// BrotliCompressFragmentFast/TwoPass on incompressible input (match skipping: step grows with the distance since the last
// match), BrotliEstimateBitCostsForLiterals (calls log2 for counts >= 256), the Huffman tree / bit-depth / population-cost
// loops (trip count fixed by the alphabet size, not n), the dictionary transforms (per-word loops of a few bytes).
#include "harness.h"
#include <string.h>
#include "enc/compress_fragment.c"
#include "enc/utf8_util.h"
#define FL NOINLINE __attribute__((flatten))
static BrotliOnePassArena ARENA;
FL size_t k_lit_prefix(const uint8_t *in, size_t n, uint8_t *depths, uint16_t *bits, size_t *ix, uint8_t *storage) {
  return BuildAndStoreLiteralPrefixCode(&ARENA, in, n, depths, bits, ix, storage);
}
FL void k_emit_literals(const uint8_t *in, size_t n, const uint8_t *depth, const uint16_t *bits, size_t *ix, uint8_t *storage) {
  EmitLiterals(in, n, depth, bits, ix, storage);
}
FL size_t k_match_len(const uint8_t *s1, const uint8_t *s2, size_t limit) { return FindMatchLengthWithLimit(s1, s2, limit); }

static uint8_t DEPTH[256];
static uint16_t BITS[256];
static void prep(long n) {
  (void)n;
  uint64_t x = 88172645463325252ull;
  for (int i = 0; i < 8192; i++) {
    x ^= x << 13; x ^= x >> 7; x ^= x << 17;
    unsigned v = (unsigned)x;
    IN[i] = (unsigned char)((v & 15) + ((v >> 4) & 15) + ((v >> 8) & 7));  // skewed bytes, 0..37
    AUX[32768 + i] = (unsigned char)(v % 11 == 0 ? ' ' : 'a' + (v >> 8) % 26);  // ASCII text
  }
  memset(AUX, 0, 16384);
  size_t ix = 0;
  OUT[0] = 0;
  k_lit_prefix(IN, 8192, DEPTH, BITS, &ix, OUT);
}
static void rh(long n) { size_t ix = 0; OUT[0] = 0; SINK += k_lit_prefix(IN, n, DEPTH, BITS, &ix, OUT); }
static void re(long n) { size_t ix = 0; OUT[0] = 0; k_emit_literals(IN, n, DEPTH, BITS, &ix, OUT); SINK += ix; }
static void rm(long n) { SINK += k_match_len(AUX, AUX + 64, n); }
static void ru(long n) { SINK += BrotliIsMostlyUTF8(AUX + 32768, 0, ~(size_t)0, n, 0.75); }
const kernel KERNELS[] = {
  K("literal_histogram", "k_lit_prefix", 1, 0, 4096, 8192, prep, rh),
  K("emit_literals", "k_emit_literals", 1, 0, 4096, 8192, prep, re),
  K("match_len", "k_match_len", 1, 0, 4096, 8192, prep, rm),
  K("is_mostly_utf8", "BrotliIsMostlyUTF8", 1, 0, 4096, 8192, prep, ru),
};
NK(KERNELS);
