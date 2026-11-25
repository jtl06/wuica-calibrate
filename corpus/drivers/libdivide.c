/* SPDX-License-Identifier: MIT */ // libdivide (zlib or Boost license): division of an array by a runtime-invariant divisor, header-only; the loops are in the
// k_* functions of this file.
#include "harness.h"
#if defined(__AVX2__)
#define LIBDIVIDE_AVX2
#endif
#if defined(__SSE2__)
#define LIBDIVIDE_SSE2
#endif
#include "libdivide.h"
static struct libdivide_u32_t du32; static struct libdivide_s32_t ds32; static struct libdivide_u64_t du64;
static struct libdivide_s64_t ds64; static struct libdivide_u32_branchfree_t bu32; static struct libdivide_s32_branchfree_t bs32;
static struct libdivide_u64_branchfree_t bu64;
static void prep(long n) {
  (void)n;
  du32 = libdivide_u32_gen(7); ds32 = libdivide_s32_gen(-7); du64 = libdivide_u64_gen(1000003); ds64 = libdivide_s64_gen(-1000003);
  bu32 = libdivide_u32_branchfree_gen(7); bs32 = libdivide_s32_branchfree_gen(-7); bu64 = libdivide_u64_branchfree_gen(1000003);
}
#define LOOP(fn, T, call) NOINLINE void fn(const T *a, T *o, long n) { for (long i = 0; i < n; i++) o[i] = call; }
LOOP(k_u32, uint32_t, libdivide_u32_do(a[i], &du32))
LOOP(k_s32, int32_t, libdivide_s32_do(a[i], &ds32))
LOOP(k_u64, uint64_t, libdivide_u64_do(a[i], &du64))
LOOP(k_s64, int64_t, libdivide_s64_do(a[i], &ds64))
LOOP(k_u32_bf, uint32_t, libdivide_u32_branchfree_do(a[i], &bu32))
LOOP(k_s32_bf, int32_t, libdivide_s32_branchfree_do(a[i], &bs32))
LOOP(k_u64_bf, uint64_t, libdivide_u64_branchfree_do(a[i], &bu64))
static void ru32(long n) { k_u32((void *)IN, (void *)OUT, n); }
static void rs32(long n) { k_s32((void *)IN, (void *)OUT, n); }
static void ru64(long n) { k_u64((void *)IN, (void *)OUT, n); }
static void rs64(long n) { k_s64((void *)IN, (void *)OUT, n); }
static void ru32b(long n) { k_u32_bf((void *)IN, (void *)OUT, n); }
static void rs32b(long n) { k_s32_bf((void *)IN, (void *)OUT, n); }
static void ru64b(long n) { k_u64_bf((void *)IN, (void *)OUT, n); }
#if defined(__AVX2__)
NOINLINE void k_u32_v256(const __m256i *a, __m256i *o, long n) { for (long i = 0; i < n / 8; i++) o[i] = libdivide_u32_do_vec256(a[i], &du32); }
NOINLINE void k_u32_bf_v256(const __m256i *a, __m256i *o, long n) { for (long i = 0; i < n / 8; i++) o[i] = libdivide_u32_branchfree_do_vec256(a[i], &bu32); }
NOINLINE void k_s32_v256(const __m256i *a, __m256i *o, long n) { for (long i = 0; i < n / 8; i++) o[i] = libdivide_s32_do_vec256(a[i], &ds32); }
static void rv(long n) { k_u32_v256((void *)IN, (void *)OUT, n); }
static void rvb(long n) { k_u32_bf_v256((void *)IN, (void *)OUT, n); }
static void rvs(long n) { k_s32_v256((void *)IN, (void *)OUT, n); }
#endif
#if defined(__SSE2__)
NOINLINE void k_u32_v128(const __m128i *a, __m128i *o, long n) { for (long i = 0; i < n / 4; i++) o[i] = libdivide_u32_do_vec128(a[i], &du32); }
NOINLINE void k_s64_v128(const __m128i *a, __m128i *o, long n) { for (long i = 0; i < n / 2; i++) o[i] = libdivide_s64_do_vec128(a[i], &ds64); }
static void rv128(long n) { k_u32_v128((void *)IN, (void *)OUT, n); }
static void rv128s64(long n) { k_s64_v128((void *)IN, (void *)OUT, n); }
#endif
const kernel KERNELS[] = {
  K("u32", "k_u32", 4, 4, 1024, 2048, prep, ru32),
  K("s32", "k_s32", 4, 4, 1024, 2048, prep, rs32),
  K("u64", "k_u64", 8, 8, 512, 1024, prep, ru64),
  K("s64", "k_s64", 8, 8, 512, 1024, prep, rs64),
  K("u32_bf", "k_u32_bf", 4, 4, 1024, 2048, prep, ru32b),
  K("s32_bf", "k_s32_bf", 4, 4, 1024, 2048, prep, rs32b),
  K("u64_bf", "k_u64_bf", 8, 8, 512, 1024, prep, ru64b),
#if defined(__SSE2__)
  K("u32_v128", "k_u32_v128", 4, 4, 1024, 2048, prep, rv128),
  K("s64_v128", "k_s64_v128", 8, 8, 512, 1024, prep, rv128s64),
#endif
#if defined(__AVX2__)
  K("u32_v256", "k_u32_v256", 4, 4, 1024, 2048, prep, rv),
  K("u32_bf_v256", "k_u32_bf_v256", 4, 4, 1024, 2048, prep, rvb),
  K("s32_v256", "k_s32_v256", 4, 4, 1024, 2048, prep, rvs),
#endif
};
NK(KERNELS);
