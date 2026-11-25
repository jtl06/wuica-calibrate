/* SPDX-License-Identifier: MIT */ // fast_float (Apache-2.0 OR BSL-1.0 OR MIT): header-only from_chars of a base-10 uint64_t with a long digit run (the result is
// out of range; parse_int_string makes one pass over the digits); the loops are inlined into the k_* functions of this file:
// the 8-digit SWAR loop (char), the SSE2 8-digit loop (char16_t), the scalar digit loop (char32_t, no SIMD path).
// Not used: from_chars of a double with more than 19 digits parses the digits twice (a span-less pass, then a re-parse).
#include "harness.h"
#include "fast_float/fast_float.h"
#define C8 ((char *)IN)
#define C16 ((char16_t *)(IN + 16384))
#define C32 ((char32_t *)(IN + 40960))
static void prep(long n) {
  for (long i = 0; i < n + 64; i++) {
    char c = (char)('1' + i % 9);
    C8[i] = c, C16[i] = (char16_t)c;
    if (i < 4096 + 64) C32[i] = (char32_t)c;
  }
}
template <typename UC> static uint64_t parse(const UC *p, const UC *e) {
  uint64_t v = 0;
  auto r = fast_float::from_chars(p, e, v);
  return v + (uint64_t)(r.ptr - p) + (uint64_t)r.ec;
}
extern "C" {
NOINLINE uint64_t k_int_u8(const char *p, long n) { return parse(p, p + n); }
NOINLINE uint64_t k_int_u16(const char16_t *p, long n) { return parse(p, p + n); }
NOINLINE uint64_t k_int_u32(const char32_t *p, long n) { return parse(p, p + n); }
}
static void r8(long n) { SINK += k_int_u8(C8, n); }
static void r16(long n) { SINK += k_int_u16(C16, n); }
static void r32(long n) { SINK += k_int_u32(C32, n); }
const kernel KERNELS[] = {
  K("int_swar_u8", "k_int_u8", 1, 0, 4096, 8192, prep, r8),
  K("int_sse2_u16", "k_int_u16", 2, 0, 4096, 8192, prep, r16),
  K("int_scalar_u32", "k_int_u32", 4, 0, 2048, 4096, prep, r32),
};
NK(KERNELS);
