/* SPDX-License-Identifier: MIT */ // llvmlibc (Apache-2.0 WITH LLVM-exception): LLVM libc's memcpy, memmove, memset, memcmp, bcmp, strlen, memchr and strcmp
// (libc/src/string, libc/src/strings), built in overlay mode in namespace __llvm_libc_rl (no C-name aliases), with the Linux
// configuration's clang_vector string_length / find_first_character implementations (gcc: the x86 intrinsic versions). The
// x86 memory_utils implementations are chosen at compile time from the target flags (no runtime dispatch).
#include "harness.h"
#include "src/string/memcpy.h"
#include "src/string/memmove.h"
#include "src/string/memset.h"
#include "src/string/memcmp.h"
#include "src/strings/bcmp.h"
#include "src/string/strlen.h"
#include "src/string/memchr.h"
#include "src/string/strcmp.h"
namespace L = LIBC_NAMESPACE;
static void prep(long n) {
  (void)n;
  for (int i = 0; i < 16384; i++) IN[i] = 'a' + i % 23, AUX[i] = IN[i];
}
static void rmcp(long n) { SINK += (uintptr_t)L::memcpy(OUT, IN, n); }
static void rmmv(long n) { SINK += (uintptr_t)L::memmove(OUT + 64, OUT, n); } // overlapping, dst > src: backward copy
static void rms(long n) { SINK += (uintptr_t)L::memset(OUT, 7, n); }
static void rcmp(long n) { SINK += L::memcmp(IN, AUX, n); }
static void rbcmp(long n) { SINK += L::bcmp(IN, AUX, n); }
// the terminator / target byte sits just after n bytes
static void rsl(long n) { IN[n] = 0; SINK += L::strlen((char *)IN); IN[n] = 'a'; }
static void rmc(long n) { IN[n] = 0; SINK += (uintptr_t)L::memchr(IN, 0, 16384); IN[n] = 'a'; }
static void rscmp(long n) {
  IN[n] = 0, AUX[n] = 0;
  SINK += L::strcmp((char *)IN, (char *)AUX);
  IN[n] = AUX[n] = 'a';
}
const kernel KERNELS[] = {
  K("memcpy", "_ZN14__llvm_libc_rl6memcpyEPvPKvm", 1, 1, 4096, 8192, prep, rmcp),
  K("memmove", "_ZN14__llvm_libc_rl7memmoveEPvPKvm", 1, 1, 4096, 8192, prep, rmmv),
  K("memset", "_ZN14__llvm_libc_rl6memsetEPvim", 0, 1, 4096, 8192, prep, rms),
  K("memcmp", "_ZN14__llvm_libc_rl6memcmpEPKvS1_m", 1, 0, 4096, 8192, prep, rcmp),
  K("bcmp", "_ZN14__llvm_libc_rl4bcmpEPKvS1_m", 1, 0, 4096, 8192, prep, rbcmp),
  K("strlen", "_ZN14__llvm_libc_rl6strlenEPKc", 1, 0, 4096, 8192, prep, rsl),
  K("memchr", "_ZN14__llvm_libc_rl6memchrEPKvim", 1, 0, 4096, 8192, prep, rmc),
  K("strcmp", "_ZN14__llvm_libc_rl6strcmpEPKcS1_", 1, 0, 4096, 8192, prep, rscmp),
};
NK(KERNELS);
