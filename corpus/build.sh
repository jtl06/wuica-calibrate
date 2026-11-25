#!/bin/bash
# SPDX-License-Identifier: MIT
# build.sh [LIB...]: one static binary per (library, configuration) in bin/LIB.CONFIG (objects and build.log in build/LIB.CONFIG/).
# RL_ROOT: the set's root (required: src/, tools/, bin/ and build/ live there); RL_CONFIGS: the configurations file (default tools/configs.txt);
# RL_ONLY: build only these configurations (space-separated names). Libraries: tools/libs.txt and tools/libs.d/*.txt.
set -u
R=${RL_ROOT:?set RL_ROOT to the corpus build root}
cd $R
mkdir -p bin build
want=" $* "
[ ! -d src/simdutf ] || [ -f src/simdutf/singleheader/simdutf.cpp ] || (cd src/simdutf/singleheader && python3 amalgamate.py >/dev/null 2>&1; ls simdutf.cpp >/dev/null 2>&1 || cp -f ../build/singleheader/simdutf.* . 2>/dev/null)
build_one() {
  local lib=$1 dir=$2 srcs=$3 incs=$4 extra=$5 cfg=$6 cc=$7 flags=$8
  local cxx=${cc/gcc/g++}; cxx=${cxx/clang/clang++}
  local o=build/$lib.$cfg; rm -rf $o; rm -f bin/$lib.$cfg; mkdir -p $o
  local I="-I$R/tools/harness" i s f
  for i in $incs; do case $i in @*) I="$I -I$R/tools/cfg/${i#@}";; *) I="$I -I$R/src/$dir/$i";; esac; done
  local ok=1 objs="" n=0
  for s in $srcs; do
    f=${s%%:*}; local pf=""; [[ $s == *:* ]] && pf=$(echo ${s#*:} | tr ',' ' ')
    for g in $(cd src/$dir && ls $f); do
      n=$((n+1)); local ob=$o/$n.$(basename ${g%.*}).o c=$cc st=-std=gnu11
      case $g in *.cc|*.cpp) c=$cxx; st=-std=gnu++17;; *.S) st="";; esac
      $c $st $flags $extra $pf $I -c $R/src/$dir/$g -o $ob 2>>$o/build.log || { ok=0; echo "FAIL $lib $cfg $g"; }
      objs="$objs $ob"
    done
  done
  local dsrc=tools/drivers/$lib.c dc=$cc ds=-std=gnu11
  [ -f tools/drivers/$lib.cc ] && dsrc=tools/drivers/$lib.cc dc=$cxx ds=-std=gnu++17
  $dc $ds $flags $extra $I -c $dsrc -o $o/driver.o 2>>$o/build.log || { ok=0; echo "FAIL $lib $cfg driver"; }
  gcc-15 -O2 -I$R/tools/harness -c tools/harness/main.c -o $o/main.o
  local nopie=-no-pie; [[ $cxx == clang* ]] && nopie=""  # clang ignores -no-pie with -static (and says so)
  [ $ok = 1 ] && $cxx -static $nopie -o bin/$lib.$cfg $o/main.o $o/driver.o $objs -lm 2>>$o/build.log && echo "built $lib.$cfg" || echo "FAIL $lib $cfg link"
}
cat tools/libs.txt tools/libs.d/*.txt 2>/dev/null | grep -v '^#' | grep '|' | while IFS='|' read -r lib dir srcs incs extra lang; do
  lib=$(echo $lib); dir=$(echo $dir)
  [ -n "$*" ] && [[ "$want" != *" $lib "* ]] && continue
  while read -r cfg cc flags; do
    [ -z "$cfg" ] && continue
    [ -n "${RL_ONLY:-}" ] && [[ " $RL_ONLY " != *" $cfg "* ]] && continue
    build_one "$lib" "$dir" "$srcs" "$incs" "$extra" "$cfg" "$cc" "$flags" &
  done < <(grep -v '^#' ${RL_CONFIGS:-tools/configs.txt})
  wait
done
