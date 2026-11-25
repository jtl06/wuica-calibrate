/* SPDX-License-Identifier: MIT */ // base64simd (BSD-2-Clause; Wojciech Mula's base64 SIMD research code, encode/ and decode/ fragments included here): encode
// and decode loops that differ from the pilot's aklomp base64 codecs (no runtime dispatch, every variant called directly).
// Encode (unit: 3 input bytes -> 4 characters): scalar 64-bit table lookup (encode64), SWAR (incremental-logic lookup without
// BMI2), SSE with the compare/blend lookup (lookup_naive), SSE fully unrolled with lookup_version2, AVX2 unrolled with the plain
// pshufb lookup. Decode (unit: 4 characters -> 3 bytes, valid input; lookups throw on invalid bytes, never taken here): scalar
// byte table (lookup1), scalar 4x32-bit tables (lookup2), SSE compare-count + pshufb lookup (lookup_incremental) + shift/or pack, SSE byte-blend lookup + madd pack,
// AVX2 pshufb lookup + shift/or pack. SSE (sse4.2) and AVX2 code is compiled with target pragmas so the baseline configurations
// run it too; each kernel is an extern "C" noinline+flatten wrapper that holds the whole loop. The encode and decode fragments
// both define base64::sse::lookup_* and are wrapped in namespaces enc / dec.
#include "harness.h"
#include <cstdint>
#include <cstddef>
#include <cstdlib>
#include <cassert>
#include <immintrin.h>
#include <x86intrin.h>
#include "config.h"
#define FLAT extern "C" __attribute__((noinline, used, flatten))
#define AI inline __attribute__((always_inline))
// functors (not lambdas: clang -O3 left a lambda call in the AVX2 decode loop) so that each lookup is a distinct instantiation
#define FN(name, T, f) struct name { AI T operator()(const T x) const { return f(x); } };

// ---- portable scalar / SWAR (no target change)
namespace enc {
#include "encode/encode.scalar.cpp"
#include "encode/lookup.swar.cpp"
#include "encode/encode.swar.cpp"
}
namespace dec {
#include "decode/decode.common.cpp"
#include "decode/decode.scalar.cpp"
}
FLAT void k_enc_scalar64(const uint8_t *in, size_t bytes, uint8_t *out) { enc::base64::scalar::encode64(in, bytes, out); }
FLAT void k_enc_swar(const uint8_t *in, size_t bytes, uint8_t *out) { enc::base64::swar::encode(in, bytes, out); }
FLAT void k_dec_scalar_lookup1(const uint8_t *in, size_t size, uint8_t *out) { dec::base64::scalar::decode_lookup1(in, size, out); }
FLAT void k_dec_scalar_lookup2(const uint8_t *in, size_t size, uint8_t *out) { dec::base64::scalar::decode_lookup2(in, size, out); }

// ---- SSE (SSSE3/SSE4.1 instructions)
#ifdef __clang__
#pragma clang attribute push(__attribute__((target("sse4.2"))), apply_to = function)
#else
#pragma GCC push_options
#pragma GCC target("sse4.2")
#endif
namespace enc {
#include "encode/lookup.sse.cpp"
#include "encode/encode.sse.cpp"
}
namespace dec { namespace base64 { namespace sse {  // clang's flatten did not inline some calls inside the try block
AI __m128i lookup_incremental(const __m128i);
AI __m128i lookup_byte_blend(const __m128i);
AI __m128i pack_naive(const __m128i);
AI __m128i pack_madd(const __m128i);
} }
#include "decode/decoders.sse.cpp"
}
#undef packed_byte
#undef packed_dword
FN(F1, __m128i, enc::base64::sse::lookup_naive)
FLAT void k_enc_sse_naive(const uint8_t *in, size_t bytes, uint8_t *out) {
  enc::base64::sse::encode(F1(), in, bytes, out);
}
FLAT void k_enc_sse_full_unrolled(const uint8_t *in, size_t bytes, uint8_t *out) { enc::base64::sse::encode_full_unrolled(in, bytes, out); }
FN(F2, __m128i, dec::base64::sse::lookup_incremental)
FN(F3, __m128i, dec::base64::sse::pack_naive)
FLAT void k_dec_sse_incremental_naive(const uint8_t *in, size_t size, uint8_t *out) {
  dec::base64::sse::decode(F2(), F3(), in, size, out);
}
FN(F4, __m128i, dec::base64::sse::lookup_byte_blend)
FN(F5, __m128i, dec::base64::sse::pack_madd)
FLAT void k_dec_sse_byte_blend_madd(const uint8_t *in, size_t size, uint8_t *out) {
  dec::base64::sse::decode(F4(), F5(), in, size, out);
}
#ifdef __clang__
#pragma clang attribute pop
#else
#pragma GCC pop_options
#endif

// ---- AVX2
#ifdef __clang__
#pragma clang attribute push(__attribute__((target("avx2"))), apply_to = function)
#else
#pragma GCC push_options
#pragma GCC target("avx2")
#endif
namespace enc {
#include "encode/lookup.avx2.cpp"
#include "encode/encode.avx2.cpp"
}
namespace dec { namespace base64 { namespace avx2 {
AI __m256i lookup_pshufb(const __m256i);
AI __m256i pack_naive(const __m256i);
} }
#include "decode/decoders.avx2.cpp"
}
#undef packed_byte
#undef packed_dword
FN(F6, __m256i, enc::base64::avx2::lookup_pshufb)
FLAT void k_enc_avx2_pshufb_unrolled(const uint8_t *in, size_t bytes, uint8_t *out) {
  enc::base64::avx2::encode_unrolled(F6(), in, bytes, out);
}
FN(F7, __m256i, dec::base64::avx2::lookup_pshufb)
FN(F8, __m256i, dec::base64::avx2::pack_naive)
FLAT void k_dec_avx2_pshufb_naive(const uint8_t *in, size_t size, uint8_t *out) {
  dec::base64::avx2::decode(F7(), F8(), in, size, out);
}
#ifdef __clang__
#pragma clang attribute pop
#else
#pragma GCC pop_options
#endif

// IN: random bytes (encode input); AUX: base64 characters (decode input); OUT: output
static void prep(long n) {
  (void)n;
  dec::base64::scalar::prepare_lookup();
  dec::base64::scalar::prepare_lookup32();
  uint64_t x = 0x9E3779B97F4A7C15u;
  static const char *A = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  for (int i = 0; i < 16384; i++) x = x * 6364136223846793005u + 1442695040888963407u, IN[i] = x >> 56, AUX[i] = A[(x >> 40) & 63];
}
#define ENC(fn) static void r_##fn(long n) { k_##fn(IN, 3 * n, OUT); SINK += OUT[n]; }
#define DEC(fn) static void r_##fn(long n) { k_##fn(AUX, 4 * n, OUT); SINK += OUT[n]; }
ENC(enc_scalar64) ENC(enc_swar) ENC(enc_sse_naive) ENC(enc_sse_full_unrolled) ENC(enc_avx2_pshufb_unrolled)
DEC(dec_scalar_lookup1) DEC(dec_scalar_lookup2) DEC(dec_sse_incremental_naive) DEC(dec_sse_byte_blend_madd) DEC(dec_avx2_pshufb_naive)
#define KE(fn) K(#fn, "k_" #fn, 3, 4, 1024, 2048, prep, r_##fn)
#define KD(fn) K(#fn, "k_" #fn, 4, 3, 1024, 2048, prep, r_##fn)
const kernel KERNELS[] = {
  KE(enc_scalar64), KE(enc_swar), KE(enc_sse_naive), KE(enc_sse_full_unrolled), KE(enc_avx2_pshufb_unrolled),
  KD(dec_scalar_lookup1), KD(dec_scalar_lookup2), KD(dec_sse_incremental_naive), KD(dec_sse_byte_blend_madd), KD(dec_avx2_pshufb_naive),
};
NK(KERNELS);
