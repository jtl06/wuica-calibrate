#!/bin/sh
# SPDX-License-Identifier: MIT
# run.sh [OPTIONS]: wuica-calibrate. Measures the corpus's hot loops and the pipeline probes on this machine and writes
# wuica-results/results.json and results.json.gz (the file to send back) and wuica-results/report.md. `./run.sh --help` lists
# the options. Needs Linux on x86-64 and Python 3.8 or newer (standard library only). Never uses root; nothing is uploaded.
# The one environment variable it reads is PYTHON (the interpreter, default python3).
here=$(cd "$(dirname "$0")" && pwd)
kit=$here/kit
[ -f "$kit/runner.py" ] || kit=$here  # run from the repository: kit/run.sh
py=${PYTHON:-python3}
case "${1:-}" in
  --help|-h|--version)  # these work anywhere Python does
    if command -v "$py" >/dev/null 2>&1; then exec "$py" -I -B "$kit/runner.py" "$1"; fi
    echo "wuica-calibrate: run it on Linux x86-64 with Python 3.8 or newer; see README.md"; exit 0;;
esac
case $(uname -s 2>/dev/null) in Linux) ;; *) echo "This experiment needs Linux (this is $(uname -s))."; exit 2;; esac
case $(uname -m 2>/dev/null) in x86_64) ;; *) echo "This experiment needs an x86-64 CPU (this is $(uname -m))."; exit 2;; esac
if ! command -v "$py" >/dev/null 2>&1; then
  echo "Python 3 is needed (the command $py was not found). Install it with your distribution's package manager, e.g."
  echo "  sudo apt install python3     or     sudo dnf install python3"
  exit 2
fi
if ! "$py" -c 'import sys; sys.exit(0 if sys.version_info >= (3, 8) else 1)' 2>/dev/null; then
  echo "Python 3.8 or newer is needed; $py is $("$py" -c 'import platform; print(platform.python_version())' 2>/dev/null || echo 'unknown')."
  echo "Point PYTHON at a newer one, e.g.  PYTHON=python3.11 $0 $*"
  exit 2
fi
exec "$py" -I -B "$kit/runner.py" "$@"
