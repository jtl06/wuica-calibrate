/* SPDX-License-Identifier: MIT */ // BLAKE3 (CC0-1.0 OR Apache-2.0): the hash_many implementations called directly (no dispatcher). One input per call for the
// one-lane per-block loops (hash_one_*: portable, SSE2, SSE4.1, AVX-512VL), DEGREE inputs for the multi-lane loops (hash4_sse2,
// hash4_sse41, hash8_avx2), with the number of blocks per input scaling with n, so that the block loop (all 7 rounds unrolled)
// is the loop that scales. One unit = one 64-byte block per lane.
#include "harness.h"
#include "blake3_impl.h"
static uint8_t out[16 * 32];
static void prep(long n) { uint64_t x = 0x9E3779B97F4A7C15u; for (long i = 0; i < 24576; i++) x = x * 6364136223846793005u + 1442695040888963407u, IN[i] = x >> 56; }
typedef void hm_fn(const uint8_t *const *, size_t, size_t, const uint32_t[8], uint64_t, bool, uint8_t, uint8_t, uint8_t, uint8_t *);
static inline void hm(hm_fn *f, int lanes, long n) {
  const uint8_t *in[16];
  for (int i = 0; i < lanes; i++) in[i] = IN + (size_t)i * n * 64;
  f(in, lanes, n, IV, 0, true, 0, CHUNK_START, CHUNK_END, out);
  SINK += out[0];
}
static void r_portable(long n) { hm(blake3_hash_many_portable, 1, n); }
static void r_sse2_1(long n) { hm(blake3_hash_many_sse2, 1, n); }
static void r_sse41_1(long n) { hm(blake3_hash_many_sse41, 1, n); }
static void r_sse2_4(long n) { hm(blake3_hash_many_sse2, 4, n); }
static void r_sse41_4(long n) { hm(blake3_hash_many_sse41, 4, n); }
static void r_avx2_8(long n) { hm(blake3_hash_many_avx2, 8, n); }
#ifdef __AVX512F__
static void r_avx512_1(long n) { hm(blake3_hash_many_avx512, 1, n); }
#endif
const kernel KERNELS[] = {
  K("blake3_portable", "blake3_hash_many_portable", 64, 0, 64, 128, prep, r_portable),
  K("blake3_sse2_1lane", "blake3_hash_many_sse2", 64, 0, 64, 128, prep, r_sse2_1),
  K("blake3_sse41_1lane", "blake3_hash_many_sse41", 64, 0, 64, 128, prep, r_sse41_1),
  K("blake3_sse2_4lanes", "blake3_hash_many_sse2", 64, 0, 32, 64, prep, r_sse2_4),
  K("blake3_sse41_4lanes", "blake3_hash_many_sse41", 64, 0, 32, 64, prep, r_sse41_4),
  K("blake3_avx2_8lanes", "blake3_hash_many_avx2", 64, 0, 20, 40, prep, r_avx2_8),
#ifdef __AVX512F__
  K("blake3_avx512_1lane", "blake3_hash_many_avx512", 64, 0, 64, 128, prep, r_avx512_1),
#endif
};
NK(KERNELS);
