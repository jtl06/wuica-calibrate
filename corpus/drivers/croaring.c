/* SPDX-License-Identifier: MIT */ // CRoaring (Apache-2.0 or MIT): loops whose trip count is a parameter (the bitset_container_* and/or/xor/andnot/count loops run
// over a fixed 8 KiB container, so their AVX2 Harley-Seal cores from bitset_util.h are called with a length instead): AVX2
// Harley-Seal popcount of one array, of AND of two, and OR/XOR/ANDNOT with store; the x64 inline-asm bitset_set_list(_withcard)
// loops (bts), the scalar clear/flip-list loops (array -> bitset conversion), and the AVX2 run-container cardinality loop.
// src/bitset_util.c and src/containers/run.c are included here (their x64 kernels are static) and left out of the build line.
#include "harness.h"
#include "../src/bitset_util.c"
#include "../src/containers/run.c"

#define AVX2 NOINLINE __attribute__((target("avx2,bmi,pclmul,lzcnt,popcnt"), flatten))
#define FL NOINLINE __attribute__((flatten))
#define V256 const __m256i *
AVX2 uint64_t k_hs_popcount(V256 a, uint64_t n) { return avx2_harley_seal_popcount256(a, n); }
AVX2 uint64_t k_hs_and_card(V256 a, V256 b, uint64_t n) { return avx2_harley_seal_popcount256_and(a, b, n); }
AVX2 uint64_t k_hs_or_store(V256 a, V256 b, __m256i *o, uint64_t n) { return avx2_harley_seal_popcount256andstore_or(a, b, o, n); }
AVX2 uint64_t k_hs_xor_store(V256 a, V256 b, __m256i *o, uint64_t n) { return avx2_harley_seal_popcount256andstore_xor(a, b, o, n); }
AVX2 uint64_t k_hs_andnot_store(V256 a, V256 b, __m256i *o, uint64_t n) { return avx2_harley_seal_popcount256andstore_andnot(a, b, o, n); }
FL uint64_t k_set_list_withcard(uint64_t *w, const uint16_t *l, uint64_t n) { return _asm_bitset_set_list_withcard(w, 0, l, n); }
FL void k_set_list(uint64_t *w, const uint16_t *l, uint64_t n) { _asm_bitset_set_list(w, l, n); }
FL uint64_t k_clear_list(uint64_t *w, const uint16_t *l, uint64_t n) { return _scalar_bitset_clear_list(w, 1 << 20, l, n); }
FL void k_flip_list(uint64_t *w, const uint16_t *l, uint64_t n) { bitset_flip_list(w, l, n); }
AVX2 int k_run_card(const run_container_t *r) { return _avx2_run_container_cardinality(r); }

// IN: bit arrays (or, at IN, 16-bit positions in 0..65535 and runs {value, length}); AUX: bitset words (8 KiB); OUT: stores
static void prep(long n) {
  (void)n;
  uint32_t x = 99;
  for (int i = 0; i < 16384; i++) x = x * 1103515245u + 12345u, ((uint16_t *)(void *)IN)[i] = (uint16_t)(x >> 16);
}
#define A ((V256)(void *)IN)
#define B ((V256)(void *)(IN + 8192))
#define W ((uint64_t *)(void *)AUX)
#define L ((const uint16_t *)(void *)IN)
static void hs(long n) { SINK += k_hs_popcount(A, n); }
static void hsa(long n) { SINK += k_hs_and_card(A, B, n); }
static void hso(long n) { SINK += k_hs_or_store(A, B, (__m256i *)(void *)OUT, n); }
static void hsx(long n) { SINK += k_hs_xor_store(A, B, (__m256i *)(void *)OUT, n); }
static void hsn(long n) { SINK += k_hs_andnot_store(A, B, (__m256i *)(void *)OUT, n); }
static void slc(long n) { SINK += k_set_list_withcard(W, L, n); }
static void sl(long n) { k_set_list(W, L, n); SINK += W[5]; }
static void cl(long n) { SINK += k_clear_list(W, L, n); }
static void fl(long n) { k_flip_list(W, L, n); SINK += W[5]; }
static void rc(long n) { run_container_t r = {(int32_t)n, (int32_t)n, (rle16_t *)(void *)IN}; SINK += k_run_card(&r); }
const kernel KERNELS[] = {
  K("hs_popcount_avx2", "k_hs_popcount", 32, 0, 128, 256, prep, hs),
  K("hs_and_card_avx2", "k_hs_and_card", 64, 0, 128, 256, prep, hsa),
  K("hs_or_store_avx2", "k_hs_or_store", 64, 32, 64, 128, prep, hso),
  K("hs_xor_store_avx2", "k_hs_xor_store", 64, 32, 64, 128, prep, hsx),
  K("hs_andnot_store_avx2", "k_hs_andnot_store", 64, 32, 64, 128, prep, hsn),
  K("set_list_withcard_asm", "k_set_list_withcard", 2, 0, 2048, 4096, prep, slc),
  K("set_list_asm", "k_set_list", 2, 0, 2048, 4096, prep, sl),
  K("clear_list", "k_clear_list", 2, 0, 2048, 4096, prep, cl),
  K("flip_list", "k_flip_list", 2, 0, 2048, 4096, prep, fl),
  K("run_cardinality_avx2", "k_run_card", 4, 0, 2048, 4096, prep, rc),
};
NK(KERNELS);
