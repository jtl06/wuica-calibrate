/* SPDX-License-Identifier: MIT */ // cosmopolitan libc (ISC): x86-64 C string functions from libc/intrin and libc/str (memchr, strlen, memcmp, strchr, strcmp,
// memrchr, memmove, memset, strcpy, memchr16), built standalone with hand-written stand-ins for cosmopolitan's headers
// (cfg/cosmolibc) and renamed cosmo_* at compile time. SSE2 intrinsics / vector extensions in the baseline builds, AVX2 or VEX
// code in the -march=x86-64-v3 builds (memchr, memchr16 select AVX2 with #ifdef __AVX2__).
#include "harness.h"
#include <stddef.h>
#include <uchar.h>
void *cosmo_memchr(const void *, int, size_t); size_t cosmo_strlen(const char *); int cosmo_memcmp(const void *, const void *, size_t);
char *cosmo_strchr(const char *, int); int cosmo_strcmp(const char *, const char *); void *cosmo_memrchr(const void *, int, size_t);
void *cosmo_memmove(void *, const void *, size_t); void *cosmo_memset(void *, int, size_t); char *cosmo_strcpy(char *, const char *);
char16_t *cosmo_memchr16(const char16_t *, char16_t, size_t);
static void prep(long n) {
  (void)n;
  for (int i = 0; i < 16384; i++) IN[i] = 'a' + i % 23, AUX[i] = IN[i];
}
// the target byte / terminator sits just after n bytes (memrchr: just before the last n bytes)
static void rmc(long n) { IN[n] = 0; SINK += (uintptr_t)cosmo_memchr(IN, 0, 16384); IN[n] = 'a'; }
static void rsl(long n) { IN[n] = 0; SINK += cosmo_strlen((char *)IN); IN[n] = 'a'; }
static void rcmp(long n) { SINK += cosmo_memcmp(IN, AUX, n); }
static void rsc(long n) { IN[n] = 0; SINK += (uintptr_t)cosmo_strchr((char *)IN, '!'); IN[n] = 'a'; }
static void rscmp(long n) { IN[n] = AUX[n] = 0; SINK += cosmo_strcmp((char *)IN, (char *)AUX); IN[n] = AUX[n] = 'a'; }
static void rmr(long n) { IN[16384 - n - 1] = 0; SINK += (uintptr_t)cosmo_memrchr(IN, 0, 16384); IN[16384 - n - 1] = 'a'; }
static void rmv(long n) { SINK += (uintptr_t)cosmo_memmove(OUT, IN, n); } // OUT > IN: the backward 32-byte loop
static void rms(long n) { SINK += (uintptr_t)cosmo_memset(OUT, 7, n); }
static void rcpy(long n) { IN[n] = 0; SINK += (uintptr_t)cosmo_strcpy((char *)OUT, (char *)IN); IN[n] = 'a'; }
static void rm16(long n) { SINK += (uintptr_t)cosmo_memchr16((char16_t *)IN, 0x2121, n); } // not found: n units scanned
const kernel KERNELS[] = {
  K("memchr", "cosmo_memchr", 1, 0, 4096, 8192, prep, rmc), K("strlen", "cosmo_strlen", 1, 0, 4096, 8192, prep, rsl),
  K("memcmp", "cosmo_memcmp", 1, 0, 4096, 8192, prep, rcmp), K("strchr", "cosmo_strchr", 1, 0, 4096, 8192, prep, rsc),
  K("strcmp", "cosmo_strcmp", 1, 0, 4096, 8192, prep, rscmp), K("memrchr", "cosmo_memrchr", 1, 0, 4096, 8192, prep, rmr),
  K("memmove_bwd", "cosmo_memmove", 1, 1, 4096, 8192, prep, rmv), K("memset", "cosmo_memset", 0, 1, 4096, 8192, prep, rms),
  K("strcpy", "cosmo_strcpy", 1, 1, 4096, 8192, prep, rcpy), K("memchr16", "cosmo_memchr16", 2, 0, 2048, 4096, prep, rm16),
};
NK(KERNELS);
