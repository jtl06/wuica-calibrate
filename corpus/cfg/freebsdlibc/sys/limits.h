/* SPDX-License-Identifier: BSD-2-Clause AND BSD-3-Clause */
// hand-written stand-in for FreeBSD's <sys/limits.h> (strlen.c needs LONG_BIT)
#pragma once
#include <limits.h>
#ifndef LONG_BIT
#define LONG_BIT 64
#endif
