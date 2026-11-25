/* SPDX-License-Identifier: Unlicense */
// fluxsort instantiated for double the way fluxsort.h instantiates the primitive integer types (VAR, FUNC, cmp macro). Kept
// out of the driver because the driver is itself named fluxsort.c (a quoted include would find it first).
#define VAR double
#define FUNC(NAME) NAME##_f64
#define cmp(a, b) (*(a) > *(b))
#include "quadsort.c"
#include "fluxsort.c"
#undef cmp
#undef FUNC
#undef VAR
