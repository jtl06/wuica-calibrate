/* SPDX-License-Identifier: MIT */ // PDCLib (CC0-1.0, functions/string): the plain byte-at-a-time memcpy, memset, memmove (backward path) and strcpy, renamed
// pdclib_* at compile time. Its memchr, strlen, strchr, memcmp, strcmp, strncmp are the same byte loops as OpenBSD's / musl's
// already in the set, and strrchr / strncat / strxfrm run two loops, so they are left out.
#include "harness.h"
#include <stddef.h>
void *pdclib_memcpy(void *restrict, const void *restrict, size_t);
void *pdclib_memset(void *, int, size_t);
void *pdclib_memmove(void *, const void *, size_t);
char *pdclib_strcpy(char *restrict, const char *restrict);
static void prep(long n) {
  (void)n;
  for (int i = 0; i < 16384; i++) IN[i] = 'a' + i % 23;
}
static void rmc(long n) { SINK += (uintptr_t)pdclib_memcpy(OUT, IN, n); }
static void rms(long n) { SINK += (uintptr_t)pdclib_memset(OUT, 7, n); }
static void rmm(long n) { SINK += (uintptr_t)pdclib_memmove(OUT, IN, n); } // dest above src: the backward byte loop
static void rsc(long n) { IN[n] = 0; SINK += (uintptr_t)pdclib_strcpy((char *)OUT, (char *)IN); IN[n] = 'a'; }
const kernel KERNELS[] = {
  K("memcpy", "pdclib_memcpy", 1, 1, 4096, 8192, prep, rmc),
  K("memset", "pdclib_memset", 0, 1, 4096, 8192, prep, rms),
  K("memmove_bwd", "pdclib_memmove", 1, 1, 4096, 8192, prep, rmm),
  K("strcpy", "pdclib_strcpy", 1, 1, 4096, 8192, prep, rsc),
};
NK(KERNELS);
