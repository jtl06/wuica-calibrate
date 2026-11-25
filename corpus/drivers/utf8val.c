/* SPDX-License-Identifier: MIT */ // fastvalidate-utf-8 (Lemire et al., Apache-2.0 OR BSL-1.0 OR MIT): header-only UTF-8 and ASCII validation, the static functions of
// include/simdasciicheck.h and include/simdutf8check.h called directly (no dispatch). validate_ascii_fast (SSE2, all builds);
// validate_utf8_fast (SSSE3/SSE4.1), validate_utf8_fast_avx, validate_utf8_fast_avx_asciipath and validate_ascii_fast_avx in
// builds with AVX2; validate_ascii_fast_avx512 in -v4 builds (the AVX-512 UTF-8 validator needs VBMI, which x86-64-v4 lacks).
#include "harness.h"
#include "simdasciicheck.h"
#if defined(__SSE4_1__)
#include "simdutf8check.h"
#endif
#ifdef __AVX512F__
#include "simdasciicheck_avx512.h"
#endif
#define ASC ((const char *)IN)
#define MIX ((const char *)IN + 16384)
static void prep(long n) {
  static const char pat[] = "ab\xC3\xA9" "cd\xE4\xB8\xAD" " ";  // a b U+00E9 c d U+4E2D space
  for (long i = 0; i < n + 64; i++) IN[i] = (unsigned char)('a' + i % 23), IN[16384 + i] = (unsigned char)pat[i % 10];
}
#define R(fn, f, buf) NOINLINE bool k_##f(const char *p, size_t n) { return f(p, n); } \
  static void fn(long n) { SINK += k_##f(buf, (size_t)n); }
R(ra, validate_ascii_fast, ASC)
#if defined(__SSE4_1__)
R(ru, validate_utf8_fast, MIX)
#endif
#if defined(__AVX2__)
R(raa, validate_ascii_fast_avx, ASC) R(rua, validate_utf8_fast_avx, MIX) R(ruap, validate_utf8_fast_avx_asciipath, ASC)
#endif
#ifdef __AVX512F__
R(ra512, validate_ascii_fast_avx512, ASC)
#endif
const kernel KERNELS[] = {
  K("ascii_sse2", "k_validate_ascii_fast", 1, 0, 4096, 8192, prep, ra),
#if defined(__SSE4_1__)
  K("utf8_sse41", "k_validate_utf8_fast", 1, 0, 4096, 8192, prep, ru),
#endif
#if defined(__AVX2__)
  K("ascii_avx2", "k_validate_ascii_fast_avx", 1, 0, 4096, 8192, prep, raa),
  K("utf8_avx2", "k_validate_utf8_fast_avx", 1, 0, 4096, 8192, prep, rua),
  K("utf8_avx2_asciipath", "k_validate_utf8_fast_avx_asciipath", 1, 0, 4096, 8192, prep, ruap),
#endif
#ifdef __AVX512F__
  K("ascii_avx512", "k_validate_ascii_fast_avx512", 1, 0, 4096, 8192, prep, ra512),
#endif
};
NK(KERNELS);
