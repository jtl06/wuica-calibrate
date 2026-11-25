/* SPDX-License-Identifier: MIT */ // CRC++ (BSD-3-Clause): header-only CRC::Calculate, each instantiation in a NOINLINE function here. Table-driven byte loops
// (CRC::Table, 256 entries) for CRC-32 (reflected), CRC-32/BZIP2 (direct), CRC-16/CCITT-FALSE (direct, 16-bit), CRC-64/ECMA
// (direct, 64-bit), CRC-8 (direct, 8-bit) and CRC-5/EPC (sub-byte width: shifted 8-bit remainder), and the table-less
// bit-by-bit loops (CRCPP_BRANCHLESS: multiply by the top/bottom bit instead of a data-dependent branch; 8 steps per byte)
// for CRC-32, CRC-16/CCITT-FALSE and CRC-5/EPC (the three code paths of CalculateRemainder); gcc -O2 / -O2-v3 keep the
// 8-step bit loop as an inner loop (flat in the other builds). Wrappers are `flatten` for gcc; for clang, whose flatten is not
// recursive, the header's functions are made always_inline (#pragma clang attribute).
#define CRCPP_USE_CPP11
#define CRCPP_BRANCHLESS
#define CRCPP_INCLUDE_ESOTERIC_CRC_DEFINITIONS
#include "harness.h"
#ifdef __clang__ // clang's flatten is not recursive: make the library's functions always_inline instead
#pragma clang attribute push(__attribute__((always_inline)), apply_to = function)
#endif
#include "CRC.h"
#ifdef __clang__
#pragma clang attribute pop
#endif
static const CRC::Table<uint32_t, 32> T32(CRC::CRC_32());
static const CRC::Table<uint32_t, 32> T32B(CRC::CRC_32_BZIP2());
static const CRC::Table<uint16_t, 16> T16(CRC::CRC_16_CCITTFALSE());
static const CRC::Table<uint64_t, 64> T64(CRC::CRC_64());
static const CRC::Table<uint8_t, 8> T8(CRC::CRC_8());
static const CRC::Table<uint8_t, 5> T5(CRC::CRC_5_EPC());
extern "C" __attribute__((noinline, used, flatten)) uint32_t k_tbl32(const void *p, size_t n) { return CRC::Calculate(p, n, T32); }
extern "C" __attribute__((noinline, used, flatten)) uint32_t k_tbl32_bzip2(const void *p, size_t n) { return CRC::Calculate(p, n, T32B); }
extern "C" __attribute__((noinline, used, flatten)) uint16_t k_tbl16(const void *p, size_t n) { return CRC::Calculate(p, n, T16); }
extern "C" __attribute__((noinline, used, flatten)) uint64_t k_tbl64(const void *p, size_t n) { return CRC::Calculate(p, n, T64); }
extern "C" __attribute__((noinline, used, flatten)) uint8_t k_tbl8(const void *p, size_t n) { return CRC::Calculate(p, n, T8); }
extern "C" __attribute__((noinline, used, flatten)) uint8_t k_tbl5(const void *p, size_t n) { return CRC::Calculate(p, n, T5); }
extern "C" __attribute__((noinline, used, flatten)) uint32_t k_bit32(const void *p, size_t n) { return CRC::Calculate(p, n, CRC::CRC_32()); }
extern "C" __attribute__((noinline, used, flatten)) uint16_t k_bit16(const void *p, size_t n) { return CRC::Calculate(p, n, CRC::CRC_16_CCITTFALSE()); }
extern "C" __attribute__((noinline, used, flatten)) uint8_t k_bit5(const void *p, size_t n) { return CRC::Calculate(p, n, CRC::CRC_5_EPC()); }
#define R(fn, f) static void fn(long n) { SINK += f(IN, (size_t)n); }
R(rt32, k_tbl32) R(rt32b, k_tbl32_bzip2) R(rt16, k_tbl16) R(rt64, k_tbl64) R(rt8, k_tbl8) R(rt5, k_tbl5)
R(rb32, k_bit32) R(rb16, k_bit16) R(rb5, k_bit5)
const kernel KERNELS[] = {
  K("table_crc32", "k_tbl32", 1, 0, 4096, 8192, 0, rt32),
  K("table_crc32_bzip2", "k_tbl32_bzip2", 1, 0, 4096, 8192, 0, rt32b),
  K("table_crc16_ccitt", "k_tbl16", 1, 0, 4096, 8192, 0, rt16),
  K("table_crc64_ecma", "k_tbl64", 1, 0, 4096, 8192, 0, rt64),
  K("table_crc8", "k_tbl8", 1, 0, 4096, 8192, 0, rt8),
  K("table_crc5_epc", "k_tbl5", 1, 0, 4096, 8192, 0, rt5),
  K("bitwise_crc32", "k_bit32", 1, 0, 1024, 2048, 0, rb32),
  K("bitwise_crc16_ccitt", "k_bit16", 1, 0, 1024, 2048, 0, rb16),
  K("bitwise_crc5_epc", "k_bit5", 1, 0, 1024, 2048, 0, rb5),
};
NK(KERNELS);
