/* SPDX-License-Identifier: MIT */ // libpopcnt (BSD-2-Clause), header-only: the AVX2 Harley-Seal loop (popcnt_avx2), the plain AVX2 loop for medium arrays
// (popcnt_avx2_medium), and the scalar 8-byte loops of popcnt() with the POPCNT instruction (popcnt64, inline asm) and with the
// bitwise fallback (popcnt64_bitwise), called directly instead of through popcnt()'s CPUID dispatch; the AVX-512 VPOPCNTDQ loop
// (popcnt_avx512) only in AVX-512 builds. The scalar loops are popcnt()'s, restated here around the library's inline functions.
#include "harness.h"
#include "libpopcnt.h"
#define AVX2 NOINLINE __attribute__((target("avx2"), flatten))
#define FL NOINLINE __attribute__((flatten))
AVX2 uint64_t k_avx2_hs(const void *p, uint64_t n) { return popcnt_avx2((const __m256i *)p, n / 32); }
AVX2 uint64_t k_avx2_medium(const void *p, uint64_t n) { return popcnt_avx2_medium((const __m256i *)p, n / 32); }
FL uint64_t k_popcnt64(const void *p, uint64_t size) {
  const uint8_t *ptr = (const uint8_t *)p;
  uint64_t cnt = 0;
  for (uint64_t i = 0; i + 8 <= size; i += 8) {
    uint64_t bits;
    memcpy(&bits, ptr + i, sizeof(bits));
    cnt += popcnt64(bits);
  }
  return cnt;
}
FL uint64_t k_popcnt64_bitwise(const void *p, uint64_t size) {
  const uint8_t *ptr = (const uint8_t *)p;
  uint64_t cnt = 0;
  for (uint64_t i = 0; i + 8 <= size; i += 8) {
    uint64_t bits;
    memcpy(&bits, ptr + i, sizeof(bits));
    cnt += popcnt64_bitwise(bits);
  }
  return cnt;
}
static void hs(long n) { SINK += k_avx2_hs(IN, n); }
static void med(long n) { SINK += k_avx2_medium(IN, n); }
static void sc(long n) { SINK += k_popcnt64(IN, n); }
static void bw(long n) { SINK += k_popcnt64_bitwise(IN, n); }
#ifdef __AVX512F__
NOINLINE __attribute__((target("avx512f,avx512bw,avx512vpopcntdq"), flatten)) uint64_t k_avx512(const void *p, uint64_t n) {
  return popcnt_avx512((const uint8_t *)p, n);
}
static void a512(long n) { SINK += k_avx512(IN, n); }
#endif
const kernel KERNELS[] = {
  K("avx2_harley_seal", "k_avx2_hs", 1, 0, 4096, 8192, 0, hs),
  K("avx2_medium", "k_avx2_medium", 1, 0, 4096, 8192, 0, med),
  K("popcnt64", "k_popcnt64", 1, 0, 4096, 8192, 0, sc),
  K("popcnt64_bitwise", "k_popcnt64_bitwise", 1, 0, 4096, 8192, 0, bw),
#ifdef __AVX512F__
  K("avx512_vpopcntdq", "k_avx512", 1, 0, 4096, 8192, 0, a512),
#endif
};
NK(KERNELS);
