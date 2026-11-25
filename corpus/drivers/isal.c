/* SPDX-License-Identifier: MIT */ // ISA-L (BSD-3-Clause): the portable C base functions only (no NASM), called directly instead of through the multibinary
// dispatchers. Byte-table CRCs: crc16_t10dif_base (direct 16-bit), crc32_ieee_base (direct 32-bit), crc32_gzip_refl_base
// (reflected 32-bit), crc64_ecma_refl_base (reflected 64-bit); adler32_base (A/B byte loop, modulo outside the loop);
// mem_zero_detect_base (8-byte words, exit on the first non-zero word: never taken on the zeroed input). GF(2^8) erasure
// coding from erasure_code/ec_base.c (included here): gf_vect_mul_base, gf_vect_mad_base, gf_vect_dot_prod_base with 4
// sources; RAID from raid/raid_base.c (included here): xor_gen_base and pq_gen_base (P+Q, 8 bytes per step) with 4 sources.
// The GF multiply is the log/antilog table form (gf_mul: zero test, then gff_base[log a + log b mod 255]); its inputs here have
// no zero bytes, so the zero test is never taken. The erasure-coding and RAID functions are called through `flatten` wrappers (the included
// functions would otherwise be inlined into the harness's run functions); in the dot-product and RAID ones the source-count loop
// (vlen / vects) gets the constant 4 and is unrolled inside the byte loop, except at gcc -O2 / -O2-v3 (gf_vect_dot_prod4
// and pq_gen4 keep it as an inner loop there). clang vectorizes xor_gen4 and pq_gen4 (after run-time overlap checks).
#include "harness.h"
#include "crc.h"
#include "crc64.h"
#include "ec_base.c"
#include "raid_base.c"
uint32_t adler32_base(uint32_t adler32, uint8_t *start, uint64_t length);
int mem_zero_detect_base(void *buf, size_t n);
#define FLAT __attribute__((noinline, used, flatten))
static unsigned char GT[32 * 4];
static unsigned char *SRC[4];
static void *ARR[6], *XARR[5];
static void prep_rand(long n) { uint64_t x = 0x9E3779B97F4A7C15u; for (long i = 0; i < 24576; i++) x = x * 6364136223846793005u + 1442695040888963407u, IN[i] = x >> 56; }
static void prep_nz(long n) { // no zero bytes (gf_mul's zero test stays not-taken)
  uint64_t x = 0x9E3779B97F4A7C15u;
  for (long i = 0; i < 24576; i++) x = x * 6364136223846793005u + 1442695040888963407u, IN[i] = 1 + (x >> 56) % 255, OUT[i] = 1 + (x >> 40) % 255;
  for (int j = 0; j < 4; j++) gf_vect_mul_init_base((unsigned char)(0x1d + 37 * j), GT + 32 * j), SRC[j] = IN + j * 4096;
}
static void prep_zero(long n) { for (long i = 0; i < n; i++) IN[i] = 0; }
static void prep_raid(long n) { prep_rand(n); for (int j = 0; j < 4; j++) ARR[j] = IN + j * 4096; ARR[4] = OUT, ARR[5] = AUX;
  for (int j = 0; j < 4; j++) XARR[j] = IN + j * 4096; XARR[4] = AUX; }
static void rc16(long n) { SINK += crc16_t10dif_base(1, IN, n); }
static void rc32n(long n) { SINK += crc32_ieee_base(1, IN, n); }
static void rc32r(long n) { SINK += crc32_gzip_refl_base(1, IN, n); }
static void rc64r(long n) { SINK += crc64_ecma_refl_base(1, IN, n); }
static void rad(long n) { SINK += adler32_base(1, IN, n); }
static void rmz(long n) { SINK += mem_zero_detect_base(IN, n); }
FLAT int k_gf_vect_mul(int len) { return gf_vect_mul_base(len, GT, IN, OUT); }
FLAT void k_gf_vect_mad(int len) { gf_vect_mad_base(len, 4, 2, GT, IN, OUT); }
static void rmul(long n) { SINK += k_gf_vect_mul((int)n); }
static void rmad(long n) { k_gf_vect_mad((int)n); SINK += OUT[0]; }
FLAT void k_dot_prod4(int len) { gf_vect_dot_prod_base(len, 4, GT, SRC, OUT); }
static void rdot(long n) { k_dot_prod4((int)n); SINK += OUT[0]; }
FLAT int k_xor_gen4(int len) { return xor_gen_base(5, len, XARR); }
FLAT int k_pq_gen4(int len) { return pq_gen_base(6, len, ARR); }
static void rxor(long n) { SINK += k_xor_gen4((int)n); SINK += AUX[0]; }
static void rpq(long n) { SINK += k_pq_gen4((int)n * 8); SINK += AUX[0]; }
const kernel KERNELS[] = {
  K("crc16_t10dif", "crc16_t10dif_base", 1, 0, 4096, 8192, prep_rand, rc16),
  K("crc32_ieee", "crc32_ieee_base", 1, 0, 4096, 8192, prep_rand, rc32n),
  K("crc32_gzip_refl", "crc32_gzip_refl_base", 1, 0, 4096, 8192, prep_rand, rc32r),
  K("crc64_ecma_refl", "crc64_ecma_refl_base", 1, 0, 4096, 8192, prep_rand, rc64r),
  K("adler32", "adler32_base", 1, 0, 4096, 8192, prep_rand, rad),
  K("mem_zero_detect", "mem_zero_detect_base", 1, 0, 6144, 12288, prep_zero, rmz),
  K("gf_vect_mul", "k_gf_vect_mul", 1, 1, 4096, 8192, prep_nz, rmul),
  K("gf_vect_mad", "k_gf_vect_mad", 1, 1, 4096, 8192, prep_nz, rmad),
  K("gf_vect_dot_prod4", "k_dot_prod4", 4, 1, 2048, 4096, prep_nz, rdot),
  K("xor_gen4", "k_xor_gen4", 4, 1, 2048, 4096, prep_raid, rxor),
  K("pq_gen4", "k_pq_gen4", 32, 16, 256, 512, prep_raid, rpq),
};
NK(KERNELS);
