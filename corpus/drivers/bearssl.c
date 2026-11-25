/* SPDX-License-Identifier: MIT */ // BearSSL (MIT): Poly1305 (ctmul: 26-bit limbs and 32x32 multiplies; ctmulq: 64x64->128 multiplies; ctmul32: 13-bit limbs,
// 32-bit products) and GHASH (ctmul, ctmul32, ctmul64: constant-time carry-less multiplication with integer multiplies; pclmul:
// PCLMULQDQ, 4 blocks per iteration) implementations, each called directly. The ChaCha20 callback of the Poly1305 entry
// points is a no-op here so that only the Poly1305 block loop runs. The three static poly1305_inner functions are renamed
// per file (-D in the build line) so that each symbol is unique.
#include "harness.h"
#include "bearssl.h"
static uint32_t nochacha(const void *key, const void *iv, uint32_t cc, void *data, size_t len) { (void)key, (void)iv, (void)data, (void)len; return cc; }
static const unsigned char key[32] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32};
static const unsigned char iv[12] = {7};
static unsigned char tag[16], y[16], h[16] = {0x66, 0xe9, 0x4b, 0xd4, 0xef, 0x8a, 0x2c, 0x3b, 0x88, 0x4c, 0xfa, 0x59, 0xca, 0x34, 0x2b, 0x2e};
static void prep(long n) { uint64_t x = 0x9E3779B97F4A7C15u; for (long i = 0; i < 24576; i++) x = x * 6364136223846793005u + 1442695040888963407u, IN[i] = x >> 56; }
static void rp(long n) { br_poly1305_ctmul_run(key, iv, IN, n, 0, 0, tag, nochacha, 1); SINK += tag[0]; }
static void rpq(long n) { br_poly1305_ctmulq_run(key, iv, IN, n, 0, 0, tag, nochacha, 1); SINK += tag[0]; }
static void rp32(long n) { br_poly1305_ctmul32_run(key, iv, IN, n, 0, 0, tag, nochacha, 1); SINK += tag[0]; }
static void rg(long n) { br_ghash_ctmul(y, h, IN, n); SINK += y[0]; }
static void rg32(long n) { br_ghash_ctmul32(y, h, IN, n); SINK += y[0]; }
static void rg64(long n) { br_ghash_ctmul64(y, h, IN, n); SINK += y[0]; }
static void rgp(long n) { br_ghash_pclmul(y, h, IN, n); SINK += y[0]; }
const kernel KERNELS[] = {
  K("poly1305_ctmul", "poly1305_ctmul_inner", 1, 0, 4096, 8192, prep, rp),
  K("poly1305_ctmulq", "poly1305_ctmulq_inner", 1, 0, 4096, 8192, prep, rpq),
  K("poly1305_ctmul32", "poly1305_ctmul32_inner", 1, 0, 4096, 8192, prep, rp32),
  K("ghash_ctmul", "br_ghash_ctmul", 1, 0, 4096, 8192, prep, rg),
  K("ghash_ctmul32", "br_ghash_ctmul32", 1, 0, 4096, 8192, prep, rg32),
  K("ghash_ctmul64", "br_ghash_ctmul64", 1, 0, 4096, 8192, prep, rg64),
  K("ghash_pclmul", "br_ghash_pclmul", 1, 0, 4096, 8192, prep, rgp),
};
NK(KERNELS);
