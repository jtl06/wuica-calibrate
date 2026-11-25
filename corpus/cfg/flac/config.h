/* SPDX-License-Identifier: BSD-3-Clause */
/* Hand-written config.h for the hold-out driver (from config.cmake.h.in): x86-64 Linux, x86 intrinsics with AVX2/FMA enabled
   (the intrinsic files use target attributes, so no per-file flags), 32-bit words, no Ogg. */
#define CPU_IS_BIG_ENDIAN 0
#define CPU_IS_LITTLE_ENDIAN 1
#define ENABLE_64_BIT_WORDS 0
#define OGG_FOUND 0
#define FLAC__HAS_OGG 0
#define FLAC__HAS_X86INTRIN 1
#define FLAC__HAS_NEONINTRIN 0
#define FLAC__HAS_A64NEONINTRIN 0
#define FLAC__SYS_LINUX 1
#define WITH_AVX 1
#define FLAC__USE_AVX
#define HAVE_LROUND 1
#define HAVE_STDINT_H 1
#define HAVE_INTTYPES_H 1
#define HAVE_STDLIB_H 1
#define HAVE_STRING_H 1
#define HAVE_FSEEKO 1
#define HAVE_CPUID_H 1
#define HAVE_BSWAP16 1
#define HAVE_BSWAP32 1
#define PACKAGE_VERSION "1.5.0"
