/* SPDX-License-Identifier: MIT */ // Boost.Multiprecision (BSL-1.0), cpp_int backend (64-bit limbs, standalone mode, NDEBUG): the limb loops of the backend
// functions on n-limb operands. Each kernel is an extern "C" noinline+flatten wrapper around the backend function that holds the
// loop (called directly, so that clang's one-level flatten also inlines it): add_unsigned / subtract_unsigned (the
// _addcarry_u64 / _subborrow_u64 versions, unrolled by 4), add_unsigned_constexpr (the generic double-limb carry version),
// eval_multiply by one limb, left_shift_generic / right_shift_generic by 13 bits (in place; the top limb's top bit is set before
// each call so the size adjustment takes the same path), bitwise_op with bit_xor (in place), compare_unsigned (equal
// magnitudes: full scan) and hash_value. The schoolbook eval_multiply (8 limbs times n limbs: inner loop over n; below the
// Karatsuba cutoff; it memsets the n+8 result limbs first) is recursive through its Karatsuba branch, so it stays out of line:
// its symbol is the eval_multiply instance (gcc's mangled name below; clang mangles the enable_if differently). Operands are preallocated at n2 limbs (A, B in IN; result R in OUT; in-place operand S in AUX); resize() to n only sets the size. Not used:
// divide by a limb (__udivti3 call per limb), Karatsuba (recursive, allocates), eval_lsb (scan of a zero prefix, as in
// libtommath), conversions to string/double (division or per-limb calls).
#include "harness.h"
#include <boost/multiprecision/cpp_int.hpp>
using namespace boost::multiprecision::backends;
using boost::multiprecision::limb_type;
// Limb storage: an allocator that hands out the region prep() names (in IN, OUT, AUX: 64-byte aligned, streams offset mod 4 KiB)
// and aborts on any other allocation; deallocate is a no-op.
static unsigned char *NEXT;
template <class T> struct RlAlloc {
  typedef T value_type;
  RlAlloc() = default;
  template <class U> RlAlloc(const RlAlloc<U> &) {}
  T *allocate(std::size_t n) {
    if (!NEXT) abort();
    T *p = (T *)NEXT;
    NEXT = 0;
    return p;
  }
  void deallocate(T *, std::size_t) {}
};
template <class T, class U> bool operator==(const RlAlloc<T> &, const RlAlloc<U> &) { return true; }
template <class T, class U> bool operator!=(const RlAlloc<T> &, const RlAlloc<U> &) { return false; }
typedef cpp_int_backend<0, 0, boost::multiprecision::signed_magnitude, boost::multiprecision::unchecked, RlAlloc<limb_type> > I;
#define KF extern "C" NOINLINE __attribute__((flatten))

KF void k_add(I &r, const I &a, const I &b) { add_unsigned(r, a, b); }
KF void k_add_generic(I &r, const I &a, const I &b) { add_unsigned_constexpr(r, a, b); }
KF void k_sub(I &r, const I &a, const I &b) { subtract_unsigned(r, a, b); }
KF void k_mul_limb(I &r, const I &a, limb_type v) { eval_multiply(r, a, v); }
extern "C" NOINLINE void k_mul(I &r, const I &a, const I &b) { eval_multiply(r, a, b); }
KF void k_shl(I &r) { left_shift_generic(r, 13); }
KF void k_shr(I &r) { right_shift_generic(r, 13); }
KF void k_xor(I &r, const I &a) { bitwise_op(r, a, bit_xor(), std::integral_constant<bool, true>()); }
KF int k_cmp(const I &a, const I &b) { return a.compare_unsigned(b); }
KF std::size_t k_hash(const I &a) { return hash_value(a); }

#define N2 512
static I A, B, A2, R, S, K8;
static void fill(I &x, unsigned char *at, std::size_t n, std::size_t cap, uint64_t seed, limb_type orv, limb_type andv) {
  NEXT = at; // used only on the first prep (later resizes fit the capacity)
  x.resize(cap, cap);
  NEXT = 0;
  x.resize(n, n);
  uint64_t s = seed;
  for (std::size_t i = 0; i < n; i++) s = s * 6364136223846793005u + 1442695040888963407u, x.limbs()[i] = ((s ^ (s >> 29)) | orv) & andv;
  x.sign(false);
}
static void prep(long n) {
  fill(A, IN, N2, N2 + 2, 1, (limb_type)1 << 63 | 1, ~(limb_type)0); // a > b at every length (subtract), limbs nonzero
  fill(B, IN + 8192, N2, N2 + 2, 2, 1, ~((limb_type)1 << 63));
  fill(S, AUX, N2, N2 + 2, 3, 1, ~(limb_type)0);
  fill(A2, AUX + 8192, N2, N2 + 2, 1, (limb_type)1 << 63 | 1, ~(limb_type)0);
  fill(K8, AUX + 16384, 8, 8, 4, 1, ~(limb_type)0);
  NEXT = OUT;
  R.resize(N2 + 16, N2 + 16);
  NEXT = 0;
  for (std::size_t i = 0; i < N2 + 16; i++) R.limbs()[i] = 1;
}
static void radd(long n) { A.resize(n, n), B.resize(n, n); k_add(R, A, B); SINK += R.limbs()[n / 2]; }
static void raddg(long n) { A.resize(n, n), B.resize(n, n); k_add_generic(R, A, B); SINK += R.limbs()[n / 2]; }
static void rsub(long n) { A.resize(n, n), B.resize(n, n); k_sub(R, A, B); SINK += R.limbs()[n / 2]; }
static void rmull(long n) { A.resize(n, n); k_mul_limb(R, A, 0x9E3779B97F4A7C15u); SINK += R.limbs()[n / 2]; }
static void rmul(long n) { B.resize(n, n); k_mul(R, K8, B); SINK += R.limbs()[n / 2]; }
static void rshl(long n) { S.resize(n, n), S.limbs()[n - 1] |= (limb_type)1 << 63; k_shl(S); SINK += S.limbs()[n / 2]; }
static void rshr(long n) { S.resize(n, n), S.limbs()[n - 1] |= (limb_type)1 << 63; k_shr(S); SINK += S.limbs()[n / 2]; }
static void rxor(long n) { S.resize(n, n), B.resize(n, n); k_xor(S, B); SINK += S.limbs()[n / 2]; }
static void rcmp(long n) { A.resize(n, n), A2.resize(n, n); SINK += k_cmp(A, A2); }
static void rhash(long n) { A.resize(n, n); SINK += k_hash(A); }
const kernel KERNELS[] = {
  K("add_unsigned", "k_add", 8, 8, 256, 512, prep, radd),
  K("add_unsigned_constexpr", "k_add_generic", 8, 8, 256, 512, prep, raddg),
  K("subtract_unsigned", "k_sub", 8, 8, 256, 512, prep, rsub),
  K("multiply_limb", "k_mul_limb", 8, 8, 256, 512, prep, rmull),
  K("multiply_8xn", "_ZN5boost14multiprecision8backends13eval_multiplyILm0ELm0ELNS0_16cpp_integer_typeE1ELNS0_18cpp_int_check_typeE0E7RlAllocIyELm0ELm0ELS3_1ELS4_0ES6_Lm0ELm0ELS3_1ELS4_0ES6_EENSt9enable_ifIXaaaantsrNS1_18is_trivial_cpp_intINS1_15cpp_int_backendIXT_EXT0_EXT1_EXT2_ET3_EEEE5valuentsrNS8_INS9_IXT4_EXT5_EXT6_EXT7_ET8_EEEE5valuentsrNS8_INS9_IXT9_EXT10_EXT11_EXT12_ET13_EEEE5valueEvE4typeERSB_RKSE_RKSH_", 8, 8, 256, 512, prep, rmul),
  K("left_shift", "k_shl", 8, 8, 256, 512, prep, rshl),
  K("right_shift", "k_shr", 8, 8, 256, 512, prep, rshr),
  K("bitwise_xor", "k_xor", 8, 8, 256, 512, prep, rxor),
  K("compare_unsigned", "k_cmp", 16, 0, 256, 512, prep, rcmp),
  K("hash_value", "k_hash", 8, 0, 256, 512, prep, rhash),
};
NK(KERNELS);
