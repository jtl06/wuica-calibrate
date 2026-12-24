<!-- SPDX-License-Identifier: MIT -->
# The method and its known limits

## How a loop is measured

Each corpus loop is measured in place: inside its own library's code, in a static binary that links the measuring harness
(`corpus/harness/main.c`), one driver that calls the library (`corpus/drivers/`), and the library itself. The harness pins
itself to one CPU and counts user-mode cycles, instructions and branch mispredictions with `perf_event_open`.

1. **Slope.** The library function runs on L1-resident buffers at two sizes (a *size pair*); the difference of cycles, divided by
   the loop's iterations, is the cycles per iteration (a pair must cover at least 8 whole iterations). Each size is the median of 11 trials; each pair is measured 7 times, and
   the best run counts. Four size pairs are measured (A: n1 to 2 n1; B: 1.5 n1 to 2 n1; C: n1/2 to n1; D: 0.75 n1 to n1).
2. **Acceptance of one measurement** (`kit/accept.py`, `check`; the same code the wuica benchmark uses). A pair passes when the
   instructions match whole iterations of the loop (within 0.2 %, and at least 8 of them), the iterations match the loop's pointer stride, the branch
   mispredictions are at most 0.002 per iteration (the harness records the mispredictions of the first of the 7 runs only), and
   the two best runs agree within 2 %. A measurement is accepted when at least two pairs pass and agree with the first passing
   pair within 2 % plus 3 cycles per call; its value is the first passing pair's (A first: it has the most iterations and the
   smallest spread between processes). A measurement *failed by noise* when exactly one pair passes, when the passing pairs
   disagree, or when no pair passes and the first failing pair (in the order A to D; a misprediction failure gives way to a later
   pair's other failure) failed because its two best runs differ by more than 2 %.
3. **Fixed layouts** (method `fixed-layout`, the default; `kit/launch.py`, `accept_layouts`, `agreeing`, `accept_fixed`). Each
   binary runs in four processes, each started with the kernel's address randomization off for that process
   (`personality(ADDR_NO_RANDOMIZE)`, no privilege needed), a fixed environment (`LC_ALL=C`, `RL_PAIRS`, `RL_LAYOUT`), fixed
   arguments and the binary started as `./NAME` from its own directory, so that its stack is at the same address in every run
   and wherever the package is unpacked. The four processes move the stack by 0, 1040, 2080 and 3120 bytes: four positions in a
   64-byte cache line (0, 16, 32, 48) in four quarters of a 4 KiB page. Each process measures only the binary's corpus kernels.
4. **Agreement of the layouts.** Each layout's measurement is judged by step 2. Then, among the values of the layouts that pass:
   - a set of values *agrees within 1 %* when its largest value is at most 1 % above its smallest;
   - the *agreeing group* is the largest such set (a run of consecutive values in sorted order);
   - when several sets are equally large and overlap (share a value), they form one cluster and the group is their union, whose
     spread is then at most about 2 %; when they do not overlap, the values split into equally large groups at different speeds,
     none is a majority, and the loop is **rejected** ("layouts disagree ... no majority"). Such a tie is never decided for the
     faster group;
   - the loop is accepted when the group has at least two members; its value is the group's *lower median* (the middle value; of
     an even count, the lower of the two middle values), always one of the measured values.
5. **Second pass.** A loop failed its first pass by noise when fewer than two layouts pass and at least one of the failing
   layouts' measurements failed by noise (step 2), unless it is trip-count dependent (step 7). Such loops are measured again at
   the four layouts, and the eight measurements are pooled and judged by the same rule (step 4). Pooling eight measurements gives a noisy loop more chances that two of its values agree
   within 1 % by coincidence than four do; such loops carry `pass` 2 in the result file, and the report counts them. On the
   development machines they are 2-7 % of the accepted loops.
6. **Address verification.** Each accepted loop runs again for half a second while its user-mode instructions are sampled every
   50,003 instructions; at least 90 % of the samples must fall inside the loop's addresses (otherwise this CPU took another code
   path, for example a different SIMD dispatch).
7. **Two kinds of loops reported apart from noise**: *layout-dependent* (the passing layouts differ by more than 5 %: the speed
   depends on where the stack lands, or on another state fixed when the process starts; the value is still the agreeing group's)
   and *trip-count dependent* (a loop that would get a second pass, measured in at least three processes, whose every size pair
   present in all of them has a best run per iteration within 1 % across the processes: the size pairs disagree the same way in
   every process, so the cost per iteration depends on the trip count or the data and the loop has no single steady-state value;
   rejected, not counted as noise).

Method `benchmark` (`--method benchmark`) measures as the original benchmark did: one process per binary, randomization on, every
kernel of the binary, steps 1, 2, 5 (one line per pass) and 6.

`kit/tests/method2.py` is a second, independent implementation of steps 2, 4, 5 and 7, written from this text; `kit/tests/test_method.py`
requires it to agree with `kit/accept.py` on every loop of the test files, and `kit/maint/compare_method.py` on any result files
(it agreed on every loop of the 17 stored lab runs: 3 full and 8 quick runs of the review, 6 full runs of the noise study).

## Why fixed layouts: where the run-to-run noise comes from

A study on the three development machines (AMD Zen 3+, Intel Alder Lake P-core, Intel Ice Lake-SP) measured the development-split
loops that were unstable between runs (192 / 281 / 167) and 100 stable controls each, in 30 (or 12) processes with randomization
on, 10 at one fixed layout and 16 at chosen stack offsets. Shares of the unstable loops:

| Cause | Zen 3+ | Alder Lake | Ice Lake-SP |
|---|---:|---:|---:|
| the first size pair is steady across processes; other pairs fail, mostly by the loop exit mispredicted at one size of a pair | 42 % | 28 % | 32 % |
| a continuous 1-5 % spread from one process to the next at an identical layout | 30 % | 36 % | 34 % |
| discrete speed levels, one per process, at an identical layout | 5 % | 29 % | 8 % |
| trip-count dependent | 12 % | 1 % | 14 % |
| the stack's position (mostly its offset in the 4 KiB page: 4K aliasing between stack slots and the data) | 9 % | 6 % | 12 % |

- **The stack.** With randomization on, the stack lands somewhere new in every process. In loops that keep data on the stack
  this changes the speed by up to 65 %. Example (`random123`, AES-NI counter loop, Zen 3+): it spills its round keys with 32-byte
  stores and reloads 16-byte halves; with the stack pointer 32-byte aligned it runs at 9.8 cycles per iteration, 16 bytes off at
  14.4 or 16.2.
- **The exit misprediction.** 92 % of the pairs that fail by mispredictions carry exactly one more mispredict per call at one of
  the two sizes: the loop's exit is predicted at one trip count and not at the other, depending on predictor state the process
  inherits. At fewer than 500 iterations one mispredict per call exceeds the limit.
- **Ruled out**: warm-up (a 0.3 s spin before measuring changes the median by less than 0.02 %), transparent huge pages (the
  buffers are never madvised), and other programs on a quiet machine. Load on the other cores costs little on the client parts
  and about 7 points of agreement within 1 % on the Xeon.

Results, two fresh full runs per machine, method `benchmark` against `fixed-layout` (the fixed-layout figures re-derived from the
runs' raw measurements by the agreement rule above):

| | Zen 3+ | Alder Lake | Ice Lake-SP |
|---|---|---|---|
| run against run, within 0.5 / 1 / 2 % | 84.0 / 93.1 / 97.7 → 92.6 / 98.3 / 99.6 % | 81.9 / 91.4 / 98.1 → 90.9 / 96.4 / 99.1 % | 91.7 / 97.1 / 99.4 → 96.1 / 99.2 / 99.9 % |
| rejected by noise | 10.6 → 6.8-7.2 % | 18.4 → 13.8-14.5 % | 11.1 → 8.5-8.8 % |
| full run | 5.7 → 6.8 min | 6.3 → 7.3 min | 8.0 → 14.3 min |

`--quick` runs on the Zen 3+ machine rejected 7.6-8.3 % by noise.

**The agreement rule of 0.1.0** replaced an earlier one (values within 1 % of an anchor value, so a group could span 2 %; a tie went
to the faster group; a loop's failure counted as noise by its most frequent reason, ties broken by the reasons' text). On the
review's three full runs the change rejects 19 of 1,510 previously accepted loops on Zen 3+, 7 of 1,364 on Alder Lake and 6 of
1,594 on Ice Lake-SP (all but one for a tie with no majority), and changes the value of 15, 14 and 7 loops, by at most 0.66 %,
0.91 % and 0.76 %; the noise rule changes the second-pass decision of at most 2 loops per run, and none of the final statuses.

## Quality checks

`kit/quality.py` judges every run from its result file alone; `kit/validate.py` re-derives the verdict. The thresholds come from
runs on the development machines, quiet and with a busy loop pinned to the measuring CPU, to its SMT sibling, and to six other
CPUs (`kit/maint/labtest-interference.sh`):

| Check | Not usable | Warning | Quiet runs (3 machines) | Busy loop on the measuring CPU | Busy SMT sibling | Six other CPUs busy |
|---|---|---|---|---|---|---|
| share of their lifetime the measuring processes ran | below 85 % | below 95 % | 99.6-99.7 % | 52 % | 99.7 % | 99.6 % |
| preemptions of the measuring processes per second | | above 100 | 13-67 | 165 | 15 | 14 |
| SMT sibling busy | above 10 % | above 3 % | 0-0.2 % | 0 % | 100 % | 0 % |
| other CPUs busy: average; the busiest | average above 60 % (unless the control loops held within 0.5 %) | average above 10 % or the busiest above 50 % | 0.3-1.1 %; 2-13 % | 0.5 %; 4 % | 0.9 %; 4 % | 43 %; 100 % |
| loops whose binary gave no measurement | above 5 % | | none | none | none | none |
| control loops, median change start to end | above 3 % | above 1 % | 0.01-0.04 % | 0.01 % | 0.14 % | 0.02 % |
| the values against the quiet run (same machine) | | | | 95 % within 1 % | +59 % (median) | 98 % within 1 % |
| verdict | | | usable | not usable | not usable | usable with warnings |

(`--quick` runs on CPU 4 of the Zen 3+ machine, SMT sibling CPU 5, other CPUs 8-13; the quiet column also holds quick and full
runs on the Alder Lake and Ice Lake-SP machines and a full run on the Zen 3+ machine. Impossible probe readings are reported with
the probes and do not change the verdict, which is about the loop measurements. Before these checks, the busy loop on the measuring CPU gave "usable", with 163 preemptions per second under the earlier limit of 200.)

What each check sees, and why:

- **The measuring CPU.** Another program on the measuring CPU takes turns with the measurement. The harness counts only its own
  user-mode cycles, so most values survive (95 % of the loops within 1 % of a quiet run in the review's test), but the timing of
  every trial changes and some loops shift. The runner records, per stage, the wall time and the CPU time of the processes it
  starts: a quiet run's processes run nearly all of their lifetime, a shared CPU halves it. The clock readings also report
  their CPU time against their wall time.
- **The SMT sibling.** It shares the core's execution units and caches: a busy loop on the sibling made every value about 59 %
  slower, steadily, so the acceptance rules and the control loops (which compare the run with itself) did not see it. Only the
  sibling's busy share does.
- **The clock.** The calibration loop's cycles over its CPU time (not its wall time, so preemption does not look like a lower
  clock), at the start, after the loops and at the end. The loops' data stays in the L1 cache and their cost is counted in core
  cycles, so a lower clock, from a power or thermal limit or an all-core turbo budget (the Ice Lake-SP machine runs at its base
  clock after a few minutes of load, with unchanged cycle counts), does not change them by itself. A clock that fell by more than
  10 % makes a run not usable only when the control loops moved too (by more than 1 %): that is what a clock change does when it
  does perturb cycle counts. In a quick run on the Ice Lake-SP machine the clock read 3.40, 2.30 and 3.40 GHz (a 32 % drop after
  the loops) while the control loops changed by 0.04 %: usable, with no warning.
- **The control loops.** 13 loops measured at the start and at the end: they catch a change during the run (thermal, a program
  that started). They cannot catch a perturbation that lasts the whole run.

**What the checks cannot detect**: interference that is steady over the whole run and invisible to the operating system's
accounting, for example a hypervisor's other guests, an SMT sibling the kernel does not report, or a memory-bandwidth hog on
another socket; and per-process states that the control loops happen not to show. Such interference shifts every value alike,
so neither the acceptance rules nor the control loops can see it. The report says so.

## Which model predicts this CPU best

The report scores each of wuica's models on the run's accepted loops, but a model is scored only on the loops its own CPU could
run (no AVX-512 code for the models of CPUs without AVX-512, no AVX2, FMA or BMI code for SNB and IVB). So that every ranked model
is judged on the same loops without letting the oldest CPUs decide what the others are judged on (`kit/report.py`, `coverage`,
`choose_sets`):

1. a model's *coverage* is the share of the corpus loops this CPU can run (by its instruction sets and the corpus manifest, so the
   same in every mode and every run of the CPU) that the model can be scored on; a model with less than 80 % is listed apart
   ("cannot run N % of this CPU's corpus loops", with its numbers on its own loops) and does not take part in step 2;
2. the other models are ranked on the run's accepted loops that all of them can score (the common set), with each model's
   numbers on all the loops it can score beside it; the misses table of the best model uses the same common set;
3. if fewer than two models remain, or the common set holds fewer than half of the accepted loops, every model is ranked on its
   own loops instead, and the report says so.

Coverage on the corpus: on Zen 3+ and Alder Lake (x86-64-v3) the 14 models of CPUs with AVX2 cover 100 %, SNB and IVB 62 %; on an
AVX-512 CPU (Ice Lake-SP, or a Zen 4) the models without AVX-512 cover 93 %, those with it 100 %, SNB and IVB 57 %; on a CPU
without AVX2 every model covers 100 %. So 14 models are ranked on the three development machines and on a Zen 4, all 16 on a CPU
without AVX2, in quick and full runs alike (an earlier rule, coverage of the run's own accepted loops at 90 %, set 7 models apart
in a `--quick` run of the Ice Lake-SP machine and none in its full run). Common sets in full runs: Zen 3+ 1,467 of 1,467 accepted
loops, Alder Lake 1,342 of 1,342, Ice Lake-SP 1,453 of 1,573; before any of this (all 15 models of 0.1.0) 912, 832 and 898.

## The development and held-out split

The corpus divides its libraries into a development and a held-out split, so that a model can be developed on one and tested on
the other. For the three development machines the held-out split was used to test wuica's model rounds 11 and 12. The models
shipped since 0.2.0 (round 17) were developed on the development split and tested on other loops, which are not in this package
([wuica's docs/ACCURACY.md](https://github.com/jtl06/wuica/blob/main/docs/ACCURACY.md)). The per-loop measurements of both splits are public: the package ships them (`data/reference.json`) together with every model's prediction for every loop
(`data/predictions.json`), and accepted result files will be published in full. For any other CPU the split is a convention that
whoever builds a model for it should follow: develop on the development loops, test once on the held-out ones. The report shows
held-out loops in aggregate only to make following it easy, not to hide anything.

## Known limits

- **One process per layout** cannot separate the stack position from another state fixed per process; on the Alder Lake machine,
  whose processes often settle in one of two speed levels whatever the layout, the layout-dependent flag repeats between runs for
  about a third of the loops it marks.
- **The exit misprediction and the per-process states** remain; reducing them needs changes inside the harness, which is linked
  into every binary (planned for a later corpus): size pairs with at least 1,024 iterations or both sizes warmed alternately,
  several repeats of each kernel within one process, mispredictions of every run rather than the first, and buffers and a stack
  placed explicitly so that layouts can be swept in one process.
- **Kernel versions**: the stack's position depends on the auxiliary vector the kernel puts on it, so two kernels may place the
  same layout differently by a multiple of 16 bytes.
- **Run time**: one binary at one layout costs a fixed number of cycles of the measuring core, so the run takes longer at a lower
  clock.
- **Probes**: each probe's value is the median of 31 trials that measure both sizes back to back. (Taking the slope between the
  medians of two separate series, as 0.1.0's first builds did, mixed two speeds of a small loop across two cache lines on Alder
  Lake, which runs at one of several speeds that change from time to time: 121 of 1,120 readings came out below one cycle, against
  none now.) A window probe whose curve does not start flat is reported as not readable, and one read from the 20-long chain only
  (the 40-long chain not flat, as on AMD Zen 3+ with its per-ALU scheduler queues) as a lower bound; move elimination is read from
  counters this runner knows only for Intel Core CPUs; fusion is read from a retired-ops counter (Intel and AMD only); the event
  codes were tested only on the three development machines, and the report marks readings on other CPU models as unverified.
- **Virtual machines** need a vPMU; results there are noisier.
- **Ctrl-C is ignored when the runner is started with SIGINT ignored** (a background job of a script, for example): stop such a run
  with `kill` (SIGTERM) instead, which ends it as cleanly.
- **Checksums**: a full or loops-only run checks every binary of the package against `SHA256SUMS` before it starts; `--quick` and
  `--probes-only` check only the binaries they run.
- **`kernel.perf_event_paranoid` 2**: every counter the package opens is a user-mode count of one of its own processes, which
  level 2 permits, and `./run.sh --self-test` checks exactly these accesses. The development machines run at -1; one full run
  of 0.1.0 at level 2, on the Zen 3+ machine, passed.
