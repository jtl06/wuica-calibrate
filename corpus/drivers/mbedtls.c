/* SPDX-License-Identifier: MIT */ // Mbed TLS 3.6 LTS (Apache-2.0 OR GPL-2.0-or-later, used under Apache-2.0): Poly1305 (poly1305_process, 64-bit limb
// products), Base64 encoding (constant-time character mapping, inlined by cfg/mbedtls/mbedtls_inline.h; 3 bytes per
// iteration), bignum core loops (multiply-accumulate with the x86-64 inline-assembly MULADDC_X8 block, add and subtract with carry, constant-time conditional assign and swap, right shift
// by bits) and the constant-time memcmp. Not used: SHA-1/MD5/RIPEMD-160/SHA-2 (each block calls mbedtls_platform_zeroize,
// i.e. glibc explicit_bzero; SHA-2 also keeps 8-round loops), AES, ChaCha20, ARIA, Camellia (round loops).
#include "harness.h"
#include "mbedtls/poly1305.h"
#include "mbedtls/base64.h"
#include "bignum_core.h"
#include "mbedtls/constant_time.h"
#include "constant_time_internal.h"
static unsigned char md[64];
static const unsigned char key[32] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32};
static void prep(long n) { uint64_t x = 0x9E3779B97F4A7C15u; for (long i = 0; i < 24576; i++) x = x * 6364136223846793005u + 1442695040888963407u, IN[i] = x >> 56, AUX[i] = x >> 48, OUT[i] = x >> 40; }
#define L(p) ((mbedtls_mpi_uint *)(p))
static void rpoly(long n) { mbedtls_poly1305_mac(key, IN, n, md); SINK += md[0]; }
static void rb64(long n) { size_t o; mbedtls_base64_encode(OUT, 65536, &o, IN, 3 * n); SINK += o + OUT[0]; }
static void rmla(long n) { SINK += mbedtls_mpi_core_mla(L(OUT), n, L(IN), n, 0x9E3779B97F4A7C15u); }
static void radd(long n) { SINK += mbedtls_mpi_core_add(L(OUT), L(IN), L(AUX), n); }
static void rsub(long n) { SINK += mbedtls_mpi_core_sub(L(OUT), L(IN), L(AUX), n); }
static mbedtls_ct_condition_t cond;
static void rca(long n) { cond = mbedtls_ct_bool(SINK & 1); mbedtls_mpi_core_cond_assign(L(OUT), L(IN), n, cond); SINK += L(OUT)[0]; }
static void rcs(long n) { cond = mbedtls_ct_bool(SINK & 1); mbedtls_mpi_core_cond_swap(L(OUT), L(AUX), n, cond); SINK += L(OUT)[0]; }
static void rshr(long n) { mbedtls_mpi_core_shift_r(L(OUT), n, 13); L(OUT)[n - 1] |= 0x8000000000000000u; SINK += L(OUT)[0]; }
static void rcmp(long n) { SINK += mbedtls_ct_memcmp(IN, AUX, n); }
const kernel KERNELS[] = {
  K("poly1305", "poly1305_process", 1, 0, 4096, 8192, prep, rpoly),
  K("base64_encode", "mbedtls_base64_encode", 3, 4, 1024, 2048, prep, rb64),
  K("mpi_core_mla", "mbedtls_mpi_core_mla", 8, 8, 256, 512, prep, rmla),
  K("mpi_core_add", "mbedtls_mpi_core_add", 8, 8, 256, 512, prep, radd),
  K("mpi_core_sub", "mbedtls_mpi_core_sub", 8, 8, 256, 512, prep, rsub),
  K("mpi_core_cond_assign", "mbedtls_mpi_core_cond_assign", 8, 8, 512, 1024, prep, rca),
  K("mpi_core_cond_swap", "mbedtls_mpi_core_cond_swap", 8, 8, 512, 1024, prep, rcs),
  K("mpi_core_shift_r", "mbedtls_mpi_core_shift_r", 0, 8, 512, 1024, prep, rshr),
  K("ct_memcmp", "mbedtls_ct_memcmp", 1, 0, 4096, 8192, prep, rcmp),
};
NK(KERNELS);
