/* SPDX-License-Identifier: BSD-3-Clause */
// SFMT.c compiled a second/third time as the avx2 variant (HAVE_SSE2; the sse2 variant hides __AVX2__ so that SFMT.c picks
// SFMT-sse2.h even in -march=x86-64-v3 builds, the avx2 variant is compiled with -mavx2 and picks SFMT-avx256.h).
#define HAVE_SSE2 1
#define sfmt_get_idstring sfmt_avx2_get_idstring
#define sfmt_get_min_array_size32 sfmt_avx2_get_min_array_size32
#define sfmt_get_min_array_size64 sfmt_avx2_get_min_array_size64
#define sfmt_gen_rand_all sfmt_avx2_gen_rand_all
#define sfmt_fill_array32 sfmt_avx2_fill_array32
#define sfmt_fill_array64 sfmt_avx2_fill_array64
#define sfmt_init_gen_rand sfmt_avx2_init_gen_rand
#define sfmt_init_by_array sfmt_avx2_init_by_array
#define gen_rand_array sfmt_avx2_gen_rand_array /* static; renamed so the three builds' copies are distinguishable */
