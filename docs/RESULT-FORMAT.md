<!-- SPDX-License-Identifier: MIT -->
# The result file

`wuica-results/results.json`, format **`wuica-calibrate-results 0.1`**, JSON schema `kit/results.schema.json`, checked by
`kit/validate.py`. This is a pre-release format: it may change before 1.0, and the validator accepts this format only. The runner
also writes `results.json.gz`, the same bytes gzip-compressed (no file name, time 0), which is the file to attach when you send
it. Sizes on the development machines: a full run 5.5-6.0 MB (1.1-1.3 MB compressed), `--quick` 1.1-1.2 MB (0.25 MB compressed).

The file holds what is needed to interpret the results, to rebuild the report and, later, to fit a model, with no access to the
machine it was made on. It holds nothing meant to identify you or your machine (see below).

## Every field

| Field | Content |
|---|---|
| `format` | `"wuica-calibrate-results 0.1"` |
| `package` | `version`, `runner` version, `corpus_sha256` (the corpus manifest's sha256), `probes_sha256` (the probe list's), `files_checked` (whether the package's files were checked against `SHA256SUMS`; false only for a development run with `--source-tree`) |
| `run` | `mode` (`full`, `quick`, `probes-only`, `loops-only`); `options` (`cpu`, `isa`, `quick`, `probes_only`, `loops_only`, `method`); `method` (`fixed-layout`, the default, or `benchmark`); `layouts` (the stack offsets of the fixed layouts, or null); `started_utc`, `finished_utc`; `segments` (1 + resumes); `pairs` (the size pairs given to the harness); `verify` (`seconds`, `period`, `share`); `probe_events` (raw counter codes the probes used) |
| `machine` | `vendor`, `family`, `model`, `stepping`, `model_name`, `microcode`, `kernel` (the release's version numbers only, e.g. `6.8.0-51`: a local version suffix is dropped), `arch`, `logical_cpus`, `isa_level`, `isa_used`, `features` and `features_used` (instruction-set extensions from a fixed list), `hybrid` (`p_logical`, `e_logical`), `smt_active`, `caches` (sizes), `virtual_machine`, `perf_event_paranoid`, `perf_event_max_sample_rate`, `python` (version), `measuring_cpu` (`index`, `core_type`, `smt_siblings`, `governor`, `boost`) |
| `environment` | `load_average` at the start, `busy_at_start` (share busy per CPU index over one second), `sibling_cpus` of the measuring CPU, `sampling` (whether sampling works) and `sampling_detail` (`errno`, `error`) |
| `loops[]` | per loop: `id` (library.build.kernel); `pass1` and `pass2`: the harness's raw measurements (method fixed-layout: a list with one line per layout, null where a layout did not run; method benchmark: one line; `pass2` only for a loop that failed its first pass by noise), each line holding the calls per trial `k` and for each size pair A-D the sizes `n1`/`n2`, the 7 runs' cycle differences `dcyc`, `cyc1`, `dins`, `ins1`, `dmiss`, `miss1`; `status` (`accepted`, `rejected`, `unverified`); `reason`; when accepted `cpi`, `pass`, `pair`, `pairs` and (method fixed-layout) `layouts` (passing / measured), `range`, `layout_dependent`, `per_layout` (each layout's value or null, eight values after a second pass); `verify` (`share`, `samples`, `lost`, `exit`, or `error`) |
| `probes[]` | per probe: `name`, `cyc` and `ins` per iteration, `ev` (raw counters per iteration) |
| `control` | `loops` (ids), `start[]` and `end[]` (raw harness lines, as in `pass1`, with the loop's `id`) |
| `frequency` | `start`, `after_loops`, `end`: `cycles`, `seconds` (wall time), `cpu_seconds` (the CPU time the loop got), `ghz` (cycles over CPU time) of a calibration loop |
| `stages[]` | per measuring stage and segment: `stage`, `seconds`, `child_seconds` and `child_cpu_seconds` (wall and CPU time of the processes the runner started), `busy` per CPU index, `involuntary_switches`, `voluntary_switches`, `complete` |
| `skipped[]` | `unit`, `reason`, `loops`: binaries and probes not run (instruction set) |
| `log[]` | the runner's log: `t` (seconds), `level` (`info`, `warning`, `error`), `msg`, and `unit`, `stage`, `loops` where they apply |
| `quality` | `verdict`, `reasons`, `checks` (all re-derived by the validator): `interference` (`running_share`, `preemptions_per_second`, `involuntary_switches`, `smt_sibling_busy`, `other_cpus_busy`, `busiest_other_cpu`, `seconds`), `frequency` (`ghz` and `running_share` per reading, `drop`), `control` (`loops`, `median_change`, `max_change`, `within_2pct`, `detail`: per loop `id`, `start`, `end`, `change`), `loops` (`measured`, `accepted`, `failed_by_noise`, `noise_share`, `second_pass`, `layouts_disagree`, `trip_count_dependent`, `layout_dependent`, `not_measured`), `probes` (`measured`, `below_one_cycle`: the impossible readings left out, `usable`) |
| `checksum` | sha256 of the rest of the file (canonical JSON) |

Every string has a pattern and a maximum length in the schema (most allow printable ASCII only), every number a range and every
array a maximum length.

## What it does not contain

Your host name, user name, IP or MAC address, serial numbers, file paths, environment variables, the list of running programs, or
anything about your files. The runner reads the CPU's description from `/proc/cpuinfo` and `/sys`, keeps only the fields above
(the model name reduced to letters, digits and `()@.,/+_:-`), and replaces any path, host name or user name that could appear in
an error message before it writes the log.

## What the validator checks, and what it does not

`python3 kit/validate.py results.json.gz` (or `results.json`):

1. the size (at most 32 MiB, also after decompression) and the nesting depth (at most 12), before parsing; strict UTF-8;
2. JSON that parses completely, without NaN, Infinity, out-of-range numbers or duplicate keys;
3. the schema;
4. the checksum;
5. no string that looks like a file path (Linux, macOS or Windows; any absolute path of two or more parts, or a home-relative one),
   an e-mail address, a MAC, IPv4 or IPv6 address, a UUID, or a hexadecimal number of 12 or more digits (a serial or an ID);
6. with the package's corpus manifest and probe list: the corpus and probe hashes match; every loop, control loop and probe is the
   package's and appears once; the method's constants (size pairs, layouts, verification) are the package's; each loop's status,
   value, reason and layout fields follow from its raw measurements by the rules of the file's method (`kit/accept.py`); a second
   pass appears only where the first pass failed by noise; the clock readings agree with their cycles and CPU time; the quality
   verdict, reasons and checks follow from the file (`kit/quality.py`).

It reports any failure, including an unreadable or hostile file, as INVALID with a reason; it never stops with a traceback.

**What this guarantees**: the file is well formed and within these limits, everything the runner derived is consistent with the
raw measurements in the file, and the known private patterns above are absent.

**What it does not**: the checksum is not tamper evidence (anyone can recompute it after editing the file; it only shows that a file
is intact), and the raw measurements cannot be authenticated: an edited raw value with consistently re-derived fields passes.
Private data that matches none of the patterns would not be caught. Maintainers judge a file's plausibility by other means
(comparison with other runs of the same CPU model, the quality checks), not by the validator alone.
