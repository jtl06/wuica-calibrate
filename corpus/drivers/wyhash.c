/* SPDX-License-Identifier: MIT */ // wyhash (Unlicense): wyhash() of a buffer, header-only; the loop is the 48-byte block loop inlined into k_wyhash.
#include "harness.h"
#include "wyhash.h"
NOINLINE uint64_t k_wyhash(const void *p, size_t n) { return wyhash(p, n, 1, _wyp); }
static void r(long n) { SINK += k_wyhash(IN, n); }
const kernel KERNELS[] = { K("wyhash", "k_wyhash", 1, 0, 6144, 12288, 0, r) };
NK(KERNELS);
