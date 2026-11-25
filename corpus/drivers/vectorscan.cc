/* SPDX-License-Identifier: MIT */ // Vectorscan (BSD-3-Clause, Intel / VectorCamp): the literal and character-class scanners that Hyperscan's engines call on raw
// input, from src/hwlm/noodle_engine.cpp and src/nfa/{shufti,truffle,vermicelli_simd}.cpp (non-fat build, hand-written
// cfg/vectorscan/config.h: 128-bit SuperVectors in the default builds, 256-bit with -march=x86-64-v3). The tables are built
// here by hand with the same encoding as the compile-time builders (noodBuildTable, shufti/truffle masks). Haystack: n bytes of
// lowercase letters, space and punctuation; literals, characters and classes are uppercase or <>&" so nothing matches and every
// call scans the whole buffer (nvermicelli scans a run of 'a's for a byte that is not 'a'). Syms are the exported entry
// points; some builds keep the shufti loops in the out-of-line template they call (shuftiExecReal<S>, shuftiDoubleExecReal<S>).
#include "harness.h"
#include <cstring>
#include "ue2common.h"
#include "util/simd_types.h"
#include "hwlm/hwlm.h"
#include "hwlm/noodle_engine.h"
#include "hwlm/noodle_internal.h"
#include "nfa/shufti.h"
#include "nfa/truffle.h"
#include "nfa/vermicelli.hpp"

static hwlmcb_rv_t on_match(size_t, u32, struct hs_scratch *) { SINK += 1; return HWLM_CONTINUE_MATCHING; }

static noodTable NOOD1, NOOD2;
static m128 SH_LO, SH_HI, SD1_LO, SD1_HI, SD2_LO, SD2_HI, TR_CLR, TR_SET;
static void nood_build(noodTable *t, const char *s, size_t len) { // noodBuildTable for a case-sensitive literal, len <= 8
  memset(t, 0, sizeof *t);
  u8 msk[8] = {0}, cmp[8] = {0};
  for (size_t i = 0; i < len; i++) msk[i] = 0xff, cmp[i] = (u8)s[i];
  memcpy(&t->msk, msk, 8), memcpy(&t->cmp, cmp, 8);
  size_t off = 0; // findNoodFragOffset: first position whose next character differs
  for (size_t i = 0; i + 1 < len; i++) { off = i; if (s[i] != s[i + 1]) break; }
  t->id = 1, t->single = len == 1, t->key_offset = (u8)(len - off), t->key0 = (u8)s[off];
  t->key1 = len == 1 ? 0 : (u8)s[off + 1], t->msk_len = (u8)len;
}
static void prep(long n) {
  static const char alpha[] = "abcdefghijklmnopqrstuvwxyz abcdefghijklmnopqrstuvwxyz  ,.";
  uint32_t x = 12345;
  for (long i = 0; i < n + 128; i++) x = x * 1103515245u + 12345u, IN[i] = alpha[(x >> 16) % (sizeof alpha - 1)];
  memset(AUX, 'a', n + 128);
  nood_build(&NOOD1, "Q", 1);
  nood_build(&NOOD2, "QUANTIZE", 8);
  // shufti: one bucket bit per character, match iff lo[c & 15] & hi[c >> 4]
  u8 lo[16] = {0}, hi[16] = {0};
  const char *cls = "<>&\"QZ";
  for (int b = 0; cls[b]; b++) lo[(u8)cls[b] & 15] |= 1 << b, hi[(u8)cls[b] >> 4] |= 1 << b;
  memcpy(&SH_LO, lo, 16), memcpy(&SH_HI, hi, 16);
  // double shufti (inverted masks: a cleared bit marks a member): pairs "<!", "&#", "QU"
  u8 l1[16], h1[16], l2[16], h2[16];
  memset(l1, 0xff, 16), memset(h1, 0xff, 16), memset(l2, 0xff, 16), memset(h2, 0xff, 16);
  const char *pairs[] = {"<!", "&#", "QU"};
  for (int b = 0; b < 3; b++) {
    u8 a = (u8)pairs[b][0], c = (u8)pairs[b][1];
    l1[a & 15] &= ~(1 << b), h1[a >> 4] &= ~(1 << b), l2[c & 15] &= ~(1 << b), h2[c >> 4] &= ~(1 << b);
  }
  memcpy(&SD1_LO, l1, 16), memcpy(&SD1_HI, h1, 16), memcpy(&SD2_LO, l2, 16), memcpy(&SD2_HI, h2, 16);
  // truffle: bit (c >> 4) & 7 of byte c & 15, in the high-clear or high-set mask; class with some bytes >= 0x80
  u8 tc[16] = {0}, ts[16] = {0};
  const u8 tcls[] = {'<', '>', '&', '"', 'Q', 0x80, 0xa9, 0xe2, 0xff};
  for (u8 c : tcls) (c & 0x80 ? ts : tc)[c & 15] |= 1 << ((c >> 4) & 7);
  memcpy(&TR_CLR, tc, 16), memcpy(&TR_SET, ts, 16);
}
// called through volatile pointers so that nothing is inlined into the harness callbacks
static hwlm_error_t (*volatile NOOD)(const noodTable *, const u8 *, size_t, size_t, HWLMCallback, hs_scratch *) = noodExec;
static const u8 *(*volatile SHUF)(m128, m128, const u8 *, const u8 *) = shuftiExec;
static const u8 *(*volatile RSHUF)(m128, m128, const u8 *, const u8 *) = rshuftiExec;
static const u8 *(*volatile SHUF2)(m128, m128, m128, m128, const u8 *, const u8 *) = shuftiDoubleExec;
static const u8 *(*volatile TRUF)(m128, m128, const u8 *, const u8 *) = truffleExec;
static const u8 *(*volatile VERM)(char, char, const u8 *, const u8 *) = vermicelliExec;
static const u8 *(*volatile NVERM)(char, char, const u8 *, const u8 *) = nvermicelliExec;
static const u8 *(*volatile RVERM)(char, char, const u8 *, const u8 *) = rvermicelliExec;
static const u8 *(*volatile VERM2)(char, char, char, const u8 *, const u8 *) = vermicelliDoubleExec;

static void n1(long n) { SINK += NOOD(&NOOD1, IN, n, 0, on_match, nullptr); }
static void n2(long n) { SINK += NOOD(&NOOD2, IN, n, 0, on_match, nullptr); }
static void sh(long n) { SINK += (uintptr_t)SHUF(SH_LO, SH_HI, IN, IN + n); }
static void rsh(long n) { SINK += (uintptr_t)RSHUF(SH_LO, SH_HI, IN, IN + n); }
static void sh2(long n) { SINK += (uintptr_t)SHUF2(SD1_LO, SD1_HI, SD2_LO, SD2_HI, IN, IN + n); }
static void tr(long n) { SINK += (uintptr_t)TRUF(TR_CLR, TR_SET, IN, IN + n); }
static void vm(long n) { SINK += (uintptr_t)VERM('Q', 0, IN, IN + n); }
static void nvm(long n) { SINK += (uintptr_t)NVERM('a', 0, AUX, AUX + n); }
static void rvm(long n) { SINK += (uintptr_t)RVERM('Q', 0, IN, IN + n); }
static void vm2(long n) { SINK += (uintptr_t)VERM2('Q', 'U', 0, IN, IN + n); }
const kernel KERNELS[] = {
  K("noodle_single", "noodExec", 1, 0, 8192, 16384, prep, n1),
  K("noodle_double", "noodExec", 1, 0, 8192, 16384, prep, n2),
  K("shufti", "shuftiExec", 1, 0, 8192, 16384, prep, sh),
  K("rshufti", "rshuftiExec", 1, 0, 8192, 16384, prep, rsh),
  K("shufti_double", "shuftiDoubleExec", 1, 0, 8192, 16384, prep, sh2),
  K("truffle", "truffleExec", 1, 0, 8192, 16384, prep, tr),
  K("vermicelli", "vermicelliExec", 1, 0, 8192, 16384, prep, vm),
  K("nvermicelli", "nvermicelliExec", 1, 0, 8192, 16384, prep, nvm),
  K("rvermicelli", "rvermicelliExec", 1, 0, 8192, 16384, prep, rvm),
  K("vermicelli_double", "vermicelliDoubleExec", 1, 0, 8192, 16384, prep, vm2),
};
NK(KERNELS);
