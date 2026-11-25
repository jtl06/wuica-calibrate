/* SPDX-License-Identifier: BSD-2-Clause */
/* hand-written for the hold-out driver (from opj_config_private.h.cmake.in; Linux x86-64, glibc) */
#define OPJ_PACKAGE_VERSION "2.5.4"
#define _LARGEFILE_SOURCE
#define _LARGE_FILES
#define _FILE_OFFSET_BITS 64
#define OPJ_HAVE_FSEEKO ON
#define OPJ_HAVE_MALLOC_H
#define OPJ_HAVE_ALIGNED_ALLOC
#define OPJ_HAVE_MEMALIGN
#define OPJ_HAVE_POSIX_MEMALIGN
#if !defined(_POSIX_C_SOURCE)
#if defined(OPJ_HAVE_FSEEKO) || defined(OPJ_HAVE_POSIX_MEMALIGN)
#define _POSIX_C_SOURCE 200112L
#endif
#endif
