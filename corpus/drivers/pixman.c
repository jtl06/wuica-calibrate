/* SPDX-License-Identifier: MIT */ // pixman (MIT): 32-bit Porter-Duff / blend combiners, C (pixman-combine32.c) and SSE2 (pixman-sse2.c). The implementations are
// created directly (_pixman_implementation_create_general, then _pixman_implementation_create_sse2 on top of it), bypassing
// pixman's CPU-detecting chooser, and the combine_32[op] / combine_32_ca[op] pointers are called. dest (OUT) is combined in place;
// (C combine_over_ca is left out: gcc -O2 keeps a call to combine_mask_ca inside its loop.) src pixels have alpha 0x80 (premultiplied), so the opaque / transparent shortcuts are never taken; the CA mask is constant.
#include "pixman-config.h"
#include "pixman-private.h"
#include "harness.h"

static pixman_combine_32_func_t c_over, c_add, c_xor, c_mul, c_over_ca, s_over, s_add, s_xor, s_over_ca;
static pixman_implementation_t *ic, *is;
static void prep(long n) {
  uint32_t *s = (uint32_t *)IN, *m = (uint32_t *)AUX;
  for (long i = 0; i < n; i++)
    s[i] = 0x80000000u | ((uint32_t)(i * 7) & 0x7f) << 16 | ((uint32_t)(i * 13) & 0x7f) << 8 | ((uint32_t)(i * 3) & 0x7f),
    m[i] = 0x80808080u;
  if (ic) return;
  ic = _pixman_implementation_create_general();
  is = _pixman_implementation_create_sse2(ic);
  c_over = ic->combine_32[PIXMAN_OP_OVER], c_add = ic->combine_32[PIXMAN_OP_ADD], c_xor = ic->combine_32[PIXMAN_OP_XOR];
  c_mul = ic->combine_32[PIXMAN_OP_MULTIPLY], c_over_ca = ic->combine_32_ca[PIXMAN_OP_OVER];
  s_over = is->combine_32[PIXMAN_OP_OVER], s_add = is->combine_32[PIXMAN_OP_ADD], s_xor = is->combine_32[PIXMAN_OP_XOR];
  s_over_ca = is->combine_32_ca[PIXMAN_OP_OVER];
  if (!c_over || !c_add || !c_xor || !c_mul || !c_over_ca || !s_over || !s_add || !s_xor || !s_over_ca || s_over == c_over ||
      s_add == c_add || s_xor == c_xor || s_over_ca == c_over_ca)
    __builtin_trap();
}
#define D ((uint32_t *)OUT)
#define S ((const uint32_t *)IN)
#define M ((const uint32_t *)AUX)
#define R(nm, f, imp, op, mask)                                                                                              \
  static void nm(long n) { f(imp, op, D, S, mask, (int)n), SINK += D[n - 1]; }
R(c_over_u, c_over, ic, PIXMAN_OP_OVER, NULL) R(c_add_u, c_add, ic, PIXMAN_OP_ADD, NULL) R(c_xor_u, c_xor, ic, PIXMAN_OP_XOR, NULL)
R(c_mul_u, c_mul, ic, PIXMAN_OP_MULTIPLY, NULL)
R(s_over_u, s_over, is, PIXMAN_OP_OVER, NULL) R(s_add_u, s_add, is, PIXMAN_OP_ADD, NULL) R(s_xor_u, s_xor, is, PIXMAN_OP_XOR, NULL)
R(s_over_ca_, s_over_ca, is, PIXMAN_OP_OVER, M)

const kernel KERNELS[] = {
  K("c_over_u", "combine_over_u", 4, 4, 1024, 2048, prep, c_over_u),
  K("c_add_u", "combine_add_u", 4, 4, 1024, 2048, prep, c_add_u),
  K("c_xor_u", "combine_xor_u", 4, 4, 1024, 2048, prep, c_xor_u),
  K("c_multiply_u", "combine_multiply_u", 4, 4, 1024, 2048, prep, c_mul_u),
  K("s_over_u", "sse2_combine_over_u", 4, 4, 1024, 2048, prep, s_over_u),
  K("s_add_u", "sse2_combine_add_u", 4, 4, 1024, 2048, prep, s_add_u),
  K("s_xor_u", "sse2_combine_xor_u", 4, 4, 1024, 2048, prep, s_xor_u),
  K("s_over_ca", "sse2_combine_over_ca", 8, 4, 1024, 2048, prep, s_over_ca_),
};
NK(KERNELS);
