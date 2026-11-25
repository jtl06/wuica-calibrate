/* SPDX-License-Identifier: MIT */ // FreeBSD libc (BSD-3-Clause): portable C string functions from lib/libc/string (not the amd64 asm): strlen (word-at-a-time),
// memset (word fill), memcpy and memmove (bcopy.c, forward and backward word copy), memcmp, strcmp, strspn (bitmap), memccpy,
// stpcpy, strnlen. The sources #undef memcpy/memset/stpcpy, so -D renaming does not work: they are included here with glibc's
// <string.h> suppressed, each function declared static always_inline and wrapped in a NOINLINE fbsd_* function.
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("no-tree-loop-distribute-patterns") // keep GCC from turning the copy/fill loops into memcpy/memset calls
#endif
#include "harness.h"
#include <limits.h>
#include <sys/types.h>
#include <sys/limits.h>
#define _STRING_H 1
#define _STRINGS_H 1
#define __weak_reference(a, b)
#define AI static inline __attribute__((always_inline))
AI size_t strlen(const char *);
AI void *memset(void *, int, size_t);
AI void *memcpy(void *, const void *, size_t);
AI void *memmove(void *, const void *, size_t);
AI int memcmp(const void *, const void *, size_t);
AI int strcmp(const char *, const char *);
AI size_t strspn(const char *, const char *);
AI void *memccpy(void *restrict, const void *restrict, int, size_t);
AI char *stpcpy(char *restrict, const char *restrict);
AI size_t strnlen(const char *, size_t);
#include "strlen.c"
#include "memset.c"
#undef wsize
#undef wmask
#define MEMCOPY
#include "bcopy.c"
#undef MEMCOPY
#undef TLOOP
#undef TLOOP1
#define MEMMOVE
#include "bcopy.c"
#include "memcmp.c"
#include "strcmp.c"
#include "strspn.c"
#include "memccpy.c"
#include "stpcpy.c"
#include "strnlen.c"

NOINLINE size_t fbsd_strlen(const char *s) { return strlen(s); }
NOINLINE void *fbsd_memset(void *d, int c, size_t n) { return memset(d, c, n); }
NOINLINE void *fbsd_memcpy(void *d, const void *s, size_t n) { return memcpy(d, s, n); }
NOINLINE void *fbsd_memmove(void *d, const void *s, size_t n) { return memmove(d, s, n); }
NOINLINE int fbsd_memcmp(const void *a, const void *b, size_t n) { return memcmp(a, b, n); }
NOINLINE int fbsd_strcmp(const char *a, const char *b) { return strcmp(a, b); }
NOINLINE size_t fbsd_strspn(const char *s, const char *set) { return strspn(s, set); }
NOINLINE void *fbsd_memccpy(void *d, const void *s, int c, size_t n) { return memccpy(d, s, c, n); }
NOINLINE char *fbsd_stpcpy(char *d, const char *s) { return stpcpy(d, s); }
NOINLINE size_t fbsd_strnlen(const char *s, size_t n) { return strnlen(s, n); }

static void prep(long n) {
  (void)n;
  for (int i = 0; i < 16384; i++) IN[i] = 'a' + i % 23, AUX[i] = IN[i];
}
// strings: the terminator sits just after n bytes (in IN and AUX), restored afterwards
static void rsl(long n) { IN[n] = 0; SINK += fbsd_strlen((char *)IN); IN[n] = 'a'; }
static void rms(long n) { SINK += (uintptr_t)fbsd_memset(OUT, 7, n); }
static void rcp(long n) { SINK += (uintptr_t)fbsd_memcpy(OUT, AUX, n); }   // OUT < AUX: forward copy
static void rmv(long n) { SINK += (uintptr_t)fbsd_memmove(OUT, IN, n); }   // OUT > IN: backward copy
static void rcmp(long n) { SINK += fbsd_memcmp(IN, AUX, n); }
static void rscmp(long n) { IN[n] = AUX[n] = 0; SINK += fbsd_strcmp((char *)IN, (char *)AUX); IN[n] = AUX[n] = 'a'; }
static void rspn(long n) { IN[n] = 0; SINK += fbsd_strspn((char *)IN, "abcdefghijklmnopqrstuvw"); IN[n] = 'a'; }
static void rccp(long n) { SINK += (uintptr_t)fbsd_memccpy(OUT, IN, '!', n); }
static void rstp(long n) { IN[n] = 0; SINK += (uintptr_t)fbsd_stpcpy((char *)OUT, (char *)IN); IN[n] = 'a'; }
static void rsnl(long n) { SINK += fbsd_strnlen((char *)IN, n); }
const kernel KERNELS[] = {
  K("strlen", "fbsd_strlen", 1, 0, 4096, 8192, prep, rsl), K("memset", "fbsd_memset", 0, 1, 4096, 8192, prep, rms),
  K("memcpy", "fbsd_memcpy", 1, 1, 4096, 8192, prep, rcp), K("memmove_bwd", "fbsd_memmove", 1, 1, 4096, 8192, prep, rmv),
  K("memcmp", "fbsd_memcmp", 1, 0, 4096, 8192, prep, rcmp), K("strcmp", "fbsd_strcmp", 1, 0, 4096, 8192, prep, rscmp),
  K("strspn", "fbsd_strspn", 1, 0, 4096, 8192, prep, rspn), K("memccpy", "fbsd_memccpy", 1, 1, 4096, 8192, prep, rccp),
  K("stpcpy", "fbsd_stpcpy", 1, 1, 4096, 8192, prep, rstp), K("strnlen", "fbsd_strnlen", 1, 0, 4096, 8192, prep, rsnl),
};
NK(KERNELS);
