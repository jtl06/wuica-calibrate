/* SPDX-License-Identifier: MIT */ // libjpeg-turbo (IJG AND BSD-3-Clause; the files used here are IJG-licensed libjpeg code): 8-bit C paths (no SIMD) of
// RGB->YCbCr and YCbCr->RGB color conversion, h2v1/h2v2 downsampling, plain and fancy h2v1 / fancy h2v2 upsampling and h2v1
// merged upsampling. The library's own module init functions (jinit_color_converter, jinit_downsampler, jinit_upsampler,
// jinit_color_deconverter, jinit_merged_upsampler) select the static row functions, with a minimal memory/error manager supplied
// here; the per-component method pointers are then called directly (one row per call, width set in run()).
#define JPEG_INTERNALS
#include "jinclude.h"
#include "jpeglib.h"
#include "jsamplecomp.h"
#include "jdsample.h"
#include "jdmerge.h"
#include "harness.h"
#include <stdio.h>
#include <stdlib.h>

static unsigned char pool[1 << 20] __attribute__((aligned(64)));
static size_t pool_used;
static void *my_alloc(j_common_ptr c, int id, size_t n) {
  (void)c, (void)id;
  void *p = pool + pool_used;
  pool_used += (n + 63) & ~(size_t)63;
  if (pool_used > sizeof pool) abort();
  return p;
}
static JSAMPARRAY my_sarray(j_common_ptr c, int id, JDIMENSION w, JDIMENSION rows) {
  JSAMPARRAY a = (JSAMPARRAY)my_alloc(c, id, rows * sizeof(JSAMPROW));
  for (JDIMENSION r = 0; r < rows; r++) a[r] = (JSAMPROW)my_alloc(c, id, w);
  return a;
}
static void my_exit(j_common_ptr c) {
  fprintf(stderr, "libjpeg error %d\n", c->err->msg_code);
  exit(4);
}
static void my_emit(j_common_ptr c, int l) { (void)c, (void)l; }
static struct jpeg_memory_mgr mem;
static struct jpeg_error_mgr err;

// the compress side's private downsampler (jcsample.c)
typedef void (*downsample1_ptr)(j_compress_ptr cinfo, jpeg_component_info *compptr, _JSAMPARRAY input_data,
                                _JSAMPARRAY output_data);
typedef struct {
  struct jpeg_downsampler pub;
  downsample1_ptr methods[MAX_COMPONENTS];
} my_downsampler_mirror;

static struct jpeg_compress_struct cA, cB;   // cA: 3 components 2x1,1x1,1x1 (h2v1); cB: 2x2,1x1,1x1 (h2v2)
static struct jpeg_decompress_struct dA, dB; // same sampling, decompress side
static struct jpeg_comp_master cmA, cmB;
static struct jpeg_decomp_master dmA, dmB;
static jpeg_component_info ciA[3], ciB[3], diA[3], diB[3];
static downsample1_ptr h2v1_down, h2v2_down;
static upsample1_ptr h2v1_up, h2v1_fancy, h2v2_fancy;
static void (*h2v1_merged)(j_decompress_ptr, JSAMPIMAGE, JDIMENSION, JSAMPARRAY);
static int inited;

static void setc(j_compress_ptr c, struct jpeg_comp_master *m, jpeg_component_info *ci, int v) {
  c->err = &err, c->mem = &mem, c->master = m, c->comp_info = ci;
  c->data_precision = 8, c->in_color_space = JCS_RGB, c->input_components = 3, c->jpeg_color_space = JCS_YCbCr;
  c->num_components = 3, c->max_h_samp_factor = 2, c->max_v_samp_factor = v;
  ci[0].h_samp_factor = 2, ci[0].v_samp_factor = v;
  for (int i = 1; i < 3; i++) ci[i].h_samp_factor = 1, ci[i].v_samp_factor = 1;
  for (int i = 0; i < 3; i++) ci[i].component_index = i;
}
static void setd(j_decompress_ptr d, struct jpeg_decomp_master *m, jpeg_component_info *ci, int v) {
  d->err = &err, d->mem = &mem, d->master = m, d->comp_info = ci;
  d->data_precision = 8, d->jpeg_color_space = JCS_YCbCr, d->out_color_space = JCS_RGB, d->num_components = 3;
  d->max_h_samp_factor = 2, d->max_v_samp_factor = v, d->min_DCT_scaled_size = DCTSIZE, d->output_width = 4096;
  ci[0].h_samp_factor = 2, ci[0].v_samp_factor = v;
  for (int i = 1; i < 3; i++) ci[i].h_samp_factor = 1, ci[i].v_samp_factor = 1;
  for (int i = 0; i < 3; i++)
    ci[i].component_index = i, ci[i].DCT_scaled_size = DCTSIZE, ci[i].component_needed = TRUE, ci[i].downsampled_width = 2048;
  // sample_range_limit, as jdmaster.c's prepare_range_limit_table builds it
  JSAMPLE *t = (JSAMPLE *)my_alloc((j_common_ptr)d, JPOOL_IMAGE, 5 * (MAXJSAMPLE + 1) + CENTERJSAMPLE) + (MAXJSAMPLE + 1);
  d->sample_range_limit = t;
  for (int i = -(MAXJSAMPLE + 1); i < 0; i++) t[i] = 0;
  for (int i = 0; i <= MAXJSAMPLE; i++) t[i] = (JSAMPLE)i;
  t += CENTERJSAMPLE;
  for (int i = CENTERJSAMPLE; i < 2 * (MAXJSAMPLE + 1); i++) t[i] = MAXJSAMPLE;
  for (int i = 0; i < 2 * (MAXJSAMPLE + 1) - CENTERJSAMPLE; i++) t[2 * (MAXJSAMPLE + 1) + i] = 0;
  for (int i = 0; i < CENTERJSAMPLE; i++) t[4 * (MAXJSAMPLE + 1) - CENTERJSAMPLE + i] = d->sample_range_limit[i];
}
static void init(void) {
  if (inited) return;
  inited = 1;
  mem.alloc_small = my_alloc, mem.alloc_large = my_alloc, mem.alloc_sarray = my_sarray;
  err.error_exit = my_exit, err.emit_message = my_emit;
  setc(&cA, &cmA, ciA, 1), setc(&cB, &cmB, ciB, 2), setd(&dA, &dmA, diA, 1), setd(&dB, &dmB, diB, 2);
  jinit_color_converter(&cA);
  cA.cconvert->start_pass(&cA);
  jinit_downsampler(&cA);
  h2v1_down = ((my_downsampler_mirror *)cA.downsample)->methods[1];
  jinit_downsampler(&cB);
  h2v2_down = ((my_downsampler_mirror *)cB.downsample)->methods[1];
  jinit_color_deconverter(&dA);
  dA.do_fancy_upsampling = TRUE;
  jinit_upsampler(&dA);
  h2v1_fancy = ((my_upsample_ptr)dA.upsample)->methods[1];
  dA.do_fancy_upsampling = FALSE;
  jinit_upsampler(&dA);
  h2v1_up = ((my_upsample_ptr)dA.upsample)->methods[1];
  dB.do_fancy_upsampling = TRUE;
  jinit_upsampler(&dB);
  h2v2_fancy = ((my_upsample_ptr)dB.upsample)->methods[1];
  jinit_merged_upsampler(&dA);
  h2v1_merged = ((my_merged_upsample_ptr)dA.upsample)->upmethod;
  if (!h2v1_down || !h2v2_down || !h2v1_up || !h2v1_fancy || !h2v2_fancy || !h2v1_merged || h2v1_up == h2v1_fancy ||
      h2v1_down == h2v2_down)
    __builtin_trap();
}

// row pointers: planes of up to 8 KiB in IN / OUT / AUX
static JSAMPROW r_in[3], r_in3[3], r_out[3], r_out2[2], *p_out2 = r_out2;
static JSAMPARRAY a_out[3];
static JSAMPARRAY img_in[3];
static JSAMPROW y_in[1], cb_in[1], cr_in[1];
static void prep(long n) {
  (void)n;
  init();
  r_in[0] = IN, r_in[1] = IN + 8192, r_in[2] = IN + 16384;
  r_in3[0] = IN, r_in3[1] = IN + 8192, r_in3[2] = IN + 16384; // context rows for h2v2 fancy: r_in3[1] is the current row
  r_out[0] = OUT, r_out[1] = OUT + 8192, r_out[2] = OUT + 16384;
  r_out2[0] = OUT, r_out2[1] = OUT + 8192;
  a_out[0] = &r_out[0], a_out[1] = &r_out[1], a_out[2] = &r_out[2];
  y_in[0] = IN, cb_in[0] = IN + 8192, cr_in[0] = IN + 12288;
  img_in[0] = y_in, img_in[1] = cb_in, img_in[2] = cr_in;
}
static void rgb_ycc(long n) {
  cA.image_width = (JDIMENSION)n;
  cA.cconvert->color_convert(&cA, r_in, a_out, 0, 1), SINK += OUT[n - 1];
}
static void ycc_rgb(long n) {
  dA.output_width = (JDIMENSION)n;
  dA.cconvert->color_convert(&dA, img_in, 0, r_out, 1), SINK += OUT[3 * n - 1];
}
static void down_h2v1(long n) {
  ciA[1].width_in_blocks = (JDIMENSION)(n / DCTSIZE), cA.image_width = (JDIMENSION)(2 * n);
  h2v1_down(&cA, &ciA[1], r_in, r_out), SINK += OUT[n - 1];
}
static void down_h2v2(long n) {
  ciB[1].width_in_blocks = (JDIMENSION)(n / DCTSIZE), cB.image_width = (JDIMENSION)(2 * n);
  h2v2_down(&cB, &ciB[1], r_in, r_out), SINK += OUT[n - 1];
}
static void up_h2v1(long n) {
  dA.output_width = (JDIMENSION)(2 * n);
  h2v1_up(&dA, &diA[1], r_in, &p_out2), SINK += OUT[2 * n - 1];
}
static void fancy_h2v1(long n) {
  diA[1].downsampled_width = (JDIMENSION)n;
  h2v1_fancy(&dA, &diA[1], r_in, &p_out2), SINK += OUT[2 * n - 1];
}
static void fancy_h2v2(long n) {
  diB[1].downsampled_width = (JDIMENSION)n;
  h2v2_fancy(&dB, &diB[1], r_in3 + 1, &p_out2), SINK += OUT[2 * n - 1] + OUT[8192 + 2 * n - 1];
}
static void merged_h2v1(long n) {
  dA.output_width = (JDIMENSION)(2 * n);
  h2v1_merged(&dA, img_in, 0, r_out), SINK += OUT[6 * n - 1];
}

const kernel KERNELS[] = {
  K("rgb_ycc", "rgb_ycc_convert", 3, 3, 512, 1024, prep, rgb_ycc),
  K("ycc_rgb", "ycc_rgb_convert", 3, 3, 1024, 2048, prep, ycc_rgb),
  K("down_h2v1", "h2v1_downsample", 2, 1, 2048, 4096, prep, down_h2v1),
  K("down_h2v2", "h2v2_downsample", 4, 1, 2048, 4096, prep, down_h2v2),
  K("up_h2v1", "h2v1_upsample", 1, 2, 2048, 4096, prep, up_h2v1),
  K("fancy_h2v1", "h2v1_fancy_upsample", 1, 2, 2048, 4096, prep, fancy_h2v1),
  K("fancy_h2v2", "h2v2_fancy_upsample", 3, 4, 1024, 2048, prep, fancy_h2v2),
  K("merged_h2v1", "h2v1_merged_upsample", 4, 6, 512, 1024, prep, merged_h2v1),
};
NK(KERNELS);
