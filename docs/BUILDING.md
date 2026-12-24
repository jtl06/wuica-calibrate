<!-- SPDX-License-Identifier: MIT -->
# Checking, rebuilding and relinking the package

The release archive holds prebuilt programs: 812 static binaries compiled from open-source libraries, and the probe binary.
`run.sh` executes them as you. This page says how to check what you downloaded, how to rebuild a binary from source and compare it
with the shipped one, and how to relink the binaries against a modified C library.

## What can and cannot be verified (0.2.0)

- **The archive**: the release page of https://github.com/jtl06/wuica-calibrate publishes the sha256 of each archive (also in the
  `.sha256` files beside them). Check it before unpacking:

  ```sh
  sha256sum wuica-calibrate-0.2.0.tar.xz        # compare the printed value with the one on the release page
  sha256sum -c wuica-calibrate-0.2.0.tar.xz.sha256   # the same, if you downloaded the .sha256 file from the release page
  ```

- **The files inside**: `SHA256SUMS` lists every file of the package. The runner checks every file it runs or reads (its own
  scripts, the data, the probe binary and every corpus binary it will execute; in a full run every binary of the package) against
  it before it runs anything, and refuses to
  run when `SHA256SUMS` is missing or a file is missing, unlisted or different. That list comes from the same archive, so it
  protects against damage, not against someone who altered the archive: the archive check above does that.
- **There are no signatures in 0.2.0**: no signed tag, no signed checksums, no build attestation. The sha256 on the release page
  is as trustworthy as the GitHub account that publishes it.
- **One binary, by rebuilding it**: below.

## Rebuilding one binary and comparing it

`kit/maint/verify-binary.sh` (in the repository) rebuilds one binary from its library's source at the recorded commit, with the
build lines of `corpus/`, and compares it with the one in your package:

```sh
git clone https://github.com/jtl06/wuica-calibrate && cd wuica-calibrate
sh kit/maint/verify-binary.sh ../wuica-calibrate-0.2.0 zstd.gcc-O2
```

It needs git, python3, make, cmake, gcc-15, clang-22 and the network (or `--mirror DIR`, local clones of the libraries), and no
root. It builds under a scratch directory whose path has exactly 31 characters (in `$TMPDIR` or `/tmp`), because the binaries
contain the absolute paths of their source files and the length of the build root moves every address after the first such
string. Then it compares the two binaries after two normalizations: the build-root path (the rebuilt binary's is replaced by the
released one's, which the script reads from the shipped binary) and the build-id note (`.note.gnu.build-id`, 20 bytes derived
from the build, zeroed in both). It prints `identical` or the first differing offset, and removes its scratch directory.

The comparison is exact only with the toolchain the release was built with, listed in `licenses/toolchain/VERSIONS.txt` of the
package (Ubuntu's gcc-15 15.2.0-16ubuntu1, clang-22 1:22.1.2-1ubuntu1, libc6-dev 2.43-2ubuntu2.7); the script warns when yours
differs. On the release's build machine one binary each of seven libraries (boosthash2, boostsort, cosmolibc, libpng,
zlib-ng, OpenSSL, libjpeg-turbo) was rebuilt this way and compared identical.

## Building the whole package from source

A Linux x86-64 machine with git, python3, make, cmake, gcc-15, clang-22, objdump, dpkg-query and xz; about 20 minutes on 16
threads. The build root must be a directory whose path has exactly 31 characters and no spaces, for the reason above:

```sh
R=/tmp/wuica-calibrate-build-0001                      # a new directory whose path has 31 characters
mkdir -p "$R" && cp -R corpus "$R/tools"                # the build scripts read their inputs from ROOT/tools (a copy: some
                                                        # configuration headers include ../../../src/..., which a symlink breaks)
sh corpus/fetch.sh "$R"                                 # the library sources at the recorded commits (corpus/sources.json)
RL_ROOT=$R bash corpus/build.sh $(python3 -c "import json; print(' '.join(sorted({x['lib'] for x in json.load(open('data/corpus.json'))['loops']})))")
python3 corpus/licenses.py "$R" "$R/dist"              # the license texts and notices of every library
sh kit/package.sh "$R" data out                         # out/wuica-calibrate-0.2.0.tar.xz, the relink archive, sha256 files
```

(Any other new directory whose path has 31 characters and no spaces does as well.) `package.sh` writes
the package and the relinking archive with their sha256 files; the same inputs give the same bytes. The 0.2.0 archives
hold the binaries, probes and object files of 0.1.0 unchanged: `kit/maint/repack.sh` made them from the 0.1.0 archives. With the release's toolchain,
the binaries differ from the released ones only in the build-root path and the build-id. Under a root of another length the code
is the same but the addresses move, and the corpus manifest (`data/corpus.json`, which records every loop's address) no longer
matches.

## Relinking against a modified C library (LGPL)

Every binary links the GNU C Library statically. The GNU C Library is licensed under the LGPL-2.1-or-later, which lets you
use a modified version of it with the programs. This package aims to meet that license's conditions as follows:

- the companion archive `wuica-calibrate-0.2.0-relink.tar.xz` holds every binary's object files (the harness, the driver and the
  library's objects) and its exact link command (`LINK-COMMANDS.txt`, one line per binary, run from the unpacked archive; it
  writes into the archive's empty `bin/` and `kit/probes/`). With the same toolchain the commands reproduce the shipped binaries
  byte for byte; to use a modified C library, add its directory with `-L` (or replace the library archives) on the line of the
  binary you want;
- the C library is Ubuntu's: binary package `libc6-dev` 2.43-2ubuntu2.7, built from the source package **`glibc` 2.43-2ubuntu2.7**
  of Ubuntu. Its complete source is available from Ubuntu: `apt-get source glibc=2.43-2ubuntu2.7` on an Ubuntu system with source
  repositories enabled, or from https://launchpad.net/ubuntu/+source/glibc/2.43-2ubuntu2.7;
- the license texts are in the package (`licenses/toolchain/`).

The C++ runtime (libstdc++, libgcc) is under the GPL-3.0 with the GCC Runtime Library Exception, which permits distributing the
compiled programs under any terms; the compilers' intrinsic headers are under the same exception (GCC) or Apache-2.0 with the
LLVM exception (clang), and the Linux kernel's user-space API headers under the GPL-2.0 with the Linux syscall note.
`licenses/toolchain/README.md` lists them. This page describes what the package provides; it is not legal advice.
