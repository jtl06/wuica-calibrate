/* SPDX-License-Identifier: Apache-2.0 OR MIT */
// Hand-written replacement for the config.h that HACL*'s configure script generates (x86-64, gcc/clang): 128- and 256-bit
// vector code and the native 128-bit integer type. The vector files get -mavx / -mavx -mavx2 per file, as in its Makefile.
#define HACL_CAN_COMPILE_VEC128 1
#define HACL_CAN_COMPILE_VEC256 1
#define HACL_CAN_COMPILE_UINT128 1
