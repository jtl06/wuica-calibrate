/* SPDX-License-Identifier: MIT */ // htslib (MIT outside cram/): BAM sequence decoding (4-bit codes, two bases per byte, to IUPAC characters) and the bundled
// MD5 (used for CRAM reference checksums / M5 tags). simd.c and md5.c are included here (their kernels are static); NOINLINE
// flatten wrappers pin the decoder loops into one symbol in every build. Called directly, not through the htslib_nibble2base pointer:
// nibble2base_default (sam_internal.h, table of base pairs, 2 bases per iteration) and nibble2base_ssse3 (simd.c,
// target("ssse3"): pshufb lookup, 32 bases per iteration; its scalar tail is < 32 bases, fixed). seq_nt16_str is defined in
// hts.c, which does not compile standalone; the 16-character table is repeated here. n = packed bytes (2 bases each) for the
// decoders, bytes for MD5 (64-byte blocks: the block loop of body()).
#include "simd.c"
// md5.c's static body() holds the block loop; this earlier declaration keeps it out of line in every build (gcc and clang
// differ in whether they inline it into hts_md5_update otherwise), so the kernel's symbol is body.
static const void *body(hts_md5_context *ctx, const void *data, unsigned long size) __attribute__((noinline));
#include "md5.c"
#include "harness.h"

const char seq_nt16_str[] = "=ACMGRSVTWYHKDBN";

NOINLINE __attribute__((flatten)) void k_n2b_default(uint8_t *nib, char *seq, int len) { nibble2base_default(nib, seq, len); }
NOINLINE __attribute__((flatten, target("ssse3"))) void k_n2b_ssse3(uint8_t *nib, char *seq, int len) {
  nibble2base_ssse3(nib, seq, len);
}

static void prep(long n) {
  (void)n;
  uint64_t x = 0x9e3779b97f4a7c15ull;
  for (int i = 0; i < 16384; i++) x = x * 6364136223846793005ull + 1442695040888963407ull, IN[i] = (unsigned char)(x >> 56);
}
static void r_default(long n) { k_n2b_default(IN, (char *)OUT, (int)(2 * n)), SINK += OUT[2 * n - 1]; }
static void r_ssse3(long n) { k_n2b_ssse3(IN, (char *)OUT, (int)(2 * n)), SINK += OUT[2 * n - 1]; }
static hts_md5_context ctx;
static void r_md5(long n) {
  hts_md5_reset(&ctx);
  hts_md5_update(&ctx, IN, (unsigned long)n);
  SINK += ctx.a;
}

const kernel KERNELS[] = {
  K("nibble2base_default", "k_n2b_default", 1, 2, 3072, 6144, prep, r_default),
  K("nibble2base_ssse3", "k_n2b_ssse3", 1, 2, 3072, 6144, prep, r_ssse3),
  K("md5", "body", 1, 0, 4096, 8192, prep, r_md5),
};
NK(KERNELS);
