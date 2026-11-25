/* SPDX-License-Identifier: MIT */ // komihash (MIT): header-only; komihash() of a buffer (64-byte block loop), the streamed hash (komihash_stream_update, 128-byte
// block loop on a fresh context) and the komirand PRNG (n outputs), each inlined into a k_* function of this file.
#include "harness.h"
#include "komihash.h"
NOINLINE uint64_t k_komihash(const void *p, size_t n) { return komihash(p, n, 1); }
NOINLINE uint64_t k_stream(const void *p, size_t n) {
  komihash_stream_t c;
  komihash_stream_init(&c, 1);
  komihash_stream_update(&c, p, n);
  return c.Seed[0] ^ c.Seed[7];
}
NOINLINE void k_komirand(uint64_t *o, long n) {
  uint64_t s1 = 1, s2 = 2;
  for (long i = 0; i < n; i++) o[i] = komirand(&s1, &s2);
}
static void rh(long n) { SINK += k_komihash(IN, n); }
static void rs(long n) { SINK += k_stream(IN, n); }
static void rr(long n) { k_komirand((uint64_t *)OUT, n); SINK += ((uint64_t *)OUT)[n - 1]; }
const kernel KERNELS[] = {
  K("komihash", "k_komihash", 1, 0, 6144, 12288, 0, rh),
  K("komihash_stream", "k_stream", 1, 0, 6144, 12288, 0, rs),
  K("komirand", "k_komirand", 0, 8, 1024, 2048, 0, rr),
};
NK(KERNELS);
