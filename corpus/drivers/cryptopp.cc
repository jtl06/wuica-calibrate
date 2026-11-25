/* SPDX-License-Identifier: MIT */ // Crypto++ (BSL-1.0 compilation; files public domain): SHA-1 and SHA-256 with SHA-NI (sha_simd.cpp
// SHA*_HashMultipleBlocks_SHANI, loop over 64-byte blocks, rounds unrolled; compiled with -msse4.2 -msha, all three machines
// have SHA-NI), Poly1305 (poly1305.cpp Poly1305_HashBlocks, base 2^32 limbs, static: the file is included here and the
// function inlined into k_poly1305), CRC-32C with SSE4.2 (crc_simd.cpp, 32 bytes per iteration), CRC-32 (crc.cpp, table-driven, 4 bytes per
// iteration), Adler-32 (adler32.cpp, 8 bytes per iteration) and xorbuf (misc.cpp, SSE2, 2- and 3-operand forms). Each SIMD
// function is called directly, not through the HasSHA()/HasSSE42() dispatch of the classes.
#include "harness.h"
#include "config.h"
#include "misc.h"
#include "crc.h"
#include "adler32.h"
namespace {
inline void Poly1305_HashBlocks(CryptoPP::word32 h[5], CryptoPP::word32 r[4], const CryptoPP::byte *input, size_t length,
                                CryptoPP::word32 padbit) __attribute__((always_inline));
}
#include "poly1305.cpp"
namespace CryptoPP {
extern void SHA1_HashMultipleBlocks_SHANI(word32 *state, const word32 *data, size_t length, ByteOrder order);
extern void SHA256_HashMultipleBlocks_SHANI(word32 *state, const word32 *data, size_t length, ByteOrder order);
extern void CRC32C_Update_SSE42(const byte *s, size_t n, word32 &c);
}
using namespace CryptoPP;

static word32 s1[5] = {0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0};
static word32 s256[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
static word32 crcc;
static CRC32 *crc;
static Adler32 *adler;
static void prep(long n) {
  uint64_t x = 0x9E3779B97F4A7C15u;
  for (long i = 0; i < 24576; i++) x = x * 6364136223846793005u + 1442695040888963407u, IN[i] = x >> 56;
  if (!crc) crc = new CRC32, adler = new Adler32;
}
static word32 ph[5], pr[4] = {0x0f0f0f0f, 0x0c0f0f0f, 0x0c0f0f0c, 0x0c0f0f0c};
extern "C" NOINLINE void k_poly1305(word32 *h, word32 *r, const byte *in, size_t len) { Poly1305_HashBlocks(h, r, in, len, 1); }
static void rpoly(long n) { k_poly1305(ph, pr, IN, n); SINK += ph[0]; }
static void rsha1(long n) { SHA1_HashMultipleBlocks_SHANI(s1, (const word32 *)IN, n, BIG_ENDIAN_ORDER); SINK += s1[0]; }
static void rsha256(long n) { SHA256_HashMultipleBlocks_SHANI(s256, (const word32 *)IN, n, BIG_ENDIAN_ORDER); SINK += s256[0]; }
static void rcrc32c(long n) { CRC32C_Update_SSE42(IN, n, crcc); SINK += crcc; }
static void rcrc32(long n) { crc->Update(IN, n); SINK += crc->GetCrcByte(0); }
static void radler(long n) { adler->Update(IN, n); SINK += IN[0]; }
static void rxor2(long n) { xorbuf(OUT, IN, n); SINK += OUT[n - 1]; }
static void rxor3(long n) { xorbuf(OUT, IN, IN + 8192, n); SINK += OUT[n - 1]; }
const kernel KERNELS[] = {
  K("sha1_shani", "_ZN8CryptoPP29SHA1_HashMultipleBlocks_SHANIEPjPKjmNS_9ByteOrderE", 1, 0, 4096, 8192, prep, rsha1),
  K("sha256_shani", "_ZN8CryptoPP31SHA256_HashMultipleBlocks_SHANIEPjPKjmNS_9ByteOrderE", 1, 0, 4096, 8192, prep, rsha256),
  K("poly1305", "k_poly1305", 1, 0, 4096, 8192, prep, rpoly),
  K("crc32c_sse42", "_ZN8CryptoPP19CRC32C_Update_SSE42EPKhmRj", 1, 0, 4096, 8192, prep, rcrc32c),
  K("crc32", "_ZN8CryptoPP5CRC326UpdateEPKhm", 1, 0, 4096, 8192, prep, rcrc32),
  K("adler32", "_ZN8CryptoPP7Adler326UpdateEPKhm", 1, 0, 4096, 8192, prep, radler),
  K("xorbuf2", "_ZN8CryptoPP6xorbufEPhPKhm", 1, 1, 4096, 8192, prep, rxor2),
  K("xorbuf3", "_ZN8CryptoPP6xorbufEPhPKhS2_m", 2, 1, 4096, 8192, prep, rxor3),
};
NK(KERNELS);
