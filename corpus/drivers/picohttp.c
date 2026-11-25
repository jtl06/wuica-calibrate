/* SPDX-License-Identifier: MIT */ // picohttpparser (MIT; dual MIT/Perl, used under MIT): picohttpparser.c compiled twice (libs.d/picohttp.txt): once with -msse4.2
// (findchar_fast: the pcmpestri 16-byte range scan) and once with __SSE4_2__ undefined (the portable byte loops), the copies'
// symbols renamed rl_sse42_* / rl_scalar_* by cfg/picohttp/pico_*.h. Inputs are one long header value, name, run of tabs
// after the colon (OWS), request path, an incomplete request (is_complete's CRLFCRLF search) and two incomplete chunked bodies (a long
// chunk extension, a long trailer line). The terminating bytes after the n units are written before and restored after each call.
#include "harness.h"
#include <sys/types.h>
#include "picohttpparser.h"
#define DECL(v)                                                                                                                 \
  int rl_##v##_phr_parse_request(const char *, size_t, const char **, size_t *, const char **, size_t *, int *,              \
                                 struct phr_header *, size_t *, size_t);                                                     \
  int rl_##v##_phr_parse_headers(const char *, size_t, struct phr_header *, size_t *, size_t);                               \
  ssize_t rl_##v##_phr_decode_chunked(struct phr_chunked_decoder *, char *, size_t *);
DECL(sse42)
DECL(scalar)
#define VAL ((char *)IN)            // "X: " + n value bytes + CRLFCRLF
#define NAM ((char *)IN + 9216)     // n name bytes + ": v" CRLFCRLF
#define OWS ((char *)IN + 18432)    // "X:" + n tabs + "v" CRLFCRLF (tabs: with spaces gcc takes the "== SP" branch every byte)
#define PTH ((char *)IN + 27648)    // "GET " + n path bytes + " HTTP/1.1" CRLFCRLF
#define CMP ((char *)IN + 36864)    // n bytes without CR/LF (incomplete request)
#define EXT ((char *)IN + 46080)    // "1;" + n extension bytes (incomplete chunk header)
#define TRL ((char *)IN + 55296)    // "0" CRLF "X: " + n trailer bytes (incomplete trailer line)
static struct phr_header hdr[4];
static char fill(const char *b, long i) {
  if (b == OWS) return i < 2 ? "X:"[i] : '\t';
  if (b == PTH) return i < 4 ? "GET "[i] : i == 4 ? '/' : (char)('a' + i % 26);
  if (b == VAL) return i < 3 ? "X: "[i] : (char)(' ' + 1 + i % 94);  // printable ASCII
  if (b == EXT) return i < 2 ? "1;"[i] : (char)('a' + i % 26);
  if (b == TRL) return i < 6 ? "0\r\nX: "[i] : (char)('a' + i % 26);
  return (char)((i & 1 ? 'A' : 'a') + i % 26);                       // NAM, CMP: token characters
}
static void prep(long n) {
  char *const BUFS[] = {VAL, NAM, OWS, PTH, CMP, EXT, TRL};
  for (int k = 0; k < 7; k++)
    for (long i = 0; i < n + 64; i++) BUFS[k][i] = fill(BUFS[k], i);
}
static void put(char *b, long at, const char *s) { while (*s) b[at++] = *s++; }
static void restore(char *b, long at, long len) { for (long i = at; i < at + len; i++) b[i] = fill(b, i); }
#define HDRS(fn, v, B, pre, suf, sl)                                                                                            \
  static void fn(long n) {                                                                                                     \
    size_t nh = 4;                                                                                                             \
    put(B, pre + n, suf);                                                                                                      \
    SINK += rl_##v##_phr_parse_headers(B, pre + n + sl, hdr, &nh, 0) + hdr[0].value_len;                                       \
    restore(B, pre + n, sl);                                                                                                   \
  }
HDRS(val_sse42, sse42, VAL, 3, "\r\n\r\n", 4)
HDRS(val_scalar, scalar, VAL, 3, "\r\n\r\n", 4)
HDRS(name_scalar, scalar, NAM, 0, ": v\r\n\r\n", 7)
HDRS(ows_scalar, scalar, OWS, 2, "v\r\n\r\n", 5)
static void path_scalar(long n) {
  const char *m, *p;
  size_t ml, pl, nh = 4;
  int mv;
  put(PTH, 4 + n, " HTTP/1.1\r\n\r\n");
  SINK += rl_scalar_phr_parse_request(PTH, 4 + n + 13, &m, &ml, &p, &pl, &mv, hdr, &nh, 0) + pl;
  restore(PTH, 4 + n, 13);
}
static void complete(long n) { size_t nh = 4; SINK += rl_scalar_phr_parse_headers(CMP, n, hdr, &nh, 1); }
static struct phr_chunked_decoder dec;
static void chunk_ext(long n) {
  size_t sz = 2 + n;
  dec = (struct phr_chunked_decoder){0};
  SINK += rl_scalar_phr_decode_chunked(&dec, EXT, &sz) + sz;
}
static void chunk_trailer(long n) {
  size_t sz = 6 + n;
  dec = (struct phr_chunked_decoder){0};
  dec.consume_trailer = 1;
  SINK += rl_scalar_phr_decode_chunked(&dec, TRL, &sz) + sz;
}
// symbols holding the loops: get_token_to_eol stays a function except the SSE4.2 copy under clang (inlined into parse_headers);
// is_complete is inlined into phr_parse_headers except at gcc -O2 (rl_scalar_is_complete)
#ifdef __clang__
#define SSE_VAL "rl_sse42_parse_headers"
#else
#define SSE_VAL "rl_sse42_get_token_to_eol"
#endif
const kernel KERNELS[] = {
  K("hdr_value_sse42", SSE_VAL, 1, 0, 4096, 8192, prep, val_sse42),
  K("hdr_value_scalar", "rl_scalar_get_token_to_eol", 1, 0, 4096, 8192, prep, val_scalar),
  K("hdr_name_scalar", "rl_scalar_parse_headers", 1, 0, 4096, 8192, prep, name_scalar),
  K("hdr_ows_scalar", "rl_scalar_parse_headers", 1, 0, 4096, 8192, prep, ows_scalar),
  K("req_path_scalar", "rl_scalar_phr_parse_request", 1, 0, 4096, 8192, prep, path_scalar),
  K("is_complete", "rl_scalar_phr_parse_headers", 1, 0, 4096, 8192, prep, complete),
  K("chunk_ext", "rl_scalar_phr_decode_chunked", 1, 0, 4096, 8192, prep, chunk_ext),
  K("chunk_trailer", "rl_scalar_phr_decode_chunked", 1, 0, 4096, 8192, prep, chunk_trailer),
};
NK(KERNELS);
