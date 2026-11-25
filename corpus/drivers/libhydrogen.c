/* SPDX-License-Identifier: MIT */ // libhydrogen (ISC): the constant-time byte loops of impl/core.h: hydro_bin2hex (branch-free hex encoding), hydro_equal (OR
// of XORs through a volatile pointer), hydro_compare (constant-time lexicographic compare from the end, volatile accumulators)
// and hydro_increment (carry chain over the bytes). Not used: the Gimli permutation (its round loop, 6 iterations of 4 rounds
// in the SSE2 version, sits inside every hash/secretbox block loop), hydro_hex2bin (several branches per character, one of
// them alternating with the nibble state) and hydro_memzero (calls glibc's explicit_bzero).
#include "harness.h"
#include "hydrogen.h"

static void prep(long n) {
  uint64_t x = 0x9E3779B97F4A7C15u;
  for (long i = 0; i < 24576; i++) x = x * 6364136223846793005u + 1442695040888963407u, IN[i] = x >> 56;
}
// equal/compare: the second operand equals the first (so that the whole buffer is compared either way; constant time)
static void prep_eq(long n) { prep(n); for (long i = 0; i < n; i++) IN[8192 + i] = IN[i]; }
static void rb2h(long n) { hydro_bin2hex((char *)OUT, 2 * n + 1, IN, n); SINK += OUT[2 * n - 1]; }
static void req(long n) { SINK += hydro_equal(IN, IN + 8192, n); }
static void rcmp(long n) { SINK += hydro_compare(IN, IN + 8192, n); }
static void rinc(long n) { hydro_increment(OUT, n); SINK += OUT[0]; }
const kernel KERNELS[] = {
  K("bin2hex", "hydro_bin2hex", 1, 2, 2048, 4096, prep, rb2h),
  K("equal", "hydro_equal", 2, 0, 4096, 8192, prep_eq, req),
  K("compare", "hydro_compare", 2, 0, 4096, 8192, prep_eq, rcmp),
  K("increment", "hydro_increment", 0, 1, 4096, 8192, prep, rinc),
};
NK(KERNELS);
