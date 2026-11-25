/* SPDX-License-Identifier: MIT */ // libyuv (BSD-3-Clause): row functions (C, and the x86 inline-assembly SSSE3/AVX2 rows of row_gcc.cc / scale_gcc.cc).
#include "harness.h"
#include "libyuv/row.h"
#include "libyuv/scale_row.h"
#include "libyuv/convert_argb.h"
#include "libyuv/convert_from_argb.h"
using namespace libyuv;
static const uint8_t shuf[16] = {2, 1, 0, 3, 6, 5, 4, 7, 10, 9, 8, 11, 14, 13, 12, 15};
static void prep(long n) { (void)n; }
#define R(fn, call) static void fn(long n) { int w = (int)n; call; }
R(c_argbtoy, ARGBToYMatrixRow_C(IN, OUT, w, &kArgbI601Constants)) R(c_argbtouv, ARGBToUVMatrixRow_C(IN, 8192, OUT, OUT + 4096, w, &kArgbI601Constants))
R(c_i422toargb, I422ToARGBRow_C(IN, IN + 2048, IN + 3072, OUT, &kYuvI601Constants, w)) R(c_mirror, MirrorRow_C(IN, OUT, w))
R(c_atten, ARGBAttenuateRow_C(IN, OUT, w)) R(c_blend, ARGBBlendRow_C(IN, AUX, OUT, w)) R(c_yuy2toy, YUY2ToYRow_C(IN, OUT, w))
R(c_gray, ARGBGrayRow_C(IN, OUT, w)) R(c_halffloat, HalfFloatRow_C((const uint16_t *)IN, (uint16_t *)OUT, 1.0f / 4096, w))
R(c_interp, InterpolateRow_C(OUT, IN, 4096, w, 77)) R(c_splituv, SplitUVRow_C(IN, OUT, OUT + 4096, w))
R(c_mergeuv, MergeUVRow_C(IN, AUX, OUT, w)) R(c_shuffle, ARGBShuffleRow_C(IN, OUT, shuf, w))
R(c_torgb24, ARGBToRGB24Row_C(IN, OUT, w)) R(c_rgb24toargb, RGB24ToARGBRow_C(IN, OUT, w))
R(c_down2, ScaleRowDown2_C(IN, 0, OUT, w)) R(c_down2box, ScaleRowDown2Box_C(IN, 4096, OUT, w))
#if defined(HAS_ARGBTOYMATRIXROW_AVX2)
R(a_argbtoy, ARGBToYMatrixRow_AVX2(IN, OUT, w, &kArgbI601Constants))
#endif
#if defined(HAS_ARGBTOYMATRIXROW_SSSE3)
R(s_argbtoy, ARGBToYMatrixRow_SSSE3(IN, OUT, w, &kArgbI601Constants))
#endif
#if defined(HAS_I422TOARGBROW_AVX2)
R(a_i422toargb, I422ToARGBRow_AVX2(IN, IN + 2048, IN + 3072, OUT, &kYuvI601Constants, w))
#endif
#if defined(HAS_MIRRORROW_AVX2)
R(a_mirror, MirrorRow_AVX2(IN, OUT, w))
#endif
#if defined(HAS_ARGBATTENUATEROW_AVX2)
R(a_atten, ARGBAttenuateRow_AVX2(IN, OUT, w))
#endif
#if defined(HAS_YUY2TOYROW_AVX2)
R(a_yuy2toy, YUY2ToYRow_AVX2(IN, OUT, w))
#endif
#if defined(HAS_SPLITUVROW_AVX2)
R(a_splituv, SplitUVRow_AVX2(IN, OUT, OUT + 4096, w))
#endif
#if defined(HAS_MERGEUVROW_AVX2)
R(a_mergeuv, MergeUVRow_AVX2(IN, AUX, OUT, w))
#endif
#if defined(HAS_HALFFLOATROW_AVX2)
R(a_halffloat, HalfFloatRow_AVX2((const uint16_t *)IN, (uint16_t *)OUT, 1.0f / 4096, w))
#endif
#if defined(HAS_INTERPOLATEROW_AVX2)
R(a_interp, InterpolateRow_AVX2(OUT, IN, 4096, w, 77))
#endif
#if defined(HAS_ARGBSHUFFLEROW_AVX2)
R(a_shuffle, ARGBShuffleRow_AVX2(IN, OUT, shuf, w))
#endif
#if defined(HAS_SCALEROWDOWN2_AVX2)
R(a_down2, ScaleRowDown2_AVX2(IN, 0, OUT, w))
#endif
#if defined(HAS_ARGBTORGB24ROW_AVX2)
R(a_torgb24, ARGBToRGB24Row_AVX2(IN, OUT, w))
#endif
const kernel KERNELS[] = {
  K("c_argbtoy", "", 4, 1, 1024, 2048, prep, c_argbtoy), K("c_argbtouv", "", 4, 1, 1024, 2048, prep, c_argbtouv),
  K("c_i422toargb", "", 2, 4, 1024, 2048, prep, c_i422toargb), K("c_mirror", "", 1, 1, 4096, 8192, prep, c_mirror),
  K("c_atten", "", 4, 4, 1024, 2048, prep, c_atten), K("c_blend", "", 4, 4, 1024, 2048, prep, c_blend),
  K("c_yuy2toy", "", 2, 1, 2048, 4096, prep, c_yuy2toy), K("c_gray", "", 4, 4, 1024, 2048, prep, c_gray),
  K("c_halffloat", "", 2, 2, 2048, 4096, prep, c_halffloat), K("c_interp", "", 1, 1, 4096, 8192, prep, c_interp),
  K("c_splituv", "", 2, 1, 2048, 4096, prep, c_splituv), K("c_mergeuv", "", 1, 2, 2048, 4096, prep, c_mergeuv),
  K("c_shuffle", "", 4, 4, 1024, 2048, prep, c_shuffle), K("c_torgb24", "", 4, 3, 1024, 2048, prep, c_torgb24),
  K("c_rgb24toargb", "", 3, 4, 1024, 2048, prep, c_rgb24toargb), K("c_down2", "", 2, 1, 2048, 4096, prep, c_down2),
  K("c_down2box", "", 2, 1, 2048, 4096, prep, c_down2box),
#if defined(HAS_ARGBTOYMATRIXROW_AVX2)
  K("a_argbtoy", "", 4, 1, 1024, 2048, prep, a_argbtoy),
#endif
#if defined(HAS_ARGBTOYMATRIXROW_SSSE3)
  K("s_argbtoy", "", 4, 1, 1024, 2048, prep, s_argbtoy),
#endif
#if defined(HAS_I422TOARGBROW_AVX2)
  K("a_i422toargb", "", 2, 4, 1024, 2048, prep, a_i422toargb),
#endif
#if defined(HAS_MIRRORROW_AVX2)
  K("a_mirror", "", 1, 1, 4096, 8192, prep, a_mirror),
#endif
#if defined(HAS_ARGBATTENUATEROW_AVX2)
  K("a_atten", "", 4, 4, 1024, 2048, prep, a_atten),
#endif
#if defined(HAS_YUY2TOYROW_AVX2)
  K("a_yuy2toy", "", 2, 1, 2048, 4096, prep, a_yuy2toy),
#endif
#if defined(HAS_SPLITUVROW_AVX2)
  K("a_splituv", "", 2, 1, 2048, 4096, prep, a_splituv),
#endif
#if defined(HAS_MERGEUVROW_AVX2)
  K("a_mergeuv", "", 1, 2, 2048, 4096, prep, a_mergeuv),
#endif
#if defined(HAS_HALFFLOATROW_AVX2)
  K("a_halffloat", "", 2, 2, 2048, 4096, prep, a_halffloat),
#endif
#if defined(HAS_INTERPOLATEROW_AVX2)
  K("a_interp", "", 1, 1, 4096, 8192, prep, a_interp),
#endif
#if defined(HAS_ARGBSHUFFLEROW_AVX2)
  K("a_shuffle", "", 4, 4, 1024, 2048, prep, a_shuffle),
#endif
#if defined(HAS_SCALEROWDOWN2_AVX2)
  K("a_down2", "", 2, 1, 2048, 4096, prep, a_down2),
#endif
#if defined(HAS_ARGBTORGB24ROW_AVX2)
  K("a_torgb24", "", 4, 3, 1024, 2048, prep, a_torgb24),
#endif
};
NK(KERNELS);
