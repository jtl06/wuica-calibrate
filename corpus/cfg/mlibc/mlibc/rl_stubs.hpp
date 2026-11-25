/* SPDX-License-Identifier: MIT */
// Hand-written stand-ins for the mlibc internals string.cpp refers to (locale, collation, strtofp/strtol templates, frg::min).
// They are only reached from functions the driver never calls (strcoll, strxfrm, wcsto*, strerror_r); they let string.cpp
// compile and link on its own.
#pragma once
#include <stddef.h>
#include <stdint.h>
#define _NL_COLLATE_NRULES 0
namespace frg {
template <typename T> T min(T a, T b) { return a < b ? a : b; }
} // namespace frg
namespace mlibc {
struct locale_value { uint32_t asUint32() const { return 0; } };
struct locale_collate { locale_value get(int) const { return {}; } };
struct localeinfo { locale_collate collate; };
inline localeinfo *getActiveLocale() { static localeinfo l; return &l; }
template <typename C> int strcoll(const C *, const C *, const localeinfo *) { return 0; }
template <typename C> struct coll_context { static coll_context from_localeinfo(const localeinfo *) { return {}; } };
template <typename C, typename U> size_t do_xfrm(const U *, C *, size_t, coll_context<C>) { return 0; }
inline char *stpncpy(char *d, const char *, size_t) { return d; }
inline wchar_t *wcpncpy(wchar_t *d, const wchar_t *, size_t) { return d; }
inline size_t strlcpy(char *, const char *, size_t) { return 0; }
template <typename T, typename C> T strtofp(const C *, C **, const localeinfo *) { return 0; }
template <typename T, typename C> T stringToInteger(const C *, C **, int) { return 0; }
} // namespace mlibc
