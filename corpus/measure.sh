#!/bin/sh
# SPDX-License-Identifier: MIT
# measure.sh HOST CPU BIN...: results/$RL_MEAS/HOST/BIN.jsonl (RL_MEAS default "meas"; "meas2" for the second pass), one line per
# kernel (main.c, measure_kernel). Skips binaries done; a file appears only when the binary's run completed.
# POSIX sh, the benchmark's measuring script. The experiment runner (kit/runner.py) does not call it: it starts each binary itself
# with the same arguments and RL_PAIRS, but with a fixed environment and its arguments as a list (kit/launch.py for its layouts).
# Optional, for experiments (unset: the benchmark's method, unchanged):
#   RL_LAUNCH   a command prefixed to the binary (split at spaces: no paths with spaces)
#   RL_KERNELS  measure only these kernels (space-separated names), not every kernel of the binary
R=${RL_ROOT:?set RL_ROOT to the corpus build root}; cd "$R" || exit 1
host=$1 cpu=$2; shift 2; M=${RL_MEAS:-meas}; mkdir -p "results/$M/$host"
avx512=0; grep -q avx512f /proc/cpuinfo && avx512=1
for b in "$@"; do
  case $b in *-v4) [ $avx512 = 0 ] && continue;; esac  # AVX-512 builds: the Ice Lake-SP only
  f=results/$M/$host/$b.jsonl; [ -s "$f" ] && continue
  RL_PAIRS=${RL_PAIRS:-1:2,1.5:2,0.5:1,0.75:1} ${RL_LAUNCH:-} "bin/$b" "$cpu" meas ${RL_KERNELS:-} > "$f.tmp" && mv "$f.tmp" "$f"
done
