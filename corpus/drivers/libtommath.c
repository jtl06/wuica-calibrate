/* SPDX-License-Identifier: MIT */ // LibTomMath (Unlicense), 60-bit digits (MP_64BIT): digit loops over n-digit integers. s_mp_add / s_mp_sub (carry and borrow
// chains), mp_mul_d (multiply by one digit), s_mp_mul baseline (an 8-digit times n-digit schoolbook product: inner loop over the
// n digits; digs >= MP_WARRAY so the comba path is not taken), mp_mul_2 / mp_div_2 (one-bit shifts), mp_hash (FNV-1a over the
// digits), mp_cmp_mag (equal magnitudes: full scan), mp_get_double and mp_cnt_lsb (zero-digit scan). The library's heap calls go
// to a two-slot allocator in AUX (only s_mp_mul allocates: its temporary is zeroed by rl_mp_calloc), and MP_NO_ZERO_ON_FREE is
// set, so no glibc memset/calloc runs in the timed calls. Not used: s_mp_mul_comba and s_mp_montgomery_reduce_comba / mp_montgomery_reduce
// (inner trip count bounded by the shorter operand / the modulus size: quadratic), mp_div_d (__udivti3 call in the loop and a
// calloc of the quotient), s_mp_div_3 (data-dependent fix-up loop), mp_mul_2d / mp_div_2d (copy loop first), mp_lshd / mp_rshd
// (plain digit-copy loops, in place: not added), mp_and/or/xor (several selects per digit on sign and length).
#include "harness.h"
#include "tommath_private.h"
#include <stdlib.h>

// allocator hooks (-DMP_MALLOC=rl_mp_malloc ...): two 16 KiB slots in AUX, used alternately (s_mp_mul allocates its product,
// swaps it into the result and frees the old result); free is a no-op.
static int slot;
static void *take(size_t b) {
  if (b > 16384) abort();
  void *p = AUX + 32768 + 16384 * slot;
  slot ^= 1;
  return p;
}
void *rl_mp_malloc(size_t size) { return take(size); }
void *rl_mp_calloc(size_t nmemb, size_t size) {
  size_t b = nmemb * size;
  uint64_t *p = take(b);
  for (size_t i = 0; i < b / 8; i += 4) { // zeroing kept a plain store loop (the asm stops the memset idiom)
    p[i] = 0, p[i + 1] = 0, p[i + 2] = 0, p[i + 3] = 0;
    __asm__ volatile("" ::"r"(p + i) : "memory");
  }
  return p;
}
void *rl_mp_realloc(void *mem, size_t oldsize, size_t newsize) { abort(); }
void rl_mp_free(void *mem, size_t size) {}

#define N2 512
static mp_int A, B, A2, C, Z, K8;
static void prep(long n) {
  mp_digit *a = (mp_digit *)IN, *b = a + N2, *a2 = (mp_digit *)AUX, *z = a2 + N2, *k = (mp_digit *)OUT + 2 * N2;
  uint64_t x = 0x9E3779B97F4A7C15u;
  for (int i = 0; i < N2; i++) {
    x = x * 6364136223846793005u + 1442695040888963407u;
    a[i] = (x & MP_MASK) | ((mp_digit)1 << (MP_DIGIT_BIT - 1)) | 1; // a > b at every length (sub), digits nonzero
    x = x * 6364136223846793005u + 1442695040888963407u;
    b[i] = (x & MP_MASK & ~((mp_digit)1 << (MP_DIGIT_BIT - 1))) | 1;
    a2[i] = a[i];
    z[i] = 0;
  }
  for (int i = 0; i < 8; i++) x = x * 6364136223846793005u + 1442695040888963407u, k[i] = (x & MP_MASK) | 1;
  A = (mp_int){N2, N2, MP_ZPOS, a};
  B = (mp_int){N2, N2, MP_ZPOS, b};
  A2 = (mp_int){N2, N2, MP_ZPOS, a2};
  Z = (mp_int){N2, N2, MP_ZPOS, z};
  K8 = (mp_int){8, 8, MP_ZPOS, k};
  C = (mp_int){0, N2 + 2, MP_ZPOS, (mp_digit *)OUT};
}
static void radd(long n) { A.used = B.used = n, C.used = 0; SINK += s_mp_add(&A, &B, &C) + C.dp[n / 2]; }
static void rsub(long n) { A.used = B.used = n, C.used = 0; SINK += s_mp_sub(&A, &B, &C) + C.dp[n / 2]; }
static void rmuld(long n) { A.used = n, C.used = 0; SINK += mp_mul_d(&A, (mp_digit)0x0ABCDEF123456789u & MP_MASK, &C) + C.dp[n / 2]; }
static void rmul(long n) { B.used = n; SINK += s_mp_mul(&K8, &B, &C, (int)n + MP_WARRAY) + C.dp[n / 2] + C.used; }
static void rmul2(long n) { A.used = n, C.used = 0; SINK += mp_mul_2(&A, &C) + C.dp[n / 2]; }
static void rdiv2(long n) { A.used = n, C.used = 0; SINK += mp_div_2(&A, &C) + C.dp[n / 2]; }
static void rhash(long n) { mp_hval h; A.used = n; SINK += mp_hash(&A, &h) + h; }
static void rcmp(long n) { A.used = A2.used = n; SINK += mp_cmp_mag(&A, &A2); }
static void rdbl(long n) { A.used = n; double d = mp_get_double(&A); SINK += (uint64_t)(d != d) + (d > 1.0); }
static void rlsb(long n) { Z.used = n, Z.dp[n - 1] = 1; SINK += mp_cnt_lsb(&Z); Z.dp[n - 1] = 0; }
const kernel KERNELS[] = {
  K("s_mp_add", "s_mp_add", 8, 8, 256, 512, prep, radd),
  K("s_mp_sub", "s_mp_sub", 8, 8, 256, 512, prep, rsub),
  K("mp_mul_d", "mp_mul_d", 8, 8, 256, 512, prep, rmuld),
  K("s_mp_mul_8xn", "s_mp_mul", 8, 8, 256, 512, prep, rmul),
  K("mp_mul_2", "mp_mul_2", 8, 8, 256, 512, prep, rmul2),
  K("mp_div_2", "mp_div_2", 8, 8, 256, 512, prep, rdiv2),
  K("mp_hash", "mp_hash", 8, 0, 256, 512, prep, rhash),
  K("mp_cmp_mag", "mp_cmp_mag", 16, 0, 256, 512, prep, rcmp),
  K("mp_get_double", "mp_get_double", 8, 0, 256, 512, prep, rdbl),
  K("mp_cnt_lsb", "mp_cnt_lsb", 8, 0, 256, 512, prep, rlsb),
};
NK(KERNELS);
