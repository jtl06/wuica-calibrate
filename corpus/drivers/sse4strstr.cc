/* SPDX-License-Identifier: MIT */ // sse4-strstr (BSD-2-Clause, W. Muła): substring search variants from the repository's .cpp files (normally combined by
// src/all.h), included here with the ISA each needs set per function by target pragmas (SSE2/SWAR/scalar: no pragma; SSSE3;
// SSE4.2; AVX2), so the default x86-64 builds get the same code paths. Haystack: n bytes of lowercase letters, space and
// punctuation; needle "QUANTIZE" (k = 8; "QUAN" for the 4-byte variant): no needle character occurs in the haystack, so the
// candidate-verification branches are never taken and every search scans the whole haystack. The dispatchers' k = 8 cases
// inline their template loop (memcmp only on candidates); the mpsadbw variants are called at their *_anysize/_long function.
#include "harness.h"
#include <cassert>
#include <cstring>
#include <cstdint>
#include <string>
#include <sys/types.h>
#include "common.h"
#include "utils/bits.cpp"
#include "fixed-memcmp.cpp"
#include "scalar.cpp"
#include "swar64-strstr-v2.cpp"
#include "sse2-strstr.cpp"
#include "sse-naive-strstr.cpp"

#ifdef __clang__
#pragma clang attribute push(__attribute__((target("ssse3"))), apply_to = function)
#else
#pragma GCC push_options
#pragma GCC target("ssse3")
#endif
#ifdef __clang__
#define _mm_cvtsi64x_si128 _mm_cvtsi64_si128 // GCC-only alias used by sse2-needle4.cpp
#endif
#include "sse2-needle4.cpp"
#ifdef __clang__
#pragma clang attribute pop
#else
#pragma GCC pop_options
#endif

#ifdef __clang__
#pragma clang attribute push(__attribute__((target("sse4.2"))), apply_to = function)
#else
#pragma GCC push_options
#pragma GCC target("sse4.2")
#endif
#include "utils/sse.cpp"
#include "sse4-strstr.cpp"
#include "sse4-strstr-unrolled.cpp"
#include "sse4.2-strstr.cpp"
#ifdef __clang__
#pragma clang attribute pop
#else
#pragma GCC pop_options
#endif

#ifdef __clang__
#pragma clang attribute push(__attribute__((target("avx2"))), apply_to = function)
#else
#pragma GCC push_options
#pragma GCC target("avx2")
#endif
#include "utils/avx2.cpp"
#include "avx2-strstr.cpp"
#include "avx2-strstr-v2.cpp"
#ifdef __clang__
#pragma clang attribute pop
#else
#pragma GCC pop_options
#endif

static const char NEEDLE[] = "QUANTIZE\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0";
typedef size_t (*find_fn)(const char *, size_t, const char *, size_t);
static void prep(long n) {
  static const char alpha[] = "abcdefghijklmnopqrstuvwxyz abcdefghijklmnopqrstuvwxyz  ,.";
  uint32_t x = 12345;
  for (long i = 0; i < n + 128; i++) x = x * 1103515245u + 12345u, IN[i] = alpha[(x >> 16) % (sizeof alpha - 1)];
}
// called through a volatile table so that the compiler cannot inline the searches into the harness callbacks
static find_fn volatile FN[10] = {strstr_naive, swar64_strstr_v2, sse2_strstr_v2, sse_naive_strstr, sse2_strstr_needle4_v2,
                                  sse4_strstr_anysize, sse4_strstr_unrolled_anysize, sse42_strstr, avx2_strstr_v2, avx2_strstr_long};
static inline void go(int f, long n, size_t k) { SINK += FN[f]((const char *)IN, (size_t)n, NEEDLE, k); }
static void r1(long n) { go(0, n, 8); }
static void r2(long n) { go(1, n, 8); }
static void r3(long n) { go(2, n, 8); }
static void r4(long n) { go(3, n, 8); }
static void r5(long n) { go(4, n, 4); }
static void r6(long n) { go(5, n, 8); }
static void r7(long n) { go(6, n, 8); }
static void r8(long n) { go(7, n, 8); }
static void r9(long n) { go(8, n, 8); }
static void r10(long n) { go(9, n, 8); }
const kernel KERNELS[] = {
  K("strstr_naive", "_Z12strstr_naivePKcmS0_m", 1, 0, 8192, 16384, prep, r1),
  K("swar64_strstr_v2", "_Z16swar64_strstr_v2PKcmS0_m", 1, 0, 8192, 16384, prep, r2),
  K("sse2_strstr_v2", "_Z14sse2_strstr_v2PKcmS0_m", 1, 0, 8192, 16384, prep, r3),
  K("sse_naive_strstr", "_Z16sse_naive_strstrPKcmS0_m", 1, 0, 8192, 16384, prep, r4),
  K("sse2_needle4_v2", "_Z22sse2_strstr_needle4_v2PKcmS0_m", 1, 0, 8192, 16384, prep, r5),
  K("sse4_strstr_mpsadbw", "_Z19sse4_strstr_anysizePKcmS0_m", 1, 0, 8192, 16384, prep, r6),
  K("sse4_strstr_unrolled", "_Z28sse4_strstr_unrolled_anysizePKcmS0_m", 1, 0, 8192, 16384, prep, r7),
  K("sse42_strstr_pcmpestrm", "_Z12sse42_strstrPKcmS0_m", 1, 0, 8192, 16384, prep, r8),
  K("avx2_strstr_v2", "_Z14avx2_strstr_v2PKcmS0_m", 1, 0, 8192, 16384, prep, r9),
  K("avx2_strstr_mpsadbw", "_Z16avx2_strstr_longPKcmS0_m", 1, 0, 8192, 16384, prep, r10),
};
NK(KERNELS);
