/* SPDX-License-Identifier: Apache-2.0 */
// Hand-written stand-in for Zephyr's minimal-libc <string.h>: the sources only need size_t and ZRESTRICT (a Zephyr toolchain
// macro). Functions are renamed zephyr_* by -D in the build line.
#ifndef RL_ZEPHYR_STRING_H
#define RL_ZEPHYR_STRING_H
#include <stddef.h>
#define ZRESTRICT restrict
#endif
