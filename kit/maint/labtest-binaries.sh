#!/bin/bash
# SPDX-License-Identifier: MIT
# labtest-binaries.sh ARCHIVE RELINK_ARCHIVE WORKDIR MIRROR LIBS...: the two ways to check the shipped binaries, on the build machine
# (no measuring; a shared lease is enough):
#   1. the relink archive's LINK-COMMANDS.txt, each line as written, for 20 binaries and the probe, compared with the package's;
#   2. kit/maint/verify-binary.sh for one binary of each library in LIBS, sources from MIRROR (local clones, no network).
set -u
ARCHIVE=$(cd "$(dirname "$1")" && pwd)/$(basename "$1"); RELINK=$(cd "$(dirname "$2")" && pwd)/$(basename "$2"); T=$3; MIRROR=$4; shift 4
HERE=$(cd "$(dirname "$0")" && pwd)
rm -rf "$T"; mkdir -p "$T"; cd "$T" || exit 1
tar -xJf "$ARCHIVE"; tar -xJf "$RELINK"; P=$(echo "$T"/wuica-calibrate-*[0-9]); Q=$P-relink
echo "### 1 LINK-COMMANDS.txt, as written, from the unpacked relink archive"
cd "$Q" && (grep -v '^#' LINK-COMMANDS.txt | grep -E -- '-o kit/probes/probe ' ; grep -v '^#' LINK-COMMANDS.txt | grep -- '-o bin/' | awk 'NR % 40 == 1' | head -20) > "$T/sample.txt"
while IFS= read -r cmd; do
  out=$(echo "$cmd" | sed -E 's/.* -o ([^ ]+) .*/\1/')
  sh -c "$cmd" 2> "$T/err.txt" || { echo "  FAIL $out: $(tail -1 "$T/err.txt")"; continue; }
  cmp -s "$out" "$P/$out" && echo "  identical $out" || echo "  DIFFERS $out"
done < "$T/sample.txt"
cd "$T"
echo "### 2 rebuilding one binary per library and comparing"
for lib in "$@"; do
  b=$(ls "$P/bin" | grep "^$lib\.gcc-O2$" || ls "$P/bin" | grep "^$lib\." | head -1)
  sh "$HERE/verify-binary.sh" --mirror "$MIRROR" "$P" "$b" 2>&1 | grep -v '^rebuilding' | sed 's/^/  /'
done
