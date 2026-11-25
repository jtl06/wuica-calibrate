/* SPDX-License-Identifier: BSD-2-Clause AND BSD-3-Clause */
// force-included (-include) into every bionic upstream string file: the FreeBSD/OpenBSD id and symbol macros are empty here,
// and GCC must not turn the loops into calls to glibc's memset/memcpy.
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("no-tree-loop-distribute-patterns")
#endif
#define __FBSDID(x)
#define DEF_STRONG(x)
#define DEF_WEAK(x)
