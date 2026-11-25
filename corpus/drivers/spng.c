/* SPDX-License-Identifier: MIT */ // libspng (BSD-2-Clause): scanline (de)filters of spng.c: the generic C loops (defilter_scanline for bytes-per-pixel 1/2,
// defilter_up, the encoder's filter_scanline and filter_sum) and the SSE2 Paeth defilter for 4 bytes per pixel (derived from libpng's; the
// libpng-derived sub/avg ones are left out, they duplicate the libpng driver's s_sub3 / s_avg4).
// spng.c is included here (the functions are static); zlib is stubbed out below (never reached). Defiltering is in place on OUT;
// the previous row is IN, or AUX = zeros for the C Paeth loops, so that the predictor choice is constant.
#include "spng/spng.c" // (the path keeps this file, drivers/spng.c, from including itself)
#include "harness.h"

// zlib stubs (the link line has no -lz)
#define ZSTUB(ret, nm, ...)                                                                                                  \
  ret nm(__VA_ARGS__) { __builtin_trap(); }
ZSTUB(int, inflate, z_streamp s, int f)
ZSTUB(int, inflateEnd, z_streamp s)
ZSTUB(int, inflateReset, z_streamp s)
ZSTUB(int, inflateInit2_, z_streamp s, int w, const char *v, int z)
ZSTUB(int, inflateValidate, z_streamp s, int c)
ZSTUB(int, deflate, z_streamp s, int f)
ZSTUB(int, deflateEnd, z_streamp s)
ZSTUB(int, deflateInit2_, z_streamp s, int l, int m, int w, int ml, int st, const char *v, int z)
ZSTUB(uLong, deflateBound, z_streamp s, uLong n)
ZSTUB(uLong, crc32, uLong c, const Bytef *b, uInt n)
ZSTUB(uLong, adler32, uLong a, const Bytef *b, uInt n)
ZSTUB(const char *, zlibVersion, void)

#define ZERO AUX
static void prep(long n) {
  for (long i = 0; i < n + 64; i++) ZERO[i] = 0;
}
static void d_up(long n) { defilter_up((size_t)n, OUT, IN), SINK += OUT[n - 1]; }
static void d_sub2(long n) { defilter_scanline(IN, OUT, (size_t)n + 1, 2, SPNG_FILTER_SUB), SINK += OUT[n - 1]; }
static void d_avg1(long n) { defilter_scanline(IN, OUT, (size_t)n + 1, 1, SPNG_FILTER_AVERAGE), SINK += OUT[n - 1]; }
static void d_paeth2(long n) { defilter_scanline(ZERO, OUT, (size_t)n + 1, 2, SPNG_FILTER_PAETH), SINK += OUT[n - 1]; }
static void s_paeth4(long n) { defilter_paeth4((size_t)n, OUT, IN), SINK += OUT[n - 1]; }
static void f_paeth4(long n) { filter_scanline(OUT, ZERO, IN, (size_t)n + 1, 4, SPNG_FILTER_PAETH), SINK += OUT[n - 1]; }
static void f_sum_avg4(long n) { SINK += (uint32_t)filter_sum(IN + 8192, IN, (size_t)n, 4, SPNG_FILTER_AVERAGE); }

const kernel KERNELS[] = {
  K("defilter_up", "", 1, 1, 3072, 6144, prep, d_up),
  K("defilter_sub2", "", 1, 1, 3072, 6144, prep, d_sub2),
  K("defilter_avg1", "", 1, 1, 3072, 6144, prep, d_avg1),
  K("defilter_paeth2", "", 1, 1, 3072, 6144, prep, d_paeth2),
  K("s_defilter_paeth4", "defilter_paeth4", 1, 1, 3072, 6144, prep, s_paeth4),
  K("filter_paeth4", "", 1, 1, 3072, 6144, prep, f_paeth4),
  K("filter_sum_avg4", "", 2, 0, 3072, 6144, prep, f_sum_avg4),
};
NK(KERNELS);
