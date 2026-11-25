# SPDX-License-Identifier: MIT
"""The run's quality self-check, from the result file alone. Verdict: "usable", "usable with warnings" or "not usable", with
the reasons. The thresholds come from runs on the three development machines (docs/METHOD.md, "Quality checks"), quiet and
with a busy loop pinned to the measuring CPU, to its SMT sibling, and to six other CPUs.

What is checked:
  - contention on the measuring CPU: the share of their wall time the measuring processes were running (their CPU time over
    their lifetime; a program on the same CPU takes the rest), and how often they were preempted;
  - contention on the measuring core's SMT sibling (it shares the core's execution units): the sibling's busy share;
  - load on the other CPUs (shared caches, memory, power): their average and the busiest one;
  - the clock (user-mode cycles over the CPU time of a calibration loop, so preemption does not look like a lower clock) at the
    start, after the loops and at the end;
  - repeatability: the control loops measured at the start and at the end;
  - noise: how many loops failed by noise after the second pass; errors in the log.
Impossible probe values are counted in checks.probes and reported in the probe section; they do not change the verdict.

What it cannot detect: interference that is steady over the whole run and invisible to the CPU accounting (a hypervisor's other
guests, an SMT sibling the kernel does not report, a memory-bandwidth hog on another socket), and per-process states that the
control loops happen not to show. Such interference shifts every value the same way, so the acceptance rules and the control
loops (which compare the run with itself) cannot see it either."""
import statistics

import accept

MEASURING = ('control_start', 'loops_pass1', 'loops_pass2', 'probes', 'control_end')
# thresholds (docs/METHOD.md, "Quality checks")
OWN_BAD, OWN_WARN = 0.85, 0.95  # share of their lifetime the measuring processes ran: quiet runs 0.996-0.997, a busy loop on their CPU 0.52
PREEMPT_WARN = 100  # preemptions per second of the measuring processes' lifetime: quiet runs 13-67, a busy loop on their CPU 164-165
SIB_BAD, SIB_WARN = 0.10, 0.03  # busy share of the measuring core's SMT sibling (a busy sibling made every value 59 % slower)
OTHERS_BAD, OTHERS_WARN, BUSIEST_WARN = 0.60, 0.10, 0.50
CLOCK_DROP, CONTROL_MOVED = 0.10, 0.01
GLITCH = 0.99  # every probe loop carries a 1-cycle loop counter: below this (more than 1 % under one cycle) a value is impossible
PROBES_BAD = 0.05  # more impossible probe values than this share: the probe section is "not usable" (the run's verdict is not changed)
NOT_MEASURED_BAD = 0.05  # loops whose binaries produced no measurement at all (quiet runs: none)
NOISE_BAD, NOISE_WARN = 0.40, 0.25  # quiet runs of the default method on the development machines: 7-15 %


def control_drift(res, corpus):
    loops = {x['id']: x for x in corpus['loops']}
    s = {m['id']: m for m in res['control']['start']}
    e = {m['id']: m for m in res['control']['end']}
    out = []
    for i in sorted(set(s) & set(e)):
        rec = loops[i]
        a, _ = accept.check(rec, s[i])
        b, _ = accept.check(rec, e[i])
        if a and b:
            va, vb = a['cpi'], b['cpi']
        else:  # not accepted at one end: compare the best run of pair A
            def raw(m):
                p = m['A']
                return min(p['dcyc']) / max(1, round(p['dins'] / rec['ninstr']))
            va, vb = raw(s[i]), raw(e[i])
        out.append({'id': i, 'start': round(va, 4), 'end': round(vb, 4), 'change': round(vb / va - 1, 5) if va > 0 else None})
    return out


def clock(f):
    """GHz of a calibration reading: cycles over CPU time"""
    return f['cycles'] / f['cpu_seconds'] / 1e9 if f['cpu_seconds'] > 0 else 0.0


def assess(res, corpus):
    checks, warn, bad = {}, [], []
    # 1. repeatability of the control loops
    d = control_drift(res, corpus)
    ch = [abs(x['change']) for x in d if x['change'] is not None]
    med = None
    if ch:
        med, w2 = statistics.median(ch), sum(1 for c in ch if c <= 0.02) / len(ch)
        checks['control'] = {'loops': len(ch), 'median_change': round(med, 5), 'max_change': round(max(ch), 5), 'within_2pct': round(w2, 3),
                             'detail': d}
        if med > 0.03 or w2 < 0.6:
            bad.append('the control loops changed by %.1f %% (median) between the start and the end of the run; %d of %d stayed within 2 %%'
                       % (100 * med, round(w2 * len(ch)), len(ch)))
        elif med > CONTROL_MOVED or w2 < 0.85:
            warn.append('the control loops changed by %.1f %% (median) between the start and the end; %d of %d stayed within 2 %%'
                        % (100 * med, round(w2 * len(ch)), len(ch)))
        big = [c for c in ch if c > 0.10]
        if big:
            warn.append('%d control loop%s changed by more than 10 %% between the start and the end of the run (largest %.0f %%): some loops '
                        'run at two different speeds from one process to the next, and the acceptance rules cannot tell'
                        % (len(big), '' if len(big) == 1 else 's', 100 * max(big)))
    elif res['loops']:
        warn.append('no control loops were measured at both ends of the run, so repeatability is not checked')
    # 2. the clock. Core cycles of these L1-resident loops do not depend on the clock speed, so a lower clock (a power or thermal
    #    limit, an all-core turbo budget) is no problem by itself; it matters only if it changed what the loops measure, which the
    #    control loops show. A rise from the first reading is the governor ramping up.
    fr = res['frequency']
    keys = [k for k in ('start', 'after_loops', 'end') if k in fr and fr[k]['cpu_seconds'] > 0]
    f = [clock(fr[k]) for k in keys]
    if f:
        checks['frequency'] = {'ghz': {k: round(clock(fr[k]), 4) for k in keys},
                               'running_share': {k: round(fr[k]['cpu_seconds'] / fr[k]['seconds'], 4) if fr[k]['seconds'] > 0 else 0.0 for k in keys}}
    if len(f) >= 2:
        drop = max(0.0, max(1 - f[j] / max(f[:j]) for j in range(1, len(f))))
        checks['frequency']['drop'] = round(drop, 4)
        if drop > CLOCK_DROP and med is not None and med > CONTROL_MOVED:
            bad.append('the clock fell by %.0f %% during the run (%s GHz) and the control loops changed by %.1f %%: power or thermal limits '
                       'changed what the loops measure' % (100 * drop, ' / '.join('%.2f' % x for x in f), 100 * med))
    # 3. interference during the measuring stages
    cpu = str(res['machine']['measuring_cpu']['index'])
    sib = [str(s) for s in res['environment']['sibling_cpus']]
    st = [s for s in res['stages'] if s['stage'] in MEASURING]
    if st:
        T = sum(s['seconds'] for s in st) or 1
        TC = sum(s['child_seconds'] for s in st)
        others = {}
        for s in st:
            for c, b in s['busy'].items():
                if c != cpu and c not in sib:
                    others[c] = others.get(c, 0) + b * s['seconds'] / T
        sbusy = sum(s['busy'].get(c, 0) * s['seconds'] for s in st for c in sib) / T / max(1, len(sib)) if sib else 0.0
        avg = sum(others.values()) / max(1, len(others))
        busiest = max(others.values() or [0])
        inv = sum(s['involuntary_switches'] for s in st)
        own = sum(s['child_cpu_seconds'] for s in st) / TC if TC > 0 else None
        rate = inv / TC if TC > 0 else 0.0
        checks['interference'] = {'running_share': round(own, 4) if own is not None else None, 'preemptions_per_second': round(rate, 1),
                                  'involuntary_switches': inv, 'smt_sibling_busy': round(sbusy, 4), 'other_cpus_busy': round(avg, 4),
                                  'busiest_other_cpu': round(busiest, 4), 'seconds': round(T, 1)}
        if own is not None and own < OWN_BAD:
            bad.append('the measuring processes ran only %.0f %% of the time they existed: another program ran on the measuring CPU and '
                       'the measurements shared it' % (100 * own))
        elif own is not None and own < OWN_WARN:
            warn.append('the measuring processes ran %.0f %% of the time they existed: something else ran on the measuring CPU at times'
                        % (100 * own))
        if rate > PREEMPT_WARN:
            warn.append('the measuring processes were preempted %d times in %.0f s (%.0f per second): another program wanted the measuring CPU'
                        % (inv, TC, rate))
        if sbusy > SIB_BAD:
            bad.append('another program used the measuring core\'s SMT sibling (%.0f %% busy): it shares the core\'s execution units, so the '
                       'loops ran slower than alone' % (100 * sbusy))
        elif sbusy > SIB_WARN:
            warn.append('the measuring core\'s SMT sibling was %.0f %% busy during the measurements' % (100 * sbusy))
        if avg > OTHERS_BAD and not ('control' in checks and checks['control']['median_change'] <= 0.005):
            bad.append('the machine was busy: the other CPUs were %.0f %% busy on average during the measurements' % (100 * avg))
        elif avg > OTHERS_WARN or busiest > BUSIEST_WARN:
            warn.append('the machine was loaded: the other CPUs were %.0f %% busy on average, the busiest %.0f %% (shared caches, memory '
                        'and power limits can change the results)' % (100 * avg, 100 * busiest))
    # 4. noise in the loops themselves
    if res['loops']:
        n = len(res['loops'])
        noisy = sum(1 for x in res['loops'] if x['status'] == 'rejected' and accept.second_pass((x['reason'] or '').split('; second pass')[0]))
        acc = sum(1 for x in res['loops'] if x['status'] == 'accepted')
        checks['loops'] = {'measured': n, 'accepted': acc, 'failed_by_noise': noisy, 'noise_share': round(noisy / n, 4),
                           'second_pass': sum(1 for x in res['loops'] if x['status'] == 'accepted' and x.get('pass') == 2),
                           'layouts_disagree': sum(1 for x in res['loops'] if (x['reason'] or '').startswith('layouts disagree')),
                           'trip_count_dependent': sum(1 for x in res['loops'] if (x['reason'] or '').startswith('trip-count')),
                           'layout_dependent': sum(1 for x in res['loops'] if x.get('layout_dependent'))}
        if noisy / n > NOISE_BAD:
            bad.append('%d of %d loops (%.0f %%) failed by noise even after the second pass (7-15 %% in quiet runs on the development machines)'
                       % (noisy, n, 100 * noisy / n))
        elif noisy / n > NOISE_WARN:
            warn.append('%d of %d loops (%.0f %%) failed by noise even after the second pass (7-15 %% in quiet runs on the development machines)'
                        % (noisy, n, 100 * noisy / n))
        nm = sum(1 for x in res['loops'] if (x['reason'] or '').startswith('not measured'))
        checks['loops']['not_measured'] = nm
        if nm > NOT_MEASURED_BAD * n:
            bad.append('%d of %d loops were not measured (their binaries gave no measurement; the log may say why)' % (nm, n))
        unv = [x for x in res['loops'] if x['status'] == 'unverified']
        if unv:
            why = ('sampling is not available on this machine' if not res['environment']['sampling']
                   else 'their verification failed; the log says why')
            warn.append('%d accepted loops could not be address-verified (%s)' % (len(unv), why))
        failed = [l for l in res['log'] if l['level'] == 'error']
        if failed:
            (bad if len(failed) > 0.05 * n else warn).append('%d errors during the run (see the log in the result file)' % len(failed))
    # probe readings below one cycle are impossible and left out of the probe section; they do not change the verdict, which is
    # about the loop measurements. Only when many fail is the probe section itself marked not usable.
    low = sorted(p['name'] for p in res['probes'] if p['cyc'] < GLITCH)
    checks['probes'] = {'measured': len(res['probes']), 'below_one_cycle': low,
                        'usable': not res['probes'] or len(low) <= PROBES_BAD * len(res['probes'])}
    if res['machine']['virtual_machine']:
        warn.append('this is a virtual machine: the hypervisor can add noise and may hide parts of the hardware')
    verdict = 'not usable' if bad else 'usable with warnings' if warn else 'usable'
    return {'verdict': verdict, 'reasons': bad + warn, 'checks': checks}
