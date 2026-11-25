#!/bin/sh
# SPDX-License-Identifier: MIT
# package.sh ROOT DATA OUT [--all]: builds the release archives on the build machine.
#   ROOT  the corpus build root (bin/, build/ from build.sh, dist/ from licenses.py)
#   DATA  corpus.json, reference.json (maint/corpus.py) and predictions.json (maint/predict.py)
#   OUT   where the archives go:
#           wuica-calibrate-VERSION.tar.xz          the package: runner, binaries, probes, data, documents, licenses, SHA256SUMS
#           wuica-calibrate-VERSION-relink.tar.xz   every shipped binary's object files and its exact link command (the static
#                                                   GNU C Library is LGPL-2.1: a recipient may relink against a modified one)
#           *.sha256                                their checksums
#   --all ship every binary of the redistributable libraries (2,090), not only the 812 that hold corpus loops
# Needs gcc-15 (the probe binary), xz, dpkg-query and Python 3. Reproducible: the same inputs give the same bytes (fixed order,
# times and owners in the archives; xz with a fixed block size, whose output does not depend on the number of threads).
set -eu
ROOT=$(cd "$1" && pwd); DATA=$(cd "$2" && pwd); mkdir -p "$3"; OUT=$(cd "$3" && pwd); ALL=${4:-}
KIT=$(cd "$(dirname "$0")" && pwd); TOP=$(dirname "$KIT")
# the corpus scripts and data: the wuica-calibrate repository (corpus/) or the wuica repository (tools/real-loops, holdout/)
if [ -d "$TOP/corpus" ]; then C=$TOP/corpus; CONFIGS=$C/configs.txt; PROVD=$C/prov.d; DOCS=$TOP
else C=$TOP; CONFIGS=$C/holdout/configs.txt; PROVD=$C/holdout/prov.d; DOCS=$KIT/repo; fi
VER=$(cat "$KIT/VERSION")
NAME=wuica-calibrate-$VER
export SOURCE_DATE_EPOCH=${SOURCE_DATE_EPOCH:-1795392000}  # 2026-11-23 00:00 UTC
export LC_ALL=C
ST=$OUT/stage; rm -rf "$ST"; mkdir -p "$ST/$NAME" "$ST/$NAME-relink"
P=$ST/$NAME; Q=$ST/$NAME-relink
umask 022

# the runner, its data and its documents (every file the runner runs or reads is listed in SHA256SUMS below)
mkdir -p "$P/kit/probes" "$P/data" "$P/bin" "$P/licenses" "$P/docs"
for f in runner.py accept.py events.py launch.py pmu.py quality.py report.py validate.py results.schema.json; do cp "$KIT/$f" "$P/kit/$f"; done
cp "$KIT/pkg/LICENSE" "$P/kit/LICENSE"
cp "$KIT/run.sh" "$P/run.sh"; chmod 755 "$P/run.sh"
cp "$KIT/pkg/README.md" "$P/README.md"; cp "$KIT/pkg/LICENSE.md" "$P/LICENSE.md"
cp "$DOCS/CHANGELOG.md" "$DOCS/THIRD-PARTY-NOTICES.md" "$P/"
for f in EXPERIMENTS.md METHOD.md RESULT-FORMAT.md SUBMITTING.md BUILDING.md; do cp "$DOCS/docs/$f" "$P/docs/$f"; done
printf '%s\n' "$VER" > "$P/VERSION"
for f in corpus.json reference.json predictions.json; do cp "$DATA/$f" "$P/data/$f"; done

# the probe binary (sources shipped beside it; objects and link command in the relink archive)
python3 "$KIT/probes/gen.py" "$P/kit/probes" > /dev/null
cp "$KIT/probes/gen.py" "$KIT/probes/harness.c" "$P/kit/probes/"
mkdir -p "$Q/probe" "$Q/bin" "$Q/kit/probes"
( cd "$P/kit/probes" && gcc-15 -O2 -c harness.c -o "$Q/probe/harness.o" && gcc-15 -c probes.s -o "$Q/probe/probes.o" \
  && gcc-15 -static -o probe "$Q/probe/harness.o" "$Q/probe/probes.o" )
L=$Q/LINK-COMMANDS.txt
{ echo "# The exact link command of every binary in wuica-calibrate-$VER.tar.xz, one per line. Run them from this directory (the"
  echo "# one holding this file); each writes its binary into bin/ or kit/probes/, which are here and empty. With the toolchain"
  echo "# named in TOOLCHAIN.txt the result is byte-identical to the shipped binary. To link against a modified C library, add its"
  echo "# directory with -L (or replace the library archives) on the line of the binary you want."
  echo "gcc-15 -static -o kit/probes/probe probe/harness.o probe/probes.o"; } > "$L"

# the binaries: those holding corpus loops (or, with --all, every binary of a library not marked redistribute: false)
python3 - "$DATA/corpus.json" "$ROOT" "$C" "$ALL" "$PROVD" > "$ST/bins.txt" <<'EOF'
import json, os, sys
c = json.load(open(sys.argv[1]))
if sys.argv[4] == '--all':
    prov = json.load(open(os.path.join(sys.argv[3], 'provenance.json')))
    for f in sorted(os.listdir(sys.argv[5])):
        prov.update(json.load(open(os.path.join(sys.argv[5], f))))
    bins = [b for b in sorted(os.listdir(os.path.join(sys.argv[2], 'bin'))) if prov[b.split('.')[0]].get('redistribute') is not False]
else:
    bins = sorted({x['bin'] for x in c['loops']})
print('\n'.join(bins))
EOF
n=0
while read -r b; do
  cp "$ROOT/bin/$b" "$P/bin/$b"
  # objects in link order (build.sh: main.o, driver.o, then the library's objects as numbered) and the exact command
  cfg=${b#*.}; cc=$(awk -v c="$cfg" '$1 == c {print $2}' "$CONFIGS")
  case $cc in gcc*) cxx=g++-${cc#gcc-};; clang*) cxx=clang++-${cc#clang-};; esac
  mkdir -p "$Q/build/$b"
  objs=$(cd "$ROOT/build/$b" && ls | grep -E '^[0-9]+\..*\.o$' | sort -n | tr '\n' ' ')
  for o in main.o driver.o $objs; do cp "$ROOT/build/$b/$o" "$Q/build/$b/$o"; done
  case $cxx in clang*) nopie=;; *) nopie=' -no-pie';; esac  # clang ignores -no-pie with -static, and warns
  line="$cxx -static$nopie -o bin/$b build/$b/main.o build/$b/driver.o"
  for o in $objs; do line="$line build/$b/$o"; done
  echo "$line -lm" >> "$L"
  n=$((n+1))
done < "$ST/bins.txt"

# licenses: each redistributed library's (licenses.py; the not-redistributed libraries' texts are left out), and the toolchain's
cp -R "$ROOT/dist/LICENSES" "$P/licenses/libraries"; cp "$ROOT/dist/licenses.json" "$P/licenses/"
python3 - "$P/licenses" <<'EOF'
import json, os, shutil, sys
for m in json.load(open(os.path.join(sys.argv[1], 'licenses.json'))):
    if m['redistribute'] is False:
        shutil.rmtree(os.path.join(sys.argv[1], 'libraries', m['library']), ignore_errors=True)
EOF
python3 "$C/licenses.py" --md-only "$P/licenses"
T=$P/licenses/toolchain; mkdir -p "$T"
cp /usr/share/common-licenses/LGPL-2.1 "$T/LGPL-2.1.txt"
cp /usr/share/common-licenses/GPL-3 "$T/GPL-3.txt"
cp /usr/share/common-licenses/GPL-2 "$T/GPL-2.txt"
cp /usr/share/common-licenses/Apache-2.0 "$T/Apache-2.0.txt"
cp /usr/share/doc/libc6/copyright "$T/glibc-copyright.txt"
cp /usr/share/doc/gcc-15-base/copyright "$T/gcc-copyright.txt"
cp /usr/share/doc/clang-22/copyright "$T/clang-copyright.txt"
cp /usr/share/doc/linux-libc-dev/copyright "$T/linux-libc-dev-copyright.txt"
cp "$KIT/pkg/TOOLCHAIN.md" "$T/README.md"
{ echo "Toolchain of every binary in this package (static linking), as installed on the build machine:"
  gcc-15 --version | head -1; clang-22 --version | head -1
  echo "Distribution packages (binary package, version; source package, version):"
  dpkg-query -W -f '${Package} ${Version}; source ${source:Package} ${source:Version}\n' libc6-dev libgcc-15-dev libstdc++-15-dev \
    gcc-15 clang-22 linux-libc-dev 2>/dev/null || true; } > "$T/VERSIONS.txt"
cp "$T/VERSIONS.txt" "$Q/TOOLCHAIN.txt"
cp "$KIT/pkg/RELINK.md" "$Q/README.md"; cp "$T/LGPL-2.1.txt" "$Q/"

# checksums of every file of the package (the runner refuses to run without them), then the archives
( cd "$P" && find . -type f ! -name SHA256SUMS | sed 's|^\./||' | sort | while IFS= read -r f; do sha256sum "$f"; done > SHA256SUMS )
( cd "$Q" && find . -type f ! -name SHA256SUMS | sed 's|^\./||' | sort | while IFS= read -r f; do sha256sum "$f"; done > SHA256SUMS )
for d in "$NAME" "$NAME-relink"; do
  python3 "$KIT/maint/pack.py" "$ST/$d" | xz -9 -T8 --block-size=134217728 -c > "$OUT/$d.tar.xz"
  ( cd "$OUT" && sha256sum "$d.tar.xz" > "$d.tar.xz.sha256" )
done
echo "$n binaries"
( cd "$OUT" && ls -l "$NAME.tar.xz" "$NAME-relink.tar.xz" && cat "$NAME.tar.xz.sha256" "$NAME-relink.tar.xz.sha256" )
du -sh "$P" "$Q"
