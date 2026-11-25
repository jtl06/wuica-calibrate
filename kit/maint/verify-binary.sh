#!/bin/sh
# SPDX-License-Identifier: MIT
# verify-binary.sh [--mirror DIR] [--keep] PACKAGE BINARY: rebuilds one binary of an unpacked wuica-calibrate package from its
# library's source and compares it with the shipped one (docs/BUILDING.md). Run it from a checkout of the wuica-calibrate
# repository (it uses corpus/ beside kit/). Needs git, python3, make, cmake, gcc-15, clang-22 and the network (or --mirror DIR:
# local clones of the libraries, as fetch.sh takes them); no root.
#   PACKAGE   the unpacked package (wuica-calibrate-VERSION)
#   BINARY    a file name in PACKAGE/bin, e.g. zstd.gcc-O2
#   --keep    keep the scratch build root (printed) instead of removing it
# The build root is a new directory whose path has exactly 31 characters, as the release's had: the binaries contain the absolute
# paths of their source files, and the root's length moves every address after the first one. The comparison replaces the
# rebuilt binary's root with the released one's (read from the shipped binary) and zeroes the 20-byte build-id note in both.
# Exit status 0 when they are identical after that, 1 when they differ, 2 when the rebuild could not be made.
set -eu
MIRROR=; KEEP=
while [ $# -gt 2 ]; do
  case $1 in --mirror) MIRROR=$(cd "$2" && pwd); shift 2;; --keep) KEEP=1; shift;; *) break;; esac
done
[ $# = 2 ] || { echo "usage: verify-binary.sh [--mirror DIR] [--keep] PACKAGE BINARY" >&2; exit 2; }
PKG=$(cd "$1" && pwd); B=$2
HERE=$(cd "$(dirname "$0")" && pwd); REPO=$(dirname "$(dirname "$HERE")"); C=$REPO/corpus
[ -d "$C" ] || { echo "corpus/ not found beside kit/ ($REPO): run this from a checkout of the wuica-calibrate repository" >&2; exit 2; }
[ -f "$PKG/bin/$B" ] || { echo "no binary $B in $PKG/bin" >&2; exit 2; }
case $B in */*|.*) echo "not a binary name: $B" >&2; exit 2;; esac
lib=${B%%.*}; cfg=${B#*.}

# the toolchain: the comparison is exact only with the release's (licenses/toolchain/VERSIONS.txt)
V=$PKG/licenses/toolchain/VERSIONS.txt
for t in gcc-15 clang-22; do
  have=$($t --version 2>/dev/null | head -1 || echo "$t: not found")
  grep -qxF "$have" "$V" 2>/dev/null || echo "warning: $have differs from the release's toolchain ($V): the comparison may fail"
done
if command -v dpkg-query > /dev/null; then
  have=$(dpkg-query -W -f '${Package} ${Version}' libc6-dev 2>/dev/null || true)
  grep -q "^$have;" "$V" 2>/dev/null || echo "warning: $have differs from the release's C library ($V): the comparison may fail"
fi

# a scratch root of 31 characters: TMPDIR or /tmp, a name padded to the length
base=${TMPDIR:-/tmp}; base=${base%/}
[ $((${#base} + 13)) -le 31 ] || base=/tmp
pad=$((31 - ${#base} - 7))
X=$(printf '%*s' "$pad" '' | tr ' ' X)
R=$(mktemp -d "$base/wuica-$X")
case $R in *[[:space:]]*) echo "the scratch root has a space: set TMPDIR" >&2; exit 2;; esac
[ ${#R} = 31 ] || { echo "could not make a build root of 31 characters ($R)" >&2; rmdir "$R"; exit 2; }
cleanup() { if [ -z "$KEEP" ]; then rm -rf "$R"; else echo "build root kept: $R"; fi; }
trap cleanup EXIT
trap 'exit 2' INT TERM HUP

# the library's source trees (licenses.json of the package), fetched at the recorded commits, and the one configuration built
cp -R "$C" "$R/tools"
trees=$(python3 -c "import json, sys
for m in json.load(open(sys.argv[1])):
    if m['library'] == sys.argv[2]:
        print(' '.join(m['trees']))" "$PKG/licenses/licenses.json" "$lib")
[ -n "$trees" ] || { echo "library $lib not found in $PKG/licenses/licenses.json" >&2; exit 2; }
echo "rebuilding $B in $R (source trees: $trees)"
if [ -n "$MIRROR" ]; then sh "$C/fetch.sh" "$R" --mirror "$MIRROR" $trees > "$R/fetch.log" 2>&1 || { tail -5 "$R/fetch.log" >&2; exit 2; }
else sh "$C/fetch.sh" "$R" $trees > "$R/fetch.log" 2>&1 || { tail -5 "$R/fetch.log" >&2; exit 2; }; fi
RL_ROOT=$R RL_ONLY=$cfg bash "$R/tools/build.sh" "$lib" > "$R/build.log" 2>&1 || true
[ -f "$R/bin/$B" ] || { echo "the rebuild failed:" >&2; tail -5 "$R/build.log" >&2; exit 2; }

python3 - "$PKG/bin/$B" "$R/bin/$B" "$R" <<'EOF'
import re, struct, sys
shipped, rebuilt, root = open(sys.argv[1], 'rb').read(), open(sys.argv[2], 'rb').read(), sys.argv[3].encode()

def build_id(d):
    """(offset, size) of the build-id note's descriptor (ELF64 section .note.gnu.build-id), or None"""
    if d[:4] != b'\x7fELF' or d[4] != 2:
        return None
    shoff, = struct.unpack_from('<Q', d, 0x28)
    shentsize, shnum, shstrndx = struct.unpack_from('<HHH', d, 0x3a)
    sh = [struct.unpack_from('<IIQQQQIIQQ', d, shoff + i * shentsize) for i in range(shnum)]
    stroff = sh[shstrndx][4]
    for s in sh:
        name = d[stroff + s[0]:d.index(b'\0', stroff + s[0])]
        if name == b'.note.gnu.build-id':
            namesz, descsz = struct.unpack_from('<II', d, s[4])
            return s[4] + 12 + ((namesz + 3) & ~3), descsz
    return None

def norm(d, frm=None, to=None):
    d = bytearray(d.replace(frm, to) if frm else d)
    b = build_id(bytes(d))
    if b:
        d[b[0]:b[0] + b[1]] = b'\0' * b[1]
    return bytes(d)

m = re.search(rb'(/[\x21-\x7e]{30})/(?:src|tools)/', shipped)
n = rebuilt.count(root)
if m:
    a, b = norm(shipped), norm(rebuilt, root, m.group(1))
else:  # the binary holds no source path (no assertion messages): nothing to replace
    a, b = norm(shipped), norm(rebuilt)
if a == b:
    print('identical: %s (%s, and the build-id zeroed)' % (sys.argv[1].rsplit('/', 1)[1], 'the build root replaced, %d occurrences' % n if n
                                                            else 'no build-root path in it'))
    sys.exit(0)
i = next((k for k in range(min(len(a), len(b))) if a[k] != b[k]), min(len(a), len(b)))
print('DIFFERENT: %s (sizes %d and %d; first difference at offset %d)' % (sys.argv[1].rsplit('/', 1)[1], len(a), len(b), i))
sys.exit(1)
EOF
