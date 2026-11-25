/* SPDX-License-Identifier: BSD-3-Clause */
/* Hand-written stand-in for vectorscan's cmake-generated config.h (cmake/config.h.in): x86-64 Linux, non-fat runtime.
   BUILD_AVX2 lets util/arch/x86/x86.h select 256-bit SuperVectors when the compiler targets AVX2 (-march=x86-64-v3 builds);
   the default builds get the 128-bit paths (with -msse4.2, vectorscan's own x86 baseline). BUILD_AVX512 is not defined, so the x86-64-v4 builds use the AVX2 paths. */
#ifndef CONFIG_H_
#define CONFIG_H_
#define ARCH_64_BIT
#define ARCH_X86_64
#define BUILD_AVX2
#define HAVE_CC_BUILTIN_ASSUME_ALIGNED
#define HAVE_CXX_BUILTIN_ASSUME_ALIGNED
#define HAVE_CXX_X86INTRIN_H
#define HAVE_C_X86INTRIN_H
#define HAVE_MMAP
#define HAVE_POSIX_MEMALIGN
#define HAVE_UNISTD_H
#ifndef __clang__ /* clang rejects the guarded immediate-operand intrinsics before folding */
#define HAVE__BUILTIN_CONSTANT_P
#endif
#define HS_OPTIMIZE
#define RELEASE_BUILD
#endif /* CONFIG_H_ */
