/* SPDX-License-Identifier: MIT */ // Boost.Hash2 (BSL-1.0): header-only hash algorithms, one update() of n bytes per call into a fresh object, each in a
// `flatten` wrapper so that the block loop and the (unrolled) block function sit in it. FNV-1a 32/64 (byte loop), xxHash32 /
// xxHash64 (16 / 32-byte stripes), SipHash-2-4 64-bit and its 32-bit
// (HalfSipHash) variant, MD5, SHA-1, SHA-256, SHA-512, RIPEMD-160, BLAKE2s-256, BLAKE2b-512. Boost.Config/Boost.Assert are
// replaced by minimal headers in cfg/boosthash2 (the build machine has no Boost installation). For clang, whose flatten is not
// recursive, the library's functions are made always_inline (#pragma clang attribute). Not used: XXH3-128 (its 64-byte stripe
// loop runs a fixed 16 times per 1 KiB block, nested in the block loop, in every build).
#include "harness.h"
#ifdef __clang__ // clang's flatten is not recursive: make the library's functions always_inline instead
#pragma clang attribute push(__attribute__((always_inline)), apply_to = function)
#endif
#include <boost/hash2/fnv1a.hpp>
#include <boost/hash2/xxhash.hpp>
#include <boost/hash2/siphash.hpp>
#include <boost/hash2/md5.hpp>
#include <boost/hash2/sha1.hpp>
#include <boost/hash2/sha2.hpp>
#include <boost/hash2/ripemd.hpp>
#include <boost/hash2/blake2.hpp>
#ifdef __clang__
#pragma clang attribute pop
#endif
using namespace boost::hash2;
template <class H> static inline uint64_t first8(H &h) { auto r = h.result(); uint64_t v = 0; std::memcpy(&v, &r, sizeof r < 8 ? sizeof r : 8); return v; }
#define W(fn, H, ...) extern "C" __attribute__((noinline, used, flatten)) uint64_t fn(const void *p, size_t n) { H h __VA_ARGS__; h.update(p, n); return first8(h); }
W(k_fnv1a_32, fnv1a_32) W(k_fnv1a_64, fnv1a_64) W(k_xxhash_32, xxhash_32, (7)) W(k_xxhash_64, xxhash_64, (7))
W(k_siphash_64, siphash_64, (7)) W(k_siphash_32, siphash_32, (7)) W(k_md5, md5_128) W(k_sha1, sha1_160) W(k_sha256, sha2_256)
W(k_sha512, sha2_512) W(k_ripemd160, ripemd_160) W(k_blake2s, blake2s_256) W(k_blake2b, blake2b_512)
static void prep(long n) { uint64_t x = 0x9E3779B97F4A7C15u; for (long i = 0; i < 24576; i++) x = x * 6364136223846793005u + 1442695040888963407u, IN[i] = x >> 56; }
#define R(r, fn) static void r(long n) { SINK += fn(IN, (size_t)n); }
R(r1, k_fnv1a_32) R(r2, k_fnv1a_64) R(r3, k_xxhash_32) R(r4, k_xxhash_64) R(r6, k_siphash_64) R(r7, k_siphash_32)
R(r8, k_md5) R(r9, k_sha1) R(r10, k_sha256) R(r11, k_sha512) R(r12, k_ripemd160) R(r13, k_blake2s) R(r14, k_blake2b)
const kernel KERNELS[] = {
  K("fnv1a_32", "k_fnv1a_32", 1, 0, 2048, 4096, prep, r1),
  K("fnv1a_64", "k_fnv1a_64", 1, 0, 2048, 4096, prep, r2),
  K("xxhash_32", "k_xxhash_32", 1, 0, 6144, 12288, prep, r3),
  K("xxhash_64", "k_xxhash_64", 1, 0, 6144, 12288, prep, r4),
  K("siphash_64", "k_siphash_64", 1, 0, 4096, 8192, prep, r6),
  K("siphash_32", "k_siphash_32", 1, 0, 4096, 8192, prep, r7),
  K("md5", "k_md5", 1, 0, 4096, 8192, prep, r8),
  K("sha1", "k_sha1", 1, 0, 4096, 8192, prep, r9),
  K("sha256", "k_sha256", 1, 0, 4096, 8192, prep, r10),
  K("sha512", "k_sha512", 1, 0, 4096, 8192, prep, r11),
  K("ripemd160", "k_ripemd160", 1, 0, 4096, 8192, prep, r12),
  K("blake2s", "k_blake2s", 1, 0, 4096, 8192, prep, r13),
  K("blake2b", "k_blake2b", 1, 0, 4096, 8192, prep, r14),
};
NK(KERNELS);
