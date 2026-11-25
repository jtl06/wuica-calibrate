/* SPDX-License-Identifier: BSD-3-Clause */
// SFMT.c, portable build: only its static gen_rand_array is renamed, so that the three builds' copies (gcc and clang do
// not always inline it into sfmt_fill_array32) are distinguishable in the binary.
#define gen_rand_array sfmt_c_gen_rand_array
