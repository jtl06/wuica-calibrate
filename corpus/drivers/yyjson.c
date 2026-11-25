/* SPDX-License-Identifier: MIT */ // yyjson (MIT): src/yyjson.c compiled as is, called through yyjson_read_opts (YYJSON_READ_INSITU: a non-in-situ read first
// memcpys the input) and yyjson_mut_write_opts, with a pool allocator over OUT. Reader: one long string (the 16x unrolled ASCII
// skip loop; the 2-byte and the 3-byte UTF-8 sequence loops), trailing whitespace after a root value, the excess-fraction-digit
// skip loop of read_number (the bigint step after it reads at most 768 digits); writer: write_str's 16-byte ASCII copy loop.
#include "harness.h"
#include "yyjson.h"
#define STR ((char *)IN)             // '"' + ASCII letters
#define U2 ((char *)IN + 12288)      // '"' + U+00E9 (C3 A9)...
#define U3 ((char *)IN + 24576)      // '"' + U+4E2D (E4 B8 AD)...
#define WSP ((char *)IN + 36864)     // '1' + spaces
#define NUM ((char *)IN + 49152)     // "1." + digits
static yyjson_alc alc;
static yyjson_mut_doc *mdoc;
static yyjson_mut_val *mstr;
static char fill(const char *base, long i) {
  if (base == STR) return (char)('a' + i % 23);
  if (base == U2) return (char)((i & 1) ? 0xC3 : 0xA9);
  if (base == U3) return (char)("\xAD\xE4\xB8"[i % 3]);
  if (base == WSP) return ' ';
  return (char)('1' + i % 9);
}
static void prep(long n) {
  const char *b[5] = {STR, U2, U3, WSP, NUM};
  for (int k = 0; k < 5; k++)
    for (long i = 0; i < n + 64; i++) ((char *)b[k])[i] = fill(b[k], i);
  STR[0] = U2[0] = U3[0] = '"', WSP[0] = '1', NUM[0] = '1', NUM[1] = '.';
  mdoc = yyjson_mut_doc_new(NULL);
  mstr = yyjson_mut_strn(mdoc, STR + 1, (size_t)n);
  yyjson_mut_doc_set_root(mdoc, mstr);
}
NOINLINE uint64_t k_read(char *s, size_t len) {
  yyjson_alc_pool_init(&alc, OUT, 65536);
  yyjson_doc *d = yyjson_read_opts(s, len, YYJSON_READ_INSITU, &alc, NULL);
  if (!d) return 1u << 20;
  yyjson_val *v = yyjson_doc_get_root(d);
  uint64_t r = yyjson_get_len(v) + (uint64_t)yyjson_get_real(v);
  yyjson_doc_free(d);
  return r;
}
NOINLINE uint64_t k_write(const char *s, size_t n) {
  yyjson_alc_pool_init(&alc, OUT, 65536);
  yyjson_mut_set_strn(mstr, s, n);
  size_t len = 0;
  char *o = yyjson_mut_write_opts(mdoc, 0, &alc, &len, NULL);
  if (!o) return 1u << 20;
  uint64_t r = len + (unsigned char)o[len / 2];
  alc.free(alc.ctx, o);
  return r;
}
// the closing quote (strings) or the end of the document sits after n units; the reader writes '\0' over the closing quote and
// zeroes 4 bytes of padding after the document, both restored afterwards
static void restore(char *b, long from) { for (long i = from; i < from + 8; i++) b[i] = fill(b, i); }
#define RSTR(fn, B) static void fn(long n) { B[n + 1] = '"'; SINK += k_read(B, (size_t)n + 2); restore(B, n + 1); }
RSTR(rs, STR) RSTR(ru2, U2) RSTR(ru3, U3)
static void rws(long n) { SINK += k_read(WSP, (size_t)n + 1); restore(WSP, n + 1); }
static void rnum(long n) { SINK += k_read(NUM, (size_t)n + 2); restore(NUM, n + 2); }
static void rw(long n) { SINK += k_write(STR + 1, (size_t)n); }
const kernel KERNELS[] = {
  K("read_str_ascii", "yyjson_read_opts", 1, 0, 4096, 8192, prep, rs),
  K("read_str_utf8_2byte", "yyjson_read_opts", 1, 0, 4096, 8192, prep, ru2),
  K("read_str_utf8_3byte", "yyjson_read_opts", 1, 0, 3072, 6144, prep, ru3),
  K("read_trailing_ws", "yyjson_read_opts", 1, 0, 4096, 8192, prep, rws),
  K("read_num_frac_skip", "yyjson_read_opts", 1, 0, 4096, 8192, prep, rnum),
  K("write_str_ascii", "yyjson_mut_write_opts", 1, 1, 4096, 8192, prep, rw),
};
NK(KERNELS);
