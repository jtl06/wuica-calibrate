/* SPDX-License-Identifier: MIT */ // SipHash reference implementation (CC0-1.0 OR MIT OR Apache-2.0 WITH LLVM-exception): SipHash-2-4 and HalfSipHash-2-4 (library
// objects), and SipHash-1-3 / HalfSipHash-1-3 (the same sources included here with cROUNDS=1, dROUNDS=3). The loop is the
// 8-byte (4-byte for HalfSipHash) message-word loop with the compression rounds unrolled
// (gcc -O2 keeps the 2-round loop of the -2-4 variants).
#include "harness.h"
#include "siphash.h"
#include "halfsiphash.h"
#define cROUNDS 1
#define dROUNDS 3
#define siphash siphash13
#define halfsiphash halfsiphash13
#include <siphash.c> // the library file (not this driver)
#undef ROTL
#undef U32TO8_LE
#undef U64TO8_LE
#undef U8TO64_LE
#undef U8TO32_LE
#undef SIPROUND
#undef TRACE
#include <halfsiphash.c>
#undef siphash
#undef halfsiphash
static const uint8_t key[16] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};
static uint8_t out[16];
static void prep(long n) { uint64_t x = 0x9E3779B97F4A7C15u; for (long i = 0; i < 24576; i++) x = x * 6364136223846793005u + 1442695040888963407u, IN[i] = x >> 56; }
static void r24(long n) { siphash(IN, n, key, out, 8); SINK += out[0]; }
static void r13(long n) { siphash13(IN, n, key, out, 8); SINK += out[0]; }
static void rh24(long n) { halfsiphash(IN, n, key, out, 4); SINK += out[0]; }
static void rh13(long n) { halfsiphash13(IN, n, key, out, 4); SINK += out[0]; }
const kernel KERNELS[] = {
  K("siphash24", "siphash", 1, 0, 4096, 8192, prep, r24),
  K("siphash13", "siphash13", 1, 0, 4096, 8192, prep, r13), K("halfsiphash24", "halfsiphash", 1, 0, 4096, 8192, prep, rh24),
  K("halfsiphash13", "halfsiphash13", 1, 0, 4096, 8192, prep, rh13),
};
NK(KERNELS);
