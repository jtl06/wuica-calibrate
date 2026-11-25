<!-- SPDX-License-Identifier: MIT -->
# Run wuica-calibrate on your CPU

wuica predicts how many cycles an x86-64 loop takes per iteration, with one model per CPU. To learn how good those models are,
and to build models for CPUs nobody on the project has, we measure real hot loops on real machines. wuica-calibrate lets you do
that on your own Linux PC with one command: it measures the real-loop corpus (about 1,800 loops from 173 open-source libraries)
and a set of pipeline probes, prints a report about your CPU, and leaves one result file that you can send back if you want to.

This is a pre-release (0.x): the method, the report and the result format may still change before 1.0.

## What you need

- **Linux on an x86-64 CPU** (Intel or AMD), on bare metal: a desktop, laptop or server. A virtual machine works only if its
  hypervisor exposes the CPU's performance counters (a "vPMU"); the runner detects it when it does not, and stops.
- **Python 3.8 or newer**, standard library only. No compiler, no `pip`, no network connection.
- **Counters usable by an ordinary user**: `kernel.perf_event_paranoid` at 2 or lower (check with
  `cat /proc/sys/kernel/perf_event_paranoid`). The runner never uses root. Many distributions set 2; some set 3 or 4
  (Debian's and Ubuntu's kernels allow these stricter levels), which blocks the measurement: then the runner says so and stops,
  and you lower it yourself once (it lasts until the next reboot):

  ```sh
  cat /proc/sys/kernel/perf_event_paranoid      # note the value, e.g. 4
  sudo sysctl kernel.perf_event_paranoid=2      # allow user-mode counting of your own processes
  ./run.sh
  sudo sysctl kernel.perf_event_paranoid=4      # restore the value you noted (or reboot)
  ```

  Level 2 permits user-mode counting and sampling of one's own processes, which is all the package does: every counter it opens
  is a user-mode count of one of its own processes, with no CPU-wide or kernel events. `./run.sh --self-test` checks exactly
  these accesses on your machine without measuring anything. (The development machines run at -1, so a full run at level 2 has
  not been made yet.)
- **Disk**: 60 MB for the download, 1.0 GB for the unpacked package, 200 MB free where the results go.
- **A quiet machine**: close browsers, builds, games and video. The run measures its own quality and tells you when the machine
  was too busy.

## The one command

```sh
sha256sum wuica-calibrate-0.1.0.tar.xz    # compare with the sha256 on the release page
tar -xJf wuica-calibrate-0.1.0.tar.xz && cd wuica-calibrate-0.1.0 && ./run.sh
```

`tar -xJf` needs `xz`, which every common distribution installs by default. `BUILDING.md` says what the checksum does and does
not prove, and how to rebuild a binary and compare it with the shipped one.

The runner first prints one screen about the machine (CPU, microcode, kernel, instruction-set level, hybrid cores and the core it
picked, SMT, governor, counters, load), what it will run (prebuilt programs of the package, checked against its `SHA256SUMS`) and
how long it will take, and asks before it starts. It writes nothing before you answer, and nothing if you answer no. Add `--yes`
to skip the question; `--version` prints the version.

| Mode | What | Time on the three development machines |
|---|---|---|
| `./run.sh` | every loop the CPU can run, all probes | 6.0 min (AMD Zen 3+), 6.3 min (Intel Alder Lake), 8.3 min (Intel Ice Lake-SP) |
| `./run.sh --quick` | a stratified sixth of the loops (by domain and instruction-set level), coarser probes | about 1.5 min (Zen 3+, Alder Lake), 2 min (Ice Lake-SP) |
| `./run.sh --probes-only` | only the probes | 35-51 s |
| `./run.sh --loops-only` | only the loops | slightly less than a full run |

The run time scales with the clock of the measuring core; the runner estimates it from a clock reading before it asks.

Other options: `--resume` continues an interrupted run (Ctrl-C keeps everything measured so far; a rerun skips what is done),
`--fresh` discards an earlier run in the output directory, `--cpu N` measures on CPU N, `--isa v1|v2|v3|v4` uses at most that
x86-64 level, `--out DIR` writes elsewhere (default `./wuica-results`), `--method benchmark` measures as the original benchmark
did (see `METHOD.md`), `--self-test` checks the counter accesses only.

**The output directory** must be new, empty, or one the runner made before (it marks it with a file `.wuica-calibrate-output`).
The runner refuses `/`, a home directory, the package directory, and any non-empty directory it did not make. `--fresh` removes
only what the runner wrote into its own directory (`work/`, `results.json`, `results.json.gz`, `report.md`), and only after you
confirm the run.

**Interruptions**: Ctrl-C, closing the terminal or `kill` stop the run cleanly (the measuring processes are stopped with it);
`--resume` continues it. A full disk or a file-size limit stops it with a message; free some space and resume.

## What is measured

- **Loops**: each loop is measured in place, inside its own library's code in a static binary, at four fixed memory layouts,
  judged by the benchmark's acceptance rules, and its address checked by sampling. `METHOD.md` describes the method and its
  known limits.
- **Probes**: generated loops that reveal sizes and behaviors of the pipeline (reorder buffer, register files, load and store
  buffers, scheduler, store-to-load forwarding and its failure, move elimination, small loops across two cache lines,
  compare-and-branch fusion, the fast-add bypass, the all-ones idiom).
- **Quality**: contention on the measuring CPU and on its SMT sibling, load on the other CPUs, the clock, control loops at the
  start and the end, and noise; the verdict is "usable", "usable with warnings" or "not usable", with the reasons.
  `METHOD.md` lists the thresholds and what the checks cannot detect.

A binary is run only if the CPU has every instruction-set extension its own code uses (except extensions proven unused), and only
after its sha256 matches the package's list (a full run checks every binary of the package, `--quick` the ones it runs). Every program the runner starts gets a fixed environment: nothing of yours (your
environment variables, your shell's settings) reaches the measured binaries.

## The report

`wuica-results/report.md`, also printed at the end:

- the machine and the quality verdict, with what the checks cannot detect;
- which of wuica's 15 models predicts this CPU best, ranked on the loops that every model able to score at least 90 % of them can
  score (models of CPUs that cannot run more of this CPU's code are listed apart; `METHOD.md`), with each model's own subset beside
  it, from predictions shipped in the package (made with wuica's native tool, model round 11; `data/predictions.json`
  records how); the runner does not need wuica;
- where the best model misses, on the same loops: by loop size, by feature tag, too fast against too slow, and the 20 worst loops;
- the loops whose speed depends on the memory layout, and those with no single steady-state value;
- the probe results in plain words with the key points of each curve; a reading is a lower bound or "not readable" where the curve
  does not allow more, and readings from counter event codes not tested on your CPU model are marked;
- on a CPU model of the three development machines, a comparison with the benchmark's own measurements.

The corpus splits its libraries into a development and a held-out set (`METHOD.md`, "The development and held-out split"). The
report shows single loops only from the development set and aggregates for the held-out set; the per-loop data of both is in the
package and in the result file.

## The result file and sending it

`wuica-results/results.json` (and the same compressed, `results.json.gz`) holds what is needed to interpret the results and nothing
meant to identify you or your machine: `RESULT-FORMAT.md` lists every field and what is left out. Nothing is uploaded by the
runner; `SUBMITTING.md` says how to send it: attach `results.json.gz` to an issue at https://github.com/jtl06/wuica-calibrate/issues.

If the runner's own check of the result file fails, it says so, exits with status 3 and keeps the file only as
`work/results-INVALID.json`: do not send that one.

## For maintainers

**Check a result file** (from the repository, or from an unpacked package):

```sh
python3 kit/validate.py results.json.gz --package wuica-calibrate-0.1.0
```

`RESULT-FORMAT.md` says what it checks and what it cannot.

**Rebuild the report** (no measuring; any machine with Python; the file is validated first):

```sh
python3 wuica-calibrate-0.1.0/kit/report.py results.json.gz --out report.md      # --text for the terminal form
```

**Tests**: `python3 -m unittest discover -s kit/tests` (the validator against a fixture and hostile copies of it, the report's
escaping, the method's second implementation, the output-directory rules, the launcher's exact arguments and environment, the
sampler's buffer sizing and failure paths). They need no counters. The tests that need a lab machine are scripts in
`kit/maint/` (`labtest-*.sh`; each says what it runs).

**Testing the runner's messages**: the runner reads one environment variable itself, `WUICA_KIT_SIMULATE`: `paranoid`, `nopmu` or
`diskfull` make it act as if the counters were forbidden, absent, or the disk full (any other value is ignored); it changes nothing
that is executed or measured.

**Build the package from source, verify one binary, relink**: `BUILDING.md`.

`data/` holds the inputs that come from the wuica project: `corpus.json` (the corpus manifest: per loop its library, kernel,
build configuration, address, bytes, split and tags, and per binary the CPU features it needs) and `reference.json` (the
benchmark's own measurements on its three machines), both made by `kit/maint/corpus.py` from the benchmark's work folder, and
`predictions.json`, made with wuica. `data/licenses/` is the manifest `corpus/licenses.py` wrote for the released package.
