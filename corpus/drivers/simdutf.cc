/* SPDX-License-Identifier: MIT */ // simdutf (Apache-2.0 or MIT): the haswell (AVX2) and westmere (SSE4.2) implementations, chosen by name (no runtime
// dispatch): UTF-8 validation (ASCII and 2-byte text), UTF-8 to UTF-16LE, Latin-1 to UTF-8, UTF-16LE to UTF-8, counting,
// base64 encoding and decoding.
#include "harness.h"
#include <cstring>
#include "simdutf.h"
static const simdutf::implementation *H, *W;
static size_t b64len;
static void prep(long n) {
  (void)n;
  auto &a = simdutf::get_available_implementations();
  H = a["haswell"], W = a["westmere"];
  for (int i = 0; i < 16384; i++) IN[i] = 'a' + i % 23;                       // ASCII
  for (int i = 0; i < 16384; i += 2) AUX[i] = 0xC3, AUX[i + 1] = 0xA0 + (i / 2) % 16;  // two-byte UTF-8 (U+00E0..U+00EF)
  b64len = simdutf::binary_to_base64((const char *)AUX, 6144, (char *)OUT + 32768);
}
#define IMP(X) const simdutf::implementation *imp = X; if (!imp) return
#define KS(name) static void name##_h(long n) { IMP(H); BODY(name) } static void name##_w(long n) { IMP(W); BODY(name) }
#define BODY(name) BODY_##name
#define BODY_val_ascii SINK += imp->validate_utf8((const char *)IN, n);
#define BODY_val_2byte SINK += imp->validate_utf8((const char *)AUX, n);
#define BODY_u8to16_ascii SINK += imp->convert_utf8_to_utf16le((const char *)IN, n, (char16_t *)OUT);
#define BODY_u8to16_2byte SINK += imp->convert_utf8_to_utf16le((const char *)AUX, n, (char16_t *)OUT);
#define BODY_latin1to8 SINK += imp->convert_latin1_to_utf8((const char *)AUX, n, (char *)OUT);
#define BODY_u16to8_ascii SINK += imp->convert_utf16le_to_utf8((const char16_t *)IN, n, (char *)OUT);
#define BODY_count8 SINK += imp->count_utf8((const char *)AUX, n);
#define BODY_b64enc SINK += imp->binary_to_base64((const char *)IN, n, (char *)OUT);
#define BODY_b64dec SINK += imp->base64_to_binary((const char *)OUT + 32768, n, (char *)AUX + 8192).count;
KS(val_ascii) KS(val_2byte) KS(u8to16_ascii) KS(u8to16_2byte) KS(latin1to8) KS(u16to8_ascii) KS(count8) KS(b64enc) KS(b64dec)
#define P(name, ui, uo, n1, n2) K(#name "_haswell", "", ui, uo, n1, n2, prep, name##_h), K(#name "_westmere", "", ui, uo, n1, n2, prep, name##_w)
const kernel KERNELS[] = {
  P(val_ascii, 1, 0, 4096, 8192), P(val_2byte, 1, 0, 4096, 8192), P(u8to16_ascii, 1, 2, 2048, 4096), P(u8to16_2byte, 1, 1, 4096, 8192),
  P(latin1to8, 1, 2, 2048, 4096), P(u16to8_ascii, 2, 1, 2048, 4096), P(count8, 1, 0, 4096, 8192), P(b64enc, 3, 4, 3072, 6144),
  P(b64dec, 1, 0, 4096, 8192),
};
NK(KERNELS);
