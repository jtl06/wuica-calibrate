#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""noise_sim.py CORPUS.json SELECTION.json HOST:DIR...: run-to-run agreement of the old and the new method, simulated on a
noise.py study (development split only). Old method (kit 1.0): one process with randomization on, plus the benchmark's second
pass for loops failed by noise; two runs = processes 0+1 and 2+3 of condition aslr. New method (accept.accept_layouts): one
process at each of four fixed layouts that differ in the position in a 64-byte line and in the quarter of the page (DIAG: run 1 =
pads 0, 1040, 2080, 3120, the method's own layouts; run 2 = pads 16, 1056, 2096, 3072; each run's second pass another diagonal)."""
import json, os, sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import accept  # noqa: E402

# the study's pads: 0,16,32,48 / 1024.. / 2048.. / 3072.. ; a diagonal takes one per line position and per page quarter
DIAG = (((0, 5, 10, 15), (4, 9, 14, 3)), ((1, 6, 11, 12), (2, 7, 8, 13)))


def load(d, i, c):
    f = os.path.join(d, '%s.%s.jsonl' % (i, c))
    return [json.loads(l)['m'] for l in open(f)] if os.path.exists(f) else None


def agree(a, b):
    both = [i for i in a if i in b]
    d = [abs(a[i] / b[i] - 1) for i in both]
    return len(both), ['%.1f%%' % (100 * sum(x <= t for x in d) / len(d)) if d else '-' for t in (0.005, 0.01, 0.02)]


def main(corpus, selection, *hostdirs):
    C = {x['id']: x for x in json.load(open(corpus))['loops']}
    S = json.load(open(selection))
    for hd in hostdirs:
        h, d = hd.split(':', 1)
        for grp in ('unstable', 'stable', 'all'):
            ids = [i for i in (S[h]['unstable'] + S[h]['stable'] if grp == 'all' else S[h][grp]) if load(d, i, 'pad') and load(d, i, 'aslr')]
            old, new, flags, trip = ({}, {}), ({}, {}), [0, 0], [0, 0]
            nrej = [0, 0]
            for i in ids:
                A, P = load(d, i, 'aslr'), load(d, i, 'pad')
                for r in (0, 1):
                    v, why = accept.accept(C[i], A[2 * r], A[2 * r + 1])
                    if v:
                        old[r][i] = v['cpi']
                    elif accept.second_pass(why.split('; second pass')[0]):
                        nrej[0] += 1
                    v, why = accept.accept_fixed(C[i], [P[j] for j in DIAG[r][0]], [P[j] for j in DIAG[r][1]])
                    if v:
                        new[r][i] = v['cpi']
                        flags[r] += bool(v.get('layout_dependent'))
                    elif why.startswith('trip-count'):
                        trip[r] += 1
                    elif accept.second_pass(why.split('; second pass')[0]):
                        nrej[1] += 1
            n = len(ids)
            if not n:
                continue
            print('%-9s %-8s %4d loops | old: accepted %4d/%4d, rejected by noise %4.1f%%, run vs run (n, <=0.5/1/2%%) %s | new: accepted %4d/%4d, '
                  'by noise %4.1f%%, trip-count dependent %d/%d, layout-dependent %d/%d, run vs run %s' % (
                      h, grp, n, len(old[0]), len(old[1]), 50 * nrej[0] / n, agree(old[0], old[1]), len(new[0]), len(new[1]), 50 * nrej[1] / n,
                      trip[0], trip[1], flags[0], flags[1], agree(new[0], new[1])))


if __name__ == '__main__':
    main(*sys.argv[1:])
