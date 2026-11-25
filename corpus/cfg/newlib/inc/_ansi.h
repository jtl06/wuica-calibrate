/* SPDX-License-Identifier: BSD-3-Clause */
/* hand-written stand-in for newlib's <_ansi.h> (the string functions are compiled against the host C headers) */
#ifndef RL_NEWLIB_ANSI_H
#define RL_NEWLIB_ANSI_H
/* as newlib.h sets it for gcc: keep the word loops of memset/memcpy from being turned into library calls */
#define _HAVE_CC_INHIBIT_LOOP_TO_LIBCALL 1
#include <limits.h> /* LONG_MAX for local.h (newlib's headers pull it in) */
#endif
