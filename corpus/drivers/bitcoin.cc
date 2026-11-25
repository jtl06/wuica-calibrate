/* SPDX-License-Identifier: MIT */ // Bitcoin Core src/crypto (MIT): SHA-256 (generic and SHA-NI transforms), SHA-512, SHA-1, RIPEMD-160, ChaCha20, Poly1305.
#include "harness.h"
#include <crypto/sha256.h>
#include <crypto/sha512.h>
#include <crypto/sha1.h>
#include <crypto/ripemd160.h>
#include <crypto/chacha20.h>
#include <crypto/poly1305.h>
#include <span>
namespace sha256_sse4 { void Transform(uint32_t *s, const unsigned char *chunk, size_t blocks); }
namespace sha256_x86_shani { void Transform(uint32_t *s, const unsigned char *chunk, size_t blocks); }
static unsigned char h[64];
static void r256(long n) { CSHA256().Write(IN, n).Finalize(h); SINK += h[0]; }
static void rni(long n) { uint32_t s[8] = {0x6a09e667ul, 0xbb67ae85ul, 0x3c6ef372ul, 0xa54ff53aul, 0x510e527ful, 0x9b05688cul, 0x1f83d9abul, 0x5be0cd19ul}; sha256_x86_shani::Transform(s, IN, n / 64); SINK += s[0]; }
static void rsse4(long n) { uint32_t s[8] = {0x6a09e667ul, 0xbb67ae85ul, 0x3c6ef372ul, 0xa54ff53aul, 0x510e527ful, 0x9b05688cul, 0x1f83d9abul, 0x5be0cd19ul}; sha256_sse4::Transform(s, IN, n / 64); SINK += s[0]; }
static void r512(long n) { CSHA512().Write(IN, n).Finalize(h); SINK += h[0]; }
static void r1(long n) { CSHA1().Write(IN, n).Finalize(h); SINK += h[0]; }
static void r160(long n) { CRIPEMD160().Write(IN, n).Finalize(h); SINK += h[0]; }
static void rcc(long n) {
  static const std::byte key[32] = {};
  ChaCha20Aligned c{std::span<const std::byte, 32>{key, 32}};
  c.Keystream(std::span<std::byte>{reinterpret_cast<std::byte *>(OUT), (size_t)n});
  SINK += OUT[0];
}
static void rpl(long n) {
  static const std::byte key[32] = {std::byte{1}};
  Poly1305 p{std::span<const std::byte, 32>{key, 32}};
  p.Update(std::span<const std::byte>{reinterpret_cast<const std::byte *>(IN), (size_t)n});
  std::byte out[16]; p.Finalize(out); SINK += (uint8_t)out[0];
}
const kernel KERNELS[] = {
  K("sha256", "Transform", 1, 0, 4096, 8192, 0, r256), K("sha256_shani", "sha256_x86_shani", 1, 0, 4096, 8192, 0, rni),
  K("sha256_sse4", "sha256_sse4", 1, 0, 4096, 8192, 0, rsse4),
  K("sha512", "Transform", 1, 0, 4096, 8192, 0, r512), K("sha1", "Transform", 1, 0, 4096, 8192, 0, r1),
  K("ripemd160", "Transform", 1, 0, 4096, 8192, 0, r160), K("chacha20", "Keystream", 0, 1, 4096, 8192, 0, rcc),
  K("poly1305", "poly1305_update", 1, 0, 4096, 8192, 0, rpl),
};
NK(KERNELS);
