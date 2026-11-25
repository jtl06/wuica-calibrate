/* SPDX-License-Identifier: BSD-3-Clause */
/* Hand-written config.h for the hold-out driver: float build, smallft FFT, no SIMD override in resample.c (the driver includes
   resample_sse.h separately under renamed symbols). */
#define FLOATING_POINT 1
#define USE_SMALLFT 1
#define EXPORT
#define HAVE_STDINT_H 1
