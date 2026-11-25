/* SPDX-License-Identifier: MIT */ // simdjson (Apache-2.0 or MIT), single header: the haswell (AVX2) and westmere (SSE4.2) implementations, chosen by name from
// get_available_implementations() (no runtime dispatch): UTF-8 validation of ASCII and of 2-byte text, and JSON minification;
// the icelake (AVX-512) implementation too in AVX-512 builds. The hot loops are inside the implementations (sym left empty).
#include "harness.h"
#include <cstring>
#include "simdjson.h"
static const simdjson::implementation *H, *W, *I;
static void prep(long n) {
  (void)n;
  auto &a = simdjson::get_available_implementations();
  H = a["haswell"], W = a["westmere"], I = a["icelake"];
  for (int i = 0; i < 16384; i++) IN[i] = 'a' + i % 23;                                  // ASCII
  for (int i = 0; i < 16384; i += 2) AUX[i] = 0xC3, AUX[i + 1] = 0xA0 + (i / 2) % 16;  // two-byte UTF-8 (U+00E0..U+00EF)
  static const char rec[] = "{ \"id\": 1234, \"tags\": [ \"ab\", \"c d\" ],\n    \"v\": 3.5 },\n  ";  // 64 bytes with whitespace
  for (int i = 0; i < 16384; i++) OUT[32768 + i] = rec[i % 64];
}
#define IMP(X) const simdjson::implementation *imp = X; if (!imp) return
#define KS(name) static void name##_h(long n) { IMP(H); BODY(name) } static void name##_w(long n) { IMP(W); BODY(name) } \
  static void name##_i(long n) { IMP(I); BODY(name) }
#define BODY(name) BODY_##name
#define BODY_val_ascii SINK += imp->validate_utf8((const char *)IN, n);
#define BODY_val_2byte SINK += imp->validate_utf8((const char *)AUX, n);
#define BODY_minify { size_t dl = 0; SINK += (int)imp->minify(OUT + 32768, n, OUT, dl) + dl; }
KS(val_ascii) KS(val_2byte) KS(minify)
#define P(name, ui, uo, n1, n2) K(#name "_haswell", "", ui, uo, n1, n2, prep, name##_h), K(#name "_westmere", "", ui, uo, n1, n2, prep, name##_w)
#define PI(name, ui, uo, n1, n2) K(#name "_icelake", "", ui, uo, n1, n2, prep, name##_i)
const kernel KERNELS[] = {
  P(val_ascii, 1, 0, 4096, 8192), P(val_2byte, 1, 0, 4096, 8192), P(minify, 1, 0, 4096, 8192),
#ifdef __AVX512F__
  PI(val_ascii, 1, 0, 4096, 8192), PI(val_2byte, 1, 0, 4096, 8192), PI(minify, 1, 0, 4096, 8192),
#endif
};
NK(KERNELS);
