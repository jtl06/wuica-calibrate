/* SPDX-License-Identifier: MIT */ // zlib-ng (Zlib): Adler-32 (C, SSSE3, AVX2), CRC-32 (braid, VPCLMULQDQ/AVX2), the hash-chain slide of deflate (C, SSE2, AVX2:
// the static slide_hash_chain loops of slide_hash_*.c, included here, with entries = n) and chunkmemset_safe (C, AVX2: inflate's
// overlapping match copy, distance 3). The per-ISA functions are called directly, not through the functable.
#include "harness.h"
#include "zbuild.h"
#include "deflate.h"
#include "arch_functions.h"
#include "arch/generic/slide_hash_c.c"
#define slide_hash_chain slide_hash_chain_sse2
#include "arch/x86/slide_hash_sse2.c"
#undef slide_hash_chain
#if defined(__clang__)
#pragma clang attribute push(__attribute__((target("avx2"))), apply_to = function)
#else
#pragma GCC push_options
#pragma GCC target("avx2")
#endif
#define slide_hash_chain slide_hash_chain_avx2
#include "arch/x86/slide_hash_avx2.c"
#undef slide_hash_chain
NOINLINE void k_slide_avx2(Pos *t, uint32_t n) { slide_hash_chain_avx2(t, n, _mm256_set1_epi16(0x4000)); }
#if defined(__clang__)
#pragma clang attribute pop
#else
#pragma GCC pop_options
#endif
NOINLINE void k_slide_c(Pos *t, uint32_t n) { slide_hash_c_chain(t, n, 0x4000); }
NOINLINE void k_slide_sse2(Pos *t, uint32_t n) { slide_hash_chain_sse2(t, n, _mm_set1_epi16(0x4000)); }
static void prep(long n) {
  for (long i = 0; i < n; i++) IN[i] = (unsigned char)(i * 131u + (i >> 7));
  for (long i = 0; i < n; i++) ((Pos *)OUT)[i] = (Pos)(i * 40503u);
}
#define R(fn, f) static void fn(long n) { SINK += f(1, IN, (size_t)n); }
R(ac, adler32_c) R(as, adler32_ssse3) R(aa, adler32_avx2) R(cb, crc32_braid) R(cv, crc32_vpclmulqdq_avx2)
static void sc(long n) { k_slide_c((Pos *)OUT, (uint32_t)n); SINK += OUT[0]; }
static void ss(long n) { k_slide_sse2((Pos *)OUT, (uint32_t)n); SINK += OUT[0]; }
static void sa(long n) { k_slide_avx2((Pos *)OUT, (uint32_t)n); SINK += OUT[0]; }
static void mc(long n) { SINK += (uintptr_t)chunkmemset_safe_c(OUT + 3, OUT, (size_t)n, (size_t)n + 256); }
static void ma(long n) { SINK += (uintptr_t)chunkmemset_safe_avx2(OUT + 3, OUT, (size_t)n, (size_t)n + 256); }
const kernel KERNELS[] = {
  K("adler32_c", "adler32_c", 1, 0, 2048, 4096, prep, ac),
  K("adler32_ssse3", "adler32_ssse3", 1, 0, 2048, 4096, prep, as),
  K("adler32_avx2", "adler32_avx2", 1, 0, 2048, 4096, prep, aa),
  K("crc32_braid", "crc32_braid", 1, 0, 4096, 8192, prep, cb),
  K("crc32_vpclmul_avx2", "crc32_vpclmulqdq_avx2", 1, 0, 4096, 8192, prep, cv),
  K("slide_hash_c", "k_slide_c", 0, 2, 2048, 4096, prep, sc),
  K("slide_hash_sse2", "k_slide_sse2", 0, 2, 2048, 4096, prep, ss),
  K("slide_hash_avx2", "k_slide_avx2", 0, 2, 2048, 4096, prep, sa),
  K("chunkmemset_c", "chunkmemset_safe_c", 0, 1, 4096, 8192, prep, mc),
  K("chunkmemset_avx2", "chunkmemset_safe_avx2", 0, 1, 4096, 8192, prep, ma),
};
NK(KERNELS);
