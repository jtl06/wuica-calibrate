/* SPDX-License-Identifier: MIT */ // Zephyr minimal libc (Apache-2.0, lib/libc/minimal/source/string): memset (8-byte word fill after alignment), strncasecmp
// (with the minimal libc's inline tolower) and strncpy (bounded byte copy), renamed zephyr_* at compile time. Its word-copy
// memcpy matches FreeBSD's bcopy loop and its memchr is OpenBSD's, both already in the set; strlen, strchr, strrchr, strcmp,
// strncmp, memcmp and memmove are the same byte loops as other libcs here; strspn/strcspn call strchr per character.
#include "harness.h"
#include <stddef.h>
void *zephyr_memset(void *, int, size_t);
int zephyr_strncasecmp(const char *, const char *, size_t);
char *zephyr_strncpy(char *restrict, const char *restrict, size_t);
static void prep(long n) {
  (void)n;
  for (int i = 0; i < 16384; i++) IN[i] = 'a' + i % 26, AUX[i] = 'A' + i % 26; // same letters, other case
}
static void rms(long n) { SINK += (uintptr_t)zephyr_memset(OUT, 7, n); }
static void rcc(long n) { SINK += zephyr_strncasecmp((char *)IN, (char *)AUX, n); }
static void rnc(long n) { SINK += (uintptr_t)zephyr_strncpy((char *)OUT, (char *)IN, n); } // no NUL within n: no padding
const kernel KERNELS[] = {
  K("memset", "zephyr_memset", 0, 1, 4096, 8192, prep, rms),
  K("strncasecmp", "zephyr_strncasecmp", 1, 0, 4096, 8192, prep, rcc),
  K("strncpy", "zephyr_strncpy", 1, 1, 4096, 8192, prep, rnc),
};
NK(KERNELS);
