/* SPDX-License-Identifier: MIT */ // compact_vector (MIT): bit-packed vectors (header-only). Each kernel is a NOINLINE loop over the library's element accessors
// (operator[], iterators, lhs_setter, inlined), or a library loop (resize, lexicographical_compare_n) flattened into the
// wrapper. Widths: mostly 8 and 16 bits (an element never straddles two words, so the straddle test of the run-time-width
// accessors is never taken); get_idx_b12 straddles at a fixed period (2 of every 16 elements, predicted).
// Note: assignment through operator[] / iterators (v[i] = x) is the library's thread-safe store (lock cmpxchg in a retry
// loop that never retries); lhs_setter::set() is the plain read-modify-write store.
// Values: LCG data masked to the width. The packed vectors live in heap memory (allocated once, capacity n2). Unit = one
// element.
// Dropped: run-time 7- and 11-bit get/set (straddle branch with period 64 elements: mispredicted at 7 bits, and taken on
// 1 of 6 elements at 11 bits), resize to 20 bits (straddles), assign/push_back (clang keeps push_back out of line), the
// ts_vector store (same code as v[i] = x).
#include "harness.h"
#include "compact_vector.hpp"
#define FL NOINLINE __attribute__((flatten))
typedef compact::vector<uint32_t, 16> V16;
typedef compact::vector<int32_t, 16> S16;
typedef compact::vector<uint32_t, 12> V12;
typedef compact::vector<uint32_t> VR; // run-time width
extern "C" {
FL uint64_t k_get_idx16(const V16 *v, size_t n) {
  uint64_t s = 0;
  for (size_t i = 0; i < n; i++) s += (*v)[i];
  return s;
}
FL int64_t k_get_idx_s16(const S16 *v, size_t n) {
  int64_t s = 0;
  for (size_t i = 0; i < n; i++) s += (*v)[i];
  return s;
}
FL uint64_t k_get_iter16(const V16 *v, size_t n) {
  uint64_t s = 0;
  for (auto it = v->cbegin(), e = it + n; it != e; ++it) s += *it;
  return s;
}
FL uint64_t k_get_idx_rt8(const VR *v, size_t n) {
  uint64_t s = 0;
  for (size_t i = 0; i < n; i++) s += (*v)[i];
  return s;
}
FL uint64_t k_get_idx12(const V12 *v, size_t n) {
  uint64_t s = 0;
  for (size_t i = 0; i < n; i++) s += (*v)[i];
  return s;
}
FL void k_set_idx16(V16 *v, const uint32_t *in, size_t n) {
  for (size_t i = 0; i < n; i++) (*v)[i] = in[i];
}
FL void k_set_plain16(V16 *v, const uint32_t *in, size_t n) {
  for (size_t i = 0; i < n; i++) (*v)[i].set(in[i]);
}
FL void k_set_plain_rt8(VR *v, const uint32_t *in, size_t n) {
  for (size_t i = 0; i < n; i++) (*v)[i].set(in[i]);
}
FL void k_resize_fill16(V16 *v, size_t n) { v->clear(); v->resize(n, 0x5a5a); }
FL bool k_lexcmp_rt8(const VR *a, const VR *b, size_t n) {
  return compact::iterator_imp::lexicographical_compare_n(a->cbegin(), n, b->cbegin(), n);
}
}

#define N2 4096
static V16 *v16, *f16;
static S16 *s16v;
static V12 *v12;
static VR *vr8, *vw8, *vr8a, *vr8b;
#define VAL ((const uint32_t *)(void *)IN)
// IN: N2 32-bit LCG values (any width; the setters mask them); the vectors are filled from them (masked)
static void prep(long n) {
  (void)n;
  uint32_t x = 12345, *w = (uint32_t *)(void *)IN;
  for (int i = 0; i < N2; i++) x = x * 1103515245u + 12345u, w[i] = x ^ (x >> 15);
  if (!v16) {
    v16 = new V16(N2), f16 = new V16(N2), s16v = new S16(N2), v12 = new V12(N2);
    vr8 = new VR(8, N2), vw8 = new VR(8, N2), vr8a = new VR(8, N2), vr8b = new VR(8, N2);
  }
  for (int i = 0; i < N2; i++) {
    (*v16)[i] = w[i] & 0xffff, (*s16v)[i] = (int16_t)w[i], (*v12)[i] = w[i] & 0xfff, (*vr8)[i] = w[i] & 0xff;
    (*vr8a)[i] = w[i] & 0xff, (*vr8b)[i] = w[i] & 0xff;
  }
}
static void g16(long n) { SINK += k_get_idx16(v16, n); }
static void gs16(long n) { SINK += k_get_idx_s16(s16v, n); }
static void gi16(long n) { SINK += k_get_iter16(v16, n); }
static void gr8(long n) { SINK += k_get_idx_rt8(vr8, n); }
static void g12(long n) { SINK += k_get_idx12(v12, n); }
static void st16(long n) { k_set_idx16(f16, VAL, n); SINK += f16->get()[1]; }
static void sp16(long n) { k_set_plain16(f16, VAL, n); SINK += f16->get()[1]; }
static void spr8(long n) { k_set_plain_rt8(vw8, VAL, n); SINK += vw8->get()[1]; }
static void rf16(long n) { k_resize_fill16(f16, n); SINK += f16->get()[1]; }
static void lx8(long n) { SINK += k_lexcmp_rt8(vr8a, vr8b, n); }
const kernel KERNELS[] = {
  K("get_idx_b16", "k_get_idx16", 2, 0, 2048, 4096, prep, g16),
  K("get_idx_signed_b16", "k_get_idx_s16", 2, 0, 2048, 4096, prep, gs16),
  K("get_iter_b16", "k_get_iter16", 2, 0, 2048, 4096, prep, gi16),
  K("get_idx_rt_b8", "k_get_idx_rt8", 1, 0, 2048, 4096, prep, gr8),
  K("get_idx_b12", "k_get_idx12", 0, 0, 2048, 4096, prep, g12),
  K("set_idx_b16", "k_set_idx16", 4, 2, 1024, 2048, prep, st16),
  K("set_plain_b16", "k_set_plain16", 4, 2, 1024, 2048, prep, sp16),
  K("set_plain_rt_b8", "k_set_plain_rt8", 4, 1, 1024, 2048, prep, spr8),
  K("resize_fill_b16", "k_resize_fill16", 0, 2, 2048, 4096, prep, rf16),
  K("lexcmp_rt_b8", "k_lexcmp_rt8", 2, 0, 2048, 4096, prep, lx8),
};
NK(KERNELS);
