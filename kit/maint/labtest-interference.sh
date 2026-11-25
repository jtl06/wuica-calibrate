#!/bin/bash
# SPDX-License-Identifier: MIT
# labtest-interference.sh ARCHIVE WORKDIR CPU SIBLING OTHERS [CASES]: the quality checks against deliberate interference, on a lab
# machine with counters (run it under an exclusive lease; it loads the machine on purpose). For each case a --quick run on CPU
# with busy loops pinned to: nothing (quiet), CPU itself (own), its SMT sibling (sibling), the CPUs in OTHERS (others, e.g.
# "8 9 10 11 12 13"). Prints each run's verdict, reasons and interference checks, and how far its values moved from the quiet
# run's. The busy loops are killed on any exit. CASES defaults to "quiet own sibling others".
set -u
ARCHIVE=$(cd "$(dirname "$1")" && pwd)/$(basename "$1"); W=$2; CPU=$3; SIB=$4; OTHERS=$5; CASES=${6:-quiet own sibling others}
rm -rf "$W"; mkdir -p "$W"; cd "$W" || exit 1
tar -xJf "$ARCHIVE" && cd wuica-calibrate-* || exit 1
HOGS=()
hog() { local h; for h in "$@"; do taskset -c "$h" sh -c 'while :; do :; done' & HOGS+=($!); done; }
unhog() { for p in "${HOGS[@]}"; do kill "$p" 2>/dev/null; done; wait 2>/dev/null; HOGS=(); }
trap unhog EXIT INT TERM HUP
for c in $CASES; do
  case $c in quiet) ;; own) hog "$CPU";; sibling) hog "$SIB";; others) hog $OTHERS;; *) echo "unknown case $c"; continue;; esac
  s=$(date +%s); ./run.sh --quick --yes --cpu "$CPU" --out "out-$c" > "$c.log" 2>&1; rc=$?; unhog
  echo "## $c: exit $rc, $(( $(date +%s) - s )) s"
  [ -f "out-$c/results.json" ] || { tail -5 "$c.log"; continue; }
  python3 - "out-$c/results.json" out-quiet/results.json <<'PY'
import json, os, sys
r = json.load(open(sys.argv[1])); q = r['quality']; c = q['checks']
print('  verdict:', q['verdict'])
for x in q['reasons']:
    print('   -', x[:160])
print('  interference:', c.get('interference'))
print('  clock:', c.get('frequency'))
print('  control:', {k: v for k, v in c.get('control', {}).items() if k != 'detail'})
print('  loops:', c.get('loops'))
if sys.argv[1] != sys.argv[2] and os.path.exists(sys.argv[2]):
    a = {x['id']: x['cpi'] for x in json.load(open(sys.argv[2]))['loops'] if x['status'] == 'accepted'}
    b = {x['id']: x['cpi'] for x in r['loops'] if x['status'] == 'accepted'}
    d = sorted(b[i] / a[i] - 1 for i in a if i in b)
    if d:
        print('  against the quiet run: %d loops in both, median change %+.1f %%, within 1 %%: %.1f %%' % (
            len(d), 100 * d[len(d) // 2], 100 * sum(abs(x) <= 0.01 for x in d) / len(d)))
PY
done
