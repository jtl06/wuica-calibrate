/* SPDX-License-Identifier: MIT */ // xor_singleheader (Apache-2.0): xor and binary fuse filters, header-only. Filters over 1024 fixed keys are built once in prep
// (populate is not a kernel: malloc, retry loop, nested peeling); the kernels are the per-key loops a user runs over a batch:
//  *_contain       count of members among n query keys (half members, half not; the result is summed branch-free)
//  xor8_hashes     xor8_get_h0_h1_h2 per key (the populate hashing step), h0/h1/h2 stored
//  fuse8_hashes    binary_fuse_mix_split + binary_fuse8_hash_batch per key, h0/h1/h2 stored
//  *_pack_bytes    the serialized-size loop over a filter's fingerprints (no zero fingerprints in the input, so the
//                  "continue" is never taken); the filter struct points at IN with its length set to n
// Each wrapper reads its filter from a static (only keys and n are passed), so no constant-propagated clones appear.
#include "harness.h"
#include <stdlib.h>
#include "xorfilter.h"
#include "binaryfusefilter.h"

#define NKEYS 1024
static xor8_t X8;
static xor16_t X16;
static binary_fuse8_t F8;
static binary_fuse16_t F16;
static xor8_t PX8;
static binary_fuse16_t PF16;

#define FL NOINLINE __attribute__((flatten))
FL long k_xor8_contain(const uint64_t *k, long n) { long c = 0; for (long i = 0; i < n; i++) c += xor8_contain(k[i], &X8); return c; }
FL long k_xor16_contain(const uint64_t *k, long n) { long c = 0; for (long i = 0; i < n; i++) c += xor16_contain(k[i], &X16); return c; }
FL long k_fuse8_contain(const uint64_t *k, long n) {
  long c = 0;
  for (long i = 0; i < n; i++) c += binary_fuse8_contain(k[i], &F8);
  return c;
}
FL long k_fuse16_contain(const uint64_t *k, long n) {
  long c = 0;
  for (long i = 0; i < n; i++) c += binary_fuse16_contain(k[i], &F16);
  return c;
}
FL void k_xor8_hashes(const uint64_t *k, uint32_t *o, long n) {
  for (long i = 0; i < n; i++) {
    xor_hashes_t h = xor8_get_h0_h1_h2(k[i], &X8);
    o[3 * i] = h.h0, o[3 * i + 1] = h.h1, o[3 * i + 2] = h.h2;
  }
}
FL void k_fuse8_hashes(const uint64_t *k, uint32_t *o, long n) {
  for (long i = 0; i < n; i++) {
    binary_hashes_t h = binary_fuse8_hash_batch(binary_fuse_mix_split(k[i], F8.Seed), &F8);
    o[3 * i] = h.h0, o[3 * i + 1] = h.h1, o[3 * i + 2] = h.h2;
  }
}
FL size_t k_xor8_pack_bytes(long n) { PX8.blockLength = (uint64_t)n; return xor8_pack_bytes(&PX8); }
FL size_t k_fuse16_pack_bytes(long n) { PF16.ArrayLength = (uint32_t)n; return binary_fuse16_pack_bytes(&PF16); }

static uint64_t mix(uint64_t x) { return xor_murmur64(x + 0x9E3779B97F4A7C15ull); }
static void build(void) {
  static int done;
  if (done) return;
  done = 1;
  uint64_t keys[NKEYS];
  for (int i = 0; i < NKEYS; i++) keys[i] = mix(2 * (uint64_t)i);
  if (!xor8_allocate(NKEYS, &X8) || !xor8_populate(keys, NKEYS, &X8)) abort();
  if (!xor16_allocate(NKEYS, &X16) || !xor16_populate(keys, NKEYS, &X16)) abort();
  if (!binary_fuse8_allocate(NKEYS, &F8) || !binary_fuse8_populate(keys, NKEYS, &F8)) abort();
  if (!binary_fuse16_allocate(NKEYS, &F16) || !binary_fuse16_populate(keys, NKEYS, &F16)) abort();
}
// IN: query keys, alternately a member (key 2j) and a non-member (key 2j+1)
static void prep_keys(long n) {
  build();
  uint64_t *k = (uint64_t *)(void *)IN;
  for (long i = 0; i < n; i++) k[i] = (i & 1) ? mix(2 * (uint64_t)(i % NKEYS) + 1) : mix(2 * (uint64_t)(i % NKEYS));
}
// IN: nonzero fingerprint bytes
static void prep_fp(long n) {
  (void)n;
  for (int i = 0; i < 16384; i++) IN[i] = (unsigned char)(1 + (i * 37 + (i >> 5)) % 255);
  PX8.fingerprints = (uint8_t *)IN;
  PF16.Fingerprints = (uint16_t *)(void *)IN;
}
#define KEYS ((const uint64_t *)(void *)IN)
static void r_x8(long n) { SINK += k_xor8_contain(KEYS, n); }
static void r_x16(long n) { SINK += k_xor16_contain(KEYS, n); }
static void r_f8(long n) { SINK += k_fuse8_contain(KEYS, n); }
static void r_f16(long n) { SINK += k_fuse16_contain(KEYS, n); }
static void r_hx8(long n) { k_xor8_hashes(KEYS, (uint32_t *)(void *)OUT, n); SINK += OUT[5]; }
static void r_hf8(long n) { k_fuse8_hashes(KEYS, (uint32_t *)(void *)OUT, n); SINK += OUT[5]; }
static void r_px8(long n) { SINK += k_xor8_pack_bytes(n); }
static void r_pf16(long n) { SINK += k_fuse16_pack_bytes(n); }
const kernel KERNELS[] = {
  K("xor8_contain", "k_xor8_contain", 8, 0, 1024, 2048, prep_keys, r_x8),
  K("xor16_contain", "k_xor16_contain", 8, 0, 1024, 2048, prep_keys, r_x16),
  K("fuse8_contain", "k_fuse8_contain", 8, 0, 1024, 2048, prep_keys, r_f8),
  K("fuse16_contain", "k_fuse16_contain", 8, 0, 1024, 2048, prep_keys, r_f16),
  K("xor8_hashes", "k_xor8_hashes", 8, 12, 512, 1024, prep_keys, r_hx8),
  K("fuse8_hashes", "k_fuse8_hashes", 8, 12, 512, 1024, prep_keys, r_hf8),
  K("xor8_pack_bytes", "k_xor8_pack_bytes", 3, 0, 2048, 4096, prep_fp, r_px8),
  K("fuse16_pack_bytes", "k_fuse16_pack_bytes", 2, 0, 4096, 8192, prep_fp, r_pf16),
};
NK(KERNELS);
