/* SPDX-License-Identifier: CC0-1.0 */
// Forced include for the PDCLib sources and driver: keep GCC from turning the byte loops into memcpy/memset calls
// (glibc's dispatched versions). Clang does not do this under -fno-builtin.
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("no-tree-loop-distribute-patterns")
#endif
