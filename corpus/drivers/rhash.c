/* SPDX-License-Identifier: MIT */ // RHash librhash (0BSD): the block loops of the update functions of MD4, MD5, SHA-1, RIPEMD-160, Tiger (x86-64 variant, three
// passes unrolled), HAS-160 (per-block function inlined into the loop by cfg/rhash/rhash_inline.h; the 64-byte-aligned input
// takes the no-copy path), EDON-R 256/512 (the per-block function loops over the blocks itself) and the SHA-NI SHA-1 and
// SHA-256 block functions (sha_ni.c, compiled with -msha; all three machines have SHA-NI). SHA-256/512, Whirlpool, GOST,
// Snefru, BLAKE2 and SHA-3 have a round loop inside the block function, so they are not used.
#include "harness.h"
#include "md4.h"
#include "md5.h"
#include "sha1.h"
#include "sha256.h"
#include "ripemd-160.h"
#include "tiger.h"
#include "has160.h"
#include "edonr.h"
void rhash_sha1_ni_update(sha1_ctx *ctx, const unsigned char *msg, size_t size);
void rhash_sha256_ni_update(sha256_ctx *ctx, const unsigned char *msg, size_t size);

static md4_ctx c_md4;
static md5_ctx c_md5;
static sha1_ctx c_sha1, c_sha1ni;
static sha256_ctx c_sha256ni;
static ripemd160_ctx c_rmd;
static tiger_ctx c_tiger;
static has160_ctx c_has160;
static edonr_ctx c_e256, c_e512;
static void prep(long n) {
  uint64_t x = 0x9E3779B97F4A7C15u;
  for (long i = 0; i < 24576; i++) x = x * 6364136223846793005u + 1442695040888963407u, IN[i] = x >> 56;
  rhash_md4_init(&c_md4), rhash_md5_init(&c_md5), rhash_sha1_init(&c_sha1), rhash_sha1_init(&c_sha1ni);
  rhash_sha256_init(&c_sha256ni), rhash_ripemd160_init(&c_rmd), rhash_tiger_init(&c_tiger), rhash_has160_init(&c_has160);
  rhash_edonr256_init(&c_e256), rhash_edonr512_init(&c_e512);
}
static void rmd4(long n) { rhash_md4_update(&c_md4, IN, n); SINK += c_md4.hash[0]; }
static void rmd5(long n) { rhash_md5_update(&c_md5, IN, n); SINK += c_md5.hash[0]; }
static void rsha1(long n) { rhash_sha1_update(&c_sha1, IN, n); SINK += c_sha1.hash[0]; }
static void rrmd(long n) { rhash_ripemd160_update(&c_rmd, IN, n); SINK += c_rmd.hash[0]; }
static void rtiger(long n) { rhash_tiger_update(&c_tiger, IN, n); SINK += c_tiger.hash[0]; }
static void rhas(long n) { rhash_has160_update(&c_has160, IN, n); SINK += c_has160.hash[0]; }
static void re256(long n) { rhash_edonr256_update(&c_e256, IN, n); SINK += c_e256.u.data256.hash[0]; }
static void re512(long n) { rhash_edonr512_update(&c_e512, IN, n); SINK += c_e512.u.data512.hash[0]; }
static void rsha1ni(long n) { rhash_sha1_ni_update(&c_sha1ni, IN, n); SINK += c_sha1ni.hash[0]; }
static void rsha256ni(long n) { rhash_sha256_ni_update(&c_sha256ni, IN, n); SINK += c_sha256ni.hash[0]; }
const kernel KERNELS[] = {
  K("md4", "rhash_md4_update", 1, 0, 4096, 8192, prep, rmd4),
  K("md5", "rhash_md5_update", 1, 0, 4096, 8192, prep, rmd5),
  K("sha1", "rhash_sha1_update", 1, 0, 4096, 8192, prep, rsha1),
  K("ripemd160", "rhash_ripemd160_update", 1, 0, 4096, 8192, prep, rrmd),
  K("tiger", "rhash_tiger_update", 1, 0, 4096, 8192, prep, rtiger),
  K("has160", "rhash_has160_update", 1, 0, 4096, 8192, prep, rhas),
  K("edonr256", "rhash_edonr256_process_block", 1, 0, 4096, 8192, prep, re256),
  K("edonr512", "rhash_edonr512_process_block", 1, 0, 4096, 8192, prep, re512),
  K("sha1_ni", "rhash_sha1_ni_process_block", 1, 0, 4096, 8192, prep, rsha1ni),
  K("sha256_ni", "rhash_sha256_ni_process_block", 1, 0, 4096, 8192, prep, rsha256ni),
};
NK(KERNELS);
