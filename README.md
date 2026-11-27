<!-- SPDX-License-Identifier: MIT -->
# wuica-calibrate

wuica-calibrate measures how your x86-64 CPU runs about 1,800 real hot loops from 173 open-source libraries (hashes, codecs,
string functions, math kernels and more), plus a set of small probe loops that reveal sizes and behaviors of its pipeline. It
prints a report about your CPU and writes one result file that you can send back to help [wuica](https://github.com/jtl06/wuica),
a simulator that predicts the speed of x86-64 loops, model your CPU.

**Pre-release (0.1.0).** The method, the report and the result format may change before 1.0.

## Run it

Download `wuica-calibrate-0.1.0.tar.xz` (about 60 MB) from this repository's releases, check it against the sha256 on the release
page, then:

```sh
sha256sum wuica-calibrate-0.1.0.tar.xz      # must print the value the release page shows
tar -xJf wuica-calibrate-0.1.0.tar.xz && cd wuica-calibrate-0.1.0 && ./run.sh
```

It shows what it found about the machine and what it will run, says how long the run will take (6-9 minutes; `--quick`: about
2), and asks before it starts. You need Linux on x86-64 on bare metal (or a virtual machine with a vPMU), Python 3.8 or newer, and
`kernel.perf_event_paranoid` at 2 or lower: the runner never uses root, so if your system sets a higher value you lower it
yourself once (`docs/EXPERIMENTS.md` gives the commands, and how to restore it). No compiler, no network. Everything ends up in
`wuica-results/`: `report.md` (also printed), `results.json` and `results.json.gz`, the file to attach to an issue here if you
want to contribute (`docs/SUBMITTING.md`).

The package runs prebuilt static binaries compiled from the libraries; it checks each against its `SHA256SUMS` before running
anything. There are no signatures in 0.1.0; `docs/BUILDING.md` says how to check the download and how to rebuild one binary and
compare it with the shipped one.

- [docs/EXPERIMENTS.md](docs/EXPERIMENTS.md): requirements, options, what is measured, the report, maintainers' tools
- [docs/METHOD.md](docs/METHOD.md): how a loop is measured, the quality checks and what they cannot detect, known limits
- [docs/RESULT-FORMAT.md](docs/RESULT-FORMAT.md): every field of the result file, what it does not contain, what the validator
  checks and what it cannot
- [docs/SUBMITTING.md](docs/SUBMITTING.md): how to send your results
- [docs/BUILDING.md](docs/BUILDING.md): checking the download, rebuilding a binary, building the package, relinking (LGPL)

## Wanted CPUs

The reference data covers three CPUs (AMD Zen 3+, Intel Alder Lake, Intel Ice Lake-SP). A run on any other CPU is new, and
these would help most:

- AMD Zen 4 and Zen 5, on any kind of machine
- AMD Zen 3 on a desktop or server chip: wuica's Zen 3 model has only been checked on a Zen 3+ laptop chip
- Intel Raptor Lake and later P-cores, Sapphire Rapids and later Xeons

For a run of under ten minutes, without root, you get a report on your own CPU: which of wuica's 15 models predicts it best,
the loops where the predictions miss, and what the probes read from its pipeline (reorder buffer, register files, load and
store buffers, store forwarding and more). The result file is yours to read before you decide to send it:
[docs/RESULT-FORMAT.md](docs/RESULT-FORMAT.md) lists every field and what the file does not contain.

## This repository

| Path | What |
|---|---|
| `kit/` | the runner (`run.sh`, `runner.py`), the method (`accept.py`, `launch.py`), sampling (`pmu.py`), counter events (`events.py`), quality, report, validator and schema, the probes' generator and harness, the package builder (`package.sh`, `maint/pack.py`), maintenance tools and lab test scripts (`maint/`), tests (`tests/`) |
| `corpus/` | the measuring harness, one driver per library, the build lines and configurations, the provenance of every library, the source manifest (`sources.json`) and `fetch.sh`, `build.sh`, `measure.sh` (the benchmark's measuring script), the profiling and verification scripts, `licenses.py` |
| `data/` | the corpus manifest, the reference measurements of the three development machines, the predictions, and the licenses manifest of the released package |
| `docs/` | the documents above |
| `results/` | accepted result files (empty for now) |

The built binaries are not in the repository: the release archive holds them, and `docs/BUILDING.md` says how to rebuild it.

## Licenses

MIT (`LICENSE`) for everything this project wrote. The libraries keep their own licenses, and the binaries link the GNU C library
statically; `THIRD-PARTY-NOTICES.md` says what the packages contain and where the license texts and the relinking materials are.
`data/predictions.json` is data produced by wuica (`LICENSE`, "Scope").
