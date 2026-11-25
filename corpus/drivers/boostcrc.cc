/* SPDX-License-Identifier: MIT */ // Boost.CRC (BSL-1.0): header-only boost/crc.hpp, each instantiation in a NOINLINE function here. Table-driven byte loops of
// crc_optimal (process_bytes) for CRC-32 (reflected), CRC-16/CCITT-FALSE (direct), CRC-64/XZ (reflected, 64-bit) and CRC-8
// (direct, 8-bit), the augmented (shift-in) table loop of boost::augmented_crc<32>, the table-less bit loop of a sub-byte
// CRC (crc_optimal<5>, CRC-5/USB: crc_modulo_word_update per byte), and the run-time-parameterized bit-by-bit crc_basic<16>. The last two keep the 8-step bit loop as an inner loop at gcc
// -O2 / -O2-v3 (flat in the other builds). Wrappers are `flatten` for gcc; for clang, whose flatten is not recursive, the
// header's functions are made always_inline (#pragma clang attribute).
#include "harness.h"
#ifdef __clang__ // clang's flatten is not recursive: make the library's functions always_inline instead
#pragma clang attribute push(__attribute__((always_inline)), apply_to = function)
#endif
#include <boost/crc.hpp>
#ifdef __clang__
#pragma clang attribute pop
#endif
typedef boost::crc_optimal<64, 0x42F0E1EBA9EA3693ull, ~0ull, ~0ull, true, true> crc64_xz_type;
typedef boost::crc_optimal<8, 0x07, 0, 0, false, false> crc8_type;
typedef boost::crc_optimal<5, 0x05, 0x1F, 0x1F, true, true> crc5_usb_type;
template <class C> static inline typename C::value_type opt(const void *p, size_t n) { C c; c.process_bytes(p, n); return c.checksum(); }
extern "C" __attribute__((noinline, used, flatten)) uint32_t k_crc32(const void *p, size_t n) { return opt<boost::crc_32_type>(p, n); }
extern "C" __attribute__((noinline, used, flatten)) uint32_t k_ccitt(const void *p, size_t n) { return opt<boost::crc_ccitt_type>(p, n); }
extern "C" __attribute__((noinline, used, flatten)) uint64_t k_crc64(const void *p, size_t n) { return opt<crc64_xz_type>(p, n); }
extern "C" __attribute__((noinline, used, flatten)) uint32_t k_crc8(const void *p, size_t n) { return opt<crc8_type>(p, n); }
extern "C" __attribute__((noinline, used, flatten)) uint32_t k_crc5(const void *p, size_t n) { return opt<crc5_usb_type>(p, n); }
extern "C" __attribute__((noinline, used, flatten)) uint32_t k_augmented(const void *p, size_t n) { return boost::augmented_crc<32, 0x04C11DB7>(p, n); }
static boost::crc_basic<16> B(0x1021, 0xFFFF, 0, false, false);
extern "C" __attribute__((noinline, used, flatten)) uint32_t k_basic(const void *p, size_t n) { B.reset(); B.process_bytes(p, n); return B.checksum(); }
#define R(fn, f) static void fn(long n) { SINK += f(IN, (size_t)n); }
R(r32, k_crc32) R(r16, k_ccitt) R(r64, k_crc64) R(r8, k_crc8) R(r5, k_crc5) R(ra, k_augmented) R(rb, k_basic)
const kernel KERNELS[] = {
  K("crc32", "k_crc32", 1, 0, 4096, 8192, 0, r32),
  K("crc16_ccitt", "k_ccitt", 1, 0, 4096, 8192, 0, r16),
  K("crc64_xz", "k_crc64", 1, 0, 4096, 8192, 0, r64),
  K("crc8", "k_crc8", 1, 0, 4096, 8192, 0, r8),
  K("augmented_crc32", "k_augmented", 1, 0, 4096, 8192, 0, ra),
  K("subbyte_crc5_usb", "k_crc5", 1, 0, 1024, 2048, 0, r5),
  K("basic_crc16", "k_basic", 1, 0, 1024, 2048, 0, rb),
};
NK(KERNELS);
