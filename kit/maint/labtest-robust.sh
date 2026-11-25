#!/bin/bash
# SPDX-License-Identifier: MIT
# labtest-robust.sh ARCHIVE WORKDIR: the runner's failure and interrupt paths on a lab machine with counters (run it under an
# exclusive lease; it measures briefly). Each case prints what happened and what is left: files in the output directory,
# temporary files, and processes whose working directory is under WORKDIR. Expected: no traceback anywhere, nothing written
# before the confirmation, no process left, no *.tmp or list file left, and an inherited RL_*/WUICA_* variable changes nothing.
set -u
ARCHIVE=$(cd "$(dirname "$1")" && pwd)/$(basename "$1"); T=$2
rm -rf "$T"; mkdir -p "$T"; cd "$T" || exit 1
tar -xJf "$ARCHIVE"; P=$(echo "$T"/wuica-calibrate-*); cd "$P" || exit 1
survivors() { for p in /proc/[0-9]*; do c=$(readlink "$p/cwd" 2>/dev/null); m=$( (tr '\0' ' ' < "$p/cmdline") 2>/dev/null)
  case "$c" in "$T"*) case "$m" in *labtest-robust.sh*|*sleep*) ;; *) echo "  SURVIVOR pid ${p#/proc/} $(echo "$m" | cut -c1-100)";; esac;; esac; done; }
leftovers() { find "$1" \( -name '*.tmp' -o -name 'list.*' \) 2>/dev/null | sed 's/^/  LEFTOVER /'; }
tb() { grep -l Traceback "$@" 2>/dev/null | sed 's/^/  TRACEBACK in /'; }
waitfor() { for i in $(seq 1 "$2"); do grep -q "$1" "$3" 2>/dev/null && return 0; sleep 1; done; return 1; }

echo "### 1 --fresh on a directory the runner did not make (the review's B1)"
mkdir -p "$T/scratch/work/mydata"; echo precious > "$T/scratch/work/mydata/file.txt"; echo keep > "$T/scratch/report.md"
./run.sh --probes-only --fresh --yes --out "$T/scratch" > t1.log 2>&1; echo "  exit $?: $(tail -1 t1.log)"
cat "$T/scratch/work/mydata/file.txt" "$T/scratch/report.md" | tr '\n' ' '; echo "(both must still be there)"
for o in / ~ "$P"; do ./run.sh --probes-only --yes --out "$o" > t1b.log 2>&1; echo "  --out $o: exit $?: $(tail -1 t1b.log)"; done

echo "### 2 the prompt: end of input, Ctrl-C, n (nothing may be written)"
printf '' | script -qfec './run.sh --probes-only --out o-t2a' /dev/null > t2a.log; echo "  EOF: $(tail -1 t2a.log | tr -d '\r')"; ls -d o-t2a 2>/dev/null
printf '\003' | script -qfec './run.sh --probes-only --out o-t2b' /dev/null > t2b.log; echo "  Ctrl-C: $(tail -1 t2b.log | tr -d '\r')"; ls -d o-t2b 2>/dev/null
printf 'n\n' | script -qfec './run.sh --probes-only --out o-t2c' /dev/null > t2c.log; echo "  n: $(tail -1 t2c.log | tr -d '\r')"; ls -d o-t2c 2>/dev/null
tb t2a.log t2b.log t2c.log

echo "### 3 integrity: SHA256SUMS removed; one binary changed; the runner's own script changed"
mv SHA256SUMS SHA256SUMS.bak; ./run.sh --quick --yes --out o-t3a > t3a.log 2>&1; echo "  no SHA256SUMS: exit $? $(head -1 t3a.log)"; mv SHA256SUMS.bak SHA256SUMS
b=$(python3 -c "import json; print(sorted(json.load(open('data/corpus.json'))['quick'])[0])"); cp "bin/$b" "$T/keep.bin"; printf 'X' >> "bin/$b"
./run.sh --quick --yes --out o-t3b > t3b.log 2>&1; echo "  changed binary: exit $? $(head -1 t3b.log | cut -c1-150)"; cp "$T/keep.bin" "bin/$b"
cp kit/quality.py "$T/keep.py"; echo '# x' >> kit/quality.py
./run.sh --quick --yes --out o-t3c > t3c.log 2>&1; echo "  changed script: exit $? $(head -1 t3c.log | cut -c1-150)"; cp "$T/keep.py" kit/quality.py
ls -d o-t3a o-t3b o-t3c 2>/dev/null

echo "### 4 simulated conditions"
for s in paranoid nopmu diskfull bogus; do WUICA_KIT_SIMULATE=$s ./run.sh --probes-only --yes --out "o-t4-$s" > "t4-$s.log" 2>&1; echo "  $s: exit $? $(grep -m1 -E 'perf_event_paranoid|counters|MB free|Wrote' "t4-$s.log" | cut -c1-120)"; done
echo "  output directories made by the refused runs (none expected): $(ls -d o-t4-paranoid o-t4-nopmu o-t4-diskfull 2>/dev/null | tr '\n' ' ')"

echo "### 5 the caller's environment does not reach the measurement"
printf '#!/bin/sh\necho "$@" >> %s/PWNED\nexec "$@"\n' "$T" > "$T/evil.sh"; chmod +x "$T/evil.sh"
env RL_LAUNCH="$T/evil.sh" RL_PAIRS=0.5:1,0.75:1 RL_KERNELS=x RL_ROOT=/nonexistent RL_MEAS=x PROBE_EV=0x1234 LD_PRELOAD="$T/none.so" \
  PYTHONPATH="$T" ./run.sh --quick --yes --method benchmark --out o-t5 > t5.log 2>&1; echo "  benchmark method: exit $?; PWNED lines: $(cat "$T/PWNED" 2>/dev/null | wc -l)"
env RL_LAUNCH="$T/evil.sh" RL_PAIRS=0.5:1,0.75:1 ./run.sh --quick --yes --out o-t5b > t5b.log 2>&1; echo "  fixed-layout: exit $?; PWNED lines: $(cat "$T/PWNED" 2>/dev/null | wc -l)"
python3 -c "
import json; r = json.load(open('o-t5b/results.json')); l = [x for x in r['loops'] if x['pass1']][0]
print('  run.pairs', r['run']['pairs'], '; size pairs in the lines', sorted(k for k in l['pass1'][0] if isinstance(l['pass1'][0][k], dict)))"
python3 kit/validate.py o-t5b/results.json.gz | sed 's/^/  /'

echo "### 6 Ctrl-C through a terminal during the loops, then --resume"
(sleep 30; printf '\003'; sleep 5) | script -qfec './run.sh --quick --yes --out o-t6' t6.log > /dev/null; echo "  $(tr -d '\r' < t6.log | grep -v '^\s*$' | tail -1)"
survivors; leftovers o-t6; tb t6.log
./run.sh --quick --yes --resume --out o-t6 > t6r.log 2>&1; echo "  resume: exit $?"; python3 kit/validate.py o-t6/results.json | sed 's/^/  /'

echo "### 7 SIGTERM to the runner only, during the loops"
setsid ./run.sh --quick --yes --out o-t7 > t7.log 2>&1 & pid=$!; sleep 25; kill -TERM $pid; sleep 2; wait $pid; echo "  exit $?: $(tail -1 t7.log)"
survivors; leftovers o-t7; tb t7.log

echo "### 8 SIGTERM to the runner only, during address verification"
setsid ./run.sh --quick --yes --out o-t8 > t8.log 2>&1 & pid=$!; waitfor 'Address verification' 400 t8.log; sleep 3; kill -TERM $pid; sleep 2; wait $pid
echo "  exit $?: $(tail -1 t8.log)"; survivors; leftovers o-t8; tb t8.log

echo "### 9 SIGHUP to the group (the terminal closed) during verification, then --resume"
setsid ./run.sh --quick --yes --out o-t9 > t9.log 2>&1 & pid=$!; waitfor 'Address verification' 400 t9.log; sleep 3; kill -HUP -- -$pid; sleep 2; wait $pid
echo "  $(tail -1 t9.log)"; survivors; leftovers o-t9; tb t9.log
./run.sh --quick --yes --resume --out o-t9 > t9r.log 2>&1; echo "  resume: exit $?"; python3 kit/validate.py o-t9/results.json | sed 's/^/  /'

echo "### 9b Ctrl-C through a terminal during address verification"
(for i in $(seq 1 400); do sleep 1; grep -q 'Address verification' t9b.log 2>/dev/null && break; done; sleep 2; printf '\003'; sleep 5) | script -qfec './run.sh --quick --yes --out o-t9b' t9b.log > /dev/null
echo "  $(tr -d '\r' < t9b.log | grep -v '^\s*$' | tail -1)"; survivors; leftovers o-t9b; tb t9b.log
echo "### 10 Ctrl-C through a terminal at the preflight's 1 s sample"
(sleep 0.7; printf '\003'; sleep 3) | script -qfec './run.sh --quick --yes --out o-t10' t10.txt > /dev/null; echo "  $(tail -c 300 t10.txt | tr -d '\r' | tail -1)"; ls -d o-t10 2>/dev/null; tb t10.txt

echo "### 11 a file-size limit (ulimit -f 1 MB)"
( ulimit -f 1024; ./run.sh --quick --yes --out o-t11 > t11.log 2>&1; echo "  exit $?: $(tail -1 t11.log)" ); leftovers o-t11; tb t11.log

if command -v bwrap > /dev/null; then
  echo "### 12 the disk fills up during the run (230 MB tmpfs, filled after 25 s)"
  mkdir -p "$T/mnt"
  bwrap --dev-bind / / --size 230000000 --tmpfs "$T/mnt" bash -c "cd '$P'; ./run.sh --quick --yes --out '$T/mnt/out' > '$T/t12.log' 2>&1 & p=\$!; sleep 25; fallocate -l 300M '$T/mnt/filler' 2>/dev/null || dd if=/dev/zero of='$T/mnt/filler' bs=1M 2>/dev/null; wait \$p; echo \"  exit \$?\"; find '$T/mnt/out' \( -name '*.tmp' -o -name 'list.*' \) | sed 's/^/  LEFTOVER /'"
  echo "  $(tail -1 "$T/t12.log")"; tb "$T/t12.log"
fi
echo "### 13 the package under a path with a space and a non-ASCII character"
mkdir -p "$T/with space ü" && cp -R "$P" "$T/with space ü/" && (cd "$T/with space ü/$(basename "$P")" && ./run.sh --quick --yes > "$T/t13.log" 2>&1; echo "  exit $?"; \
  python3 -c "import json; r=json.load(open('wuica-results/results.json')); print('  unverified', sum(x['status']=='unverified' for x in r['loops']), 'verdict', r['quality']['verdict'])")
echo "### 14 symbolic links and links planted in an output directory (the second review's D1)"
V=$T/victims; mkdir -p "$V"; for f in a b c d e g h; do echo ORIGINAL > "$V/$f"; done
mkdir -p "$T/S1"; touch "$T/S1/.wuica-calibrate-output"; ln -s "$V/a" "$T/S1/results.json.tmp"; ln -s "$V/b" "$T/S1/report.md.tmp"
./run.sh --probes-only --yes --out "$T/S1" > t14a.log 2>&1; echo "  planted marker and temporaries: exit $?: $(tail -1 t14a.log | cut -c1-140)"
mkdir -p "$T/elsewhere"; ./run.sh --probes-only --yes --out "$T/S2" > /dev/null 2>&1   # a real run, then plant links in it
rm -rf "$T/S2/work"; ln -s "$T/elsewhere" "$T/S2/work"
./run.sh --probes-only --fresh --yes --out "$T/S2" > t14b.log 2>&1; echo "  linked work/: exit $?: $(tail -1 t14b.log | cut -c1-140)"
./run.sh --probes-only --yes --out "$T/S3" > /dev/null 2>&1; for f in results.json results.json.gz report.md; do rm -f "$T/S3/$f"; done
ln -s "$V/c" "$T/S3/results.json"; ln -s "$V/d" "$T/S3/results.json.gz"; ln "$V/e" "$T/S3/report.md"
./run.sh --probes-only --fresh --yes --out "$T/S3" > t14c.log 2>&1; echo "  linked results, a hard link to report.md, then --fresh: exit $?"
./run.sh --probes-only --yes --out "$T/S4" > /dev/null 2>&1; rm "$T/S4/work/log.jsonl"; ln "$V/g" "$T/S4/work/log.jsonl"
./run.sh --probes-only --resume --yes --out "$T/S4" > t14d.log 2>&1; echo "  a hard link as work/log.jsonl, --resume: exit $?: $(grep -m1 -o 'is not a regular.*' t14d.log | cut -c1-100)"
mkdir -p "$T/S5"; chmod 777 "$T/S5"; ./run.sh --probes-only --yes --out "$T/S5" > t14e.log 2>&1; echo "  a world-writable output directory: exit $?: $(tail -1 t14e.log | cut -c1-120)"
for f in a b c d e g h; do printf '  victim %s: %s\n' $f "$(head -c 20 "$V/$f")"; done
echo "  written into the linked directory: $(ls "$T/elsewhere" | tr '\n' ' ')(none expected)"
echo "### 15 SIGKILL to the runner during address verification (workers and their processes must die with it)"
setsid ./run.sh --quick --yes --out o-t15 > t15.log 2>&1 & pid=$!; waitfor 'Address verification' 400 t15.log; sleep 3; kill -KILL $pid; sleep 2
survivors; echo "  list files left: $(ls o-t15/work/verify | grep -c '^list') holding paths: $(cat o-t15/work/verify/list.* 2>/dev/null | grep -c /)"
echo "### end"; survivors
