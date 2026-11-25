/* SPDX-License-Identifier: Apache-2.0 */
// strncasecmp.c must use Zephyr's own inline tolower(), not glibc's table lookup through __ctype_tolower_loc(): include the
// minimal libc's ctype.h only (its include dir as a whole would shadow the system stdint.h/stddef.h for the driver too).
#include "../../../src/zephyr/lib/libc/minimal/include/ctype.h"
