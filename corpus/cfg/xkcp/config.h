/* SPDX-License-Identifier: CC0-1.0 */
/* hand-written replacement for XKCP's generated config.h (hold-out drivers): fully unrolled rounds in the SIMD implementations */
#define XKCP_has_KeccakP1600
#define XKCP_has_KeccakP1600times4
#define KeccakP1600times4_AVX2_implementation_config "all rounds unrolled"
#define KeccakP1600times4_AVX2_fullUnrolling
