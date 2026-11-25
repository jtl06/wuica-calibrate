/* SPDX-License-Identifier: MIT */ // fastmod (Apache-2.0): Lemire's fastmod.h, remainder / quotient / divisibility by a runtime-invariant divisor via a
// precomputed 64-bit (128-bit for u64) inverse, header-only; the loops over an array are the k_* functions of this file.
#include "harness.h"
#include "fastmod.h"
static uint32_t du32; static uint64_t mu32; static int32_t ds32, pds32; static uint64_t ms32; static uint64_t du64;
static __uint128_t mu64;
static void prep(long n) {
  (void)n;
  du32 = 1000003; mu32 = computeM_u32(du32);
  ds32 = -10007; pds32 = 10007; ms32 = computeM_s32(ds32);
  du64 = 1000000007; mu64 = computeM_u64(du64);
}
NOINLINE void k_mod_u32(const uint32_t *a, uint32_t *o, long n) { for (long i = 0; i < n; i++) o[i] = fastmod_u32(a[i], mu32, du32); }
NOINLINE void k_div_u32(const uint32_t *a, uint32_t *o, long n) { for (long i = 0; i < n; i++) o[i] = fastdiv_u32(a[i], mu32); }
NOINLINE long k_divisible(const uint32_t *a, long n) {
  long c = 0;
  for (long i = 0; i < n; i++) c += is_divisible(a[i], mu32);
  return c;
}
NOINLINE void k_mod_s32(const int32_t *a, int32_t *o, long n) { for (long i = 0; i < n; i++) o[i] = fastmod_s32(a[i], ms32, pds32); }
NOINLINE void k_div_s32(const int32_t *a, int32_t *o, long n) { for (long i = 0; i < n; i++) o[i] = fastdiv_s32(a[i], ms32, ds32); }
NOINLINE void k_mod_u64(const uint64_t *a, uint64_t *o, long n) { for (long i = 0; i < n; i++) o[i] = fastmod_u64(a[i], mu64, du64); }
NOINLINE void k_div_u64(const uint64_t *a, uint64_t *o, long n) { for (long i = 0; i < n; i++) o[i] = fastdiv_u64(a[i], mu64); }
static void rmu(long n) { k_mod_u32((void *)IN, (void *)OUT, n); }
static void rdu(long n) { k_div_u32((void *)IN, (void *)OUT, n); }
static void rdv(long n) { SINK += k_divisible((void *)IN, n); }
static void rms(long n) { k_mod_s32((void *)IN, (void *)OUT, n); }
static void rds(long n) { k_div_s32((void *)IN, (void *)OUT, n); }
static void rmu64(long n) { k_mod_u64((void *)IN, (void *)OUT, n); }
static void rdu64(long n) { k_div_u64((void *)IN, (void *)OUT, n); }
const kernel KERNELS[] = {
  K("fastmod_u32", "k_mod_u32", 4, 4, 1024, 2048, prep, rmu), K("fastdiv_u32", "k_div_u32", 4, 4, 1024, 2048, prep, rdu),
  K("is_divisible", "k_divisible", 4, 0, 1024, 2048, prep, rdv), K("fastmod_s32", "k_mod_s32", 4, 4, 1024, 2048, prep, rms),
  K("fastdiv_s32", "k_div_s32", 4, 4, 1024, 2048, prep, rds), K("fastmod_u64", "k_mod_u64", 8, 8, 512, 1024, prep, rmu64),
  K("fastdiv_u64", "k_div_u64", 8, 8, 512, 1024, prep, rdu64),
};
NK(KERNELS);
