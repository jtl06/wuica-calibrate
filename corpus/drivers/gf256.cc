/* SPDX-License-Identifier: MIT */ // wirehair's gf256 (BSD-3-Clause, gf256.cpp): GF(256) region ops used by the codec: muladd (z ^= y*x), mul (z = y*x), add
// (z ^= x), add2 (z ^= x ^ y), addset (z = x ^ y), memswap. gf256.cpp dispatches on CPU flags that are static bools set from
// cpuid, so it is included here (not compiled separately) and each kernel's prep pins the flags: AVX-512 and GFNI off on every
// machine, AVX2 on or off and SSSE3 on or off per kernel. AVX2 kernels: the target("avx2") helpers in the baseline builds,
// the inline __AVX2__ paths in the -march=x86-64-v3 builds; SSSE3 kernels: the pshufb helpers; scalar: the 8-byte table loop.
#include "harness.h"
#include "gf256.cpp"
static void flags(bool avx2, bool ssse3) {
  static bool init;
  if (!init) { if (gf256_init() != 0) __builtin_trap(); init = true; }
#if defined(GF256_TRY_TARGET_AVX512)
  CpuHasTargetAVX512 = false;
#endif
#if defined(GF256_TRY_TARGET_GFNI)
  CpuHasTargetGFNI = false;
#endif
#if defined(GF256_TRY_GFNI)
  CpuHasGFNI = false;
#endif
#if defined(GF256_TRY_AVX512)
  CpuHasAVX512 = false;
#endif
  CpuHasAVX2 = avx2;
  CpuHasSSSE3 = ssse3;
  for (int i = 0; i < 16384; i++) IN[i] = (uint8_t)(i * 37 + (i >> 8) * 101), AUX[i] = (uint8_t)(i * 59 + 3), OUT[i] = (uint8_t)i;
}
static void pa(long) { flags(true, true); }
static void ps(long) { flags(false, true); }
static void p0(long) { flags(false, false); }
static void rma(long n) { gf256_muladd_mem(OUT, 0x8e, IN, (int)n); SINK += OUT[0]; }
static void rmu(long n) { gf256_mul_mem(OUT, IN, 0x8e, (int)n); SINK += OUT[0]; }
static void radd(long n) { gf256_add_mem(OUT, IN, (int)n); SINK += OUT[0]; }
static void radd2(long n) { gf256_add2_mem(OUT, IN, AUX, (int)n); SINK += OUT[0]; }
static void rset(long n) { gf256_addset_mem(OUT, IN, AUX, (int)n); SINK += OUT[0]; }
static void rswp(long n) { gf256_memswap(OUT, AUX, (int)n); SINK += OUT[0]; }
const kernel KERNELS[] = {
  K("muladd_avx2", "gf256_muladd_mem", 1, 1, 4096, 8192, pa, rma),
  K("muladd_ssse3", "gf256_muladd_mem_ssse3", 1, 1, 4096, 8192, ps, rma),
  K("muladd_scalar", "gf256_muladd_mem", 1, 1, 4096, 8192, p0, rma),
  K("mul_avx2", "gf256_mul_mem", 1, 1, 4096, 8192, pa, rmu),
  K("mul_ssse3", "gf256_mul_mem_ssse3", 1, 1, 4096, 8192, ps, rmu),
  K("add_avx2", "gf256_add_mem", 1, 1, 4096, 8192, pa, radd),
  K("add_sse2", "gf256_add_mem", 1, 1, 4096, 8192, ps, radd),
  K("add2_avx2", "gf256_add2_mem", 1, 1, 4096, 8192, pa, radd2),
  K("addset_avx2", "gf256_addset_mem", 1, 1, 4096, 8192, pa, rset),
  K("memswap_avx2", "gf256_memswap", 1, 1, 4096, 8192, pa, rswp),
};
NK(KERNELS);
