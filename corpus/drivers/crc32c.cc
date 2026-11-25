/* SPDX-License-Identifier: MIT */ // crc32c (Google, BSD-3-Clause): ExtendSse42 (three interleaved CRC32 streams) and ExtendPortable (table-driven).
#include "harness.h"
#include <cstddef>
namespace crc32c { uint32_t ExtendSse42(uint32_t, const uint8_t *, size_t); uint32_t ExtendPortable(uint32_t, const uint8_t *, size_t); }
static void rs(long n) { SINK += crc32c::ExtendSse42(0, IN, n); }
static void rp(long n) { SINK += crc32c::ExtendPortable(0, IN, n); }
const kernel KERNELS[] = { K("sse42", "ExtendSse42", 1, 0, 4096, 8192, 0, rs), K("portable", "ExtendPortable", 1, 0, 4096, 8192, 0, rp) };
NK(KERNELS);
