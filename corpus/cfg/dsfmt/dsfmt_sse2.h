/* SPDX-License-Identifier: BSD-3-Clause */
// dSFMT.c compiled a second time as the SSE2 variant (HAVE_SSE2), with its public symbols renamed.
#define HAVE_SSE2 1
#define dsfmt_global_data dsfmt_sse2_global_data
#define dsfmt_get_idstring dsfmt_sse2_get_idstring
#define dsfmt_get_min_array_size dsfmt_sse2_get_min_array_size
#define dsfmt_gen_rand_all dsfmt_sse2_gen_rand_all
#define dsfmt_fill_array_close1_open2 dsfmt_sse2_fill_array_close1_open2
#define dsfmt_fill_array_open_close dsfmt_sse2_fill_array_open_close
#define dsfmt_fill_array_close_open dsfmt_sse2_fill_array_close_open
#define dsfmt_fill_array_open_open dsfmt_sse2_fill_array_open_open
#define dsfmt_chk_init_gen_rand dsfmt_sse2_chk_init_gen_rand
#define dsfmt_chk_init_by_array dsfmt_sse2_chk_init_by_array
