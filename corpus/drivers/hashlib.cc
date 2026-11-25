/* SPDX-License-Identifier: MIT */ // stbrumme/hash-library (Zlib): MD5 (unrolled block function) and SHA-256 (unrolled rounds; the message schedule is eight
// 8-word loops, unrolled at -O3 and by clang) through add(), with processBlock inlined by cfg/hashlib/hashlib_inline.h; CRC-32
// add() (slicing-by-8, 8 bytes per iteration). Not used: SHA-1 (schedule and round loops survive), SHA-3, Keccak (round loops).
#include "harness.h"
#include "md5.h"
#include "sha256.h"
#include "crc32.h"
static unsigned char md[64];
static void prep(long n) { uint64_t x = 0x9E3779B97F4A7C15u; for (long i = 0; i < 24576; i++) x = x * 6364136223846793005u + 1442695040888963407u, IN[i] = x >> 56; }
static void rmd5(long n) { MD5 h; h.add(IN, n); h.getHash(md); SINK += md[0]; }
static void rsha256(long n) { SHA256 h; h.add(IN, n); h.getHash(md); SINK += md[0]; }
static CRC32 crc;
static void rcrc(long n) { crc.add(IN, n); crc.getHash(md); SINK += md[0]; }
const kernel KERNELS[] = {
  K("md5", "_ZN3MD53addEPKvm", 1, 0, 4096, 8192, prep, rmd5),
  K("sha256", "_ZN6SHA2563addEPKvm", 1, 0, 4096, 8192, prep, rsha256),
  K("crc32", "_ZN5CRC323addEPKvm", 1, 0, 4096, 8192, prep, rcrc),
};
NK(KERNELS);

