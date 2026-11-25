/* SPDX-License-Identifier: BSD-2-Clause */
/* hand-written stub of the generated aom_dsp_rtcd.h for the hold-out driver: prototypes of the functions the driver and the
 * compiled aom_dsp files use; no run-time CPU dispatch (CONFIG_RUNTIME_CPU_DETECT 0, every function called by its name). */
#ifndef AOM_DSP_RTCD_H_
#define AOM_DSP_RTCD_H_
#include <stddef.h>
#include "config/aom_config.h"
#include "aom/aom_integer.h"
#include "aom_dsp/aom_dsp_common.h"
#include "av1/common/convolve.h"
#ifdef __cplusplus
extern "C" {
#endif
int64_t aom_sse_c(const uint8_t *a, int a_stride, const uint8_t *b, int b_stride, int width, int height);
int64_t aom_sse_avx2(const uint8_t *a, int a_stride, const uint8_t *b, int b_stride, int width, int height);
int64_t aom_highbd_sse_c(const uint8_t *a8, int a_stride, const uint8_t *b8, int b_stride, int width, int height);
int64_t aom_highbd_sse_avx2(const uint8_t *a8, int a_stride, const uint8_t *b8, int b_stride, int width, int height);
uint64_t aom_sum_squares_2d_i16_c(const int16_t *src, int stride, int width, int height);
uint64_t aom_sum_squares_2d_i16_sse2(const int16_t *src, int stride, int width, int height);
uint64_t aom_sum_squares_2d_i16_avx2(const int16_t *src, int stride, int width, int height);
uint64_t aom_sum_squares_2d_i16_4x4_sse2(const int16_t *src, int stride);
uint64_t aom_sum_squares_2d_i16_4xn_sse2(const int16_t *src, int stride, int height);
uint64_t aom_sum_squares_2d_i16_nxn_sse2(const int16_t *src, int stride, int width, int height);
uint64_t aom_sum_sse_2d_i16_c(const int16_t *src, int src_stride, int width, int height, int *sum);
uint64_t aom_sum_sse_2d_i16_sse2(const int16_t *src, int src_stride, int width, int height, int *sum);
uint64_t aom_sum_sse_2d_i16_avx2(const int16_t *src, int src_stride, int width, int height, int *sum);
uint64_t aom_sum_sse_2d_i16_4x4_sse2(const int16_t *src, int stride, int *sum);
uint64_t aom_sum_sse_2d_i16_4xn_sse2(const int16_t *src, int stride, int height, int *sum);
uint64_t aom_sum_sse_2d_i16_nxn_sse2(const int16_t *src, int stride, int width, int height, int *sum);
uint64_t aom_sum_squares_i16_c(const int16_t *src, uint32_t N);
uint64_t aom_sum_squares_i16_sse2(const int16_t *src, uint32_t N);
uint64_t aom_var_2d_u8_c(uint8_t *src, int src_stride, int width, int height);
uint64_t aom_var_2d_u8_sse2(uint8_t *src, int src_stride, int width, int height);
uint64_t aom_var_2d_u8_avx2(uint8_t *src, int src_stride, int width, int height);
uint64_t aom_var_2d_u16_c(uint8_t *src, int src_stride, int width, int height);
uint64_t aom_var_2d_u16_sse2(uint8_t *src, int src_stride, int width, int height);
uint64_t aom_var_2d_u16_avx2(uint8_t *src, int src_stride, int width, int height);
void aom_blend_a64_mask_c(uint8_t *dst, uint32_t dst_stride, const uint8_t *src0, uint32_t src0_stride,
                          const uint8_t *src1, uint32_t src1_stride, const uint8_t *mask, uint32_t mask_stride, int w,
                          int h, int subw, int subh);
void aom_blend_a64_mask_sse4_1(uint8_t *dst, uint32_t dst_stride, const uint8_t *src0, uint32_t src0_stride,
                               const uint8_t *src1, uint32_t src1_stride, const uint8_t *mask, uint32_t mask_stride,
                               int w, int h, int subw, int subh);
void aom_blend_a64_mask_avx2(uint8_t *dst, uint32_t dst_stride, const uint8_t *src0, uint32_t src0_stride,
                             const uint8_t *src1, uint32_t src1_stride, const uint8_t *mask, uint32_t mask_stride, int w,
                             int h, int subw, int subh);
void aom_highbd_blend_a64_mask_c(uint8_t *dst, uint32_t dst_stride, const uint8_t *src0, uint32_t src0_stride,
                                 const uint8_t *src1, uint32_t src1_stride, const uint8_t *mask, uint32_t mask_stride,
                                 int w, int h, int subw, int subh, int bd);
void aom_highbd_blend_a64_mask_sse4_1(uint8_t *dst, uint32_t dst_stride, const uint8_t *src0, uint32_t src0_stride,
                                      const uint8_t *src1, uint32_t src1_stride, const uint8_t *mask,
                                      uint32_t mask_stride, int w, int h, int subw, int subh, int bd);
void aom_lowbd_blend_a64_d16_mask_c(uint8_t *dst, uint32_t dst_stride, const CONV_BUF_TYPE *src0, uint32_t src0_stride,
                                    const CONV_BUF_TYPE *src1, uint32_t src1_stride, const uint8_t *mask,
                                    uint32_t mask_stride, int w, int h, int subw, int subh,
                                    ConvolveParams *conv_params);
void aom_lowbd_blend_a64_d16_mask_sse4_1(uint8_t *dst, uint32_t dst_stride, const CONV_BUF_TYPE *src0,
                                         uint32_t src0_stride, const CONV_BUF_TYPE *src1, uint32_t src1_stride,
                                         const uint8_t *mask, uint32_t mask_stride, int w, int h, int subw, int subh,
                                         ConvolveParams *conv_params);
void aom_lowbd_blend_a64_d16_mask_avx2(uint8_t *dst, uint32_t dst_stride, const CONV_BUF_TYPE *src0,
                                       uint32_t src0_stride, const CONV_BUF_TYPE *src1, uint32_t src1_stride,
                                       const uint8_t *mask, uint32_t mask_stride, int w, int h, int subw, int subh,
                                       ConvolveParams *conv_params);
void aom_highbd_blend_a64_d16_mask_c(uint8_t *dst, uint32_t dst_stride, const CONV_BUF_TYPE *src0, uint32_t src0_stride,
                                     const CONV_BUF_TYPE *src1, uint32_t src1_stride, const uint8_t *mask,
                                     uint32_t mask_stride, int w, int h, int subw, int subh,
                                     ConvolveParams *conv_params, const int bd);
void aom_highbd_blend_a64_d16_mask_sse4_1(uint8_t *dst, uint32_t dst_stride, const CONV_BUF_TYPE *src0,
                                          uint32_t src0_stride, const CONV_BUF_TYPE *src1, uint32_t src1_stride,
                                          const uint8_t *mask, uint32_t mask_stride, int w, int h, int subw, int subh,
                                          ConvolveParams *conv_params, const int bd);
void aom_highbd_blend_a64_d16_mask_avx2(uint8_t *dst, uint32_t dst_stride, const CONV_BUF_TYPE *src0,
                                        uint32_t src0_stride, const CONV_BUF_TYPE *src1, uint32_t src1_stride,
                                        const uint8_t *mask, uint32_t mask_stride, int w, int h, int subw, int subh,
                                        ConvolveParams *conv_params, const int bd);
int aom_satd_c(const tran_low_t *coeff, int length);
int aom_satd_avx2(const tran_low_t *coeff, int length);
int aom_satd_lp_c(const int16_t *coeff, int length);
int aom_satd_lp_avx2(const int16_t *coeff, int length);
void aom_int_pro_row_sse2(int16_t *hbuf, const uint8_t *ref, const int ref_stride, const int width, const int height,
                          int norm_factor);
void aom_int_pro_col_sse2(int16_t *vbuf, const uint8_t *ref, const int ref_stride, const int width, const int height,
                          int norm_factor);
#ifdef __cplusplus
}
#endif
#endif
