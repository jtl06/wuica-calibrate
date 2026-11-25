/* SPDX-License-Identifier: Apache-2.0 OR MIT */
// Force-included (with one HACL_INL_* macro) into single HACL* files: the static inline helpers that make up one block of the
// block loops are declared always_inline here, since gcc -O2 keeps them out of line (calls inside the loop otherwise).
#include <stdbool.h>
#include <stdint.h>
#define HACL_AI __attribute__((always_inline))
#if defined(HACL_INL_CHACHA)
#include "internal/Hacl_Chacha20.h"
static inline void quarter_round(uint32_t *st, uint32_t a, uint32_t b, uint32_t c, uint32_t d) HACL_AI;
static inline void double_round(uint32_t *st) HACL_AI;
static inline void rounds(uint32_t *st) HACL_AI;
static inline void chacha20_core(uint32_t *k, uint32_t *ctx, uint32_t ctr) HACL_AI;
static inline void chacha20_encrypt_block(uint32_t *ctx, uint8_t *out, uint32_t incr, uint8_t *text) HACL_AI;
#elif defined(HACL_INL_CHACHA128)
#include "Hacl_Chacha20_Vec128.h"
#include "libintvector.h"
static inline void double_round_128(Lib_IntVector_Intrinsics_vec128 *st) HACL_AI;
static inline void chacha20_core_128(Lib_IntVector_Intrinsics_vec128 *k, Lib_IntVector_Intrinsics_vec128 *ctx, uint32_t ctr) HACL_AI;
#elif defined(HACL_INL_CHACHA256)
#include "Hacl_Chacha20_Vec256.h"
#include "libintvector.h"
static inline void double_round_256(Lib_IntVector_Intrinsics_vec256 *st) HACL_AI;
static inline void chacha20_core_256(Lib_IntVector_Intrinsics_vec256 *k, Lib_IntVector_Intrinsics_vec256 *ctx, uint32_t ctr) HACL_AI;
#elif defined(HACL_INL_SHA2)
static inline void sha256_update(uint8_t *b, uint32_t *hash) HACL_AI;
static inline void sha512_update(uint8_t *b, uint64_t *hash) HACL_AI;
#elif defined(HACL_INL_BLAKE2S128)
#include "internal/Hacl_Hash_Blake2s_Simd128.h"
static inline void update_block(Lib_IntVector_Intrinsics_vec128 *wv, Lib_IntVector_Intrinsics_vec128 *hash, bool flag, bool last_node,
                                uint64_t totlen, uint8_t *d) HACL_AI;
#elif defined(HACL_INL_BLAKE2B256)
#include "internal/Hacl_Hash_Blake2b_Simd256.h"
static inline void update_block(Lib_IntVector_Intrinsics_vec256 *wv, Lib_IntVector_Intrinsics_vec256 *hash, bool flag, bool last_node,
                                FStar_UInt128_uint128 totlen, uint8_t *d) HACL_AI;
#endif
