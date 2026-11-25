# SPDX-License-Identifier: MIT
"""The report: every string from a result file is inert in the Markdown and the text form (B4); the probe readings state only
what the curves support (S6); the model ranking and the misses use one loop set (S7); the notes do not overclaim (S8, S14)."""
import contextlib, copy, io, json, os, re, sys, tempfile, unittest

KIT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, KIT)
import report  # noqa: E402

ROOT = os.path.dirname(KIT)
FIX = os.path.join(KIT, 'tests', 'fixtures', 'quick-dev.json')
HOSTILE = 'X | y\n\n# Pwned @jtl06 #12\n<img src="https://example.invalid/t.png"> [click](https://example.invalid) www.example.invalid \x1b[31mRED\x1b[0m\x07`'


def outside_code(md):
    return re.sub(r'`[^`\n]*`', '', md)


class Escaping(unittest.TestCase):
    def test_strings_are_inert(self):
        self.assertEqual(report.code(HOSTILE).count('`'), 2)
        self.assertNotIn('\n', report.code(HOSTILE))
        self.assertNotIn('\x1b', report.code(HOSTILE))
        cell = report.code('a|b', cell=True)
        self.assertEqual(cell, '`a\\|b`')
        e = report.esc('<b>@x #1 [l](u) *y*')
        self.assertNotRegex(e, r'(?<!\\)[<>@#\[\]*]')

    @unittest.skipUnless(os.path.exists(os.path.join(ROOT, 'data', 'corpus.json')), 'data/corpus.json not found')
    def test_hostile_file_report(self):
        """the review's inject.json, given to build() directly (validate.py rejects it before a report is made)"""
        res = json.load(open(FIX))
        for k in ('model_name', 'kernel', 'microcode', 'vendor'):
            res['machine'][k] = HOSTILE
        res['machine']['measuring_cpu']['governor'] = HOSTILE
        res['machine']['caches'] = {HOSTILE: HOSTILE}
        res['skipped'].append({'unit': HOSTILE, 'reason': HOSTILE, 'loops': 1})
        res['package']['version'] = HOSTILE
        for k in ('mode', 'method'):
            res['run'][k] = HOSTILE
        res['machine'].update(isa_level=HOSTILE, isa_used=HOSTILE)
        res['machine']['measuring_cpu'].update(boost=HOSTILE, core_type=HOSTILE)
        res['quality']['verdict'] = HOSTILE
        md = report.build(res, ROOT)
        rest = outside_code(md)
        for bad in ('Pwned', '@jtl06', '<img', 'example.invalid', '\x1b', '\x07', '](', '<script'):
            self.assertNotIn(bad, rest)
        self.assertFalse(any(l.startswith('# ') for l in md.split('\n')[1:]))
        pipes = lambda l: len(re.findall(r'(?<!\\)\|', l))
        lines = md.split('\n')
        for i, l in enumerate(lines):  # every row of a table has as many cells as its header
            if l.startswith('|') and i and lines[i - 1].startswith('|'):
                self.assertEqual(pipes(l), pipes(lines[i - 1]), l)
        txt = report.to_text(md)
        self.assertIsNone(re.search(r'[\x00-\x09\x0b-\x1f\x7f]', txt))

    @unittest.skipUnless(os.path.exists(os.path.join(ROOT, 'data', 'corpus.json')), 'data/corpus.json not found')
    def test_invalid_file_gets_no_report(self):
        res = json.load(open(FIX))
        res['machine']['model_name'] = HOSTILE
        with tempfile.TemporaryDirectory() as d:
            p = os.path.join(d, 'r.json')
            json.dump(res, open(p, 'w'))
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                code = report.main([p, '--package', ROOT])
        self.assertEqual(code, 1)
        self.assertIn('No report', out.getvalue())
        self.assertNotIn('Pwned', out.getvalue())


def probes(rows):
    """a result-file probe list from {name: cyc}"""
    return [{'name': n, 'cyc': c, 'ins': 1.0, 'ev': {}} for n, c in rows.items()]


def curve(family, step, values):
    return {'%s_%03d' % (family, i * step): v for i, v in enumerate(values)}


PK = {'probes': {}}
for fam, step, n in (('win_rob_c40', 16, 41), ('win_rob_c20', 16, 41), ('win_vec', 8, 45)):
    for i in range(n):
        name = '%s_%03d' % (fam, i * step)
        PK['probes'][name] = {'name': name, 'family': fam, 'isa': 'base', 'param': i * step}


class ProbeReadings(unittest.TestCase):
    def read(self, rows, family='win_rob_cX', chain=40):
        res = {'probes': probes(rows)}
        return report.window_text(res, PK, family, 'Reorder buffer', chain, 'instructions in flight')

    def test_forty_long_chain_is_read(self):
        rows = curve('win_rob_c40', 16, [100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 130, 160])
        t = self.read(rows)
        self.assertIn('the slowdown starts at about 264 instructions in flight', t)
        self.assertNotIn('at least', t)

    def test_twenty_long_chain_is_a_lower_bound(self):
        rows = curve('win_rob_c40', 16, [100, 110, 120, 130])
        rows.update(curve('win_rob_c20', 16, [50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 70, 90]))
        t = self.read(rows)
        self.assertIn('at least 180', t)
        self.assertIn('lower bound', t)

    def test_no_flat_start_is_not_readable(self):
        rows = curve('win_rob_c40', 16, [100, 110, 120, 130])
        rows.update(curve('win_rob_c20', 16, [50, 55, 60, 65]))
        self.assertIn('not readable', self.read(rows))
        self.assertIn('not readable', report.window_text({'probes': probes(curve('win_vec', 8, [60, 66, 72, 78, 80]))}, PK, 'win_vec', 'VRF', 30, 'x'))

    def test_impossible_values_are_left_out(self):
        rows = curve('win_rob_c40', 16, [100, 100, 100, 100, 100, 100])
        rows['win_rob_c40_016'] = 0.5
        self.assertNotIn('0.5', self.read(rows))
        res = {'probes': probes({'tfwd_1': 0.97, 'tfwd_2': 0.995})}  # more than 1 % below one cycle: impossible; within 1 %: kept
        self.assertIsNone(report.cyc(res, 'tfwd_1'))
        self.assertEqual(report.cyc(res, 'tfwd_2'), 0.995)


class ModelSets(unittest.TestCase):
    """docs/METHOD.md, "Which model predicts this CPU best": a model is ranked when it covers at least 80 % of the corpus loops this
    CPU can run (decided by its instruction sets alone); the ranked models are compared on the accepted loops they all can score;
    fewer than two of them, or a common set under half of the accepted loops: every model on its own loops"""

    def test_membership_does_not_depend_on_the_accepted_loops(self):
        cover = {'ICX': 1.0, 'ZEN3': 0.93, 'HSW': 0.93, 'SNB': 0.57, 'IVB': 0.57}
        full = {'ICX': set(range(100)), 'ZEN3': set(range(92)), 'HSW': set(range(92)), 'SNB': set(range(55)), 'IVB': set(range(55))}
        quick = {a: {i for i in v if i % 3 == 0 and i < 86} | ({90, 99} if a == 'ICX' else set()) for a, v in full.items()}  # 88 % here
        rf, rq = report.choose_sets(100, full, cover), report.choose_sets(31, quick, cover)
        self.assertEqual((rf[0], rf[1]), (['HSW', 'ICX', 'ZEN3'], ['IVB', 'SNB']))
        self.assertEqual((rq[0], rq[1]), (rf[0], rf[1]))

    def test_fallbacks(self):
        one = {'A': 1.0, 'B': 0.5}
        self.assertIsNone(report.choose_sets(100, {'A': set(range(95)), 'B': set(range(50))}, one)[2])  # one model left
        six = {m: set(range(100)) - set(range(10 * k, 10 * k + 10)) for k, m in enumerate('ABCDEF')}  # together 40 % of the accepted
        self.assertIsNone(report.choose_sets(100, six, {m: 0.9 for m in six})[2])
        r = report.choose_sets(100, {'A': set(range(40)), 'B': set(range(40))}, {'A': 0.4, 'B': 0.4})
        self.assertEqual((r[0], r[1], r[2]), (['A', 'B'], [], None))

    def test_independent_check(self):
        """the rule recomputed from its statement in METHOD.md on random cases"""
        import random
        rnd = random.Random(3)
        for _ in range(500):
            n = rnd.randint(1, 60)
            own = {m: {i for i in range(n) if rnd.random() < rnd.choice((0.5, 0.95, 1.0))} for m in 'ABCDE'}
            cover = {m: rnd.choice((0.5, 0.79, 0.8, 0.93, 1.0)) for m in own}
            keep = [m for m in sorted(own) if cover[m] >= 0.8]
            com = set(range(n))
            for m in keep:
                com &= own[m]
            want = (keep, sorted(set(own) - set(keep)), com) if len(keep) >= 2 and len(com) >= 0.5 * n else (sorted(own), [], None)
            self.assertEqual(report.choose_sets(n, own, cover), want)

    @unittest.skipUnless(os.path.exists(os.path.join(ROOT, 'data', 'corpus.json')), 'data/corpus.json not found')
    def test_lab_cpus_zen4_and_no_avx2(self):
        """coverage on the real corpus: Zen 3+ and an AVX-512 CPU rank 13 models (SNB and IVB apart), a CPU without AVX2 all 15"""
        import events
        C = json.load(open(os.path.join(ROOT, 'data', 'corpus.json')))
        P = json.load(open(os.path.join(ROOT, 'data', 'predictions.json')))
        zen3 = set(json.load(open(FIX))['machine']['features_used'])
        avx512 = zen3 | events.L4 | {'avx512vbmi', 'avx512_vbmi2', 'avx512_vnni', 'avx512_bitalg', 'avx512_vpopcntdq', 'avx512ifma', 'avx512_bf16', 'gfni'}
        v2 = events.L2 | {'aes', 'pclmulqdq'}
        for eff, apart in ((zen3, ['IVB', 'SNB']), (avx512, ['IVB', 'SNB']), (v2, [])):
            cover = report.coverage(C, P, eff)
            self.assertEqual(sorted(a for a in cover if cover[a] < report.MIN_COVER), apart)


@unittest.skipUnless(os.path.exists(os.path.join(ROOT, 'data', 'corpus.json')), 'data/corpus.json not found')
class Sections(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.res = json.load(open(FIX))
        cls.md = report.build(cls.res, ROOT)

    def test_misses_use_the_ranking_loops(self):
        n = int(re.search(r'Best on the common loops \((\d+) loops', self.md).group(1))
        dev = int(re.search(r'\| development split, all \| (\d+) \|', self.md).group(1))
        ho = int(re.search(r'\| held out, all \\\(aggregate\\\) \| (\d+) \|', self.md).group(1))
        self.assertEqual(dev + ho, n)

    def test_quick_and_full_rank_the_same_models(self):
        r = copy.deepcopy(self.res)
        r['loops'] = [x for x in r['loops'] if hash(x['id']) % 3 == 0 or 'v4' in x['id']]  # a different set of accepted loops
        ranked = lambda md: re.findall(r'^\| ([A-Z0-9-]+) \| [0-9.]+ %', md[md.index('## Which model'):md.index('Best on')], re.M)
        self.assertEqual(sorted(ranked(self.md)), sorted(ranked(report.build(r, ROOT))))

    def test_snb_and_ivb_set_apart(self):
        self.assertIn('cannot run', self.md)
        apart = self.md[self.md.index('Models whose CPU cannot run'):self.md.index('Best on')]
        self.assertIn('| SNB |', apart)
        self.assertIn('| IVB |', apart)
        n = int(re.search(r'Best on the common loops \((\d+) loops', self.md).group(1))
        self.assertEqual(n, sum(1 for x in self.res['loops'] if x['status'] == 'accepted'))  # a Zen 3+ run: every other model covers all

    def test_notes(self):
        self.assertNotIn('nobody looked', self.md)
        self.assertNotIn('tested fairly', self.md)
        self.assertIn('convention', self.md)
        self.assertIn('What these checks cannot detect', self.md)
        best = re.search(r'\*\*([A-Z0-9-]+)\*\*', self.md).group(1)
        if best == 'ZEN3':  # the fixture's CPU is the Zen 3+ development machine
            self.assertIn('partly by construction', self.md)

    def test_probe_glitches_do_not_change_the_verdict(self):
        import quality
        corpus = json.load(open(os.path.join(ROOT, 'data', 'corpus.json')))
        r = copy.deepcopy(self.res)
        base = quality.assess(r, corpus)
        for p in r['probes'][:3]:
            p['cyc'] = 0.10  # the review's Alder Lake readings: 0.97, 0.96, 0.10
        q = quality.assess(r, corpus)
        self.assertEqual((q['verdict'], q['reasons']), (base['verdict'], base['reasons']))
        self.assertEqual(len(q['checks']['probes']['below_one_cycle']), 3)
        self.assertTrue(q['checks']['probes']['usable'])
        self.assertIn('3 of 360 readings were left out as impossible', report.build(r, ROOT))
        for p in r['probes'][:40]:
            p['cyc'] = 0.10
        q = quality.assess(r, corpus)
        self.assertEqual(q['verdict'], base['verdict'])
        self.assertFalse(q['checks']['probes']['usable'])
        self.assertIn('Probes not usable', report.build(r, ROOT))

    def test_unmeasured_loops_make_a_run_not_usable(self):
        """a run whose binaries gave no measurement (the 0.1.0 build that wrote them into the package) must not pass as usable"""
        import quality
        corpus = json.load(open(os.path.join(ROOT, 'data', 'corpus.json')))
        r = copy.deepcopy(self.res)
        for x in r['loops']:
            for k in ('cpi', 'pass', 'pair', 'pairs', 'layouts', 'range', 'layout_dependent', 'per_layout'):
                x.pop(k, None)
            x.update(pass1=None, pass2=None, status='rejected', reason='not measured', verify=None)
        q = quality.assess(r, corpus)
        self.assertEqual(q['verdict'], 'not usable')
        self.assertIn('were not measured', q['reasons'][0])

    def test_untested_event_codes_are_marked(self):
        r = copy.deepcopy(self.res)
        r['machine'].update(vendor='GenuineIntel', family=6, model=0x97)  # Alder Lake-S: Golden Cove codes, not tested
        r['run']['probe_events'] = {'issued': '0x01ae', 'executed': '0x01b1', 'retired_ops': '0x02c2'}
        for p in r['probes']:
            if p['name'].startswith(('me_g_', 'fus_')):
                p['ev'] = {'0x01ae': 12.0, '0x01b1': 12.0, '0x02c2': 9.0}
        md = report.build(r, ROOT)
        self.assertIn('were not tested on this CPU model', md)
        md = report.build(self.res, ROOT)  # the fixture's own CPU: tested
        self.assertNotIn('were not tested on this CPU model', md)


if __name__ == '__main__':
    unittest.main()
