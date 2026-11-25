/* SPDX-License-Identifier: Zlib */
// hold-out drivers (force-included into md5.cpp, sha256.cpp): mark processBlock always_inline in the class declaration
// so that the block loop of add() contains the unrolled block function (gcc keeps it out of line otherwise).
#define processBlock processBlock [[gnu::always_inline]]
#include "md5.h"
#include "sha256.h"
#undef processBlock
