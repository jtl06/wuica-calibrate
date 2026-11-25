/* SPDX-License-Identifier: ISC */
// hand-written stand-in for cosmopolitan's libc/str/str.h (and its libc/integral/c.inc macros) so that the string files build
// standalone against glibc headers. __vex is cosmopolitan's target_clones("avx") (a runtime dispatcher): empty here, so the
// baseline builds run the SSE code and the -march=x86-64-v3 builds the VEX code. X86_HAVE() is fixed at compile time:
// SSE and AVX on (memset calls its _Microarchitecture("avx") path on every machine), ERMS off (no rep stosb); IsTiny() off;
// kHalfCache3 = 0 (never the non-temporal path).
#pragma once
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("no-tree-loop-distribute-patterns")
#endif
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>
#include <uchar.h>
#define __vex
#define _Microarchitecture(march) __attribute__((__target__(march)))
#define optimizespeed
#define mayalias __attribute__((__may_alias__))
#define __strong_reference(a, b)
#define __weak_reference(a, b)
#define IsTiny() 0
#define X86_HAVE(x) RL_X86_HAVE_##x
#define RL_X86_HAVE_SSE 1
#define RL_X86_HAVE_AVX 1
#define RL_X86_HAVE_ERMS 0
#define kHalfCache3 0
#ifdef __clang__ // GCC builtin used on the (dead, kHalfCache3 = 0) non-temporal paths of memmove/memset
#define __builtin_ia32_movntdq(p, v) __builtin_nontemporal_store((v), (p))
#endif
