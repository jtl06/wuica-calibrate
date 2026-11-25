/* SPDX-License-Identifier: MIT */ // Simd library (MIT, ermig1979/Simd): image-processing functions, Base (scalar C++), Sse41 and Avx2 implementations called by
// their namespaced names (never through the SimdXxx() API, which dispatches on the CPU). Images are one row of width n.
// The Sse41 / Avx2 prototypes are repeated here: SimdSse41.h / SimdAvx2.h declare them only when the driver itself is compiled
// for SSE4.2 / AVX2 (their files are compiled with -msse4.2 / -mavx2). SIMD_AVX512BW_DISABLE: x86-64-v4 builds would otherwise
// compile the AVX-512 halves of the shared headers (not used; they fail to build in Base / Avx2 files under gcc).
#include "Simd/SimdBase.h"
#include "harness.h"

namespace Simd {
namespace Sse41 {
void BgrToGray(const uint8_t *bgr, size_t width, size_t height, size_t bgrStride, uint8_t *gray, size_t grayStride);
}
namespace Avx2 {
void BgrToGray(const uint8_t *bgr, size_t width, size_t height, size_t bgrStride, uint8_t *gray, size_t grayStride);
void AlphaBlending(const uint8_t *src, size_t srcStride, size_t width, size_t height, size_t channelCount,
                   const uint8_t *alpha, size_t alphaStride, uint8_t *dst, size_t dstStride);
void Yuv444pToBgrV2(const uint8_t *y, size_t yStride, const uint8_t *u, size_t uStride, const uint8_t *v, size_t vStride,
                    size_t width, size_t height, uint8_t *bgr, size_t bgrStride, SimdYuvType yuvType);
void DeinterleaveUv(const uint8_t *uv, size_t uvStride, size_t width, size_t height, uint8_t *u, size_t uStride, uint8_t *v,
                    size_t vStride);
void Int16ToGray(const uint8_t *src, size_t width, size_t height, size_t srcStride, uint8_t *dst, size_t dstStride);
void Reorder32bit(const uint8_t *src, size_t size, uint8_t *dst);
} // namespace Avx2
} // namespace Simd

using namespace Simd;

static void prep(long n) {
  for (long i = 0; i < 24576; i++) IN[i] = (unsigned char)(i * 7 + (i >> 5));
  for (long i = 0; i < 16384; i++) AUX[i] = (unsigned char)(i * 13 + 5);
  (void)n;
}

static void b_bgr2gray(long n) { Base::BgrToGray(IN, (size_t)n, 1, 3 * n, OUT, n), SINK += OUT[n - 1]; }
static void s_bgr2gray(long n) { Sse41::BgrToGray(IN, (size_t)n, 1, 3 * n, OUT, n), SINK += OUT[n - 1]; }
static void a_bgr2gray(long n) { Avx2::BgrToGray(IN, (size_t)n, 1, 3 * n, OUT, n), SINK += OUT[n - 1]; }
static void b_alpha(long n) { Base::AlphaBlending(IN, n, (size_t)n, 1, 1, AUX, n, OUT, n), SINK += OUT[n - 1]; }
static void a_alpha(long n) { Avx2::AlphaBlending(IN, n, (size_t)n, 1, 1, AUX, n, OUT, n), SINK += OUT[n - 1]; }
static void b_yuv2bgr(long n) {
  Base::Yuv444pToBgrV2(IN, n, IN + n, n, IN + 2 * n, n, (size_t)n, 1, OUT, 3 * n, SimdYuvBt601), SINK += OUT[3 * n - 1];
}
static void a_yuv2bgr(long n) {
  Avx2::Yuv444pToBgrV2(IN, n, IN + n, n, IN + 2 * n, n, (size_t)n, 1, OUT, 3 * n, SimdYuvBt601), SINK += OUT[3 * n - 1];
}
static void a_deint_uv(long n) {
  Avx2::DeinterleaveUv(IN, 2 * n, (size_t)n, 1, OUT, n, AUX, n), SINK += OUT[n - 1] + AUX[n - 1];
}
static void a_int16_gray(long n) { Avx2::Int16ToGray(IN, (size_t)n, 1, 2 * n, OUT, n), SINK += OUT[n - 1]; }
static void a_reorder32(long n) { Avx2::Reorder32bit(IN, 4 * (size_t)n, OUT), SINK += OUT[4 * n - 1]; }

const kernel KERNELS[] = {
  K("b_bgr2gray", "_ZN4Simd4Base9BgrToGrayEPKhmmmPhm", 3, 1, 2048, 4096, prep, b_bgr2gray),
  K("s_bgr2gray", "_ZN4Simd5Sse419BgrToGrayEPKhmmmPhm", 3, 1, 2048, 4096, prep, s_bgr2gray),
  K("a_bgr2gray", "_ZN4Simd4Avx29BgrToGrayEPKhmmmPhm", 3, 1, 2048, 4096, prep, a_bgr2gray),
  K("b_alpha", "", 2, 1, 4096, 8192, prep, b_alpha),
  K("a_alpha", "", 2, 1, 4096, 8192, prep, a_alpha),
  K("b_yuv2bgr", "", 3, 3, 2048, 4096, prep, b_yuv2bgr),
  K("a_yuv2bgr", "", 3, 3, 2048, 4096, prep, a_yuv2bgr),
  K("a_deint_uv", "_ZN4Simd4Avx214DeinterleaveUvEPKhmmmPhmS3_m", 2, 2, 2048, 4096, prep, a_deint_uv),
  K("a_int16_gray", "_ZN4Simd4Avx211Int16ToGrayEPKhmmmPhm", 2, 1, 4096, 8192, prep, a_int16_gray),
  K("a_reorder32", "_ZN4Simd4Avx212Reorder32bitEPKhmPh", 4, 4, 1024, 2048, prep, a_reorder32),
};
NK(KERNELS);
