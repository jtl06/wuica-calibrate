#!/bin/sh
# SPDX-License-Identifier: MIT
# make_repo.sh DATA DIST OUT: assembles the wuica-calibrate repository (everything it will hold at its root) from this tree.
#   DATA  corpus.json, reference.json, predictions.json (kit/maint/corpus.py and predict.py)
#   DIST  licenses.json as corpus/licenses.py wrote it for the released package (THIRD-PARTY-LICENSES.md is rendered from it)
#   OUT   the directory to (re)create, e.g. calibrate-repo at the top of the wuica repository
# Only MIT files go in: the analysis scripts that drive wuica (rl.py, predict.mjs, extract.mjs, refs.py, kit/maint/predict.py)
# stay in the wuica repository. kit/tests/test_shipping.py checks that every kit file is copied here or excluded on purpose.
# Fails if any file holds an absolute path, a lab host name or a MAC address (the validator's patterns, this check's own and the
# tests' hostile inputs excepted).
set -eu
DATA=$(cd "$1" && pwd); DIST=$(cd "$2" && pwd)
KIT=$(cd "$(dirname "$0")/.." && pwd); RL=$(dirname "$KIT")
rm -rf "$3"; mkdir -p "$3"; OUT=$(cd "$3" && pwd)
cp -R "$KIT/repo/." "$OUT/"
cp "$KIT/pkg/LICENSE" "$OUT/LICENSE"; cp "$KIT/VERSION" "$OUT/VERSION"
# kit/: the runner, the method, the package builder, maintenance tools and tests
mkdir -p "$OUT/kit/probes" "$OUT/kit/pkg" "$OUT/kit/maint" "$OUT/kit/tests"
for f in run.sh runner.py accept.py events.py launch.py pmu.py quality.py report.py validate.py results.schema.json package.sh VERSION; do cp "$KIT/$f" "$OUT/kit/"; done
cp "$KIT/probes/gen.py" "$KIT/probes/harness.c" "$OUT/kit/probes/"
cp "$KIT"/pkg/* "$OUT/kit/pkg/"
for f in "$KIT"/maint/*; do case ${f##*/} in predict.py|__pycache__) ;; *) cp "$f" "$OUT/kit/maint/";; esac; done
cp -R "$KIT/tests/." "$OUT/kit/tests/"
# corpus/: the harness, drivers, build lines and scripts, merged as the build root's tools/ directory holds them
C=$OUT/corpus; mkdir -p "$C/drivers" "$C/cfg" "$C/libs.d" "$C/prov.d"
cp -R "$RL/harness" "$C/"
cp "$RL"/drivers/* "$RL"/holdout/drivers/* "$C/drivers/"
cp -R "$RL"/cfg/. "$RL"/holdout/cfg/. "$C/cfg/"
cp "$RL"/holdout/libs.d/* "$C/libs.d/"; cp "$RL"/holdout/prov.d/* "$C/prov.d/"
cp "$RL/holdout/configs.txt" "$C/configs.txt"; cp "$RL/holdout/domains.json" "$RL/holdout/dropped-loops.md" "$C/"
for f in libs.txt provenance.json sources.json build.sh fetch.sh measure.sh profile.sh profile_par.sh verify.sh licenses.py; do cp "$RL/$f" "$C/"; done
# data/: generated inputs of the package, and the licenses manifest
mkdir -p "$OUT/data/licenses"
for f in corpus.json reference.json predictions.json; do cp "$DATA/$f" "$OUT/data/"; done
cp "$DIST/licenses.json" "$OUT/data/licenses/"
python3 "$C/licenses.py" --md-only "$OUT/data/licenses"
find "$OUT" -name __pycache__ -prune -exec rm -rf {} +
find "$OUT" -name '.DS_Store' -exec rm -f {} +
chmod 755 "$OUT/kit/run.sh" "$OUT/kit/package.sh" "$OUT/corpus/"*.sh "$OUT/kit/maint/"*.sh
# checks: nothing AGPL, no absolute paths, host names or MAC addresses
for f in rl.py predict.mjs extract.mjs refs.py predict.py; do
  if [ -n "$(find "$OUT" -name "$f")" ]; then echo "AGPL file in the repository: $f" >&2; exit 1; fi
done
bad=$(grep -rIl -E '/data/projects|/home/[a-z]|/Users/[A-Za-z]|aethia|alcidae|diomedea|([0-9a-f]{2}:){5}[0-9a-f]{2}' "$OUT" \
      | grep -v -E '/kit/(validate\.py|maint/make_repo\.sh|tests/test_[a-z_]+\.py|maint/make_hostile\.py)$' || true)
if [ -n "$bad" ]; then echo "files with an absolute path, host name or MAC address:" >&2; echo "$bad" >&2; exit 1; fi
n=$(find "$OUT" -type f | wc -l); s=$(du -sh "$OUT" | cut -f1)
echo "wuica-calibrate repository: $n files, $s in $OUT"
