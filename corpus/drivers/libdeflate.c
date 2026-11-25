/* SPDX-License-Identifier: MIT */ // libdeflate (MIT): Adler-32 (generic, SSE2, AVX2) and CRC-32 (slice-by-8, PCLMULQDQ, PCLMULQDQ/AVX, VPCLMULQDQ/AVX2; AVX-512
// variants in -v4 builds), the static per-ISA functions of lib/adler32.c and lib/crc32.c (included here) called directly.
#include "harness.h"
#include "adler32.c"
#include "crc32.c"
static void prep(long n) { for (long i = 0; i < n; i++) IN[i] = (unsigned char)(i * 131u + (i >> 7)); }
#define R(fn, f) static void fn(long n) { SINK += f(1, IN, (size_t)n); }
R(ag, adler32_generic) R(as, adler32_x86_sse2) R(aa, adler32_x86_avx2)
R(cs8, crc32_slice8) R(cp, crc32_x86_pclmulqdq) R(cpa, crc32_x86_pclmulqdq_avx) R(cva, crc32_x86_vpclmulqdq_avx2)
#if defined(__AVX512F__) && defined(adler32_x86_avx512_vl512_vnni) && defined(crc32_x86_vpclmulqdq_avx512_vl512)
R(a512, adler32_x86_avx512_vl512_vnni) R(c512, crc32_x86_vpclmulqdq_avx512_vl512)
#define AVX512K 1
#endif
const kernel KERNELS[] = {
  K("adler32_generic", "adler32_generic", 1, 0, 2048, 4096, prep, ag),
  K("adler32_sse2", "adler32_x86_sse2", 1, 0, 2048, 4096, prep, as),
  K("adler32_avx2", "adler32_x86_avx2", 1, 0, 2048, 4096, prep, aa),
  K("crc32_slice8", "crc32_slice8", 1, 0, 4096, 8192, prep, cs8),
  K("crc32_pclmul", "crc32_x86_pclmulqdq", 1, 0, 4096, 8192, prep, cp),
  K("crc32_pclmul_avx", "crc32_x86_pclmulqdq_avx", 1, 0, 4096, 8192, prep, cpa),
  K("crc32_vpclmul_avx2", "crc32_x86_vpclmulqdq_avx2", 1, 0, 4096, 8192, prep, cva),
#ifdef AVX512K
  K("adler32_avx512_vnni", "adler32_x86_avx512_vl512_vnni", 1, 0, 2048, 4096, prep, a512),
  K("crc32_vpclmul_avx512", "crc32_x86_vpclmulqdq_avx512_vl512", 1, 0, 4096, 8192, prep, c512),
#endif
};
NK(KERNELS);
