/* SPDX-License-Identifier: BSD-3-Clause */
// crc32c build configuration (crc32c_config.h.in for x86-64 Linux with SSE4.2)
#ifndef CRC32C_CRC32C_CONFIG_H_
#define CRC32C_CRC32C_CONFIG_H_
#define BYTE_ORDER_BIG_ENDIAN 0
#define HAVE_BUILTIN_PREFETCH 1
#define HAVE_MM_PREFETCH 1
#define HAVE_SSE42 1
#define HAVE_ARM64_CRC32C 0
#define HAVE_STRONG_GETAUXVAL 0
#define HAVE_WEAK_GETAUXVAL 0
#define CRC32C_TESTS_BUILT_WITH_GLOG 0
#endif
