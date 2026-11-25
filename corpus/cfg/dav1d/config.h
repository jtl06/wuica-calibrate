/* SPDX-License-Identifier: BSD-2-Clause */
/* hand-written for the hold-out driver (replaces meson's config.h): x86-64, 8 bits per component only, no assembly
 * (HAVE_ASM 0: the C templates are compiled and called directly, the NASM files are not used). */
#ifndef DAV1D_HOLDOUT_CONFIG_H
#define DAV1D_HOLDOUT_CONFIG_H
#define ARCH_AARCH64 0
#define ARCH_ARM 0
#define ARCH_LOONGARCH 0
#define ARCH_LOONGARCH32 0
#define ARCH_LOONGARCH64 0
#define ARCH_PPC64LE 0
#define ARCH_RISCV 0
#define ARCH_RV32 0
#define ARCH_RV64 0
#define ARCH_X86 1
#define ARCH_X86_32 0
#define ARCH_X86_64 1
#define CONFIG_8BPC 1
#define CONFIG_16BPC 0
#define CONFIG_LOG 0
#define CONFIG_MACOS_KPERF 0
#define ENDIANNESS_BIG 0
#define HAVE_ASM 0
#define HAVE_AVX512ICL 0
#define HAVE_C11_GENERIC 1
#define HAVE_CLOCK_GETTIME 1
#define HAVE_DLSYM 1
#define HAVE_POSIX_MEMALIGN 1
#define HAVE_UNISTD_H 1
#define STACK_ALIGNMENT 16
#define TRIM_DAV1D_LOG 0
#endif
