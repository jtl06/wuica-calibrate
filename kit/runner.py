# SPDX-License-Identifier: MIT
"""wuica-calibrate, the runner: measures the corpus's hot loops and the pipeline probes on this machine, checks the run's quality,
and writes one result file (results.json, and results.json.gz to attach) and a report (report.md). Started by run.sh;
`run.sh --help` lists the options. Python 3 standard library only; no compiler, never root, nothing is sent anywhere.

Every program it starts (the corpus binaries, the probe binary, its own helpers launch.py and pmu.py) gets a fixed environment
built here, and its arguments as a list: nothing of the caller's environment reaches them, and no path is ever split at
spaces. The only environment variable the runner itself reads is WUICA_KIT_SIMULATE (paranoid, nopmu or diskfull: pretend that
condition, to test its message; any other value is ignored); run.sh reads PYTHON (the interpreter to use)."""
import argparse, collections, ctypes, errno, getpass, gzip, hashlib, io, json, os, platform, pwd, re, resource, secrets, shutil, signal
import socket, stat, subprocess, sys, time

KIT = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, KIT)
sys.dont_write_bytecode = True
import accept  # noqa: E402
import events  # noqa: E402
import launch  # noqa: E402
import pmu  # noqa: E402

NAME = 'wuica-calibrate'
REPO = 'https://github.com/jtl06/wuica-calibrate'
RUNNER_VERSION = next((open(p).read().strip() for p in (os.path.join(KIT, 'VERSION'), os.path.join(os.path.dirname(KIT), 'VERSION')) if os.path.exists(p)), 'development')
FORMAT = 'wuica-calibrate-results 0.1'
METHOD_FIXED, METHOD_BENCH = launch.METHOD, 'benchmark'
MIN_PYTHON = (3, 8)
MIN_FREE_MB = 200
MARKER = '.wuica-calibrate-output'  # written when the runner creates an output directory: --fresh empties only such a directory
BIN_TIMEOUT = 900  # seconds for one binary (a full binary takes about one second)

# instruction-set levels (as /proc/cpuinfo names the features)
L2, L3, L4 = events.L2, events.L3, events.L4
LEVELS = {'v1': set(), 'v2': L2, 'v3': L3, 'v4': L4}
LEVEL_NAME = {'v1': 'x86-64', 'v2': 'x86-64-v2', 'v3': 'x86-64-v3', 'v4': 'x86-64-v4'}
REPORTED_FEATURES = sorted(L4 | {'aes', 'pclmulqdq', 'sha_ni', 'vaes', 'vpclmulqdq', 'gfni', 'adx', 'rdrand', 'rdseed', 'avx_vnni',
                                 'avx512vbmi', 'avx512_vbmi2', 'avx512_vnni', 'avx512_bitalg', 'avx512_vpopcntdq', 'avx512ifma',
                                 'avx512_bf16', 'avx512_fp16', 'hypervisor'})
PROBE_ISA = {'base': set(), 'avx': {'avx'}, 'avx2': {'avx', 'avx2'}, 'fma': {'avx', 'fma'}}
# run time, measured in full runs on the development machines: one binary at one layout costs about 0.045 s plus 0.107 G cycles
# of the measuring core; the second pass adds 10-20 %; per probe, per verified loop (on one CPU), per control loop, in seconds;
# and the fixed part (preflight, clock readings, the result)
T_LAYOUT, CYC_LAYOUT, PASS2 = 0.045, 0.107e9, 1.15
T_BIN, T_VERIFY, T_PROBE, T_CONTROL, T_FIXED = 0.30, 0.55, 0.06, 0.05, 8
# files the runner itself runs or reads to decide: all must be listed in SHA256SUMS and match it
OWN_FILES = ['run.sh', 'kit/runner.py', 'kit/accept.py', 'kit/events.py', 'kit/launch.py', 'kit/pmu.py', 'kit/quality.py',
             'kit/report.py', 'kit/validate.py', 'kit/results.schema.json', 'kit/probes/probe', 'kit/probes/probes.json',
             'data/corpus.json', 'data/predictions.json', 'data/reference.json']


class Stop(Exception):
    """a condition that ends the run with a message (exit status 2)"""


class Interrupted(BaseException):
    """SIGTERM or SIGHUP: handled like Ctrl-C"""


def die(msg):
    raise Stop(msg)


def _signal(signum, frame):
    raise Interrupted(signum)


_LIBC = ctypes.CDLL(None, use_errno=True)
_PRCTL = getattr(_LIBC, 'prctl', None) if sys.platform.startswith('linux') else None


def die_with_parent():
    """in a child before exec: the kernel sends it SIGKILL when the runner dies (even by SIGKILL), so no measuring or sampling
    process outlives it (Linux prctl PR_SET_PDEATHSIG; elsewhere nothing)"""
    if _PRCTL:
        _PRCTL(1, signal.SIGKILL, 0, 0, 0)  # PR_SET_PDEATHSIG


def fixed_layout_child():
    """in the child before exec: dies with the runner, and starts the binary with address randomization off (launch.py's
    personality(ADDR_NO_RANDOMIZE); no privilege needed); on failure the child exits with status 126 without running it"""
    die_with_parent()
    cur = _LIBC.personality(0xffffffff)
    if cur == -1 or _LIBC.personality(cur | launch.ADDR_NO_RANDOMIZE) == -1:
        os._exit(126)


def child_env(**kw):
    """the whole environment of a program the runner starts"""
    e = {'LC_ALL': 'C'}
    e.update(kw)
    return e


# ------------------------------------------------------------------------------------------------------------ the machine
def read(path, default=None):
    try:
        with open(path) as f:
            return f.read().strip()
    except (OSError, UnicodeDecodeError):
        return default


def cpulist(s):
    out = []
    for part in (s or '').split(','):
        try:
            if '-' in part:
                a, b = part.split('-')
                out += range(int(a), int(b) + 1)
            elif part.strip():
                out.append(int(part))
        except ValueError:
            pass
    return out


def cpuinfo():
    info = {}
    for line in (read('/proc/cpuinfo', '') or '').split('\n'):
        if not line.strip():
            if info:
                break
            continue
        k, _, v = line.partition(':')
        info[k.strip()] = v.strip()
    return info, set(info.get('flags', '').split())


def stat_snapshot():
    """per-CPU (busy, total) jiffies from /proc/stat"""
    out = {}
    for line in (read('/proc/stat', '') or '').split('\n'):
        if line.startswith('cpu') and line[3:4].isdigit():
            f = line.split()
            v = [int(x) for x in f[1:]]
            idle = v[3] + (v[4] if len(v) > 4 else 0)
            out[int(f[0][3:])] = (sum(v[:8]) - idle, sum(v[:8]))
    return out


def busy_between(a, b):
    out = {}
    for c in b:
        if c in a:
            db, dt = b[c][0] - a[c][0], b[c][1] - a[c][1]
            out[c] = min(1.0, max(0.0, round(db / dt, 4))) if dt > 0 else 0.0
    return out


def siblings(c):
    return cpulist(read('/sys/devices/system/cpu/cpu%d/topology/thread_siblings_list' % c, str(c)))


def printable(s, keep=r'[ -~]'):
    """s with every character not matching `keep` (default: printable ASCII) replaced by '?'"""
    return re.sub('(?!%s).' % keep, '?', str(s), flags=re.S)


def kernel_version(release):
    """the kernel release reduced to its version numbers (a local version suffix can name a person or a machine)"""
    m = re.match(r'[0-9]{1,3}(?:\.[0-9]{1,4}){1,3}(?:-[0-9]{1,6}(?![0-9A-Za-z]))?', release or '')
    return m.group(0) if m else '0.0'


def machine_facts():
    info, flags = cpuinfo()
    online = cpulist(read('/sys/devices/system/cpu/online', '0'))
    pcores = cpulist(read('/sys/devices/cpu_core/cpus', ''))
    ecores = cpulist(read('/sys/devices/cpu_atom/cpus', ''))
    caches = {}
    for i in range(8):
        d = '/sys/devices/system/cpu/cpu%d/cache/index%d/' % (online[0] if online else 0, i)
        lvl, typ, size = read(d + 'level'), read(d + 'type'), read(d + 'size')
        if lvl and size and re.fullmatch(r'[1-4]', lvl) and re.fullmatch(r'[0-9]{1,8}[KMG]?', size):
            caches['L%s%s' % (lvl, {'Data': 'd', 'Instruction': 'i'}.get(typ, ''))] = size
    level = 'v1'
    for lv in ('v2', 'v3', 'v4'):
        if LEVELS[lv] <= flags:
            level = lv
    num = lambda k, hi: int(info[k]) if re.fullmatch(r'[0-9]{1,4}', info.get(k, '')) and int(info[k]) <= hi else None
    mc = info.get('microcode', '').lower()
    smt = read('/sys/devices/system/cpu/smt/active')
    par = read('/proc/sys/kernel/perf_event_paranoid')
    rate = read('/proc/sys/kernel/perf_event_max_sample_rate')
    vendor = info.get('vendor_id')
    m = collections.OrderedDict([
        ('vendor', vendor if vendor and re.fullmatch(r'[A-Za-z]{1,16}', vendor) else None),
        ('family', num('cpu family', 4095) or 0), ('model', num('model', 4095) or 0), ('stepping', num('stepping', 255)),
        ('model_name', re.sub(r'[^A-Za-z0-9 ()@.,/+_:-]', '?', ' '.join(info['model name'].split()))[:96] if 'model name' in info else None),
        ('microcode', mc if re.fullmatch(r'0x[0-9a-f]{1,16}', mc) else None),
        ('kernel', kernel_version(platform.release())), ('arch', platform.machine()), ('logical_cpus', max(1, len(online))),
        ('isa_level', LEVEL_NAME[level]), ('features', sorted(f for f in REPORTED_FEATURES if f in flags)),
        ('hybrid', {'p_logical': len(pcores), 'e_logical': len(ecores)} if pcores else None),
        ('smt_active', smt if smt in ('0', '1') else None),
        ('caches', caches),
        ('virtual_machine', 'hypervisor' in flags),
        ('perf_event_paranoid', par if par and re.fullmatch(r'-?[0-9]{1,2}', par) else None),
        ('perf_event_max_sample_rate', rate if rate and re.fullmatch(r'[0-9]{1,9}', rate) else None),
        ('python', platform.python_version()),
    ])
    return m, flags, level, online, pcores, ecores


def pick_cpu(online, pcores, busy):
    """a performance core, not on physical core 0 (interrupts, housekeeping), whose SMT siblings are idle; the lowest such"""
    cands = [c for c in (pcores or online) if c in online]
    core0 = set(siblings(0))
    good = [c for c in cands if c not in core0 and all(busy.get(s, 0) < 0.05 for s in siblings(c))]
    rest = [c for c in cands if c not in core0]
    return (good or rest or cands)[0]


def governor(c):
    g = read('/sys/devices/system/cpu/cpu%d/cpufreq/scaling_governor' % c)
    return g if g and re.fullmatch(r'[a-z0-9_-]{1,24}', g) else None


def boost():
    b = read('/sys/devices/system/cpu/cpufreq/boost')
    if b is not None:
        return 'on' if b == '1' else 'off'
    nt = read('/sys/devices/system/cpu/intel_pstate/no_turbo')
    if nt is not None:
        return 'off' if nt == '1' else 'on'
    return None


# -------------------------------------------------------------------------------------------------------- the package
def sha256_file(p):
    h = hashlib.sha256()
    with open(p, 'rb') as f:
        for blk in iter(lambda: f.read(1 << 20), b''):
            h.update(blk)
    return h.hexdigest()


class Package:
    def __init__(self, root, checked=True):
        self.root = root
        self.checked = checked
        self.version = read(os.path.join(root, 'VERSION'), 'development')
        self.sums = {}
        if checked:
            if not os.path.exists(os.path.join(root, 'SHA256SUMS')):
                die('SHA256SUMS is missing from the package: the runner checks every file it runs against it and does not run without '
                    'it. Download the package again (and check the download: %s).' % archive_check(self.version))
            self.sums = load_sums(root)
            self.verify(OWN_FILES)
        self.corpus_path = os.path.join(root, 'data', 'corpus.json')
        if not os.path.exists(self.corpus_path):
            die('the corpus manifest data/corpus.json is missing: the package is incomplete; download it again')
        self.corpus = json.load(open(self.corpus_path))
        self.corpus_sha256 = sha256_file(self.corpus_path)
        self.loops = {x['id']: x for x in self.corpus['loops']}
        self.bins = collections.defaultdict(list)
        for x in self.corpus['loops']:
            self.bins[x['bin']].append(x)
        self.binreq = self.corpus.get('binaries', {})
        pp = os.path.join(root, 'data', 'predictions.json')
        if os.path.exists(pp) and json.load(open(pp)).get('corpus_sha256') != self.corpus_sha256:
            die('data/predictions.json was made for another corpus manifest: the package is inconsistent; download it again')
        self.probes_path = os.path.join(KIT, 'probes', 'probes.json')
        self.probes = json.load(open(self.probes_path))['probes']
        self.probes_sha256 = sha256_file(self.probes_path)
        self.probe_bin = os.path.join(KIT, 'probes', 'probe')

    def verify(self, rels):
        """stops the run unless every file in rels is listed in SHA256SUMS and matches it"""
        if self.checked:
            check_files(self.root, self.sums, rels, self.version)


def load_sums(root):
    sums = {}
    for line in open(os.path.join(root, 'SHA256SUMS'), encoding='utf-8', errors='replace'):
        h, _, p = line.rstrip('\n').partition('  ')
        if re.fullmatch(r'[0-9a-f]{64}', h) and p and not p.startswith(('/', '../')) and '/../' not in p:
            sums[p] = h
    return sums


def check_files(root, sums, rels, version):
    bad = []
    for rel in rels:
        p = os.path.join(root, rel)
        why = ('not listed in SHA256SUMS' if rel not in sums else 'missing' if not os.path.isfile(p)
               else 'different from SHA256SUMS' if sha256_file(p) != sums[rel] else None)
        if why:
            bad.append('%s (%s)' % (rel, why))
    if bad:
        die('%d package file%s did not pass the checksum check: %s%s.\nThe download is damaged or was changed: download the package '
            'again and check it (%s). Nothing was run.' % (len(bad), '' if len(bad) == 1 else 's', ', '.join(bad[:5]),
                                                           ', ...' if len(bad) > 5 else '', archive_check(version)))


def archive_check(version):
    return ('sha256sum wuica-calibrate-%s.tar.xz, and compare it with the sha256 on the release page %s/releases'
            % (version, REPO))


# ------------------------------------------------------------------------------------------------------------- the run
PATH_RX = re.compile(r'(?<![A-Za-z0-9_.-])(?:~|\.{1,2})?/[^\s\'"`<>|;,]*')


class Run:
    def __init__(self, args, pkg, out):
        self.args, self.pkg = args, pkg
        self.out = out
        self.work = os.path.join(out, 'work')
        self.t0 = time.time()
        self.logf = None
        self.pending = []  # log records before the log file exists
        self.names = [n for n in {socket.gethostname(), getpass.getuser()} if n and len(n) > 2]  # no name lookup: no network
        self.stage = None
        self.children = set()

    # paths, names and user data never reach the result file or the log
    def scrub(self, s):
        s = PATH_RX.sub('<path>', str(s))
        for a in sorted(self.names, key=len, reverse=True):
            s = s.replace(a, '<name>')
        return printable(s)[:500]

    def log(self, level, msg, **kw):
        rec = collections.OrderedDict([('t', round(time.time() - self.t0, 2)), ('level', level), ('msg', self.scrub(msg))])
        for k, v in kw.items():
            rec[k] = self.scrub(v)[:120] if isinstance(v, str) else v
        if self.logf:
            self.logf.write(json.dumps(rec) + '\n')
            self.logf.flush()
        else:
            self.pending.append(rec)
        if level in ('warning', 'error'):
            say('  %s: %s' % (level, rec['msg']))

    def open_log(self):
        self.logf = open_append(self.path('log.jsonl'))
        for rec in self.pending:
            self.logf.write(json.dumps(rec) + '\n')
        self.pending = []
        self.logf.flush()

    def path(self, *p):
        return os.path.join(self.work, *p)

    def write_atomic(self, path, data):
        write_file(path, data)

    def run(self, argv, env, cwd=None, fixed=False, timeout=BIN_TIMEOUT):
        """runs one program with a fixed environment (fixed: with address randomization off, as launch.py does, so that the
        same arguments and environment give the same stack in every run); returns (status, stdout, stderr). Its wall and CPU
        time count to the current stage (the measuring processes' share of their CPU, quality.py)."""
        r0, t0 = resource.getrusage(resource.RUSAGE_CHILDREN), time.time()
        p = subprocess.Popen(argv, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.PIPE, env=env, cwd=cwd,
                             preexec_fn=fixed_layout_child if fixed else die_with_parent)
        self.children.add(p)
        try:
            out, err = p.communicate(timeout=timeout)
        except subprocess.TimeoutExpired:
            p.kill()
            out, err = p.communicate()
            err += b'\n(stopped after %d s)' % timeout
        finally:
            if p.poll() is None:
                p.kill()
                p.wait()
            self.children.discard(p)
        r1, t1 = resource.getrusage(resource.RUSAGE_CHILDREN), time.time()
        if self.stage:
            self.stage.child_seconds += t1 - t0
            self.stage.child_cpu += (r1.ru_utime + r1.ru_stime) - (r0.ru_utime + r0.ru_stime)
        return p.returncode, out.decode('utf-8', 'replace'), err.decode('utf-8', 'replace')

    def kill_children(self):
        for p in list(self.children):
            try:
                p.terminate()
                p.wait(timeout=5)
            except (OSError, subprocess.TimeoutExpired):
                p.kill()
                p.wait()
        self.children.clear()


def say(s=''):
    print(s, flush=True)


def human(sec):
    sec = int(round(sec))
    return '%d min %02d s' % (sec // 60, sec % 60) if sec >= 60 else '%d s' % sec


def counters_message(detail, paranoid, vm):
    e = detail.get('errno')
    if e in (errno.EACCES, errno.EPERM):
        return ('The hardware counters are not available to ordinary users here (kernel.perf_event_paranoid = %s).\n'
                'The measurement counts its own processes\' user-mode cycles and instructions and samples their instructions, which\n'
                'needs kernel.perf_event_paranoid at 2 or lower. This runner never uses root. To allow it until the next reboot, run\n'
                'this yourself (it needs administrator rights):\n'
                '    sudo sysctl kernel.perf_event_paranoid=2\n'
                'and afterwards, to restore the previous setting:\n'
                '    sudo sysctl kernel.perf_event_paranoid=%s\n'
                'Then run ./run.sh again.' % (paranoid, paranoid if paranoid is not None else 4))
    if e in (errno.ENOENT, errno.EOPNOTSUPP, errno.ENODEV) or vm:
        return ('No hardware performance counters are available%s. The measurement needs the CPU\'s cycle and instruction\n'
                'counters: run it on bare metal, or in a virtual machine whose hypervisor exposes the performance-monitoring unit\n'
                '(a "vPMU"). Nothing was measured.' % (' (this looks like a virtual machine)' if vm else ''))
    return 'The hardware counters could not be used: %s. Nothing was measured.' % printable(json.dumps(detail))


def preflight(args):
    m, flags, level, online, pcores, ecores = machine_facts()
    if m['arch'] != 'x86_64':
        die('this package needs an x86-64 Linux machine (found %s)' % printable(m['arch']))
    eff = set(flags)
    if args.isa:
        if not LEVELS[args.isa] <= flags:
            die('--isa %s: this CPU does not support %s' % (args.isa, LEVEL_NAME[args.isa]))
        eff = flags & LEVELS[args.isa]  # pretend to be a CPU of exactly this level: no extension beyond it either
    ok, cdet = pmu.check_counting()
    sim = os.environ.get('WUICA_KIT_SIMULATE')
    if sim == 'paranoid':  # for testing the message only
        ok, cdet = False, {'errno': errno.EACCES, 'error': 'EACCES (simulated)'}
    if sim == 'nopmu':
        ok, cdet = False, {'errno': errno.ENOENT, 'error': 'ENOENT (simulated)'}
    if not ok:
        die(counters_message(cdet, m['perf_event_paranoid'], m['virtual_machine']))
    s1 = stat_snapshot()
    time.sleep(1.0)
    busy = busy_between(s1, stat_snapshot())
    if args.cpu is not None:
        cpu = args.cpu
        if cpu not in online:
            die('--cpu %d is not an online CPU (online: %s)' % (cpu, printable(read('/sys/devices/system/cpu/online'))))
        if ecores and cpu in ecores:
            die('--cpu %d is an efficiency core; the counters are opened on the performance cores (%s)' % (cpu, printable(read('/sys/devices/cpu_core/cpus'))))
    else:
        cpu = pick_cpu(online, pcores, busy)
    workers = verify_workers(cpu, online, pcores, busy)
    pages = pmu.buffer_pages(len(workers))
    while workers and not pages:
        workers.pop()
        pages = pmu.buffer_pages(len(workers))
    sok, sdet = pmu.check_sampling(pages or 1) if workers else (False, {'error': 'no buffer fits the locked-memory allowance'})
    if not sok:
        workers = []
    sib = [s for s in siblings(cpu) if s != cpu]
    load = [max(0.0, min(1e5, float(x))) for x in (read('/proc/loadavg', '0 0 0') or '0 0 0').split()[:3]]
    m['measuring_cpu'] = collections.OrderedDict([
        ('index', cpu), ('core_type', 'performance' if cpu in pcores else 'efficiency' if cpu in ecores else None),
        ('smt_siblings', min(8, len(sib))), ('governor', governor(cpu)), ('boost', boost())])
    m['isa_used'] = LEVEL_NAME[args.isa] if args.isa else m['isa_level']
    m['features_used'] = sorted(f for f in REPORTED_FEATURES if f in eff)
    sdet = {k: (v if k == 'errno' else re.sub(r'[^A-Za-z0-9 _():.,-]', ' ', str(v))[:120]) for k, v in sdet.items() if k in ('errno', 'error')}
    env = {'load_average': load, 'busy_at_start': {str(k): v for k, v in sorted(busy.items())}, 'sibling_cpus': sib[:8],
           'sampling': sok, 'sampling_detail': sdet}
    return m, eff, cpu, env, workers, pages, cdet.get('ghz') or 3.0


def needs(pkg, b, eff):
    """the CPU features binary b needs (events.binary_needs)"""
    return events.binary_needs(pkg.bins[b][0]['isa'], pkg.binreq.get(b, {}), eff)


def plan(args, pkg, eff):
    """the binaries, probes and control loops this run measures, and what is skipped and why"""
    skipped, bins = [], []
    names = [] if args.probes_only else sorted(pkg.bins)
    if args.quick:
        names = [b for b in names if b in set(pkg.corpus['quick'])]
    for b in names:
        missing = sorted(needs(pkg, b, eff) - eff)
        if missing:
            skipped.append((b, 'the CPU lacks %s' % ', '.join(missing), len(pkg.bins[b])))
        else:
            bins.append(b)
    probes = []
    if not args.loops_only:
        for p in pkg.probes:
            need = PROBE_ISA[p['isa']]
            if not need <= eff:
                skipped.append(('probe ' + p['name'], 'the CPU lacks %s' % ', '.join(sorted(need - eff)), 0))
                continue
            if args.quick and p['family'].startswith(('win_', 'rs_')):
                if p['param'] % (32 if p['family'].startswith('win_rob') else 16):
                    continue
            probes.append(p)
    controls = sorted(i for i in pkg.corpus['control'] if needs(pkg, pkg.loops[i]['bin'], eff) <= eff)  # also with --probes-only
    return bins, probes, controls, skipped


def integrity_set(pkg, bins, controls, mode):
    """the package files (relative paths) checked against SHA256SUMS before a run of this mode"""
    rels = {os.path.join('bin', b) for b in bins} | {os.path.join('bin', pkg.loops[i]['bin']) for i in controls}
    if mode in ('full', 'loops-only'):
        d = os.path.join(pkg.root, 'bin')
        rels |= {k for k in pkg.sums if k.startswith('bin/')} | ({'bin/' + f for f in os.listdir(d)} if os.path.isdir(d) else set())
    return sorted(rels)


def estimate(bins, probes, controls, pkg, workers, method, ghz):
    nloops = sum(len(pkg.bins[b]) for b in bins)
    if method == METHOD_FIXED:
        tl = len(bins) * len(accept.LAYOUT_PADS) * (T_LAYOUT + CYC_LAYOUT / (ghz * 1e9)) * PASS2
    else:
        tl = len(bins) * T_BIN * 1.25
    return tl + nloops * 0.9 * T_VERIFY / max(1, workers) + len(probes) * T_PROBE + 2 * len(controls) * T_CONTROL + T_FIXED


def verify_workers(cpu, online, pcores, busy):
    """CPUs for address verification (after measuring; it samples, so it may run in parallel): one per idle physical core"""
    seen, out = set(), []
    for c in [cpu] + [c for c in (pcores or online) if c != cpu]:
        core = tuple(siblings(c))
        if core in seen or busy.get(c, 0) > 0.2:
            continue
        seen.add(core)
        out.append(c)
    return out[:8]


# ------------------------------------------------------------------------------------------------- the output directory
# The output directory and everything under it must be real (no symbolic links are followed anywhere below it), owned by the user
# running this, and not writable by others; files are written through temporaries with unpredictable names (O_EXCL, O_NOFOLLOW)
# and renamed into place, which replaces a directory entry and never writes through it; appended files must be regular files
# with one link. The marker file holds a random token that the run's work/run.json repeats: a planted marker is not trusted.
def unsafe(path, why):
    die('%s %s: the runner does not write there (choose another --out DIR)' % (printable(path), why))


def check_dir(path):
    """a real directory owned by this user and not writable by others, or the run stops"""
    try:
        st = os.lstat(path)
    except FileNotFoundError:
        unsafe(path, 'is missing')
    if stat.S_ISLNK(st.st_mode):
        unsafe(path, 'is a symbolic link')
    if not stat.S_ISDIR(st.st_mode):
        unsafe(path, 'is not a directory')
    if st.st_uid != os.getuid():
        unsafe(path, 'belongs to another user')
    if st.st_mode & stat.S_IWOTH:
        unsafe(path, 'is writable by every user')
    return st


def check_parent(path):
    """the directory holding the output directory: one that others may write to without the sticky bit lets them replace it"""
    st = os.stat(os.path.dirname(os.path.abspath(path)) or '/')
    if st.st_mode & stat.S_IWOTH and not st.st_mode & stat.S_ISVTX:
        unsafe(os.path.dirname(os.path.abspath(path)), 'is writable by every user and has no sticky bit')


def safe_dir(*parts):
    """os.path.join(*parts), each component from the second on made if missing and checked (check_dir)"""
    path = parts[0]
    check_dir(path)
    for part in parts[1:]:
        path = os.path.join(path, part)
        try:
            os.mkdir(path, 0o755)
        except FileExistsError:
            pass
        check_dir(path)
    return path


def write_file(path, data):
    """writes path atomically in a checked directory, without following a symbolic link"""
    d = check_dir(os.path.dirname(path)) and os.path.dirname(path)
    tmp = os.path.join(d, '.%s.%s.tmp' % (os.path.basename(path), secrets.token_hex(8)))
    fd = os.open(tmp, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW, 0o644)
    try:
        with os.fdopen(fd, 'wb') as f:
            f.write(data if isinstance(data, bytes) else data.encode('utf-8'))
        os.replace(tmp, path)  # replaces the entry (a link or a file), never writes through it
    finally:
        if os.path.lexists(tmp):
            os.unlink(tmp)


def open_append(path):
    """a regular file with one link, owned by this user, opened for appending (created if missing), never through a link"""
    check_dir(os.path.dirname(path))
    try:
        fd = os.open(path, os.O_WRONLY | os.O_APPEND | os.O_CREAT | os.O_NOFOLLOW, 0o644)
    except OSError as e:
        if e.errno == errno.ELOOP:
            unsafe(path, 'is a symbolic link')
        raise
    st = os.fstat(fd)
    if not stat.S_ISREG(st.st_mode) or st.st_nlink != 1 or st.st_uid != os.getuid():
        os.close(fd)
        unsafe(path, 'is not a regular file of this user with a single link')
    return os.fdopen(fd, 'a')


def read_text(path):
    """a regular file's text, never through a symbolic link"""
    try:
        fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW)
    except OSError as e:
        if e.errno == errno.ELOOP:
            unsafe(path, 'is a symbolic link')
        raise
    with os.fdopen(fd, 'rb') as f:
        if not stat.S_ISREG(os.fstat(f.fileno()).st_mode):
            unsafe(path, 'is not a regular file')
        return f.read().decode('utf-8')


def homes():
    """this user's home directory (no other user is looked up)"""
    out = {os.path.realpath(os.path.expanduser('~'))}
    if os.environ.get('HOME'):
        out.add(os.path.realpath(os.environ['HOME']))
    return out


HOME_LIKE = re.compile(r'^/(home|Users|usr/home|var/home)/[^/]+/?$|^/root/?$')


def marker_token(out):
    """the token of the runner's marker file in out, or None (missing, a link, not ours, or not the runner's format)"""
    p = os.path.join(out, MARKER)
    try:
        st = os.lstat(p)
    except FileNotFoundError:
        return None
    if not stat.S_ISREG(st.st_mode) or st.st_uid != os.getuid() or st.st_nlink != 1:
        return None
    m = re.search(r'^token ([0-9a-f]{32})$', read_text(p), re.M)
    return m.group(1) if m else None


def run_token(out):
    """the token recorded in out/work/run.json, None if there is no run, False if work/ or run.json is not trustworthy"""
    w = os.path.join(out, 'work')
    if not os.path.lexists(w):
        return None
    st = os.lstat(w)
    if not stat.S_ISDIR(st.st_mode) or st.st_uid != os.getuid():
        return False
    rj = os.path.join(w, 'run.json')
    if not os.path.lexists(rj):
        return None
    try:
        return json.loads(read_text(rj)).get('token') or False
    except (Stop, ValueError, OSError):
        return False


def check_out(out, pkg_root, fresh):
    """refuses an output directory the runner must not write to or empty; returns whether it exists and is the runner's"""
    real = os.path.realpath(out)
    if real == '/' or real in homes() or HOME_LIKE.match(real):
        die('--out %s is %s: give a new directory for the results' % (printable(out), 'the root directory' if real == '/' else 'a home directory'))
    pr = os.path.realpath(pkg_root)
    if real == pr or pr.startswith(real + os.sep):
        die('--out must not be the package directory or a directory that holds it: give a new directory for the results')
    check_parent(out)
    if not os.path.lexists(out):
        return False
    check_dir(out)
    tok, rt = marker_token(out), run_token(out)
    mine = tok is not None and rt is not False and (rt is None or rt == tok)
    if not mine and os.listdir(out):
        die('%s already exists, is not empty and was not made by this runner: give a new directory with --out DIR' % printable(out))
    if fresh and not mine:
        return False  # an empty directory: nothing to discard
    return mine


def fresh_out(out):
    """--fresh, after the confirmation: removes what the runner wrote into its own output directory (and only that), never
    following a symbolic link"""
    check_dir(out)
    tok, rt = marker_token(out), run_token(out)
    if tok is None or rt is False or (rt is not None and rt != tok):
        die('%s was not made by this runner: --fresh empties only a directory the runner made' % printable(out))
    w = os.path.join(out, 'work')
    if os.path.lexists(w):
        check_dir(w)
        shutil.rmtree(w)  # removes links inside without following them
    for f in ('results.json', 'results.json.gz', 'report.md'):
        p = os.path.join(out, f)
        if os.path.lexists(p):
            os.unlink(p)  # a link itself, never its target


def make_out(out, version):
    """makes (or adopts an empty) output directory and writes the marker with a new token; returns the token"""
    if not os.path.lexists(out):
        os.makedirs(out, 0o755)
    check_dir(out)
    tok = marker_token(out)
    if tok is None:
        tok = secrets.token_hex(16)
        write_file(os.path.join(out, MARKER), 'This directory was made by wuica-calibrate %s for its results; `run.sh --fresh` empties only a '
                   'directory whose marker matches its run.\ntoken %s\n' % (version, tok))
    return tok


def free_mb(path):
    p = os.path.abspath(path)
    while not os.path.exists(p):
        p = os.path.dirname(p)
    return shutil.disk_usage(p).free / 1e6


# ------------------------------------------------------------------------------------------------------------- stages
def _no_constant(c):
    raise ValueError('not a number: ' + c)


def harness_lines(stdout, kernels):
    """the harness's JSON lines of the corpus kernels `kernels`, keyed by name (lines of other kernels are left out); None if
    the output is damaged"""
    out = {}
    for line in stdout.split('\n'):
        if not line.strip():
            continue
        try:
            m = json.loads(line, parse_constant=_no_constant)
        except ValueError:
            return None
        if not isinstance(m, dict) or not isinstance(m.get('name'), str):
            return None
        if m['name'] not in kernels:
            continue
        if not isinstance(m.get('k'), int) or not all(isinstance(m.get(k), dict) for k in 'ABCD'):
            return None
        out[m['name']] = m
    return out


def bin_argv(run, b, cpu, kernels, pad):
    """(argv, environment, directory, fixed): the command that measures binary b at stack layout pad (method fixed-layout: the
    arguments and environment of launch.py, started from the binary's directory with address randomization off) or as the
    benchmark does (pad None)"""
    exe = os.path.join(run.pkg.root, 'bin', b)
    if pad is None:
        return [exe, str(cpu), 'meas'], child_env(RL_PAIRS=accept.PAIRS), None, False
    d, av = launch.argv_for(exe, [str(cpu), 'meas'] + list(kernels))
    return av, launch.env_for(pad, accept.PAIRS), d, True


def measure_bins(run, bins, sub, cpu, label, pad=None, kernels=None):
    """each binary at one layout (or as the benchmark measured); results in work/results/SUB/BIN.jsonl, written only when the
    binary completed"""
    d = safe_dir(run.work, 'results', sub)
    todo = [b for b in bins if not (os.path.exists(os.path.join(d, b + '.jsonl')) and os.path.getsize(os.path.join(d, b + '.jsonl')))]
    if not todo:
        return
    say('%s: %d binaries%s' % (label, len(todo), ' (%d already done)' % (len(bins) - len(todo)) if len(todo) < len(bins) else ''))
    t1 = time.time()
    tty = sys.stdout.isatty()
    for i, b in enumerate(todo):
        want = kernels[b] if kernels else [x['kernel'] for x in run.pkg.bins[b]]
        argv, env, bindir, fixed = bin_argv(run, b, cpu, want, pad)
        rc, out, err = run.run(argv, env, cwd=bindir, fixed=fixed)
        lines = harness_lines(out, set(x['kernel'] for x in run.pkg.bins[b]))
        if rc == 0 and lines is not None:
            run.write_atomic(os.path.join(d, b + '.jsonl'), ''.join(json.dumps(lines[k]) + '\n' for k in want if k in lines) or '\n')
        else:
            run.log('error', 'binary %s did not complete (exit status %s): %s' % (b, rc, err.strip()[-300:]), unit=b, stage=sub[:24])
            if 'perf_event_open' in err:
                die('the counters stopped working during the run: %s' % run.scrub(err.strip()[-200:]))
        if tty:
            el = time.time() - t1
            sys.stdout.write('\r  %d/%d  %s elapsed, about %s left   ' % (i + 1, len(todo), human(el), human(el / (i + 1) * (len(todo) - i - 1))))
            sys.stdout.flush()
    if tty:
        sys.stdout.write('\n')


def load_meas(run, sub, b):
    f = run.path('results', sub, b + '.jsonl')
    out = {}
    if os.path.lexists(f):
        for line in read_text(f).split('\n'):
            if line.strip():
                m = json.loads(line)
                out[m['name']] = m
    return out


def strip_line(m):
    """a harness line as the result file keeps it: the name and symbol are the corpus manifest's (checked when read)"""
    return None if m is None else collections.OrderedDict((k, m[k]) for k in ('k', 'A', 'B', 'C', 'D'))


def needs_second(rec, first, method):
    """whether a loop gets a second pass: its first pass failed only by noise (the second-pass lines of other loops, which the
    benchmark method measures along with their binary, are not kept)"""
    if method == METHOD_FIXED:
        if not first or not any(first):
            return False
        v, why = accept.accept_layouts(rec, first)
    else:
        if not first:
            return False
        v, why = accept.check(rec, first)
    return v is None and accept.second_pass(why)


def subs(pas):
    return ['%s_p%d' % ('meas' if pas == 1 else 'meas2', p) for p in accept.LAYOUT_PADS]


def decide(run, bins):
    """the acceptance rules on every planned loop: {id: (value, reason, m1, m2)}; method fixed-layout: m1 and m2 are lists, one
    line per layout (accept.accept_fixed), method benchmark: one line each (accept.accept)"""
    res = {}
    if run.method == METHOD_FIXED:
        for b in bins:
            L1 = [load_meas(run, s, b) for s in subs(1)]
            L2 = [load_meas(run, s, b) for s in subs(2)]
            for x in run.pkg.bins[b]:
                a = [strip_line(l.get(x['kernel'])) for l in L1]
                b2 = [strip_line(l.get(x['kernel'])) for l in L2] if needs_second(x, a, METHOD_FIXED) else []
                b2 = b2 if any(b2) else None
                v, why = accept.accept_fixed(x, a, b2)
                res[x['id']] = (v, why, a if any(a) else None, b2)
        return res
    for b in bins:
        m1, m2 = load_meas(run, 'meas', b), load_meas(run, 'meas2', b)
        for x in run.pkg.bins[b]:
            a = strip_line(m1.get(x['kernel']))
            b2 = strip_line(m2.get(x['kernel'])) if needs_second(x, a, METHOD_BENCH) else None
            v, why = accept.accept(x, a, b2)
            res[x['id']] = (v, why, a, b2)
    return res


def run_controls(run, controls, cpu, name):
    f = run.path('control', name + '.jsonl')
    if os.path.lexists(f):
        return
    safe_dir(run.work, 'control')
    lines = []
    for i in controls:
        x = run.pkg.loops[i]
        argv, env, bindir, fixed = bin_argv(run, x['bin'], cpu, [x['kernel']], 0 if run.method == METHOD_FIXED else None)
        if run.method != METHOD_FIXED:
            argv.append(x['kernel'])
        rc, out, err = run.run(argv, env, cwd=bindir, fixed=fixed)
        got = harness_lines(out, {x['kernel']})
        if rc == 0 and got and x['kernel'] in got:
            m = strip_line(got[x['kernel']])
            m['id'] = i
            lines.append(json.dumps(m))
        else:
            run.log('warning', 'control loop %s failed: %s' % (i, err.strip()[-200:]), unit=i)
    run.write_atomic(f, '\n'.join(lines) + '\n')


def run_freq(run, cpu, name):
    f = run.path('freq', name + '.json')
    if os.path.lexists(f):
        return
    safe_dir(run.work, 'freq')
    run.run([run.pkg.probe_bin, str(cpu), 'freq', '0.3'], child_env())  # warm-up: let the governor raise the clock first
    rc, out, err = run.run([run.pkg.probe_bin, str(cpu), 'freq', '0.3'], child_env())
    try:
        r = json.loads(out)
        ok = rc == 0 and set(r) == {'cycles', 'seconds', 'cpu_seconds', 'ghz'}
    except ValueError:
        ok = False
    if ok:
        run.write_atomic(f, json.dumps(r) + '\n')
    else:
        run.log('warning', 'frequency check failed: %s' % err.strip()[-200:])


def run_probes(run, probes, cpu, evs):
    d = safe_dir(run.work, 'probes')
    fams = collections.OrderedDict()
    for p in probes:
        fams.setdefault(p['family'], []).append(p['name'])
    todo = [f for f in fams if not os.path.exists(os.path.join(d, f + '.jsonl'))]
    if not todo:
        return
    say('Probes: %d families, %d loops' % (len(todo), sum(len(fams[f]) for f in todo)))
    ev = ','.join(evs.values())
    for f in todo:
        rc, out, err = run.run([run.pkg.probe_bin, str(cpu), 'run'] + fams[f], child_env(PROBE_EV=ev))
        if rc != 0:
            run.log('error', 'probe family %s failed: %s' % (f, err.strip()[-200:]), unit=f)
            continue
        if err.strip():
            run.log('info', 'probe family %s: %s' % (f, err.strip()[-200:]), unit=f)
        good = []
        for line in out.split('\n'):
            try:
                p = json.loads(line) if line.strip() else None
            except ValueError:
                p = None
            if p and p.get('name') in fams[f] and all(isinstance(p.get(k), (int, float)) for k in ('cyc', 'ins')):
                good.append(json.dumps(p))
        run.write_atomic(os.path.join(d, f + '.jsonl'), '\n'.join(good) + '\n')


def run_verify(run, ids, workers, pages):
    d = safe_dir(run.work, 'verify')
    todo = [i for i in ids if not os.path.exists(os.path.join(d, '%s.%s.json' % (run.pkg.loops[i]['bin'], run.pkg.loops[i]['kernel'])))]
    if not todo:
        return
    say('Address verification: %d loops on %d CPUs' % (len(todo), len(workers)))
    procs, lists = [], []
    try:
        for j, c in enumerate(workers):
            part = todo[j::len(workers)]
            if not part:
                continue
            lf = run.path('verify', 'list.%d.json' % c)
            lists.append(lf)
            # binary names, not paths (the bin directory is an argument): a list left behind holds nothing private
            write_file(lf, json.dumps([[run.pkg.loops[i]['bin'], run.pkg.loops[i]['kernel'], run.pkg.loops[i]['address'],
                                        run.pkg.loops[i]['end']] for i in part]))
            p = subprocess.Popen([sys.executable, '-I', '-S', '-B', os.path.join(KIT, 'pmu.py'), 'sample', str(c), lf, d,
                                  str(accept.VERIFY_SECONDS), str(accept.VERIFY_PERIOD), str(pages), os.path.join(run.pkg.root, 'bin')],
                                 stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.PIPE, env=child_env(),
                                 preexec_fn=die_with_parent)
            procs.append(p)
            run.children.add(p)
        for p in procs:
            out, err = p.communicate()
            run.children.discard(p)
            if p.returncode:
                run.log('error', 'address verification worker failed: %s' % err.decode('utf-8', 'replace').strip()[-300:])
    finally:
        run.kill_children()
        for lf in lists:
            if os.path.lexists(lf):
                os.unlink(lf)
        for f in os.listdir(d):
            if f.endswith('.tmp'):
                os.unlink(os.path.join(d, f))


class Stage:
    """records each measuring stage's interference: busy share of every CPU, the measuring processes' context switches, wall
    time and CPU time (one record per segment, so a resumed stage keeps both)"""

    def __init__(self, run, name):
        self.run, self.name = run, name
        self.child_seconds = self.child_cpu = 0.0

    def __enter__(self):
        self.s0, self.t0, self.r0 = stat_snapshot(), time.time(), resource.getrusage(resource.RUSAGE_CHILDREN)
        self.run.stage = self
        return self

    def __exit__(self, *exc):
        self.run.stage = None
        r1 = resource.getrusage(resource.RUSAGE_CHILDREN)
        rec = collections.OrderedDict([
            ('stage', self.name), ('seconds', round(time.time() - self.t0, 2)), ('child_seconds', round(self.child_seconds, 3)),
            ('child_cpu_seconds', round(self.child_cpu, 3)),
            ('busy', {str(k): v for k, v in sorted(busy_between(self.s0, stat_snapshot()).items())}),
            ('involuntary_switches', r1.ru_nivcsw - self.r0.ru_nivcsw), ('voluntary_switches', r1.ru_nvcsw - self.r0.ru_nvcsw),
            ('complete', exc[0] is None)])
        if self.child_seconds > 0:
            safe_dir(self.run.work, 'stages')
            with open_append(self.run.path('stages', 'stages.jsonl')) as f:
                f.write(json.dumps(rec) + '\n')
        return False


# ----------------------------------------------------------------------------------------------------------- the result
def collect(run, machine, env, bins, probes, controls, skipped, evs, mode):
    pkg = run.pkg
    dec = decide(run, bins)
    loops = []
    for b in bins:
        for x in pkg.bins[b]:
            v, why, m1, m2 = dec[x['id']]
            vf = run.path('verify', '%s.%s.json' % (x['bin'], x['kernel']))
            ver = json.loads(read_text(vf)) if os.path.lexists(vf) else None
            if ver is not None and 'error' in ver:
                ver = {'error': re.sub(r'[^A-Za-z0-9 _():.,-]', ' ', run.scrub(ver['error']))[:150] or 'failed'}
            rec = collections.OrderedDict([('id', x['id']), ('pass1', m1), ('pass2', m2)])
            if v and ver is not None and 'share' in ver and not accept.verified(ver['share']):
                rec.update(status='rejected', reason='address verification: %.0f%% of samples in the loop' % (100 * ver['share']))
            elif v and (ver is None or 'share' not in ver):
                rec.update(status='unverified', reason='address verification not done' + (': ' + ver['error'] if ver and 'error' in ver else ''),
                           cpi=round(v['cpi'], 6), pass_=v['pass'], pair=v['pair'], pairs=v['pairs'])
            elif v:
                rec.update(status='accepted', reason=None, cpi=round(v['cpi'], 6), pass_=v['pass'], pair=v['pair'], pairs=v['pairs'])
            else:
                rec.update(status='rejected', reason=why)
            if 'pass_' in rec:
                rec['pass'] = rec.pop('pass_')
            if v and 'layouts' in v and rec['status'] != 'rejected':  # method fixed-layout: the layouts' agreement
                rec.update(layouts=v['layouts'], range=v['range'], layout_dependent=v['layout_dependent'], per_layout=v['per_layout'])
            rec['verify'] = ver
            loops.append(rec)
    pr = []
    for f in sorted(set(p['family'] for p in probes)):
        pf = run.path('probes', f + '.jsonl')
        if os.path.exists(pf):
            pr += [json.loads(l) for l in read_text(pf).split('\n') if l.strip()]
    ctl = {}
    for name in ('start', 'end'):
        f = run.path('control', name + '.jsonl')
        ctl[name] = [json.loads(l) for l in read_text(f).split('\n') if l.strip()] if os.path.lexists(f) else []
    freq = collections.OrderedDict()
    for name in ('start', 'after_loops', 'end'):
        f = run.path('freq', name + '.json')
        if os.path.lexists(f):
            freq[name] = json.loads(read_text(f))
    sf = run.path('stages', 'stages.jsonl')
    stages = [json.loads(l) for l in read_text(sf).split('\n') if l.strip()] if os.path.lexists(sf) else []
    lf = run.path('log.jsonl')
    log = [json.loads(l) for l in read_text(lf).split('\n') if l.strip()] if os.path.lexists(lf) else []
    meta = json.loads(read_text(run.path('run.json')))
    res = collections.OrderedDict([
        ('format', FORMAT),
        ('package', collections.OrderedDict([('version', pkg.version), ('runner', RUNNER_VERSION), ('corpus_sha256', pkg.corpus_sha256),
                                              ('probes_sha256', pkg.probes_sha256), ('files_checked', pkg.checked)])),
        ('run', collections.OrderedDict([('mode', mode), ('options', meta['options']), ('started_utc', meta['started_utc']),
                                         ('finished_utc', time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime())),
                                         ('segments', meta['segments']), ('pairs', accept.PAIRS), ('method', run.method),
                                         ('layouts', list(accept.LAYOUT_PADS) if run.method == METHOD_FIXED else None),
                                         ('verify', {'seconds': accept.VERIFY_SECONDS, 'period': accept.VERIFY_PERIOD, 'share': accept.VERIFY_SHARE}),
                                         ('probe_events', evs)])),
        ('machine', machine),
        ('environment', env),
        ('loops', loops),
        ('probes', pr),
        ('control', collections.OrderedDict([('loops', controls), ('start', ctl['start']), ('end', ctl['end'])])),
        ('frequency', freq),
        ('stages', stages),
        ('skipped', [collections.OrderedDict([('unit', u), ('reason', r), ('loops', n)]) for u, r, n in skipped]),
        ('log', log[-20000:]),
    ])
    import quality
    res['quality'] = quality.assess(res, pkg.corpus)
    res['checksum'] = checksum(res)
    return res


def checksum(res):
    body = {k: v for k, v in res.items() if k != 'checksum'}
    return hashlib.sha256(json.dumps(body, sort_keys=True, separators=(',', ':')).encode()).hexdigest()


def compact(res):
    """the result file's bytes: compact JSON, one top-level field per line"""
    return ('{\n' + ',\n'.join('%s:%s' % (json.dumps(k), json.dumps(v, separators=(',', ':'))) for k, v in res.items()) + '\n}\n').encode()


def gz(data):
    """gzip of data with no file name and time 0, so that the same result gives the same bytes"""
    b = io.BytesIO()
    with gzip.GzipFile(filename='', mode='wb', compresslevel=9, fileobj=b, mtime=0) as f:
        f.write(data)
    return b.getvalue()


# ------------------------------------------------------------------------------------------------------------ self-test
def self_test(args):
    """--self-test: the counter accesses of a run, with exactly the attributes kernel.perf_event_paranoid = 2 permits (user mode
    only, one task, no CPU-wide events, no tracepoints) and sample buffers sized for the locked-memory allowance; writes nothing"""
    m = machine_facts()[0]
    say('%s %s self-test: perf_event_paranoid %s' % (NAME, RUNNER_VERSION, m['perf_event_paranoid']))
    ok, det = pmu.check_counting()
    say('  counting (cycles, instructions; user mode, this process):  %s' % ('ok' if ok else 'FAILED %s' % printable(det)))
    online = cpulist(read('/sys/devices/system/cpu/online', '0'))
    pcores = cpulist(read('/sys/devices/cpu_core/cpus', ''))
    workers = verify_workers(args.cpu if args.cpu is not None else pick_cpu(online, pcores, {}), online, pcores, {})
    pages = pmu.buffer_pages(len(workers))
    total, per_proc = pmu.memlock_allowance()
    say('  locked-memory allowance: %d pages per user (perf_event_mlock_kb), %d per process (RLIMIT_MEMLOCK); %d sample buffers of 1+%d pages'
        % (total, per_proc, len(workers), pages))
    fds, bufs, err = [], [], None
    try:
        for _ in workers:
            fd, e = pmu.open_event(pmu.PERF_COUNT_HW_INSTRUCTIONS, period=accept.VERIFY_PERIOD, flags=pmu.F_DISABLED)
            if fd < 0:
                err = 'perf_event_open: %s' % errno.errorcode.get(e, e)
                break
            fds.append(fd)
            bufs.append(pmu.mmap.mmap(fd, (1 + pages) * pmu.mmap.PAGESIZE, pmu.mmap.MAP_SHARED, pmu.mmap.PROT_READ | pmu.mmap.PROT_WRITE))
    except OSError as e:
        err = 'mmap: %s' % errno.errorcode.get(e.errno, e.errno)
    finally:
        for b in bufs:
            b.close()
        for fd in fds:
            os.close(fd)
    say('  sampling (instructions every %d, user mode, %d buffers at once): %s' % (accept.VERIFY_PERIOD, len(workers), 'ok' if not err else 'FAILED ' + err))
    ok2 = False
    probe = os.path.join(KIT, 'probes', 'probe')
    root = os.path.dirname(KIT)
    if os.path.exists(os.path.join(root, 'SHA256SUMS')):
        check_files(root, load_sums(root), ['kit/probes/probe', 'kit/pmu.py'], RUNNER_VERSION)
    if os.path.exists(probe):
        try:
            ips, lost, rc = pmu.sample([probe, str(workers[0] if workers else 0), 'freq', '0.2'], accept.VERIFY_PERIOD, pages or 1)
            ok2 = rc == 0 and sum(ips.values()) > 0
            say('  sampling a child process (the probe binary for 0.2 s): %s (%d samples, %d lost)' % ('ok' if ok2 else 'FAILED', sum(ips.values()), lost))
        except OSError as e:
            say('  sampling a child process: FAILED %s' % printable(e))
        r = subprocess.run([probe, str(workers[0] if workers else 0), 'check'], stdout=subprocess.PIPE, stderr=subprocess.PIPE, env=child_env())
        ok3 = r.returncode == 0
        say('  the harness\'s own counters (probe binary, cycles and instructions in one group): %s' % (
            'ok' if ok3 else 'FAILED ' + printable(r.stdout.decode('utf-8', 'replace').strip()[:120])))
    else:
        ok3 = True
        say('  (no probe binary here: the child-process tests were skipped)')
    good = ok and not err and ok2 and ok3 and pages > 0
    say('Self-test %s.' % ('passed' if good else 'FAILED'))
    return 0 if good else 1


# ------------------------------------------------------------------------------------------------------------- main
def parse(argv):
    ap = argparse.ArgumentParser(prog='run.sh', description='wuica-calibrate: measure the real-loop corpus and the pipeline probes on '
                                 'this machine; write results.json (the file to send back) and report.md. Nothing is uploaded.')
    ap.add_argument('--version', action='version', version='%s %s' % (NAME, RUNNER_VERSION))
    ap.add_argument('--yes', action='store_true', help='do not ask for confirmation')
    g = ap.add_mutually_exclusive_group()
    g.add_argument('--quick', action='store_true', help='a stratified subset of the loops and coarser probes (about 2 minutes)')
    g.add_argument('--probes-only', action='store_true', help='only the pipeline probes')
    g.add_argument('--loops-only', action='store_true', help='only the corpus loops')
    g.add_argument('--self-test', action='store_true', help='check the counter accesses a run needs, with the attributes '
                   'kernel.perf_event_paranoid=2 permits; measures and writes nothing')
    ap.add_argument('--resume', action='store_true', help='continue an interrupted run in the same output directory')
    ap.add_argument('--fresh', action='store_true', help='discard an earlier run in the output directory (only one this runner made) '
                    'and start again')
    ap.add_argument('--cpu', type=int, help='the CPU to measure on (default: an idle performance core other than core 0)')
    ap.add_argument('--isa', choices=('v1', 'v2', 'v3', 'v4'), help='use at most this instruction-set level (default: what the CPU supports)')
    ap.add_argument('--out', default='wuica-results', help='output directory (default: ./wuica-results); a new or empty one, or one '
                    'this runner made')
    ap.add_argument('--method', choices=('fixed-layout', 'benchmark'), default='fixed-layout',
                    help='fixed-layout (default): each binary at four fixed stack layouts, randomization off, corpus kernels only; '
                         'benchmark: as the benchmark measured (one process, randomization on, every kernel of the binary)')
    ap.add_argument('--source-tree', action='store_true', help='development only: run from a source or build tree without SHA256SUMS; '
                    'the files are not checked, and the result file says so')
    a = ap.parse_args(argv)
    if a.resume and a.fresh:
        ap.error('--resume and --fresh exclude each other')
    return a


def main(argv=None):
    args = parse(argv)
    if sys.version_info < MIN_PYTHON:
        die('Python %d.%d or newer is needed (this is %s)' % (MIN_PYTHON + (platform.python_version(),)))
    if args.self_test:
        return self_test(args)
    pkg = Package(os.path.dirname(KIT), checked=not args.source_tree)
    mode = 'quick' if args.quick else 'probes-only' if args.probes_only else 'loops-only' if args.loops_only else 'full'
    out = os.path.abspath(args.out)
    mine = check_out(out, pkg.root, args.fresh)
    meta_f = os.path.join(out, 'work', 'run.json')
    has_run = mine and os.path.exists(meta_f)
    if has_run and not args.resume and not args.fresh:
        die('%s already holds a run. Add --resume to continue it, --fresh to discard it, or --out DIR for another directory.' % printable(args.out))
    if args.resume and not has_run:
        die('--resume: %s holds no run of this runner to continue' % printable(args.out))
    free = free_mb(out)
    if os.environ.get('WUICA_KIT_SIMULATE') == 'diskfull':
        free = 5
    if free < MIN_FREE_MB:
        die('only %.0f MB free where the results go (%s); the run needs %d MB. Free some space or use --out DIR on another disk.'
            % (free, printable(args.out), MIN_FREE_MB))
    meta = None
    if args.resume:
        meta = json.loads(read_text(meta_f))
        if meta['options'].get('method') != args.method:
            die('the run in %s was made with --method %s; resume it with the same method' % (printable(args.out), meta['options'].get('method')))
        if meta['mode'] != mode:
            die('the run in %s was started in %s mode; resume it with the same options (%s)' % (printable(args.out), meta['mode'], ' '.join(meta['argv']) or 'none'))
        if args.cpu is None:
            args.cpu = meta['options']['cpu']
        if args.isa is None:
            args.isa = meta['options']['isa']
    machine, eff, cpu, env, workers, pages, ghz = preflight(args)
    run = Run(args, pkg, out)
    run.method = METHOD_FIXED if args.method == 'fixed-layout' else METHOD_BENCH
    if meta is not None:
        if meta['cpu_id'] != [machine['vendor'], machine['family'], machine['model'], machine['model_name']] or meta['package'] != pkg.version:
            die('the run in %s was made on another CPU or with another package version: start a new one with --fresh' % printable(args.out))
    else:
        av, kept = list(argv if argv is not None else sys.argv[1:]), []
        for j, a in enumerate(av):  # the options, without --out's directory (a path is never stored)
            if a in ('--resume', '--fresh', '--yes') or a.startswith('--out') or (j and av[j - 1] == '--out'):
                continue
            kept.append(printable(a)[:40])
        meta = {'mode': mode, 'argv': kept,
                'options': {'cpu': cpu, 'isa': args.isa, 'quick': args.quick, 'probes_only': args.probes_only, 'loops_only': args.loops_only,
                            'method': args.method},
                'cpu_id': [machine['vendor'], machine['family'], machine['model'], machine['model_name']], 'package': pkg.version,
                'started_utc': time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime()), 'segments': 0}
    meta['segments'] += 1
    bins, probes, controls, skipped = plan(args, pkg, eff)
    # integrity, before anything runs: every binary this run would execute; a full (or loops-only) run checks every binary of the
    # package, listed or present (hashing them all takes a few seconds), --quick and --probes-only only the ones they run
    pkg.verify(integrity_set(pkg, bins, controls, mode))
    evs = events.probe_events(machine['vendor'], machine['family'], machine['model'])
    est = estimate(bins, probes, controls, pkg, len(workers), run.method, ghz)
    # one screen, then confirmation
    say('%s %s: the real-loop corpus and pipeline probes' % (NAME, pkg.version))
    say('')
    say('CPU         %s' % machine['model_name'])
    say('            %s family %d model %d stepping %s, microcode %s' % (machine['vendor'], machine['family'], machine['model'], machine['stepping'], machine['microcode']))
    say('Kernel      %s' % machine['kernel'])
    say('ISA         %s%s; also %s' % (machine['isa_level'], (', limited to %s by --isa' % machine['isa_used']) if args.isa else '',
                                     ', '.join(f for f in machine['features'] if f not in L4 and f != 'hypervisor') or '-'))
    busy0 = {int(k): v for k, v in env['busy_at_start'].items()}
    if machine['hybrid']:
        say('Hybrid      %d performance and %d efficiency logical CPUs; measuring on performance core %d'
            % (machine['hybrid']['p_logical'], machine['hybrid']['e_logical'], cpu))
    else:
        say('Measuring   CPU %d' % cpu)
    sib = env['sibling_cpus']
    say('SMT         %s; CPU %d %s' % ('on' if machine['smt_active'] == '1' else 'off' if machine['smt_active'] == '0' else 'unknown', cpu,
                                     'shares its core with CPU %s (busy %s now)' % (','.join(map(str, sib)), ', '.join('%.0f%%' % (100 * busy0.get(s, 0)) for s in sib)) if sib else 'has its core to itself'))
    say('Frequency   governor %s, boost %s, about %.1f GHz now (the counters count core cycles; the run checks whether a clock change '
        'moved the results)' % (machine['measuring_cpu']['governor'] or 'unknown', machine['measuring_cpu']['boost'] or 'unknown', ghz))
    say('Counters    user-mode cycles and instructions work (perf_event_paranoid %s)%s%s' % (
        machine['perf_event_paranoid'], '' if env['sampling'] else '; sampling does NOT work, so loops stay unverified',
        '; virtual machine' if machine['virtual_machine'] else ''))
    others = [v for k, v in busy0.items() if k != cpu]
    say('Load        load average %.2f; other CPUs %.0f%% busy on average (busiest %.0f%%)' % (
        env['load_average'][0], 100 * sum(others) / max(1, len(others)), 100 * max(others or [0])))
    say('')
    nl = sum(len(pkg.bins[b]) for b in bins)
    nb = len(set(bins) | {pkg.loops[i]['bin'] for i in controls})
    say('This run   %s mode, method %s: %d loops in %d binaries, %d probes, %d control loops measured twice%s' % (
        mode, run.method, nl, len(bins), len(probes), len(controls), '; %d units skipped (see the report)' % len(skipped) if skipped else ''))
    say('           about %s; results in %s (nothing is uploaded; you decide whether to send them)' % (human(est), printable(args.out)))
    if mode == 'full':
        say('           (a full run took 6-9 minutes on the three development machines)')
    say('')
    say('It runs   %d prebuilt programs of this package as you (never as root): %d static binaries compiled from open-source libraries'
        % (nb + 1, nb))
    say('           (bin/; sources, commits and build lines: corpus/ in %s) and the probe binary' % REPO)
    say('           (kit/probes/). %s' % ('Each matched SHA256SUMS just now. That list comes with the download, so check the download itself:'
                                          if pkg.checked else 'They were NOT checked (--source-tree).'))
    if pkg.checked:
        say('           sha256sum wuica-calibrate-%s.tar.xz against the sha256 on %s/releases. To rebuild a binary' % (pkg.version, REPO))
        say('           and compare it with this one: docs/BUILDING.md. There are no signatures in %s.' % pkg.version)
    if args.fresh and mine:
        say('')
        say('--fresh    the earlier run in %s will be discarded' % printable(args.out))
    if not args.yes:
        if not sys.stdin.isatty():
            die('no terminal to ask for confirmation: add --yes to start without asking')
        try:
            a = input('Start? [y/N] ').strip().lower()
        except EOFError:
            a = ''
        if a not in ('y', 'yes'):
            say('Nothing was measured; nothing was written.')
            return 1
    # from here on the runner writes, only inside the output directory
    if args.fresh and mine:
        fresh_out(out)
    meta['token'] = make_out(out, pkg.version)
    safe_dir(out, 'work')
    run.write_atomic(meta_f, json.dumps(meta, indent=1))
    run.open_log()
    run.log('info', 'segment %d started: %s mode, CPU %d, %d binaries, %d probes' % (meta['segments'], mode, cpu, len(bins), len(probes)))
    t_start = time.time()
    try:
        run_freq(run, cpu, 'start')
        if controls:
            with Stage(run, 'control_start'):
                run_controls(run, controls, cpu, 'start')
        if bins:
            if run.method == METHOD_FIXED:
                kern = {b: [x['kernel'] for x in pkg.bins[b]] for b in bins}
                with Stage(run, 'loops_pass1'):
                    for j, (p, sub) in enumerate(zip(accept.LAYOUT_PADS, subs(1))):
                        measure_bins(run, bins, sub, cpu, 'Loops, first pass, stack layout %d of %d' % (j + 1, len(subs(1))), pad=p, kernels=kern)
                dec = decide(run, bins)
                again = {}
                for i, (v, why, m1, m2) in dec.items():
                    if needs_second(pkg.loops[i], m1, METHOD_FIXED):
                        again.setdefault(pkg.loops[i]['bin'], []).append(pkg.loops[i]['kernel'])
                if again:
                    with Stage(run, 'loops_pass2'):
                        for j, (p, sub) in enumerate(zip(accept.LAYOUT_PADS, subs(2))):
                            measure_bins(run, sorted(again), sub, cpu, 'Loops, second pass (failed by noise only), layout %d of %d' % (j + 1, len(subs(2))),
                                         pad=p, kernels=again)
            else:
                with Stage(run, 'loops_pass1'):
                    measure_bins(run, bins, 'meas', cpu, 'Loops, first pass')
                dec = decide(run, bins)
                again = sorted({pkg.loops[i]['bin'] for i, (v, why, m1, m2) in dec.items() if needs_second(pkg.loops[i], m1, METHOD_BENCH)})
                if again:
                    with Stage(run, 'loops_pass2'):
                        measure_bins(run, again, 'meas2', cpu, 'Loops, second pass (failed by noise only)')
            run_freq(run, cpu, 'after_loops')
        if probes:
            with Stage(run, 'probes'):
                run_probes(run, probes, cpu, evs)
        if controls:
            with Stage(run, 'control_end'):
                run_controls(run, controls, cpu, 'end')
        run_freq(run, cpu, 'end')
        if bins:
            dec = decide(run, bins)
            ok = [i for i, (v, *_r) in dec.items() if v]
            if workers:
                run_verify(run, sorted(ok), workers, pages)
            else:
                run.log('warning', 'address verification skipped: sampling is not available (%s)' % printable(json.dumps(env.get('sampling_detail'))))
    except (KeyboardInterrupt, Interrupted):
        run.kill_children()
        say('\nInterrupted. Everything measured so far is kept; rerun with --resume to continue.')
        run.log('info', 'interrupted')
        return 130
    run.log('info', 'segment %d finished in %s' % (meta['segments'], human(time.time() - t_start)))
    res = collect(run, machine, env, bins, probes, controls, skipped, evs, mode)
    return finish(run, res, out, printable(args.out))


def finish(run, res, out, label):
    """the runner checks its own result file; only a valid one is written as results.json (exit status 0). An invalid one is
    kept for diagnosis as work/results-INVALID.json, with a message that it must not be sent (exit status 3)."""
    import validate
    errs = validate.validate(res, run.pkg.root)
    data = compact(res)
    if errs:
        run.write_atomic(os.path.join(run.work, 'results-INVALID.json'), data)
        run.log('error', 'the result file does not validate: %s' % '; '.join(errs[:5]))
        say('')
        say('ERROR: the runner\'s own check of the result file failed:')
        for e in errs[:10]:
            say('  ' + printable(e))
        say('Do not send this result: no results.json was written. The file is kept for diagnosis in %s/work/results-INVALID.json.' % label)
        say('Please report the problem at %s/issues (the messages above are enough; the file itself is not needed).' % REPO)
        return 3
    run.write_atomic(os.path.join(out, 'results.json'), data)
    z = gz(data)
    run.write_atomic(os.path.join(out, 'results.json.gz'), z)
    import report
    md = report.build(res, run.pkg.root)
    run.write_atomic(os.path.join(out, 'report.md'), md)
    say('')
    say(report.to_text(md))
    say('Wrote %s/report.md and the result file %s/results.json (%.1f MB), compressed as results.json.gz (%.1f MB).'
        % (label, label, len(data) / 1e6, len(z) / 1e6))
    say('To contribute it: open an issue at %s/issues and attach results.json.gz (docs/SUBMITTING.md).' % REPO)
    return 0


def entry():
    for sig in (signal.SIGTERM, signal.SIGHUP):
        signal.signal(sig, _signal)
    try:
        code = main()
    except Stop as e:
        say(str(e))
        code = 2
    except (KeyboardInterrupt, Interrupted):
        say('\nStopped.')
        code = 130
    except OSError as e:
        if e.errno in (errno.ENOSPC, errno.EDQUOT, errno.EFBIG):
            say('\nThe disk (or a file-size limit) is full where the results go: %s. Free some space and rerun with --resume.'
                % os.strerror(e.errno))
        elif e.errno != errno.EPIPE:
            say('\nStopped: %s%s.' % (e.strerror or type(e).__name__, ' (%s)' % printable(e.filename)
                                       if e.filename else ''))
        code = 2
    sys.exit(code)


if __name__ == '__main__':
    entry()
