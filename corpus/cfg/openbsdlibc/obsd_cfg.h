/* SPDX-License-Identifier: BSD-3-Clause AND ISC */
// force-included (-include) into every OpenBSD libc string file: OpenBSD's libc-internal symbol macros are empty here, and GCC
// must not turn the byte loops into calls to glibc's memset/memcpy.
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("no-tree-loop-distribute-patterns")
#endif
#define DEF_STRONG(x)
#define DEF_WEAK(x)
#define DEF_BUILTIN(x)
#define __weak_alias(a, b)
