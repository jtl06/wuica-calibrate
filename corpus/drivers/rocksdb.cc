/* SPDX-License-Identifier: MIT */ // RocksDB (Apache-2.0): the cache-local bloom filter of the block-based table format (util/bloom_impl.h, header-only;
// ROCKSDB_NAMESPACE::FastLocalBloomImpl), in NOINLINE driver loops over precomputed 64-bit key hashes (h1 = low half picks the
// 64-byte cache line, h2 = high half the probes), as FastLocalBloomBitsReader::MayMatch / FastLocalBloomBitsBuilder do.
//  bloom_probe_avx2  HashMayMatch per key: its __AVX2__ path tests up to 8 probes with one permute/blend/testc (no probe loop for
//                    num_probes <= 8; the driver is compiled with -mavx2 in every configuration). All keys were added (always true).
// (AddHash per key, used by prep to fill the filter, keeps an inner loop over num_probes: not a kernel.)
// Filter: 8 KiB at AUX; hashes at IN (8 bytes per key). Unit: 1 key.
#include "harness.h"
#include "util/bloom_impl.h"
using ROCKSDB_NAMESPACE::FastLocalBloomImpl;
static volatile int NPROBES = 6;
#define LEN 8192u
extern "C" {
static void k_bloom_add(char *data, const uint32_t *h, long n, int np) {
  for (long i = 0; i < n; i++) FastLocalBloomImpl::AddHash(h[2 * i], h[2 * i + 1], LEN, np, data);
}
NOINLINE __attribute__((flatten)) long k_bloom_probe(const char *data, const uint32_t *h, long n, int np, bool *out) {
  for (long i = 0; i < n; i++) out[i] = FastLocalBloomImpl::HashMayMatch(h[2 * i], h[2 * i + 1], LEN, np, data);
  return out[n - 1];
}
}
#define H ((const uint32_t *)(void *)IN)
static void prep(long n) {
  (void)n;
  uint64_t x = 0x9e3779b97f4a7c15ull;
  for (int i = 0; i < 2048; i++) x ^= x << 13, x ^= x >> 7, x ^= x << 17, ((uint64_t *)(void *)IN)[i] = x;
  k_bloom_add((char *)AUX, H, 2048, NPROBES);
}
static void rp(long n) { SINK += k_bloom_probe((const char *)AUX, H, n, NPROBES, (bool *)OUT); }
const kernel KERNELS[] = {
  K("bloom_probe_avx2", "k_bloom_probe", 8, 1, 512, 1024, prep, rp),
};
NK(KERNELS);
