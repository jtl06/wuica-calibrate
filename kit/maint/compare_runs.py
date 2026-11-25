#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""compare_runs.py PACKAGE LAB RUN1.json RUN2.json: two runs of one machine against each other and against the benchmark's stored
measurements (LAB: ZEN3, ADL-P or ICX), and the development-split headline of the machine's own model (share within 10 % per
library, the shipped predictions at the loop's own offset); held-out loops as aggregates only. Prints one block."""
import collections, json, os, sys


def stats10(pairs, groups):
    size = collections.Counter(groups)
    w = [1.0 / size[g] for g in groups]
    return 100 * sum(wi for wi, (p, m) in zip(w, pairs) if abs(p - m) <= 0.1 * m) / sum(w)


def main(pkg, lab, f1, f2):
    C = {x['id']: x for x in json.load(open(os.path.join(pkg, 'data', 'corpus.json')))['loops']}
    R = json.load(open(os.path.join(pkg, 'data', 'reference.json')))['cpus'][lab]['loops']
    P = json.load(open(os.path.join(pkg, 'data', 'predictions.json')))['loops']
    runs = [json.load(open(f)) for f in (f1, f2)]
    acc = [{x['id']: x['cpi'] for x in r['loops'] if x['status'] == 'accepted'} for r in runs]
    ref = {i: v['cpi'] for i, v in R.items() if 'cpi' in v}

    def agree(a, b, split=None):
        d = [abs(a[i] / b[i] - 1) for i in a if i in b and (split is None or C[i]['split'] == split)]
        return '%4d: %5.1f / %5.1f / %5.1f %%' % ((len(d),) + tuple(100 * sum(x <= t for x in d) / len(d) for t in (0.005, 0.01, 0.02))) if d else '-'
    for k, r in enumerate(runs):
        L = r['loops']
        noise = sum(1 for x in L if x['status'] == 'rejected' and (x['reason'] or '').split(' (')[0].split('; second')[0].startswith(
            ('unstable', 'size pairs disagree', 'only one size pair')))
        trip = sum(1 for x in L if (x['reason'] or '').startswith('trip-count'))
        lay = sum(1 for x in L if x.get('layout_dependent'))
        T = sum(s['seconds'] for s in r['stages'])
        print('  run %d (%s): measured %d, accepted %d, rejected by noise %d (%.1f %%), trip-count dependent %d, layout-dependent %d; '
              'measuring stages %.0f s' % (k + 1, r['run'].get('method', 'benchmark 1'), len(L), len(acc[k]), noise, 100 * noise / len(L), trip, lay, T))
        print('    against stored (n: <=0.5 / 1 / 2 %%): all %s | dev %s | held out %s' % (agree(acc[k], ref), agree(acc[k], ref, 'dev'), agree(acc[k], ref, 'heldout')))
        for sp in ('dev', 'heldout'):
            rows = [(round(P[i][lab]['tp'] + 0.0, 2), round(v, 3), C[i]['lib']) for i, v in acc[k].items() if C[i]['split'] == sp]
            print('    %s headline (%s model, <=10 %% per library): %.1f %% on %d loops' % (sp, lab, stats10([(p, m) for p, m, _ in rows], [g for _, _, g in rows]), len(rows)))
    print('  run 1 against run 2 (n: <=0.5 / 1 / 2 %%): all %s | dev %s | held out %s' % (agree(acc[0], acc[1]), agree(acc[0], acc[1], 'dev'), agree(acc[0], acc[1], 'heldout')))


if __name__ == '__main__':
    main(*sys.argv[1:])
