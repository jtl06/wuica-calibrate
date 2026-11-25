/* SPDX-License-Identifier: MIT */ // plan9port lib9 (MIT, src/lib9): the base-16, base-32 and base-64 encoders enc16, enc32, enc64 (table lookups, one output
// bound check per group) and the case-insensitive compare cistrcmp (equal strings: the fast path that skips the case folding).
// cistrcmp is listed in clang builds only: GCC rotates its loop so that every character takes two branches. The decoders
// branch per character (dec16: digit class chain and a pair counter; dec64: switch on the position) or call strchr
// per character (dec32).
#include "harness.h"
typedef unsigned char uchar;
int enc16(char *out, int lim, uchar *in, int n);
int enc32(char *dest, int ndest, uchar *src, int nsrc);
int enc64(char *out, int lim, uchar *in, int n);
int cistrcmp(char *s1, char *s2);
static void prep(long n) {
  (void)n;
  for (int i = 0; i < 16384; i++) IN[i] = (uchar)(i * 151 + (i >> 7)), AUX[i] = 'a' + i % 23;
}
static void r16(long n) { SINK += enc16((char *)OUT, 16384, IN, n); }       // n bytes -> 2n characters
static void r32(long n) { SINK += enc32((char *)OUT, 16384, IN, 5 * n); }   // n 5-byte groups -> 8n characters
static void r64(long n) { SINK += enc64((char *)OUT, 16384, IN, 3 * n); }   // n 3-byte groups -> 4n characters
__attribute__((unused)) static void rci(long n) {
  AUX[n] = 0, AUX[8192 + n] = 0;
  SINK += cistrcmp((char *)AUX, (char *)AUX + 8192);
  AUX[n] = AUX[8192 + n] = 'a';
}
__attribute__((unused)) static void prepci(long n) {
  (void)n;
  for (int i = 0; i < 8192; i++) AUX[i] = AUX[8192 + i] = 'a' + i % 23;
  for (int i = 0; i < 16384; i++) IN[i] = (uchar)(i * 151 + (i >> 7));
}
const kernel KERNELS[] = {
  K("enc16", "enc16", 1, 2, 2048, 4096, prep, r16),
  K("enc32", "enc32", 5, 8, 512, 1024, prep, r32),
  K("enc64", "enc64", 3, 4, 1024, 2048, prep, r64),
#ifdef __clang__
  K("cistrcmp", "cistrcmp", 1, 0, 2048, 4096, prepci, rci),
#endif
};
NK(KERNELS);
