/* SPDX-License-Identifier: MIT */ // cityhash (MIT): CityHash32, CityHash64, CityHash128 and the SSE4.2 CRC32 variant CityHashCrc128 (its loop is in
// CityHashCrc256Long, shared with CityHashCrc256) of src/city.cc (compiled with -msse4.2, needed for the Crc functions).
#include "harness.h"
#include "city.h"
#include "citycrc.h"
#define S ((const char *)IN)
static void r32(long n) { SINK += CityHash32(S, n); }
static void r64(long n) { SINK += CityHash64(S, n); }
static void r128(long n) { uint128 h = CityHash128(S, n); SINK += Uint128Low64(h) ^ Uint128High64(h); }
static void rc128(long n) { uint128 h = CityHashCrc128(S, n); SINK += Uint128Low64(h) ^ Uint128High64(h); }
const kernel KERNELS[] = {
  K("cityhash32", "_Z10CityHash32PKcm", 1, 0, 5120, 10240, 0, r32),
  K("cityhash64", "_Z10CityHash64PKcm", 1, 0, 6144, 12288, 0, r64),
  K("cityhash128", "_Z19CityHash128WithSeedPKcmSt4pairImmE", 1, 0, 6144, 12288, 0, r128),
  K("cityhashcrc128", "_ZL18CityHashCrc256LongPKcmjPm", 1, 0, 7680, 15360, 0, rc128),
};
NK(KERNELS);
