# SPDX-License-Identifier: MIT
"""The acceptance rules (kit/accept.py) against the second implementation written from docs/METHOD.md (method2.py), on the
fixture's loops and on constructed cases: ties, overlapping groups, the lower median, the pooled second pass, damaged lines."""
import copy, json, os, sys, unittest

HERE = os.path.dirname(os.path.abspath(__file__))
KIT = os.path.dirname(HERE)
sys.path.insert(0, KIT)
sys.path.insert(0, HERE)
import accept  # noqa: E402
import method2  # noqa: E402

ROOT = os.path.dirname(KIT)
FIX = os.path.join(HERE, 'fixtures', 'quick-dev.json')
REC = {'ninstr': 10, 'steps': [8], 'ui': 1, 'uo': 0}  # a loop of 10 instructions, 8 bytes per iteration


def pair(n1, n2, cpi, spread=0.001, miss=0.0):
    it = (n2 - n1) // 8
    base = cpi * it
    return {'n1': n1, 'n2': n2, 'dcyc': [base * (1 + spread * k / 6) for k in range(7)], 'cyc1': 0.0, 'dins': 10.0 * it, 'ins1': 0.0,
            'dmiss': miss * it, 'miss1': 0.0}


def line(cpi, **kw):
    """a harness line whose four size pairs all measure cpi cycles per iteration"""
    return {'k': 100, 'A': pair(800, 1600, cpi, **kw), 'B': pair(1200, 1600, cpi, **kw), 'C': pair(400, 800, cpi, **kw),
            'D': pair(600, 800, cpi, **kw)}


def unstable(cpi=2.0):
    return line(cpi, spread=0.2)


class Constructed(unittest.TestCase):
    def both(self, l1, l2=None):
        v, why = accept.accept_fixed(REC, l1, l2)
        mv, mp = method2.accept_fixed(REC, l1, l2)
        self.assertEqual(v is None, mv is None, (why, mv))
        if v:
            self.assertAlmostEqual(v['cpi'], mv, places=12)
            self.assertEqual(v['pass'], mp)
        return v, why

    def test_agreeing_group_and_lower_median(self):
        v, _ = self.both([line(2.000), line(2.004), line(2.008), line(2.5)])
        self.assertAlmostEqual(v['cpi'], 2.004)
        v, _ = self.both([line(2.000), line(2.006), line(2.5), line(2.6)])  # two of four: the lower of the two
        self.assertAlmostEqual(v['cpi'], 2.000)

    def test_group_spans_at_most_one_percent(self):
        v, why = self.both([line(2.000), line(2.015), line(2.030), None])  # neighbors 0.75 % apart, ends 1.5 %: tie, overlapping
        self.assertAlmostEqual(v['cpi'], 2.015)  # one cluster: the median of the three
        v, why = self.both([line(2.000), line(2.03), line(2.06), line(2.09)])  # nothing within 1 %
        self.assertIsNone(v)
        self.assertTrue(why.startswith('layouts disagree (no two'))

    def test_tie_without_majority_is_rejected(self):
        v, why = self.both([line(2.000), line(2.004), line(3.000), line(3.010)])
        self.assertIsNone(v)
        self.assertIn('no majority', why)

    def test_second_pass_pools_eight(self):
        l1 = [line(2.0), unstable(2.3), unstable(2.6), unstable(2.9)]  # different per process: not trip-count dependent
        l2 = [line(2.01), unstable(3.2), unstable(3.5), unstable(3.8)]
        v, _ = self.both(l1, l2)
        self.assertEqual(v['pass'], 2)
        self.assertEqual(len(v['per_layout']), 8)
        self.assertFalse(accept.accept_fixed(REC, l1, None)[0])

    def test_trip_count_dependent(self):
        v, why = self.both([line(2.0), unstable(), unstable(), unstable()], [line(2.0)] * 4)  # the same in every process
        self.assertIsNone(v)
        self.assertTrue(why.startswith('trip-count dependent'))

    def test_no_second_pass_for_other_failures(self):
        bad = line(2.0, miss=0.01)  # mispredictions: not noise
        v, why = self.both([line(2.0), bad, bad, bad], [line(2.0), line(2.0), line(2.0), line(2.0)])
        self.assertIsNone(v)
        self.assertNotIn('second pass', why)

    def test_damaged_lines_do_not_crash(self):
        z = line(2.0)
        z['A']['dcyc'] = [0.0] * 7
        e = line(2.0)
        e['B']['dcyc'] = []
        for l1 in ([z, z, z, z], [e, e, e, e], [z, e, None, None]):
            self.both(l1)


@unittest.skipUnless(os.path.exists(os.path.join(ROOT, 'data', 'corpus.json')), 'data/corpus.json not found')
class Fixture(unittest.TestCase):
    def test_every_loop_agrees(self):
        sys.path.insert(0, os.path.join(KIT, 'maint'))
        import compare_method
        corpus = json.load(open(os.path.join(ROOT, 'data', 'corpus.json')))
        res = json.load(open(FIX))
        self.assertEqual(compare_method.compare(corpus, res), [])
        # and with every second loop's first layout removed (more failures, more second passes)
        r = copy.deepcopy(res)
        for x in r['loops'][::2]:
            if x['pass1']:
                x['pass1'][0] = None
        self.assertEqual(compare_method.compare(corpus, r), [])


if __name__ == '__main__':
    unittest.main()
