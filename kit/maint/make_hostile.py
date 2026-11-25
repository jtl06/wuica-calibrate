#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""make_hostile.py FIXTURE.json OUTDIR: hostile and edited copies of a result file, for testing the validator and the report
(kit/tests/test_validate.py builds the same cases in memory). Each file's name says what it is; cases() returns
(name, bytes, expected substring of the validator's reason, or None for a file the validator cannot catch by design)."""
import copy, gzip, hashlib, io, json, os, sys

KIT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, KIT)


def rechecksum(r):
    r['checksum'] = hashlib.sha256(json.dumps({k: v for k, v in r.items() if k != 'checksum'}, sort_keys=True,
                                              separators=(',', ':')).encode()).hexdigest()
    return r


def dump(r, fix=True):
    return json.dumps(rechecksum(r) if fix else r).encode()


def first(r, status):
    return next(x for x in r['loops'] if x['status'] == status and x['pass1'])


def cases(base):
    out = []
    add = lambda name, data, why: out.append((name, data, why))
    r = copy.deepcopy(base)
    x = first(r, 'accepted')
    x['cpi'] *= 1.05
    add('edit_value_checksum_stale', dump(r, fix=False), 'checksum')
    add('edit_value', dump(r), 'do not follow')
    r = copy.deepcopy(base)
    for line in first(r, 'accepted')['pass1']:
        if line:
            for k in 'ABCD':
                line[k]['dcyc'] = [v * 0.5 for v in line[k]['dcyc']]
    add('edit_raw_unfixed', dump(r), 'do not follow')
    import accept
    sys.path.insert(0, KIT)
    corpus = json.load(open(os.path.join(os.path.dirname(KIT), 'data', 'corpus.json')))
    x = first(r, 'accepted')
    v, _ = accept.accept_fixed({l['id']: l for l in corpus['loops']}[x['id']], x['pass1'], x['pass2'])
    x.update(cpi=round(v['cpi'], 6), pair=v['pair'], pairs=v['pairs'], layouts=v['layouts'], per_layout=v['per_layout'], range=v['range'],
             layout_dependent=v['layout_dependent'])
    add('edit_raw_consistent', dump(r), None)  # raw measurements cannot be authenticated (docs/RESULT-FORMAT.md)
    r = copy.deepcopy(base)
    r['probes'][0]['cyc'] = 999.0
    add('edit_probe_raw', dump(r), None)  # a raw value within physical limits: cannot be authenticated
    r = copy.deepcopy(base)  # the second review's absurd_fast: every loop 100 times faster, derived fields consistent
    C = {l['id']: l for l in corpus['loops']}
    for x in r['loops']:
        for ln in (x['pass1'] or []) + (x['pass2'] or []):
            if ln:
                for k in 'ABCD':
                    ln[k]['dcyc'] = [round(d / 100, 4) for d in ln[k]['dcyc']]
                    ln[k]['cyc1'] = round(ln[k]['cyc1'] / 100, 4)
        st, why, v = __import__('validate').expected(C[x['id']], x, 'fixed-layout')
        for key in ('cpi', 'pass', 'pair', 'pairs', 'layouts', 'range', 'layout_dependent', 'per_layout'):
            x.pop(key, None)
        x.update(status=st, reason=why)
        if v:
            x.update(cpi=round(v['cpi'], 6), pass_=v['pass'], pair=v['pair'], pairs=v['pairs'], layouts=v['layouts'], range=v['range'],
                     layout_dependent=v['layout_dependent'], per_layout=v['per_layout'])
            x['pass'] = x.pop('pass_')
            x['verify'] = x['verify']
    import quality
    r['quality'] = quality.assess(r, corpus)
    add('absurd_fast', dump(r), 'physically impossible')
    r = copy.deepcopy(base)
    r['frequency']['start'].update(cycles=int(r['frequency']['start']['cycles'] * 1.9))
    r['frequency']['start']['ghz'] = round(r['frequency']['start']['cycles'] / r['frequency']['start']['cpu_seconds'] / 1e9, 4)
    r['quality'] = quality.assess(r, corpus)
    add('clock_9ghz', dump(r), 'implausible clock')
    r = copy.deepcopy(base)
    r['frequency']['start']['ghz'] = 0.1
    add('edit_freq', dump(r), 'clock does not follow')
    r = copy.deepcopy(base)
    r['machine']['model_name'] = 'X | y\n\n# Pwned @jtl06\n<img src="https://example.invalid/t.png"> [click](https://example.invalid) \x1b[31mRED\x1b[0m'
    r['machine']['kernel'] = '</td><script>alert(1)</script>'
    add('inject', dump(r), 'does not match')
    r = copy.deepcopy(base)
    r['skipped'].append({'unit': 'zstd.gcc-O2', 'reason': '<img src=x onerror=alert(1)> @jtl06 #1', 'loops': 1})
    add('inject_reason', dump(r), 'does not match')
    r = copy.deepcopy(base)
    r['log'].append({'t': 1.0, 'level': 'info', 'msg': 'opened /data/home2/alice/secret and /mnt/c/Users/Bob'})
    add('paths', dump(r), 'file path')
    r = copy.deepcopy(base)
    r['log'].append({'t': 1.0, 'level': 'info', 'msg': 'ran by alice@alice-laptop.example.com'})
    add('email', dump(r), 'e-mail')
    r = copy.deepcopy(base)
    r['log'].append({'t': 1.0, 'level': 'info', 'msg': 'MAC 00:11:22:33:44:55'})
    add('mac', dump(r), 'MAC')
    r = copy.deepcopy(base)
    r['log'].append({'t': 1.0, 'level': 'info', 'msg': 'from 192.168.1.20 and fe80::1ff:fe23:4567:890a'})
    add('ip', dump(r), 'address')
    r = copy.deepcopy(base)
    r['log'].append({'t': 1.0, 'level': 'info', 'msg': 'board serial 4C4C4544004A3510804CB2C04F4A5631'})
    add('serial', dump(r), 'hexadecimal')
    r = copy.deepcopy(base)
    r['log'].append({'t': 1.0, 'level': 'info', 'msg': 'C:\\Users\\Bob\\x'})
    add('windows_path', dump(r), 'Windows path')
    r = copy.deepcopy(base)
    r['machine']['kernel'] = '6.8.0-51-alice-laptop'
    add('kernel_local_version', dump(r), 'does not match')
    text = json.dumps(rechecksum(copy.deepcopy(base)))
    add('nan', text.replace('"cyc": %s' % json.dumps(base['probes'][0]['cyc']), '"cyc": NaN', 1).encode(), 'not a JSON number')
    add('infinity', text.replace('"cyc": %s' % json.dumps(base['probes'][0]['cyc']), '"cyc": Infinity', 1).encode(), 'not a JSON number')
    add('overflow', text.replace('"cyc": %s' % json.dumps(base['probes'][0]['cyc']), '"cyc": 1e400', 1).encode(), 'out of range')
    add('bigint', text.replace('"segments": 1', '"segments": 1' + '0' * 30, 1).encode(), 'out of range')
    add('duplicate_key', text.replace('"format": ', '"format": "x", "format": ', 1).encode(), 'duplicate key')
    add('deep', b'[' * 100000 + b']' * 100000, 'nested deeper')
    add('badutf8', b'{"format": "\xff\xfe"}', 'not UTF-8')
    add('truncated', text[:len(text) // 2].encode(), 'not complete JSON')
    add('not_object', b'[1, 2, 3]', 'not a JSON object')
    add('huge', b'{"pad": "' + b'x' * (33 << 20) + b'"}', 'larger than')
    bomb = io.BytesIO()
    with gzip.GzipFile(fileobj=bomb, mode='wb', mtime=0) as g:
        for _ in range(40):
            g.write(b' ' * (1 << 20))
    add('gzip_bomb', bomb.getvalue(), 'after decompression')
    add('gzip_truncated', gzip.compress(text.encode(), mtime=0)[:2000], 'gzip')
    r = copy.deepcopy(base)
    for line in first(r, 'accepted')['pass1']:  # the review's ZeroDivisionError: now a failed pair, and a changed value
        if line:
            line['A']['dcyc'] = [0] * 7
    add('zero_dcyc', dump(r), 'do not follow')
    r = copy.deepcopy(base)
    first(r, 'accepted')['pass1'][0]['A']['dcyc'] = []
    add('empty_dcyc', dump(r), 'fewer than 7')
    r = copy.deepcopy(base)
    r['control']['start'][0]['id'] = 'nope.gcc-O2.x'
    add('bad_control', dump(r), 'control')
    r = copy.deepcopy(base)
    r['run']['pairs'] = '9:9'
    add('pairs', dump(r), 'run.pairs')
    r = copy.deepcopy(base)
    r['probes'].append(copy.deepcopy(r['probes'][0]))
    add('probe_twice', dump(r), 'appears twice')
    r = copy.deepcopy(base)
    r['quality']['verdict'] = 'usable'
    r['quality']['reasons'] = []
    r['stages'][1]['busy'][str(r['environment']['sibling_cpus'][0])] = 1.0
    add('hidden_sibling', dump(r), 'quality')
    r = copy.deepcopy(base)
    r['unexpected'] = 1
    add('extra_field', dump(r), 'unexpected field')
    r = copy.deepcopy(base)
    r['format'] = 'wuica-calibrate-results 1.0'
    add('other_format', dump(r), 'format')
    return out


def main(fixture, outdir):
    base = json.load(open(fixture))
    os.makedirs(outdir, exist_ok=True)
    for name, data, why in cases(base):
        ext = '.json.gz' if name.startswith('gzip') else '.json'
        with open(os.path.join(outdir, name + ext), 'wb') as f:
            f.write(data)
        print('%s%s  expect: %s' % (name, ext, 'INVALID (%s)' % why if why else 'valid (raw edit: cannot be detected)'))


if __name__ == '__main__':
    main(*sys.argv[1:])
