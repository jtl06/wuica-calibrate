/* SPDX-License-Identifier: MIT */ // snappy (BSD-3-Clause): snappy.cc is included here (unity build) to reach its internal functions. Kernels: the DecompressBranchless tag loop of a mixed
// stream (8-byte literal + 24-byte copy, alternating) and of a copy-only stream (64-byte copies at distance 256);
// the validator's instance of it on the copy-only stream; CompressFragment and CompressFragmentDoubleHash (levels 1 and 2) of
// zeros (FindMatchLength / FindMatchLengthPlain over the whole input), with a 256-entry table cleared before each call (the
// size snappy itself uses for inputs up to 256 bytes).
// Dropped: decompression of long literals (Append -> memcpy of the literal: a glibc call); compression of incompressible
// input (match skipping: the step grows with the distance since the last match); snappy::Compress/RawCompress (WorkingMemory
// allocation and a memset of a table whose size grows with n).
#include "harness.h"
#include <stdio.h>
#include <stdlib.h>
#include <snappy.cc>  // angle brackets: not this driver (tools/drivers/snappy.cc)
// Each kernel calls the library function through a volatile pointer, so that both compilers keep it out of line under its
// own (mangled) name: DecompressBranchless<char*> (the decoder's tag loop, as RawUncompress -> SnappyArrayWriter runs it),
// DecompressBranchless<unsigned long> (the same loop as IsValidCompressedBuffer -> SnappyDecompressionValidator runs it: lengths
// only, MemCopy64 is a no-op) and internal::CompressFragment / CompressFragmentDoubleHash.
typedef std::pair<const uint8_t *, ptrdiff_t> (*BLA)(const uint8_t *, const uint8_t *, ptrdiff_t, char *, ptrdiff_t);
typedef std::pair<const uint8_t *, ptrdiff_t> (*BLV)(const uint8_t *, const uint8_t *, ptrdiff_t, size_t, ptrdiff_t);
static BLA volatile DEC = snappy::DecompressBranchless<char *>;
static BLV volatile VAL = snappy::DecompressBranchless<size_t>;
static char *(*volatile CF1)(const char *, size_t, char *, uint16_t *, int) = snappy::internal::CompressFragment;
static char *(*volatile CF2)(const char *, size_t, char *, uint16_t *, int, uint16_t *, int) =
    snappy::internal::CompressFragmentDoubleHash;

// compressed streams for n = 0.5, 0.75, 1, 1.5, 2 x n1 (kinds: 0 mixed, 1 copy-only)
// n1 = 6144: DecompressBranchless stops 2 * kSlopBytes + 1 bytes before the end of the stream (about 2.7 KiB of output for
// the copy-only stream), so every size of the default pairs must be above that for the time to be linear in n
#define N1 6144
#define NS 5  // measured sizes per kernel (see SZ)
static char CS[2][NS][12000];
static size_t CL[2][NS];
static uint16_t T1[256], T2[256];
// one precompressed stream per measured size: n = 0.5, 0.75, 1, 1.5, 2 x n1 (the default RL_PAIRS); any other n aborts
static const long SZ[NS] = {N1 / 2, 3 * N1 / 4, N1, 3 * N1 / 2, 2 * N1};
static int slot(long n) {
  for (int s = 0; s < NS; s++)
    if (SZ[s] == n) return s;
  fprintf(stderr, "no precompressed stream for n = %ld\n", n);
  abort();
}
// DecompressBranchless leaves long literals (> 60 bytes) to the slow path, and each stream starts with one (the first 128 or
// 256 bytes): the kernels start after it, at tag offset TO with output offset OO; OUT holds the decompressed data beforehand
static size_t TO[2][NS], OO[2];
static char SRC[2][12288];
static void prep(long n) {
  (void)n;
  uint64_t x = 88172645463325252ull;
  for (int i = 0; i < 12288; i++) { x ^= x << 13; x ^= x >> 7; x ^= x << 17; SRC[0][i] = SRC[1][i] = (char)x; }
  for (int i = 128; i < 12288; i++) if ((i & 31) >= 8) SRC[0][i] = SRC[0][i - 128];
  for (int i = 256; i < 12288; i++) SRC[1][i] = SRC[1][i - 256];
  for (int s = 0; s < NS; s++)
    for (int k = 0; k < 2; k++) {
      snappy::RawCompress(SRC[k], SZ[s], CS[k][s], &CL[k][s]);
      const unsigned char *c = (const unsigned char *)CS[k][s];
      size_t v = 0;
      while (c[v] & 0x80) v++;  // varint: uncompressed length
      v++;
      size_t nb = (c[v] >> 2) - 59, len = 0;  // literal tag with a 1..4-byte length
      for (size_t b = 0; b < nb; b++) len |= (size_t)c[v + 1 + b] << (8 * b);
      len++;
      TO[k][s] = v + 1 + nb + len, OO[k] = len;
    }
  for (int i = 0; i < 16384; i++) AUX[i] = 0;
}
// DecompressAllTags passes op_limit_min_slop = n - min(kSlopBytes - 1, n) for an array writer, max - kSlopBytes + 1 for the
// validator; DecompressBranchless stops kSlopBytes-ish before the end (the tail is left to the slow path: not timed here)
static void ra(int k, long n) {
  int s = slot(n);
  const uint8_t *c = (const uint8_t *)CS[k][s];
  SINK += DEC(c + TO[k][s], c + CL[k][s], OO[k], (char *)OUT, n - (snappy::kSlopBytes - 1)).second;
}
static void pm(long n) { prep(n); for (int i = 0; i < 12288; i++) OUT[i] = (unsigned char)SRC[0][i]; }
static void pc(long n) { prep(n); for (int i = 0; i < 12288; i++) OUT[i] = (unsigned char)SRC[1][i]; }
static void rm(long n) { ra(0, n); }
static void rc(long n) { ra(1, n); }
static void rv(long n) {
  int s = slot(n);
  const uint8_t *c = (const uint8_t *)CS[1][s];
  SINK += VAL(c + TO[1][s], c + CL[1][s], OO[1], 1, std::numeric_limits<ptrdiff_t>::max() - snappy::kSlopBytes + 1).second;
}
static void clr(void) { for (int i = 0; i < 256; i++) T1[i] = T2[i] = 0; }
static void rz(long n) { clr(); SINK += (uintptr_t)CF1((const char *)AUX, n, (char *)OUT, T1, 256); }
static void rz2(long n) { clr(); SINK += (uintptr_t)CF2((const char *)AUX, n, (char *)OUT, T1, 256, T2, 256); }
const kernel KERNELS[] = {
  K("uncompress_mixed", "_ZN6snappy20DecompressBranchlessIPcEESt4pairIPKhlES4_S4_lT_l", 0, 1, N1, 2 * N1, pm, rm),
  K("uncompress_copy64", "_ZN6snappy20DecompressBranchlessIPcEESt4pairIPKhlES4_S4_lT_l", 0, 1, N1, 2 * N1, pc, rc),
  K("validate_copy64", "_ZN6snappy20DecompressBranchlessImEESt4pairIPKhlES3_S3_lT_l", 0, 0, N1, 2 * N1, prep, rv),
  K("compress_zeros", "_ZN6snappy8internal16CompressFragmentEPKcmPcPti", 1, 0, N1, 2 * N1, prep, rz),
  K("compress_zeros_level2", "_ZN6snappy8internal26CompressFragmentDoubleHashEPKcmPcPtiS4_i", 1, 0, N1, 2 * N1, prep, rz2),
};
NK(KERNELS);
