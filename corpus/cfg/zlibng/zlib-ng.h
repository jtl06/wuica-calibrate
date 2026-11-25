/* SPDX-License-Identifier: Zlib */
// zlib-ng.h for the hold-out build: the upstream template with an empty symbol prefix (its only @ZLIB_SYMBOL_PREFIX@ is in
// a gzgetc macro under WITH_GZFILEOP, which this build does not define)
#include "../../../src/zlib-ng/zlib-ng.h.in"
