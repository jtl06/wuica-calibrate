#!/bin/sh
# SPDX-License-Identifier: MIT
# repack.sh OLD DATA OUT: the release archives of a version that changes only the runner's scripts, data and documents: the
# binaries, the probes, the object files and the library licenses are taken as they are from an earlier release.
#   OLD   a directory holding the unpacked wuica-calibrate-X/ and wuica-calibrate-X-relink/ of that release (only these two)
#   DATA  corpus.json, reference.json, predictions.json; corpus.json must be the earlier release's
#   OUT   where the new archives and their sha256 files go (as package.sh's)
# Stops if the corpus, the probes or the probe harness changed: that needs package.sh.
set -eu
OLD=$(cd "$1" && pwd); DATA=$(cd "$2" && pwd); mkdir -p "$3"; OUT=$(cd "$3" && pwd)
KIT=$(cd "$(dirname "$0")/.." && pwd); TOP=$(dirname "$KIT")
if [ -d "$TOP/corpus" ]; then DOCS=$TOP; else DOCS=$KIT/repo; fi
VER=$(cat "$KIT/VERSION"); NAME=wuica-calibrate-$VER
export SOURCE_DATE_EPOCH=${SOURCE_DATE_EPOCH:-1795392000}  # as package.sh
export LC_ALL=C
umask 022
OQ=$(ls -d "$OLD"/wuica-calibrate-*-relink); OP=${OQ%-relink}; OVER=${OP##*/wuica-calibrate-}
( cd "$OP" && sha256sum --quiet -c SHA256SUMS ); ( cd "$OQ" && sha256sum --quiet -c SHA256SUMS )
ST=$OUT/stage; rm -rf "$ST"; mkdir -p "$ST"
P=$ST/$NAME; Q=$ST/$NAME-relink
cp -R "$OP" "$P"; cp -R "$OQ" "$Q"
cmp "$DATA/corpus.json" "$P/data/corpus.json"
cmp "$KIT/probes/harness.c" "$P/kit/probes/harness.c"
cmp "$KIT/probes/gen.py" "$P/kit/probes/gen.py"
for f in runner.py accept.py events.py launch.py pmu.py quality.py report.py validate.py results.schema.json; do cp "$KIT/$f" "$P/kit/$f"; done
cp "$KIT/pkg/LICENSE" "$P/kit/LICENSE"
cp "$KIT/run.sh" "$P/run.sh"; chmod 755 "$P/run.sh"
cp "$KIT/pkg/README.md" "$P/README.md"; cp "$KIT/pkg/LICENSE.md" "$P/LICENSE.md"
cp "$DOCS/CHANGELOG.md" "$DOCS/THIRD-PARTY-NOTICES.md" "$P/"
for f in EXPERIMENTS.md METHOD.md RESULT-FORMAT.md SUBMITTING.md BUILDING.md; do cp "$DOCS/docs/$f" "$P/docs/$f"; done
printf '%s\n' "$VER" > "$P/VERSION"
for f in reference.json predictions.json; do cp "$DATA/$f" "$P/data/$f"; done
cp "$KIT/pkg/TOOLCHAIN.md" "$P/licenses/toolchain/README.md"
cp "$KIT/pkg/RELINK.md" "$Q/README.md"
sed -i "1s/wuica-calibrate-$OVER\.tar/$NAME.tar/" "$Q/LINK-COMMANDS.txt"
( cd "$P" && find . -type f ! -name SHA256SUMS | sed 's|^\./||' | sort | while IFS= read -r f; do sha256sum "$f"; done > SHA256SUMS )
( cd "$Q" && find . -type f ! -name SHA256SUMS | sed 's|^\./||' | sort | while IFS= read -r f; do sha256sum "$f"; done > SHA256SUMS )
echo "changed since $OVER:"
diff "$OP/SHA256SUMS" "$P/SHA256SUMS" | sed -n 's/^> [0-9a-f]*  /  /p'
diff "$OQ/SHA256SUMS" "$Q/SHA256SUMS" | sed -n 's/^> [0-9a-f]*  /  relink: /p'
for d in "$NAME" "$NAME-relink"; do
  ( python3 "$KIT/maint/pack.py" "$ST/$d" | xz -9 -T8 --block-size=134217728 -c > "$OUT/$d.tar.xz"
    cd "$OUT" && sha256sum "$d.tar.xz" > "$d.tar.xz.sha256" ) &
done
wait
cat "$OUT/$NAME.tar.xz.sha256" "$OUT/$NAME-relink.tar.xz.sha256"
