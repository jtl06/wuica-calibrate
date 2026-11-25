/* SPDX-License-Identifier: MIT */ // stringencoders (MIT): modp_b64 encode/decode, modp_b16 (hex) encode/decode, modp_ascii toupper/tolower/toprint copies.
// The data tables are the library generators' output (cfg/stringencoders, see config.h there). One unit = one group: 3 bytes
// -> 4 chars (b64 encode), 4 chars -> 3 bytes (b64 decode), 4 bytes -> 8 hex chars, 4 hex chars -> 2 bytes, 4 chars (ASCII).
#include "harness.h"
#include "modp_b64.h"
#include "modp_b16.h"
#include "modp_ascii.h"
static void prep(long n) {
  (void)n;
  modp_b64_encode((char *)AUX, (const char *)IN, 6144);              // AUX: base64 text (8192 chars)
  modp_b16_encode((char *)AUX + 16384, (const char *)IN, 4096);      // AUX + 16384: hex text (8192 chars)
  for (int i = 0; i < 8192; i++) AUX[32768 + i] = " Hello, World! abcXYZ 0123\t~"[i % 28];  // mixed-case ASCII
}
static void b64e(long n) { SINK += modp_b64_encode((char *)OUT, (const char *)IN, 3 * n); }
static void b64d(long n) { SINK += modp_b64_decode((char *)OUT, (const char *)AUX, 4 * n); }
static void b16e(long n) { SINK += modp_b16_encode((char *)OUT, (const char *)IN, 4 * n); }
static void b16d(long n) { SINK += modp_b16_decode((char *)OUT, (const char *)AUX + 16384, 4 * n); }
static void up(long n) { modp_toupper_copy((char *)OUT, (const char *)AUX + 32768, 4 * n); SINK += OUT[9]; }
static void lo(long n) { modp_tolower_copy((char *)OUT, (const char *)AUX + 32768, 4 * n); SINK += OUT[9]; }
static void pr(long n) { modp_toprint_copy((char *)OUT, (const char *)AUX + 32768, 4 * n); SINK += OUT[9]; }
const kernel KERNELS[] = {
  K("b64_encode", "modp_b64_encode", 3, 4, 1024, 2048, prep, b64e),
  K("b64_decode", "modp_b64_decode", 4, 3, 1024, 2048, prep, b64d),
  K("b16_encode", "modp_b16_encode", 4, 8, 512, 1024, prep, b16e),
  K("b16_decode", "modp_b16_decode", 4, 2, 1024, 2048, prep, b16d),
  K("toupper_copy", "modp_toupper_copy", 4, 4, 1024, 2048, prep, up),
  K("tolower_copy", "modp_tolower_copy", 4, 4, 1024, 2048, prep, lo),
  K("toprint_copy", "modp_toprint_copy", 4, 4, 1024, 2048, prep, pr),
};
NK(KERNELS);
