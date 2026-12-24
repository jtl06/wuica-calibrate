<!-- SPDX-License-Identifier: MIT -->
# Changelog

## 0.2.0

- **The predictions are those of wuica 0.3.0** (model round 17 instead of 11). Its models of Zen 3, Alder Lake P-cores and Ice Lake
  server are much closer to the hardware, and its simulation window is 1,000 cycles instead of 500, so most numbers in the
  report's model ranking and misses change.
- **A 16th model, `ADL-E`** (the E-cores of Alder Lake), is in the ranking. It is of use on
  chips that have only such cores (N100, N305): on a hybrid CPU the runner still measures the P-cores.
- The loops, their binaries, the probes, the method and the result format are those of 0.1.0. Results of 0.1.0 stay valid, and
  `kit/report.py` of this version makes the new report from them.
- The documents say that a full run at `kernel.perf_event_paranoid` 2 has passed, and which model rounds the held-out loops tested.

## 0.1.0 (first release)

- The runner: preflight (CPU, microcode, kernel, instruction-set level, hybrid cores, SMT, governor, counters, load, disk), one
  screen that also says which prebuilt programs will run and how to check them, and a confirmation before anything is written;
  modes `--quick`, `--probes-only`, `--loops-only`, `--resume`, `--fresh`, `--cpu`, `--isa`, `--out`, `--method`, `--self-test`,
  `--version`.
- Safety of the run: every file the runner runs or reads is checked against `SHA256SUMS` first (no run without it); every
  program it starts gets a fixed environment and its arguments as a list (any path works, nothing of the caller's environment
  reaches the measurement); the output directory must be new, empty or the runner's own, and `--fresh` empties only that, after
  the confirmation; Ctrl-C, end of input, SIGTERM, SIGHUP, a full disk or a file-size limit end the run with a message, its
  processes stopped and its temporary files removed; the runner checks its own result file and refuses to offer an invalid one.
- The real-loop corpus: 1,814 loops from 173 libraries in 812 static binaries (11 build configurations of gcc 15 and clang 22,
  x86-64 to x86-64-v4), each run only if the CPU has the instruction-set extensions its code uses.
- Method `fixed-layout`: each binary at four fixed stack layouts with address randomization off; the benchmark's acceptance rules
  per process; an agreeing group of at least two layouts within 1 %, ties without a majority rejected; second pass; address
  verification by sampling; layout-dependent and trip-count dependent loops reported apart from noise. Method `benchmark` as an
  option.
- 628 pipeline probes (reorder buffer, register files, load and store buffers, scheduler, store forwarding and its failure, move
  elimination, two-line small loops, compare-and-branch fusion, fast-add bypass, all-ones idiom), prebuilt.
- Quality check: contention on the measuring CPU (the measuring processes' share of their time) and its SMT sibling, load on the
  other CPUs, the clock (cycles over CPU time), control loops at both ends, noise; verdict with reasons (impossible probe values are reported with the probes and do
  not change it);
  what it cannot detect is documented.
- The report, from the result file and the package's data only, with every string from the file escaped: the machine, the
  verdict, the best of wuica's 15 models on a common set of loops that models covering under 90 % of them do not narrow (predictions of model round 11 shipped in the
  package), its misses on the same loops, layout-dependent loops, probe readings (lower bounds and "not readable" where the
  curve allows no more; readings from untested counter event codes marked), the comparison with the benchmark's own
  measurements on its three machines; held-out loops as aggregates.
- Result format `wuica-calibrate-results 0.1` (compact JSON, 5.5-6 MB for a full run, and a `.gz` copy of 1.1-1.3 MB to
  attach), a JSON schema with limits on every field, and a validator that treats the file as hostile input and re-derives every
  decision.
- Reproducible release archives with their documents, a relinking archive (objects and link commands of every binary), the
  license texts and notices of every library and of the toolchain, and `kit/maint/verify-binary.sh` to rebuild one binary and
  compare it with the shipped one (checked on one binary each of boosthash2, boostsort, cosmolibc, libpng, zlib-ng, OpenSSL and
  libjpeg-turbo: identical).

Known limits of 0.1.0: no signatures; no full run at `kernel.perf_event_paranoid` 2 yet (the development machines run at -1;
`--self-test` checks the accesses); tested only on the three development machines' CPUs (AMD Zen 3+, Intel Alder Lake, Intel
Ice Lake-SP), Ubuntu, and Python 3.14.
