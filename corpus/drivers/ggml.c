/* SPDX-License-Identifier: MIT */ // ggml (MIT): CPU quantized dot products, quantization and f32/f16 vector kernels of ggml-cpu, called by their specific names
// (no ggml_cpu backend, no type-traits dispatch). ggml-cpu/arch/x86/quants.c and ggml-cpu/vec.cpp are compiled with
// -mavx2 -mfma -mf16c (their AVX2 paths, in every configuration); vec.cpp a second time with -mno-avx (SSE2 paths, renamed
// *_sse2 by cfg/ggml/vec_sse2.h); ggml-cpu/quants.c (the portable *_generic kernels) and ggml-quants.c (reference
// quantization, needed by the generic file) with the configuration's flags. Not single-block in every build: ggml_vec_dot_q4_K /
// q6_K keep their 4- / 2-trip inner loop in gcc -O2 (flat in gcc -O3 and clang); ggml_vec_dot_f16 keeps its 4-trip
// GGML_F16_ARR loop in all gcc builds (flat in clang); the SSE2 silu / soft_max loops take a second branch per iteration in
// gcc -O2 (one in clang -O3), quantize_row_q8_0 in clang -O3 (one in gcc -O2). FP16 scales go through ggml's 256 KB
// fp16->fp32 table (as in ggml); the blocks use 4 distinct scales, so only a few lines of it are touched.
#include "harness.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

float ggml_table_f32_f16[1 << 16];
float ggml_table_f32_e8m0_half[1 << 8];
float ggml_table_f32_ue4m3[1 << 8];
float ggml_table_f32_f8_e4m3[1 << 8];

#define VDOT(nm) void nm(int, float *, size_t, const void *, size_t, const void *, size_t, int)
VDOT(ggml_vec_dot_q4_0_q8_0);
VDOT(ggml_vec_dot_q8_0_q8_0);
VDOT(ggml_vec_dot_q4_K_q8_K);
VDOT(ggml_vec_dot_q6_K_q8_K);
VDOT(ggml_vec_dot_q4_0_q8_0_generic);
VDOT(ggml_vec_dot_q8_0_q8_0_generic);
void quantize_row_q8_0(const float *, void *, int64_t);
void ggml_vec_dot_f16(int, float *, size_t, uint16_t *, size_t, uint16_t *, size_t, int);
void ggml_vec_silu_f32(int, float *, const float *);
void ggml_vec_silu_f32_sse2(int, float *, const float *);
double ggml_vec_soft_max_f32(int, float *, const float *, float);
double ggml_vec_soft_max_f32_sse2(int, float *, const float *, float);

// stubs for ggml.c (not linked): logging / abort are never reached on the measured paths
void ggml_abort(const char *file, int line, const char *fmt, ...) {
  fprintf(stderr, "ggml_abort %s:%d %s\n", file, line, fmt);
  abort();
}
void ggml_log_internal(int level, const char *fmt, ...) { (void)level, (void)fmt; }
size_t ggml_row_size(int type, int64_t ne) { (void)type, (void)ne, __builtin_trap(); }
size_t ggml_type_size(int type) { (void)type, __builtin_trap(); }
const char *ggml_type_name(int type) { (void)type, __builtin_trap(); }

static float h2f(uint16_t h) {
  uint32_t s = (uint32_t)(h >> 15) << 31, e = (h >> 10) & 31, m = h & 1023, u;
  if (e == 0) {
    float f = (float)m * (1.0f / 16777216.0f);
    return s ? -f : f;
  }
  u = e == 31 ? s | 0x7f800000u | (m << 13) : s | ((e + 112) << 23) | (m << 13);
  float f;
  memcpy(&f, &u, 4);
  return f;
}
static void table(void) {
  static int done;
  if (done) return;
  for (int i = 0; i < 65536; i++) ggml_table_f32_f16[i] = h2f((uint16_t)i);
  done = 1;
}
static const uint16_t D[4] = {0x2c00, 0x2e00, 0x3000, 0x2d00}; // 1/16, 3/32, 1/8, 5/64
static void bytes(unsigned char *p, int len, int seed) {
  for (int i = 0; i < len; i++) p[i] = (unsigned char)(i * 131 + (i >> 7) * 7 + seed);
}
static void put16(unsigned char *p, uint16_t v) { memcpy(p, &v, 2); }
// q4_0 blocks (18 B: d, 16 B nibbles) in IN, q8_0 blocks (34 B: d, 32 int8) in AUX
static void prep_q4_0(long n) {
  table(), bytes(IN, 18 * n, 1), bytes(AUX, 34 * n, 5);
  for (long i = 0; i < n; i++) put16(IN + 18 * i, D[i & 3]), put16(AUX + 34 * i, D[(i >> 1) & 3]);
}
static void prep_q8_0(long n) {
  table(), bytes(IN, 34 * n, 1), bytes(AUX, 34 * n, 5);
  for (long i = 0; i < n; i++) put16(IN + 34 * i, D[i & 3]), put16(AUX + 34 * i, D[(i >> 1) & 3]);
}
// q8_K blocks (292 B: float d, 256 int8, 16 int16 group sums) in AUX
static void q8K(long n) {
  bytes(AUX, 292 * n, 5);
  for (long i = 0; i < n; i++) {
    unsigned char *b = AUX + 292 * i;
    float d = 0.01f * (float)(1 + (i & 3));
    memcpy(b, &d, 4);
    for (int g = 0; g < 16; g++) {
      int16_t s = 0;
      for (int j = 0; j < 16; j++) s += (int8_t)b[4 + 16 * g + j];
      memcpy(b + 260 + 2 * g, &s, 2);
    }
  }
}
// q4_K blocks (144 B: d, dmin, 12 B 6-bit scales/mins, 128 B nibbles) in IN
static void prep_q4_K(long n) {
  table(), bytes(IN, 144 * n, 1), q8K(n);
  for (long i = 0; i < n; i++) put16(IN + 144 * i, D[i & 3]), put16(IN + 144 * i + 2, D[(i + 1) & 3]);
}
// q6_K blocks (210 B: 128 B low nibbles, 64 B high bits, 16 int8 scales, d) in IN
static void prep_q6_K(long n) {
  table(), bytes(IN, 210 * n, 1), q8K(n);
  for (long i = 0; i < n; i++) put16(IN + 210 * i + 208, D[i & 3]);
}
// floats in [-10, 10] in IN
static void prep_f32(long n) {
  (void)n;
  table();
  float *x = (float *)IN;
  for (int i = 0; i < 6144; i++) x[i] = (float)((i * 37) % 2001 - 1000) * 0.01f;
}
// fp16 values of magnitude [0.5, 1) with mixed signs in IN and AUX
static void prep_f16(long n) {
  uint16_t *x = (uint16_t *)IN, *y = (uint16_t *)AUX;
  for (long i = 0; i < n; i++)
    x[i] = (uint16_t)(0x3800 | ((i * 37) & 0x3ff) | ((i & 1) << 15)), y[i] = (uint16_t)(0x3800 | ((i * 91) & 0x3ff) | ((i & 2) << 14));
}

static float s;
static void a_q4_0(long n) { ggml_vec_dot_q4_0_q8_0((int)n * 32, &s, 0, IN, 0, AUX, 0, 1), SINK += (uint64_t)(int64_t)s; }
static void s_q4_0(long n) { ggml_vec_dot_q4_0_q8_0_generic((int)n * 32, &s, 0, IN, 0, AUX, 0, 1), SINK += (uint64_t)(int64_t)s; }
static void a_q8_0(long n) { ggml_vec_dot_q8_0_q8_0((int)n * 32, &s, 0, IN, 0, AUX, 0, 1), SINK += (uint64_t)(int64_t)s; }
static void s_q8_0(long n) { ggml_vec_dot_q8_0_q8_0_generic((int)n * 32, &s, 0, IN, 0, AUX, 0, 1), SINK += (uint64_t)(int64_t)s; }
static void a_q4_K(long n) { ggml_vec_dot_q4_K_q8_K((int)n * 256, &s, 0, IN, 0, AUX, 0, 1), SINK += (uint64_t)(int64_t)s; }
static void a_q6_K(long n) { ggml_vec_dot_q6_K_q8_K((int)n * 256, &s, 0, IN, 0, AUX, 0, 1), SINK += (uint64_t)(int64_t)s; }
static void a_quant_q8_0(long n) { quantize_row_q8_0((const float *)IN, OUT, n * 32), SINK += OUT[34 * n - 1]; }
static void a_dot_f16(long n) {
  ggml_vec_dot_f16((int)n, &s, 0, (uint16_t *)IN, 0, (uint16_t *)AUX, 0, 1), SINK += (uint64_t)(int64_t)s;
}
static void a_silu(long n) { ggml_vec_silu_f32((int)n, (float *)OUT, (const float *)IN), SINK += OUT[4 * n - 1]; }
static void x_silu(long n) { ggml_vec_silu_f32_sse2((int)n, (float *)OUT, (const float *)IN), SINK += OUT[4 * n - 1]; }
static void a_softmax(long n) { SINK += (uint64_t)ggml_vec_soft_max_f32((int)n, (float *)OUT, (const float *)IN, 10.0f); }
static void x_softmax(long n) { SINK += (uint64_t)ggml_vec_soft_max_f32_sse2((int)n, (float *)OUT, (const float *)IN, 10.0f); }

const kernel KERNELS[] = {
  K("a_q4_0", "ggml_vec_dot_q4_0_q8_0", 52, 0, 128, 256, prep_q4_0, a_q4_0),
  K("s_q4_0", "ggml_vec_dot_q4_0_q8_0_generic", 52, 0, 128, 256, prep_q4_0, s_q4_0),
  K("a_q8_0", "ggml_vec_dot_q8_0_q8_0", 68, 0, 128, 256, prep_q8_0, a_q8_0),
  K("s_q8_0", "ggml_vec_dot_q8_0_q8_0_generic", 68, 0, 128, 256, prep_q8_0, s_q8_0),
  K("a_q4_K", "ggml_vec_dot_q4_K_q8_K", 436, 0, 24, 48, prep_q4_K, a_q4_K),
  K("a_q6_K", "ggml_vec_dot_q6_K_q8_K", 502, 0, 20, 40, prep_q6_K, a_q6_K),
  K("a_quant_q8_0", "quantize_row_q8_0", 128, 34, 64, 128, prep_f32, a_quant_q8_0),
  K("a_dot_f16", "ggml_vec_dot_f16", 4, 0, 2048, 4096, prep_f16, a_dot_f16),
  K("a_silu", "ggml_vec_silu_f32", 4, 4, 1024, 2048, prep_f32, a_silu),
  K("x_silu", "ggml_vec_silu_f32_sse2", 4, 4, 1024, 2048, prep_f32, x_silu),
  K("a_softmax", "ggml_vec_soft_max_f32", 4, 4, 1024, 2048, prep_f32, a_softmax),
  K("x_softmax", "ggml_vec_soft_max_f32_sse2", 4, 4, 1024, 2048, prep_f32, x_softmax),
};
NK(KERNELS);
