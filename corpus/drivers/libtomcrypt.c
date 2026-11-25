/* SPDX-License-Identifier: MIT */ // LibTomCrypt (Unlicense): MD5, RIPEMD-160 and BLAKE2b-512 (block loops of the *_process functions with the unrolled
// compression inlined by cfg/libtomcrypt/ltc_inline.h), Poly1305 (32-bit limbs), RC4 and SOSEMANUK stream ciphers, CRC-32
// (byte-wise table) and Adler-32 (8 bytes per iteration). Not used: SHA-256/512, SHA-1 and ChaCha (round or message-schedule
// loops inside the block function), Tiger (passes called out of line).
#include "harness.h"
#include "tomcrypt.h"
static hash_state hs;
static poly1305_state ps;
static rc4_state rs;
static sosemanuk_state ss;
static crc32_state cs;
static adler32_state as;
static unsigned char md[64];
static const unsigned char key[32] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32};
static void prep(long n) {
  uint64_t x = 0x9E3779B97F4A7C15u;
  for (long i = 0; i < 24576; i++) x = x * 6364136223846793005u + 1442695040888963407u, IN[i] = x >> 56;
  rc4_stream_setup(&rs, key, 16);
  sosemanuk_setup(&ss, key, 32);
  sosemanuk_setiv(&ss, key + 16, 16);
  crc32_init(&cs);
  adler32_init(&as);
}
static void rmd5(long n) { md5_init(&hs); md5_process(&hs, IN, n); md5_done(&hs, md); SINK += md[0]; }
static void rrmd(long n) { rmd160_init(&hs); rmd160_process(&hs, IN, n); rmd160_done(&hs, md); SINK += md[0]; }
static void rb2(long n) { blake2b_512_init(&hs); blake2b_process(&hs, IN, n); blake2b_done(&hs, md); SINK += md[0]; }
static void rpoly(long n) { unsigned long l = 16; poly1305_init(&ps, key, 32); poly1305_process(&ps, IN, n); poly1305_done(&ps, md, &l); SINK += md[0]; }
static void rrc4(long n) { rc4_stream_crypt(&rs, IN, n, OUT); SINK += OUT[0]; }
static void rsose(long n) { sosemanuk_crypt(&ss, IN, n, OUT); SINK += OUT[0]; }
static void rcrc(long n) { crc32_update(&cs, IN, n); SINK += cs.crc; }
static void radler(long n) { adler32_update(&as, IN, n); SINK += as.s[0]; }
const kernel KERNELS[] = {
  K("md5", "md5_process", 1, 0, 4096, 8192, prep, rmd5),
  K("rmd160", "rmd160_process", 1, 0, 4096, 8192, prep, rrmd),
  K("blake2b", "blake2b_process", 1, 0, 4096, 8192, prep, rb2),
  K("poly1305", "s_poly1305_block", 1, 0, 4096, 8192, prep, rpoly),
  K("rc4", "rc4_stream_crypt", 1, 1, 4096, 8192, prep, rrc4),
  K("sosemanuk", "sosemanuk_crypt", 1, 1, 5120, 10240, prep, rsose),
  K("crc32", "crc32_update", 1, 0, 4096, 8192, prep, rcrc),
  K("adler32", "adler32_update", 1, 0, 4096, 8192, prep, radler),
};
NK(KERNELS);

