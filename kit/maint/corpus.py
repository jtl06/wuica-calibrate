#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""RL_HOSTS=host:ZEN3,host:ADL-P,host:ICX corpus.py WORK OUTDIR [ISA_SCAN.json LABFLAGS_DIR]: the experiment package's corpus files, from the benchmark's work folder (RL_WORK of rl.py) on the
maintainer's machine. Writes:

  OUTDIR/corpus.json      the corpus manifest: every redistributable scored loop (the rows of the benchmark's data file,
                          real_loops2.jsonl.gz, whose library is not `redistribute: false`) with what the runner needs to
                          accept it (instruction count, pointer steps, bytes per unit, sizes) and to report it (library,
                          kernel, configuration, address, bytes, split, domain, tags, instructions); the control loops,
                          the --quick binaries, and per binary the CPU features it needs (isa_scan.py's features of its own
                          code, less those proven unused: a feature that one of the benchmark's machines lacks although the
                          binary ran to completion there; LABFLAGS_DIR/flags_HOST.txt holds each machine's /proc/cpuinfo flags)
  OUTDIR/reference.json   the benchmark's own result for every corpus loop on its three machines: the accepted cycles per
                          iteration, or the reason it was not accepted there (failed a rule, not measured, or dropped by
                          address verification)

Nothing here runs wuica; the predictions are made by maint/predict.py."""
import collections, gzip, hashlib, json, os, sys

HERE = os.path.dirname(os.path.abspath(__file__))
RL = os.path.dirname(os.path.dirname(HERE))  # tools/real-loops (wuica) or the repository root (wuica-calibrate)
if os.path.isdir(os.path.join(RL, 'corpus')):
    RL = os.path.join(RL, 'corpus')
HO = os.path.join(RL, 'holdout') if os.path.isdir(os.path.join(RL, 'holdout')) else RL  # domains, configs and prov.d
# the benchmark's machines: the label of each and the CPU it is (as /proc/cpuinfo names it); RL_HOSTS maps the work folder's
# per-machine directory names to the labels, as for rl.py: RL_HOSTS=host:ZEN3,host:ADL-P,host:ICX
CPUS = {
    'ZEN3': {'vendor': 'AuthenticAMD', 'family': 25, 'model': 68, 'model_name': 'AMD Ryzen 7 7735U with Radeon Graphics'},
    'ADL-P': {'vendor': 'GenuineIntel', 'family': 6, 'model': 154, 'model_name': '12th Gen Intel(R) Core(TM) i7-12650H'},
    'ICX': {'vendor': 'GenuineIntel', 'family': 6, 'model': 106, 'model_name': 'Intel(R) Xeon(R) Gold 6314U CPU @ 2.30GHz'},
}
LABS = collections.OrderedDict((h, (lab, CPUS[lab])) for h, lab in (x.split(':') for x in os.environ.get('RL_HOSTS', '').split(',') if x))
QUICK_SHARE = 0.16  # --quick: about this share of the corpus's loops, stratified by domain and ISA level
CONTROL_PER_DOMAIN = 1
# loops found unsuitable as controls in the runner's lab tests (not used for anything else)
NOT_CONTROL = {'random123.gcc-O2-v3.aesni4x32': 'bimodal from one process to the next on the Zen 3+ machine (4.9 or 7-8 cycles per '
                                                'pass, all four size pairs agreeing each time)'}


def isa_of(cfg):
    return 'x86-64-v4' if cfg.endswith('-v4') else 'x86-64-v3' if '-v3' in cfg else 'x86-64'


def h(s):
    return hashlib.sha256(s.encode()).hexdigest()


def main(work, outdir, scan=None, flagsdir=None):
    if len(LABS) != 3:
        sys.exit('set RL_HOSTS to the three machines\' directory names in the work folder and their labels: host:ZEN3,host:ADL-P,host:ICX')
    prov = json.load(open(os.path.join(RL, 'provenance.json')))
    for f in sorted(os.listdir(os.path.join(HO, 'prov.d'))):
        prov.update(json.load(open(os.path.join(HO, 'prov.d', f))))
    doms = json.load(open(os.path.join(HO, 'domains.json')))['libraries']
    cfgs = {}
    for line in open(os.path.join(HO, 'configs.txt')):
        if line.strip() and not line.startswith('#'):
            name, cc, *flags = line.split()
            cfgs[name] = {'compiler': cc, 'flags': ' '.join(flags), 'isa': isa_of(name)}
    df = os.path.join(work, 'real_loops2.jsonl.gz')
    rows = [json.loads(l) for l in gzip.open(df, 'rt')][1:]
    loops = {('%s.%s' % (r['bin'], r['kernel'])): r for r in json.load(open(os.path.join(work, 'loops.json'))) if 'drop' not in r}
    V = json.load(open(os.path.join(work, 'verify.json')))
    out, ref = [], {lab: {} for lab, _ in LABS.values()}
    for row in rows:
        lib = row['lib']
        if prov[lib].get('redistribute') is False:
            continue
        r = loops[row['name']]
        assert r['hex'] == row['hex'] and r['offset'] == row['alignmentOffset']
        out.append(collections.OrderedDict([
            ('id', row['name']), ('lib', lib), ('bin', r['bin']), ('config', row['config']), ('isa', isa_of(row['config'])),
            ('kernel', r['kernel']), ('function', row['function']), ('address', r['address']), ('end', r['end']),
            ('offset', r['offset']), ('hex', r['hex']), ('ninstr', r['ninstr']), ('steps', r['steps']), ('ui', r['ui']),
            ('uo', r['uo']), ('n1', r['n1']), ('n2', r['n2']), ('split', row['split']), ('domain', row['domain']),
            ('tags', row['tags']), ('asm', r['asm'])]))
        for lab, _ in LABS.values():
            m = r.get('meas', {}).get(lab)
            s = V.get(row['name'], {}).get(lab)
            if m and s and s[0] >= 0.9:
                ref[lab][row['name']] = {'cpi': m['cpi'], 'pass': m.get('pass', 1), 'pairs': m['pairs'], 'verify': round(s[0], 4)}
            elif m:
                ref[lab][row['name']] = {'why': 'address verification: %s' % ('%.0f%% of samples in the loop' % (100 * s[0]) if s else 'not profiled')}
            else:
                ref[lab][row['name']] = {'why': r.get('why', {}).get(lab, 'not measured')}
    out.sort(key=lambda x: x['id'])
    # control loops: accepted in the first pass with all four size pairs and a spread of at most 0.5 % on all three machines,
    # verified there with >= 95 % of samples, no AVX-512; one per domain, the first by the sha256 of its id
    cand = collections.defaultdict(list)
    for x in out:
        if x['isa'] == 'x86-64-v4' or x['id'] in NOT_CONTROL:
            continue
        lab_ok = True
        for lab, _ in LABS.values():
            m = loops[x['id']].get('meas', {}).get(lab)
            v = ref[lab][x['id']]
            if not m or 'cpi' not in v or m.get('pass', 1) != 1 or m['pairs'] != 'ABCD' or m['spread'] > 0.005 or v['verify'] < 0.95:
                lab_ok = False
        if lab_ok:
            cand[x['domain']].append(x['id'])
    control = sorted(i for d in sorted(cand) for i in sorted(cand[d], key=h)[:CONTROL_PER_DOMAIN])
    # --quick: per (domain, ISA level), binaries in sha256 order until the loops they hold reach QUICK_SHARE of that stratum
    strata = collections.defaultdict(lambda: collections.defaultdict(int))
    for x in out:
        strata[(x['domain'], x['isa'])][x['bin']] += 1
    quick = []
    for k in sorted(strata):
        total, got = sum(strata[k].values()), 0
        for b in sorted(strata[k], key=h):
            if got >= QUICK_SHARE * total:
                break
            quick.append(b)
            got += strata[k][b]
    binaries = collections.OrderedDict()
    if scan:
        S = json.load(open(scan))
        labflags = {h: set(open(os.path.join(flagsdir, 'flags_%s.txt' % h)).read().split(':', 1)[1].split()) for h in LABS}
        for b in sorted({x['bin'] for x in out}):
            used = set(S[b])
            ran = [h for h in LABS if os.path.exists(os.path.join(work, 'results', 'meas', h, b + '.jsonl'))]
            unused = {f for f in used for h in ran if f not in labflags[h]}
            binaries[b] = collections.OrderedDict([('requires', sorted(used - unused)), ('proven_unused', sorted(unused)),
                                                   ('ran_on', [LABS[h][0] for h in ran])])
    libs = {}
    for lib in sorted({x['lib'] for x in out}):
        p = prov[lib]
        libs[lib] = {'name': p.get('name', lib), 'domain': doms[lib]['domain'], 'split': doms[lib]['split'], 'license': p['license'],
                     'source': p.get('url'), 'commit': p.get('commit')}
    corpus = collections.OrderedDict([
        ('format', 'wuica-loop-corpus 1'),
        ('source', {'benchmark': 'real-loop benchmark, scaled set (the wuica project)',
                    'datafile_sha256': hashlib.sha256(open(df, 'rb').read()).hexdigest()}),
        ('configs', cfgs), ('libraries', libs), ('control', control), ('quick', sorted(quick)), ('binaries', binaries), ('loops', out)])
    os.makedirs(outdir, exist_ok=True)
    with open(os.path.join(outdir, 'corpus.json'), 'w') as f:
        json.dump(corpus, f, indent=0, sort_keys=False)
        f.write('\n')
    reference = collections.OrderedDict([
        ('format', 'wuica-loop-reference 1'),
        ('note', 'the benchmark\'s accepted cycles per iteration (full precision; the data file rounds to 3 decimals) or the reason a loop was not accepted, per machine'),
        ('cpus', collections.OrderedDict((lab, {'cpu': ident, 'loops': collections.OrderedDict(sorted(ref[lab].items()))}) for lab, ident in LABS.values()))])
    with open(os.path.join(outdir, 'reference.json'), 'w') as f:
        json.dump(reference, f, indent=0)
        f.write('\n')
    nb = len({x['bin'] for x in out})
    print('%d loops (%s) in %d binaries; control %d loops; quick %d binaries, %d loops' % (
        len(out), dict(collections.Counter(x['split'] for x in out)), nb, len(control), len(quick),
        sum(1 for x in out if x['bin'] in set(quick))))


if __name__ == '__main__':
    main(*sys.argv[1:])
