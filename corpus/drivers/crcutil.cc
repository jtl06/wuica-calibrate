/* SPDX-License-Identifier: MIT */ // crcutil (Apache-2.0; rurban/crcutil, the export of code.google.com/p/crcutil): table-driven CRC loops of
// crcutil::GenericCrc, instantiated here for CRC-32C as GenericCrc<uint32, uint32, uint64, 4> (32-bit table entries, 64-bit
// reads, 4-way interleave; 2 x 8 KiB tables) and called through a subclass that exposes the protected loops: CrcByte,
// CrcByteUnrolled (4 bytes per iteration), CrcByteWord (CRC-sized words, byte steps), CrcWord (4 words per iteration,
// 8 table lookups per word) and the generic C++ CrcMultiword (4 interleaved CRCs over 32 bytes per iteration). Also the
// inline-assembly CrcMultiword of GenericCrc<uint64, uint64, uint64, 4> (code/multiword_64_64_gcc_amd64_asm.cc, CRC-64/XZ
// polynomial; 16 KiB interleaved table, so n2 = 4096; reached from the CrcMultiword specialization by a call or
// conditional tail jump). Wrappers are `flatten` so the loops sit in them.
// gcc -O2 / -O2-v3 keep the per-byte table steps of CrcByteWord, CrcWord and CrcMultiword as inner loops (flat elsewhere).
// Not used: Crc32cSSE4 (the crc32-instruction loop runs a fixed 21 iterations per 4 KiB 3-stripe block, nested in the
// block loop; the 32 KiB block exceeds the L1 budget), CrcBlockword (15 KiB stripes), the 128-bit SSE2 multiword (32 KiB
// tables).
#include "harness.h"
#include "generic_crc.h"
using namespace crcutil;
typedef GenericCrc<uint32, uint32, uint64, 4> G32;
struct C32 : G32 {
  C32() : G32(0x82f63b78u, 32, true) {}
  using G32::CrcByte; using G32::CrcByteUnrolled; using G32::CrcByteWord; using G32::CrcWord; using G32::CrcMultiword;
};
typedef GenericCrc<uint64, uint64, uint64, 4> G64;
static C32 c32;
static G64 g64(0xc96c5795d7870f42ull, 64, true);
#define FLAT extern "C" __attribute__((noinline, used, flatten))
FLAT uint32 k_byte(const void *p, size_t n) { return c32.CrcByte(p, n, 1); }
FLAT uint32 k_byte_unrolled(const void *p, size_t n) { return c32.CrcByteUnrolled(p, n, 1); }
FLAT uint32 k_byte_word(const void *p, size_t n) { return c32.CrcByteWord(p, n, 1); }
FLAT uint32 k_word(const void *p, size_t n) { return c32.CrcWord(p, n, 1); }
FLAT uint32 k_multiword(const void *p, size_t n) { return c32.CrcMultiword(p, n, 1); }
static void rb(long n) { SINK += k_byte(IN, n); }
static void rbu(long n) { SINK += k_byte_unrolled(IN, n); }
static void rbw(long n) { SINK += k_byte_word(IN, n); }
static void rw(long n) { SINK += k_word(IN, n); }
static void rmw(long n) { SINK += k_multiword(IN, n); }
static void rasm(long n) { SINK += g64.CrcDefault(IN, n, 1); }
const kernel KERNELS[] = {
  K("byte", "k_byte", 1, 0, 4096, 8192, 0, rb),
  K("byte_unrolled", "k_byte_unrolled", 1, 0, 4096, 8192, 0, rbu),
  K("byte_word", "k_byte_word", 1, 0, 4096, 8192, 0, rbw),
  K("word", "k_word", 1, 0, 4096, 8192, 0, rw),
  K("multiword", "k_multiword", 1, 0, 4096, 8192, 0, rmw),
  K("multiword64_asm", "_ZNK7crcutil10GenericCrcImmmLi4EE20CrcMultiwordGccAmd64EPKvmRKm", 1, 0, 2048, 4096, 0, rasm),
};
NK(KERNELS);
