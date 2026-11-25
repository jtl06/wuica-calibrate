/* SPDX-License-Identifier: MIT */ // libbloom (BSD-2-Clause; murmur2/MurmurHash2.c: public domain / MIT): the hash behind bloom_add/bloom_check. MurmurHash2.c is
// included so that the hash inlines into the wrappers (in libbloom it is a call from bloom.c into another file):
//  mm2_long    murmurhash2 over a long key (the 4-byte block loop); same source text as smhasher's 32-bit MurmurHash2,
//              which the pilot set does not use as a kernel (it has MurmurHash64A only)
//  bloom_ab8   the two hashes bloom_check_add computes per key (a = h(key), b = h(key, seed a)) over n 8-byte keys, the
//              constant-length block loop and tail switch folded away
// Not kernels: bloom_check_add's probe loop (bloom->hashes iterations per key, a 64-bit modulo and a bit-test branch each).
#include "harness.h"
#include "MurmurHash2.c"
#define FL NOINLINE __attribute__((flatten))
FL unsigned k_mm2_long(const void *p, long n) { return murmurhash2(p, (int)n, 0x9747b28c); }
FL void k_bloom_ab8(const uint64_t *k, uint32_t *o, long n) {
  for (long i = 0; i < n; i++) {
    unsigned a = murmurhash2(k + i, 8, 0x9747b28c);
    o[2 * i] = a, o[2 * i + 1] = murmurhash2(k + i, 8, a);
  }
}
static void prep(long n) {
  (void)n;
  uint64_t *w = (uint64_t *)(void *)IN, s = 88172645463325252ull;
  for (int i = 0; i < 2048; i++) s ^= s << 13, s ^= s >> 7, s ^= s << 17, w[i] = s;
}
static void r0(long n) { SINK += k_mm2_long(IN, n); }
static void r1(long n) { k_bloom_ab8((const uint64_t *)(void *)IN, (uint32_t *)(void *)OUT, n); SINK += OUT[5]; }
const kernel KERNELS[] = {
  K("mm2_long", "k_mm2_long", 1, 0, 6144, 12288, prep, r0),
  K("bloom_ab8", "k_bloom_ab8", 8, 8, 1024, 2048, prep, r1),
};
NK(KERNELS);
