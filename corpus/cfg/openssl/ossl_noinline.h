/* SPDX-License-Identifier: Apache-2.0 */
/* Force-included into crypto/poly1305/poly1305.c: keep the static block function out of line (it is called from
 * Poly1305_Update and Poly1305_Final), so that the kernel symbol is the same in every build. */
#include <stddef.h>
#include <stdint.h>
#ifdef __clang__
__attribute__((noinline))
#else
__attribute__((noinline, noclone))
#endif
static void poly1305_blocks(void *ctx, const unsigned char *inp, size_t len, uint32_t padbit);
