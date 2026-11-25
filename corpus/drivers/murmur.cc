/* SPDX-License-Identifier: MIT */ // smhasher (public domain): MurmurHash3 x86_32 / x86_128 / x64_128, MurmurHash2 64A.
#include "harness.h"
#include "MurmurHash3.h"
#include "MurmurHash2.h"
static uint32_t o[4];
static void r1(long n) { MurmurHash3_x86_32(IN, (int)n, 1, o); SINK += o[0]; }
static void r2(long n) { MurmurHash3_x86_128(IN, (int)n, 1, o); SINK += o[0]; }
static void r3(long n) { MurmurHash3_x64_128(IN, (int)n, 1, o); SINK += o[0]; }
static void r4(long n) { SINK += MurmurHash64A(IN, (int)n, 1); }
const kernel KERNELS[] = {
  K("mm3_x86_32", "MurmurHash3_x86_32", 1, 0, 4096, 8192, 0, r1), K("mm3_x86_128", "MurmurHash3_x86_128", 1, 0, 4096, 8192, 0, r2),
  K("mm3_x64_128", "MurmurHash3_x64_128", 1, 0, 4096, 8192, 0, r3), K("mm2_64a", "MurmurHash64A", 1, 0, 4096, 8192, 0, r4),
};
NK(KERNELS);
