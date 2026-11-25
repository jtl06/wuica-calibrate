/* SPDX-License-Identifier: Apache-2.0 */
// Forced include for the Zephyr minimal-libc sources and driver: keep GCC from turning the fill/copy loops into memset/memcpy
// calls (glibc's dispatched versions). Clang does not do this under -fno-builtin.
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("no-tree-loop-distribute-patterns")
#endif
