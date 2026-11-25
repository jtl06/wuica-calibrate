/* SPDX-License-Identifier: MIT */
// Forced include for the mlibc sources and driver: keep GCC from turning the copy/fill loops into memcpy/memset calls
// (glibc's dispatched versions). Clang does not do this under -fno-builtin.
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("no-tree-loop-distribute-patterns")
#endif
