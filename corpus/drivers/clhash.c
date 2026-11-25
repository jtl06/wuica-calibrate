/* SPDX-License-Identifier: MIT */ // CLHash (Apache-2.0): src/clhash.c included here (built with -msse4.2 -mpclmul). The hot loop is the carry-less
// half-scalar product clmulhalfscalarproductwithoutreduction (two PCLMULQDQ per 32 bytes, the key xored into the data
// first), called directly (in a `flatten` wrapper) on n 8-byte words with an n-word key. Inside clhash() the same loop runs
// over 128-word (1 KiB) blocks, i.e. a fixed 32 iterations nested in the block loop, so clhash() itself is not used.
#include "harness.h"
#include <clhash.c> // angle brackets: "clhash.c" would find this driver itself
static void prep(long n) { for (long i = 0; i < n * 8; i++) AUX[i] = (unsigned char)(i * 89u + 3); }
__attribute__((noinline, used, flatten)) uint64_t k_inner(const uint64_t *s, size_t words) {
  __m128i a = clmulhalfscalarproductwithoutreduction((const __m128i *)AUX, s, words);
  return (uint64_t)_mm_cvtsi128_si64(a) ^ (uint64_t)_mm_extract_epi64(a, 1);
}
static void r(long n) { SINK += k_inner((const uint64_t *)IN, (size_t)n); }
const kernel KERNELS[] = { K("inner_product", "k_inner", 8, 0, 512, 1024, prep, r) };
NK(KERNELS);
