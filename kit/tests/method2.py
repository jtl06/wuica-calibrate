# SPDX-License-Identifier: MIT
"""A second implementation of the acceptance rules, written from docs/METHOD.md ("How a loop is measured", steps 2, 4 and 5) and
not from kit/accept.py; it imports nothing from the kit. test_method.py and kit/maint/compare_method.py require it to give the
same status and value as kit/accept.py for every loop.

Only the decision and the value are reimplemented (not the wording of the reasons); a rejection's reason is classified as
"noise" (step 5 measures such a loop again) or "other"."""


def pair_ok(rec, p):
    """step 2, one size pair: ((cycles per iteration, iterations), None) or (None, kind of failure: 'branch', 'noise', 'other')"""
    d = sorted(p['dcyc'])
    if len(d) < 2:
        return None, 'other'
    iters = p['dins'] / rec['ninstr']
    n = round(iters)
    if n < 8 or abs(iters - n) > 0.002 * iters:  # whole iterations, within 0.2 %
        return None, 'other'
    dn = p['n2'] - p['n1']
    strides = set()
    for s in rec['steps']:
        for u in (rec['ui'], rec['uo'], 1):
            if u and dn * u % s == 0:
                strides.add(dn * u // s)
    if n not in strides:  # the iterations match the loop's pointer stride
        return None, 'other'
    if abs(p['dmiss']) / n > 0.002:  # at most 0.002 mispredictions per iteration
        return None, 'branch'
    if d[0] == 0:
        return None, 'other'
    if d[1] - d[0] > 0.02 * d[0]:  # the two best runs agree within 2 %
        return None, 'noise'
    return (d[0] / n, n), None


def measurement(rec, m):
    """step 2, one measurement (one line): (value, None) or (None, 'noise' or 'other')"""
    passing, first = [], None
    for key in sorted(k for k in m if isinstance(m[k], dict)):
        v, kind = pair_ok(rec, m[key])
        if v:
            passing.append(v)
        elif first is None or (first == 'branch' and kind != 'branch'):  # the first failure; a misprediction gives way
            first = kind
    if not passing:
        return None, 'noise' if first == 'noise' else 'other'
    if len(passing) < 2:  # a single passing pair
        return None, 'noise'
    c0 = passing[0][0]
    for c, n in passing[1:]:  # agree with the first passing pair within 2 % plus 3 cycles per call
        if abs(c - c0) > 0.02 * c0 + 3.0 / n:
            return None, 'noise'
    return c0, None


def same_per_pair(rec, lines):
    """step 7, trip-count dependent: at least three measured processes, and every size pair present in all of them has, in
    each, a best run per iteration within 1 % of the others' (pairs with a non-positive value are not compared)"""
    vals = []
    for m in lines:
        if not m:
            continue
        v = {}
        for k in m:
            if isinstance(m[k], dict) and m[k]['dcyc']:
                it = round(m[k]['dins'] / rec['ninstr'])
                if it > 0:
                    v[k] = min(m[k]['dcyc']) / it
        vals.append(v)
    if len(vals) < 3:
        return False
    common = set(vals[0]).intersection(*vals[1:])
    if not common:
        return False
    for k in common:
        xs = [v[k] for v in vals]
        if min(xs) > 0 and max(xs) > 1.01 * min(xs):
            return False
    return True


def group(values):
    """step 4: the agreeing group's values, or None. A set agrees when its largest value is at most 1 % above its smallest; the
    group is the largest such set; equally large sets that overlap are merged, ones that do not are a tie (no majority)."""
    s = sorted(values)
    best = []
    for i in range(len(s)):
        j = i
        while j + 1 < len(s) and s[j + 1] <= 1.01 * s[i]:
            j += 1
        if not best or j - i + 1 > best[0][1] - best[0][0] + 1:
            best = [(i, j)]
        elif j - i + 1 == best[0][1] - best[0][0] + 1:
            best.append((i, j))
    merged = []
    for i, j in best:
        if merged and i <= merged[-1][1]:
            merged[-1] = (merged[-1][0], max(merged[-1][1], j))
        else:
            merged.append((i, j))
    if len(merged) != 1:
        return None
    i, j = merged[0]
    return s[i:j + 1] if j > i else None


def layouts(rec, lines):
    """steps 2, 4 and 7 over a list of lines: (value, None) with the group's lower median, or (None, 'noise' or 'other')"""
    vals, kinds = [], []
    for m in lines:
        if not m:
            kinds.append('other')
            continue
        v, kind = measurement(rec, m)
        (vals.append(v) if v is not None else kinds.append(kind))
    if len(vals) < 2:
        if 'noise' in kinds and not same_per_pair(rec, lines):  # failed by noise; trip-count dependent is not noise
            return None, 'noise'
        return None, 'other'
    g = group(vals)
    if not g:
        return None, 'other'
    return g[(len(g) - 1) // 2], None


def accept_fixed(rec, lines1, lines2):
    """steps 4 and 5: (value, pass) or (None, None)"""
    if not any(lines1):
        return None, None
    v, kind = layouts(rec, lines1)
    if v is not None:
        return v, 1
    if lines2 and kind == 'noise':
        v, _ = layouts(rec, list(lines1) + list(lines2))
        if v is not None:
            return v, 2
    return None, None
