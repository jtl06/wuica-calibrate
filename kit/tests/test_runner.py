# SPDX-License-Identifier: MIT
"""The runner's safety rules, without hardware counters: the output directory (B1), the programs' arguments and environment (B2,
B3), the confirmation flow (nothing written before it, nothing after a no), the checksum list (S10), the result file's own check
(B3), the sampler's failure paths and buffer sizing (S9, level 2), and the private-data scrubbing."""
import builtins, errno, gzip, hashlib, io, json, os, shutil, subprocess, sys, tempfile, time, types, unittest
from unittest import mock

HERE = os.path.dirname(os.path.abspath(__file__))
KIT = os.path.dirname(HERE)
sys.path.insert(0, KIT)
import accept  # noqa: E402
import launch  # noqa: E402
import pmu  # noqa: E402
import runner  # noqa: E402


class Tmp(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.mkdtemp(prefix='wuica test ü ')  # a space and a non-ASCII character in every path
        self.addCleanup(shutil.rmtree, self.tmp, True)

    def p(self, *a):
        return os.path.join(self.tmp, *a)

    def write(self, rel, text='x'):
        os.makedirs(os.path.dirname(self.p(rel)), exist_ok=True)
        with open(self.p(rel), 'w') as f:
            f.write(text)


class OutputDirectory(Tmp):
    def test_refused(self):
        pkg = self.p('pkg')
        os.makedirs(pkg)
        for out in ('/', os.path.expanduser('~'), pkg, self.tmp):  # the root, a home, the package, a directory holding it
            with self.assertRaises(runner.Stop):
                runner.check_out(out, pkg, fresh=True)
        self.write('other/notes.txt')
        with self.assertRaises(runner.Stop):  # not empty and not the runner's
            runner.check_out(self.p('other'), pkg, fresh=False)
        os.makedirs(self.p('empty'))
        self.assertFalse(runner.check_out(self.p('empty'), pkg, fresh=False))
        self.assertFalse(runner.check_out(self.p('new'), pkg, fresh=True))

    def test_fresh_removes_only_the_runners_files(self):
        out = self.p('out')
        tok = runner.make_out(out, '0.1.0')
        self.write('out/work/run.json', json.dumps({'token': tok}))
        for rel in ( 'work/results/x.jsonl', 'results.json', 'results.json.gz', 'report.md', 'mine.txt'):
            self.write('out/' + rel)
        self.assertTrue(runner.check_out(out, self.p('pkg'), fresh=True))
        runner.fresh_out(out)
        self.assertEqual(sorted(os.listdir(out)), [runner.MARKER, 'mine.txt'])

    def test_fresh_refuses_an_unmarked_directory(self):
        self.write('scratch/work/mydata/file.txt', 'precious')
        self.write('scratch/report.md', 'keep')
        with self.assertRaises(runner.Stop):
            runner.fresh_out(self.p('scratch'))
        self.assertTrue(os.path.exists(self.p('scratch/work/mydata/file.txt')))

    def test_main_fresh_on_foreign_directory_deletes_nothing(self):
        """the review's B1: `--fresh --out scratch` on a directory the runner did not make"""
        self.write('scratch/work/mydata/file.txt', 'precious')
        self.write('scratch/report.md', 'keep')
        with fake_package(self.p('pkg'), counters=False):  # the review's machine stopped there: no terminal to ask
            with self.assertRaises(runner.Stop):
                runner.main(['--probes-only', '--fresh', '--out', self.p('scratch')])
        self.assertEqual(open(self.p('scratch/work/mydata/file.txt')).read(), 'precious')
        self.assertEqual(open(self.p('scratch/report.md')).read(), 'keep')


class Symlinks(Tmp):
    """D1 of the second review: the output directory and everything under it are never written through a link, and a directory
    of another user, one writable by everyone, or a planted marker is refused"""

    def victim(self, name='v'):
        self.write('victims/' + name, 'ORIGINAL')
        return self.p('victims', name)

    def intact(self, *victims):
        for v in victims:
            with open(v) as f:
                self.assertEqual(f.read(), 'ORIGINAL')

    def own(self, name='O'):
        """an output directory the runner made, with a run in it"""
        out = self.p(name)
        tok = runner.make_out(out, '0.1.0')
        runner.safe_dir(out, 'work')
        runner.write_file(os.path.join(out, 'work', 'run.json'), json.dumps({'token': tok}))
        return out

    def test_reviewer_repro_planted_temporaries(self):
        out = self.p('S')
        os.makedirs(out)
        open(os.path.join(out, runner.MARKER), 'w').close()  # a planted marker: no token
        a, b = self.victim('a'), self.victim('b')
        os.symlink(a, os.path.join(out, 'results.json.tmp'))
        os.symlink(b, os.path.join(out, 'report.md.tmp'))
        with self.assertRaises(runner.Stop):  # not the runner's directory (and not empty)
            runner.check_out(out, self.p('pkg'), fresh=False)
        out2 = self.own()  # in the runner's own directory a planted temporary is not used either
        os.symlink(a, os.path.join(out2, 'results.json.tmp'))
        runner.write_file(os.path.join(out2, 'results.json'), 'RESULT')
        self.intact(a, b)
        with open(os.path.join(out2, 'results.json')) as f:
            self.assertEqual(f.read(), 'RESULT')

    def test_linked_targets_are_replaced_not_written_through(self):
        out = self.own()
        vs = []
        for name in ('results.json', 'results.json.gz', 'report.md', 'work/freq/start.json'):
            v = self.victim(name.replace('/', '_'))
            vs.append(v)
            os.makedirs(os.path.dirname(os.path.join(out, name)), exist_ok=True)
            os.symlink(v, os.path.join(out, name))
            runner.write_file(os.path.join(out, name), 'NEW')
            self.assertFalse(os.path.islink(os.path.join(out, name)))
        h = self.victim('hard')
        os.link(h, os.path.join(out, 'report.md.hard'))
        os.replace(os.path.join(out, 'report.md.hard'), os.path.join(out, 'report.md'))
        runner.write_file(os.path.join(out, 'report.md'), 'NEW')  # a hard link to a victim: the entry is replaced
        self.intact(h, *vs)

    def test_linked_directories_and_logs_are_refused(self):
        out = self.own()
        os.makedirs(self.p('elsewhere'))
        for sub in ('stages', 'control', 'results'):
            os.symlink(self.p('elsewhere'), os.path.join(out, 'work', sub))
            with self.assertRaises(runner.Stop):
                runner.safe_dir(out, 'work', sub)
        v = self.victim('log')
        os.symlink(v, os.path.join(out, 'work', 'log.jsonl'))
        with self.assertRaises(runner.Stop):
            runner.open_append(os.path.join(out, 'work', 'log.jsonl'))
        h = self.victim('hardlog')
        os.unlink(os.path.join(out, 'work', 'log.jsonl'))
        os.link(h, os.path.join(out, 'work', 'log.jsonl'))
        with self.assertRaises(runner.Stop):  # a second link: appending would write into the victim
            runner.open_append(os.path.join(out, 'work', 'log.jsonl'))
        self.intact(v, h)
        os.makedirs(self.p('other'))
        os.symlink(self.p('other'), self.p('S2'))  # a linked output directory, and a linked work/
        with self.assertRaises(runner.Stop):
            runner.check_out(self.p('S2'), self.p('pkg'), fresh=False)
        out3 = self.own('O3')
        shutil.rmtree(os.path.join(out3, 'work'))
        os.symlink(self.p('other'), os.path.join(out3, 'work'))
        with self.assertRaises(runner.Stop):
            runner.safe_dir(out3, 'work')
        with self.assertRaises(runner.Stop):
            runner.check_out(out3, self.p('pkg'), fresh=True)
        self.assertEqual(os.listdir(self.p('other')), [])

    def test_planted_or_linked_marker(self):
        out = self.p('M')
        os.makedirs(out)
        v = self.victim('marker')
        os.symlink(v, os.path.join(out, runner.MARKER))
        self.assertIsNone(runner.marker_token(out))
        with self.assertRaises(runner.Stop):
            runner.check_out(out, self.p('pkg'), fresh=True)
        out2 = self.own()  # a marker whose token is not the run's
        with open(os.path.join(out2, 'work', 'run.json'), 'w') as f:
            json.dump({'token': '0' * 32}, f)
        self.write('O/work/mydata/f', 'precious')
        with self.assertRaises(runner.Stop):
            runner.fresh_out(out2)
        self.assertTrue(os.path.exists(os.path.join(out2, 'work', 'mydata', 'f')))
        self.intact(v)

    def test_fresh_never_follows_links(self):
        out = self.own()
        v = self.victim('kept')
        os.makedirs(self.p('keepdir'))
        self.write('keepdir/x', 'ORIGINAL')
        os.symlink(v, os.path.join(out, 'results.json'))
        os.symlink(self.p('keepdir'), os.path.join(out, 'work', 'linked'))
        runner.fresh_out(out)
        self.intact(v, self.p('keepdir', 'x'))
        self.assertEqual(sorted(os.listdir(out)), [runner.MARKER])

    def test_foreign_or_world_writable_directories(self):
        out = self.own()
        with mock.patch.object(runner.os, 'getuid', lambda: os.geteuid() + 1):
            with self.assertRaises(runner.Stop):
                runner.check_dir(out)
        os.chmod(out, 0o777)
        with self.assertRaises(runner.Stop):
            runner.check_out(out, self.p('pkg'), fresh=False)
        os.chmod(out, 0o755)
        shared = self.p('shared')
        os.makedirs(shared)
        os.chmod(shared, 0o777)  # writable by everyone, no sticky bit: someone could replace the output directory
        with self.assertRaises(runner.Stop):
            runner.check_out(os.path.join(shared, 'out'), self.p('pkg'), fresh=False)
        os.chmod(shared, 0o1777)  # with the sticky bit (like /tmp): allowed
        self.assertFalse(runner.check_out(os.path.join(shared, 'out'), self.p('pkg'), fresh=False))


class fake_package:
    """runner.Package, preflight and plan replaced: the flow up to the confirmation, on any machine"""

    def __init__(self, root, counters=True):
        self.root, self.counters = root, counters

    def __enter__(self):
        os.makedirs(self.root, exist_ok=True)
        root = self.root

        class P:
            def __init__(self, r, checked=True):
                self.root, self.checked, self.version = root, checked, '0.1.0'
                self.bins, self.loops, self.corpus = {}, {}, {'control': [], 'quick': []}

            def verify(self, rels):
                pass
        m = {'vendor': 'GenuineIntel', 'family': 6, 'model': 0x9A, 'stepping': 3, 'model_name': 'Test CPU', 'microcode': '0x1',
             'kernel': '6.8.0', 'arch': 'x86_64', 'logical_cpus': 4, 'isa_level': 'x86-64-v3', 'features': [], 'hybrid': None,
             'smt_active': '1', 'caches': {}, 'virtual_machine': False, 'perf_event_paranoid': '2', 'perf_event_max_sample_rate': '1000',
             'python': '3.12.0', 'isa_used': 'x86-64-v3', 'features_used': [],
             'measuring_cpu': {'index': 2, 'core_type': None, 'smt_siblings': 1, 'governor': None, 'boost': None}}
        env = {'load_average': [0.0, 0.0, 0.0], 'busy_at_start': {'0': 0.0}, 'sibling_cpus': [3], 'sampling': True, 'sampling_detail': {}}
        self.patches = [mock.patch.object(runner, 'Package', P),
                        mock.patch.object(runner, 'preflight', self.preflight(m, env)),
                        mock.patch.object(runner, 'plan', lambda args, pkg, eff: ([], [], [], []))]
        for p in self.patches:
            p.start()
        return self

    def preflight(self, m, env):
        def f(*args):
            if not self.counters:
                raise runner.Stop('the counters are not available')
            return m, set(), 2, env, [2], 8, 4.0
        return f

    def __exit__(self, *exc):
        for p in self.patches:
            p.stop()
        return False


class Confirmation(Tmp):
    def run_main(self, answer, tty=True):
        out = self.p('results')
        stdin = mock.Mock(isatty=lambda: tty)

        def ask(prompt):
            if isinstance(answer, BaseException):
                raise answer
            return answer
        with fake_package(self.p('pkg')), mock.patch.object(sys, 'stdin', stdin), mock.patch.object(builtins, 'input', ask), \
                mock.patch.object(sys, 'stdout', io.StringIO()):
            try:
                code = runner.main(['--quick', '--out', out])
            except runner.Stop as e:
                code = ('stop', str(e))
        return code, out

    def test_declined_or_no_answer_writes_nothing(self):
        for answer in ('n', '', EOFError()):
            code, out = self.run_main(answer)
            self.assertEqual(code, 1)
            self.assertFalse(os.path.exists(out))

    def test_ctrl_c_at_the_prompt_writes_nothing(self):
        with self.assertRaises(KeyboardInterrupt):
            self.run_main(KeyboardInterrupt())
        self.assertFalse(os.path.exists(self.p('results')))

    def test_no_terminal_writes_nothing(self):
        code, out = self.run_main('y', tty=False)
        self.assertEqual(code[0], 'stop')
        self.assertFalse(os.path.exists(out))


class Environment(Tmp):
    HOSTILE = {'RL_LAUNCH': '/tmp/evil.sh', 'RL_PAIRS': '0.5:1,0.75:1', 'RL_KERNELS': 'x', 'RL_ROOT': '/tmp', 'RL_MEAS': 'x',
               'WUICA_KIT_SIMULATE': 'bogus', 'LD_PRELOAD': '/tmp/evil.so', 'PYTHONPATH': '/tmp', 'PROBE_EV': '0x1234'}

    def test_launcher_bytes(self):
        """the binary's argv and envp decide the stack layout: exactly these, wherever the package is"""
        d, av = launch.argv_for(self.p('pkg', 'bin', 'zstd.gcc-O2'), ['4', 'meas', 'k1', 'k2'])
        self.assertEqual((d, av), (self.p('pkg', 'bin'), ['./zstd.gcc-O2', '0004', 'meas', 'k1', 'k2']))
        e = launch.env_for(1040, accept.PAIRS)
        self.assertEqual(list(e.items()), [('LC_ALL', 'C'), ('RL_PAIRS', accept.PAIRS), ('RL_LAYOUT', 'x' * 1040)])

    def test_commands_ignore_the_callers_environment(self):
        run = types.SimpleNamespace(pkg=types.SimpleNamespace(root=self.p('pkg')))
        with mock.patch.dict(os.environ, self.HOSTILE):
            argv, env, d, fixed = runner.bin_argv(run, 'zstd.gcc-O2', 4, ['k1'], 2080)
            self.assertEqual((argv, d, fixed), (['./zstd.gcc-O2', '0004', 'meas', 'k1'], self.p('pkg', 'bin'), True))
            self.assertEqual(list(env.items()), [('LC_ALL', 'C'), ('RL_PAIRS', accept.PAIRS), ('RL_LAYOUT', 'x' * 2080)])
            self.assertEqual((argv, env), (launch.argv_for(self.p('pkg', 'bin', 'zstd.gcc-O2'), ['4', 'meas', 'k1'])[1], launch.env_for(2080, accept.PAIRS)))
            argv, env, d, fixed = runner.bin_argv(run, 'zstd.gcc-O2', 4, ['k1'], None)
            self.assertEqual((argv, d, fixed), ([self.p('pkg', 'bin', 'zstd.gcc-O2'), '4', 'meas'], None, False))
            self.assertEqual(env, {'LC_ALL': 'C', 'RL_PAIRS': accept.PAIRS})

    def test_a_child_sees_only_the_given_environment(self):
        r = runner.Run.__new__(runner.Run)
        r.stage, r.children = None, set()
        with mock.patch.dict(os.environ, self.HOSTILE):
            rc, out, err = r.run(['/usr/bin/env'], runner.child_env(RL_PAIRS=accept.PAIRS))
        self.assertEqual(rc, 0)
        self.assertEqual(sorted(out.split()), sorted(['LC_ALL=C', 'RL_PAIRS=' + accept.PAIRS]))


class Measuring(Tmp):
    """measure_bins end to end with a stand-in harness (a shell script printing one harness line): the line lands in
    work/results/SUB/BIN.jsonl, nothing is written into the package"""

    def setUp(self):
        super().setUp()
        line = json.dumps({'name': 'k1', 'sym': 's', 'k': 4, **{p: {'n1': 8, 'n2': 16, 'dcyc': [80.0] * 7, 'cyc1': 1.0, 'dins': 80.0,
                                                                    'ins1': 1.0, 'dmiss': 0.0, 'miss1': 0.0} for p in 'ABCD'}})
        self.write('pkg/bin/fake.x', "#!/bin/sh\necho '%s'\n" % line)
        os.chmod(self.p('pkg', 'bin', 'fake.x'), 0o755)
        out = self.p('out')
        runner.make_out(out, '0.1.0')
        runner.safe_dir(out, 'work')
        self.run_ = runner.Run.__new__(runner.Run)
        self.run_.pkg = types.SimpleNamespace(root=self.p('pkg'), bins={'fake.x': [{'kernel': 'k1'}]})
        self.run_.work, self.run_.stage, self.run_.children, self.run_.quiet = os.path.join(out, 'work'), None, set(), True
        self.run_.logf, self.run_.pending, self.run_.names, self.run_.t0 = None, [], [], time.time()

    def check(self, sub, pad):
        with mock.patch.object(sys, 'stdout', io.StringIO()):
            runner.measure_bins(self.run_, ['fake.x'], sub, 2, 'test', pad=pad, kernels={'fake.x': ['k1']})
        self.assertEqual(sorted(os.listdir(self.p('pkg', 'bin'))), ['fake.x'])  # nothing written into the package
        self.assertEqual(json.loads(open(self.run_.path('results', sub, 'fake.x.jsonl')).read())['k'], 4)

    def test_benchmark_method(self):
        self.check('meas', None)

    @unittest.skipUnless(sys.platform.startswith('linux'), 'personality() is Linux only')
    def test_fixed_layout(self):
        self.check('meas_p0', 0)


class ResultCheck(Tmp):
    def test_invalid_result_is_not_offered(self):
        out = self.p('out')
        os.makedirs(os.path.join(out, 'work'))
        r = runner.Run.__new__(runner.Run)
        r.out, r.work, r.logf, r.pending, r.names, r.t0 = out, os.path.join(out, 'work'), None, [], [], time.time()
        r.pkg = types.SimpleNamespace(root=os.path.dirname(KIT))
        import validate
        with mock.patch.object(validate, 'validate', lambda res, package=None: ['run.pairs: not the size pairs of this package']), \
                mock.patch.object(sys, 'stdout', io.StringIO()) as so:
            code = runner.finish(r, {'format': runner.FORMAT}, out, 'out')
        self.assertEqual(code, 3)
        self.assertIn('Do not send this result', so.getvalue())
        self.assertFalse(os.path.exists(os.path.join(out, 'results.json')) or os.path.exists(os.path.join(out, 'results.json.gz')))
        self.assertTrue(os.path.exists(os.path.join(out, 'work', 'results-INVALID.json')))


class Checksums(Tmp):
    def test_refused_without_or_with_wrong_sums(self):
        self.write('pkg/kit/a.py', 'print(1)')
        self.write('pkg/bin/b', 'binary')
        root = self.p('pkg')
        with self.assertRaises(runner.Stop):  # no SHA256SUMS
            runner.Package(root)
        h = lambda rel: hashlib.sha256(open(os.path.join(root, rel), 'rb').read()).hexdigest()
        self.write('pkg/SHA256SUMS', '%s  kit/a.py\n' % h('kit/a.py'))
        sums = runner.load_sums(root)
        runner.check_files(root, sums, ['kit/a.py'], '0.1.0')
        with self.assertRaises(runner.Stop):  # not listed
            runner.check_files(root, sums, ['bin/b'], '0.1.0')
        self.write('pkg/kit/a.py', 'print(2)')
        with self.assertRaises(runner.Stop):  # changed
            runner.check_files(root, sums, ['kit/a.py'], '0.1.0')

    def test_full_run_checks_every_binary(self):
        pkg = types.SimpleNamespace(root=self.p('pkg'), sums={'bin/a.x': '0', 'bin/b.x': '0', 'kit/runner.py': '0'},
                                    loops={'c.x.k': {'bin': 'c.x'}})
        self.write('pkg/bin/a.x'); self.write('pkg/bin/extra.x')
        self.assertEqual(runner.integrity_set(pkg, ['a.x'], [], 'quick'), ['bin/a.x'])
        self.assertEqual(runner.integrity_set(pkg, ['a.x'], ['c.x.k'], 'full'), ['bin/a.x', 'bin/b.x', 'bin/c.x', 'bin/extra.x'])

    def test_own_files_cover_what_runs(self):
        names = {os.path.basename(f) for f in runner.OWN_FILES}
        for f in ('runner.py', 'accept.py', 'events.py', 'launch.py', 'pmu.py', 'quality.py', 'report.py', 'validate.py', 'run.sh', 'probe'):
            self.assertIn(f, names)


class Sampler(Tmp):
    def child_ran(self, patch):
        marker = self.p('ran')
        with mock.patch.object(pmu, 'open_event', patch):
            with self.assertRaises(OSError):
                pmu.sample(['/bin/sh', '-c', 'echo > "%s"' % marker], 50003, 8)
        time.sleep(0.2)
        with self.assertRaises(ChildProcessError):  # the child was waited for
            os.waitpid(-1, os.WNOHANG)
        return os.path.exists(marker)

    def test_failed_open_runs_nothing(self):
        self.assertFalse(self.child_ran(lambda *a, **k: (-1, errno.EACCES)))

    def test_failed_mmap_runs_nothing(self):
        self.assertFalse(self.child_ran(lambda *a, **k: (os.open(os.devnull, os.O_RDONLY), 0)))

    def test_list_with_unusual_paths(self):
        bindir = self.p('bin dir', "it's \"q\" ü")
        lf = self.p('list.json')
        with open(lf, 'w') as f:
            json.dump([['zstd.gcc-O2', 'k1', 4096, 4196], ['../escape', 'k', 0, 1]], f)
        seen = []

        def fake(argv, period, pages, env=None):
            seen.append(argv)
            return {4100: 9, 9000: 1}, 0, 0
        with mock.patch.object(pmu, 'sample', fake), mock.patch.object(pmu.signal, 'signal', lambda *a: None):
            pmu.cmd_sample('3', lf, self.tmp, '0.5', '50003', '8', bindir)
        self.assertEqual(seen, [[os.path.join(bindir, 'zstd.gcc-O2'), '3', 'spin', 'k1', '0.5']])  # a name with a separator is skipped
        with open(self.p('zstd.gcc-O2.k1.json')) as f:
            self.assertEqual(json.load(f)['share'], 0.9)
        with open(lf) as f:
            self.assertNotIn(self.tmp, f.read())  # the list holds names, no paths

    def test_buffer_sizing(self):
        """every simultaneous sample buffer (1 + data pages) fits the documented allowance: perf_event_mlock_kb per user (counted
        once, not per CPU) plus RLIMIT_MEMLOCK per process; data pages a power of two, at most 64, as large as fits"""
        for mlock_kb in (0, 64, 516, 2048):
            for rlimit in (0, 64 << 10, 8 << 20):
                for workers in range(1, 9):
                    p = pmu.buffer_pages(workers, mlock_kb, rlimit, 4096)
                    allow = mlock_kb // 4 + workers * (rlimit // 4096)
                    if p:
                        self.assertEqual(p & (p - 1), 0)
                        self.assertLessEqual(p, pmu.MAX_PAGES)
                        self.assertLessEqual(workers * (p + 1), allow + workers)  # integer division per worker
                        self.assertLessEqual(p + 1, mlock_kb // 4 // workers + rlimit // 4096)
                    if p < pmu.MAX_PAGES:
                        self.assertGreater(2 * p + 1, mlock_kb // 4 // workers + rlimit // 4096)
        self.assertEqual([pmu.buffer_pages(w, 516, 0, 4096) for w in (1, 2, 4, 8)], [64, 32, 16, 8])
        self.assertEqual(pmu.buffer_pages(8, 0, 0, 4096), 0)


class NoUserLookups(unittest.TestCase):
    def test_homes_does_not_enumerate_users(self):
        import pwd
        def boom():
            raise AssertionError('pwd.getpwall called')
        with mock.patch.object(pwd, 'getpwall', boom):
            self.assertIn(os.path.realpath(os.path.expanduser('~')), runner.homes())
        self.assertTrue(runner.HOME_LIKE.match('/home/someone') and runner.HOME_LIKE.match('/Users/x/') and runner.HOME_LIKE.match('/root'))
        self.assertFalse(runner.HOME_LIKE.match('/home/someone/results'))


class Scrubbing(unittest.TestCase):
    def test_paths_and_names(self):
        r = runner.Run.__new__(runner.Run)
        r.names = ['alice', 'box1']
        s = r.scrub('opened /home/alice/x y, ./bin/a and ~/f by alice on box1 (2/4 layouts)\x1b[31m')
        self.assertEqual(s, 'opened <path> y, <path> and <path> by <name> on <name> (2/4 layouts)?[31m')

    def test_kernel_version(self):
        for rel, want in (('6.8.0-51-generic', '6.8.0-51'), ('6.12.1-arch1-1', '6.12.1'), ('6.11.4-301.fc41.x86_64', '6.11.4-301'),
                          ('5.15.0-1-alice-laptop', '5.15.0-1'), ('odd', '0.0')):
            self.assertEqual(runner.kernel_version(rel), want)

    def test_compressed_copy_is_reproducible(self):
        data = runner.compact({'format': runner.FORMAT, 'x': [1, 2.5]})
        a, b = runner.gz(data), runner.gz(data)
        self.assertEqual(a, b)
        self.assertEqual(gzip.decompress(a), data)
        self.assertEqual(a[4:8], b'\0\0\0\0')  # no time
        self.assertEqual(json.loads(data), {'format': runner.FORMAT, 'x': [1, 2.5]})


if __name__ == '__main__':
    unittest.main()
