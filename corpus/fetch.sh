#!/bin/sh
# SPDX-License-Identifier: MIT
# fetch.sh ROOT [--mirror DIR] [DIR...]: the library sources of the redistributed real-loop corpus, each checked out at the commit
# its binaries were built from (sources.json, next to this script), under ROOT/src/DIR; then each tree's "prepare" step (files the
# build needs that the repository does not hold: crcany's generated CRC routines, SLEEF's inline headers). Trees without a
# repository are downloaded file by file and checked against the sha256 the provenance records.
#   --mirror DIR  take every tree from local copies DIR/NAME instead of the network (a git checkout at the recorded commit, copied
#                 with its history and cleaned of untracked files; or the files): for rebuilding without network access, and for
#                 checking that a set of local clones is the recorded one
# Needs git, python3 (to read sources.json) and, for the prepare steps, make, cc, cmake and gcc-15. Existing trees are kept
# (a tree is complete when ROOT/src/DIR/.fetched exists), so a rerun finishes an interrupted fetch.
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=${1:?usage: fetch.sh ROOT [--mirror DIR] [DIR...]}; shift
MIRROR=
if [ "${1:-}" = --mirror ]; then MIRROR=$(cd "$2" && pwd); shift 2; fi
mkdir -p "$ROOT/src"; ROOT=$(cd "$ROOT" && pwd)
python3 - "$HERE/sources.json" "$@" > "$ROOT/src/.fetch-plan" <<'EOF'
import json, sys
want = set(sys.argv[2:])
for e in json.load(open(sys.argv[1]))['sources']:
    if want and e['dir'] not in want:
        continue
    if 'files' in e:
        for f in e['files']:
            print('file\t%s\t%s\t%s\t%s' % (e['dir'], f['name'], f['url'], f['sha256']))
    else:
        print('git\t%s\t%s\t%s\t' % (e['dir'], e['url'], e['commit']))
    if e.get('prepare'):
        print('prepare\t%s\t%s\t\t' % (e['dir'], e['prepare']))
EOF
sha() { if command -v sha256sum > /dev/null; then sha256sum "$1" | cut -d' ' -f1; else shasum -a 256 "$1" | cut -d' ' -f1; fi; }
fail=0
while IFS="$(printf '\t')" read -r kind dir a b c; do
  t=$ROOT/src/$dir
  [ -e "$t/.fetched" ] && continue
  case $kind in
  git)
    if [ -n "$MIRROR" ]; then
      # a local checkout: copied whole (its history too, which licenses.py reads), checked against the recorded commit, and
      # cleaned of every file the repository does not track, so that the prepare steps below make them again
      rm -rf "$t"; mkdir -p "$t"; cp -R "$(cd "$MIRROR/$dir" && pwd -P)/." "$t/"
      got=$(git -C "$t" rev-parse HEAD 2>/dev/null || echo none)
      if [ "$got" = "$b" ]; then git -C "$t" checkout -q -f "$b" && git -C "$t" clean -q -fdx || got=unclean; fi
    else
      mkdir -p "$t"; [ -d "$t/.git" ] || git -C "$t" init -q
      if git -C "$t" fetch -q --depth 1 "$a" "$b"; then got=$(git -C "$t" rev-parse FETCH_HEAD); else got=none; fi
      [ "$got" = "$b" ] && git -C "$t" -c advice.detachedHead=false checkout -q FETCH_HEAD
    fi
    if [ "$got" != "$b" ]; then echo "FAIL $dir: got $got, recorded $b" >&2; fail=1; continue; fi
    ;;
  file)
    mkdir -p "$t"
    if [ -n "$MIRROR" ]; then cp "$MIRROR/$dir/$a" "$t/$a" || true; else curl -fsSL -o "$t/$a" "$b" || true; fi
    [ -f "$t/$a" ] || { echo "FAIL $dir/$a: not fetched" >&2; fail=1; continue; }
    if [ "$(sha "$t/$a")" != "$c" ]; then echo "FAIL $dir/$a: sha256 differs from the provenance" >&2; fail=1; continue; fi
    ;;
  prepare)
    (cd "$t" && sh -c "$a") || { echo "FAIL $dir: prepare step" >&2; fail=1; continue; }
    ;;
  esac
  # a tree is complete after its last line (the prepare step, if any)
  if [ "$kind" = prepare ] || ! grep -q "^prepare	$dir	" "$ROOT/src/.fetch-plan"; then
    if [ "$kind" != file ] || [ "$a" = "$(grep "^file	$dir	" "$ROOT/src/.fetch-plan" | tail -1 | cut -f3)" ]; then : > "$t/.fetched"; fi
  fi
done < "$ROOT/src/.fetch-plan"
rm -f "$ROOT/src/.fetch-plan"
[ $fail = 0 ] && echo "fetched into $ROOT/src" || { echo "some trees failed (see above)" >&2; exit 1; }
