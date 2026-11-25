#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""make_fixture.py RESULTS.json CORPUS.json OUT.json: the test fixture of kit/tests: a real result file reduced to its
development-split loops (to keep it small; the held-out loops are tested the same way), its quality verdict and checksum
recomputed so that it validates. The rest (machine, probes, controls, stages, log) is kept as measured."""
import hashlib, json, os, sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import quality  # noqa: E402


def main(src, corpus, out):
    res = json.load(open(src))
    C = json.load(open(corpus))
    split = {x['id']: x['split'] for x in C['loops']}
    res['loops'] = [x for x in res['loops'] if split[x['id']] == 'dev']
    res['skipped'] = [s for s in res['skipped'] if not any(split.get(i) == 'heldout' for i in [s['unit']])]
    res['quality'] = quality.assess(res, C)
    res['checksum'] = hashlib.sha256(json.dumps({k: v for k, v in res.items() if k != 'checksum'}, sort_keys=True,
                                                separators=(',', ':')).encode()).hexdigest()
    with open(out, 'w') as f:
        json.dump(res, f, indent=1)
        f.write('\n')
    print(len(res['loops']), 'development-split loops ->', out)


if __name__ == '__main__':
    main(*sys.argv[1:])
