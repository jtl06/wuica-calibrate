/* SPDX-License-Identifier: MIT */ // libpng (libpng-2.0): read-side row unfilter functions, the C ones of pngrutil.c and the SSE2 ones of
// intel/filter_sse2_intrinsics.c (all static: both files are included here; the rest of libpng is compiled as library objects and
// zlib is stubbed out below, since nothing measured touches it). Each kernel unfilters one row of n bytes in place (row = OUT,
// previous row = IN, or AUX = zeros for Paeth, so that its predictor choice is constant).
#include "pngrutil.c"
#include "intel/filter_sse2_intrinsics.c"
#include "harness.h"

// zlib stubs (the link line has no -lz; unreachable from the kernels)
int inflate(z_streamp s, int f) { (void)s, (void)f; return Z_STREAM_ERROR; }
int inflateEnd(z_streamp s) { (void)s; return Z_STREAM_ERROR; }
int inflateReset(z_streamp s) { (void)s; return Z_STREAM_ERROR; }
int inflateReset2(z_streamp s, int w) { (void)s, (void)w; return Z_STREAM_ERROR; }
int inflateInit2_(z_streamp s, int w, const char *v, int z) { (void)s, (void)w, (void)v, (void)z; return Z_STREAM_ERROR; }
int deflate(z_streamp s, int f) { (void)s, (void)f; return Z_STREAM_ERROR; }
int deflateEnd(z_streamp s) { (void)s; return Z_STREAM_ERROR; }
int deflateReset(z_streamp s) { (void)s; return Z_STREAM_ERROR; }
int deflateInit2_(z_streamp s, int l, int m, int w, int ml, int st, const char *v, int z) {
  (void)s, (void)l, (void)m, (void)w, (void)ml, (void)st, (void)v, (void)z;
  return Z_STREAM_ERROR;
}
uLong crc32(uLong c, const Bytef *b, uInt n) { (void)b, (void)n; return c; }

static png_row_info ri;
static void prep(long n) {
  for (long i = 0; i < n; i++) AUX[i] = 0;
}
#define F(nm, fn, bpp, prev)                                                                                               \
  static void nm(long n) {                                                                                                 \
    ri.rowbytes = (size_t)n, ri.pixel_depth = 8 * (bpp), ri.width = (png_uint_32)(n / (bpp));                            \
    fn(&ri, OUT, prev);                                                                                                    \
    SINK += OUT[n - 1];                                                                                                    \
  }
F(c_sub1, png_read_filter_row_sub, 1, IN) F(c_up, png_read_filter_row_up, 4, IN)
F(c_avg4, png_read_filter_row_avg, 4, IN)
F(c_paeth1, png_read_filter_row_paeth_1byte_pixel, 1, AUX) F(c_paeth4, png_read_filter_row_paeth_multibyte_pixel, 4, AUX)
F(s_sub3, png_read_filter_row_sub3_sse2, 3, IN) 
F(s_avg3, png_read_filter_row_avg3_sse2, 3, IN) F(s_avg4, png_read_filter_row_avg4_sse2, 4, IN)
F(s_paeth3, png_read_filter_row_paeth3_sse2, 3, IN) F(s_paeth4, png_read_filter_row_paeth4_sse2, 4, IN)

#define KK(nm, sym) K(#nm, sym, 1, 1, 3072, 6144, prep, nm)
const kernel KERNELS[] = {
  KK(c_sub1, "png_read_filter_row_sub"), KK(c_up, "png_read_filter_row_up"),
  KK(c_avg4, "png_read_filter_row_avg"),
  KK(c_paeth1, "png_read_filter_row_paeth_1byte_pixel"), KK(c_paeth4, "png_read_filter_row_paeth_multibyte_pixel"),
  KK(s_sub3, "png_read_filter_row_sub3_sse2"),
  KK(s_avg3, "png_read_filter_row_avg3_sse2"), KK(s_avg4, "png_read_filter_row_avg4_sse2"),
  KK(s_paeth3, "png_read_filter_row_paeth3_sse2"), KK(s_paeth4, "png_read_filter_row_paeth4_sse2"),
};
NK(KERNELS);
