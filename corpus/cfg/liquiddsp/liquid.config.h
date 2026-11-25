/* SPDX-License-Identifier: MIT */
// Hand-written from cmake/liquid.config.h.in for the hold-out driver: x86 SIMD variants (SSE..AVX-512) compiled in, each with
// its own target attribute; the driver calls the variants directly (no run-time selection).
// Compile-time library information

#ifndef __CONFIG_H__
#define __CONFIG_H__

// library metadata
#define PROJECT_COPYRIGHT   "holdout"
#define PROJECT_LICENSE     "holdout"
#define PROJECT_AUTHOR      "holdout"
#define PROJECT_HOMEPAGE    "holdout"
#define PROJECT_DESCRIPTION "holdout"

// version information
// const char   version[]      = "holdout";
// unsigned int version_major  = @PROJECT_VERSION_MAJOR@;
// unsigned int version_minor  = @PROJECT_VERSION_MINOR@+0;
// unsigned int version_patch  = @PROJECT_VERSION_PATCH@+0;
// unsigned int version_tweak  = @PROJECT_VERSION_TWEAK@+0;

// set dynamic build info if enabled
#ifdef ENABLE_TIMESTAMPS
  #define BUILD_GITHASH     "holdout"
  #define BUILD_DATETIME    "holdout"
  #define BUILD_HOSTNAME    "holdout"
  #define BUILD_OS          "holdout"
  #define BUILD_ARCH        "holdout"
  #define BUILD_TOOLCHAIN   "holdout"

#else
  #define BUILD_GITHASH     "null"
  #define BUILD_DATETIME    "null"
  #define BUILD_HOSTNAME    "null"
  #define BUILD_OS          "null"
  #define BUILD_ARCH        "null"
  #define BUILD_TOOLCHAIN   "null"

#endif

// build type (Release, Debug, etc.)
#define BUILD_TYPE          "holdout"

// build environment (cmake, autotools, etc.)
#define BUILD_ENV           "holdout"

// target platform
#define TARGET_OS           "holdout"
#define TARGET_ARCH         "holdout"

// other compile-time options
#define LOGGING_ENABLED     0
#define LOGGING_LEVEL       0
#define COLOR_ENABLED       0

// SIMD extensions
#define BUILD_ALTIVEC       0
#define BUILD_NEON          0
#define BUILD_MMX           0
#define BUILD_SSE           1
#define BUILD_SSE2          1
#define BUILD_SSE3          1
#define BUILD_SSSE3         1
#define BUILD_SSE41         1
#define BUILD_SSE42         1
#define BUILD_AVX           1
#define BUILD_FMA3          1
#define BUILD_AVX2          1
#define BUILD_AVX512        1
#define BUILD_AMX           0
#define BUILD_AMX101        0
#define BUILD_AMX102        0

// other information
//#cmakedefine HAVE_GETOPT_LONG 1
//#cmakedefine HAVE_GETOPT_H
//#cmakedefine HAVE_MEMORY_H
//#cmakedefine HAVE_STDIO_H
//#cmakedefine HAVE_STDLIB_H
//#cmakedefine HAVE_LIBC
//#cmakedefine SIZEOF_INT @SIZEOF_INT@
//#cmakedefine01 fftw3f_FOUND

#endif // __CONFIG_H__

