/* SPDX-License-Identifier: MIT */ // Meow hash v0.5 (Zlib): AES-NI hash, header-only (meow_hash_x64_aesni.h, built with -maes -msse4.1 for all configurations).
// The loop is the 256-byte block loop (eight 32-byte MEOW_MIX steps: aesdec, paddq, pxor over eight lanes), in the
// non-prefetching form used below MEOW_PREFETCH_LIMIT (256 KiB): once in MeowHash (one-shot, lanes in registers) and once in
// MeowAbsorbBlocks behind the streaming MeowBegin/MeowAbsorb/MeowEnd interface, each inlined into a NOINLINE function here (k_meow_absorb is `flatten` for gcc,
// and the header's functions are always_inline for clang, whose flatten is not recursive; otherwise MeowAbsorbBlocks stays
// out of line).
#include "harness.h"
#ifdef __clang__ // clang's flatten is not recursive: make the library's functions always_inline instead
#pragma clang attribute push(__attribute__((always_inline)), apply_to = function)
#endif
#include "meow_hash_x64_aesni.h"
#ifdef __clang__
#pragma clang attribute pop
#endif
NOINLINE uint64_t k_meow(const void *p, size_t n) { return MeowU64From(MeowHash(MeowDefaultSeed, n, (void *)p), 0); }
static meow_state S;
__attribute__((noinline, used, flatten)) void k_meow_absorb(const void *p, size_t n) { MeowAbsorb(&S, n, (void *)p); }
static void rh(long n) { SINK += k_meow(IN, (size_t)n); }
static void ra(long n) { MeowBegin(&S, MeowDefaultSeed); k_meow_absorb(IN, (size_t)n); SINK += MeowU64From(MeowEnd(&S, 0), 0); }
const kernel KERNELS[] = {
  K("meowhash", "k_meow", 1, 0, 6144, 12288, 0, rh),
  K("absorb", "k_meow_absorb", 1, 0, 6144, 12288, 0, ra),
};
NK(KERNELS);
