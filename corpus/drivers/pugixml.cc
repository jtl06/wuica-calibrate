/* SPDX-License-Identifier: MIT */ // pugixml (MIT): src/pugixml.cpp included here (its loops are in the internal pugi::impl namespace), each kernel an extern "C"
// noinline+flatten wrapper. Parser: strconv_pcdata (the 4x unrolled character-class scan of text content, no escapes / EOL
// conversion). Encoding conversion: utf8_decoder -> utf16_writer on ASCII (the aligned 4-byte block loop, as in load_buffer of
// UTF-8 into wide strings). String helpers: string_to_integer's decimal digit loop, strequalrange, and the XPath helpers
// normalize_space (text without whitespace: in-place copy), translate_table (in place, no deleted characters) and hash_string
// (one-at-a-time hash). In-place functions see the terminator they need at n (written before and restored after each call,
// O(1)) and leave the text valid for the next call. Not used (taken branches inside the per-character path): UTF-8 2-/3-byte
// sequences (3-4 taken per code point, gcc -O2), UTF-16 -> UTF-8 (4 taken per unit, gcc -O2), Latin-1 -> UTF-8 and UTF-32 ->
// UTF-16 (clang: a jump over the else block every unit); trailing-whitespace trim (follows a forward scan of the same bytes).
#include "harness.h"
#include <climits>
#include "pugixml.cpp"
using namespace pugi::impl;
#define FLAT extern "C" __attribute__((noinline, used, flatten))
FLAT char *k_pcdata(char *s) { return strconv_pcdata_impl<opt_false, opt_false, opt_false>::parse(s); }
FLAT uint16_t *k_utf8_to_utf16(const uint8_t *d, size_t n, uint16_t *o) { return utf8_decoder::process(d, n, o, utf16_writer()); }
FLAT unsigned long long k_string_to_integer(const char *s) { return string_to_integer<unsigned long long>(s, 0, ULLONG_MAX); }
FLAT bool k_strequalrange(const char *l, const char *r, size_t n) { return strequalrange(l, r, n); }
FLAT char *k_normalize_space(char *s) { return normalize_space(s); }
FLAT char *k_translate_table(char *s, const unsigned char *t) { return translate_table(s, t); }
FLAT unsigned k_hash_string(const char *s) { return hash_string(s); }

#define U8A (IN)                       // ASCII
#define PC ((char *)AUX)               // text content, then '<'
#define NS ((char *)AUX + 8448)        // text without whitespace, then NUL
#define TT ((char *)AUX + 16896)       // lower-case letters and digits, then NUL
#define HS ((char *)AUX + 25344)       // printable ASCII, then NUL
#define DG ((char *)AUX + 33792)       // decimal digits (first non-zero), then NUL
#define EQL ((char *)AUX + 42240)      // equal strings, the left one NUL-terminated at n
#define EQR ((char *)AUX + 50688)
static unsigned char table[128];
static char fill(const char *b, long i) {
  if (b == DG) return (char)('1' + i % 9);
  if (b == TT) return (char)(i % 3 ? 'a' + i % 26 : '0' + i % 10);
  if (b == HS) return (char)(33 + i % 94);
  return (char)('a' + i % 26 - (i % 7 == 0 ? 32 : 0));  // PC, NS, EQL, EQR: letters
}
static char *const *texts() { static char *t[7]; t[0] = PC, t[1] = NS, t[2] = TT, t[3] = HS, t[4] = DG, t[5] = EQL, t[6] = EQR; return t; }
static void prep(long n) {
  (void)n;
  for (int i = 0; i < 6144 + 64; i++) U8A[i] = (unsigned char)('a' + i % 26);
  char *const *t = texts();
  for (int k = 0; k < 7; k++)
    for (long i = 0; i < 8192 + 64; i++) t[k][i] = fill(t[k], i);
  for (int i = 0; i < 128; i++) table[i] = (unsigned char)(i >= 'a' && i <= 'z' ? i - 32 : i);  // upper-case letters
}
static void r_u8a(long n) { SINK += k_utf8_to_utf16(U8A, n, (uint16_t *)OUT) - (uint16_t *)OUT; }
#define TERM(fn, B, ch, expr) static void fn(long n) { B[n] = ch; SINK += (uint64_t)(expr); B[n] = fill(B, n); }
TERM(r_pc, PC, '<', k_pcdata(PC) - PC)
TERM(r_ns, NS, 0, k_normalize_space(NS) - NS)
TERM(r_tt, TT, 0, k_translate_table(TT, table) - TT)
TERM(r_hs, HS, 0, k_hash_string(HS))
TERM(r_dg, DG, 0, k_string_to_integer(DG))
TERM(r_eq, EQL, 0, k_strequalrange(EQL, EQR, n) + 1)
const kernel KERNELS[] = {
  K("strconv_pcdata", "k_pcdata", 1, 0, 4096, 8192, prep, r_pc),
  K("utf8_to_utf16_ascii", "k_utf8_to_utf16", 1, 2, 3072, 6144, prep, r_u8a),
  K("string_to_integer", "k_string_to_integer", 1, 0, 4096, 8192, prep, r_dg),
  K("strequalrange", "k_strequalrange", 1, 0, 4096, 8192, prep, r_eq),
  K("normalize_space", "k_normalize_space", 1, 1, 4096, 8192, prep, r_ns),
  K("translate_table", "k_translate_table", 1, 1, 4096, 8192, prep, r_tt),
  K("hash_string", "k_hash_string", 1, 0, 4096, 8192, prep, r_hs),
};
NK(KERNELS);
