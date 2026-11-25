/* SPDX-License-Identifier: CC0-1.0 */
// Force-included into PQClean common/sha2.c: keep the static block functions out of line (gcc otherwise inlines them into
// sha256_inc_blocks / sha512_inc_blocks), so that the kernel symbol is the same in every build, and inline the big-endian
// loads into them (gcc -O2 otherwise calls load_bigendian_64 16 times per SHA-512 block).
#include <stddef.h>
#include <stdint.h>
#ifdef __clang__
#define PQ_NOINLINE __attribute__((noinline))
#else
#define PQ_NOINLINE __attribute__((noinline, noclone))
#endif
static size_t crypto_hashblocks_sha256(uint8_t *statebytes, const uint8_t *in, size_t inlen) PQ_NOINLINE;
static size_t crypto_hashblocks_sha512(uint8_t *statebytes, const uint8_t *in, size_t inlen) PQ_NOINLINE;
static inline uint32_t load_bigendian_32(const uint8_t *x) __attribute__((always_inline));
static inline uint64_t load_bigendian_64(const uint8_t *x) __attribute__((always_inline));
