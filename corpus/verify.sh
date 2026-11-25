#!/bin/bash
# SPDX-License-Identifier: MIT
# verify.sh CPU LIST: address verification on a measuring machine: for each "BIN KERNEL" line of LIST, the sampled instruction
# addresses while the kernel runs at n2 (as profile.sh does) -> results/profile_verify/BIN.KERNEL.txt (whole files only).
R=${RL_ROOT:?set RL_ROOT to the corpus build root}; cd $R; mkdir -p results/profile_verify
cpu=$1
while read -r b k; do
  f=results/profile_verify/$b.$k.txt; [ -s $f ] && continue
  perf record -q -e instructions:u -c 50003 -o /tmp/rlv.$$.data -- bin/$b $cpu spin $k 0.5 >/dev/null 2>&1
  perf script -i /tmp/rlv.$$.data -F ip 2>/dev/null | sort | uniq -c | awk '{print $2, $1}' > $f.tmp && mv $f.tmp $f
done < $2
rm -f /tmp/rlv.$$.data
