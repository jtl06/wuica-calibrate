/* SPDX-License-Identifier: BSD-3-Clause */
/* Stub common.h for compiling single OpenBLAS kernel/x86_64 C kernels outside the make build (hold-out driver). The build line
   passes the precision (-DDOUBLE or not), the target (-DHASWELL, -DSANDYBRIDGE, -DNEHALEM) and -DCNAME=<unique name>. */
#ifndef RL_OPENBLAS_COMMON_H
#define RL_OPENBLAS_COMMON_H
#include <stddef.h>
#include <stdint.h>
#include <math.h>
typedef long BLASLONG;
typedef unsigned long BLASULONG;
#ifdef DOUBLE
#define FLOAT double
#else
#define FLOAT float
#endif
#define ZERO ((FLOAT)0)
#define ONE ((FLOAT)1)
#ifndef MAX
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#endif
#ifndef MIN
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#endif
#ifndef ABS
#define ABS(x) fabs(x)
#endif
#endif
