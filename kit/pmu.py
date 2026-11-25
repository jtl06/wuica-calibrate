# SPDX-License-Identifier: MIT
"""Hardware counters from Python (standard library only, ctypes): a check that user-mode counting works, and the sampling
that address verification needs (the equivalent of `perf record -e instructions:u -c 50003` of one process, as the
benchmark's verify.sh does), so that a recipient needs no `perf` tool.

    python3 pmu.py sample CPU LIST.json OUTDIR SECONDS PERIOD PAGES BINDIR
        LIST.json: [[BIN, KERNEL, ADDRESS, END], ...] (binary names in BINDIR); for each: run `BINDIR/BIN CPU spin KERNEL SECONDS`
        with a fixed environment, sample its user-mode instructions every PERIOD, write OUTDIR/BIN.KERNEL.json
        {"share": in-loop share, "samples": n, "lost": n, "exit": status} or {"error": ...} (whole files only).
        The worker and its sampled process die with the runner (PR_SET_PDEATHSIG)

Every event this package opens (here and in the two C harnesses) counts user mode only (exclude_kernel, exclude_hv), of one
task (pid = the process itself or its child, cpu = -1), with no inheritance and no tracepoints: what kernel.perf_event_paranoid
= 2 permits. The sample buffers fit the per-user locked-memory allowance (buffer_pages)."""
import ctypes, errno, json, mmap, os, re, resource, signal, struct, sys, time

NR_PERF_EVENT_OPEN = 298  # x86-64
PERF_TYPE_HARDWARE = 0
PERF_COUNT_HW_CPU_CYCLES, PERF_COUNT_HW_INSTRUCTIONS = 0, 1
PERF_SAMPLE_IP = 1
PERF_RECORD_SAMPLE, PERF_RECORD_LOST = 9, 2
_libc = ctypes.CDLL(None, use_errno=True)
_libc.syscall.restype = ctypes.c_long
CHILD_ENV = {'LC_ALL': 'C'}  # the whole environment of a sampled binary
_prctl = getattr(_libc, 'prctl', None) if sys.platform.startswith('linux') else None


def die_with_parent():
    """this process gets SIGKILL when its parent dies (Linux)"""
    if _prctl:
        _prctl(1, signal.SIGKILL, 0, 0, 0)  # PR_SET_PDEATHSIG


class Attr(ctypes.Structure):
    _fields_ = [('type', ctypes.c_uint32), ('size', ctypes.c_uint32), ('config', ctypes.c_uint64), ('sample_period', ctypes.c_uint64),
                ('sample_type', ctypes.c_uint64), ('read_format', ctypes.c_uint64), ('flags', ctypes.c_uint64),
                ('wakeup_events', ctypes.c_uint32), ('bp_type', ctypes.c_uint32), ('config1', ctypes.c_uint64),
                ('config2', ctypes.c_uint64), ('branch_sample_type', ctypes.c_uint64), ('sample_regs_user', ctypes.c_uint64),
                ('sample_stack_user', ctypes.c_uint32), ('clockid', ctypes.c_int32), ('sample_regs_intr', ctypes.c_uint64),
                ('aux_watermark', ctypes.c_uint32), ('sample_max_stack', ctypes.c_uint16), ('reserved', ctypes.c_uint16)]


F_DISABLED, F_EXCLUDE_KERNEL, F_EXCLUDE_HV, F_ENABLE_ON_EXEC = 1 << 0, 1 << 5, 1 << 6, 1 << 12


def hybrid_type():
    """the P-core PMU's type on a hybrid CPU (counters must be opened there), else None"""
    try:
        return int(open('/sys/devices/cpu_core/type').read())
    except (OSError, ValueError):
        return None


def attr_for(config, period=0, flags=0):
    """the attributes of every event this file opens: hardware event, user mode only, no inheritance"""
    a = Attr()
    a.size = ctypes.sizeof(Attr)
    ext = hybrid_type()
    a.type = PERF_TYPE_HARDWARE
    a.config = config | ((ext or 0) << 32)
    a.sample_period = period
    a.sample_type = PERF_SAMPLE_IP if period else 0
    a.flags = flags | F_EXCLUDE_KERNEL | F_EXCLUDE_HV
    return a


def open_event(config, pid=0, period=0, flags=0):
    a = attr_for(config, period, flags)
    fd = _libc.syscall(NR_PERF_EVENT_OPEN, ctypes.byref(a), pid, -1, -1, 0)
    if fd < 0:
        return -1, ctypes.get_errno()
    return fd, 0


def check_counting():
    """(ok, detail): opens user-mode cycles and instructions on this process and checks that they count."""
    fds = []
    for c in (PERF_COUNT_HW_CPU_CYCLES, PERF_COUNT_HW_INSTRUCTIONS):
        fd, e = open_event(c)
        if fd < 0:
            for f in fds:
                os.close(f)
            return False, {'errno': e, 'error': errno.errorcode.get(e, str(e)) + (' (cycles)' if c == 0 else ' (instructions)')}
        fds.append(fd)
    x, t0 = 0, time.thread_time()
    while time.thread_time() - t0 < 0.2:  # long enough for the governor to raise the clock: the reading estimates the run time
        for i in range(20000):
            x += i
    t1 = time.thread_time()
    vals = [struct.unpack('Q', os.read(f, 8))[0] for f in fds]
    for f in fds:
        os.close(f)
    if vals[0] == 0 or vals[1] == 0:
        return False, {'error': 'counters open but count nothing'}
    return True, {'ghz': vals[0] / max(1e-3, t1 - t0) / 1e9}


# ------------------------------------------------------------------------------------------- locked-memory allowance
MAX_PAGES = 64  # 256 KiB: drained every 5 ms, far more than a 0.5 s run fills between two reads


def memlock_allowance(mlock_kb=None, rlimit=None, page=None):
    """(pages the user's sample buffers may lock in all, pages each process may add beyond that): perf_event_mlock_kb is the
    per-user allowance an unprivileged user may lock for perf buffers (default 516 KiB); beyond it the kernel charges a process's
    RLIMIT_MEMLOCK. Both are counted conservatively: the kernel scales the first with the number of CPUs, this does not."""
    page = page or mmap.PAGESIZE
    if mlock_kb is None:
        try:
            mlock_kb = int(open('/proc/sys/kernel/perf_event_mlock_kb').read())
        except (OSError, ValueError):
            mlock_kb = 516
    if rlimit is None:
        rlimit = resource.getrlimit(resource.RLIMIT_MEMLOCK)[0]
    per_proc = MAX_PAGES + 1 if rlimit < 0 or rlimit == resource.RLIM_INFINITY else rlimit // page
    return max(0, mlock_kb * 1024 // page), max(0, per_proc)


def buffer_pages(workers, mlock_kb=None, rlimit=None, page=None):
    """data pages (a power of two, at most MAX_PAGES) of each of `workers` simultaneous sample buffers so that all of them
    (each 1 + data pages) fit the allowance; 0 if not even one data page fits"""
    total, per_proc = memlock_allowance(mlock_kb, rlimit, page)
    each = total // max(1, workers) + per_proc
    n = MAX_PAGES
    while n >= 1 and n + 1 > each:
        n //= 2
    return n


def check_sampling(pages=MAX_PAGES):
    """(ok, detail): can this user sample its own process's user-mode instructions (address verification)?"""
    fd, e = open_event(PERF_COUNT_HW_INSTRUCTIONS, period=50003, flags=F_DISABLED)
    if fd < 0:
        return False, {'errno': e, 'error': errno.errorcode.get(e, str(e))}
    try:
        buf = mmap.mmap(fd, (1 + pages) * mmap.PAGESIZE, mmap.MAP_SHARED, mmap.PROT_READ | mmap.PROT_WRITE)
        buf.close()
    except OSError as x:
        return False, {'errno': x.errno, 'error': 'mmap of the sample buffer: %s' % errno.errorcode.get(x.errno, str(x.errno))}
    finally:
        os.close(fd)
    return True, {}


# ------------------------------------------------------------------------------------------------------- sampling
_child = None  # the sampled process, killed if this worker is stopped


def _stop(signum, frame):
    if _child:
        try:
            os.kill(_child, signal.SIGKILL)
            os.waitpid(_child, 0)
        except OSError:
            pass
    os._exit(128 + signum)


def sample(argv, period, pages=MAX_PAGES, env=None):
    """run argv (exec'd in a child, environment `env`) with its user-mode instructions sampled every `period`;
    returns ({ip: count}, lost, exit status). The child execs only after the event is attached and the buffer mapped; on any
    failure before that it exits without running anything, and it is always waited for."""
    global _child
    r, w = os.pipe()
    pid = os.fork()
    if pid == 0:  # child: wait for the go byte, then exec; anything else (the parent failed and closed the pipe): exit
        try:
            os.close(w)
            die_with_parent()
            go = os.read(r, 1)
            os.close(r)
            if go == b'x':
                fd = os.open(os.devnull, os.O_WRONLY)
                os.dup2(fd, 1)
                os.execve(argv[0], argv, CHILD_ENV if env is None else env)
        finally:
            os._exit(127)
    _child = pid
    os.close(r)
    fd, buf = -1, None
    try:
        fd, e = open_event(PERF_COUNT_HW_INSTRUCTIONS, pid=pid, period=period, flags=F_DISABLED | F_ENABLE_ON_EXEC)
        if fd < 0:
            raise OSError(e, 'perf_event_open (sampling): ' + os.strerror(e))
        ps = mmap.PAGESIZE
        buf = mmap.mmap(fd, (1 + pages) * ps, mmap.MAP_SHARED, mmap.PROT_READ | mmap.PROT_WRITE)
        size = pages * ps
        os.write(w, b'x')
    except BaseException:
        os.close(w)  # the child reads end of file and exits without exec
        os.waitpid(pid, 0)
        _child = None
        if buf is not None:
            buf.close()
        if fd >= 0:
            os.close(fd)
        raise
    os.close(w)
    ips, lost, tail, done, st = {}, 0, 0, False, 0
    try:
        while True:
            if not done:
                p, st = os.waitpid(pid, os.WNOHANG)
                done = p == pid
            head = struct.unpack_from('Q', buf, 1024)[0]
            while tail < head:
                off = ps + tail % size
                hdr = bytes(buf[off:off + 8]) if off + 8 <= ps + size else bytes(buf[off:ps + size]) + bytes(buf[ps:ps + off + 8 - ps - size])
                typ, misc, sz = struct.unpack('IHH', hdr)
                if sz < 8:
                    raise OSError(errno.EIO, 'damaged sample record')
                rec = bytes(buf[off:off + sz]) if off + sz <= ps + size else bytes(buf[off:ps + size]) + bytes(buf[ps:ps + off + sz - ps - size])
                if typ == PERF_RECORD_SAMPLE:
                    ip = struct.unpack_from('Q', rec, 8)[0]
                    ips[ip] = ips.get(ip, 0) + 1
                elif typ == PERF_RECORD_LOST:
                    lost += struct.unpack_from('QQ', rec, 8)[1]
                tail += sz
            struct.pack_into('Q', buf, 1032, tail)
            if done:
                break
            time.sleep(0.005)
    finally:
        if not done:
            try:
                os.kill(pid, signal.SIGKILL)
                os.waitpid(pid, 0)
            except OSError:
                pass
        _child = None
        buf.close()
        os.close(fd)
    return ips, lost, (os.WEXITSTATUS(st) if os.WIFEXITED(st) else -os.WTERMSIG(st))


def cmd_sample(cpu, listfile, outdir, seconds, period, pages, bindir):
    for sig in (signal.SIGTERM, signal.SIGHUP, signal.SIGINT):
        signal.signal(sig, _stop)
    parent = os.getppid()
    die_with_parent()
    if os.getppid() != parent:  # the runner died before the line above
        os._exit(1)
    fd = os.open(listfile, os.O_RDONLY | os.O_NOFOLLOW)
    with os.fdopen(fd) as f:
        todo = json.load(f)
    for name, k, lo, hi in todo:
        if os.sep in name or name.startswith('.'):
            continue
        b = os.path.join(bindir, name)
        out = os.path.join(outdir, '%s.%s.json' % (name, k))
        if os.path.exists(out) and os.path.getsize(out):
            continue
        try:
            ips, lost, rc = sample([b, cpu, 'spin', k, seconds], int(period), int(pages))
        except OSError as e:
            res = {'error': re.sub(r'[^A-Za-z0-9 _():.,-]', ' ', '%s (errno %s)' % (e.strerror or 'failed', e.errno))[:150]}
        else:
            user = {a: n for a, n in ips.items() if a < 1 << 47}  # user addresses only (skid into the kernel)
            tot = sum(user.values())
            ins = sum(n for a, n in user.items() if lo <= a < hi)
            res = {'share': round(ins / tot, 6) if tot else 0.0, 'samples': tot, 'lost': lost, 'exit': rc}
        tmp = os.path.join(outdir, '.%s.%s.%s.tmp' % (name, k, os.urandom(8).hex()))
        fd = os.open(tmp, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW, 0o644)
        with os.fdopen(fd, 'w') as o:
            json.dump(res, o)
        os.replace(tmp, out)


if __name__ == '__main__':
    if len(sys.argv) == 9 and sys.argv[1] == 'sample':
        cmd_sample(*sys.argv[2:])
    else:
        sys.exit('usage: pmu.py sample CPU LIST.json OUTDIR SECONDS PERIOD PAGES BINDIR')
