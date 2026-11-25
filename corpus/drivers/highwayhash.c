/* SPDX-License-Identifier: MIT */ // highwayhash (Apache-2.0): HighwayHash-64 of a buffer in the C++ SSE4.1 / AVX2 targets (highwayhash/hh_{sse41,avx2}.cc, each
// compiled with its own -m flags, called by their target-suffixed C entry points, no dispatcher), plus SipHash-2-4, SipHash-1-3,
// the scalar SipTreeHash and the AVX2 SipTreeHash. Not used: the portable C version (c/highwayhash.c) and the C++ Portable
// target, whose packet loops call a non-inlined Update() (gcc and clang for C, clang for C++).
#include "harness.h"
uint64_t HighwayHash64_SSE41(const uint64_t key[4], const char *bytes, uint64_t size);
uint64_t HighwayHash64_AVX2(const uint64_t key[4], const char *bytes, uint64_t size);
uint64_t SipHashC(const uint64_t *key, const char *bytes, uint64_t size);
uint64_t SipHash13C(const uint64_t *key, const char *bytes, uint64_t size);
uint64_t ScalarSipTreeHashC(const uint64_t *key, const char *bytes, uint64_t size);
uint64_t SipTreeHashC(const uint64_t *key, const char *bytes, uint64_t size);
static const uint64_t KEY[4] = {0x0706050403020100ull, 0x0F0E0D0C0B0A0908ull, 0x1716151413121110ull, 0x1F1E1D1C1B1A1918ull};
static void rs(long n) { SINK += HighwayHash64_SSE41(KEY, (const char *)IN, n); }
static void ra(long n) { SINK += HighwayHash64_AVX2(KEY, (const char *)IN, n); }
static void rsip(long n) { SINK += SipHashC(KEY, (const char *)IN, n); }
static void rsip13(long n) { SINK += SipHash13C(KEY, (const char *)IN, n); }
static void rsst(long n) { SINK += ScalarSipTreeHashC(KEY, (const char *)IN, n); }
static void rst(long n) { SINK += SipTreeHashC(KEY, (const char *)IN, n); }
const kernel KERNELS[] = {
  K("hh_sse41", "HighwayHash64_SSE41", 1, 0, 6144, 12288, 0, rs),
  K("hh_avx2", "HighwayHash64_AVX2", 1, 0, 6144, 12288, 0, ra),
  K("siphash", "SipHashC", 1, 0, 6144, 12288, 0, rsip),
  K("siphash13", "SipHash13C", 1, 0, 6144, 12288, 0, rsip13),
  K("scalar_sip_tree", "ScalarSipTreeHashC", 1, 0, 6144, 12288, 0, rsst),
  K("sip_tree_avx2", "SipTreeHashC", 1, 0, 6144, 12288, 0, rst),
};
NK(KERNELS);
