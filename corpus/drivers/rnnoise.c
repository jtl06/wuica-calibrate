/* SPDX-License-Identifier: MIT */ // rnnoise (BSD-3-Clause): the neural-network layer kernels of nnet_arch.h / vec_avx.h, compiled per architecture as upstream
// does (x86/nnet_avx2.c with -mavx2 -mfma, x86/nnet_sse4_1.c with -msse4.1; called directly, no x86_dnn_map.c dispatch).
// The DSP parts (pitch.c, celt_lpc.c, kiss_fft.c) are Opus/CELT code already covered by the opus driver, and denoise.c needs
// the downloaded model, so neither is used. Kernels: dense float layers (sgemv) with 16 or 8 outputs and n inputs (one
// row block, the column loop is the n loop), sparse float layers (sparse_sgemv8x4) with 8 outputs and n 4-column blocks,
// and the activations (sigmoid, tanh rational approximations, ReLU) over n values. Hand-filled LinearLayer structs, no bias.
#include "harness.h"
#include "nnet.h"
#include "x86/dnn_x86.h"
static LinearLayer dense16, dense8, sparse8;
static int IDX[1 + 512];
static void prep(long n) {
  (void)n;
  float *x = (float *)IN, *w = (float *)AUX;
  for (int i = 0; i < 4096; i++) x[i] = 0.5f - (float)((i * 37) % 101) / 64.0f; // inputs in [-1.1, 0.5]
  for (int i = 0; i < 4096; i++) w[i] = 0.05f - (float)((i * 53) % 97) / 1024.0f;
  dense16.float_weights = w, dense16.nb_outputs = 16;
  dense8.float_weights = w, dense8.nb_outputs = 8;
  sparse8.float_weights = w, sparse8.weights_idx = IDX, sparse8.nb_outputs = 8;
  for (int i = 0; i < 512; i++) IDX[1 + i] = (int)(((unsigned)i * 2654435761u >> 9) % 1020) & ~3; // column block starts
}
static void r_dense16_avx2(long n) { dense16.nb_inputs = (int)n; rnn_compute_linear_avx2(&dense16, (float *)OUT, (const float *)IN); SINK += *(uint32_t *)OUT; }
static void r_dense8_sse41(long n) { dense8.nb_inputs = (int)n; rnn_compute_linear_sse4_1(&dense8, (float *)OUT, (const float *)IN); SINK += *(uint32_t *)OUT; }
static void r_sparse_avx2(long n) { IDX[0] = (int)n; sparse8.nb_inputs = 1024; rnn_compute_linear_avx2(&sparse8, (float *)OUT, (const float *)IN); SINK += *(uint32_t *)OUT; }
static void r_sparse_sse41(long n) { IDX[0] = (int)n; sparse8.nb_inputs = 1024; rnn_compute_linear_sse4_1(&sparse8, (float *)OUT, (const float *)IN); SINK += *(uint32_t *)OUT; }
static void r_sigmoid_avx2(long n) { rnn_compute_activation_avx2((float *)OUT, (const float *)IN, (int)n, ACTIVATION_SIGMOID); SINK += *(uint32_t *)OUT; }
static void r_tanh_avx2(long n) { rnn_compute_activation_avx2((float *)OUT, (const float *)IN, (int)n, ACTIVATION_TANH); SINK += *(uint32_t *)OUT; }
static void r_sigmoid_sse41(long n) { rnn_compute_activation_sse4_1((float *)OUT, (const float *)IN, (int)n, ACTIVATION_SIGMOID); SINK += *(uint32_t *)OUT; }
static void r_tanh_sse41(long n) { rnn_compute_activation_sse4_1((float *)OUT, (const float *)IN, (int)n, ACTIVATION_TANH); SINK += *(uint32_t *)OUT; }
static void r_relu_avx2(long n) { rnn_compute_activation_avx2((float *)OUT, (const float *)IN, (int)n, ACTIVATION_RELU); SINK += *(uint32_t *)OUT; }
// unit: one input column (dense: 4 B of x, 64 or 32 B of weights) / one sparse 4-column block (128 B of weights) / one value
const kernel KERNELS[] = {
  K("dense16_avx2", "rnn_compute_linear_avx2", 4, 0, 128, 256, prep, r_dense16_avx2),
  K("dense8_sse41", "rnn_compute_linear_sse4_1", 4, 0, 256, 512, prep, r_dense8_sse41),
  K("sparse8x4_avx2", "rnn_compute_linear_avx2", 4, 0, 64, 128, prep, r_sparse_avx2),
  K("sparse8x4_sse41", "rnn_compute_linear_sse4_1", 4, 0, 64, 128, prep, r_sparse_sse41),
  K("sigmoid_avx2", "rnn_compute_activation_avx2", 4, 4, 1024, 2048, prep, r_sigmoid_avx2),
  K("tanh_avx2", "rnn_compute_activation_avx2", 4, 4, 1024, 2048, prep, r_tanh_avx2),
  K("sigmoid_sse41", "rnn_compute_activation_sse4_1", 4, 4, 1024, 2048, prep, r_sigmoid_sse41),
  K("tanh_sse41", "rnn_compute_activation_sse4_1", 4, 4, 1024, 2048, prep, r_tanh_sse41),
  K("relu_avx2", "rnn_compute_activation_avx2", 4, 4, 1024, 2048, prep, r_relu_avx2),
};
NK(KERNELS);
