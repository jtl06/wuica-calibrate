/* SPDX-License-Identifier: MIT */ // MaskedVByte (Apache-2.0): the scalar VByte encoders vbyte_encode and vbyte_encode_delta (src/varintencode.c) on values that
// all take one byte (values < 128; sorted values with gaps < 128 for the delta encoder, as for posting lists), so the
// per-value length test always takes the same path.
// Dropped: the SSE4.1 decoders masked_vbyte_decode / _delta / _fromcompressedsize and masked_vbyte_search_delta /
// select_delta: a 48-byte scan loop around an inner group loop with a data-dependent trip count (3 groups per 48 bytes for
// one-byte values), and gcc -O2 calls masked_vbyte_read_group(_delta) in the inner loop (measured: also non-linear below
// 112 values); read_ints (scalar varint decode: one taken branch per continuation byte).
#include "harness.h"
#include "varintencode.h"
#define N2 4096
static uint32_t *V, *S;  // values < 128 and their prefix sums (in AUX)
static void prep(long n) {
  (void)n;
  V = (uint32_t *)(void *)AUX, S = V + N2;
  uint32_t x = 12345, acc = 0;
  for (int i = 0; i < N2; i++) {
    x = x * 1103515245u + 12345u;
    V[i] = (x >> 16) & 127, acc += V[i], S[i] = acc;
  }
}
static void re(long n) { SINK += vbyte_encode(V, n, OUT); }
static void rd(long n) { SINK += vbyte_encode_delta(S, n, OUT, 0); }
const kernel KERNELS[] = {
  K("encode_1byte", "vbyte_encode", 4, 1, 1024, 2048, prep, re),
  K("encode_delta_1byte", "vbyte_encode_delta", 4, 1, 1024, 2048, prep, rd),
};
NK(KERNELS);
