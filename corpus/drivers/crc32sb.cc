/* SPDX-License-Identifier: MIT */ // stbrumme/crc32 (Zlib): CRC-32 variants from Crc32.cpp: bitwise (branch-free), half-byte table, byte table, two table-less
// byte variants, slicing-by-4, slicing-by-8, 4x unrolled slicing-by-8 and slicing-by-16 (the 16 KiB table: n2 = 4096).
#include "harness.h"
#include "Crc32.h"
static void prep(long n) { for (long i = 0; i < n; i++) IN[i] = (unsigned char)(i * 131u + (i >> 7)); }
#define R(fn, f) static void fn(long n) { SINK += f(IN, (size_t)n, 1); }
R(rb, crc32_bitwise) R(rh, crc32_halfbyte) R(r1, crc32_1byte) R(rt1, crc32_1byte_tableless) R(rt2, crc32_1byte_tableless2)
R(r4, crc32_4bytes) R(r8, crc32_8bytes) R(r48, crc32_4x8bytes) R(r16, crc32_16bytes)
const kernel KERNELS[] = {
  K("bitwise", "crc32_bitwise", 1, 0, 2048, 4096, prep, rb),
  K("halfbyte", "crc32_halfbyte", 1, 0, 4096, 8192, prep, rh),
  K("byte", "crc32_1byte", 1, 0, 4096, 8192, prep, r1),
  K("byte_tableless", "crc32_1byte_tableless", 1, 0, 4096, 8192, prep, rt1),
  K("byte_tableless2", "crc32_1byte_tableless2", 1, 0, 4096, 8192, prep, rt2),
  K("slice4", "crc32_4bytes", 1, 0, 4096, 8192, prep, r4),
  K("slice8", "crc32_8bytes", 1, 0, 4096, 8192, prep, r8),
  K("slice8x4", "crc32_4x8bytes", 1, 0, 4096, 8192, prep, r48),
  K("slice16", "crc32_16bytes", 1, 0, 2048, 4096, prep, r16),
};
NK(KERNELS);
