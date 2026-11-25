/* SPDX-License-Identifier: MIT */ // rapidjson (MIT): header-only; the loops are inlined into the k_* functions of this file. SkipWhitespace (scalar, and the SSE2
// or SSE4.2 SkipWhitespace_SIMD: SSE4.2 when the configuration has it, as rapidjson selects at compile time), Reader string
// parsing (SIMD ScanCopyUnescapedString into the reader's stack, in-situ SkipUnescapedString, the scalar per-character loop when
// reading from a MemoryStream), the fraction-digit loop of ParseNumber past 17 significant digits, and Writer::String (SIMD
// ScanWriteUnescapedString on StringBuffer, the scalar loop on a GenericStringBuffer with another allocator).
// CrtAllocator's malloc/realloc are redirected (RAPIDJSON_MALLOC/REALLOC/FREE) to OUT, so the reader's stack and the
// StringBuffer live in OUT; one buffer, reused by every call.
// Not used (a call per character at gcc -O2 or clang -O3): kParseValidateEncodingFlag, UTF-8 to UTF-16 transcoding,
// kWriteValidateEncodingFlag.
#include "harness.h"
#include <stddef.h>
#if defined(__SSE4_2__)
#define RAPIDJSON_SSE42
#else
#define RAPIDJSON_SSE2
#endif
static void *rj_alloc(void *p) { return p ? p : (void *)OUT; }
#define RAPIDJSON_MALLOC(size) rj_alloc(0)
#define RAPIDJSON_REALLOC(ptr, new_size) rj_alloc(ptr)
#define RAPIDJSON_FREE(ptr) ((void)(ptr))
#include "rapidjson/reader.h"
#include "rapidjson/writer.h"
#include "rapidjson/stringbuffer.h"
#include "rapidjson/memorystream.h"
#include "rapidjson/encodedstream.h"
using namespace rapidjson;

// input regions in IN (each 16 KiB apart, so all keep IN's offset to OUT mod 4 KiB)
#define WS ((char *)IN)                 // spaces
#define STR ((char *)IN + 16384)        // '"' + letters
#define NUM ((char *)IN + 32768)        // "1." + digits
static void prep(long n) {
  for (long i = 0; i < n + 64; i++) {
    WS[i] = ' ';
    STR[i] = (char)('a' + i % 23);
    NUM[i] = (char)('1' + i % 9);
  }
  STR[0] = '"', NUM[0] = '1', NUM[1] = '.';
}

struct H8 : BaseReaderHandler<UTF8<>, H8> {
  bool String(const char *s, SizeType len, bool) { SINK += len + (unsigned char)s[0]; return true; }
  bool Double(double d) { SINK += (uint64_t)(d * 1e6); return true; }
};
// allocator for the scalar writer's buffer (also OUT)
struct OutAlloc {
  static const bool kNeedFree = false;
  void *Malloc(size_t) { return OUT; }
  void *Realloc(void *p, size_t, size_t) { return p ? p : (void *)OUT; }
  static void Free(void *) {}
};
typedef GenericStringBuffer<UTF8<>, OutAlloc> OutBuffer;
static Reader rd;
static StringBuffer sb;
static Writer<StringBuffer> wr(sb);
static OutBuffer ob;
static Writer<OutBuffer> wro(ob);

extern "C" {
NOINLINE const char *k_skipws_simd(const char *p) { return SkipWhitespace_SIMD(p); }
NOINLINE const char *k_skipws_scalar(const char *p, const char *end) { return SkipWhitespace(p, end); }
NOINLINE size_t k_parse_str(const char *s) { H8 h; StringStream ss(s); return rd.Parse<0>(ss, h).Code(); }
NOINLINE size_t k_parse_str_insitu(char *s) { H8 h; InsituStringStream ss(s); return rd.Parse<kParseInsituFlag>(ss, h).Code(); }
NOINLINE size_t k_parse_str_mem(const char *s, size_t len) {
  H8 h; MemoryStream ms(s, len); EncodedInputStream<UTF8<>, MemoryStream> es(ms); return rd.Parse<0>(es, h).Code();
}
NOINLINE size_t k_parse_frac(const char *s) { H8 h; StringStream ss(s); return rd.Parse<0>(ss, h).Code(); }
NOINLINE size_t k_write_str(const char *s, unsigned n) { sb.Clear(); wr.Reset(sb); wr.String(s, n); return sb.GetSize(); }
NOINLINE size_t k_write_str_scalar(const char *s, unsigned n) { ob.Clear(); wro.Reset(ob); wro.String(s, n); return ob.GetSize(); }
}

// terminators are placed at n and restored afterwards (in-situ parsing also overwrites the closing quote)
static void rws(long n) { WS[n] = 'x'; SINK += (uintptr_t)k_skipws_simd(WS); WS[n] = ' '; }
static void rwss(long n) { SINK += (uintptr_t)k_skipws_scalar(WS, WS + n); }
#define RS(fn, call) static void fn(long n) { char c = STR[n + 1]; STR[n + 1] = '"'; STR[n + 2] = 0; SINK += call; STR[n + 1] = c; STR[n + 2] = (char)('a' + (n + 2) % 23); }
RS(rps, k_parse_str(STR)) RS(rpsi, k_parse_str_insitu(STR)) RS(rpsm, k_parse_str_mem(STR, (size_t)n + 2))
static void rpf(long n) { char c = NUM[n + 2]; NUM[n + 2] = 0; SINK += k_parse_frac(NUM); NUM[n + 2] = c; }
static void rwr(long n) { SINK += k_write_str(STR + 1, (unsigned)n); }
static void rwro(long n) { SINK += k_write_str_scalar(STR + 1, (unsigned)n); }

const kernel KERNELS[] = {
#ifdef RAPIDJSON_SSE42
  K("skipws_sse42", "k_skipws_simd", 1, 0, 4096, 8192, prep, rws),
#else
  K("skipws_sse2", "k_skipws_simd", 1, 0, 4096, 8192, prep, rws),
#endif
  K("skipws_scalar", "k_skipws_scalar", 1, 0, 4096, 8192, prep, rwss),
  K("parse_str_simd", "k_parse_str", 1, 1, 4096, 8192, prep, rps),
  K("parse_str_insitu_simd", "k_parse_str_insitu", 1, 0, 4096, 8192, prep, rpsi),
  K("parse_str_memstream", "k_parse_str_mem", 1, 1, 4096, 8192, prep, rpsm),
  K("parse_frac_digits", "k_parse_frac", 1, 0, 4096, 8192, prep, rpf),
  K("write_str_simd", "k_write_str", 1, 1, 4096, 8192, prep, rwr),
  K("write_str_scalar", "k_write_str_scalar", 1, 1, 4096, 8192, prep, rwro),
};
NK(KERNELS);
