#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""report.py RESULTS.json[.gz] [--package DIR] [--out report.md] [--text]: the report of one run, built only from the result file
and the package's data (corpus manifest, shipped predictions, the benchmark's own measurements, the probe list). The runner
calls build() at the end of a run; a maintainer runs this script to rebuild the same report from a result file. The file is
validated first (validate.py) and an invalid file gets no report.

A result file is untrusted input: every string taken from it is cleaned of control characters and terminal escapes and put
into a Markdown code span (so that no Markdown, HTML, link, mention or issue reference in it takes effect, on GitHub or
elsewhere), with table cells' pipes escaped; the text form is made from that Markdown.

Held-out loops (docs/METHOD.md, "The development and held-out split"): the report shows them in aggregate only, to make the
split's convention easy to follow; their per-loop measurements and predictions are public all the same."""
import collections, json, os, re, statistics, sys

KIT = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, KIT)
import events  # noqa: E402
import quality  # noqa: E402

LEVELS = ('x86-64', 'x86-64-v2', 'x86-64-v3', 'x86-64-v4')
SIZE_BUCKETS = [(0, 10, '< 10 instructions'), (10, 20, '10-19'), (20, 40, '20-39'), (40, 10 ** 9, '>= 40')]
# what a model's CPU lacks, so that each model is scored only on loops its CPU could run
LACKS = {'SNB': {'avx2', 'fma', 'bmi', 'avx512'}, 'IVB': {'avx2', 'fma', 'bmi', 'avx512'}}
LACKS.update({m: {'avx512'} for m in ('HSW', 'BDW', 'SKL', 'KBL', 'CFL', 'ZEN3', 'ADL-P', 'ADL-E')})
TAGS = ['>=3 shuffles', 'lane-crossing ymm', '>=3 MUL/rotate', '>=2 narrow stores', 'scalar byte loop', 'FP mix']  # '>=40 instr': the size row
ANSI = re.compile(r'\x1b(?:\[[0-?]*[ -/]*[@-~]|\][^\x07\x1b]*(?:\x07|\x1b\\)|[@-Z\\-_])')


# --------------------------------------------------------------------------------------------------------- escaping
def clean(s):
    """a string from the result file without terminal escapes, control characters or line breaks"""
    s = ANSI.sub('', str(s))
    return re.sub(r'[\x00-\x1f\x7f-\x9f  ]', ' ', s)


def code(s, cell=False):
    """an untrusted string as a Markdown code span: nothing in it is interpreted (no markup, HTML, links, mentions or issue
    references); in a table cell its pipes are escaped, as GitHub's tables require even inside code spans"""
    s = clean(s).replace('`', "'").strip() or '-'
    if cell:
        s = s.replace('|', '\\|')
    return '`%s`' % s


def known(s, allowed, cell=False):
    """an enumerated field: as it is when it has one of its allowed values, else as an untrusted string"""
    return s if s in allowed else code(s, cell)


REASONS = ('instructions do not match', 'iterations', 'branch mispredictions', 'unstable', 'only one size pair passes', 'size pairs disagree',
           'layouts disagree', 'trip-count dependent', 'address verification', 'not measured', 'malformed measurement')


def reason_kind(r):
    """the kind of a loop's rejection reason (its first part), one of REASONS or "other": never the file's own text"""
    return next((k for k in REASONS if (r or '').startswith(k)), 'other')


def esc(s):
    """text made by this package (numbers, fixed wording) with Markdown and HTML punctuation escaped; never for a string from a
    result file (a mention or an issue reference would survive escaping): those go through code()"""
    return re.sub(r'([\\`*_{}\[\]()#+!|<>~@])', r'\\\1', clean(s)).replace('&', '&amp;')


# ------------------------------------------------------------------------------------------------------------ data
def loop_needs(asm):
    """instruction-set groups a loop's instructions need beyond x86-64 with AVX: AVX-512, AVX2, FMA, BMI"""
    n = set()
    for a in asm:
        mn, _, ops = a.partition(' ')
        if re.search(r'zmm|\{k[1-7]\}|\bk[0-7]\b|[xy]mm(1[6-9]|2\d|3[01])\b', ops):
            n.add('avx512')
        if (mn.startswith('vp') and 'ymm' in ops) or mn.startswith(('vperm', 'vpbroadcast', 'vinserti128', 'vextracti128', 'vpgather', 'vgather', 'vpmaskmov', 'vpsllv', 'vpsrlv', 'vpsrav', 'vpblendd')):
            n.add('avx2')
        if mn.startswith(('vfmadd', 'vfmsub', 'vfnmadd', 'vfnmsub')):
            n.add('fma')
        if mn in ('andn', 'bextr', 'blsi', 'blsmsk', 'blsr', 'tzcnt', 'lzcnt', 'bzhi', 'mulx', 'pdep', 'pext', 'rorx', 'sarx', 'shlx', 'shrx'):
            n.add('bmi')
    return n


def load_package(root):
    d = os.path.join(root, 'data')
    pk = {'corpus': json.load(open(os.path.join(d, 'corpus.json')))}
    for name in ('predictions', 'reference'):
        p = os.path.join(d, name + '.json')
        pk[name] = json.load(open(p)) if os.path.exists(p) else None
    pp = os.path.join(root, 'kit', 'probes', 'probes.json')
    if not os.path.exists(pp):
        pp = os.path.join(KIT, 'probes', 'probes.json')
    if os.path.exists(pp):
        pk['probes'] = {p['name']: p for p in json.load(open(pp))['probes']}
    else:  # a source tree: the list the generator would write
        sys.path.insert(0, os.path.join(KIT, 'probes'))
        import gen
        pk['probes'] = {p['name']: {k: p[k] for k in ('name', 'family', 'isa', 'param')} for p in gen.PROBES}
    return pk


def pct(x):
    return '%.1f %%' % (100 * x)


def stats(pairs, groups=None):
    """the benchmark's scoring (rl.py stats): shares within 5/10/20 % and MAPE; with groups, each group weighs 1"""
    e = [abs(p - m) / m * 100 for p, m in pairs]
    if not e:
        return None
    groups = groups if groups is not None else list(range(len(e)))
    size = collections.Counter(groups)
    w = [1.0 / size[g] for g in groups]
    W = sum(w)
    sh = lambda t: 100 * sum(wi for wi, x in zip(w, e) if x <= t) / W
    return dict(n=len(e), groups=len(size), w5=sh(5), w10=sh(10), w20=sh(20), mape=sum(wi * x for wi, x in zip(w, e)) / W)


NUMERIC = re.compile(r'^[-+]?[0-9][0-9.,]*( ?%| / [0-9.]+)?$|^-$')


def table(head, rows):
    """a Markdown table; a column is right-aligned when every cell in it is a number"""
    cols = list(zip(*([head] + [list(r) for r in rows]))) if rows else [[h] for h in head]
    right = [all(NUMERIC.match(str(c)) for c in col[1:]) and len(col) > 1 for col in cols]
    o = ['| ' + ' | '.join(head) + ' |', '|' + '|'.join('---:' if r else '---' for r in right) + '|']
    o += ['| ' + ' | '.join(str(c) for c in r) + ' |' for r in rows]
    return o


# ------------------------------------------------------------------------------------------------------------ probes
def probe_points(res, pk, family):
    pts = []
    for p in res['probes']:
        meta = pk['probes'].get(p['name'])
        if meta and meta['family'] == family and p['cyc'] >= quality.GLITCH:  # impossible values left out (quality.py)
            pts.append((meta['param'], p))
    return sorted(pts, key=lambda t: t[0])


def onset(pts, rel=0.03):
    """baseline: the median of the first three points; onset: the first parameter whose value and the next one's both exceed
    the baseline by more than `rel` (the last point counts alone)"""
    if len(pts) < 4:
        return None
    ys = [p['cyc'] for _, p in pts]
    base = statistics.median(ys[:3])
    for i, (n, p) in enumerate(pts):
        if ys[i] > (1 + rel) * base and (i + 1 == len(ys) or ys[i + 1] > (1 + rel) * base):
            return base, i
    return base, None


def flat(pts):
    """a usable window curve: its first three points agree within 1 % (a chain the core cannot hold rises from the start)"""
    return len(pts) >= 4 and pts[1][1]['cyc'] <= 1.01 * pts[0][1]['cyc'] and pts[2][1]['cyc'] <= 1.01 * pts[0][1]['cyc']


def window_text(res, pk, family, what, chain, unit):
    """one window or scheduler probe's reading. Integer-chain families (_cX) are measured with a 40- and a 20-long multiply chain:
    the 40-long one is read when its curve starts flat; when only the 20-long one does, the reading is a lower bound (a short
    chain ends before the fillers can fill a large window); when neither does, or the curve does not start flat, it is not
    readable."""
    lower = False
    if family.endswith('_cX'):
        cands = [(c, probe_points(res, pk, family[:-1] + str(c))) for c in (40, 20)]
        cands = [(c, p) for c, p in cands if p]
        if not cands:
            return None
        good = [(c, p) for c, p in cands if flat(p)]
        if not good:
            return ('%s: not readable on this CPU (neither the 40- nor the 20-long multiply chain gives a flat start; cycles per iteration '
                    'at the first three points: %s).' % (what, '; '.join('%d-long %s' % (c, ' / '.join('%.1f' % q['cyc'] for _, q in p[:3])) for c, p in cands)))
        c, pts = good[0]
        lower = c != 40
        if chain:
            chain = c
        what = what + ' (%d-long multiply chains)' % c
    else:
        pts = probe_points(res, pk, family)
        if not pts:
            return None
        if not flat(pts):
            return '%s: not readable on this CPU (the curve does not start flat: %s cycles per iteration at the first three points).' % (
                what, ' / '.join('%.1f' % q['cyc'] for _, q in pts[:3]))
    o = onset(pts)
    if not o:
        return None
    base, i = o
    step = pts[1][0] - pts[0][0]
    ns = [n for n, _ in pts]
    if i is None:
        line = ('%s: no slowdown up to %d fillers, so it holds at least %d %s (baseline %.1f cycles per iteration).'
                % (what, ns[-1], ns[-1] + (chain or 0), unit, base))
        keyp = [(ns[0], pts[0][1]['cyc']), (ns[-1], pts[-1][1]['cyc'])]
    else:
        n = ns[i]
        size = n + (chain or 0)
        if lower:
            line = ('%s: at least %d %s (the slowdown starts at N = %d fillers%s; only the 20-long chain starts flat here, and it ends '
                    'before the fillers can fill a large window, so this is a lower bound, not the size); %.1f -> %.1f cycles per iteration.'
                    % (what, size, unit, n, ' plus the %d-instruction chain' % chain if chain else '', base, pts[i][1]['cyc']))
        elif chain:
            line = ('%s: the slowdown starts at about %d %s (N = %d fillers between the chains plus the %d-instruction chain; the last point '
                    'within 3 %% of the baseline is N = %d); %.1f -> %.1f cycles per iteration.' % (what, size, unit, n, chain, n - step, base, pts[i][1]['cyc']))
        else:
            line = ('%s: the slowdown starts at about %d %s (the last point within 3 %% of the baseline is N = %d); %.1f -> %.1f cycles per '
                    'iteration.' % (what, n, unit, n - step, base, pts[i][1]['cyc']))
        keyp = [(ns[0], pts[0][1]['cyc'])] + ([(ns[i - 1], pts[i - 1][1]['cyc'])] if i > 0 else []) + [(n, pts[i][1]['cyc'])]
        if i + 2 < len(pts):
            keyp.append((ns[i + 2], pts[i + 2][1]['cyc']))
        keyp.append((ns[-1], pts[-1][1]['cyc']))
    seen, kp = set(), []
    for n, c in keyp:
        if n not in seen:
            seen.add(n)
            kp.append('N=%d: %.1f' % (n, c))
    return line + ' Key points (cycles per iteration): ' + ', '.join(kp) + '.'


def cyc(res, name):
    for p in res['probes']:
        if p['name'] == name and p['cyc'] >= quality.GLITCH:
            return p['cyc']
    return None


def ev(res, name, code_):
    for p in res['probes']:
        if p['name'] == name:
            return p.get('ev', {}).get(code_)
    return None


def probe_section(res, pk):
    m = res['machine']
    o = ['## Pipeline probes', '',
         'Generated loops that reveal sizes and behaviors of the pipeline. Values are cycles per iteration of the probe loop (slope of '
         '256 to 512 iterations, the median of 31 trials that each measure both sizes back to back). The window probes put N independent "filler" instructions between two long '
         'multiply chains; the slowdown starts when the fillers no longer fit in the resource they use while the first chain blocks '
         'retirement. Onset rule: the first N whose value and the next one\'s are more than 3 % above the median of the first three '
         'points. A reading is a measured behavior; where it names a mechanism, that is the explanation the measurement is consistent '
         'with, not an observation of the mechanism. Values more than 1 % below one cycle per iteration are impossible (every probe '
         'carries a one-cycle loop counter) and are left out.', '']
    if not res['probes']:
        return o + ['No probes were measured in this run.', '']
    low = [p for p in res['probes'] if p['cyc'] < quality.GLITCH]
    if len(low) > quality.PROBES_BAD * len(res['probes']):
        o += ['**Probes not usable**: %d of %d readings were impossible (more than 1 %% below one cycle per iteration); the readings below '
              'are shown for completeness only.' % (len(low), len(res['probes'])), '']
    elif low:
        o += ['%d of %d readings were left out as impossible (more than 1 %% below one cycle per iteration).' % (len(low), len(res['probes'])), '']
    items = []
    for fam, what, chain, unit in (
            ('win_rob_cX', 'Reorder buffer (nop fillers)', 40, 'instructions in flight'),
            ('win_gpr_cX', 'Integer register file (fillers: two-register lea and 8-byte loads into integer registers)', 40, 'in-flight integer results'),
            ('win_vec', 'Vector register file (fillers: 256-bit vpaddd and 256-bit loads)', 30, 'in-flight vector results'),
            ('win_vecx', 'Vector register file (fillers: 128-bit vpaddd only)', 30, 'in-flight vector results'),
            ('win_ld_cX', 'Load buffer (prefetch fillers)', 0, 'loads in flight'),
            ('win_st_cX', 'Store buffer (8-byte store fillers)', 0, 'stores in flight'),
            ('rs_alu_cX', 'Scheduler, ALU uops waiting on the chain (cmp fillers that read its result)', 0, 'waiting ALU uops'),
            ('rs_ld_cX', 'Scheduler, loads waiting on the chain (address from its result)', 0, 'waiting loads'),
            ('rs_st_cX', 'Scheduler, stores waiting on the chain (data from its result)', 0, 'waiting stores'),
            ('rs_free_cX', 'Control for the scheduler probes (the same cmp fillers, not waiting)', 0, 'fillers')):
        t = window_text(res, pk, fam, what, chain, unit)
        if t:
            items.append(t)
    sf = {n: cyc(res, n) for n in ('st_q_q0', 'st_q_d0', 'st_q_d4', 'st_q_d2', 'st_q_b3', 'st_d_w2', 'st_w_b1', 'st_x_d4', 'st_x_q8', 'st_x_x0',
                                   'ref_movd', 'st_y_x16', 'st_y_y0', 'st_4d_x', 'st_2q_x')}
    if all(sf.get(k) is not None for k in ('st_q_q0', 'st_q_d4', 'st_q_d2', 'st_q_b3')):
        items.append('Store-to-load forwarding (one round trip: store, load, and a 1-cycle add on the loaded value): a 4-byte load at offset 4 '
                     'inside an older 8-byte store takes %.1f cycles, at offset 2 %.1f, a byte at offset 3 %.1f (with movzx and add); the same '
                     '8 bytes at the same address %.1f%s.' % (sf['st_q_d4'], sf['st_q_d2'], sf['st_q_b3'], sf['st_q_q0'],
                                                              ' (consistent with memory renaming: the reload costs almost nothing)' if sf['st_q_q0'] < 2 else ''))
    if all(sf.get(k) is not None for k in ('st_x_d4', 'ref_movd', 'st_x_q8', 'st_x_x0')):
        items.append('A 16-byte vector store read back by a 4-byte integer load at offset 4: %.1f cycles per round trip (with the movd back, '
                     'which alone round-trips in %.1f); by an 8-byte load at offset 8: %.1f; by a 16-byte vector load-op at the same address: %.1f.'
                     % (sf['st_x_d4'], sf['ref_movd'], sf['st_x_q8'], sf['st_x_x0']))
    if sf.get('st_y_x16') is not None and sf.get('st_y_y0') is not None:
        items.append('256-bit store read back by a 128-bit load of its upper half: %.1f; the whole 256 bits: %.1f cycles per round trip.'
                     % (sf['st_y_x16'], sf['st_y_y0']))
    if sf.get('st_4d_x') is not None and sf.get('st_2q_x') is not None:
        items.append('Failed forwarding (the load needs several stores): a 16-byte load over four 4-byte stores takes %.1f cycles per round trip, '
                     'over two 8-byte stores %.1f.' % (sf['st_4d_x'], sf['st_2q_x']))
    t = [cyc(res, 'tfail_%d' % k) for k in (1, 2, 4)]
    w = [cyc(res, 'tfwd_%d' % k) for k in (1, 2, 4)]
    if None not in t and None not in w:
        items.append('Failed forwards back to back (k independent ones per iteration): %.1f / %.1f / %.1f cycles for k = 1 / 2 / 4, so one failed '
                     'forward every %.1f cycles (the median of cycles / k); the same loads forwarded successfully: %.1f / %.1f / %.1f.'
                     % (t[0], t[1], t[2], statistics.median([t[0], t[1] / 2, t[2] / 4]), w[0], w[1], w[2]))
    # counter-based readings
    evs = res['run'].get('probe_events') or {}
    untested = '' if events.tested(m['vendor'], m['family'], m['model']) else (
        ' The counter event codes used here were not tested on this CPU model (only on the three development machines): treat this '
        'reading as unverified.')
    if 'issued' in evs and 'executed' in evs and cyc(res, 'me_g_00') is not None:
        row = []
        for k in range(13):
            n = 'me_g_%02d' % k
            iss, exe = ev(res, n, evs['issued']), ev(res, n, evs['executed'])
            if iss is not None and exe is not None:
                row.append((k, exe - (iss - k)))
        if row:
            first = next((k for k, mv in row if k and mv >= 0.5), None)
            allk = row[-1][1]
            if first is None:
                s = 'no move was executed (12 moves: %.1f executed): consistent with every move being eliminated' % allk
            elif allk > 0.8 * row[-1][0]:
                s = 'moves are executed (12 moves: %.1f executed): consistent with no move elimination' % allk
            else:
                s = ('with up to %d moves none is executed, with %d one is (12 moves: %.1f executed): consistent with a limit on the moves '
                     'eliminated per rename group, the move in position %d of the iteration\'s first group not being eliminated'
                     % (first - 1, first, allk, first))
            items.append('Move elimination (12-instruction blocks whose first K instructions are register moves; moves executed = uops executed - '
                         '(uops issued - K)): %s. K: executed moves = %s.%s' % (s, ', '.join('%d: %.2f' % (k, mv) for k, mv in row), untested))
    elif cyc(res, 'me_g_00') is not None and cyc(res, 'me_g_06') is not None and cyc(res, 'me_g_12') is not None:
        items.append('Move elimination: needs the issued and executed uop counters, which this runner knows only for Intel Core CPUs; cycles per '
                     'iteration for K = 0 / 6 / 12 moves: %.2f / %.2f / %.2f.' % (cyc(res, 'me_g_00'), cyc(res, 'me_g_06'), cyc(res, 'me_g_12')))
    pts = probe_points(res, pk, 'small')
    if pts:
        one = [(off, p['cyc']) for off, p in pts if off + 21 <= 64]
        two = [(off, p['cyc']) for off, p in pts if off + 21 > 64]
        fmt = lambda xs: ', '.join('%d: %.2f' % (o_, c) for o_, c in xs)
        items.append('A 21-byte loop (4 adds, dec, jnz) by its start offset in a 64-byte line, cycles per iteration: within one line %s; across two '
                     'lines %s. Where the values at neighboring offsets jump between levels, the loop runs at one of several speeds per process, '
                     'so single offsets are not a property of the CPU.' % (fmt(one) or '-', fmt(two) or '-'))
    if cyc(res, 'fus_rr') is not None:
        r = evs.get('retired_ops')
        if r:
            ops = {n: (ev(res, n, r) - 1) / 4 for n in ('fus_mr', 'fus_rm', 'fus_rr', 'fus_mi') if ev(res, n, r) is not None}
            txt = lambda n: '%.2f' % ops[n] if n in ops else '?'
            items.append('Compare and branch fusion (ops retired per compare + never-taken branch): cmp mem, reg + jb %s; cmp reg, mem + jb %s; '
                         'cmp reg, reg + jb %s; cmp mem, imm + ja %s (1.00 is consistent with one fused op, 2.00 with two).%s'
                         % (txt('fus_mr'), txt('fus_rm'), txt('fus_rr'), txt('fus_mi'), untested))
        elif cyc(res, 'fus_mr') is not None:
            items.append('Compare and branch fusion: needs a retired-ops counter this runner does not know for this CPU; cycles per iteration '
                         'cmp mem, reg / cmp reg, reg: %.2f / %.2f.' % (cyc(res, 'fus_mr'), cyc(res, 'fus_rr')))
    aa, mm, am, ma = cyc(res, 'fa_add_add'), cyc(res, 'fa_mul_mul'), cyc(res, 'fa_add_mul'), cyc(res, 'fa_mul_add')
    if aa and mm and am and ma:
        la, lm = aa / 8, mm / 8
        items.append('Scalar FP latencies: addss to addss %.1f cycles, mulss to mulss %.1f; addss to mulss %.1f (%s), mulss to addss %.1f%s.'
                     % (la, lm, am / 4 - lm, 'an extra %.1f cycles after an add, consistent with a bypass delay after a fast add' % (am / 4 - lm - la)
                        if am / 4 - lm - la > 0.3 else 'no extra delay', ma / 4 - la,
                        ('; FMA to FMA %.1f' % (cyc(res, 'fa_fma_fma') / 8)) if cyc(res, 'fa_fma_fma') else ''))
    for sfx, form in (('y', 'vpcmpeqd ymm, ymm, ymm'), ('x', 'pcmpeqd xmm, xmm')):
        on = cyc(res, 'ones_%s_%s' % ('vpcmpeqd' if sfx == 'y' else 'pcmpeqd', sfx))
        dep, zero = cyc(res, 'ones_ref_dep_' + sfx), cyc(res, 'ones_ref_zero_' + sfx)
        if on and dep and zero:
            items.append('All-ones idiom %s: %.2f cycles per iteration against %.2f for a dependent first instruction and %.2f for the zero idiom: '
                         'consistent with %s.' % (form, on, dep, zero, 'its being recognized as independent of its source' if on < (dep + zero) / 2
                                                  else 'its being treated as dependent on its source'))
    li, la_ = cyc(res, 'lat_imul'), cyc(res, 'lat_add')
    if li and la_:
        items.append('Calibration: imul latency %.2f, add latency %.2f cycles%s.' % (li / 16, la_ / 16,
                     (', vmulpd ymm latency %.2f' % (cyc(res, 'lat_vmulpd') / 16)) if cyc(res, 'lat_vmulpd') else ''))
    o += ['- ' + esc(t) for t in items] + ['']
    return o


# ---------------------------------------------------------------------------------------------------------- the report
def lab_of(res, R):
    """the development machine of the same CPU model (vendor, family, model), if any"""
    m = res['machine']
    for k, v in (R or {}).get('cpus', {}).items():
        if (v['cpu']['vendor'], v['cpu']['family'], v['cpu']['model']) == (m['vendor'], m['family'], m['model']):
            return k
    return None


def build(res, root):
    pk = load_package(root)
    C = pk['corpus']
    loops = {x['id']: x for x in C['loops']}
    m = res['machine']
    q = quality.assess(res, C)  # re-derived (the same as the file's in a valid file): no reason text comes from the file
    o = ['# wuica-calibrate: %s' % code(m['model_name']), '',
         'Package %s, runner %s, %s mode, method %s; started %s, finished %s (UTC).%s' % (
             code(res['package']['version']), code(res['package']['runner']), known(res['run']['mode'], ('full', 'quick', 'probes-only', 'loops-only')),
             known(res['run']['method'], ('fixed-layout', 'benchmark')),
             code(res['run']['started_utc']), code(res['run']['finished_utc']),
             '' if res['package']['files_checked'] else ' The package files were not checked against SHA256SUMS (a development run).'), '']
    o += ['## Machine', '']
    hy = m.get('hybrid')
    mc = m['measuring_cpu']
    o += table(['', ''], [
        ['CPU', '%s (%s family %d model %d stepping %s)' % (code(m['model_name'], True), code(m['vendor'], True), m['family'], m['model'], m['stepping'])],
        ['Microcode', code(m['microcode'], True)], ['Kernel', code(m['kernel'], True)],
        ['Instruction set', '%s%s' % (known(m['isa_level'], LEVELS, True), '' if m['isa_used'] == m['isa_level'] else ' (this run used at most %s)' % known(m['isa_used'], LEVELS, True))],
        ['Extensions', code(', '.join(f for f in m['features'] if not f.startswith(('avx512f', 'avx512bw', 'avx512cd', 'avx512dq', 'avx512vl')) and f != 'hypervisor') or '-', True)],
        ['Hybrid', ('%d performance, %d efficiency logical CPUs' % (hy['p_logical'], hy['e_logical'])) if hy else 'no'],
        ['Measuring CPU', '%d (%s core, %d SMT sibling%s), governor %s, boost %s' % (mc['index'], known(mc['core_type'] or 'only one kind of', ('performance', 'efficiency', 'only one kind of'), True), mc['smt_siblings'],
                                                                                '' if mc['smt_siblings'] == 1 else 's', code(mc['governor'], True), known(mc['boost'], ('on', 'off', None), True))],
        ['Caches', code(', '.join('%s %s' % kv for kv in sorted(m['caches'].items())), True)],
        ['Virtual machine', 'yes' if m['virtual_machine'] else 'no'],
    ])
    o += ['', '## Quality: %s' % known(q['verdict'], ('usable', 'usable with warnings', 'not usable')), '']
    o += ['- ' + esc(r) for r in q['reasons']] if q['reasons'] else ['No problem found: the measuring CPU and its SMT sibling were free, the control '
                                                                    'loops repeated, the machine was quiet, and few loops failed by noise.']
    ck = q['checks']
    rows = []
    if 'interference' in ck:
        i = ck['interference']
        if i['running_share'] is not None:
            rows.append(['Measuring processes: share of their time they ran, preemptions', '%s, %.0f per second' % (pct(i['running_share']), i['preemptions_per_second'])])
        rows.append(['SMT sibling busy', pct(i['smt_sibling_busy'])])
        rows.append(['Other CPUs busy while measuring', '%s on average, the busiest %s' % (pct(i['other_cpus_busy']), pct(i['busiest_other_cpu']))])
    if 'frequency' in ck:
        f = ck['frequency']
        rows.append(['Clock (GHz) at start / after the loops / end', ' / '.join('%.2f' % v for v in f['ghz'].values())
                     + ('; it fell by %s' % pct(f['drop']) if f.get('drop', 0) > quality.CLOCK_DROP else '')])
    if 'control' in ck:
        rows.append(['Control loops, start against end', '%d loops, median change %s, largest %s, %d within 2 %%' % (
            ck['control']['loops'], pct(ck['control']['median_change']), pct(ck['control']['max_change']), round(ck['control']['within_2pct'] * ck['control']['loops']))])
    if 'loops' in ck:
        rows.append(['Loops failed by noise after the second pass', '%d of %d' % (ck['loops']['failed_by_noise'], ck['loops']['measured'])])
    if rows:
        o += [''] + table(['Check', 'Result'], [[esc(a), esc(b)] for a, b in rows])
    o += ['', 'A lower clock alone does not change these results (they count core cycles of loops whose data stays in the L1 cache); it is '
          'a problem only when the control loops moved with it. What these checks cannot detect: interference that lasts the whole run '
          'and that the CPU accounting does not show (a hypervisor\'s other guests, an SMT sibling the kernel does not report, a memory-'
          'bandwidth hog elsewhere). It shifts every value alike, so neither the acceptance rules nor the control loops see it.']
    # what was measured
    L = res['loops']
    st = collections.Counter(x['status'] for x in L)
    o += ['', '## Loops', '']
    if L:
        p2 = sum(1 for x in L if x['status'] == 'accepted' and x.get('pass') == 2)
        o.append('%d loops measured: %d accepted (%d of them in the second pass), %d rejected, %d unverified. Skipped: %d binaries (%d loops) '
                 'and %d probes, listed at the end.' % (len(L), st['accepted'], p2, st['rejected'], st['unverified'],
                                                         sum(1 for s in res['skipped'] if not s['unit'].startswith('probe ')),
                                                         sum(s['loops'] for s in res['skipped']), sum(1 for s in res['skipped'] if s['unit'].startswith('probe '))))
        why = collections.Counter(reason_kind(x['reason']) for x in L if x['status'] == 'rejected')
        if why:
            o += [''] + table(['Reason a loop was rejected (first pass, or the address check)', 'Loops'], [[esc(k), n] for k, n in why.most_common()])
        if res['run']['method'] == 'fixed-layout':
            lay = [x for x in L if x.get('layout_dependent')]
            trip = [x for x in L if (x['reason'] or '').startswith('trip-count')]
            o += ['', 'Method fixed-layout: each binary ran in %d processes with randomization off, its stack moved by %s bytes. A loop is '
                  'accepted when at least two layouts pass and agree within 1 %% (the largest value at most 1 %% above the smallest) and '
                  'that agreeing group is the largest; its value is the group\'s lower median. Equally large groups at different speeds '
                  'are rejected ("layouts disagree"). %d accepted loops run at speeds that differ by more than 5 %% between the processes '
                  '(layout-dependent: the stack position, or another state fixed per process); %d rejected loops fail the size-pair '
                  'rules the same way in every layout (trip-count dependent: no single steady-state value, not noise).'
                  % (len(res['run']['layouts']), ', '.join(map(str, res['run']['layouts'])), len(lay), len(trip))]
            dl = sorted((x for x in lay if loops[x['id']]['split'] == 'dev'), key=lambda x: -x['range'])
            if dl:
                o += ['', 'Layout-dependent development-split loops (cycles per iteration at each stack layout, then the second pass\'s; - = '
                      'failed the rules there; %d held-out loops are counted, not listed):' % (len(lay) - len(dl)), '']
                nl = max(len(x['per_layout']) for x in dl)
                heads = ['+%d B' % p for p in res['run']['layouts']]
                heads += ['2nd +%d B' % p for p in res['run']['layouts']][:nl - len(heads)]
                o += table(['Loop', 'Value', 'Range'] + heads,
                           [[code(x['id'], True), '%.2f' % x['cpi'], '%.0f %%' % (100 * x['range'])] + ['%.2f' % v if v else '-' for v in x['per_layout']]
                            + ['-'] * (nl - len(x['per_layout'])) for x in dl])
    else:
        o.append('No loops were measured in this run.')
    acc = [x for x in L if x['status'] == 'accepted']
    split = lambda x: loops[x['id']]['split']
    P = pk['predictions']
    R = pk['reference']
    lab = lab_of(res, R)
    if acc and P:
        o += model_section(acc, loops, P, lab, C, m['features_used'])
    o += [''] + probe_section(res, pk)
    if R and L and lab:
        ref = R['cpus'][lab]['loops']
        o += ['## Against the benchmark\'s own measurements on this CPU model (%s)' % lab, '']
        both = [x for x in acc if 'cpi' in ref.get(x['id'], {})]
        rows = []
        for name, xs in (('all', both), ('development', [x for x in both if split(x) == 'dev']), ('held out', [x for x in both if split(x) == 'heldout'])):
            dd = [abs(x['cpi'] / ref[x['id']]['cpi'] - 1) for x in xs]
            if dd:
                rows.append([name, len(dd)] + ['%.1f %%' % (100 * sum(1 for v in dd if v <= t) / len(dd)) for t in (0.01, 0.02, 0.05)])
        o += table(['Loops accepted by both', 'Count', 'within 1 %', 'within 2 %', 'within 5 %'], rows)
        here_only = [x for x in acc if 'why' in ref.get(x['id'], {})]
        there_only = [x for x in L if x['status'] != 'accepted' and 'cpi' in ref.get(x['id'], {})]
        o += ['', 'Accepted here, not by the benchmark: %d (%d held out); accepted by the benchmark, not here: %d (%d held out).' % (
            len(here_only), sum(1 for x in here_only if split(x) == 'heldout'), len(there_only), sum(1 for x in there_only if split(x) == 'heldout'))]
        rows = [[code(x['id'], True), 'accepted here (%.3f)' % x['cpi'], esc(ref[x['id']]['why'])] for x in here_only if split(x) == 'dev']
        rows += [[code(x['id'], True), esc('%s: %s' % (x['status'] if x['status'] in ('rejected', 'unverified') else 'other', reason_kind(x['reason']))),
                  'accepted (%.3f)' % ref[x['id']]['cpi']] for x in there_only if split(x) == 'dev']
        if rows:
            o += ['', 'Development-split loops on which the two disagree:', ''] + table(['Loop', 'This run', 'The benchmark'], rows)
        o.append('')
    if res['skipped']:
        o += ['## Skipped', '']
        c = collections.Counter(s['reason'] for s in res['skipped'])
        o += table(['Reason', 'Units'], [[code(k, True), n] for k, n in c.most_common()]) + ['']
    o += ['## Notes', '',
          '- The development and held-out split: the corpus divides its libraries into a development and a held-out set. For the three '
          'development machines (AMD Zen 3+, Intel Alder Lake, Intel Ice Lake-SP) the held-out set was used to test wuica\'s model '
          'rounds 11 and 12, and its per-loop measurements and predictions are public: they are in this package. The model round shipped '
          'here was tested on other loops (wuica\'s docs/ACCURACY.md). For any other CPU the split is a '
          'convention that whoever builds a model for it should follow (develop on the development loops, test once on the held-out ones). '
          'This report shows held-out loops in aggregate only to make following it easy, not to hide anything: the result file has every '
          'loop\'s raw measurements.',
          '- The result file (results.json) holds everything this report is built from; anyone can rebuild the same report from it with '
          '`kit/report.py`.', '']
    return '\n'.join(o) + '\n'


MIN_COVER, MIN_COMMON = 0.8, 0.5  # docs/METHOD.md, "Which model predicts this CPU best"


def coverage(corpus, P, eff):
    """each model's share of the corpus loops this CPU can run (its instruction sets: the same in every mode and run) that the model
    can be scored on"""
    run = report_runnable(corpus, eff)
    if not run:
        return {a: 0.0 for a in P['models']}
    need = {x['id']: needs_of(x) for x in run}
    return {a: sum(1 for x in run if scorable(P, x['id'], a, need[x['id']])) / len(run) for a in P['models']}


def report_runnable(corpus, eff):
    return events.runnable_loops(corpus, set(eff))


def needs_of(rec):
    return loop_needs(rec['asm']) | {'x86-64': set(), 'x86-64-v3': {'avx2', 'fma', 'bmi'}, 'x86-64-v4': {'avx2', 'fma', 'bmi', 'avx512'}}[rec['isa']]


def scorable(P, i, a, need):
    return 'tp' in P['loops'].get(i, {}).get(a, {}) and not (need & LACKS.get(a, set()))


def choose_sets(n_acc, own, cover):
    """which models are ranked, and on which loops. own: {model: set of the accepted loops it can be scored on}; cover: {model: its
    coverage of the corpus loops this CPU can run} (coverage()). A model covering less than MIN_COVER is set apart (its CPU cannot
    run that share of this CPU's code) and does not shape the common set; the others are ranked on the accepted loops all of them can
    score. When fewer than two models remain, or their common set holds fewer than MIN_COMMON of the accepted loops, every model is
    ranked on its own loops instead. Membership depends on the CPU's instruction sets only, not on the mode or on which loops were
    accepted. Returns (ranked models, set-apart models, common set or None for the fallback)."""
    if not n_acc:
        return [], sorted(own), None
    ranked = sorted(a for a in own if cover.get(a, 0) >= MIN_COVER)
    apart = sorted(a for a in own if a not in ranked)
    common = set.intersection(*(own[a] for a in ranked)) if ranked else set()
    if len(ranked) < 2 or len(common) < MIN_COMMON * n_acc:
        return sorted(own), [], None
    return ranked, apart, common


def model_section(acc, loops, P, lab, corpus=None, eff=()):
    """the models ranked on a common set of loops (choose_sets), each model's numbers on its own loops beside them, the models that
    cannot run much of this CPU's code apart; the misses of the best model on the ranking's loops"""
    need = {x['id']: loop_needs(loops[x['id']]['asm']) | {'x86-64': set(), 'x86-64-v3': {'avx2', 'fma', 'bmi'},
                                                          'x86-64-v4': {'avx2', 'fma', 'bmi', 'avx512'}}[loops[x['id']]['isa']] for x in acc}
    ok = lambda x, a: 'tp' in P['loops'].get(x['id'], {}).get(a, {}) and x['cpi'] > 0 and not (need[x['id']] & LACKS.get(a, set()))
    own = {a: [x for x in acc if ok(x, a)] for a in P['models']}
    cover = coverage(corpus, P, eff) if corpus is not None else {a: len(own[a]) / max(1, len(acc)) for a in P['models']}
    ranked, apart, common_ids = choose_sets(len(acc), {a: {x['id'] for x in own[a]} for a in P['models']}, cover)
    score = lambda xs, a: (stats([(round(P['loops'][x['id']][a]['tp'] + 0.0, 2), round(x['cpi'], 3)) for x in xs], [loops[x['id']]['lib'] for x in xs]),
                           stats([(round(P['loops'][x['id']][a]['tp'] + 0.0, 2), round(x['cpi'], 3)) for x in xs]))
    o = ['', '## Which model predicts this CPU best', '',
         'wuica %s\'s %d models, each at the loop\'s own alignment offset (predictions shipped in the package; measured values rounded to '
         '3 decimals, predictions to 2, as the benchmark scores them). A model is scored only on the loops its own CPU could run (no AVX-512 '
         'for the models of CPUs without it; no AVX2, FMA or BMI for SNB and IVB). Per library: each library weighs 1. Development and '
         'held-out loops together.' % (esc('%s (%s, commit %s)' % (P['wuica']['version'], P['wuica'].get('model', ''),
                                                                   (P['wuica'].get('commit') or '?')[:10])), len(P['models'])), '']
    if not acc or not any(own.values()):
        return o + ['No accepted loop can be scored.']
    if common_ids is not None:
        common = [x for x in acc if x['id'] in common_ids]
        o.append('The ranking uses the %d accepted loops (of %d) that all ranked models can score. A model is ranked when it can be '
                 'scored on at least %d %% of the corpus loops this CPU can run (decided by the CPU\'s instruction sets, so the same in '
                 'every mode); a model below that (its CPU lacks instructions much of this code uses) is listed apart and does not narrow '
                 'the ranking\'s loops. Each model\'s numbers on all the loops it can score are beside it.' % (len(common), len(acc), 100 * MIN_COVER))
    else:
        common = None
        o.append('Too few loops are common to the models here (fewer than two models can score %d %% of the corpus loops this CPU can '
                 'run, or the accepted loops they share are fewer than half of the %d), so each model is ranked on its own loops: the rows '
                 'are not measured on the same loops and compare less directly.' % (100 * MIN_COVER, len(acc)))
    o.append('')
    rows = []
    for a in ranked:
        cl, cp = score(common if common is not None else own[a], a) if (common if common is not None else own[a]) else (None, None)
        ol, op_ = score(own[a], a) if own[a] else (None, None)
        if cl:
            rows.append((cl['w10'], a, cl, cp, ol, op_))
    rows.sort(key=lambda r: (-r[0], r[1]))
    o += table(['Model', '<=10 % per library', '<=10 % per loop', '<=20 % per library', 'MAPE per library', 'Own loops', '<=10 % per library (own)'],
               [[a, '%.1f %%' % cl['w10'], '%.1f %%' % cp['w10'], '%.1f %%' % cl['w20'], '%.1f %%' % cl['mape'],
                 op_['n'] if op_ else 0, '%.1f %%' % ol['w10'] if ol else '-'] for _, a, cl, cp, ol, op_ in rows])
    if apart:
        o += ['', 'Models whose CPU cannot run a large part of these loops (scored on their own loops only, not ranked):', '']
        ap = []
        for a in apart:
            ol, op_ = score(own[a], a) if own[a] else (None, None)
            ap.append([a, 'cannot run %.0f %% of this CPU\'s corpus loops' % (100 * (1 - cover.get(a, 0))), op_['n'] if op_ else 0,
                       '%.1f %%' % ol['w10'] if ol else '-', '%.1f %%' % ol['mape'] if ol else '-'])
        o += table(['Model', 'Coverage', 'Own loops', '<=10 % per library (own)', 'MAPE per library (own)'], ap)
    if not rows:
        return o
    best = rows[0][1]
    basis = common if common is not None else own[best]
    o += ['', 'Best on %s (%d loops, %d libraries): **%s**.' % ('the common loops' if common is not None else 'its own loops',
                                                               rows[0][3]['n'], rows[0][2]['groups'], best)]
    if lab and best == lab:
        o.append('The %s model was itself developed on the benchmark\'s measurements of this CPU model (one of the three development '
                 'machines), so its lead here is partly by construction.' % best)
    elif lab:
        o.append('This CPU model is one of the three development machines; the %s model was developed on its measurements.' % lab)

    def err(x):
        p = round(P['loops'][x['id']][best]['tp'] + 0.0, 2)
        mm = round(x['cpi'], 3)
        return (p - mm) / mm
    dev = [x for x in basis if loops[x['id']]['split'] == 'dev']
    ho = [x for x in basis if loops[x['id']]['split'] == 'heldout']
    o += ['', '## Where %s misses' % best, '',
          'On the same loops as the ranking: development-split loops in detail, held-out loops as one aggregate row (see the note at '
          'the end). A miss is an error above 10 %; "too fast" means the model predicts fewer cycles than measured.', '']

    def row(name, xs):
        if not xs:
            return [name, 0, '-', '-', '-']
        e = [err(x) for x in xs]
        miss = [v for v in e if abs(v) > 0.10]
        return [name, len(xs), '%.1f %%' % (100 * sum(1 for v in e if abs(v) <= 0.10) / len(e)), '%.1f %%' % (100 * sum(abs(v) for v in e) / len(e)),
                '%d / %d' % (sum(1 for v in miss if v < 0), sum(1 for v in miss if v > 0))]
    rws = [row('development split, all', dev), row('held out, all (aggregate)', ho)]
    for lo, hi, name in SIZE_BUCKETS:
        rws.append(row('development, ' + name, [x for x in dev if lo <= loops[x['id']]['ninstr'] < hi]))
    for t in TAGS:
        rws.append(row('development, tag ' + t, [x for x in dev if t in loops[x['id']]['tags']]))
    rws.append(row('development, none of these tags', [x for x in dev if not set(loops[x['id']]['tags']) - {'>=40 instr'}]))
    o += table(['Loops', 'Count', '<=10 %', 'MAPE', 'misses too fast / too slow'], [[esc(r[0])] + r[1:] for r in rws])
    worst = sorted(dev, key=lambda x: -abs(err(x)))[:20]
    o += ['', '20 worst development-split loops:', '']
    o += table(['Library', 'Kernel', 'Build', 'Instr.', 'Measured', 'Predicted', 'Error', 'Model\'s bottleneck'],
               [[code(loops[x['id']]['lib'], True), code(loops[x['id']]['kernel'], True), code(loops[x['id']]['config'], True), loops[x['id']]['ninstr'],
                 '%.2f' % x['cpi'], '%.2f' % P['loops'][x['id']][best]['tp'], '%+.0f %%' % (100 * err(x)),
                 code(P['loops'][x['id']][best].get('bn', ''), True)] for x in worst])
    return o


def to_text(md):
    """the report as plain text for the terminal: tables aligned, markup removed, no control characters"""
    out, tbl = [], []

    def plain(c):
        c = c.replace('\\|', '\x00')
        c = re.sub(r'`([^`]*)`', r'\1', c).replace('**', '')
        c = re.sub(r'\\([\\`*_{}\[\]()#+!|<>~@])', r'\1', c).replace('&amp;', '&')
        return clean(c.replace('\x00', '|'))

    def flush():
        if not tbl:
            return
        rows = [r for r in tbl if not re.match(r'^\|[-:|]+\|$', r)]
        cells = [[plain(c.strip()) for c in re.split(r'(?<!\\)\|', r.strip()[1:-1])] for r in rows]
        w = [max(len(r[i]) if i < len(r) else 0 for r in cells) for i in range(max(len(r) for r in cells))]
        num = [all(NUMERIC.match(r[i]) for r in cells[1:] if i < len(r)) and len(cells) > 1 for i in range(len(w))]
        for k, r in enumerate(cells):
            if k == 0 and not any(r):
                continue
            out.append('  ' + '  '.join(c.rjust(w[i]) if num[i] and k else c.ljust(w[i]) for i, c in enumerate(r)).rstrip())
        tbl.clear()
    for line in md.split('\n'):
        if line.startswith('|'):
            tbl.append(line)
            continue
        flush()
        if line.startswith('#'):
            t = plain(line.lstrip('#').strip())
            out += [t, ('=' if line.startswith('# ') else '-') * len(t)]
        else:
            out.append(plain(line))
    flush()
    return '\n'.join(out)


def main(argv):
    import argparse
    import validate
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('results')
    ap.add_argument('--package', default=os.path.dirname(KIT), help='the package directory (default: the one this script is in)')
    ap.add_argument('--out', help='write the markdown report here')
    ap.add_argument('--text', action='store_true', help='print the plain-text form')
    a = ap.parse_args(argv)
    try:
        res = validate.load(a.results)
        errs = validate.validate(res, a.package)
    except validate.Invalid as e:
        errs = [str(e)]
    except (OSError, RecursionError, MemoryError) as e:
        errs = ['could not be read (%s)' % type(e).__name__]
    if errs:
        print('No report: the file is not a valid result file (validate.py):')
        for e in errs[:10]:
            print('  ' + ascii(e)[1:-1])
        return 1
    md = build(res, a.package)
    if a.out:
        with open(a.out, 'w') as f:
            f.write(md)
    print(to_text(md) if a.text else md, end='' if not a.text else '\n')
    return 0


if __name__ == '__main__':
    try:
        sys.exit(main(sys.argv[1:]))
    except KeyboardInterrupt:
        sys.exit(130)
    except BrokenPipeError:  # the output piped into a program that stopped reading
        os.dup2(os.open(os.devnull, os.O_WRONLY), sys.stdout.fileno())
        sys.exit(1)
