/* SPDX-License-Identifier: MIT */ // libbsc (Apache-2.0): the LZP preprocessor (lzp/lzp.cpp, hashSize 10 = 4 KiB table, minLen 4: bsc_lzp_encode_small and the
// 15-byte literal fast path of bsc_lzp_decode_block) and bsc_reverse_block (filters/preprocessing.cpp), included here to reach
// the template; built without OpenMP. The encoder's table is cleared before each call (constant
// work); the decoder only writes it. Data: random bytes without the LZP flag byte 0xf2 (so encoding finds no match and the
// stream decodes as literals only), and zeros (one long match: the 8-byte match-length loop).
// Dropped: bsc_reorder_forward/reverse (malloc and a glibc memcpy of the whole block per call); bsc_adler32 (for n < NMAX =
// 5552 only the scalar 16-byte tail loop runs, the same DO16 loop as zlib's adler32 in the pilot; above it, a nest over NMAX
// blocks); the BWT / ST sorts and the QLFC coder (recursive or with data-dependent branches).
#include "harness.h"
#include "lzp/lzp.cpp"
#include "filters/preprocessing.cpp"
#define HS 10
static int TBL[1 << HS];
// called through volatile pointers so that both compilers keep each function out of line under its own name
// (bsc_lzp_encode_block picks bsc_lzp_encode_small<unsigned int> for hashSize <= 17 and minLen 4)
typedef unsigned char uc;
static int (*volatile ENC)(const uc *, const uc *, uc *, uc *, int *, int) = bsc_lzp_encode_small<unsigned int>;
static int (*volatile DEC)(const uc *, const uc *, uc *, int *, int, int) = bsc_lzp_decode_block;
static int (*volatile REV)(uc *, int, int) = bsc_reverse_block;
static int k_reverse(uc *t, int n) { return REV(t, n, 0); }
// the encoder's table is cleared before each call (as bsc_lzp_encode_block's bsc_zero_malloc does per block): with stale
// entries from the previous call on the same data, every position would find itself and the encoder would run the match loop
static int k_lzp_encode(const uc *in, int n, uc *out) {
  for (int i = 0; i < (1 << HS); i++) TBL[i] = 0;
  return ENC(in, in + n, out, out + n + 1024, TBL, (1 << HS) - 1);
}
static int k_lzp_decode(const uc *in, int n, uc *out) { return DEC(in, in + n, out, TBL, HS, 4); }
static void prep(long n) {
  (void)n;
  uint64_t x = 88172645463325252ull;
  for (int i = 0; i < 16384; i++) {
    x ^= x << 13; x ^= x >> 7; x ^= x << 17;
    unsigned char c = (unsigned char)x;
    IN[i] = c == LIBBSC_LZP_MATCH_FLAG ? 0 : c;
    AUX[i] = 0;
  }
}
static void rr(long n) { k_reverse(OUT, (int)n); SINK += OUT[7]; }
static void re(long n) { SINK += k_lzp_encode(IN, (int)n, OUT); }
static void rz(long n) { SINK += k_lzp_encode(AUX, (int)n, OUT); }
static void rd(long n) { SINK += k_lzp_decode(IN, (int)n, OUT); }
const kernel KERNELS[] = {
  K("reverse_block", "bsc_reverse_block", 1, 1, 4096, 8192, prep, rr),
  K("lzp_encode_literals", "_Z20bsc_lzp_encode_smallIjEiPKhS1_PhS2_Pii", 1, 1, 4096, 8192, prep, re),
  K("lzp_encode_zeros", "_Z20bsc_lzp_encode_smallIjEiPKhS1_PhS2_Pii", 1, 0, 4096, 8192, prep, rz),
  K("lzp_decode_literals", "_Z20bsc_lzp_decode_blockPKhS0_PhPiii", 1, 1, 4096, 8192, prep, rd),
};
NK(KERNELS);
