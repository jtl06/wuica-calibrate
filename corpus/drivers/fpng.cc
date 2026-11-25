/* SPDX-License-Identifier: MIT */ // fpng (Unlicense / public domain): CRC-32 (slice-by-4 tables and PCLMUL fold-by-1), Adler-32 (SSE4.1 and scalar) and the
// encoder's "up" scanline filter (SSE4.1 and the 3/4-channel scalar loops). fpng.cpp is included here (the functions are static;
// the whole binary is compiled with -msse4.1 -mpclmul as fpng's own build does). Instead of fpng_init()'s cpuid probe, the
// cpu_info flags are set in the driver: run() selects the SSE4.1 or the scalar path of apply_filter explicitly.
#include "fpng.cpp"
#include "harness.h"

using namespace fpng;
static void prep(long n) {
  (void)n;
  g_cpu_info.m_initialized = g_cpu_info.m_has_sse = g_cpu_info.m_has_sse2 = g_cpu_info.m_has_sse3 = true;
  g_cpu_info.m_has_ssse3 = g_cpu_info.m_has_sse41 = g_cpu_info.m_has_pclmulqdq = true;
}
static void crc_s4(long n) { SINK += crc32_slice_by_4(IN, (size_t)n, 1); }
static void crc_clmul(long n) { SINK += crc32_pclmul(IN, (size_t)n, 1); }
static void adler_sse(long n) { SINK += adler32_sse_16(IN, (size_t)n, 1); }
static void adler_c(long n) { SINK += fpng_adler32_scalar(IN, (size_t)n, 1); }
static void up_sse(long n) {
  g_cpu_info.m_has_sse41 = true;
  apply_filter(2, (int)(n / 4), 1, 4, (uint32_t)n, IN, AUX, OUT), SINK += OUT[n];
}
static void up_c4(long n) {
  g_cpu_info.m_has_sse41 = false;
  apply_filter(2, (int)(n / 4), 1, 4, (uint32_t)n, IN, AUX, OUT), SINK += OUT[n];
}
static void up_c3(long n) {
  g_cpu_info.m_has_sse41 = false;
  apply_filter(2, (int)(n / 3), 1, 3, (uint32_t)n, IN, AUX, OUT), SINK += OUT[n];
}

const kernel KERNELS[] = {
  K("crc32_slice4", "", 1, 0, 2048, 4096, prep, crc_s4),
  K("crc32_pclmul", "", 1, 0, 2048, 4096, prep, crc_clmul),
  K("adler32_sse41", "", 1, 0, 2048, 4096, prep, adler_sse),
  K("adler32_scalar", "", 1, 0, 2048, 4096, prep, adler_c),
  K("filter_up_sse41", "", 1, 1, 2048, 4096, prep, up_sse),
  K("filter_up_c4", "", 1, 1, 2048, 4096, prep, up_c4),
  K("filter_up_c3", "", 1, 1, 3072, 6144, prep, up_c3),
};
NK(KERNELS);
