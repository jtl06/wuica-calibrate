/* SPDX-License-Identifier: BSD-3-Clause */
/* Hand-written config.h for the hold-out driver: float build with the SSE overrides (filters_sse.h, ltp_sse.h, vq_sse.h,
   cb_search_sse.h; SSE is baseline on x86-64), encoder and wideband enabled. */
#define FLOATING_POINT 1
#define _USE_SSE 1
#define EXPORT
#define HAVE_STDINT_H 1
#define VAR_ARRAYS 1
