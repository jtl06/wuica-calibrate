/* SPDX-License-Identifier: MIT */ // newlib (BSD-3-Clause, newlib/libc/string): the machine-independent C string functions memchr, strlen, memset, memcpy,
// memcmp, strcmp and strchr (word-at-a-time versions), renamed newlib_* at compile time.
#include "harness.h"
#include <stddef.h>
void *newlib_memchr(const void *, int, size_t); size_t newlib_strlen(const char *); void *newlib_memset(void *, int, size_t);
void *newlib_memcpy(void *, const void *, size_t); int newlib_memcmp(const void *, const void *, size_t);
int newlib_strcmp(const char *, const char *); char *newlib_strchr(const char *, int);
static void prep(long n) {
  (void)n;
  for (int i = 0; i < 16384; i++) IN[i] = 'a' + i % 23, AUX[i] = IN[i];
}
// the target byte / terminator sits just after n bytes
static void rmc(long n) { IN[n] = 0; SINK += (uintptr_t)newlib_memchr(IN, 0, 16384); IN[n] = 'a'; }
static void rsl(long n) { IN[n] = 0; SINK += newlib_strlen((char *)IN); IN[n] = 'a'; }
static void rms(long n) { SINK += (uintptr_t)newlib_memset(OUT, 7, n); }
static void rmcp(long n) { SINK += (uintptr_t)newlib_memcpy(OUT, IN, n); }
static void rcmp(long n) { SINK += newlib_memcmp(IN, AUX, n); }
static void rscmp(long n) {
  IN[n] = 0, AUX[n] = 0;
  SINK += newlib_strcmp((char *)IN, (char *)AUX);
  IN[n] = AUX[n] = 'a';
}
static void rsc(long n) { IN[n] = 0; SINK += (uintptr_t)newlib_strchr((char *)IN, '!'); IN[n] = 'a'; }
const kernel KERNELS[] = {
  K("memchr", "newlib_memchr", 1, 0, 4096, 8192, prep, rmc), K("strlen", "newlib_strlen", 1, 0, 4096, 8192, prep, rsl),
  K("memset", "newlib_memset", 0, 1, 4096, 8192, prep, rms), K("memcpy", "newlib_memcpy", 1, 1, 4096, 8192, prep, rmcp),
  K("memcmp", "newlib_memcmp", 1, 0, 4096, 8192, prep, rcmp), K("strcmp", "newlib_strcmp", 1, 0, 4096, 8192, prep, rscmp),
  K("strchr", "newlib_strchr", 1, 0, 4096, 8192, prep, rsc),
};
NK(KERNELS);
