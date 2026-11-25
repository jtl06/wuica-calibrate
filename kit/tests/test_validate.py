# SPDX-License-Identifier: MIT
"""The validator on a real result file (fixtures/quick-dev.json: a --quick run of 0.1.0 on an AMD Zen 3+ machine, reduced to its
development-split loops) and on hostile and edited copies of it (kit/maint/make_hostile.py): every one is INVALID with the
expected reason, or valid where the format cannot tell (an edited raw measurement); the validator never raises. Needs
data/corpus.json next to kit/ (the repository or an unpacked package). Run: python3 -m unittest discover -s kit/tests"""
import contextlib, copy, io, json, os, random, sys, tempfile, unittest

KIT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, KIT)
sys.path.insert(0, os.path.join(KIT, 'maint'))
import make_hostile  # noqa: E402
import validate  # noqa: E402

ROOT = os.path.dirname(KIT)
FIX = os.path.join(KIT, 'tests', 'fixtures', 'quick-dev.json')


def check_file(data, name='r.json'):
    """validate.main on a file holding data: (exit status, output)"""
    with tempfile.TemporaryDirectory() as d:
        p = os.path.join(d, name)
        with open(p, 'wb') as f:
            f.write(data)
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            code = validate.main([p, '--package', ROOT])
    return code, out.getvalue()


@unittest.skipUnless(os.path.exists(os.path.join(ROOT, 'data', 'corpus.json')), 'data/corpus.json not found')
class Validate(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.res = json.load(open(FIX))

    def test_fixture_valid(self):
        self.assertEqual(validate.validate(self.res, ROOT), [])
        code, out = check_file(json.dumps(self.res).encode())
        self.assertEqual(code, 0, out)

    def test_hostile_files(self):
        for name, data, why in make_hostile.cases(self.res):
            with self.subTest(name):
                code, out = check_file(data, name + ('.json.gz' if name.startswith('gzip') else '.json'))
                if why is None:
                    self.assertEqual(code, 0, out)  # documented: raw measurements cannot be authenticated
                else:
                    self.assertEqual(code, 1, out)
                    self.assertIn(why, out)
                self.assertNotIn('Traceback', out)

    def test_gzip_copy(self):
        import gzip
        code, out = check_file(gzip.compress(json.dumps(self.res).encode(), mtime=0), 'r.json.gz')
        self.assertEqual(code, 0, out)

    def test_never_raises(self):
        """random damage anywhere in the file: always a list of reasons, never an exception"""
        rnd = random.Random(1)
        values = [None, True, -1, 0, 1e308, -1e308, 'x', '', [], {}, [1], {'a': 1}, 'A' * 1000, 2 ** 62]

        def nodes(v, path=()):
            yield path
            if isinstance(v, dict):
                for k, x in v.items():
                    yield from nodes(x, path + (k,))
            elif isinstance(v, list):
                for i, x in enumerate(v[:3]):
                    yield from nodes(x, path + (i,))
        paths = list(nodes(self.res))
        for _ in range(300):
            r = copy.deepcopy(self.res)
            p = rnd.choice(paths[1:])
            o = r
            for k in p[:-1]:
                o = o[k]
            o[p[-1]] = rnd.choice(values)
            make_hostile.rechecksum(r)
            errs = validate.validate(r, ROOT)
            self.assertIsInstance(errs, list)

    def test_private_patterns_spare_real_fields(self):
        for s in ('AMD Ryzen 7 7735U with Radeon Graphics', 'Intel(R) Xeon(R) Gold 6314U CPU @ 2.30GHz', '12th Gen Intel(R) Core(TM) i7-12650H',
                  'AMD Ryzen 9 7940HS w/ Radeon 780M Graphics', '1:2,1.5:2,0.5:1,0.75:1', '2026-11-25T04:07:00Z', '0x2b000603', '6.8.0-51',
                  'abseil.clang-O2.lowlevelhash', 'layouts disagree (2 equally large groups within 1 %, no majority: 1.000-1.008 and 1.050-1.051 '
                  'cycles per iteration)', 'Permission denied (errno 13)', '3.12.1', '0x00c1'):
            self.assertIsNone(validate.private(s), s)


if __name__ == '__main__':
    unittest.main()
