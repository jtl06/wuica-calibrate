/* SPDX-License-Identifier: MIT */ // miniz (MIT): mz_adler32 (8-byte unrolled) and mz_crc32 (byte table, 4-byte unrolled) from miniz.c. tdefl/tinfl dropped:
// their state (hash tables, dictionary) is far beyond the L1-resident budget.
#include "harness.h"
#include "miniz.h"
static void prep(long n) { for (long i = 0; i < n; i++) IN[i] = (unsigned char)(i * 131u + (i >> 7)); }
static void ad(long n) { SINK += mz_adler32(1, IN, (size_t)n); }
static void cr(long n) { SINK += mz_crc32(0, IN, (size_t)n); }
const kernel KERNELS[] = {
  K("adler32", "mz_adler32", 1, 0, 2048, 4096, prep, ad),
  K("crc32", "mz_crc32", 1, 0, 4096, 8192, prep, cr),
};
NK(KERNELS);
