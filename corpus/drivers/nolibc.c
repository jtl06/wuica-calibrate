/* SPDX-License-Identifier: MIT */ // Linux nolibc (LGPL-2.1 OR MIT, used under MIT; tools/include/nolibc/string.h, header-only): the generic C memset (byte
// stores kept scalar by an empty asm), memmove (one loop for both directions, stepping pos by dir), strncpy (stores every byte
// and advances src only on a non-NUL) and strlcpy (indexed copy that stops at the NUL). x86 nolibc builds use rep movsb/stosb
// versions of memset/memmove; these C ones are the fallbacks for other architectures. nolibc.h, arch.h and std.h are kept out
// (they bring _start and syscalls); every function is renamed nl_* before the include. memcmp, memchr, strlen, strnlen, strcmp,
// strncmp, strrchr and strchr are the same byte loops as other libcs here; memcpy is the same byte copy as PDCLib's.
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("no-tree-loop-distribute-patterns") // keep GCC from turning the copy loops into memcpy/memset calls
#endif
#include "harness.h"
#include <stddef.h>
// string.h's strlen() macro expands to a plain strlen() call (only inside static functions the driver never uses)
size_t strlen(const char *);
#define _NOLIBC_H
#define _NOLIBC_ARCH_H
#define _NOLIBC_STD_H
#define memcmp nl_memcmp
#define memmove nl_memmove
#define memcpy nl_memcpy
#define memset nl_memset
#define memchr nl_memchr
#define strchr nl_strchr
#define strcmp nl_strcmp
#define strcpy nl_strcpy
#define strlen nl_strlen
#define strnlen nl_strnlen
#define strdup nl_strdup
#define strndup nl_strndup
#define strlcat nl_strlcat
#define strlcpy nl_strlcpy
#define strncat nl_strncat
#define strncmp nl_strncmp
#define strncpy nl_strncpy
#define strrchr nl_strrchr
#define strstr nl_strstr
#define tolower nl_tolower
#define toupper nl_toupper
#define malloc nl_malloc
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "nolibc/string.h"
#pragma GCC diagnostic pop
// the weak memset/memmove are never inlined: the run functions call them directly
NOINLINE char *k_strncpy(char *d, const char *s, size_t n) { return nl_strncpy(d, s, n); }
NOINLINE size_t k_strlcpy(char *d, const char *s, size_t n) { return nl_strlcpy(d, s, n); }
static void prep(long n) {
  (void)n;
  for (int i = 0; i < 16384; i++) IN[i] = 'a' + i % 23, AUX[i] = IN[i];
}
static void rms(long n) { SINK += (uintptr_t)nl_memset(OUT, 7, n); }
static void rmm(long n) { SINK += (uintptr_t)nl_memmove(OUT, AUX, n); } // dest below src: dir = +1
static void rnc(long n) { SINK += (uintptr_t)k_strncpy((char *)OUT, (char *)IN, n); } // no NUL within n
// the size is not a constant, so GCC does not make a constprop clone of k_strlcpy
static void rlc(long n) { IN[n] = 0; SINK += k_strlcpy((char *)OUT, (char *)IN, n + 64); IN[n] = 'a'; }
const kernel KERNELS[] = {
  K("memset", "nl_memset", 0, 1, 4096, 8192, prep, rms),
  K("memmove", "nl_memmove", 1, 1, 4096, 8192, prep, rmm),
  K("strncpy", "k_strncpy", 1, 1, 4096, 8192, prep, rnc),
  K("strlcpy", "k_strlcpy", 1, 1, 4096, 8192, prep, rlc),
};
NK(KERNELS);
