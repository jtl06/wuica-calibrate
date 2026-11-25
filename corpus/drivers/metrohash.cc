/* SPDX-License-Identifier: MIT */ // MetroHash (Apache-2.0): the 32-byte block loops (four 64-bit lanes) of metrohash64_1 and metrohash128_1 (one-shot, state in
// registers), the streaming MetroHash64::Update and MetroHash128::Update (state in the object), and metrohash128crc_1 (the
// lanes mixed with the SSE4.2 crc32 instruction; metrohash128crc.cpp is compiled with -msse4.2). metrohash64_2/128_2/128crc_2
// and the static Hash() members repeat these loops with other constants, so they are not used.
#include "harness.h"
#include "metrohash.h"
static uint8_t out[16];
static void r64(long n) { metrohash64_1(IN, (uint64_t)n, 1, out); SINK += out[0]; }
static void r128(long n) { metrohash128_1(IN, (uint64_t)n, 1, out); SINK += out[0]; }
static void rcrc(long n) { metrohash128crc_1(IN, (uint64_t)n, 1, out); SINK += out[0]; }
static void ru64(long n) { MetroHash64 h(1); h.Update(IN, (uint64_t)n); h.Finalize(out); SINK += out[0]; }
static void ru128(long n) { MetroHash128 h(1); h.Update(IN, (uint64_t)n); h.Finalize(out); SINK += out[0]; }
const kernel KERNELS[] = {
  K("metrohash64", "_Z13metrohash64_1PKhmjPh", 1, 0, 6144, 12288, 0, r64),
  K("metrohash128", "_Z14metrohash128_1PKhmjPh", 1, 0, 6144, 12288, 0, r128),
  K("metrohash128crc", "_Z17metrohash128crc_1PKhmjPh", 1, 0, 6144, 12288, 0, rcrc),
  K("update64", "_ZN11MetroHash646UpdateEPKhm", 1, 0, 6144, 12288, 0, ru64),
  K("update128", "_ZN12MetroHash1286UpdateEPKhm", 1, 0, 6144, 12288, 0, ru128),
};
NK(KERNELS);
