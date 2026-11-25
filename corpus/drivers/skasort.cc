/* SPDX-License-Identifier: MIT */ // ska_sort (BSL-1.0): Malte Skarupke's in-place radix sort, header-only. The kernels are the counting (histogram) pass of
// ska_byte_sort (the n >= 1024 path) on 1-byte keys that are all equal: after counting there is one partition, so the swap
// loop does nothing and, the key being one byte, there is no next pass. Every element increments the same counter (a
// store-to-load chain through PartitionInfo::count): the speed depends on the key distribution, fixed here to one value.
//  hist_u8     uint8_t
//  hist_i8     int8_t (the key is flipped to unsigned: xor 0x80)
//  hist_key32  uint32_t with extract_key = the top byte (4-byte elements, the other bytes vary)
#include "harness.h"
#include "ska_sort.hpp"
struct TopByte {
  uint8_t operator()(uint32_t x) const { return (uint8_t)(x >> 24); }
};
// ska_sort(begin, end[, key]) -> detail::inplace_radix_sort<128, 1024> -> SortStarter::sort -> (n >= 1024) this call; called
// directly (clang does not inline SortStarter::sort into the driver function).
template <class T, class Key> static inline void byte_sort(T *a, long n, Key key) {
  using SK = detail::SubKey<decltype(key(*a))>;
#ifdef __clang__
  [[clang::always_inline]] // clang's flatten does not inline it
#endif
  detail::UnsignedInplaceSorter<128, 1024, SK, 1, 0>::template ska_byte_sort<T *, Key>(a, a + n, key, nullptr, nullptr);
}
extern "C" {
NOINLINE __attribute__((flatten)) void k_hist_u8(uint8_t *a, long n) { byte_sort(a, n, detail::IdentityFunctor()); }
NOINLINE __attribute__((flatten)) void k_hist_i8(int8_t *a, long n) { byte_sort(a, n, detail::IdentityFunctor()); }
NOINLINE __attribute__((flatten)) void k_hist_key32(uint32_t *a, long n) { byte_sort(a, n, TopByte()); }
}
static void prep8(long n) { for (long i = 0; i < n; i++) IN[i] = 0x5a; }
static void prep32(long n) { uint32_t *a = (uint32_t *)IN; for (long i = 0; i < n; i++) a[i] = 0x37000000u | (uint32_t)((i * 40503u) & 0xffffff); }
static void r0(long n) { k_hist_u8(IN, n); }
static void r1(long n) { k_hist_i8((int8_t *)IN, n); }
static void r2(long n) { k_hist_key32((uint32_t *)IN, n); }
const kernel KERNELS[] = {
  K("hist_u8", "k_hist_u8", 1, 0, 4096, 8192, prep8, r0),
  K("hist_i8", "k_hist_i8", 1, 0, 4096, 8192, prep8, r1),
  K("hist_key32", "k_hist_key32", 4, 0, 2048, 4096, prep32, r2),
};
NK(KERNELS);
