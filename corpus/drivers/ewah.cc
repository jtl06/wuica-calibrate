/* SPDX-License-Identifier: MIT */ // EWAHBoolArray (Apache-2.0 OR MIT): EWAH-compressed bitmaps, header-only. Input bitmaps are one running-length word followed
// by n literal (dirty) words, so each operation's literal-word loop runs over all n words in one go (no RLW reload inside).
// Literal words are LCG data (bit 0 set, bit 1 clear); intersects() gets the complement of the first operand, so its early
// exit is never taken. Each kernel's loop is flattened into a NOINLINE wrapper; the bitmaps live in std::vectors and are
// rebuilt (outside the kernel) when n changes, once per trial. fastadd_dirty: fastaddStreamOfDirtyWords' push_back loop
// (capacity kept across calls, so the reallocation branch is never taken).
// gcc without -mpopcnt would call __popcountdi2 inside the counting loops: there the counting kernels get target("popcnt")
// (clang expands the bit-twiddling popcount inline, so clang -O2 keeps the SWAR loop).
// Dropped: logicaland/logicalor/logicalxor into a container (addWord's zero/full tests, addLiteralWord's count check and
// push_back: a multi-block loop of 40-65 instructions per word); toArray/appendSetBits (data-dependent set-bit loop);
// BoolArray::logicalandnot (its three heap vectors landed 32 bytes apart mod 4 KiB: 4K aliasing; generic a & ~b loop);
// BoolArray::numberOfOnes (same code as numberOfOnes of the compressed bitmap).
#include "harness.h"
#include "ewah/ewah.h"
using namespace ewah;
#define FL NOINLINE __attribute__((flatten))
#if !defined(__clang__) && !defined(__POPCNT__)
#define FLP NOINLINE __attribute__((flatten, target("popcnt")))
#else
#define FLP FL
#endif
typedef EWAHBoolArray<uint64_t> E64;
typedef EWAHBoolArray<uint32_t> E32;
extern "C" {
FLP size_t k_andcount64(const E64 *a, const E64 *b) { return a->logicalandcount(*b); }
FLP size_t k_orcount32(const E32 *a, const E32 *b) { return a->logicalorcount(*b); }
FLP size_t k_xorcount64(const E64 *a, const E64 *b) { return a->logicalxorcount(*b); }
FLP size_t k_andnotcount64(const E64 *a, const E64 *b) { return a->logicalandnotcount(*b); }
FLP size_t k_ones64(const E64 *a) { return a->numberOfOnes(); }
FL void k_not64(E64 *a) { a->inplace_logicalnot(); }
FL bool k_intersects64(const E64 *a, const E64 *b) { return a->intersects(*b); }
FL void k_fastadd64(E64 *o, const uint64_t *w, size_t n) { o->reset(); o->fastaddStreamOfDirtyWords(w, n); }
}

static E64 a64, b64, c64, o64;
static E32 a32, b32;
static long n64 = -1, n32 = -1;
// IN: 64-bit words (bit 0 set, bit 1 clear), the second operand at IN + 8 KiB
static void prep(long n) {
  (void)n;
  uint64_t x = 99, *w = (uint64_t *)(void *)IN;
  for (int i = 0; i < 2048; i++) x = x * 6364136223846793005ull + 1442695040888963407ull, w[i] = ((x >> 7) ^ (x << 29) ^ x) | 1, w[i] &= ~2ull;
  n64 = n32 = -1;
}
#define W64(o) ((const uint64_t *)(void *)IN + (o))
static void fill64(long n) {
  if (n == n64) return;
  a64.reset(), b64.reset();
  a64.addStreamOfDirtyWords(W64(0), n), b64.addStreamOfDirtyWords(W64(1024), n);
  // c64: the complement of a64 (no common bit: intersects() scans all words)
  static uint64_t t[1024];
  for (long i = 0; i < n; i++) t[i] = ~W64(0)[i];
  c64.reset(), c64.addStreamOfDirtyWords(t, n);
  n64 = n;
}
static void fill32(long n) {
  if (n == n32) return;
  a32.reset(), b32.reset();
  // 32-bit words with bit 0 set and bit 1 clear (low halves of the 64-bit words)
  static uint32_t t[2][1024];
  for (long i = 0; i < n; i++) t[0][i] = (uint32_t)W64(0)[i], t[1][i] = (uint32_t)W64(1024)[i];
  a32.addStreamOfDirtyWords(t[0], n), b32.addStreamOfDirtyWords(t[1], n);
  n32 = n;
}
static void andc(long n) { fill64(n); SINK += k_andcount64(&a64, &b64); }
static void orc(long n) { fill32(n); SINK += k_orcount32(&a32, &b32); }
static void xorc(long n) { fill64(n); SINK += k_xorcount64(&a64, &b64); }
static void andnc(long n) { fill64(n); SINK += k_andnotcount64(&a64, &b64); }
static void ones(long n) { fill64(n); SINK += k_ones64(&a64); }
static void inot(long n) { fill64(n); k_not64(&a64); SINK += a64.sizeInBits(); }
static void isect(long n) { fill64(n); SINK += k_intersects64(&a64, &c64); }
static void fadd(long n) { k_fastadd64(&o64, W64(0), n); SINK += o64.sizeInBytes(); }
const kernel KERNELS[] = {
  K("andcount_u64", "k_andcount64", 16, 0, 512, 1024, prep, andc),
  K("orcount_u32", "k_orcount32", 8, 0, 512, 1024, prep, orc),
  K("xorcount_u64", "k_xorcount64", 16, 0, 512, 1024, prep, xorc),
  K("andnotcount_u64", "k_andnotcount64", 16, 0, 512, 1024, prep, andnc),
  K("ones_u64", "k_ones64", 8, 0, 512, 1024, prep, ones),
  K("not_inplace_u64", "k_not64", 8, 8, 512, 1024, prep, inot),
  K("intersects_u64", "k_intersects64", 16, 0, 512, 1024, prep, isect),
  K("fastadd_dirty_u64", "k_fastadd64", 8, 8, 512, 1024, prep, fadd),
};
NK(KERNELS);
