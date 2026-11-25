#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""noise.py CPU LIST OUTDIR [COND...]: the run-to-run study of the real-loop measurements (where the noise comes from).

LIST: lines "ID BIN KERNEL" (BIN a path to the corpus binary). For each loop and each condition, the kernel is measured in fresh
processes (`BIN CPU meas KERNEL`, the harness's own method, pinned to CPU), and each process's raw line is written with the
position of its stack (the address of the AT_RANDOM bytes near the stack top, from /proc/PID/auxv) and of its heap (start_brk):

  aslr      30 processes (NOISE_ASLR) as the kit 1.0 starts them: randomization on, the caller's environment, an absolute path
  fixed     10 processes with launch.py's fixed layout (randomization off, fixed environment and arguments)
  pad       16 processes at fixed layouts with the stack moved by PADS bytes (cache-line and page offsets)
  warm      10 processes as fixed, each after a 0.3 s spin of the same kernel in the same process start (warm-up check)

OUTDIR/ID.COND.jsonl, whole files only; finished files are skipped (resumable)."""
import json, os, struct, sys, time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import launch  # noqa: E402

PAIRS = '1:2,1.5:2,0.5:1,0.75:1'
PADS = [0, 16, 32, 48, 1024, 1040, 1056, 1072, 2048, 2064, 2080, 2096, 3072, 3088, 3104, 3120]
CONDS = {'aslr': int(os.environ.get('NOISE_ASLR', '30')), 'fixed': 10, 'pad': len(PADS), 'warm': 10}


def layout(pid, binary):
    """(stack key, start_brk) of a running child, once it has exec'd the binary"""
    for _ in range(2000):
        try:
            if os.readlink('/proc/%d/exe' % pid).endswith(os.path.basename(binary)):
                break
        except OSError:
            return None, None
        time.sleep(0.0005)
    try:
        a = open('/proc/%d/auxv' % pid, 'rb').read()
        aux = dict(struct.unpack_from('QQ', a, i) for i in range(0, len(a) - 15, 16))
        st = open('/proc/%d/stat' % pid).read().rsplit(')', 1)[1].split()
        return aux.get(25), int(st[45])  # AT_RANDOM; field 47 start_brk
    except (OSError, IndexError, ValueError):
        return None, None


def one(binary, cpu, kernel, cond, pad=0, warm=False):
    r, w = os.pipe()
    out_r, out_w = os.pipe()
    pid = os.fork()
    if pid == 0:
        os.close(w)
        os.close(out_r)
        os.dup2(out_w, 1)
        os.environ['RL_PAIRS'] = PAIRS
        if warm:  # spin the kernel first in a throwaway process with the same layout, then measure
            c = os.fork()
            if c == 0:
                devnull = os.open(os.devnull, os.O_WRONLY)
                os.dup2(devnull, 1)
                launch.exec_fixed(binary, [str(cpu), 'spin', kernel, '0.3'], pad)
            os.waitpid(c, 0)
        os.read(r, 1)
        try:
            if cond == 'aslr':
                os.execv(binary, [binary, str(cpu), 'meas', kernel])
            else:
                launch.exec_fixed(binary, [str(cpu), 'meas', kernel], pad)
        finally:
            os._exit(127)
    os.close(r)
    os.close(out_w)
    os.write(w, b'x')
    os.close(w)
    stack, brk = layout(pid, binary) if not warm else (None, None)
    data = b''
    while True:
        b = os.read(out_r, 65536)
        if not b:
            break
        data += b
    os.close(out_r)
    _, st = os.waitpid(pid, 0)
    line = data.decode().strip().split('\n')[0] if data.strip() else None
    return {'m': json.loads(line) if line else None, 'stack': stack, 'brk': brk, 'pad': pad, 'exit': st}


def main(cpu, listfile, outdir, *conds):
    conds = conds or tuple(CONDS)
    os.makedirs(outdir, exist_ok=True)
    for line in open(listfile):
        i, b, k = line.split()
        for c in conds:
            f = os.path.join(outdir, '%s.%s.jsonl' % (i, c))
            if os.path.exists(f):
                continue
            recs = []
            for j in range(CONDS[c]):
                pad = PADS[j] if c == 'pad' else 0
                rec = one(b, cpu, k, c, pad, warm=(c == 'warm'))
                rec['j'] = j
                recs.append(rec)
            with open(f + '.tmp', 'w') as o:
                o.write(''.join(json.dumps(x) + '\n' for x in recs))
            os.rename(f + '.tmp', f)


if __name__ == '__main__':
    main(*sys.argv[1:])
