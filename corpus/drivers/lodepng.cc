/* SPDX-License-Identifier: MIT */ // LodePNG (Zlib): zlib Adler-32 (update_adler32), PNG chunk CRC-32 (slice-by-8 lodepng_crc32) and the PNG scanline filters:
// unfilterScanline (decoder: Sub, Up, Average, Paeth) and filterScanline (encoder: Sub, Paeth) with 4 bytes per pixel; the
// static functions of lodepng.cpp (included here) called directly. Scanline in IN, previous line in AUX, result in OUT.
#include "harness.h"
#include "lodepng.cpp"
static void prep(long n) {
  for (long i = 0; i < n; i++) IN[i] = (unsigned char)(i * 131u + (i >> 7)), AUX[i] = (unsigned char)(i * 29u + (i >> 5));
}
static void ad(long n) { SINK += update_adler32(1u, IN, (size_t)n); }
static void cr(long n) { SINK += lodepng_crc32(IN, (size_t)n); }
#define U(fn, t) static void fn(long n) { SINK += unfilterScanline(OUT, IN, AUX, 4, t, (size_t)n); }
#define F(fn, t) static void fn(long n) { filterScanline(OUT, IN, AUX, (size_t)n, 4, t); SINK += OUT[n - 1]; }
U(u1, 1) U(u2, 2) U(u3, 3) U(u4, 4) F(f1, 1) F(f4, 4)
const kernel KERNELS[] = {
  K("adler32", "update_adler32", 1, 0, 2048, 4096, prep, ad),
  K("crc32", "lodepng_crc32", 1, 0, 4096, 8192, prep, cr),
  K("unfilter_sub", "unfilterScanline", 1, 1, 3072, 6144, prep, u1),
  K("unfilter_up", "unfilterScanline", 1, 1, 3072, 6144, prep, u2),
  K("unfilter_avg", "unfilterScanline", 1, 1, 3072, 6144, prep, u3),
  K("unfilter_paeth", "unfilterScanline", 1, 1, 3072, 6144, prep, u4),
  K("filter_sub", "filterScanline", 1, 1, 3072, 6144, prep, f1),
  K("filter_paeth", "filterScanline", 1, 1, 3072, 6144, prep, f4),
};
NK(KERNELS);
