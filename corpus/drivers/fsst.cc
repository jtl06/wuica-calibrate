/* SPDX-License-Identifier: MIT */ // FSST (MIT): the inline string decompressor fsst_decompress (fsst.h, 8-bit codes) in a NOINLINE driver function. Main loop: 4
// codes per step while the next 4 bytes hold no escape code (255); each code stores its 8-byte symbol unaligned and advances the
// output by len[code]. The symbol table is filled by prep (deterministic 1-8 byte symbols; codes 0..254, so no escapes).
// Unit: 1 code byte; output 1-8 bytes per code (4.5 on average). (fsst12.h's 12-bit decompressor does not compile as C++
// with gcc or clang: it passes an unsigned long long * as unsigned long *.)
#include "harness.h"
#include "fsst.h"

static fsst_decoder_t D8;
extern "C" NOINLINE __attribute__((flatten)) size_t k_decompress8(const unsigned char *in, size_t n, unsigned char *out) {
  return fsst_decompress(&D8, n, in, 32768, out);
}
static void prep(long n) {
  (void)n;
  uint64_t x = 0x9e3779b97f4a7c15ull;
#define RND (x ^= x << 13, x ^= x >> 7, x ^= x << 17, x)
  for (int c = 0; c < 255; c++) D8.len[c] = (unsigned char)(1 + RND % 8), D8.symbol[c] = RND;
  for (int i = 0; i < 4096; i++) IN[i] = (unsigned char)(RND % 255);
}
static void r8(long n) { SINK += k_decompress8(IN, (size_t)n, OUT); }
const kernel KERNELS[] = {
  K("decompress8", "k_decompress8", 1, 0, 1024, 2048, prep, r8),
};
NK(KERNELS);
