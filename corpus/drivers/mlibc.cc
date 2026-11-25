/* SPDX-License-Identifier: MIT */ // mlibc (MIT; options/internal/generic/essential.cpp and options/ansi/generic/string.cpp, C++): memcpy and memset (eight
// 64-bit loads/stores per iteration), and the three-way byte/wide compares memcmp, strcmp (__mlibc_strcmp_default) and
// wmemcmp (a < and a > test per element), renamed mlibc_* at compile time. Its memchr, strchr, strcpy and wcs* copies are the
// same byte/word loops as other libcs here; memmove's backward loop is PDCLib's; strrchr and wcsrchr scan twice (strlen
// first); strspn/strcspn/strpbrk call strchr per character.
#include "harness.h"
#include <stddef.h>
extern "C" {
void *mlibc_memcpy(void *__restrict, const void *__restrict, size_t);
void *mlibc_memset(void *, int, size_t);
int mlibc_memcmp(const void *, const void *, size_t);
int mlibc_strcmp(const char *, const char *);
int mlibc_wmemcmp(const wchar_t *, const wchar_t *, size_t);
}
// memcpy's loop is in the anonymous-namespace forward_copy(), which GCC (and clang at -O2) keeps out of line
#ifdef __clang__
#define MEMCPY_SYM "mlibc_memcpy"
#else
#define MEMCPY_SYM "_ZN12_GLOBAL__N_1L12forward_copyEPvPKvm"
#endif
static void prep(long n) {
  (void)n;
  for (int i = 0; i < 16384; i++) IN[i] = 'a' + i % 23, AUX[i] = IN[i];
}
static void rmc(long n) { SINK += (uintptr_t)mlibc_memcpy(OUT, IN, n); }
static void rms(long n) { SINK += (uintptr_t)mlibc_memset(OUT, 7, n); }
static void rcmp(long n) { SINK += mlibc_memcmp(IN, AUX, n); }
static void rscmp(long n) {
  IN[n] = 0, AUX[n] = 0;
  SINK += mlibc_strcmp((char *)IN, (char *)AUX);
  IN[n] = AUX[n] = 'a';
}
static void rwcmp(long n) { SINK += mlibc_wmemcmp((wchar_t *)IN, (wchar_t *)AUX, n); }
const kernel KERNELS[] = {
  K("memcpy", MEMCPY_SYM, 1, 1, 2048, 4096, prep, rmc),
  K("memset", "mlibc_memset", 0, 1, 2048, 4096, prep, rms),
  K("memcmp", "mlibc_memcmp", 1, 0, 4096, 8192, prep, rcmp),
  K("strcmp", "__mlibc_strcmp_default", 1, 0, 4096, 8192, prep, rscmp),
  K("wmemcmp", "mlibc_wmemcmp", 4, 0, 1024, 2048, prep, rwcmp),
};
NK(KERNELS);
