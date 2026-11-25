/* SPDX-License-Identifier: MIT */ // t1ha (Zlib): Fast Positive Hash, the one-shot and streaming hashes of src/t1ha{0,1,2}.c and the AES-NI t1ha0 variants
// (src/t1ha0_ia32aes_{noavx,avx,avx2}.c, each compiled with its own -m flags), called directly (no t1ha0() dispatcher).
#include "harness.h"
#include "t1ha.h"
static void r0_32(long n) { SINK += t1ha0_32le(IN, n, 1); }
static void r1(long n) { SINK += t1ha1_le(IN, n, 1); }
static void r2(long n) { SINK += t1ha2_atonce(IN, n, 1); }
static void r2_128(long n) { uint64_t x; SINK += t1ha2_atonce128(&x, IN, n, 1) + x; }
static void r2_upd(long n) {
  t1ha_context_t c;
  t1ha2_init(&c, 1, 2);
  t1ha2_update(&c, IN, n);
  SINK += c.state.n.a ^ c.state.n.d;
}
static void raes0(long n) { SINK += t1ha0_ia32aes_noavx(IN, n, 1); }
static void raes1(long n) { SINK += t1ha0_ia32aes_avx(IN, n, 1); }
static void raes2(long n) { SINK += t1ha0_ia32aes_avx2(IN, n, 1); }
const kernel KERNELS[] = {
  K("t1ha0_32le", "t1ha0_32le", 1, 0, 6144, 12288, 0, r0_32), K("t1ha1_le", "t1ha1_le", 1, 0, 6144, 12288, 0, r1),
  K("t1ha2_atonce", "t1ha2_atonce", 1, 0, 6144, 12288, 0, r2),
  K("t1ha2_atonce128", "t1ha2_atonce128", 1, 0, 6144, 12288, 0, r2_128),
  K("t1ha2_update", "t1ha2_update", 1, 0, 6144, 12288, 0, r2_upd),
  K("t1ha0_aes_noavx", "t1ha0_ia32aes_noavx", 1, 0, 6144, 12288, 0, raes0),
  K("t1ha0_aes_avx", "t1ha0_ia32aes_avx", 1, 0, 6144, 12288, 0, raes1),
  K("t1ha0_aes_avx2", "t1ha0_ia32aes_avx2", 1, 0, 6144, 12288, 0, raes2),
};
NK(KERNELS);
