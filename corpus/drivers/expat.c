/* SPDX-License-Identifier: MIT */ // expat (MIT): the tokenizer and converters of expat/lib/xmltok.c compiled as is (hand-written expat_config.h: XML_DTD,
// XML_NS, XML_GE; no xmlparse.c), called through the encoding objects' function pointers (the scanners are static). Scans
// run to the end of their buffer (CDATA section and entity value data: DATA_CHARS/PARTIAL), so no terminator is written;
// nameLength (no end pointer) gets one at n, restored afterwards. Converters: US-ASCII to UTF-8, UTF-16BE to UTF-16 (byte
// swap), and Latin-1 (0xE9) to UTF-8, UTF-16LE (ASCII) to UTF-8, UTF-8 (U+00E9) to UTF-16. The Latin-1 and US-ASCII encodings
// come from XmlInitEncoding (the first scan switches *encPtr to the named encoding). Each kernel is listed only in the
// compiler family whose hot loop is one block: all builds for entity value, public id, ASCII->UTF-8, UTF-16BE->UTF-16;
// clang for CDATA, updatePosition, nameLength (gcc: a taken jump to the default case); gcc for the other three converters.
// Not used: the data-character loops of contentTok (UTF-8 and UTF-16), attributeValueTok, ignoreSectionTok, scanPi and
// utf8_toUtf16 on ASCII (jump tables or a taken jump to the default case in gcc-O2, gcc-O3 and clang-O3-v3); scanComment
// and latin1_toUtf16 (near copies of the CDATA scan and of the UTF-16 copy loop).
#include "harness.h"
#include "expat_config.h"
#include "expat.h"
#include "xmltok.h"
#define A8 ((char *)IN)               // ASCII letters
#define W16 ((char *)IN + 16384)      // the same letters in UTF-16LE
#define WB16 ((char *)IN + 32768)     // the same letters in UTF-16BE
#define L1 ((char *)IN + 49152)       // Latin-1 0xE9
#define U2 ((char *)IN + 49152 + 8192) // UTF-8 C3 A9
#define PUB ((char *)AUX)             // "'" + public-id characters
static const ENCODING *u8, *u16le, *u16be, *latin1, *ascii;
static INIT_ENCODING ie1, ie2;
static char letter(long i) { return (char)('a' + i % 23); }
static void prep(long n) {
  for (long i = 0; i < 6144 + 64; i++) W16[2 * i] = WB16[2 * i + 1] = letter(i), W16[2 * i + 1] = WB16[2 * i] = 0;
  for (long i = 0; i < n + 64; i++) A8[i] = letter(i), PUB[1 + i] = "0123456789abcdef-()+,/=?;!*#%"[i % 29];
  for (long i = 0; i < 8192; i++) L1[i] = (char)0xE9, U2[i] = (char)((i & 1) ? 0xA9 : 0xC3);
  PUB[0] = '\'';
  u8 = XmlGetUtf8InternalEncoding();
  u16le = XmlGetUtf16LittleEndianEncoding();
  u16be = XmlGetUtf16BigEndianEncoding();
  const char *next;
  XmlInitEncoding(&ie1, &latin1, "ISO-8859-1");
  XmlContentTok(latin1, A8, A8 + 64, &next);
  XmlInitEncoding(&ie2, &ascii, "US-ASCII");
  XmlContentTok(ascii, A8, A8 + 64, &next);
}
#define TOK(fn, MAC) static void fn(long n) { const char *nx = 0; SINK += (unsigned)MAC(u8, A8, A8 + n, &nx) + (uintptr_t)nx; }
TOK(rev, XmlEntityValueTok)
static void rpub(long n) { const char *bad = 0; SINK += (unsigned)XmlIsPublicId(u8, PUB, PUB + n + 2, &bad) + (uintptr_t)bad; }
#ifdef __clang__
TOK(rcd, XmlCdataSectionTok)
static void rpos(long n) { POSITION p = {0, 0}; XmlUpdatePosition(u8, A8, A8 + n, &p); SINK += p.columnNumber; }
static void rnl(long n) { A8[n] = ' '; SINK += (unsigned)XmlNameLength(u8, A8); A8[n] = letter(n); }
#endif
#define CV8(fn, E, B, w, ow) static void fn(long n) { const char *f = B; char *t = (char *)OUT; \
  SINK += (unsigned)XmlUtf8Convert(E, &f, B + (w) * n, &t, (char *)OUT + (ow) * n) + (uintptr_t)t; }
#define CV16(fn, E, B, w) static void fn(long n) { const char *f = B; unsigned short *t = (unsigned short *)OUT; \
  SINK += (unsigned)XmlUtf16Convert(E, &f, B + (w) * n, &t, (unsigned short *)OUT + n) + (uintptr_t)t; }
CV8(ra2u8, ascii, A8, 1, 1)
CV16(rb2u16, u16be, WB16, 2)
#ifndef __clang__
CV8(rl2u8, latin1, L1, 1, 2)
CV8(rw2u8, u16le, W16, 2, 1)
CV16(ru2u16, u8, U2, 2)
#endif
const kernel KERNELS[] = {
  K("entvalue_ascii", "normal_entityValueTok", 1, 0, 6144, 12288, prep, rev),
  K("publicid", "normal_isPublicId", 1, 0, 6144, 12288, prep, rpub),
  K("ascii_to_utf8", "ascii_toUtf8", 1, 1, 6144, 12288, prep, ra2u8),
  K("utf16be_to_utf16", "big2_toUtf16", 2, 2, 3072, 6144, prep, rb2u16),
#ifdef __clang__
  K("cdata_ascii", "normal_cdataSectionTok", 1, 0, 6144, 12288, prep, rcd),
  K("updatepos_ascii", "normal_updatePosition", 1, 0, 6144, 12288, prep, rpos),
  K("namelength_ascii", "normal_nameLength", 1, 0, 6144, 12288, prep, rnl),
#else
  K("latin1_to_utf8", "latin1_toUtf8", 1, 2, 4096, 8192, prep, rl2u8),
  K("utf16le_to_utf8_ascii", "little2_toUtf8", 2, 1, 3072, 6144, prep, rw2u8),
  K("utf8_to_utf16_2byte", "utf8_toUtf16", 2, 2, 2048, 4096, prep, ru2u16),
#endif
};
NK(KERNELS);
