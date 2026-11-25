/* SPDX-License-Identifier: MIT */ #pragma once
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

// One measured call: run(n) processes n units (elements, bytes, pixels, blocks) of IN into OUT/AUX.
// unit_in / unit_out: bytes of IN / OUT per unit (for checking the loop's stride); n1 < n2, both multiples of every plausible
// stride, both L1-resident (all buffers together below 24 KiB at n2).
typedef struct {
  const char *name, *sym; // kernel name, symbol of the function that contains the loop
  int unit_in, unit_out;
  long n1, n2;
  void (*prep)(long n); // optional: fill inputs (called once, with n2)
  void (*run)(long n);
} kernel;

extern unsigned char *IN, *OUT, *AUX;
extern volatile uint64_t SINK;
extern const kernel KERNELS[];
extern const int NKERNELS;

#ifdef __cplusplus
}
#endif
#define NOINLINE __attribute__((noinline, used))
#define K(name, sym, ui, uo, n1, n2, prep, run) {name, sym, ui, uo, n1, n2, prep, run}
#define NK(arr) const int NKERNELS = sizeof(arr) / sizeof(arr[0])
