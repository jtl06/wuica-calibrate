/* SPDX-License-Identifier: MIT */ // Monocypher (CC0 or BSD-2-Clause): Poly1305, ChaCha20, BLAKE2b, SHA-512 (optional/monocypher-ed25519.c).
#include "harness.h"
#include "monocypher.h"
#include "monocypher-ed25519.h"
static uint8_t key[32] = {1, 2, 3}, nonce[24] = {4}, mac[64];
static void rp(long n) { crypto_poly1305(mac, IN, n, key); SINK += mac[0]; }
static void rc(long n) { SINK += crypto_chacha20_djb(OUT, IN, n, key, nonce, 0); }
static void rb(long n) { crypto_blake2b(mac, 64, IN, n); SINK += mac[0]; }
static void rs(long n) { crypto_sha512(mac, IN, n); SINK += mac[0]; }
const kernel KERNELS[] = {
  K("poly1305", "crypto_poly1305", 1, 0, 4096, 8192, 0, rp), K("chacha20", "crypto_chacha20_djb", 1, 1, 4096, 8192, 0, rc),
  K("blake2b", "crypto_blake2b", 1, 0, 4096, 8192, 0, rb), K("sha512", "crypto_sha512", 1, 0, 4096, 8192, 0, rs),
};
NK(KERNELS);
