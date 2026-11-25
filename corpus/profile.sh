#!/bin/bash
# SPDX-License-Identifier: MIT
# profile.sh CPU BIN...: for every kernel of each binary, the sampled instruction addresses (perf record -e instructions:u) while
# it runs at n2 for 0.5 s (one sample per 50003 instructions, below the sample-rate limit): results/profile/BIN.KERNEL.txt with lines "address count".
R=${RL_ROOT:?set RL_ROOT to the corpus build root}; cd $R; mkdir -p results/profile
cpu=$1; shift
avx512=0; grep -q avx512f /proc/cpuinfo && avx512=1
for b in "$@"; do
  [ $avx512 = 0 ] && [[ $b == *-v4 ]] && continue
  for k in $(bin/$b $cpu list | awk '{print $1}'); do
    f=results/profile/$b.$k.txt; [ -s $f ] && [ $(awk 'length($1) < 13 {s += $2} END {print s+0}' $f) -ge 3000 ] && continue
    perf record -q -e instructions:u -c 50003 -o /tmp/rl.$$.data -- bin/$b $cpu spin $k 0.5 >/dev/null 2>&1
    perf script -i /tmp/rl.$$.data -F ip 2>/dev/null | sort | uniq -c | awk '{print $2, $1}' > $f.tmp && mv $f.tmp $f  # whole files only
    [ $(awk 'length($1) < 13 {s += $2} END {print s+0}' $f) -ge 3000 ] || echo "THIN $b $k"
  done
done
rm -f /tmp/rl.$$.data
