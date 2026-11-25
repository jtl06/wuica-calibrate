/* SPDX-License-Identifier: MIT */ // UMASH (MIT): the 256-byte block loops of the long-input path (umash_long.inc), called directly instead of through the
// cpuid-dispatched umash_multiple_blocks function pointer: umash_multiple_blocks_generic (64-bit hash: 16 PCLMULQDQ products
// per block plus a double-pumped Horner update mod 2^64-8) and umash_fprint_multiple_blocks_generic (128-bit fingerprint:
// adds the second, twisted OH lane), and their AVX2+VPCLMULQDQ versions (target attributes, so they are in every build).
// umash.c is included here (before harness.h: umash_long.inc defines and undefines its own K macro) and built with -mpclmul.
// One call hashes n/256 whole blocks.
#include <umash.c> // angle brackets: "umash.c" would find this driver itself
#include "harness.h"
static struct umash_params P;
static void prep(long n) { umash_params_derive(&P, 42, NULL); }
static void rph(long n) { SINK += umash_multiple_blocks_generic(0, P.poly[0], P.oh, 7, IN, (size_t)n / 256); }
static void rfp(long n) { struct umash_fp z = {{0, 0}}; SINK += umash_fprint_multiple_blocks_generic(z, P.poly, P.oh, 7, IN, (size_t)n / 256).hash[1]; }
static void rphv(long n) { SINK += umash_multiple_blocks_vpclmulqdq(0, P.poly[0], P.oh, 7, IN, (size_t)n / 256); }
static void rfpv(long n) { struct umash_fp z = {{0, 0}}; SINK += umash_fprint_multiple_blocks_vpclmulqdq(z, P.poly, P.oh, 7, IN, (size_t)n / 256).hash[1]; }
const kernel KERNELS[] = {
  K("ph_blocks", "umash_multiple_blocks_generic", 1, 0, 6144, 12288, prep, rph),
  K("fprint_blocks", "umash_fprint_multiple_blocks_generic", 1, 0, 6144, 12288, prep, rfp),
  K("ph_blocks_vpclmul", "umash_multiple_blocks_vpclmulqdq", 1, 0, 6144, 12288, prep, rphv),
  K("fprint_blocks_vpclmul", "umash_fprint_multiple_blocks_vpclmulqdq", 1, 0, 6144, 12288, prep, rfpv),
};
NK(KERNELS);
