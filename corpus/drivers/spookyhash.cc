/* SPDX-License-Identifier: MIT */ // SpookyHash V2 (public domain, Bob Jenkins; bobjen/spookyhash, cplus/SpookyV2.cpp): Hash128 of a buffer and the streaming
// Init/Update/Final path. Both loops are the 96-byte Mix block loop (12 64-bit lanes, unaligned reads allowed), Hash128 with
// the state in registers, Update with the state in the object. Inputs of 192 bytes and more take the block path (Short()
// below that); n is a multiple of 96 at every size pair.
#include "harness.h"
#include "SpookyV2.h"
static void rh(long n) { uint64 a = 1, b = 2; SpookyHash::Hash128(IN, (size_t)n, &a, &b); SINK += a ^ b; }
static void ru(long n) { SpookyHash s; s.Init(1, 2); s.Update(IN, (size_t)n); uint64 a, b; s.Final(&a, &b); SINK += a ^ b; }
const kernel KERNELS[] = {
  K("hash128", "_ZN10SpookyHash7Hash128EPKvmPmS2_", 1, 0, 6144, 12288, 0, rh),
  K("update", "_ZN10SpookyHash6UpdateEPKvm", 1, 0, 6144, 12288, 0, ru),
};
NK(KERNELS);
