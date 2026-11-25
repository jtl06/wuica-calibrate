#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""noise_report.py CORPUS.json SELECTION.json HOST:DIR... : classifies the loops of a noise.py study (development split only;
the selection lists, per host, "unstable" and "stable" loop ids).

Per loop and condition: the share of processes whose measurement passes the acceptance rules, the accepted values' spread
(max/min - 1), and the per-pair values. Classes (by the first size pair's value per process), in this order:
  layout          the stack position decides: across the 16 fixed layouts the values differ by more than 2 %, while 10 processes at
                  one layout agree within 1 %
  trip-count      at the fixed layout the size pairs disagree the same way in every process (accept.consistent): the cost depends
                  on the trip count or the data, the loop has no single steady-state value (not noise)
  process-state   the 40 processes (fixed and random layout) fall into discrete levels: a gap of more than 1.5 % in the middle
                  80 % of the values, with at least four processes on each side: a state fixed when the process starts that is not
                  the stack layout
  outliers        at least 80 % of the processes within 1 % of the median, the rest off it (interference, preemption)
  process-spread  a continuous spread of more than 1 % (middle 80 %) from one process to the next
  within-process  otherwise: the processes agree on the first pair; the rules fail on the other pairs within a process
  stable          (both conditions fully accepted within 1 %; mostly the stable control sample)"""
import collections, json, statistics, sys, os

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import accept  # noqa: E402


def pair_cpi(rec, m):
    out = {}
    for k in 'ABCD':
        p = m.get(k)
        if p:
            it = round(p['dins'] / rec['ninstr'])
            if it > 0:
                out[k] = min(p['dcyc']) / it
    return out


def spread(v):
    v = [x for x in v if x and x > 0]
    return max(v) / min(v) - 1 if len(v) >= 2 else 0.0


def load(d, i, c):
    f = os.path.join(d, '%s.%s.jsonl' % (i, c))
    return [json.loads(l) for l in open(f)] if os.path.exists(f) else None


def clusters(vals, tol=0.01):
    """greedy 1-D clusters: sorted values, a new cluster when the next value is more than tol above the cluster's first"""
    out = []
    for v in sorted(x for x in vals if x):
        if out and v <= out[-1][0] * (1 + tol):
            out[-1].append(v)
        else:
            out.append([v])
    return out


def classify(rec, R):
    st = {}
    for c, rs in R.items():
        acc, why, pc = [], collections.Counter(), collections.defaultdict(list)
        for r in rs:
            if not r['m']:
                why['no output'] += 1
                continue
            v, w = accept.check(rec, r['m'])
            if v:
                acc.append(v['cpi'])
            else:
                why[w.split(' by')[0].split(' (')[0].split(':')[0]] += 1
            for k, x in pair_cpi(rec, r['m']).items():
                pc[k].append(x)
        st[c] = dict(n=len(rs), acc=len(acc), vals=acc, spread=spread(acc), why=why, pairs={k: (min(v), statistics.median(v), max(v)) for k, v in pc.items()})
    fx, aslr = st.get('fixed'), st.get('aslr')
    lay = []
    for r in R.get('pad', []):
        if r['m']:
            v, _ = accept.check(rec, r['m'])
            lay.append(v['cpi'] if v else pair_cpi(rec, r['m']).get('A'))
    lr = spread(lay)
    # the pair-A value of every process (the first size pair; the rules take the first passing pair)
    pa = {c: [pair_cpi(rec, r['m']).get('A') for r in R.get(c, []) if r['m']] for c in R}
    fixed_tight = fx and spread([x for x in pa.get('fixed', []) if x]) <= 0.01
    fixed_lines = [r['m'] for r in R.get('fixed', [])]
    if lr > 0.02 and fixed_tight:
        cls = 'layout'          # the stack position decides the speed
    elif fx and fx['acc'] < fx['n'] and accept.consistent(rec, fixed_lines):
        cls = 'trip-count'      # the size pairs disagree the same way in every process
    else:
        v = sorted(x for x in pa.get('fixed', []) + pa.get('aslr', []) if x and x > 0)
        med = statistics.median(v)
        rel = [x / med - 1 for x in v]
        core = rel[len(rel) // 10: len(rel) - len(rel) // 10]  # the middle 80 %
        within1 = sum(1 for x in rel if abs(x) <= 0.01) / len(rel)
        gaps = [(core[k + 1] - core[k], k) for k in range(len(core) - 1)]
        g, k = max(gaps) if gaps else (0, 0)
        if g > 0.015 and k + 1 >= 4 and len(core) - k - 1 >= 4:
            cls = 'process-state'   # two or more discrete levels, one per process, whatever the layout
        elif within1 >= 0.8:
            cls = 'outliers'        # one level, with rare processes off it (interference, preemption)
        elif core[-1] - core[0] > 0.01:
            cls = 'process-spread'  # a continuous spread of a few per cent from one process to the next
        else:
            cls = 'within-process'  # the processes agree on the first pair; the rules fail on the others within a process
    if cls not in ('layout', 'trip-count') and fx and fx['acc'] == fx['n'] and spread(fx['vals']) <= 0.01 and aslr and aslr['acc'] == aslr['n'] \
            and spread(aslr['vals']) <= 0.01:
        cls = 'stable'
    # the loop's exit mispredicted at one size of a pair and not at the other (about one mispredict per call), in at least 20 %
    # of the processes' pair checks that fail
    nf = ne = 0
    for c in ('fixed', 'aslr'):
        for r in R.get(c, []):
            if not r['m']:
                continue
            for k in 'ABCD':
                if k in r['m']:
                    v, w = accept.check_pair(rec, r['m'][k])
                    if not v:
                        nf += 1
                        ne += w.startswith('branch') and 0.8 < abs(r['m'][k]['dmiss']) < 1.2
    st['exit'] = ne / nf if nf else 0.0
    return cls, st, lr, lay


def main(corpus, selection, *hostdirs):
    C = {x['id']: x for x in json.load(open(corpus))['loops']}
    S = json.load(open(selection))
    out = {}
    for hd in hostdirs:
        h, d = hd.split(':', 1)
        res = {}
        for grp in ('unstable', 'stable'):
            for i in S[h][grp]:
                assert C[i]['split'] == 'dev'
                R = {c: load(d, i, c) for c in ('aslr', 'fixed', 'pad', 'warm')}
                R = {c: v for c, v in R.items() if v}
                if 'fixed' not in R:
                    continue
                cls, st, lr, lay = classify(C[i], R)
                res[i] = dict(group=grp, cls=cls, layout_range=lr, layouts=lay, exit_share=round(st.pop('exit'), 3),
                              acc={c: '%d/%d' % (s['acc'], s['n']) for c, s in st.items()},
                              spread={c: round(s['spread'], 4) for c, s in st.items()},
                              why={c: dict(s['why']) for c, s in st.items()},
                              pairs_fixed={k: [round(x, 3) for x in v] for k, v in st['fixed']['pairs'].items()},
                              warm_vs_fixed=(statistics.median(st['warm']['vals']) / statistics.median(st['fixed']['vals']) - 1)
                              if 'warm' in st and st['warm']['vals'] and st['fixed']['vals'] else None)
        out[h] = res
        for grp in ('unstable', 'stable'):
            c = collections.Counter(r['cls'] for r in res.values() if r['group'] == grp)
            n = sum(c.values())
            print('%-9s %-8s %4d loops: %s' % (h, grp, n, ', '.join('%s %d (%.0f%%)' % (k, v, 100 * v / n) for k, v in c.most_common())))
        for grp in ('unstable', 'stable'):
            g = [r for r in res.values() if r['group'] == grp]
            if g:
                ex = [r for r in g if r['exit_share'] >= 0.2]
                print('          %s: exit mispredicted at one size of a pair in >= 20 %% of failing pair checks: %d of %d loops (%s)' % (
                    grp, len(ex), len(g), ', '.join('%s %d' % (c, n) for c, n in collections.Counter(r['cls'] for r in ex).most_common())))
        rej = lambda cond: sum(1 for r in res.values() if cond in r['acc'] and r['acc'][cond].split('/')[0] != r['acc'][cond].split('/')[1])
        print('          loops with at least one rejected process: aslr %d, fixed %d (of %d)' % (rej('aslr'), rej('fixed'), len(res)))
        w = [r['warm_vs_fixed'] for r in res.values() if r['warm_vs_fixed'] is not None]
        if w:
            print('          warm-up spin against fixed (median of medians): %+.3f%%, |change| > 1%%: %d of %d' % (
                100 * statistics.median(w), sum(1 for x in w if abs(x) > 0.01), len(w)))
    json.dump(out, open('noise_classes.json', 'w'), indent=0)


if __name__ == '__main__':
    main(*sys.argv[1:])
