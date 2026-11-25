<!-- SPDX-License-Identifier: MIT -->
# Licenses of this package

| Part | License |
|---|---|
| `run.sh`, `kit/` (runner, report, validator, schema, probe generator, probe harness and the probe binary's own code), `docs/`, `README.md`, `CHANGELOG.md` | MIT, `kit/LICENSE` |
| The measuring harness and the drivers compiled into every binary in `bin/` | MIT, `kit/LICENSE` |
| `data/corpus.json`, `data/reference.json` (the corpus manifest, the benchmark's measurements) | MIT, `kit/LICENSE` |
| `data/predictions.json` | numbers produced by wuica (GNU AGPL v3, a separate project) from its model data, whose instruction tables derive from uops.info measurements; no wuica code; provided as data under `kit/LICENSE` (its "Scope" section) |
| Each library's code compiled into `bin/LIBRARY.*` | the library's own license: `licenses/THIRD-PARTY-LICENSES.md`, texts and notices in `licenses/libraries/LIBRARY/`, machine-readable list in `licenses/licenses.json` |
| The static C and C++ runtime in every binary (`bin/*`, `kit/probes/probe`) | GNU C Library: LGPL-2.1-or-later; libstdc++ and libgcc: GPL-3.0 with the GCC Runtime Library Exception; see `licenses/toolchain/README.md` |
| Compiler intrinsic headers and Linux user-space API headers compiled into the binaries | GCC: GPL-3.0 with the GCC Runtime Library Exception; clang: Apache-2.0 with the LLVM exception; Linux: GPL-2.0 with the Linux syscall note (`licenses/toolchain/`) |

**Relinking.** The binaries are linked statically against the GNU C Library. The companion archive
`wuica-calibrate-0.1.0-relink.tar.xz` has the object files of every binary and the exact link command of each; the C library is
Ubuntu's source package `glibc` 2.43-2ubuntu2.7. This is how the package aims to meet the LGPL's conditions; `docs/BUILDING.md`
says how to relink and where the C library's source is.

The libraries included were selected because their licenses permit redistribution in binary form. Two libraries of the benchmark
(Eigen, r8brain-free-src) are not included: no code of theirs is in the package, and their license texts are not shipped
(`licenses/THIRD-PARTY-LICENSES.md` lists them as not redistributed).
