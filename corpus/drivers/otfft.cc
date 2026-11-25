/* SPDX-License-Identifier: MIT */ // OTFFT (DEWETRON's maintained fork, MIT), double-precision complex: single Stockham passes of the mixed-radix FFT
// (otfft_mixedradix.h, runtime n and stride s), called directly with one outer trip: the twiddle-free last passes fwdendR
// (s = 2n, two complex values per vector, eo = true: out of place), the strided core passes fwdcoreR with n = R, s = 2n
// (hoisted twiddles), the unit-stride core passes with s = 1, n = R * count (per-iteration twiddle powers), and the scalar
// radix-3/5 passes (one complex per xmm). All IN -> OUT with unit twiddles in AUX. The ISA is the build's: SSE2 with emulated
// 256-bit pairs in the baseline configurations, AVX (+FMA) in -march=x86-64-v3/v4; no runtime dispatch (the library's factory
// and CPU detection in otfft.cpp are not used).
#define OTFFT_NAMESPACE OTFFT_RL
#include "harness.h"
#include "otfft_misc.h"
#include "otfft_mixedradix.h"
using namespace OTFFT_RL::OTFFT_MixedRadix;
using OTFFT::complex_t;
#define FLAT extern "C" __attribute__((noinline, used, flatten))
#define X ((complex_t *)IN)
#define Y ((complex_t *)OUT)
#define W ((const complex_t *)AUX)
FLAT void k_end2(long n) { fwdend2((int)(2 * n), true, X, Y); }
FLAT void k_end4(long n) { fwdend4((int)(2 * n), true, X, Y); }
FLAT void k_end8(long n) { fwdend8((int)(2 * n), true, X, Y); }
FLAT void k_core4s(long n) { fwdcore4(4, (int)(2 * n), X, Y, W); }
FLAT void k_core8s(long n) { fwdcore8(8, (int)(2 * n), X, Y, W); }
FLAT void k_core2(long n) { fwdcore2((int)(2 * n), 1, X, Y, W); }
FLAT void k_core4(long n) { fwdcore4((int)(4 * n), 1, X, Y, W); }
FLAT void k_core8(long n) { fwdcore8((int)(8 * n), 1, X, Y, W); }
FLAT void k_core5(long n) { fwdcore5(5, (int)n, X, Y, W); }
FLAT void k_end3(long n) { fwdend3((int)n, true, X, Y, W); }
static void prep(long n) {
  (void)n;
  double *in = (double *)IN, *out = (double *)OUT, *aux = (double *)AUX;
  for (int i = 0; i < 4096; i++) in[i] = 0.25 + (double)((i * 37) % 101) / 128.0, out[i] = 0.5;
  for (int i = 0; i < 2048; i++) aux[2 * i] = std::cos(0.002 * i), aux[2 * i + 1] = -std::sin(0.002 * i);
}
#define R(f, k) static void f(long n) { k(n); SINK += *(uint64_t *)(OUT + 64); }
R(r1, k_end2) R(r2, k_end4) R(r3, k_end8) R(r4, k_core4s) R(r5, k_core8s) R(r6, k_core2) R(r7, k_core4) R(r8, k_core8)
R(r9, k_core5) R(r10, k_end3)
// unit: one loop iteration; bytes of 16-byte complex values read from IN / written to OUT per iteration (twiddles extra)
const kernel KERNELS[] = {
  K("fwdend2", "k_end2", 64, 64, 64, 128, prep, r1),
  K("fwdend4", "k_end4", 128, 128, 32, 64, prep, r2),
  K("fwdend8", "k_end8", 256, 256, 24, 48, prep, r3),
  K("fwdcore4_strided", "k_core4s", 128, 128, 32, 64, prep, r4),
  K("fwdcore8_strided", "k_core8s", 256, 256, 24, 48, prep, r5),
  K("fwdcore2", "k_core2", 32, 32, 128, 256, prep, r6),
  K("fwdcore4", "k_core4", 64, 64, 64, 128, prep, r7),
  K("fwdcore8", "k_core8", 128, 128, 32, 64, prep, r8),
  K("fwdcore5", "k_core5", 80, 80, 64, 128, prep, r9),
  K("fwdend3", "k_end3", 48, 48, 96, 192, prep, r10),
};
NK(KERNELS);
