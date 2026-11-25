/* SPDX-License-Identifier: MIT */ // musl (MIT): C string functions from src/string/ (memchr, strlen, strchrnul, memcmp, memset, memcpy, memrchr), renamed
// musl_* at compile time.
#include "harness.h"
#include <stddef.h>
void *musl_memchr(const void *, int, size_t); size_t musl_strlen(const char *); char *musl_strchrnul(const char *, int);
int musl_memcmp(const void *, const void *, size_t); void *musl_memset(void *, int, size_t); void *musl_memcpy(void *, const void *, size_t);
void *musl_memrchr(const void *, int, size_t);
static void prep(long n) {
  (void)n;
  for (int i = 0; i < 16384; i++) IN[i] = 'a' + i % 23, AUX[i] = IN[i];
}
// the target byte / terminator sits just after n bytes
static void rmc(long n) { IN[n] = 0; SINK += (uintptr_t)musl_memchr(IN, 0, 16384); IN[n] = 'a'; }
static void rsl(long n) { IN[n] = 0; SINK += musl_strlen((char *)IN); IN[n] = 'a'; }
static void rsc(long n) { IN[n] = 0; SINK += (uintptr_t)musl_strchrnul((char *)IN, '!'); IN[n] = 'a'; }
static void rcmp(long n) { SINK += musl_memcmp(IN, AUX, n); }
static void rms(long n) { SINK += (uintptr_t)musl_memset(OUT, 7, n); }
static void rmcp(long n) { SINK += (uintptr_t)musl_memcpy(OUT, IN, n); }
static void rmr(long n) { IN[16384 - n - 1] = 0; SINK += (uintptr_t)musl_memrchr(IN, 0, 16384); IN[16384 - n - 1] = 'a'; }
const kernel KERNELS[] = {
  K("memchr", "musl_memchr", 1, 0, 4096, 8192, prep, rmc), K("strlen", "musl_strlen", 1, 0, 4096, 8192, prep, rsl),
  K("strchrnul", "musl_strchrnul", 1, 0, 4096, 8192, prep, rsc), K("memcmp", "musl_memcmp", 1, 0, 4096, 8192, prep, rcmp),
  K("memset", "musl_memset", 0, 1, 4096, 8192, prep, rms), K("memcpy", "musl_memcpy", 1, 1, 4096, 8192, prep, rmcp),
  K("memrchr", "musl_memrchr", 1, 0, 4096, 8192, prep, rmr),
};
NK(KERNELS);
