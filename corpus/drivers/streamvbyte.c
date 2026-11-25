/* SPDX-License-Identifier: MIT */ // streamvbyte (Apache-2.0): the library's sources are included here so that the SSE4.1 and scalar kernels (static functions)
// are called directly, without the runtime streamvbyte_sse41() check. Each kernel's loop is flattened into a NOINLINE wrapper.
// Data: 32-bit values of 1-4 bytes chosen by an LCG (no 32-value block is all 1-byte or all 4-byte), so the SIMD decoders
// take their generic path. unit_in/unit_out 0 = variable-length byte stream (about 2.75 bytes per value).
// (streamvbyte_validate_stream was dropped: gcc -O2 keeps its 4-iteration inner loop, a nested constant-trip loop.)
#include "harness.h"
#include "streamvbyte_decode.c"
#include "streamvbyte_encode.c"
#define svb_decode_data d1_svb_decode_data
#define svb_decode_sse41 d1_svb_decode_sse41
#define svb_write_sse41 d1_svb_write_sse41
#define svb_encode_data d1_svb_encode_data
#include "streamvbytedelta_decode.c"
#include "streamvbytedelta_encode.c"
#undef svb_decode_data
#undef svb_decode_sse41
#undef svb_write_sse41
#undef svb_encode_data
#include "streamvbyte_zigzag.c"

#define N2 2048
#define SSE NOINLINE __attribute__((target("sse4.1"), flatten))
#define FL NOINLINE __attribute__((flatten))
static uint32_t *V, *D;  // values and their prefix sums (in AUX)
static size_t elen, dlen;                          // encoded lengths of V and D (in IN at 0 and 16384)

SSE const uint8_t *k_dec_sse41(uint32_t *o, const uint8_t *k, const uint8_t *d, uint64_t c) { return svb_decode_sse41_simple(o, k, d, c); }
SSE const uint8_t *k_dec_sse41_branchy(uint32_t *o, const uint8_t *k, const uint8_t *d, uint64_t c) { return svb_decode_sse41_branchy(o, k, d, c); }
SSE const uint8_t *k_dec_d1_sse41(uint32_t *o, const uint8_t *k, const uint8_t *d, uint64_t c) { return svb_decode_sse41_d1_init(o, k, d, c, 7); }
SSE size_t k_enc_sse41(const uint32_t *in, uint32_t c, uint8_t *o) { return streamvbyte_encode_SSE41(in, c, o); }
SSE size_t k_enc_d1_sse41(const uint32_t *in, uint32_t c, uint8_t *o) { return streamvbyte_encode_SSE41_d1_init(in, c, o, 7); }
SSE size_t k_bytes_sse41(const uint32_t *in, uint32_t c) { return svb_data_bytes_SSE41(in, c); }
FL size_t k_bytes_scalar(const uint32_t *in, uint32_t c) { return svb_data_bytes_scalar(in, c); }
FL void k_zz_delta_enc(const int32_t *in, uint32_t *o, size_t c) { zigzag_delta_encode(in, o, c, 3); }
FL void k_zz_delta_dec(const uint32_t *in, int32_t *o, size_t c) { zigzag_delta_decode(in, o, c, 3); }

static void prep(long n) {
  (void)n;
  V = (uint32_t *)(void *)AUX, D = V + N2;
  uint32_t x = 12345, acc = 0;
  for (int i = 0; i < N2; i++) {
    x = x * 1103515245u + 12345u;
    uint32_t w = x >> 30, r = x * 2654435761u;  // width class 0..3 (1..4 bytes)
    V[i] = w == 3 ? (r | 0x1000000u) : (r & ((1u << (8 * (w + 1))) - 1)) | (w ? 1u << (8 * w) : 0);
    acc += V[i], D[i] = acc;  // D: prefix sums of V, so its deltas are V
  }
  elen = streamvbyte_encode_SSE41(V, N2, IN);
  dlen = streamvbyte_encode_SSE41_d1_init(D, N2, IN + 16384, 7);
}
// decoders read the stream encoded for N2 values: keys at IN, data at IN + N2/4 (first n values)
static void dec(long n) { SINK += (uintptr_t)k_dec_sse41((uint32_t *)(void *)OUT, IN, IN + N2 / 4, n); }
static void decb(long n) { SINK += (uintptr_t)k_dec_sse41_branchy((uint32_t *)(void *)OUT, IN, IN + N2 / 4, n); }
static void decd(long n) { SINK += (uintptr_t)k_dec_d1_sse41((uint32_t *)(void *)OUT, IN + 16384, IN + 16384 + N2 / 4, n); }
static void enc(long n) { SINK += k_enc_sse41(V, n, OUT); }
static void encd(long n) { SINK += k_enc_d1_sse41(D, n, OUT); }
static void bys(long n) { SINK += k_bytes_sse41(V, n); }
static void byc(long n) { SINK += k_bytes_scalar(V, n); }
static void zze(long n) { k_zz_delta_enc((const int32_t *)V, (uint32_t *)(void *)OUT, n); SINK += OUT[5]; }
static void zzd(long n) { k_zz_delta_dec(V, (int32_t *)(void *)OUT, n); SINK += OUT[5]; }
const kernel KERNELS[] = {
  K("dec_sse41", "k_dec_sse41", 0, 4, 1024, 2048, prep, dec),
  K("dec_sse41_branchy", "k_dec_sse41_branchy", 0, 4, 1024, 2048, prep, decb),
  K("dec_d1_sse41", "k_dec_d1_sse41", 0, 4, 1024, 2048, prep, decd),
  K("enc_sse41", "k_enc_sse41", 4, 0, 1024, 2048, prep, enc),
  K("enc_d1_sse41", "k_enc_d1_sse41", 4, 0, 1024, 2048, prep, encd),
  K("bytes_sse41", "k_bytes_sse41", 4, 0, 1024, 2048, prep, bys),
  K("bytes_scalar", "k_bytes_scalar", 4, 0, 1024, 2048, prep, byc),
  K("zigzag_delta_enc", "k_zz_delta_enc", 4, 4, 1024, 2048, prep, zze),
  K("zigzag_delta_dec", "k_zz_delta_dec", 4, 4, 1024, 2048, prep, zzd),
};
NK(KERNELS);
