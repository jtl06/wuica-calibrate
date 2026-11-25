<!-- SPDX-License-Identifier: MIT -->
# Third-party notices

## In the repository

- `corpus/cfg/`: configuration headers adapted from the libraries' own templates (`config.h.in` and the like), stand-ins for
  headers of the libraries, and tables made by a library's own generators. Each is under the license of the library it belongs
  to, which its `SPDX-License-Identifier` line names.
- `corpus/drivers/curlesc.c`: MIT, except the two digit tables of curl's `lib/mprintf.c` (curl license).
- `corpus/drivers/mlas.cc` and `corpus/drivers/liquiddsp.c` hold small fragments of their library that are not creative
  expression (MLAS's two constant mask tables, MIT; liquid-dsp's struct layout, MIT).
- `data/predictions.json`: the numbers were produced by wuica (GNU AGPL v3, a separate project) from its model data, whose
  instruction tables derive from uops.info measurements. The file contains no wuica code and is provided as data under the terms
  in `LICENSE` ("Scope"); it records the wuica version and commit, the model round and the sha256 of every data file used.
- `data/licenses/licenses.json` and `data/licenses/THIRD-PARTY-LICENSES.md`: the manifest of the licenses of every library, as
  `corpus/licenses.py` wrote it for the released package.

The library sources themselves are not in this repository: `corpus/fetch.sh` fetches them from their own repositories at the
commits in `corpus/sources.json`.

## In the release archives

- `bin/LIBRARY.*`: each binary holds the harness and one driver (MIT), one library's code under its own license, and the static
  C and C++ runtime. `licenses/THIRD-PARTY-LICENSES.md` lists each library, its license, source and commit; `licenses/libraries/`
  holds the license texts and notices of each, collected by `corpus/licenses.py` from the sources at the recorded commits.
- The toolchain's code in every binary: the GNU C Library (LGPL-2.1-or-later), libstdc++ and libgcc (GPL-3.0 with the GCC Runtime
  Library Exception), the compilers' intrinsic headers (GCC: the same; clang: Apache-2.0 with the LLVM exception) and the Linux
  user-space API headers (GPL-2.0 with the Linux syscall note). `licenses/toolchain/README.md` lists them with their texts and
  the exact versions.
- **Relinking**: the companion archive `wuica-calibrate-0.1.0-relink.tar.xz` holds every binary's object files and its exact link
  command, so that any binary can be relinked against a modified C library. The C library is Ubuntu's source package `glibc`
  2.43-2ubuntu2.7 (`apt-get source glibc=2.43-2ubuntu2.7`, or https://launchpad.net/ubuntu/+source/glibc/2.43-2ubuntu2.7). This is
  how the package aims to meet the LGPL's conditions (`docs/BUILDING.md`).
- Two libraries of the original benchmark (Eigen, r8brain-free-src) are not redistributed: no code of theirs is in the archives,
  and their license texts are not shipped.
