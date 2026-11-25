/* SPDX-License-Identifier: MIT */ // SVT-AV1 (BSD-3-Clause-Clear): 8-bit / 10-bit picture packing and pixel operators, C (C_DEFAULT/pack_unpack_c.c) and AVX2
// intrinsics (ASM_AVX2/pic_operators_intrin_avx2.c), called by their specific names (never through the RTCD function pointers).
// Block functions are called with one long row (or two rows where the SIMD path processes row pairs).
// Kernels in packed-2-bit formats count units of 4 pixels (one byte of 2-bit data per unit).
#include "pack_unpack_c.h"
#include "harness.h"

void svt_compressed_packmsb_avx2_intrin(uint8_t *in8_bit_buffer, uint32_t in8_stride, uint8_t *inn_bit_buffer,
                                        uint32_t inn_stride, uint16_t *out16_bit_buffer, uint32_t out_stride,
                                        uint32_t width, uint32_t height);
void svt_enc_msb_pack2d_avx2_intrin_al(uint8_t *in8_bit_buffer, uint32_t in8_stride, uint8_t *inn_bit_buffer,
                                       uint16_t *out16_bit_buffer, uint32_t inn_stride, uint32_t out_stride,
                                       uint32_t width, uint32_t height);
void svt_unpack_and_2bcompress_avx2(uint16_t *in16b_buffer, uint32_t in16b_stride, uint8_t *out8b_buffer,
                                    uint32_t out8b_stride, uint8_t *out2b_buffer, uint32_t out2b_stride, uint32_t width,
                                    uint32_t height);
uint64_t svt_spatial_full_distortion_kernel_avx2(uint8_t *input, uint32_t input_offset, uint32_t input_stride,
                                                 uint8_t *recon, int32_t recon_offset, uint32_t recon_stride,
                                                 uint32_t area_width, uint32_t area_height);
void svt_convert_8bit_to_16bit_avx2(uint8_t *src, uint32_t src_stride, uint16_t *dst, uint32_t dst_stride,
                                    uint32_t width, uint32_t height);

// referenced by svt_residual_kernel16bit_avx2 (not called) for widths above 64
void svt_residual_kernel16bit_sse2_intrin(uint16_t *input, uint32_t input_stride, uint16_t *pred, uint32_t pred_stride,
                                          int16_t *residual, uint32_t residual_stride, uint32_t area_width,
                                          uint32_t area_height) {
  (void)input, (void)input_stride, (void)pred, (void)pred_stride, (void)residual, (void)residual_stride;
  (void)area_width, (void)area_height;
  __builtin_trap();
}

static void prep(long n) {
  for (long i = 0; i < 16384; i++) IN[i] = (unsigned char)(i * 7 + (i >> 5));
  for (long i = 0; i < 16384; i++) AUX[i] = (unsigned char)(i * 13 + 5);
  uint16_t *h = (uint16_t *)(IN + 16384); // 10-bit pixels
  for (long i = 0; i < 8192; i++) h[i] = (uint16_t)((i * 97) & 1023);
  (void)n;
}
#define P10 ((uint16_t *)(IN + 16384))

// n units of 4 pixels: 8-bit plane (4 bytes) + compressed 2-bit plane (1 byte) -> 16-bit pixels
static void c_packmsb(long n) {
  svt_compressed_packmsb_c(IN, 0, AUX, 0, (uint16_t *)OUT, 0, (uint32_t)(4 * n), 1), SINK += OUT[8 * n - 1];
}
static void a_packmsb(long n) {
  svt_compressed_packmsb_avx2_intrin(IN, 0, AUX, 0, (uint16_t *)OUT, 0, (uint32_t)(4 * n), 1), SINK += OUT[8 * n - 1];
}
// n pixels: 8-bit plane + 2-bit-per-byte plane -> 16-bit pixels
static void c_pack2d(long n) {
  svt_enc_msb_pack2_d(IN, 0, AUX, (uint16_t *)OUT, 0, 0, (uint32_t)n, 1), SINK += OUT[2 * n - 1];
}
static void a_pack2d(long n) { // two rows of n/2 (the SIMD path works on row pairs)
  uint32_t w = (uint32_t)n / 2;
  svt_enc_msb_pack2d_avx2_intrin_al(IN, w, AUX, (uint16_t *)OUT, w, w, w, 2), SINK += OUT[2 * n - 1];
}
// n units of 4 pixels: 16-bit pixels -> 8-bit plane + compressed 2-bit plane
static void c_unpack2b(long n) {
  svt_unpack_and_2bcompress_c(P10, 0, OUT, 0, AUX, 0, (uint32_t)(4 * n), 1), SINK += OUT[4 * n - 1] + AUX[n - 1];
}
static void a_unpack2b(long n) {
  svt_unpack_and_2bcompress_avx2(P10, 0, OUT, 0, AUX, 0, (uint32_t)(4 * n), 1), SINK += OUT[4 * n - 1] + AUX[n - 1];
}
static void a_dist(long n) { SINK += svt_spatial_full_distortion_kernel_avx2(IN, 0, 0, AUX, 0, 0, (uint32_t)n, 1); }
static void a_8to16(long n) {
  svt_convert_8bit_to_16bit_avx2(IN, 0, (uint16_t *)OUT, 0, (uint32_t)n, 1), SINK += OUT[2 * n - 1];
}

const kernel KERNELS[] = {
  K("c_packmsb", "svt_compressed_packmsb_c", 5, 8, 512, 1024, prep, c_packmsb),
  K("a_packmsb", "svt_compressed_packmsb_avx2_intrin", 5, 8, 512, 1024, prep, a_packmsb),
  K("c_pack2d", "svt_enc_msb_pack2_d", 2, 2, 2048, 4096, prep, c_pack2d),
  K("a_pack2d", "svt_enc_msb_pack2d_avx2_intrin_al", 2, 2, 2048, 4096, prep, a_pack2d),
  K("c_unpack2b", "svt_unpack_and_2bcompress_c", 8, 5, 512, 1024, prep, c_unpack2b),
  K("a_unpack2b", "svt_unpack_and_2bcompress_avx2", 8, 5, 512, 1024, prep, a_unpack2b),
  K("a_dist", "svt_spatial_full_distortion_kernel_avx2", 2, 0, 4096, 8192, prep, a_dist),
  K("a_8to16", "svt_convert_8bit_to_16bit_avx2", 1, 2, 2048, 4096, prep, a_8to16),
};
NK(KERNELS);
