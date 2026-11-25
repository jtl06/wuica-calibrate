/* SPDX-License-Identifier: MIT */ // parallel-hashmap (Apache-2.0; the Combiner mix is from Boost, BSL-1.0): header-only Swiss-table; the per-table loops that
// are a single block (lookups/inserts are not: per-candidate key compares and a data-dependent probe loop):
//  convert_ctrl  phmap::priv::ConvertDeletedToEmptyAndFullToDeleted (rehash-in-place prologue): one SSE2 (SSSE3 with -v3)
//                16-byte group transform per iteration over the control bytes (capacity = n - 1; in place in OUT)
//  begin_scan    flat_hash_set::begin() on a sparse table with one element: the iterator's skip_empty_or_deleted loop
//                (CountLeadingEmptyOrDeleted per 16 control bytes) up to that element. One table per size n (capacity 4095,
//                built on first use, in prep for the default sizes); its element is the one of 2000 candidates nearest
//                below slot ~n - 1 (by slot address relative to the highest occupied slot), so the scan covers n control
//                bytes within a few (trip count n/16, +-1). The control bytes are not IN, hence unit_in 0.
//  hash_u64      flat_hash_set<uint64_t>::hash per key (phmap::Hash + phmap_mix<8>, a 64x64->128 multiply)
//  hash_pair     flat_hash_set<std::pair<uint64_t, uint64_t>>::hash per key (HashState::combine / Combiner<8> + mix)
#include "harness.h"
#include <stdlib.h>
#include <utility>
#include "parallel_hashmap/phmap.h"
typedef phmap::flat_hash_set<uint64_t> Set;
typedef phmap::flat_hash_set<std::pair<uint64_t, uint64_t>> PSet;
static const Set HS;
static const PSet HP;

#define FL NOINLINE __attribute__((flatten))
extern "C" {
FL void k_convert_ctrl(phmap::priv::ctrl_t *c, long n) { phmap::priv::ConvertDeletedToEmptyAndFullToDeleted(c, (size_t)n - 1); }
FL uint64_t k_begin_scan(const Set *s) { return *s->begin(); }
FL void k_hash_u64(const uint64_t *k, uint64_t *o, long n) {
  for (long i = 0; i < n; i++) o[i] = HS.hash(k[i]);
}
FL void k_hash_pair(const std::pair<uint64_t, uint64_t> *k, uint64_t *o, long n) {
  for (long i = 0; i < n; i++) o[i] = HP.hash(k[i]);
}
}

static void rnd(long n) {
  (void)n;
  uint64_t *w = (uint64_t *)(void *)IN, s = 88172645463325252ull;
  for (int i = 0; i < 2048; i++) s ^= s << 13, s ^= s >> 7, s ^= s << 17, w[i] = s;
}
// control bytes: empty (-128), deleted (-2) and full (0..127) mixed
static void prep_ctrl(long n) {
  phmap::priv::ctrl_t *c = (phmap::priv::ctrl_t *)OUT;
  for (long i = 0; i < n + 16; i++) {
    unsigned r = (unsigned)(i * 2654435761u) >> 24;
    c[i] = (phmap::priv::ctrl_t)(r < 96 ? -128 : r < 128 ? -2 : (int)(r & 127));
  }
  c[n - 1] = phmap::priv::kSentinel;
}
// a table of capacity 4095 whose only element sits at about slot n - 1
static void sparse(Set &s, long n) {
  s.reserve(3072);
  if (s.capacity() != 4095 || n > 4096 || n < 64) abort();
  const long m = 2000;
  const uint64_t *top = 0, *best = 0;
  uint64_t bk = 0;
  for (long k = 1; k <= m; k++) s.insert((uint64_t)k);
  for (long k = 1; k <= m; k++) {
    const uint64_t *p = &*s.find((uint64_t)k);
    if (p > top) top = p;
  }
  const uint64_t *want = top - (4096 - n);
  for (long k = 1; k <= m; k++) {
    const uint64_t *p = &*s.find((uint64_t)k);
    if (p <= want && p > best) best = p, bk = (uint64_t)k;
  }
  for (long k = 1; k <= m; k++)
    if ((uint64_t)k != bk) s.erase((uint64_t)k);
  if (s.size() != 1 || s.capacity() != 4095) abort();
}
static Set T[8];
static long TN[8];
static int NT;
static const Set *table(long n) {
  for (int i = 0; i < NT; i++)
    if (TN[i] == n) return &T[i];
  if (NT == 8) abort();
  sparse(T[NT], n);
  TN[NT] = n;
  return &T[NT++];
}
static void prep_scan(long n) { table(n), table(n / 2), table(n * 3 / 4), table(n / 4); }
static void r_conv(long n) { k_convert_ctrl((phmap::priv::ctrl_t *)OUT, n); SINK += OUT[3]; }
static void r_scan(long n) { SINK += k_begin_scan(table(n)); }
static void r_hu(long n) { k_hash_u64((const uint64_t *)(void *)IN, (uint64_t *)(void *)OUT, n); SINK += OUT[5]; }
static void r_hp(long n) {
  k_hash_pair((const std::pair<uint64_t, uint64_t> *)(void *)IN, (uint64_t *)(void *)OUT, n);
  SINK += OUT[5];
}
const kernel KERNELS[] = {
  K("convert_ctrl", "k_convert_ctrl", 0, 1, 2048, 4096, prep_ctrl, r_conv),
  K("begin_scan", "k_begin_scan", 0, 0, 2048, 4096, prep_scan, r_scan),
  K("hash_u64", "k_hash_u64", 8, 8, 1024, 2048, rnd, r_hu),
  K("hash_pair", "k_hash_pair", 16, 8, 512, 1024, rnd, r_hp),
};
NK(KERNELS);
