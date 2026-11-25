/* SPDX-License-Identifier: MIT */ // ruy (Apache-2.0): x86 packing routines and single-column (GEMV) kernels, called by their specific names (no Context, no
// path selection). pack_avx2_fma.cc / kernel_avx2_fma.cc are compiled with -mavx2 -mfma, pack_avx.cc / kernel_avx.cc with -mavx
// (build line), so every configuration runs the named variant. Packs: 8 source columns of n rows (col-major; n a multiple of
// the 32 / 8 row chunk, so no trailing copy) or 4 source rows of n columns (row-major). Kernels: one 8-row block, one column,
// depth n (int32 destination, so no requantization). Pack8bitColMajorForAvx2 has a second taken branch per 32-row chunk in
// gcc -O2 (one in clang -O3); the AVX version (two in both) is left out. The 8-bit GEMV kernels exist in clang builds only:
// with gcc, ruy's mm_loadu_si32 polyfill (kernel_x86.h) is an inline-asm legacy-SSE movss inside the VEX loop.
#include "harness.h"
#include "ruy/kernel_common.h"
#include <cmath>
#include <cstdint>

namespace ruy {
void Pack8bitColMajorForAvx2(const std::int8_t *, std::int8_t, const std::int8_t *, int, int, int, std::int8_t *, std::int32_t *);
void PackFloatColMajorForAvx2(const float *, const float *, int, int, int, float *);
void PackFloatColMajorForAvx(const float *, const float *, int, int, int, float *);
void Pack8bitRowMajorForAvx2(const std::uint8_t *, int, int, std::int8_t *, int, int, int, int, int, int, int, std::int32_t *);
void Pack8bitRowMajorForAvx(const std::uint8_t *, int, int, std::int8_t *, int, int, int, int, int, int, int, std::int32_t *);
void KernelFloatAvx2SingleCol(const KernelParamsFloat<8, 8> &);
void KernelFloatAvxSingleCol(const KernelParamsFloat<8, 8> &);
void Kernel8bitAvx2SingleCol(const KernelParams8bit<8, 8> &);
void Kernel8bitAvxSingleCol(const KernelParams8bit<8, 8> &);
} // namespace ruy

alignas(64) static const std::int8_t zerobuf[64] = {};
alignas(64) static const float fzero[64] = {};
alignas(64) static const std::int32_t izero[64] = {};
alignas(64) static std::int32_t sums[16];
static ruy::KernelParamsFloat<8, 8> pf;
static ruy::KernelParams8bit<8, 8> p8;

static void prep_bytes(long n) {
  (void)n;
  for (int i = 0; i < 16384; i++) IN[i] = (unsigned char)(i * 131 + (i >> 7) * 7 + 1), AUX[i] = (unsigned char)(i * 89 + 17);
}
static void prep_float(long n) {
  (void)n;
  float *a = (float *)IN, *b = (float *)AUX;
  for (int i = 0; i < 4096; i++) a[i] = (float)((i * 37) % 2001 - 1000) * 0.001f, b[i] = (float)((i * 53) % 2001 - 1000) * 0.001f;
}
static void prep_kf(long n) {
  prep_float(n);
  pf.lhs_base_ptr = (const float *)IN, pf.rhs_base_ptr = (const float *)AUX, pf.dst_base_ptr = (float *)OUT, pf.bias = fzero;
  pf.start_row = pf.start_col = pf.last_row = pf.last_col = 0, pf.dst_rows = 8, pf.dst_cols = 1;
  pf.lhs_stride = pf.rhs_stride = 4 * 8 * 1024, pf.dst_stride = 32;
  pf.clamp_min = -INFINITY, pf.clamp_max = INFINITY, pf.flags = RUY_ASM_FLAG_HAS_BIAS;
}
#ifdef __clang__
static void prep_k8(long n) {
  prep_bytes(n);
  p8.bias = izero, p8.lhs_sums = p8.rhs_sums = nullptr, p8.lhs_base_ptr = (const std::int8_t *)IN, p8.rhs_base_ptr = AUX;
  p8.multiplier_fixedpoint = p8.multiplier_exponent = izero, p8.dst_base_ptr = OUT;
  p8.lhs_zero_point = p8.rhs_zero_point = p8.dst_zero_point = p8.prod_zp_depth = 0;
  p8.start_row = p8.start_col = p8.last_row = p8.last_col = 0, p8.dst_rows = 8, p8.dst_cols = 1;
  p8.lhs_stride = p8.rhs_stride = 8 * 2048, p8.dst_stride = 32;
  p8.clamp_min = INT32_MIN, p8.clamp_max = INT32_MAX, p8.flags = RUY_ASM_FLAG_HAS_BIAS;
  p8.dst_type_id = RUY_ASM_TYPE_ID_INT32, p8.rhs_scalar_size = 1;
}
#endif

// col-major packs: 8 columns of n rows (stride n), packed 8 x n, per-column sums
static void a2_pack8col(long n) {
  ruy::Pack8bitColMajorForAvx2((const std::int8_t *)IN, 0, zerobuf, (int)n, 8, (int)n, (std::int8_t *)OUT, sums);
  SINK += (std::uint32_t)sums[7];
}
static void a2_packfcol(long n) { ruy::PackFloatColMajorForAvx2((const float *)IN, fzero, (int)n, 8, (int)n, (float *)OUT), SINK += OUT[32 * n - 1]; }
static void a_packfcol(long n) { ruy::PackFloatColMajorForAvx((const float *)IN, fzero, (int)n, 8, (int)n, (float *)OUT), SINK += OUT[32 * n - 1]; }
// row-major packs: 4 rows of n columns (stride n), packed 4 x n, per-column sums in AUX
static void a2_pack8row(long n) {
  ruy::Pack8bitRowMajorForAvx2(IN, (int)n, 0, (std::int8_t *)OUT, 4, 0, (int)n, (int)n, 0, 4, 0x80, (std::int32_t *)AUX);
  SINK += OUT[4 * n - 1];
}
static void a_pack8row(long n) {
  ruy::Pack8bitRowMajorForAvx(IN, (int)n, 0, (std::int8_t *)OUT, 4, 0, (int)n, (int)n, 0, 4, 0x80, (std::int32_t *)AUX);
  SINK += OUT[4 * n - 1];
}
static void a2_gemvf(long n) { pf.depth = (std::int32_t)n, ruy::KernelFloatAvx2SingleCol(pf), SINK += OUT[3]; }
static void a_gemvf(long n) { pf.depth = (std::int32_t)n, ruy::KernelFloatAvxSingleCol(pf), SINK += OUT[3]; }
#ifdef __clang__
static void a2_gemv8(long n) { p8.depth = (std::int32_t)n, ruy::Kernel8bitAvx2SingleCol(p8), SINK += OUT[3]; }
static void a_gemv8(long n) { p8.depth = (std::int32_t)n, ruy::Kernel8bitAvxSingleCol(p8), SINK += OUT[3]; }
#endif

const kernel KERNELS[] = {
  K("a2_pack8col", "_ZN3ruy23Pack8bitColMajorForAvx2EPKaaS1_iiiPaPi", 8, 8, 512, 1024, prep_bytes, a2_pack8col),
  K("a2_packfcol", "_ZN3ruy24PackFloatColMajorForAvx2EPKfS1_iiiPf", 32, 32, 128, 256, prep_float, a2_packfcol),
  K("a_packfcol", "_ZN3ruy23PackFloatColMajorForAvxEPKfS1_iiiPf", 32, 32, 128, 256, prep_float, a_packfcol),
  K("a2_pack8row", "_ZN3ruy23Pack8bitRowMajorForAvx2EPKhiiPaiiiiiiiPi", 4, 8, 768, 1536, prep_bytes, a2_pack8row),
  K("a_pack8row", "_ZN3ruy22Pack8bitRowMajorForAvxEPKhiiPaiiiiiiiPi", 4, 8, 768, 1536, prep_bytes, a_pack8row),
  K("a2_gemvf", "", 64, 0, 128, 256, prep_kf, a2_gemvf),
  K("a_gemvf", "", 64, 0, 128, 256, prep_kf, a_gemvf),
#ifdef __clang__
  K("a2_gemv8", "_ZN3ruy27Kernel8bitAvx2SingleColImplILNS_4PathE32EEEvRKNS_16KernelParams8bitILi8ELi8EEE", 16, 0, 512, 1024, prep_k8, a2_gemv8),
  K("a_gemv8", "_ZN3ruy26Kernel8bitAvxSingleColImplILNS_4PathE16EEEvRKNS_16KernelParams8bitILi8ELi8EEE", 16, 0, 512, 1024, prep_k8, a_gemv8),
#endif
};
NK(KERNELS);
