/* SPDX-License-Identifier: MIT */ // OpenBSD libc (ISC / BSD-3-Clause): C string functions from lib/libc/string (memchr, strlen, memset, strchr, strrchr, memrchr,
// strnlen, timingsafe_bcmp, timingsafe_memcmp, swab), compiled with -include obsd_cfg.h and renamed obsd_* at compile time.
#include "harness.h"
#include <stddef.h>
#include <sys/types.h>
void *obsd_memchr(const void *, int, size_t); size_t obsd_strlen(const char *); void *obsd_memset(void *, int, size_t);
char *obsd_strchr(const char *, int); char *obsd_strrchr(const char *, int); void *obsd_memrchr(const void *, int, size_t);
size_t obsd_strnlen(const char *, size_t); int obsd_timingsafe_bcmp(const void *, const void *, size_t);
int obsd_timingsafe_memcmp(const void *, const void *, size_t); void obsd_swab(const void *, void *, ssize_t);
static void prep(long n) {
  (void)n;
  for (int i = 0; i < 16384; i++) IN[i] = 'a' + i % 23, AUX[i] = IN[i];
}
// the target byte / terminator sits just after n bytes (memrchr: just before the last n bytes)
static void rmc(long n) { IN[n] = 0; SINK += (uintptr_t)obsd_memchr(IN, 0, 16384); IN[n] = 'a'; }
static void rsl(long n) { IN[n] = 0; SINK += obsd_strlen((char *)IN); IN[n] = 'a'; }
static void rms(long n) { SINK += (uintptr_t)obsd_memset(OUT, 7, n); }
static void rsc(long n) { IN[n] = 0; SINK += (uintptr_t)obsd_strchr((char *)IN, '!'); IN[n] = 'a'; }
static void rsr(long n) { IN[n] = 0; SINK += (uintptr_t)obsd_strrchr((char *)IN, '!'); IN[n] = 'a'; }
static void rmr(long n) { IN[16384 - n - 1] = 0; SINK += (uintptr_t)obsd_memrchr(IN, 0, 16384); IN[16384 - n - 1] = 'a'; }
static void rsnl(long n) { SINK += obsd_strnlen((char *)IN, n); }
static void rtb(long n) { SINK += obsd_timingsafe_bcmp(IN, AUX, n); }
static void rtm(long n) { SINK += obsd_timingsafe_memcmp(IN, AUX, n); }
static void rsw(long n) { obsd_swab(IN, OUT, n); SINK += OUT[0]; }
const kernel KERNELS[] = {
  K("memchr", "obsd_memchr", 1, 0, 4096, 8192, prep, rmc), K("strlen", "obsd_strlen", 1, 0, 4096, 8192, prep, rsl),
  K("memset", "obsd_memset", 0, 1, 4096, 8192, prep, rms), K("strchr", "obsd_strchr", 1, 0, 4096, 8192, prep, rsc),
  K("strrchr", "obsd_strrchr", 1, 0, 4096, 8192, prep, rsr), K("memrchr", "obsd_memrchr", 1, 0, 4096, 8192, prep, rmr),
  K("strnlen", "obsd_strnlen", 1, 0, 4096, 8192, prep, rsnl),
  K("timingsafe_bcmp", "obsd_timingsafe_bcmp", 1, 0, 4096, 8192, prep, rtb),
  K("timingsafe_memcmp", "obsd_timingsafe_memcmp", 1, 0, 4096, 8192, prep, rtm),
  K("swab", "obsd_swab", 1, 1, 4096, 8192, prep, rsw),
};
NK(KERNELS);
