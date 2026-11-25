/* SPDX-License-Identifier: MIT */ // libsodium (ISC): Poly1305 (donna 64-bit and SSE2 implementations, called through their implementation structs, not the
// dispatcher), AEGIS-128L and AEGIS-256 (AES-NI implementations: the encryption loop, and the associated-data loop of
// AEGIS-128L; the software-AES ones call the AES round out of line), SipHash-2-4 (crypto_shorthash), and the BLAKE2b
// reference compression (blake2b-compress-ref.c, 12 rounds unrolled) inlined into a per-block loop here (libsodium's own
// update loop copies each block with memcpy). The static poly1305_blocks and encrypt_detached functions are renamed per file
// (-D in the build line) so that each symbol is unique.
#include "harness.h"
#include "crypto_onetimeauth/poly1305/onetimeauth_poly1305.h"
#include "crypto_aead/aegis128l/implementations.h"
#include "crypto_aead/aegis256/implementations.h"
#include "crypto_shorthash_siphash24.h"
#include "blake2.h"
int blake2b_compress_ref(blake2b_state *S, const uint8_t block[BLAKE2B_BLOCKBYTES]) __attribute__((always_inline));
#include "blake2b-compress-ref.c"
extern struct crypto_onetimeauth_poly1305_implementation crypto_onetimeauth_poly1305_donna_implementation,
    crypto_onetimeauth_poly1305_sse2_implementation;
extern struct aegis128l_implementation aegis128l_aesni_implementation;
extern struct aegis256_implementation aegis256_aesni_implementation;

// sodium_memzero (sodium/utils.c, which pulls in the rest of the runtime) for the finalization of Poly1305: a plain stand-in
void sodium_memzero(void *const pnt, const size_t len) { volatile unsigned char *p = pnt; for (size_t i = 0; i < len; i++) p[i] = 0; }
static const unsigned char key[32] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32};
static const unsigned char nonce[32] = {9, 8, 7};
static unsigned char mac[64];
static blake2b_state bs;
NOINLINE void k_blake2b_ref(blake2b_state *S, const uint8_t *p, size_t nblocks) {
  for (; nblocks; nblocks--, p += BLAKE2B_BLOCKBYTES) {
    S->t[0] += BLAKE2B_BLOCKBYTES;
    S->t[1] += S->t[0] < BLAKE2B_BLOCKBYTES;
    blake2b_compress_ref(S, p);
  }
}
static void prep(long n) { uint64_t x = 0x9E3779B97F4A7C15u; for (long i = 0; i < 24576; i++) x = x * 6364136223846793005u + 1442695040888963407u, IN[i] = x >> 56; }
static void rpd(long n) { crypto_onetimeauth_poly1305_donna_implementation.onetimeauth(mac, IN, n, key); SINK += mac[0]; }
static void rps(long n) { crypto_onetimeauth_poly1305_sse2_implementation.onetimeauth(mac, IN, n, key); SINK += mac[0]; }
static void ra128l(long n) { aegis128l_aesni_implementation.encrypt_detached(OUT, mac, 16, IN, n, 0, 0, nonce, key); SINK += mac[0]; }
static void ra128l_ad(long n) { aegis128l_aesni_implementation.encrypt_detached(OUT, mac, 16, 0, 0, IN, n, nonce, key); SINK += mac[0]; }
static void ra256(long n) { aegis256_aesni_implementation.encrypt_detached(OUT, mac, 16, IN, n, 0, 0, nonce, key); SINK += mac[0]; }
static void rsip(long n) { crypto_shorthash_siphash24(mac, IN, n, key); SINK += mac[0]; }
static void rb2(long n) { k_blake2b_ref(&bs, IN, n / 128); SINK += bs.h[0]; }
const kernel KERNELS[] = {
  K("poly1305_donna64", "poly1305_donna_blocks", 1, 0, 4096, 8192, prep, rpd),
  K("poly1305_sse2", "poly1305_sse2_blocks", 1, 0, 4096, 8192, prep, rps),
  K("aegis128l_aesni_enc", "aegis128l_aesni_encrypt_detached", 1, 1, 4096, 8192, prep, ra128l),
  K("aegis128l_aesni_ad", "aegis128l_aesni_encrypt_detached", 1, 0, 4096, 8192, prep, ra128l_ad),
  K("aegis256_aesni_enc", "aegis256_aesni_encrypt_detached", 1, 1, 4096, 8192, prep, ra256),
  K("siphash24", "crypto_shorthash_siphash24", 1, 0, 4096, 8192, prep, rsip),
  K("blake2b_ref", "k_blake2b_ref", 1, 0, 4096, 8192, prep, rb2),
};
NK(KERNELS);

