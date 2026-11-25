/* SPDX-License-Identifier: MIT */ // PQClean (CC0 / public domain): the SHA-256 and SHA-512 block functions of common/sha2.c (SUPERCOP code, all rounds unrolled,
// loop over 64/128-byte blocks), the rejection samplers of ML-KEM-768 'clean' (rej_uniform, static in indcpa.c) and ML-DSA-65
// 'clean' (rej_uniform and rej_eta, static in poly.c) with inputs where every candidate is accepted (so that the accept branches
// are always taken and the trip count is set by len), both files included here (renamed where their names collide). Not used:
// the polynomial coefficient loops (poly_add, poly_tobytes, polyz_unpack, ...: fixed N = 256 per call, so the trip count does
// not grow with n; some are fully unrolled by gcc -O3 -march=x86-64-v3, others call reduce.c/rounding.c functions per
// coefficient), the NTTs (nested loops; the AVX2 ones are unrolled assembly without a loop) and Keccak (fips202.c: its
// permutation is a 12-iteration round loop inside the absorb loop).
#include "harness.h"
#include <stdint.h>
#include <stdlib.h>
#include "sha2.h"

// ML-KEM-768 clean: indcpa.c (for the static rej_uniform); its type names are renamed so ML-DSA's can follow
#define poly mlkem_poly
#define polyvec mlkem_polyvec
#define rej_uniform mlkem_rej_uniform
static inline unsigned int rej_uniform(int16_t *r, unsigned int len, const uint8_t *buf, unsigned int buflen) __attribute__((always_inline));
#include "crypto_kem/ml-kem-768/clean/indcpa.c"
#undef poly
#undef polyvec
#undef rej_uniform
#undef MONT
#undef QINV

// ML-DSA-65 clean: poly.c (for the static rej_uniform and rej_eta)
#define rej_uniform mldsa_rej_uniform
#define rej_eta mldsa_rej_eta
static inline unsigned int rej_uniform(int32_t *a, unsigned int len, const uint8_t *buf, unsigned int buflen) __attribute__((always_inline));
static inline unsigned int rej_eta(int32_t *a, unsigned int len, const uint8_t *buf, unsigned int buflen) __attribute__((always_inline));
#include "crypto_sign/ml-dsa-65/clean/poly.c"
#undef rej_uniform
#undef rej_eta
// params.h of ML-DSA defines N, Q, K, L, D: restore the harness's K
#undef K
#define K(name, sym, ui, uo, n1, n2, prep, run) {name, sym, ui, uo, n1, n2, prep, run}

static sha256ctx s256;
static sha512ctx s512;
static uint64_t rng = 0x9E3779B97F4A7C15u;
static uint32_t nx(void) { rng = rng * 6364136223846793005u + 1442695040888963407u; return rng >> 32; }
static void prep_bytes(long n) {
  for (long i = 0; i < 24576; i++) IN[i] = nx() >> 24;
  if (!s256.ctx) sha256_inc_init(&s256), sha512_inc_init(&s512);
}
NOINLINE unsigned k_mlkem_rej_uniform(int16_t *r, unsigned len, const uint8_t *buf, unsigned buflen) { return mlkem_rej_uniform(r, len, buf, buflen); }
NOINLINE unsigned k_mldsa_rej_uniform(int32_t *r, unsigned len, const uint8_t *buf, unsigned buflen) { return mldsa_rej_uniform(r, len, buf, buflen); }
NOINLINE unsigned k_mldsa_rej_eta(int32_t *r, unsigned len, const uint8_t *buf, unsigned buflen) { return mldsa_rej_eta(r, len, buf, buflen); }
// ML-KEM: 3 bytes hold two 12-bit candidates, both < q = 3329
static void prep_kq(long n) {
  for (long i = 0; i < n; i++) {
    unsigned v0 = nx() % 3329, v1 = nx() % 3329;
    IN[3 * i] = v0, IN[3 * i + 1] = (v0 >> 8) | (v1 << 4), IN[3 * i + 2] = v1 >> 4;
  }
}
// ML-DSA: 3 bytes hold one 23-bit candidate < q = 8380417
static void prep_dq(long n) {
  for (long i = 0; i < n; i++) { unsigned v = nx() % 8380417; IN[3 * i] = v, IN[3 * i + 1] = v >> 8, IN[3 * i + 2] = v >> 16; }
}
// ML-DSA-65 rej_eta (eta = 4): both nibbles < 9
static void prep_eta(long n) { for (long i = 0; i < n; i++) IN[i] = (nx() % 9) | (nx() % 9) << 4; }
static void rs256(long n) { sha256_inc_blocks(&s256, IN, n / 64); SINK += s256.ctx[0]; }
static void rs512(long n) { sha512_inc_blocks(&s512, IN, n / 128); SINK += s512.ctx[0]; }
static void rkrej(long n) { SINK += k_mlkem_rej_uniform((int16_t *)OUT, 2 * n, IN, 3 * n); }
static void rdrej(long n) { SINK += k_mldsa_rej_uniform((int32_t *)OUT, n, IN, 3 * n); }
static void rdeta(long n) { SINK += k_mldsa_rej_eta((int32_t *)OUT, 2 * n, IN, n); }
const kernel KERNELS[] = {
  K("sha256_blocks", "crypto_hashblocks_sha256", 1, 0, 4096, 8192, prep_bytes, rs256),
  K("sha512_blocks", "crypto_hashblocks_sha512", 1, 0, 4096, 8192, prep_bytes, rs512),
  K("mlkem768_rej_uniform", "k_mlkem_rej_uniform", 3, 4, 1024, 2048, prep_kq, rkrej),
  K("mldsa65_rej_uniform", "k_mldsa_rej_uniform", 3, 4, 1024, 2048, prep_dq, rdrej),
  K("mldsa65_rej_eta", "k_mldsa_rej_eta", 1, 8, 1024, 2048, prep_eta, rdeta),
};
NK(KERNELS);
