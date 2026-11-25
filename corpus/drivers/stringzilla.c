/* SPDX-License-Identifier: MIT */ // StringZilla (Apache-2.0, A. Vardanian), v6 C headers: the serial, Westmere (SSE4.2/AES) and Haswell (AVX2) backends are
// defined in this file (STRINGZILLA_TARGET_*; each backend header scopes its kernels with its own target pragma, so the default
// x86-64 builds compile them too) and called directly through a volatile function-pointer table (no runtime dispatch, and the
// exported kernels are not inlined into the harness). Haystack: n bytes of lowercase letters, space and punctuation; needles
// and byte sets use only uppercase letters and <>&" so nothing matches and every search scans the whole haystack.
// Kernels: find_byte (SWAR / AVX2), 4-byte find (SWAR, sz_find_4byte_serial_), 16-byte find (serial Boyer-Moore-Horspool
// with the Raita first/mid/last check, sz_find_horspool_upto_256bytes_serial_; SSE4.2 and AVX2 three-byte filters), byte-set
// find (bitset per byte / AVX2 nibble-shuffle, sz_find_byteset_haswell_), the 64-bit AES-NI hash (sz_hash_westmere) and
// the AVX2 byte sum (sz_bytesum_haswell).
// (sz_hash_serial was dropped: its block loop calls the out-of-line AES/shuffle emulation helpers.)
#define STRINGZILLA_HEADER_ONLY 0
#define STRINGZILLA_TARGET_SERIAL 1
#define STRINGZILLA_TARGET_WESTMERE 1
#define STRINGZILLA_TARGET_HASWELL 1
#define STRINGZILLA_TARGET_GOLDMONT 0
#define STRINGZILLA_TARGET_SKYLAKE 0
#define STRINGZILLA_TARGET_ICELAKE 0
#include "harness.h"
#include "stringzilla/find.h"
#include "stringzilla/hash.h"
// non-header-only units include the backend headers themselves (find.h/hash.h pull them in only when header-only)
#include "stringzilla/find/serial.h"
#include "stringzilla/find/westmere.h"
#include "stringzilla/find/haswell.h"
#include "stringzilla/hash/westmere.h"
#include "stringzilla/hash/haswell.h"

typedef sz_status_t (*find_fn)(sz_cptr_t, sz_size_t, sz_cptr_t, sz_size_t, sz_cptr_t *, sz_stream_t);
typedef sz_status_t (*byte_fn)(sz_cptr_t, sz_size_t, sz_cptr_t, sz_cptr_t *, sz_stream_t);
typedef sz_status_t (*set_fn)(sz_cptr_t, sz_size_t, sz_byteset_t const *, sz_cptr_t *, sz_stream_t);
typedef sz_status_t (*hash_fn)(sz_cptr_t, sz_size_t, sz_u64_t, sz_u64_t *, sz_stream_t);
static find_fn volatile FIND[3] = {sz_find_serial, sz_find_westmere, sz_find_haswell};
static byte_fn volatile BYTE[2] = {sz_find_byte_serial, sz_find_byte_haswell};
static set_fn volatile SET[2] = {sz_find_byteset_serial, sz_find_byteset_haswell};
static hash_fn volatile HASH[1] = {sz_hash_westmere};
typedef sz_status_t (*sum_fn)(sz_cptr_t, sz_size_t, sz_u64_t *, sz_stream_t);
static sum_fn volatile SUM[1] = {sz_bytesum_haswell};

static const char NEEDLE[] = "QUANTIZEDXYLOPHN"; // 16 bytes, prefixes of 4 used as well
static sz_byteset_t SETV;
static void prep(long n) {
  static const char alpha[] = "abcdefghijklmnopqrstuvwxyz abcdefghijklmnopqrstuvwxyz  ,.";
  uint32_t x = 12345;
  for (long i = 0; i < n + 128; i++) x = x * 1103515245u + 12345u, IN[i] = alpha[(x >> 16) % (sizeof alpha - 1)];
  sz_byteset_init(&SETV);
  for (const char *c = "<>&\"QZ"; *c; c++) sz_byteset_add(&SETV, *c);
}
static void find(int f, long n, sz_size_t k) {
  sz_cptr_t m = 0;
  FIND[f]((sz_cptr_t)IN, (sz_size_t)n, NEEDLE, k, &m, 0);
  SINK += (uintptr_t)m;
}
static void fs4(long n) { find(0, n, 4); }
static void fs16(long n) { find(0, n, 16); }
static void fw16(long n) { find(1, n, 16); }
static void fh16(long n) { find(2, n, 16); }
static void byte(int f, long n) { sz_cptr_t m = 0; BYTE[f]((sz_cptr_t)IN, (sz_size_t)n, NEEDLE, &m, 0); SINK += (uintptr_t)m; }
static void bs(long n) { byte(0, n); }
static void bh(long n) { byte(1, n); }
static void set(int f, long n) { sz_cptr_t m = 0; SET[f]((sz_cptr_t)IN, (sz_size_t)n, &SETV, &m, 0); SINK += (uintptr_t)m; }
static void ss(long n) { set(0, n); }
static void sh(long n) { set(1, n); }
static void hash(int f, long n) { sz_u64_t h = 0; HASH[f]((sz_cptr_t)IN, (sz_size_t)n, 42, &h, 0); SINK += h; }
static void hw(long n) { hash(0, n); }
static void sum(long n) { sz_u64_t c = 0; SUM[0]((sz_cptr_t)IN, (sz_size_t)n, &c, 0); SINK += c; }
const kernel KERNELS[] = {
  K("find_byte_serial", "sz_find_byte_serial", 1, 0, 8192, 16384, prep, bs),
  K("find_byte_haswell", "sz_find_byte_haswell", 1, 0, 8192, 16384, prep, bh),
  K("find4_serial_swar", "sz_find_4byte_serial_", 1, 0, 8192, 16384, prep, fs4),
  K("find16_serial_horspool", "sz_find_horspool_upto_256bytes_serial_", 1, 0, 8192, 16384, prep, fs16),
  K("find16_westmere", "sz_find_westmere", 1, 0, 8192, 16384, prep, fw16),
  K("find16_haswell", "sz_find_haswell", 1, 0, 8192, 16384, prep, fh16),
  K("find_byteset_serial", "sz_find_byteset_serial", 1, 0, 8192, 16384, prep, ss),
  K("find_byteset_haswell", "sz_find_byteset_haswell_", 1, 0, 8192, 16384, prep, sh),
  K("hash_westmere_aes", "sz_hash_westmere", 1, 0, 8192, 16384, prep, hw),
  K("bytesum_haswell", "sz_bytesum_haswell", 1, 0, 8192, 16384, prep, sum),
};
NK(KERNELS);
