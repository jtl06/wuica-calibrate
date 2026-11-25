/* SPDX-License-Identifier: MIT */ // utf8.h (sheredom, Unlicense): header-only; in C every function is a weak definition, so gcc and clang keep it out of line
// and the loops sit in the library's own symbols. utf8nlen and utf8nvalid on ASCII, the ASCII skip loops of utf8str and
// utf8casestr (needle absent); utf8nvalid on 2-byte (U+00E9) text only in gcc builds (one block; clang: 4 taken jumps per
// codepoint); the ASCII fast paths of utf8lwr and utf8casecmp only in clang builds (one block with cmov; gcc: branchy). NUL-terminated calls get a NUL at n,
// restored afterwards. Not used: 3-byte text and utf8nlen on non-ASCII (several blocks per codepoint), utf8rchr (an inner
// continuation-byte loop per codepoint).
#include "harness.h"
#include "utf8.h"
#define ASC ((char *)IN)           // ASCII 'a'..'w'
#define UPP ((char *)IN + 16384)   // the same text upper-cased
#define U2 ((char *)IN + 32768)    // C3 A9 ...
static char fill(const char *b, long i) {
  if (b == ASC) return (char)('a' + i % 23);
  if (b == UPP) return (char)('A' + i % 23);
  return (char)((i & 1) ? 0xA9 : 0xC3);
}
static void prep(long n) {
  const char *b[3] = {ASC, UPP, U2};
  for (int k = 0; k < 3; k++)
    for (long i = 0; i < n + 64; i++) ((char *)b[k])[i] = fill(b[k], i);
}
#define NUL(b, n) (b)[n] = 0
#define RST(b, n) (b)[n] = fill(b, n)
#define LEN(fn, B) static void fn(long n) { SINK += utf8nlen(B, (size_t)n); }
LEN(rla, ASC)
#define VAL(fn, B) static void fn(long n) { SINK += (uintptr_t)utf8nvalid(B, (size_t)n); }
VAL(rva, ASC)
#ifndef __clang__
VAL(rv2, U2)
#else
static void rlwr(long n) { NUL(ASC, n); utf8lwr(ASC); RST(ASC, n); SINK += (unsigned char)ASC[n / 2]; }
static void rcmp(long n) { NUL(ASC, n); NUL(UPP, n); SINK += (unsigned)utf8casecmp(ASC, UPP); RST(ASC, n); RST(UPP, n); }
#endif
static void rstr(long n) { NUL(ASC, n); SINK += (uintptr_t)utf8str(ASC, "z"); RST(ASC, n); }
static void rcstr(long n) { NUL(ASC, n); SINK += (uintptr_t)utf8casestr(ASC, "Z"); RST(ASC, n); }
const kernel KERNELS[] = {
  K("nlen_ascii", "utf8nlen", 1, 0, 6144, 12288, prep, rla),
  K("nvalid_ascii", "utf8nvalid", 1, 0, 6144, 12288, prep, rva),
#ifndef __clang__
  K("nvalid_utf8_2byte", "utf8nvalid", 1, 0, 6144, 12288, prep, rv2),
#else
  K("lwr_ascii", "utf8lwr", 1, 0, 6144, 12288, prep, rlwr),
  K("casecmp_ascii", "utf8casecmp", 1, 0, 4096, 8192, prep, rcmp),
#endif
  K("str_ascii_skip", "utf8str", 1, 0, 6144, 12288, prep, rstr),
  K("casestr_ascii_skip", "utf8casestr", 1, 0, 6144, 12288, prep, rcstr),
};
NK(KERNELS);
