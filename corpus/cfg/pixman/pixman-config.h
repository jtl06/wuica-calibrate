/* SPDX-License-Identifier: MIT */
/* hand-written for the hold-out driver (subset of what pixman's meson.build sets on x86-64 Linux with GCC/Clang): SSE2 only */
#define PACKAGE "foo"
#define SIZEOF_LONG 8
#define USE_SSE2 1
#define USE_GCC_INLINE_ASM 1
#define HAVE_PTHREADS 1
#define HAVE_BUILTIN_CLZ 1
#define HAVE_GCC_VECTOR_EXTENSIONS 1
#define TLS __thread
#define TOOLCHAIN_SUPPORTS_ATTRIBUTE_CONSTRUCTOR 1
#define TOOLCHAIN_SUPPORTS_ATTRIBUTE_DESTRUCTOR 1
#define HAVE_GETAUXVAL 1
#define HAVE_SYS_MMAN_H 1
#define HAVE_MPROTECT 1
#define HAVE_GETPAGESIZE 1
