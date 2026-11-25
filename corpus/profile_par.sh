#!/bin/bash
# SPDX-License-Identifier: MIT
# profile_par.sh [PATTERN]: profile.sh for every binary in bin/ (matching the extended regex), spread over the CPUs in RL_CPUS
# (default "4 6 8 10"; one process per CPU), twice (the second pass redoes profiles with fewer than 3000 samples).
R=${RL_ROOT:?set RL_ROOT to the corpus build root}; cd $R
for pass in 1 2; do
  i=0; cpus=(${RL_CPUS:-4 6 8 10}); m=${#cpus[@]}
  for c in ${cpus[@]}; do
    tools/profile.sh $c $(ls bin | grep -E -e "${1:-.}" | awk -v n=$i -v m=$m 'NR % m == n') &
    i=$((i+1))
  done
  wait
done
