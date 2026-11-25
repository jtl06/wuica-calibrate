<!-- SPDX-License-Identifier: MIT -->
# The toolchain's code in the binaries

Every binary (`bin/*`, `kit/probes/probe`) was compiled with Ubuntu's gcc-15 or clang-22 and linked statically with g++-15 or
gcc-15 (`VERSIONS.txt` names the exact versions and their source packages). Besides the harness, a driver and one library, it
contains code of the toolchain:

| Part | License | Texts here |
|---|---|---|
| the GNU C Library (static libc, libm) | LGPL-2.1-or-later, some files under other permissive terms | `LGPL-2.1.txt`, `glibc-copyright.txt` |
| libstdc++ and libgcc (C++ binaries; libgcc in all) | GPL-3.0-or-later WITH GCC-exception-3.1 (the GCC Runtime Library Exception permits distributing the compiled program under any terms) | `GPL-3.txt`, `gcc-copyright.txt` |
| GCC's intrinsic headers (`immintrin.h` and the like), where a source includes them | GPL-3.0-or-later WITH GCC-exception-3.1 | `GPL-3.txt`, `gcc-copyright.txt` |
| clang's intrinsic headers, in the binaries built with clang | Apache-2.0 WITH LLVM-exception (the exception permits embedding them in object code without the license's notice conditions) | `Apache-2.0.txt`, `clang-copyright.txt` |
| the Linux kernel's user-space API headers (`linux/perf_event.h` in the harness; others through the C library) | GPL-2.0 WITH Linux-syscall-note (the note excludes programs that use kernel services by normal system calls; its text: https://github.com/torvalds/linux/blob/master/LICENSES/exceptions/Linux-syscall-note) | `GPL-2.txt`, `linux-libc-dev-copyright.txt` |

**Relinking.** The companion archive `wuica-calibrate-0.1.0-relink.tar.xz` holds every binary's object files and link command, so
that the binaries can be relinked against a modified C library; the C library's source is Ubuntu's source package `glibc` of the
version in `VERSIONS.txt` (`docs/BUILDING.md`). This is how the package aims to meet the LGPL's conditions; it is a description,
not legal advice.
