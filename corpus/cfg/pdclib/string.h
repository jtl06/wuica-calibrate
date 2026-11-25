/* SPDX-License-Identifier: CC0-1.0 */
// Hand-written stand-in for PDCLib's <string.h> (the real one pulls in PDCLib's own stddef/stdint/config headers): the
// sources only need size_t and _PDCLIB_restrict. Functions are renamed pdclib_* by -D in the build line.
#ifndef RL_PDCLIB_STRING_H
#define RL_PDCLIB_STRING_H
#include <stddef.h>
#define _PDCLIB_restrict restrict
#endif
