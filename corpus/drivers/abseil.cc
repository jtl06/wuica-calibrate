/* SPDX-License-Identifier: MIT */ // Abseil (Apache-2.0): two low-level loops that build without the rest of Abseil.
//  lowlevelhash  absl::hash_internal::LowLevelHashLenGt64 (absl/hash/internal/hash.cc, the 64-byte block loop behind
//                absl::Hash of long strings; the portable 128-bit-multiply variant: the AES variant needs -maes, which no
//                configuration has). It is in an anonymous namespace and ABSL_ATTRIBUTE_NOINLINE, so this driver includes
//                hash.cc and the loop stays in that (local) symbol.
//  tolower       absl::ascii_internal::AsciiStrToLower(dst, src, n) (absl/strings/ascii.cc, compiled as a library file): the
//                branchless case-folding loop.
#include "harness.h"
#include "absl/hash/internal/hash.cc"
#include "absl/strings/ascii.h"
#ifdef __clang__ // gcc mangles the internal-linkage function with an L
#define LLH "_ZN4absl13hash_internal12_GLOBAL__N_119LowLevelHashLenGt64EmPKhm"
#else
#define LLH "_ZN4absl13hash_internal12_GLOBAL__N_1L19LowLevelHashLenGt64EmPKhm"
#endif
static void prep(long n) {
  (void)n;
  for (int i = 0; i < 16384; i++) AUX[i] = (unsigned char)(32 + (i * 7) % 95); // printable ASCII, mixed case
}
static void r0(long n) { SINK += absl::hash_internal::LowLevelHashLenGt64(1, IN, (size_t)n); }
static void r1(long n) { absl::ascii_internal::AsciiStrToLower((char *)OUT, (const char *)AUX, (size_t)n); }
const kernel KERNELS[] = {
  K("lowlevelhash", LLH, 1, 0, 6144, 12288, 0, r0),
  K("tolower", "_ZN4absl14ascii_internal15AsciiStrToLowerEPcPKcm", 1, 1, 4096, 8192, prep, r1),
};
NK(KERNELS);
