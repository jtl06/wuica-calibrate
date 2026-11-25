/* SPDX-License-Identifier: MIT */ // HACL* (Apache-2.0 or MIT; dist/gcc-compatible, verified C extracted by KaRaMeL, all rounds unrolled): ChaCha20 (scalar,
// 128-bit 4-way and 256-bit 8-way vector implementations), Poly1305 (scalar 26-bit limbs, 128-bit 2-way and 256-bit 4-way
// vector implementations), SHA-256 and SHA-512 (update_nblocks), BLAKE2s (128-bit vector) and BLAKE2b (256-bit vector)
// update_multi. Each implementation is called directly (no EverCrypt dispatch); the vector files are compiled with -mavx /
// -mavx2 (build line), so they run on every machine of the set.
#include "harness.h"
#include "Hacl_Chacha20.h"
#include "Hacl_Chacha20_Vec128.h"
#include "Hacl_Chacha20_Vec256.h"
#include "Hacl_MAC_Poly1305.h"
#include "Hacl_MAC_Poly1305_Simd128.h"
#include "Hacl_MAC_Poly1305_Simd256.h"
#include "internal/Hacl_Hash_SHA2.h"
#include "internal/Hacl_Hash_Blake2s_Simd128.h"
#include "internal/Hacl_Hash_Blake2b_Simd256.h"

static uint8_t key[32] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32};
static uint8_t nonce[12] = {9, 8, 7};
static uint8_t mac[64];
static uint32_t h256[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
static uint64_t h512[8] = {0x6a09e667f3bcc908u, 0xbb67ae8584caa73bu, 0x3c6ef372fe94f82bu, 0xa54ff53a5f1d36f1u};
static Lib_IntVector_Intrinsics_vec128 b2s_h[4], b2s_wv[4];
static Lib_IntVector_Intrinsics_vec256 b2b_h[4], b2b_wv[4];
static void prep(long n) {
  uint64_t x = 0x9E3779B97F4A7C15u;
  for (long i = 0; i < 24576; i++) x = x * 6364136223846793005u + 1442695040888963407u, IN[i] = x >> 56;
  Hacl_Hash_Blake2s_Simd128_init(b2s_h, 0, 32);
  Hacl_Hash_Blake2b_Simd256_init(b2b_h, 0, 64);
}
static void rc(long n) { Hacl_Chacha20_chacha20_encrypt(n, OUT, IN, key, nonce, 1); SINK += OUT[n - 1]; }
static void rc128(long n) { Hacl_Chacha20_Vec128_chacha20_encrypt_128(n, OUT, IN, key, nonce, 1); SINK += OUT[n - 1]; }
static void rc256(long n) { Hacl_Chacha20_Vec256_chacha20_encrypt_256(n, OUT, IN, key, nonce, 1); SINK += OUT[n - 1]; }
static void rp(long n) { Hacl_MAC_Poly1305_mac(mac, IN, n, key); SINK += mac[0]; }
static void rp128(long n) { Hacl_MAC_Poly1305_Simd128_mac(mac, IN, n, key); SINK += mac[0]; }
static void rp256(long n) { Hacl_MAC_Poly1305_Simd256_mac(mac, IN, n, key); SINK += mac[0]; }
static void rs256(long n) { Hacl_Hash_SHA2_sha256_update_nblocks(n, IN, h256); SINK += h256[0]; }
static void rs512(long n) { Hacl_Hash_SHA2_sha512_update_nblocks(n, IN, h512); SINK += h512[0]; }
static void rb2s(long n) { Hacl_Hash_Blake2s_Simd128_update_multi(n, b2s_wv, b2s_h, 0, IN, n / 64); SINK += ((uint32_t *)b2s_h)[0]; }
static void rb2b(long n) { Hacl_Hash_Blake2b_Simd256_update_multi(n, b2b_wv, b2b_h, 0, IN, n / 128); SINK += ((uint64_t *)b2b_h)[0]; }
const kernel KERNELS[] = {
  K("chacha20", "Hacl_Impl_Chacha20_chacha20_update", 1, 1, 4096, 8192, prep, rc),
  K("chacha20_vec128", "Hacl_Chacha20_Vec128_chacha20_encrypt_128", 1, 1, 4096, 8192, prep, rc128),
  K("chacha20_vec256", "Hacl_Chacha20_Vec256_chacha20_encrypt_256", 1, 1, 4096, 8192, prep, rc256),
  K("poly1305", "hacl_poly1305_update_32", 1, 0, 4096, 8192, prep, rp),
  K("poly1305_simd128", "hacl_poly1305_update_128", 1, 0, 4096, 8192, prep, rp128),
  K("poly1305_simd256", "hacl_poly1305_update_256", 1, 0, 4096, 8192, prep, rp256),
  K("sha256_nblocks", "Hacl_Hash_SHA2_sha256_update_nblocks", 1, 0, 4096, 8192, prep, rs256),
  K("sha512_nblocks", "Hacl_Hash_SHA2_sha512_update_nblocks", 1, 0, 4096, 8192, prep, rs512),
  K("blake2s_simd128", "Hacl_Hash_Blake2s_Simd128_update_multi", 1, 0, 4096, 8192, prep, rb2s),
  K("blake2b_simd256", "Hacl_Hash_Blake2b_Simd256_update_multi", 1, 0, 4096, 8192, prep, rb2b),
};
NK(KERNELS);
