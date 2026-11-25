# SPDX-License-Identifier: MIT
"""The real-loop benchmark's acceptance rules: one implementation, used by the benchmark's pipeline (rl.py analyze) and by the
experiment runner (kit/runner.py), so that results of both are comparable.

A loop is measured by the harness (harness/main.c, `BIN CPU meas`) at four size pairs (PAIRS, keys A-D), each the median of
11 trials at both sizes, 7 runs; the slope (cycles at the larger size minus the smaller) divided by the loop's iterations is
its cycles per iteration. `check` accepts or rejects one loop from one measurement line; `second_pass` says whether a failed
loop is re-measured (the second pass, `measure.sh` with RL_MEAS=meas2); `verified` is the address-verification rule."""

PAIRS = '1:2,1.5:2,0.5:1,0.75:1'  # size pairs as multiples of n1: measure.sh's RL_PAIRS
VERIFY_SHARE = 0.9  # address verification: share of sampled user-mode instructions inside the loop's address range
VERIFY_SECONDS = 0.5  # verify.sh / profile.sh: the kernel runs at n2 for this long while sampled
VERIFY_PERIOD = 50003  # one sample per this many user-mode instructions (perf record -c 50003)
SECOND_PASS_REASONS = ('unstable', 'size pairs disagree', 'only one size pair')


def check(rec, m):
    """cycles per iteration on one machine, or the reason to drop the loop there. rec: the loop (ninstr, steps, ui, uo); m: the
    size pairs A (n1, n2), B (3/2 n1, n2), C (n1/2, n1), D (3/4 n1, n1). Every pair is checked; at least two must pass, and
    their cycles per iteration must agree with the first's within 2 % plus 3 cycles per call spread over the pair's iterations
    (this catches 4K aliasing at one size and overlap of short calls); the value is the first passing pair's."""
    ok, why = [], None
    for key in sorted(k for k in m if isinstance(m[k], dict)):
        v, w = check_pair(rec, m[key])
        if v:
            v['pair'] = key
            ok.append(v)
        elif why is None or (why.startswith('branch') and not w.startswith('branch')):
            why = w
    if not ok:
        return None, why
    if len(ok) < 2:
        return None, 'only one size pair passes (no cross-check)'
    v = ok[0]
    for x in ok[1:]:
        if abs(x['cpi'] - v['cpi']) > 0.02 * v['cpi'] + 3.0 / x['iters']:
            return None, 'size pairs disagree by %.0f%%' % (100 * abs(x['cpi'] / v['cpi'] - 1))
    v['pairs'] = ''.join(x['pair'] for x in ok)
    return v, None


def check_pair(rec, m):
    if len(m['dcyc']) < 2:  # never in a harness line (7 runs): a damaged file
        return None, 'malformed measurement (fewer than two runs)'
    n = rec['ninstr']
    iters = m['dins'] / n
    ri = round(iters)
    if ri < 8 or abs(iters - ri) > 0.002 * iters:
        return None, 'instructions do not match whole iterations of the loop (%.2f)' % iters
    dn = m['n2'] - m['n1']
    exp = set()
    for s in rec['steps']:
        for u in (rec['ui'], rec['uo'], 1):
            if u and (dn * u) % s == 0:
                exp.add((dn * u) // s)
    if ri not in exp:
        return None, 'iterations (%d) do not match the stride (%s)' % (ri, sorted(exp)[:6])
    if abs(m['dmiss']) / ri > 0.002:  # at most 0.002 per iteration; the harness records the mispredicts of the first of the 7 runs
        return None, 'branch mispredictions in the loop (%.3f per iteration)' % (m['dmiss'] / ri)
    d = sorted(m['dcyc'])
    if d[0] == 0:  # never in a harness line: a damaged file (a negative difference fails as unstable below)
        return None, 'malformed measurement (no cycle difference)'
    if d[1] - d[0] > 0.02 * d[0]:
        return None, 'unstable: two best runs differ by %.1f%%' % (100 * (d[1] - d[0]) / d[0])
    return dict(cpi=d[0] / ri, iters=ri, spread=(d[1] - d[0]) / d[0], miss=m['dmiss'] / ri), None


def second_pass(why):
    """a loop that failed the first pass only by noise is measured again (the second pass), and accepted if that passes."""
    return bool(why) and why.startswith(SECOND_PASS_REASONS)


def accept(rec, m1, m2=None):
    """the benchmark's decision for one loop on one machine from the first-pass line m1 and the second-pass line m2 (or None):
    (value, None) with value['pass'] = 1 or 2, or (None, reason)."""
    if not m1:
        return None, 'not measured'
    v, why = check(rec, m1)
    if v:
        v['pass'] = 1
        return v, None
    if m2 and second_pass(why):
        v, why2 = check(rec, m2)
        if v:
            v['pass'] = 2
            return v, None
        why = why + '; second pass: ' + why2
    return None, why


LAYOUT_PADS = (0, 1040, 2080, 3120)  # method "fixed-layout": the stack moved by these bytes (launch.py --pad), one process each:
#   four different positions in a 64-byte line (0, 16, 32, 48) and in four different quarters of a 4 KiB page, the two scales at
#   which the stack's position changes the speed of some loops (forwarding from misaligned spills; 4K aliasing with the buffers)
LAYOUT_AGREE = 0.01
# a loop whose passing layouts differ by more than this is flagged layout_dependent. One process per layout cannot separate the
# stack position from another per-process state: in the lab tests 6 of 9 such flags repeated in a second run on the Zen 3+
# machine, 5 of 18 on the Alder Lake machine (whose processes often settle in one of two speed levels whatever the layout).
LAYOUT_FLAG = 0.05


def agreeing(values):
    """the agreeing group of a loop's passing measurements (method "fixed-layout"), or None and why not.

    A set of values *agrees within 1 %* when its largest value is at most LAYOUT_AGREE (1 %) above its smallest. The group is
    the largest such set among the values (a run of consecutive values in sorted order). When several sets are equally large:
    if they overlap (share a value), they form one cluster and the group is their union, whose spread is then at most about
    2 %; if they do not overlap, the values split into equally large groups at different speeds, no group is a majority, and
    the loop is rejected (this is never decided for the faster group). The group must have at least two members.
    Returns (sorted group, None) or (None, reason)."""
    s = sorted(values)
    wins = []
    for i in range(len(s)):
        j = i
        while j + 1 < len(s) and s[j + 1] <= (1 + LAYOUT_AGREE) * s[i]:
            j += 1
        wins.append((i, j))
    size = max(j - i + 1 for i, j in wins)
    rng = s[-1] / s[0] - 1
    if size < 2:
        return None, 'layouts disagree (no two of %d passing layouts within 1 %%; range %.1f %%)' % (len(s), 100 * rng)
    clusters = []
    for i, j in wins:
        if j - i + 1 != size:
            continue
        if clusters and i <= clusters[-1][1]:
            clusters[-1][1] = max(clusters[-1][1], j)
        else:
            clusters.append([i, j])
    if len(clusters) > 1:
        return None, ('layouts disagree (%d equally large groups within 1 %%, no majority: %s cycles per iteration)'
                      % (len(clusters), ' and '.join('%.3f-%.3f' % (s[i], s[j]) for i, j in clusters)))
    i, j = clusters[0]
    return s[i:j + 1], None


def accept_layouts(rec, lines):
    """method "fixed-layout": one measurement line per fixed stack layout (LAYOUT_PADS; launch.py starts each process with
    randomization off, so a layout gives the same stack addresses in every run). Each line is judged by check(), the benchmark's
    rules unchanged. The loop is accepted when at least two layouts pass and their values have an agreeing group (agreeing():
    at least two values within 1 %, a unique largest group); the value is the group's lower median (for an even count the
    lower of the two middle values: always a measured value). A loop whose passing layouts differ by more than LAYOUT_FLAG is
    marked layout_dependent, with the range (max / min - 1 over all passing layouts): its speed depends on where the stack
    lands, or on another state fixed per process. Returns (value, None) or (None, reason); value has 'layouts' (passing /
    measured), 'range', 'layout_dependent' and 'per_layout' (each layout's value or None)."""
    vals, whys, per = [], [], []
    for m in lines:
        v, w = check(rec, m) if m else (None, 'not measured')
        per.append(round(v['cpi'], 6) if v else None)
        (vals.append(v) if v else whys.append(w))
    if len(vals) < 2:
        # the loop failed by noise when any failing layout did (unstable runs, disagreeing pairs, a single passing pair); the
        # reason given is the first such layout's, else the first failing layout's
        w = next((x for x in whys if second_pass(x)), whys[0] if whys else 'not measured')
        if second_pass(w) and consistent(rec, lines):
            # the size pairs disagree in the same way in every process: the cost depends on the trip count (or the data at
            # each size), so the loop has no single steady-state value; not noise
            return None, 'trip-count dependent: %s in every layout, the same per pair (within 1 %%)' % w.split(' (')[0].split(' by')[0]
        return None, '%s (%d of %d layouts pass)' % (w, len(vals), len(lines))
    grp, why = agreeing([x['cpi'] for x in vals])
    if grp is None:
        return None, why
    rng = max(x['cpi'] for x in vals) / min(x['cpi'] for x in vals) - 1
    target = grp[(len(grp) - 1) // 2]  # the lower median: a measured value
    v = dict(next(x for x in sorted(vals, key=lambda x: x['cpi']) if x['cpi'] == target))
    v.update(layouts='%d/%d' % (len(vals), len(lines)), range=round(rng, 4), layout_dependent=rng > LAYOUT_FLAG, per_layout=per)
    return v, None


def pair_values(rec, m):
    """each size pair's cycles per iteration (best run over whole iterations), whether or not the pair passes"""
    out = {}
    for k in sorted(x for x in m if isinstance(m[x], dict)):
        it = round(m[k]['dins'] / rec['ninstr'])
        if it > 0 and m[k]['dcyc']:
            out[k] = min(m[k]['dcyc']) / it
    return out


def consistent(rec, lines, tol=0.01):
    """at least three measured processes whose per-pair values each agree within tol across the processes"""
    pv = [pair_values(rec, m) for m in lines if m]
    if len(pv) < 3:
        return False
    keys = set.intersection(*(set(p) for p in pv))
    return bool(keys) and all(max(p[k] for p in pv) <= (1 + tol) * min(p[k] for p in pv) for k in keys if min(p[k] for p in pv) > 0)


def accept_fixed(rec, lines1, lines2=None):
    """method "fixed-layout", as accept() is for the benchmark's method: lines1 the first pass (one line per layout), lines2
    the second pass (again one per layout, made only for loops that failed by noise) or None. The second pass is pooled with
    the first: accept_layouts over all lines, by the same rule (an agreeing group of at least two). Pooling eight measurements
    instead of four gives a noisy loop more chances that two of its values agree within 1 % by coincidence; such loops carry
    'pass' = 2, and the report counts them. Returns (value with 'pass' = 1 or 2, None) or (None, reason)."""
    if not any(lines1):
        return None, 'not measured'
    v, why = accept_layouts(rec, lines1)
    if v:
        v['pass'] = 1
        return v, None
    if lines2 and second_pass(why):
        v, why2 = accept_layouts(rec, list(lines1) + list(lines2))
        if v:
            v['pass'] = 2
            return v, None
        why = why + '; second pass: ' + why2
    return None, why


def verified(share):
    return share is not None and share >= VERIFY_SHARE
