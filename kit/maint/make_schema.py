#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""make_schema.py OUT: writes kit/results.schema.json, the JSON schema of the result file (format wuica-calibrate-results 0.1).
Edit the schema here and regenerate it: python3 kit/maint/make_schema.py kit/results.schema.json"""
import json, sys
TEXT = r'^[ -~]*$'  # printable ASCII only: no control characters, no escapes, no non-ASCII
def s(pattern=TEXT, maxlen=200, minlen=0, null=False):
    d = {'type': ['string', 'null'] if null else 'string', 'pattern': pattern, 'maxLength': maxlen}
    if minlen: d['minLength'] = minlen
    return d
def i(lo, hi, null=False):
    return {'type': ['integer', 'null'] if null else 'integer', 'minimum': lo, 'maximum': hi}
def n(lo, hi, null=False):
    return {'type': ['number', 'null'] if null else 'number', 'minimum': lo, 'maximum': hi}
def arr(items, hi, lo=0):
    d = {'type': 'array', 'items': items, 'maxItems': hi}
    if lo: d['minItems'] = lo
    return d
def obj(props, required=None, extra=False):
    d = {'type': 'object', 'additionalProperties': extra, 'properties': props}
    d['required'] = list(props) if required is None else required
    return d
def omap(key, val, hi):
    return {'type': 'object', 'propertyNames': {'pattern': key, 'maxLength': 16}, 'additionalProperties': val, 'maxProperties': hi}
ref = lambda name: {'$ref': '#/$defs/' + name}
CPU = '^[0-9]{1,4}$'
ID = '^[A-Za-z0-9_+-]{1,40}\\.[A-Za-z0-9_+-]{1,40}\\.[A-Za-z0-9_+-]{1,80}$'
BIN = '^[A-Za-z0-9_+-]{1,40}\\.[A-Za-z0-9_+-]{1,40}$'
defs = {
    'sha256': s('^[0-9a-f]{64}$', 64),
    'utc': s('^[0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9]{2}:[0-9]{2}:[0-9]{2}Z$', 20),
    'level': {'enum': ['x86-64', 'x86-64-v2', 'x86-64-v3', 'x86-64-v4']},
    'event': s('^0x[0-9a-f]{4}$', 6),
    'busy': omap(CPU, n(0, 1), 8192),
    'freq': obj({'cycles': i(0, 10 ** 13), 'seconds': n(0, 100), 'cpu_seconds': n(0, 100), 'ghz': n(0, 20)}),
    'pair': obj({'n1': i(1, 10 ** 9), 'n2': i(1, 10 ** 9), 'dcyc': arr(n(-1e12, 1e12), 7, 7), 'cyc1': n(-1e12, 1e12),
                 'dins': n(-1e12, 1e12), 'ins1': n(-1e12, 1e12), 'dmiss': n(-1e9, 1e9), 'miss1': n(-1e9, 1e9)}),
    'meas': obj({'k': i(1, 10 ** 9), 'A': ref('pair'), 'B': ref('pair'), 'C': ref('pair'), 'D': ref('pair')}),
    'control_meas': obj({'id': s(ID, 150), 'k': i(1, 10 ** 9), 'A': ref('pair'), 'B': ref('pair'), 'C': ref('pair'), 'D': ref('pair')}),
    'lines': {'oneOf': [{'type': 'null'}, ref('meas'), arr({'oneOf': [{'type': 'null'}, ref('meas')]}, 8, 1)]},
    'verify': {'oneOf': [{'type': 'null'},
                         obj({'share': n(0, 1), 'samples': i(0, 10 ** 8), 'lost': i(0, 10 ** 10), 'exit': i(-64, 255)}),
                         obj({'error': s('^[A-Za-z0-9 _():.,\'\\[\\]-]{1,160}$', 160)})]},
}
loop = obj({'id': s(ID, 150), 'pass1': ref('lines'), 'pass2': ref('lines'), 'status': {'enum': ['accepted', 'rejected', 'unverified']},
            'reason': s(TEXT, 400, null=True), 'cpi': n(0, 1e7), 'pass': {'enum': [1, 2]}, 'pair': s('^[A-D]$', 1),
            'pairs': s('^[A-D]{2,4}$', 4), 'layouts': s('^[0-8]/[0-8]$', 3), 'range': n(0, 1e7), 'layout_dependent': {'type': 'boolean'},
            'per_layout': arr(n(0, 1e7, null=True), 8, 1), 'verify': ref('verify')},
           required=['id', 'pass1', 'pass2', 'status', 'reason', 'verify'])
schema = {
    '$schema': 'https://json-schema.org/draft/2020-12/schema',
    '$comment': ('SPDX-License-Identifier: MIT. The result file of wuica-calibrate (kit/runner.py), format \'wuica-calibrate-results 0.1\' '
                 '(a pre-release format: it may change before 1.0). Every string has a pattern and a maximum length, every number a range, '
                 'every array a maximum length; kit/validate.py also caps the file size (32 MiB) and the nesting depth before parsing, '
                 'refuses NaN, Infinity and duplicate keys, checks this schema, and then re-derives what the runner decided. '
                 'Only the keywords type, enum, const, pattern, minLength, maxLength, minimum, maximum, minItems, maxItems, '
                 'maxProperties, propertyNames, required, properties, additionalProperties, items, oneOf and $ref are used.'),
    'title': 'wuica-calibrate-results 0.1',
    '$defs': defs,
}
schema.update(obj({
    'format': {'const': 'wuica-calibrate-results 0.1'},
    'package': obj({'version': s('^([0-9]{1,3}\\.[0-9]{1,3}\\.[0-9]{1,3}|development)$', 16),
                    'runner': s('^([0-9]{1,3}\\.[0-9]{1,3}\\.[0-9]{1,3}|development)$', 16),
                    'corpus_sha256': ref('sha256'), 'probes_sha256': ref('sha256'), 'files_checked': {'type': 'boolean'}}),
    'run': obj({
        'mode': {'enum': ['full', 'quick', 'probes-only', 'loops-only']},
        'options': obj({'cpu': i(0, 8191), 'isa': {'enum': [None, 'v1', 'v2', 'v3', 'v4']}, 'quick': {'type': 'boolean'},
                        'probes_only': {'type': 'boolean'}, 'loops_only': {'type': 'boolean'}, 'method': {'enum': ['fixed-layout', 'benchmark']}}),
        'method': {'enum': ['fixed-layout', 'benchmark']},
        'layouts': {'oneOf': [{'type': 'null'}, arr(i(0, 65536), 8, 1)]},
        'started_utc': ref('utc'), 'finished_utc': ref('utc'), 'segments': i(1, 1000),
        'pairs': s('^[0-9.:,]{1,64}$', 64),
        'verify': obj({'seconds': n(0, 100), 'period': i(1, 10 ** 9), 'share': n(0, 1)}),
        'probe_events': obj({'issued': ref('event'), 'executed': ref('event'), 'retired_ops': ref('event')}, required=[]),
    }),
    'machine': obj({
        'vendor': s('^[A-Za-z]{1,16}$', 16, null=True), 'family': i(0, 4095), 'model': i(0, 4095), 'stepping': i(0, 255, null=True),
        'model_name': s('^[A-Za-z0-9 ()@.,/+_:-]{0,96}$', 96, null=True), 'microcode': s('^0x[0-9a-f]{1,16}$', 18, null=True),
        'kernel': s('^[0-9]{1,3}(\\.[0-9]{1,4}){1,3}(-[0-9]{1,6})?$', 32), 'arch': {'const': 'x86_64'}, 'logical_cpus': i(1, 8192),
        'isa_level': ref('level'), 'isa_used': ref('level'), 'features': arr(s('^[a-z0-9_]{1,24}$', 24), 64),
        'features_used': arr(s('^[a-z0-9_]{1,24}$', 24), 64),
        'hybrid': {'oneOf': [{'type': 'null'}, obj({'p_logical': i(0, 8192), 'e_logical': i(0, 8192)})]},
        'smt_active': {'enum': ['0', '1', None]}, 'caches': omap('^L[1-4][di]?$', s('^[0-9]{1,8}[KMG]?$', 9), 8),
        'virtual_machine': {'type': 'boolean'}, 'perf_event_paranoid': s('^-?[0-9]{1,2}$', 3, null=True),
        'perf_event_max_sample_rate': s('^[0-9]{1,9}$', 9, null=True), 'python': s('^[0-9]{1,2}\\.[0-9]{1,3}\\.[0-9]{1,3}[a-z0-9+]{0,8}$', 16),
        'measuring_cpu': obj({'index': i(0, 8191), 'core_type': {'enum': ['performance', 'efficiency', None]}, 'smt_siblings': i(0, 8),
                              'governor': s('^[a-z0-9_-]{1,24}$', 24, null=True), 'boost': {'enum': ['on', 'off', None]}}),
    }),
    'environment': obj({'load_average': arr(n(0, 1e5), 3, 3), 'busy_at_start': ref('busy'), 'sibling_cpus': arr(i(0, 8191), 8),
                        'sampling': {'type': 'boolean'},
                        'sampling_detail': obj({'errno': i(0, 4095), 'error': s('^[A-Za-z0-9 _():.,-]{1,120}$', 120)}, required=[])}),
    'loops': arr(loop, 4000),
    'probes': arr(obj({'name': s('^[a-z0-9_]{1,40}$', 40), 'cyc': n(-1e6, 1e6), 'ins': n(-1e6, 1e6),
                       'ev': omap('^0x[0-9a-f]{4}$', n(-1e6, 1e6), 8)}), 2000),
    'control': obj({'loops': arr(s(ID, 150), 64), 'start': arr(ref('control_meas'), 64), 'end': arr(ref('control_meas'), 64)}),
    'frequency': obj({'start': ref('freq'), 'after_loops': ref('freq'), 'end': ref('freq')}, required=[]),
    'stages': arr(obj({'stage': {'enum': ['control_start', 'loops_pass1', 'loops_pass2', 'probes', 'control_end']}, 'seconds': n(0, 1e6),
                       'child_seconds': n(0, 1e6), 'child_cpu_seconds': n(0, 1e6), 'busy': ref('busy'),
                       'involuntary_switches': i(0, 10 ** 10), 'voluntary_switches': i(0, 10 ** 10), 'complete': {'type': 'boolean'}}), 200),
    'skipped': arr(obj({'unit': s('^(probe [a-z0-9_]{1,40}|[A-Za-z0-9_+-]{1,40}\\.[A-Za-z0-9_+-]{1,40})$', 90), 'reason': s('^the CPU lacks [a-z0-9_]{1,24}(, [a-z0-9_]{1,24}){0,15}$', 300),
                        'loops': i(0, 10000)}), 4000),
    'log': arr(obj({'t': n(0, 1e7), 'level': {'enum': ['info', 'warning', 'error']}, 'msg': s(TEXT, 600),
                    'unit': s('^[A-Za-z0-9_.+ -]{1,120}$', 120), 'stage': s('^[a-z0-9_]{1,24}$', 24), 'loops': i(0, 10000)},
                   required=['t', 'level', 'msg']), 20000),
    'quality': obj({'verdict': {'enum': ['usable', 'usable with warnings', 'not usable']}, 'reasons': arr(s(TEXT, 600, 1), 40),
                    'checks': {'type': 'object', 'maxProperties': 16}}),
    'checksum': ref('sha256'),
}))
json.dump(schema, open(sys.argv[1], 'w'), indent=1)
open(sys.argv[1], 'a').write('\n')
