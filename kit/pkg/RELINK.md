<!-- SPDX-License-Identifier: MIT -->
# Relinking the wuica-calibrate binaries

Every binary of the wuica-calibrate package is linked statically against the GNU C Library (LGPL-2.1-or-later,
`LGPL-2.1.txt`). This archive lets you relink any of them, for example against a modified C library; it is how the package aims
to meet the LGPL's conditions.

- `build/BINARY/*.o`: the binary's object files (the measuring harness `main.o`, the driver `driver.o`, and the library's objects);
- `probe/*.o`: the probe binary's objects;
- `LINK-COMMANDS.txt`: the exact command that produced each binary, one per line. Run a line from this directory (the one holding
  this file): it writes the binary into `bin/` or `kit/probes/`, which are here and empty. For example
  `sh -c "$(grep -- '-o bin/zstd.gcc-O2 ' LINK-COMMANDS.txt)"`;
- `TOOLCHAIN.txt`: the compilers and the distribution packages used, with their source packages.

With the same toolchain the commands reproduce the shipped binaries byte for byte. To link against another C library, add its
static archive's directory with `-L` (and `-nostdlib` plus its start files, if needed) to the command.

The C library is Ubuntu's binary package `libc6-dev` 2.43-2ubuntu2.7, built from Ubuntu's source package `glibc` 2.43-2ubuntu2.7.
Its complete source: `apt-get source glibc=2.43-2ubuntu2.7` (on Ubuntu, with source repositories enabled), or
https://launchpad.net/ubuntu/+source/glibc/2.43-2ubuntu2.7. Project: https://github.com/jtl06/wuica-calibrate.
