/* SPDX-License-Identifier: BSD-3-Clause */
/* Hand-written config.h for the hold-out driver: float build, no run-time CPU detection (no OPUS_HAVE_RTCD, no PRESUME macros),
   so the generic macros resolve to the _c functions in every configuration and the driver calls the _sse / _avx2 symbols
   directly. */
#define OPUS_BUILD 1
#define VAR_ARRAYS 1
#define HAVE_LRINT 1
#define HAVE_LRINTF 1
#define HAVE_STDINT_H 1
#define HAVE_DLFCN_H 1
#define OPUS_X86_MAY_HAVE_SSE 1
#define OPUS_X86_MAY_HAVE_SSE2 1
#define OPUS_X86_MAY_HAVE_AVX2 1
#define CPU_INFO_BY_ASM 1
#define PACKAGE_VERSION "holdout"
