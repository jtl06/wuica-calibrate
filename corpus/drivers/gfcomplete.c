/* SPDX-License-Identifier: MIT */ // gf-complete (BSD-3-Clause): Galois-field region multiplies (dst = / ^= val * src over a byte region) for w = 4, 8, 16, 32.
// Each kernel uses its own gf_t built with gf_init_hard() for one explicit method; the call goes through gf->multiply_region
// (set once at init, outside the loop). CPU detection is pinned (gf_cpu_identified = 1, all SSE flags on) so every machine
// gets the same implementation: w4 TABLE+SSE (pshufb), w8 SPLIT 8,4 SSE (pshufb), w8 LOG table (scalar), w8 BYTWO_b times 2
// (SSE2 shift/mask), w16 SPLIT 16,4 SSE and its ALTMAP variant, w32 SPLIT 32,4 SSE, w32 CARRY_FREE (pclmulqdq; the default
// polynomial selects the 4-reduction variant), and gf_multby_one (SSE2 region XOR). Selection checked against nm once.
#include "harness.h"
#include "gf_complete.h"
#include "gf_cpu.h"
extern int gf_cpu_identified;
void gf_multby_one(void *src, void *dest, int bytes, int xor); // gf_int.h
static gf_t G4, G8S, G8L, G8B, G16, G16A, G32, G32C;
static void prep(long n) {
  (void)n;
  static int done;
  for (int i = 0; i < 16384; i++) IN[i] = 1 + (i * 37 + (i >> 7) * 11) % 255, OUT[i] = (uint8_t)(i * 13);
  if (done) return;
  done = 1;
  gf_cpu_identified = 1;
  gf_cpu_supports_intel_pclmul = gf_cpu_supports_intel_sse4 = gf_cpu_supports_intel_ssse3 = 1;
  gf_cpu_supports_intel_sse3 = gf_cpu_supports_intel_sse2 = 1;
  gf_cpu_supports_arm_neon = 0;
  int ok = gf_init_hard(&G4, 4, GF_MULT_TABLE, GF_REGION_SSE, GF_DIVIDE_DEFAULT, 0, 0, 0, NULL, NULL);
  ok &= gf_init_hard(&G8S, 8, GF_MULT_SPLIT_TABLE, GF_REGION_SSE, GF_DIVIDE_DEFAULT, 0, 8, 4, NULL, NULL);
  ok &= gf_init_hard(&G8L, 8, GF_MULT_LOG_TABLE, GF_REGION_DEFAULT, GF_DIVIDE_DEFAULT, 0, 0, 0, NULL, NULL);
  ok &= gf_init_hard(&G8B, 8, GF_MULT_BYTWO_b, GF_REGION_SSE, GF_DIVIDE_DEFAULT, 0, 0, 0, NULL, NULL);
  ok &= gf_init_hard(&G16, 16, GF_MULT_SPLIT_TABLE, GF_REGION_SSE, GF_DIVIDE_DEFAULT, 0, 16, 4, NULL, NULL);
  ok &= gf_init_hard(&G16A, 16, GF_MULT_SPLIT_TABLE, GF_REGION_SSE | GF_REGION_ALTMAP, GF_DIVIDE_DEFAULT, 0, 16, 4, NULL, NULL);
  ok &= gf_init_hard(&G32, 32, GF_MULT_SPLIT_TABLE, GF_REGION_SSE, GF_DIVIDE_DEFAULT, 0, 32, 4, NULL, NULL);
  ok &= gf_init_hard(&G32C, 32, GF_MULT_CARRY_FREE, GF_REGION_DEFAULT, GF_DIVIDE_DEFAULT, 0, 0, 0, NULL, NULL);
  if (!ok) __builtin_trap();
}
static void r1(long n) { gf_multby_one(IN, OUT, n, 1); SINK += OUT[0]; }
static void r4(long n) { G4.multiply_region.w32(&G4, IN, OUT, 7, n, 1); SINK += OUT[0]; }
static void r8s(long n) { G8S.multiply_region.w32(&G8S, IN, OUT, 0x57, n, 0); SINK += OUT[0]; }
static void r8l(long n) { G8L.multiply_region.w32(&G8L, IN, OUT, 0x57, n, 1); SINK += OUT[0]; }
static void r8b(long n) { G8B.multiply_region.w32(&G8B, IN, OUT, 2, n, 0); SINK += OUT[0]; }
static void r16(long n) { G16.multiply_region.w32(&G16, IN, OUT, 0x1234, n, 1); SINK += OUT[0]; }
static void r16a(long n) { G16A.multiply_region.w32(&G16A, IN, OUT, 0x1234, n, 0); SINK += OUT[0]; }
static void r32(long n) { G32.multiply_region.w32(&G32, IN, OUT, 0x12345678, n, 1); SINK += OUT[0]; }
static void r32c(long n) { G32C.multiply_region.w32(&G32C, IN, OUT, 0x12345678, n, 0); SINK += OUT[0]; }
const kernel KERNELS[] = {
  K("multby_one_xor", "gf_multby_one", 1, 1, 4096, 8192, prep, r1),
  K("w4_table_sse", "gf_w4_single_table_sse_multiply_region", 1, 1, 4096, 8192, prep, r4),
  K("w8_split_sse", "gf_w8_split_multiply_region_sse", 1, 1, 4096, 8192, prep, r8s),
  K("w8_log_xor", "gf_w8_log_multiply_region", 1, 1, 4096, 8192, prep, r8l),
  K("w8_bytwo_b_x2", "gf_w8_bytwo_b_sse_multiply_region", 1, 1, 4096, 8192, prep, r8b),
  K("w16_split_sse", "gf_w16_split_4_16_lazy_sse_multiply_region", 1, 1, 4096, 8192, prep, r16),
  K("w16_split_sse_altmap", "gf_w16_split_4_16_lazy_sse_altmap_multiply_region", 1, 1, 4096, 8192, prep, r16a),
  K("w32_split_sse", "gf_w32_split_4_32_lazy_sse_multiply_region", 1, 1, 4096, 8192, prep, r32),
  K("w32_clm", "gf_w32_clm_multiply_region_from_single_4", 1, 1, 4096, 8192, prep, r32c),
};
NK(KERNELS);
