/* SPDX-License-Identifier: MIT */ // Android bionic (BSD-2/3-Clause): the upstream-derived C string functions bionic builds from libc/upstream-freebsd (wide-char:
// wcslen, wcschr, wcscmp, wcsrchr, wcsncmp, wcscpy, wmemchr, wmemcmp, wmemset) and libc/upstream-openbsd (strncmp), renamed
// bionic_* at compile time. wchar_t is 4 bytes: one unit = one wchar_t.
#include "harness.h"
#include <stddef.h>
#include <wchar.h>
size_t bionic_wcslen(const wchar_t *); wchar_t *bionic_wcschr(const wchar_t *, wchar_t); int bionic_wcscmp(const wchar_t *, const wchar_t *);
wchar_t *bionic_wcsrchr(const wchar_t *, wchar_t); int bionic_wcsncmp(const wchar_t *, const wchar_t *, size_t);
wchar_t *bionic_wcscpy(wchar_t *, const wchar_t *); wchar_t *bionic_wmemchr(const wchar_t *, wchar_t, size_t);
int bionic_wmemcmp(const wchar_t *, const wchar_t *, size_t); wchar_t *bionic_wmemset(wchar_t *, wchar_t, size_t);
int bionic_strncmp(const char *, const char *, size_t);
#define WI ((wchar_t *)IN)
#define WA ((wchar_t *)AUX)
#define WO ((wchar_t *)OUT)
static void prep(long n) {
  (void)n;
  for (int i = 0; i < 4096; i++) WI[i] = 0x41 + i % 23 + (i % 5) * 0x100, WA[i] = WI[i];
}
// the terminator / target sits just after n units (in IN and AUX), restored afterwards
static void rlen(long n) { wchar_t t = WI[n]; WI[n] = 0; SINK += bionic_wcslen(WI); WI[n] = t; }
static void rchr(long n) { wchar_t t = WI[n]; WI[n] = 0; SINK += (uintptr_t)bionic_wcschr(WI, 0x21); WI[n] = t; }
static void rcmp(long n) { wchar_t t = WI[n]; WI[n] = WA[n] = 0; SINK += bionic_wcscmp(WI, WA); WI[n] = WA[n] = t; }
static void rrchr(long n) { wchar_t t = WI[n]; WI[n] = 0; SINK += (uintptr_t)bionic_wcsrchr(WI, 0x21); WI[n] = t; }
static void rncmp(long n) { SINK += bionic_wcsncmp(WI, WA, n); }
static void rcpy(long n) { wchar_t t = WI[n]; WI[n] = 0; SINK += (uintptr_t)bionic_wcscpy(WO, WI); WI[n] = t; }
static void rmchr(long n) { SINK += (uintptr_t)bionic_wmemchr(WI, 0x21, n); }
static void rmcmp(long n) { SINK += bionic_wmemcmp(WI, WA, n); }
static void rmset(long n) { SINK += (uintptr_t)bionic_wmemset(WO, 0x263a, n); }
static void rsncmp(long n) { SINK += bionic_strncmp((char *)IN, (char *)AUX, n); } // bytes; no zero byte in the first n
static void prep8(long n) {
  (void)n;
  for (int i = 0; i < 16384; i++) IN[i] = 'a' + i % 23, AUX[i] = IN[i];
}
const kernel KERNELS[] = {
  K("wcslen", "bionic_wcslen", 4, 0, 1024, 2048, prep, rlen), K("wcschr", "bionic_wcschr", 4, 0, 1024, 2048, prep, rchr),
  K("wcscmp", "bionic_wcscmp", 4, 0, 1024, 2048, prep, rcmp), K("wcsrchr", "bionic_wcsrchr", 4, 0, 1024, 2048, prep, rrchr),
  K("wcsncmp", "bionic_wcsncmp", 4, 0, 1024, 2048, prep, rncmp), K("wcscpy", "bionic_wcscpy", 4, 4, 1024, 2048, prep, rcpy),
  K("wmemchr", "bionic_wmemchr", 4, 0, 1024, 2048, prep, rmchr), K("wmemcmp", "bionic_wmemcmp", 4, 0, 1024, 2048, prep, rmcmp),
  K("wmemset", "bionic_wmemset", 0, 4, 1024, 2048, prep, rmset), K("strncmp", "bionic_strncmp", 1, 0, 4096, 8192, prep8, rsncmp),
};
NK(KERNELS);
