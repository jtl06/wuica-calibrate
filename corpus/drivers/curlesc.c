/* SPDX-License-Identifier: MIT AND curl */ // curl (curl license, MIT-style): lib/escape.c and lib/curlx/base64.c compiled standalone (hand-written curl_config.h,
// BUILDING_LIBCURL so that allocations go through the Curl_cmalloc/Curl_cfree callbacks, defined here to hand out OUT).
// Curl_hexencode, curl_easy_escape on bytes that all need escaping (UTF-8 text; unreserved runs would end in one memcpy),
// curlx_base64_encode. Not used: Curl_urldecode (two taken branches per %XX in gcc and clang builds; plain runs use
// memchr/memcpy), curlx_base64_decode (starts with strlen).
// Curl_ldigits/Curl_udigits (two 16-byte tables of lib/mprintf.c) are defined here instead of linking mprintf.c.
#include "harness.h"
#include "curl_setup.h"
#include "escape.h"
#include "curlx/base64.h"
static void *rl_malloc(size_t s) { (void)s; return OUT; }
static void rl_free(void *p) { (void)p; }
static char *rl_strdup(const char *s) { (void)s; return (char *)OUT; }
curl_malloc_callback Curl_cmalloc = rl_malloc;
curl_free_callback Curl_cfree = rl_free;
curl_strdup_callback Curl_cstrdup = rl_strdup;
const unsigned char Curl_ldigits[] = "0123456789abcdef";
const unsigned char Curl_udigits[] = "0123456789ABCDEF";
#define U8 ((char *)IN)               // UTF-8 text, every byte >= 0x80 (U+4E2D U+6587 ...)
static void prep(long n) {
  static const unsigned char pat[6] = {0xE4, 0xB8, 0xAD, 0xE6, 0x96, 0x87};
  (void)n;
  for (long i = 0; i < 16384; i++) IN[i] = pat[i % 6];
}
static void rhex(long n) { Curl_hexencode(IN, (size_t)n, OUT, 2 * (size_t)n + 1); SINK += OUT[n]; }
static void resc(long n) { char *p = curl_easy_escape(NULL, U8, (int)n); SINK += (unsigned char)p[n]; curl_free(p); }
static void rb64(long n) {
  char *p = NULL; size_t ol = 0;
  curlx_base64_encode(IN, 3 * (size_t)n, &p, &ol);
  SINK += ol + (unsigned char)p[ol / 2];
}
const kernel KERNELS[] = {
  K("hexencode", "Curl_hexencode", 1, 2, 4096, 8192, prep, rhex),
  K("easy_escape_utf8", "curl_easy_escape", 1, 3, 2048, 4096, prep, resc),
  K("base64_encode", "base64_encode", 3, 4, 1024, 2048, prep, rb64),
};
NK(KERNELS);
