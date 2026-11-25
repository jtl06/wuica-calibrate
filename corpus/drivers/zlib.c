/* SPDX-License-Identifier: MIT */ // zlib (zlib license): adler32_z, crc32_z (braided) from adler32.c / crc32.c.
#include "harness.h"
#include "zlib.h"
static void ra(long n) { SINK += adler32_z(1, IN, n); }
static void rc(long n) { SINK += crc32_z(0, IN, n); }
const kernel KERNELS[] = { K("adler32", "adler32_z", 1, 0, 4096, 8192, 0, ra), K("crc32", "crc32_z", 1, 0, 4096, 8192, 0, rc) };
NK(KERNELS);
