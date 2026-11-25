/* SPDX-License-Identifier: MIT */ // xoshiro/xoroshiro (CC0, Blackman & Vigna, prng.di.unimi.it reference files): each generator's .c file is included here with
// its identifiers (state s/p/x, next, jump, rotl, the f2x.c jump helpers, ...) renamed by prefix, so all ten can live in one
// file. Each kernel fills an array of n outputs with the generator's next() inlined into a k_* loop; the state is the file's
// static array, as in the reference code (so it may be kept in memory across iterations when the compiler cannot rule out
// aliasing with the output).
#include "harness.h"
#include <stdint.h>
#include <string.h>

#define RL_CAT2(a, b) a##_##b
#define RL_CAT(a, b) RL_CAT2(a, b)
#define s RL_CAT(PFX, s)
#define p RL_CAT(PFX, p)
#define x RL_CAT(PFX, x)
#define next RL_CAT(PFX, next)
#define jump RL_CAT(PFX, jump)
#define long_jump RL_CAT(PFX, long_jump)
#define rotl RL_CAT(PFX, rotl)
#define jump_apply RL_CAT(PFX, jump_apply)
#define jump_ce RL_CAT(PFX, jump_ce)
#define jump_n RL_CAT(PFX, jump_n)
#define charpoly RL_CAT(PFX, charpoly)
#define f2x_mulx RL_CAT(PFX, f2x_mulx)
#define f2x_mulmod RL_CAT(PFX, f2x_mulmod)
#define f2x_jumppoly_ce RL_CAT(PFX, f2x_jumppoly_ce)
#define f2x_jumppoly_n RL_CAT(PFX, f2x_jumppoly_n)

#define PFX x256pp
#include "xoshiro256plusplus.c"
#undef PFX
#undef POLY_DEG
#undef POLY_WORDS
#define PFX x256ss
#include "xoshiro256starstar.c"
#undef PFX
#undef POLY_DEG
#undef POLY_WORDS
#define PFX x256p
#include "xoshiro256plus.c"
#undef PFX
#undef POLY_DEG
#undef POLY_WORDS
#define PFX xo128p
#include "xoroshiro128plus.c"
#undef PFX
#undef POLY_DEG
#undef POLY_WORDS
#define PFX xo128pp
#include "xoroshiro128plusplus.c"
#undef PFX
#undef POLY_DEG
#undef POLY_WORDS
#define PFX x128pp
#include "xoshiro128plusplus.c"
#undef PFX
#undef POLY_DEG
#undef POLY_WORDS
#define PFX x128ss
#include "xoshiro128starstar.c"
#undef PFX
#undef POLY_DEG
#undef POLY_WORDS
#define PFX x512ss
#include "xoshiro512starstar.c"
#undef PFX
#undef POLY_DEG
#undef POLY_WORDS
#define PFX xo1024ss
#include "xoroshiro1024starstar.c"
#undef PFX
#undef POLY_DEG
#undef POLY_WORDS
#define PFX sm64
#include "splitmix64.c"
#undef PFX
#undef s
#undef p
#undef x
#undef next
#undef jump
#undef long_jump
#undef rotl

// flatten: gcc -O2 does not inline the larger next() functions (they are external, not declared inline) by itself
#define FL NOINLINE __attribute__((flatten))

FL void k_x256pp(uint64_t *o, long n) { for (long i = 0; i < n; i++) o[i] = x256pp_next(); }
FL void k_x256ss(uint64_t *o, long n) { for (long i = 0; i < n; i++) o[i] = x256ss_next(); }
// xoshiro256+ to a double in [0,1): the conversion recommended in the reference file's comment
FL void k_x256p_dbl(double *o, long n) { for (long i = 0; i < n; i++) o[i] = (x256p_next() >> 11) * 0x1.0p-53; }
FL void k_xo128p(uint64_t *o, long n) { for (long i = 0; i < n; i++) o[i] = xo128p_next(); }
FL void k_xo128pp(uint64_t *o, long n) { for (long i = 0; i < n; i++) o[i] = xo128pp_next(); }
FL void k_x128pp(uint32_t *o, long n) { for (long i = 0; i < n; i++) o[i] = x128pp_next(); }
FL void k_x128ss(uint32_t *o, long n) { for (long i = 0; i < n; i++) o[i] = x128ss_next(); }
FL void k_x512ss(uint64_t *o, long n) { for (long i = 0; i < n; i++) o[i] = x512ss_next(); }
FL void k_xo1024ss(uint64_t *o, long n) { for (long i = 0; i < n; i++) o[i] = xo1024ss_next(); }
FL void k_splitmix64(uint64_t *o, long n) { for (long i = 0; i < n; i++) o[i] = sm64_next(); }

static void prep(long n) {
  (void)n;
  sm64_x = 0x9e3779b97f4a7c15u;
  for (int i = 0; i < 4; i++) x256pp_s[i] = sm64_next(), x256ss_s[i] = sm64_next(), x256p_s[i] = sm64_next();
  for (int i = 0; i < 2; i++) xo128p_s[i] = sm64_next(), xo128pp_s[i] = sm64_next();
  for (int i = 0; i < 4; i++) x128pp_s[i] = (uint32_t)sm64_next() | 1, x128ss_s[i] = (uint32_t)sm64_next() | 1;
  for (int i = 0; i < 8; i++) x512ss_s[i] = sm64_next();
  for (int i = 0; i < 16; i++) xo1024ss_s[i] = sm64_next();
}
#define O64 ((uint64_t *)(void *)OUT)
#define O32 ((uint32_t *)(void *)OUT)
static void r1(long n) { k_x256pp(O64, n); SINK += O64[n - 1]; }
static void r2(long n) { k_x256ss(O64, n); SINK += O64[n - 1]; }
static void r3(long n) { k_x256p_dbl((double *)(void *)OUT, n); SINK += O64[n - 1]; }
static void r4(long n) { k_xo128p(O64, n); SINK += O64[n - 1]; }
static void r5(long n) { k_xo128pp(O64, n); SINK += O64[n - 1]; }
static void r6(long n) { k_x128pp(O32, n); SINK += O32[n - 1]; }
static void r7(long n) { k_x128ss(O32, n); SINK += O32[n - 1]; }
static void r8(long n) { k_x512ss(O64, n); SINK += O64[n - 1]; }
static void r9(long n) { k_xo1024ss(O64, n); SINK += O64[n - 1]; }
static void r10(long n) { k_splitmix64(O64, n); SINK += O64[n - 1]; }
const kernel KERNELS[] = {
  K("xoshiro256pp", "k_x256pp", 0, 8, 1024, 2048, prep, r1),
  K("xoshiro256ss", "k_x256ss", 0, 8, 1024, 2048, prep, r2),
  K("xoshiro256p_double", "k_x256p_dbl", 0, 8, 1024, 2048, prep, r3),
  K("xoroshiro128p", "k_xo128p", 0, 8, 1024, 2048, prep, r4),
  K("xoroshiro128pp", "k_xo128pp", 0, 8, 1024, 2048, prep, r5),
  K("xoshiro128pp", "k_x128pp", 0, 4, 2048, 4096, prep, r6),
  K("xoshiro128ss", "k_x128ss", 0, 4, 2048, 4096, prep, r7),
  K("xoshiro512ss", "k_x512ss", 0, 8, 1024, 2048, prep, r8),
  K("xoroshiro1024ss", "k_xo1024ss", 0, 8, 1024, 2048, prep, r9),
  K("splitmix64", "k_splitmix64", 0, 8, 1024, 2048, prep, r10),
};
NK(KERNELS);
