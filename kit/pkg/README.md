<!-- SPDX-License-Identifier: MIT -->
# wuica-calibrate 0.1.0

This package measures how your CPU runs about 1,800 hot loops from open-source libraries (the real-loop corpus: hashes, codecs,
string functions, math kernels and more), plus a set of small probe loops that reveal sizes and behaviors of its pipeline. It
writes a report for you and one result file you can send back to the wuica project, whose models predict the speed of x86-64
loops. This is a pre-release: the method and the result format may change before 1.0.

Project, issues and releases: **https://github.com/jtl06/wuica-calibrate**

## Run it

```sh
./run.sh
```

It shows what it found about the machine and what it will run, says how long the run will take (about 6-9 minutes; `--quick`:
about 2), and asks before it starts; it writes nothing before you answer. Everything ends up in `wuica-results/`: `report.md`
(also printed at the end), `results.json` and the same compressed, `results.json.gz`, the file to send back.

## What it runs

812 prebuilt static binaries (`bin/`), each compiled from one open-source library with the measuring harness, and the probe
binary (`kit/probes/probe`), all as you, never as root. Before it runs anything, the runner checks every file it runs or reads
against `SHA256SUMS` and refuses to run if that list is missing or a file does not match. That list comes with the download, so
check the download itself against the sha256 on the release page (`docs/BUILDING.md`); there are no signatures in 0.1.0. The
sources, the commits they were built from and the build lines are in the repository's `corpus/`; `docs/BUILDING.md` says how to
rebuild one binary and compare it with yours.

## Requirements

- Linux on an x86-64 CPU, on bare metal (a desktop or laptop is fine). A virtual machine works only if it exposes the CPU's
  performance counters.
- Python 3.8 or newer (only its standard library). No compiler, no network.
- The CPU's counters must be usable by an ordinary user: `kernel.perf_event_paranoid` at 2 or lower. The runner never uses root.
  If the value is higher (Debian's and Ubuntu's kernels allow 3 and 4), lower it yourself once, until the next reboot, and restore it afterwards:
  `sudo sysctl kernel.perf_event_paranoid=2`, then `sudo sysctl kernel.perf_event_paranoid=4` (your previous value).
  `./run.sh --self-test` checks the counter accesses without measuring.
- About 1 GB of disk for the unpacked package and 200 MB for the results.
- Close other busy programs. The run checks its own quality and tells you if the machine was too noisy.

## Options

| Option | What it does |
|---|---|
| `--quick` | a stratified subset of the loops and coarser probes (about 2 minutes) |
| `--loops-only`, `--probes-only` | only one part |
| `--resume` | continue an interrupted run (Ctrl-C keeps everything measured so far) |
| `--fresh` | discard an earlier run in the output directory (only a directory the runner made) |
| `--cpu N` | measure on CPU N (default: an idle performance core, not core 0) |
| `--isa v1\|v2\|v3\|v4` | use at most this x86-64 level |
| `--out DIR` | output directory (default `wuica-results`): new, empty, or one the runner made |
| `--method benchmark` | measure as the original benchmark did (one process per binary, address randomization on) |
| `--self-test` | check the counter accesses a run needs; measures and writes nothing |
| `--yes` | do not ask before starting |
| `--version` | print the version |

## Sending the result

Open an issue at https://github.com/jtl06/wuica-calibrate/issues and attach `wuica-results/results.json.gz` (1.1-1.3 MB for a
full run); `docs/SUBMITTING.md` says what to write. The file holds facts about the CPU needed to interpret the results (vendor,
family, model, stepping, model name, microcode, kernel version numbers, instruction-set extensions, caches, core types, SMT state,
governor), the package version, every loop's raw measurements, the probes' raw values, the quality checks and the runner's log.
It contains no host name, user name, network address, serial number, file path or environment variable. `docs/RESULT-FORMAT.md`
documents every field.

## Documents

`docs/EXPERIMENTS.md` (requirements, options, what is measured, the report), `docs/METHOD.md` (how a loop is measured, the quality
checks and what they cannot detect, known limits), `docs/RESULT-FORMAT.md`, `docs/SUBMITTING.md`, `docs/BUILDING.md` (checking the
download, rebuilding a binary, relinking), `CHANGELOG.md`, `THIRD-PARTY-NOTICES.md`.

## Licenses

See `LICENSE.md`: the runner, harness and probes are MIT (`kit/LICENSE`); each library keeps its own license (`licenses/`); the
binaries statically link the GNU C Library (LGPL-2.1-or-later), whose relinking materials are a separate archive
(`docs/BUILDING.md`).
