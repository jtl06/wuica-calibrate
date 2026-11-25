/* SPDX-License-Identifier: MIT */ // mum-hash (MIT): header-only, each loop inlined into a NOINLINE function here.
//  mum     mum_hash: 64-byte loop, four 64x64->128 multiply-and-xor mixes (with the zero-operand guard of the default safe
//          variant) and a state re-randomization multiply per iteration
//  vmum    vmum_hash: 512-byte loop over 16 32-byte blocks; AVX2 32x32->64 multiplies (vpmuludq) in the -v3/-v4 builds, the
//          scalar 4-lane fallback (32x32->64 products) in the baseline builds. Flat only in the clang -O3 AVX2 builds: gcc
//          (all builds) and clang -O2 keep part of the 8-step block loop as an inner loop.
// mum is flat except at gcc -O2 / -O2-v3 (the 4-step inner loop is kept there). Not used: mum512.h (gcc keeps _mc_mum out
// of line, since the header defines `inline` away and gives _mc_hash_aligned its own optimize attribute; clang keeps the
// 4x4 product loops partly rolled), mum-prng.h (one value per call).
// clang lacks gcc's __builtin_ia32_pcmpeqq256 (used by vmum.h's AVX2
// zero guard); it is mapped to the equivalent generic vector compare for clang.
#include "harness.h"
#if defined(__clang__) && defined(__AVX2__)
#define __builtin_ia32_pcmpeqq256(a, b) ((a) == (b))
#endif
#include "mum.h"
#include "vmum.h"
NOINLINE uint64_t k_mum(const void *p, size_t n) { return mum_hash(p, n, 1); }
NOINLINE uint64_t k_vmum(const void *p, size_t n) { return vmum_hash(p, n, 1); }
static void rm(long n) { SINK += k_mum(IN, (size_t)n); }
static void rv(long n) { SINK += k_vmum(IN, (size_t)n); }
const kernel KERNELS[] = {
  K("mum", "k_mum", 1, 0, 6144, 12288, 0, rm),
  K("vmum", "k_vmum", 1, 0, 6144, 12288, 0, rv),
};
NK(KERNELS);
