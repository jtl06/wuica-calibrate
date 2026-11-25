/* SPDX-License-Identifier: MIT */ // xz / liblzma (0BSD): CRC-32 and CRC-64 (generic slice-by-8/slice-by-4 table loops, the static functions of crc32_fast.c and
// crc64_fast.c included here; CLMUL folding loops from crc32_fast.c / crc64_fast.c compiled with -mpclmul as separate objects,
// renamed xz_crc32_clmul / xz_crc64_clmul) and the delta filter (encode copy and decode in place, the static functions of
// delta_encoder.c / delta_decoder.c, distance 4).
#include "harness.h"
#include "crc32_fast.c"
#include "crc64_fast.c"
#include "delta_encoder.c"
#include "delta_decoder.c"
uint32_t xz_crc32_clmul(const uint8_t *buf, size_t size, uint32_t crc);
uint64_t xz_crc64_clmul(const uint8_t *buf, size_t size, uint64_t crc);
// the coder setup functions of delta_*.c are never called; these stand in for the rest of liblzma at link time
lzma_ret lzma_delta_coder_init(lzma_next_coder *next, const lzma_allocator *a, const lzma_filter_info *f) { (void)next, (void)a, (void)f; return LZMA_PROG_ERROR; }
void *lzma_alloc(size_t size, const lzma_allocator *a) { (void)size, (void)a; return NULL; }
void lzma_free(void *ptr, const lzma_allocator *a) { (void)ptr, (void)a; }
uint64_t lzma_delta_coder_memusage(const void *o) { (void)o; return 0; }
lzma_ret lzma_next_filter_update(lzma_next_coder *next, const lzma_allocator *a, const lzma_filter *f) { (void)next, (void)a, (void)f; return LZMA_PROG_ERROR; }
static lzma_delta_coder DC;
static void prep(long n) { for (long i = 0; i < n; i++) IN[i] = (unsigned char)(i * 131u + (i >> 7)); DC.distance = 4; }
static void c32g(long n) { SINK += lzma_crc32_generic(IN, (size_t)n, 1); }
static void c64g(long n) { SINK += lzma_crc64_generic(IN, (size_t)n, 1); }
static void c32c(long n) { SINK += xz_crc32_clmul(IN, (size_t)n, 1); }
static void c64c(long n) { SINK += xz_crc64_clmul(IN, (size_t)n, 1); }
static void denc(long n) { copy_and_encode(&DC, IN, OUT, (size_t)n); SINK += OUT[n - 1]; }
static void ddec(long n) { decode_buffer(&DC, OUT, (size_t)n); SINK += OUT[n - 1]; }
const kernel KERNELS[] = {
  K("crc32_generic", "lzma_crc32_generic", 1, 0, 4096, 8192, prep, c32g),
  K("crc64_generic", "lzma_crc64_generic", 1, 0, 4096, 8192, prep, c64g),
  K("crc32_clmul", "crc32_arch_optimized", 1, 0, 4096, 8192, prep, c32c),
  K("crc64_clmul", "crc64_arch_optimized", 1, 0, 4096, 8192, prep, c64c),
  K("delta_encode", "copy_and_encode", 1, 1, 4096, 8192, prep, denc),
  K("delta_decode", "decode_buffer", 0, 1, 4096, 8192, prep, ddec),
};
NK(KERNELS);
