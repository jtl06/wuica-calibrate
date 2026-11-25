#!/bin/bash
# SPDX-License-Identifier: MIT
# labtest-strace.sh ARCHIVE WORKDIR: a stranger's run, literally as the README says (interactive "y"), --quick, under strace, on a
# lab machine with counters (exclusive lease). Prints every program executed, every network system call, every file written or
# changed outside the output directory, every perf_event_open's attributes, and the processes and files left afterwards.
set -u
ARCHIVE=$(cd "$(dirname "$1")" && pwd)/$(basename "$1"); T=$2
rm -rf "$T"; mkdir -p "$T"; cd "$T" || exit 1
cp "$ARCHIVE" .; ls -la ~ /tmp /dev/shm > before.txt 2>&1
tar -xJf "$(basename "$ARCHIVE")" && cd "$(find . -maxdepth 1 -type d -name 'wuica-calibrate-*' | head -1)" || exit 1
P=$(pwd); s=$(date +%s)
printf 'y\n' | strace -f -qq -s 200 -v -e trace=file,network,process,perf_event_open -o "$T/trace.txt" script -qfec './run.sh --quick' "$T/typescript.txt" > /dev/null 2>&1
echo "exit $? in $(( $(date +%s) - s )) s"
ls -la ~ /tmp /dev/shm > "$T/after.txt" 2>&1
python3 - "$T/trace.txt" "$P" <<'PY'
import collections, re, sys
trace, pkg = sys.argv[1], sys.argv[2]
out = pkg + '/wuica-results'
execs, net, writes, attrs = collections.Counter(), collections.Counter(), collections.Counter(), collections.Counter()
for line in open(trace, errors='replace'):
    m = re.match(r'(\d+)\s+(\w+)\((.*)', line)
    if not m:
        continue
    pid, sc, rest = m.groups()
    if sc == 'execve':
        p = re.match(r'"([^"]*)"', rest)
        name = (p.group(1) if p else rest[:60]).replace(pkg, '<pkg>')
        name = re.sub(r'^(<pkg>/bin/|\./)[A-Za-z0-9_+-]+\.[A-Za-z0-9_+-]+$', r'\1<corpus binary>', name)
        execs[name + (' (not found: a PATH search)' if re.search(r'= -1 ENOENT', line) else '')] += 1
    elif sc in ('socket', 'connect', 'bind', 'sendto', 'sendmsg', 'listen', 'accept', 'accept4'):
        net[line.strip()[:140]] += 1
    elif sc in ('openat', 'open', 'creat') and re.search(r'O_WRONLY|O_RDWR|O_CREAT|O_TRUNC', rest) or sc in (
            'mkdir', 'mkdirat', 'unlink', 'unlinkat', 'rename', 'renameat', 'renameat2', 'symlink', 'symlinkat', 'rmdir', 'linkat', 'truncate'):
        for p in re.findall(r'"([^"]*)"', rest):
            if p.startswith('/dev/') or p.startswith(out) or (not p.startswith('/') and 'wuica-results' in p):
                continue
            writes['%s %s' % (sc, p.replace(pkg, '<pkg>'))] += 1
    elif sc == 'perf_event_open':
        a = re.search(r'\{(.*)\}, (-?\d+), (-?\d+), (-?\d+), (\w+)', rest)
        if a:
            body = a.group(1)
            keys = [k for k in ('exclude_kernel=1', 'exclude_hv=1', 'inherit=1', 'enable_on_exec=1', 'disabled=1') if k in body]
            typ = re.search(r'type=(\w+)', body)
            attrs['type=%s pid=%s cpu=%s %s' % (typ.group(1) if typ else '?', 'self' if a.group(2) == '0' else 'child', a.group(3), ' '.join(keys))] += 1
print('== programs executed'); [print(' %6d  %s' % (v, k)) for k, v in sorted(execs.items())]
print('== network system calls (none expected)'); [print(' %6d  %s' % (v, k)) for k, v in net.most_common(20)]
print('== writes outside the output directory (none expected)'); [print(' %6d  %s' % (v, k)) for k, v in sorted(writes.items())]
looks = collections.Counter()
for line in open(trace, errors='replace'):
    if '/etc/passwd' in line or 'nscd' in line or '/etc/nsswitch.conf' in line or '/etc/group' in line:
        m = re.match(r'(\d+)', line)
        looks[('passwd', 'nscd')['nscd' in line]] += 1
print('== user lookups (opens of /etc/passwd, /etc/group, nsswitch; connects to nscd), the shell and script included:', dict(looks))
print('== perf_event_open: every one must have exclude_kernel=1, a task (self or child) and cpu -1, no inherit'); [print(' %6d  %s' % (v, k)) for k, v in sorted(attrs.items())]
PY
echo "== home, /tmp, /dev/shm before and after"; diff "$T/before.txt" "$T/after.txt" | grep -v -E 'total|^[0-9,]+c[0-9,]+$|^---$' | head
echo "== processes left"; for p in /proc/[0-9]*; do c=$(readlink "$p/cwd" 2>/dev/null); case "$c" in "$T"*) echo "  $(tr '\0' ' ' < "$p/cmdline" | cut -c1-100)";; esac; done
