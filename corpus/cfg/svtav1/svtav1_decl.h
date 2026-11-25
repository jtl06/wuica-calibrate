/* SPDX-License-Identifier: BSD-3-Clause-Clear */
/* hand-written for the hold-out driver: prototypes that SVT-AV1's generated / dispatch headers would provide (force-included
 * into ASM_AVX2/pic_operators_intrin_avx2.c); the SSE2 fallback it names is a trap stub in the driver (never reached). */
#ifndef SVTAV1_DECL_H
#define SVTAV1_DECL_H
#include <stdint.h>
void svt_residual_kernel16bit_sse2_intrin(uint16_t *input, uint32_t input_stride, uint16_t *pred, uint32_t pred_stride,
                                          int16_t *residual, uint32_t residual_stride, uint32_t area_width,
                                          uint32_t area_height);
#endif
