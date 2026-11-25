/* SPDX-License-Identifier: MIT */ // FastLanes (MIT): the generated scalar ("fallback", auto-vectorised) 1024-value kernels of src/primitives/fls_generated.
// Kernel: rsum (delta decoding, 16-bit, 64 lane bases) over consecutive 1024-value vectors; the generated file is included
// so that rsum inlines into the NOINLINE flattened loop over vectors. Vectors are decoded into a ring of four 1024-value output
// buffers (decode a vector, consume it, decode the next), so that IN (16 KiB at n2) and OUT (8 KiB) stay within 24 KiB; with a
// single reused buffer clang removes the stores of all but the last vector. Its per-vector lane loop (16 iterations) is fully
// unrolled into a single loop over vectors only by clang -O3 -march=x86-64-v3/v4 and gcc -O3 -march=x86-64-v4; the other
// builds keep a nested constant-trip loop (checked with objdump), so only those builds are usable.
// Dropped: unpack (bit-unpacking, e.g. 7-bit u32) and unffor (unpack + frame of reference, e.g. 13-bit u32): the 32-iteration
// lane loop stays nested inside the loop over vectors in all 11 builds (it is not unrolled); the per-vector functions alone
// have a fixed trip count (1024 values), not one that grows with n.
#include "harness.h"
#include <stdlib.h>
#include "fallback_scalar_aav_1024_uf1_rsum_src.cpp"
#define FL NOINLINE __attribute__((flatten))
extern "C" {
FL void k_rsum16(const uint16_t *in, uint16_t *out, long nv, const uint16_t *base) {
  for (long v = 0; v < nv; v++) generated::rsum::fallback::scalar::rsum(in + v * 1024, out + (v & 3) * 1024, base);
}
}
static uint16_t BASE16[64];
static void prep(long n) {
  (void)n;
  uint32_t x = 7;
  for (int i = 0; i < 8192; i++) { x = x * 1103515245u + 12345u; ((uint16_t *)(void *)IN)[i] = (uint16_t)(x >> 16); }
  for (int i = 0; i < 64; i++) BASE16[i] = (uint16_t)(100 + i);
}
// n values, a multiple of 1024 (the default pairs use 2, 3, 4, 6, 8 vectors); any other n aborts
static void rr(long n) {
  if (n % 1024) abort();
  k_rsum16((uint16_t *)(void *)IN, (uint16_t *)(void *)OUT, n / 1024, BASE16);
  SINK += OUT[100];
}
const kernel KERNELS[] = {
  K("rsum_u16", "k_rsum16", 2, 2, 4096, 8192, prep, rr),
};
NK(KERNELS);
