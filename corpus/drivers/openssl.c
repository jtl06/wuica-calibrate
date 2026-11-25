/* SPDX-License-Identifier: MIT */ // OpenSSL (Apache-2.0), C implementation only (as built by "Configure no-asm"; hand-written configuration.h / opensslv.h and a
// minimal crypto.h in cfg/openssl): Poly1305 (poly1305_blocks, called through Poly1305_Update with whole blocks). The other
// C fallbacks are not used: the MD4/MD5/SHA-1/RIPEMD-160/SM3 block functions and RC4 include internal/cryptlib.h, which needs
// the headers Configure generates (crypto.h, evp.h, asn1.h, ...); ChaCha20 (chacha_enc.c: 10-iteration round loop inside the
// block loop), Keccak (keccak1600.c: round loop) and GHASH (gcm128.c gcm_ghash_4bit: 16-iteration nibble loop per block).
#include "harness.h"
#include <stdlib.h>
#include "crypto/poly1305.h"
// crypto/mem_clr.c's OPENSSL_cleanse (which pulls in the rest of libcrypto), for Poly1305_Final: a plain stand-in
void OPENSSL_cleanse(void *ptr, size_t len) { volatile unsigned char *p = ptr; for (size_t i = 0; i < len; i++) p[i] = 0; }

static POLY1305 *poly;
static const unsigned char key[32] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32};
static void prep(long n) {
  uint64_t x = 0x9E3779B97F4A7C15u;
  for (long i = 0; i < 24576; i++) x = x * 6364136223846793005u + 1442695040888963407u, IN[i] = x >> 56;
  if (!poly) poly = malloc(Poly1305_ctx_size());
  Poly1305_Init(poly, key);
}
static void rpoly(long n) { Poly1305_Update(poly, IN, n); SINK += ((unsigned char *)poly)[0]; }
const kernel KERNELS[] = {
  K("poly1305", "poly1305_blocks", 1, 0, 4096, 8192, prep, rpoly),
};
NK(KERNELS);
