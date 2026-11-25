/* SPDX-License-Identifier: MIT */
// Forced include (-include vec_sse2.h) for the second compilation of ggml-cpu/vec.cpp with -mno-avx: its SSE2 paths get
// their own symbol names so that they link next to the AVX2 compilation.
#pragma once
#define ggml_vec_dot_f32 ggml_vec_dot_f32_sse2
#define ggml_vec_dot_bf16 ggml_vec_dot_bf16_sse2
#define ggml_vec_dot_f16 ggml_vec_dot_f16_sse2
#define ggml_vec_dot_f16_f32 ggml_vec_dot_f16_f32_sse2
#define ggml_vec_silu_f32 ggml_vec_silu_f32_sse2
#define ggml_vec_swiglu_f32 ggml_vec_swiglu_f32_sse2
#define ggml_vec_gelu_quick_f32 ggml_vec_gelu_quick_f32_sse2
#define ggml_vec_geglu_quick_f32 ggml_vec_geglu_quick_f32_sse2
#define ggml_vec_cvar_f32 ggml_vec_cvar_f32_sse2
#define ggml_vec_soft_max_f32 ggml_vec_soft_max_f32_sse2
#define ggml_vec_log_soft_max_f32 ggml_vec_log_soft_max_f32_sse2
#define ggml_table_gelu_f16 ggml_table_gelu_f16_sse2
#define ggml_table_gelu_quick_f16 ggml_table_gelu_quick_f16_sse2
