#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""compare_method.py CORPUS.json RESULTS.json[.gz]...: kit/accept.py against the second implementation of docs/METHOD.md
(kit/tests/method2.py) on every loop of the given result files (method fixed-layout; the raw lines only are used, so files of
earlier formats work too): status, value, pass and the second-pass decision. Prints one line per file; exit status 1 if any loop
differs."""
import gzip, json, os, sys

KIT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, KIT)
sys.path.insert(0, os.path.join(KIT, 'tests'))
import accept  # noqa: E402
import method2  # noqa: E402


def compare(corpus, res):
    C = {x['id']: x for x in corpus['loops']}
    diff = []
    for x in res['loops']:
        rec, p1, p2 = C[x['id']], x['pass1'] or [], x['pass2']
        v, _ = accept.accept_fixed(rec, p1, p2)
        mv, mp = method2.accept_fixed(rec, p1, p2)
        if (v is None) != (mv is None) or (v and (abs(v['cpi'] - mv) > 1e-12 or v['pass'] != mp)):
            diff.append(x['id'])
        elif any(p1):
            av, aw = accept.accept_layouts(rec, p1)
            if av is None and accept.second_pass(aw) != (method2.layouts(rec, p1)[1] == 'noise'):
                diff.append(x['id'])
    return diff


def main(argv):
    corpus = json.load(open(argv[0]))
    bad = 0
    for f in argv[1:]:
        res = json.load(gzip.open(f) if f.endswith('.gz') else open(f))
        if res['run'].get('method') not in ('fixed-layout', 'fixed-layout 1'):
            print('%s: method %s, not compared' % (f, res['run'].get('method')))
            continue
        d = compare(corpus, res)
        bad += len(d)
        print('%s: %d loops, %d differ %s' % (f, len(res['loops']), len(d), ' '.join(d[:5])))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
