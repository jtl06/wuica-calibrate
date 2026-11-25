/* SPDX-License-Identifier: 0BSD */
// Force-included (with one RH_* macro) into single RHash files: the static per-block functions are declared always_inline so
// that the update functions' block loops contain no call (gcc and clang otherwise keep some out of line, as they are called
// from update and final), and the ones that contain the block loop themselves are kept out of line (stable symbol).
#include <stddef.h>
#include <stdint.h>
#define RH_AI __attribute__((always_inline))
#ifdef __clang__
#define RH_NI __attribute__((noinline))
#else
#define RH_NI __attribute__((noinline, noclone))
#endif
#if defined(RH_MD4)
static inline void rhash_md4_process_block(unsigned state[4], const unsigned *x) RH_AI;
#elif defined(RH_MD5)
static inline void rhash_md5_process_block(unsigned state[4], const unsigned *x) RH_AI;
#elif defined(RH_SHA1)
static inline void rhash_sha1_process_block(unsigned *hash, const unsigned *block) RH_AI;
#elif defined(RH_RMD160)
static inline void rhash_ripemd160_process_block(unsigned *hash, const unsigned *X) RH_AI;
#elif defined(RH_TIGER)
static inline void rhash_tiger_process_block(uint64_t state[3], uint64_t *block) RH_AI;
#elif defined(RH_HAS160)
static inline void rhash_has160_process_block(unsigned *hash, const unsigned *block) RH_AI;
#elif defined(RH_EDONR)
static void rhash_edonr256_process_block(unsigned hash[16], const unsigned *block, size_t count) RH_NI;
static void rhash_edonr512_process_block(uint64_t hash[16], const uint64_t *block, size_t count) RH_NI;
#elif defined(RH_SHANI)
static void rhash_sha1_ni_process_block(unsigned *state, const uint8_t *block, size_t length) RH_NI;
static void rhash_sha256_ni_process_block(unsigned *state, const uint8_t *block, size_t length) RH_NI;
#endif
