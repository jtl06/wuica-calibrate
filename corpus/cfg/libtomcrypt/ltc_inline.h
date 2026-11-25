/* SPDX-License-Identifier: Unlicense */
/* hold-out drivers (force-included into md5.c, rmd160.c, blake2b.c with -DLTC_INL=<hash>): inline the one-block
   compression into the block loop of <hash>_process (HASH_PROCESS; the compression is a static function with two callers, which
   gcc keeps out of line). */
#include "tomcrypt_private.h"
#define LTC_INL_CAT(a, b, c) a##b##c
#define LTC_INL_FN(h) LTC_INL_CAT(s_, h, _compress)
static int LTC_INL_FN(LTC_INL)(hash_state *md, const unsigned char *buf) __attribute__((always_inline));
