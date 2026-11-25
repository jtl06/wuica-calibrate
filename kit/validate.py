#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""validate.py RESULTS.json[.gz] [--package DIR]: checks a wuica-calibrate result file (format wuica-calibrate-results 0.1; no
other). Exit status 0 if it is valid, 1 if it is not (with the reasons); it never ends with a traceback.

A result file is untrusted input. In this order:
  1. size and shape before parsing: at most MAX_BYTES (also after gzip decompression), strict UTF-8, nesting at most MAX_DEPTH;
  2. JSON that parses completely, without NaN, Infinity, out-of-range numbers or duplicate keys;
  3. the schema (results.schema.json): every field, its type, a pattern and a maximum length for every string, a range for every
     number, a maximum length for every array; no field the format does not define;
  4. the checksum over the content (it only shows that the file is intact; anyone can recompute it, so it is no tamper evidence);
  5. no string that looks private: a path, an e-mail address, a MAC or IP address, a long hexadecimal serial (private());
  6. with the package's corpus manifest and probe list (default: the package this script is in): the corpus and probe hashes
     match; every loop, control loop and probe is the package's and appears once; the method's constants (size pairs, layouts,
     verification) are the package's; the acceptance rules of the file's method (accept.py) re-derive each loop's status,
     value, reason and layout fields from its raw measurements; the clock readings agree with their cycles and seconds; the
     quality verdict, reasons and checks are re-derived from the file (quality.py).

What it guarantees: the file is well formed and within the limits above, every derived value is the one the rules give for
the raw measurements in the file, and the known private patterns are absent. What it cannot: tell whether the raw
measurements are what the machine produced (they cannot be authenticated; an edited raw value with consistent derived fields
passes), or detect private data that matches none of the patterns."""
import gzip, hashlib, io, json, math, os, re, sys

KIT = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, KIT)
FORMAT = 'wuica-calibrate-results 0.1'
MAX_BYTES = 32 << 20  # a full run is about 6 MB
MAX_DEPTH = 12  # the format nests 7 deep (loops[].pass1[].A.dcyc[])
# physical limits (docs/RESULT-FORMAT.md): no x86 core dispatches more than 8 operations per cycle, and fusing two instructions into
# one operation at most doubles that, so a loop or probe retiring more than 16 instructions per cycle is impossible (the highest
# seen on the development machines: 8.1 for a loop, 9.4 for a probe); clock readings outside 0.3-8 GHz are not a running CPU's
MAX_IPC, MAX_CPI, MAX_PROBE_CYC, MIN_GHZ, MAX_GHZ = 16.0, 1e5, 1e5, 0.3, 8.0
HASH_FIELDS = {('package', 'corpus_sha256'), ('package', 'probes_sha256'), ('checksum',)}


class Invalid(Exception):
    pass


# --------------------------------------------------------------------------------------------------------- reading
def read_bytes(path):
    """the file's bytes (decompressed if gzip), refusing more than MAX_BYTES before reading further"""
    with open(path, 'rb') as f:
        head = f.read(2)
        f.seek(0)
        src = gzip.GzipFile(fileobj=f) if head == b'\x1f\x8b' else f
        try:
            data = src.read(MAX_BYTES + 1)
        except (OSError, EOFError, ValueError) as e:
            raise Invalid('not a complete gzip file (%s)' % type(e).__name__)
    if len(data) > MAX_BYTES:
        raise Invalid('larger than %d MiB%s' % (MAX_BYTES >> 20, ' after decompression' if head == b'\x1f\x8b' else ''))
    return data


def depth_of(text):
    """the deepest nesting of arrays and objects, without parsing (strings skipped)"""
    d = m = 0
    instr = esc = False
    for ch in text:
        if instr:
            if esc:
                esc = False
            elif ch == '\\':
                esc = True
            elif ch == '"':
                instr = False
        elif ch == '"':
            instr = True
        elif ch in '[{':
            d += 1
            if d > m:
                m = d
                if m > MAX_DEPTH:
                    return m
        elif ch in ']}':
            d -= 1
    return m


def _pairs(kv):
    out = {}
    for k, v in kv:
        if k in out:
            raise Invalid('duplicate key %r' % ascii(k)[:40])
        out[k] = v
    return out


def _const(name):
    raise Invalid('%s is not a JSON number' % name)


def _float(s):
    v = float(s)
    if not math.isfinite(v):
        raise Invalid('number out of range: %s' % s[:30])
    return v


def _int(s):
    if len(s.lstrip('-')) > 19:
        raise Invalid('integer out of range: %s...' % s[:30])
    return int(s)


def parse(data):
    try:
        text = data.decode('utf-8')
    except UnicodeDecodeError as e:
        raise Invalid('not UTF-8 (byte %d)' % e.start)
    if depth_of(text) > MAX_DEPTH:
        raise Invalid('nested deeper than %d levels' % MAX_DEPTH)
    try:
        return json.loads(text, object_pairs_hook=_pairs, parse_constant=_const, parse_float=_float, parse_int=_int)
    except ValueError as e:
        raise Invalid('not complete JSON (%s)' % str(e)[:120])


def load(path):
    return parse(read_bytes(path))


# --------------------------------------------------------------------------------------------------------- schema
def _pattern(p):
    return p[:-1] + r'\Z' if p.endswith('$') and not p.endswith('\\$') else p


def check_schema(v, s, root, path, errs):
    if len(errs) > 50:
        return errs
    if '$ref' in s:
        return check_schema(v, root['$defs'][s['$ref'].split('/')[-1]], root, path, errs)
    if 'oneOf' in s:
        tries = [check_schema(v, sub, root, path, []) for sub in s['oneOf']]
        ok = [t for t in tries if not t]
        if len(ok) != 1:
            near = min((t for t in tries if t), key=lambda t: (t[0].startswith(path + ': expected'), len(t)), default=[])
            errs.append('%s: matches %d of the alternatives%s' % (path, len(ok), ' (nearest: %s)' % near[0] if near else ''))
        return errs
    if 'const' in s and v != s['const']:
        errs.append('%s: must be %r' % (path, s['const']))
    if 'enum' in s and not any(v == e and type(v) is type(e) for e in s['enum']):
        errs.append('%s: not one of the allowed values' % path)
    t = s.get('type')
    if t:
        ts = t if isinstance(t, list) else [t]
        okt = any((x == 'object' and isinstance(v, dict)) or (x == 'array' and isinstance(v, list)) or (x == 'string' and isinstance(v, str))
                  or (x == 'integer' and isinstance(v, int) and not isinstance(v, bool)) or (x == 'boolean' and isinstance(v, bool))
                  or (x == 'number' and isinstance(v, (int, float)) and not isinstance(v, bool)) or (x == 'null' and v is None) for x in ts)
        if not okt:
            errs.append('%s: expected %s' % (path, '/'.join(ts)))
            return errs
    if isinstance(v, dict):
        if 'maxProperties' in s and len(v) > s['maxProperties']:
            errs.append('%s: more than %d fields' % (path, s['maxProperties']))
            return errs
        for k in s.get('required', []):
            if k not in v:
                errs.append('%s: missing %s' % (path, k))
        props = s.get('properties', {})
        for k, x in v.items():
            if 'propertyNames' in s:
                pn = s['propertyNames']
                if len(k) > pn.get('maxLength', 64) or not re.search(_pattern(pn['pattern']), k):
                    errs.append('%s: field name %s not allowed' % (path, ascii(k)[:40]))
                    continue
            if k in props:
                check_schema(x, props[k], root, path + '.' + k, errs)
            elif s.get('additionalProperties') is False or 'additionalProperties' not in s and props:
                errs.append('%s: unexpected field %s' % (path, ascii(k)[:40]))
            elif isinstance(s.get('additionalProperties'), dict):
                check_schema(x, s['additionalProperties'], root, path + '.' + k, errs)
    if isinstance(v, list):
        if 'minItems' in s and len(v) < s['minItems']:
            errs.append('%s: fewer than %d items' % (path, s['minItems']))
        if 'maxItems' in s and len(v) > s['maxItems']:
            errs.append('%s: more than %d items' % (path, s['maxItems']))
            return errs
        if 'items' in s:
            for i, x in enumerate(v):
                check_schema(x, s['items'], root, '%s[%d]' % (path, i), errs)
    if isinstance(v, str):
        if 'maxLength' in s and len(v) > s['maxLength']:
            errs.append('%s: longer than %d characters' % (path, s['maxLength']))
        elif 'minLength' in s and len(v) < s['minLength']:
            errs.append('%s: shorter than %d characters' % (path, s['minLength']))
        elif 'pattern' in s and not re.search(_pattern(s['pattern']), v):
            errs.append('%s: %s does not match %s' % (path, ascii(v)[:60], s['pattern']))
    if isinstance(v, (int, float)) and not isinstance(v, bool):
        if 'minimum' in s and v < s['minimum']:
            errs.append('%s: below %s' % (path, s['minimum']))
        if 'maximum' in s and v > s['maximum']:
            errs.append('%s: above %s' % (path, s['maximum']))
    return errs


# ------------------------------------------------------------------------------------------------- private patterns
PRIVATE = [
    ('a file path', re.compile(r'(?:^|[^A-Za-z0-9_.~-])(?:/[A-Za-z0-9._~@%+=-]+){2,}')),  # /a/b: any absolute path of 2+ parts
    ('a file path', re.compile(r'(?:^|[^A-Za-z0-9_.-])/(?:home|Users|root|mnt|media|srv|tmp|var|data|opt|net|nfs|scratch|Volumes|private|run)\b')),
    ('a home-relative path', re.compile(r'(?:^|[\s\'"(=:,])~[A-Za-z0-9_.-]*/')),
    ('a Windows path', re.compile(r'(?:^|[^A-Za-z0-9])[A-Za-z]:[\\/]|\\\\[A-Za-z0-9._-]+\\')),
    ('an e-mail address', re.compile(r'[A-Za-z0-9._%+-]+@[A-Za-z0-9-]+(?:\.[A-Za-z0-9-]+)*\.[A-Za-z]{2,}\b')),
    ('a MAC address', re.compile(r'(?<![0-9A-Fa-f])[0-9A-Fa-f]{2}([:-])[0-9A-Fa-f]{2}(?:\1[0-9A-Fa-f]{2}){4}(?![0-9A-Fa-f])')),
    ('an IPv4 address', re.compile(r'(?<![0-9.])(?:(?:25[0-5]|2[0-4][0-9]|1?[0-9]?[0-9])\.){3}(?:25[0-5]|2[0-4][0-9]|1?[0-9]?[0-9])(?![0-9.])')),
    ('an IPv6 address', re.compile(r'(?<![0-9A-Za-z:])(?:[0-9A-Fa-f]{1,4}:){3,7}[0-9A-Fa-f]{1,4}(?![0-9A-Za-z:])')),
    ('an IPv6 address', re.compile(r'(?<![0-9A-Za-z:])(?:[0-9A-Fa-f]{1,4}(?::[0-9A-Fa-f]{1,4}){0,6})?::(?:[0-9A-Fa-f]{1,4}(?::[0-9A-Fa-f]{1,4}){0,6})?(?![0-9A-Za-z:])')),
    ('a UUID', re.compile(r'[0-9A-Fa-f]{8}-[0-9A-Fa-f]{4}-[0-9A-Fa-f]{4}-[0-9A-Fa-f]{4}-[0-9A-Fa-f]{12}')),
    ('a long hexadecimal number (a serial or an ID)', re.compile(r'(?<![0-9A-Za-z])(?:0x)?[0-9A-Fa-f]{12,}(?![0-9A-Za-z])')),
]


def private(s):
    """the kind of private data string s seems to hold, or None"""
    for what, rx in PRIVATE:
        if rx.search(s):
            return what
    return None


def strings(v, path=()):
    if isinstance(v, str):
        yield path, v
    elif isinstance(v, dict):
        for k, x in v.items():
            yield path + ('<key>',), k
            yield from strings(x, path + (k,))
    elif isinstance(v, list):
        for x in v:
            yield from strings(x, path)


# --------------------------------------------------------------------------------------------------------- checks
def checksum(res):
    body = {k: v for k, v in res.items() if k != 'checksum'}
    return hashlib.sha256(json.dumps(body, sort_keys=True, separators=(',', ':')).encode()).hexdigest()


def expected(rec, x, method):
    """(status, reason, value) the rules give for loop record x of the file"""
    import accept
    if method == 'fixed-layout':
        v, why = accept.accept_fixed(rec, x['pass1'] or [], x['pass2'])
    else:
        v, why = accept.accept(rec, x['pass1'], x['pass2'])
    ver = x['verify']
    if v and ver and 'share' in ver and not accept.verified(ver['share']):
        return 'rejected', 'address verification: %.0f%% of samples in the loop' % (100 * ver['share']), None
    if v and (not ver or 'share' not in ver):
        return 'unverified', 'address verification not done' + (': ' + ver['error'] if ver and 'error' in ver else ''), v
    if v:
        return 'accepted', None, v
    return 'rejected', why, None


def semantic(res, package, errs):
    import accept, events, quality
    root = package or os.path.dirname(KIT)
    cp = os.path.join(root, 'data', 'corpus.json')
    if not os.path.exists(cp):
        errs.append('(the corpus manifest %s was not found: the per-loop checks were not made)' % cp)
        return
    raw = open(cp, 'rb').read()
    if hashlib.sha256(raw).hexdigest() != res['package']['corpus_sha256']:
        errs.append('package.corpus_sha256: the file was made with another corpus than this package\'s')
        return
    corpus = json.loads(raw)
    pp = os.path.join(root, 'kit', 'probes', 'probes.json')
    if os.path.exists(pp):
        praw = open(pp, 'rb').read()
    else:  # a repository checkout: the list the generator writes (package.sh runs it), byte for byte
        sys.path.insert(0, os.path.join(KIT, 'probes'))
        import gen
        praw = gen.listing().encode()
    if hashlib.sha256(praw).hexdigest() != res['package']['probes_sha256']:
        errs.append('package.probes_sha256: the file was made with another probe list than this package\'s')
    probes = {p['name'] for p in json.loads(praw)['probes']}
    run, m = res['run'], res['machine']
    method = run['method']
    if run['options']['method'] != method:
        errs.append('run.method and run.options.method differ')
    o = run['options']
    mode = 'quick' if o['quick'] else 'probes-only' if o['probes_only'] else 'loops-only' if o['loops_only'] else 'full'
    if sum((o['quick'], o['probes_only'], o['loops_only'])) > 1 or mode != run['mode']:
        errs.append('run.mode does not follow from run.options')
    if run['pairs'] != accept.PAIRS:
        errs.append('run.pairs: not the size pairs of this package (%s)' % accept.PAIRS)
    if run['verify'] != {'seconds': accept.VERIFY_SECONDS, 'period': accept.VERIFY_PERIOD, 'share': accept.VERIFY_SHARE}:
        errs.append('run.verify: not the address-verification constants of this package')
    if run['layouts'] != (list(accept.LAYOUT_PADS) if method == 'fixed-layout' else None):
        errs.append('run.layouts: not the layouts of method %s' % method)
    if run['probe_events'] != events.probe_events(m['vendor'], m['family'], m['model']):
        errs.append('run.probe_events: not the events this package uses for this CPU')
    if run['finished_utc'] < run['started_utc']:
        errs.append('run.finished_utc is before run.started_utc')
    lv = ['x86-64', 'x86-64-v2', 'x86-64-v3', 'x86-64-v4']
    if lv.index(m['isa_used']) > lv.index(m['isa_level']) or not set(m['features_used']) <= set(m['features']):
        errs.append('machine: the instruction set used exceeds the one the CPU has')
    if m['measuring_cpu']['index'] != o['cpu'] or m['measuring_cpu']['index'] >= m['logical_cpus']:
        errs.append('machine.measuring_cpu.index does not match run.options.cpu or the CPU count')
    # loops
    loops = {x['id']: x for x in corpus['loops']}
    seen = set()
    nl = len(accept.LAYOUT_PADS)
    for i, x in enumerate(res['loops']):
        if len(errs) > 50:
            return
        w = '$.loops[%d] (%s)' % (i, x['id'])
        if x['id'] not in loops:
            errs.append(w + ': not a corpus loop')
            continue
        if x['id'] in seen:
            errs.append(w + ': appears twice')
            continue
        seen.add(x['id'])
        rec = loops[x['id']]
        p1, p2 = x['pass1'], x['pass2']
        if method == 'fixed-layout':
            if (p1 is not None and not (isinstance(p1, list) and len(p1) == nl)) or (p2 is not None and not (isinstance(p2, list) and len(p2) == nl)):
                errs.append(w + ': method fixed-layout needs one line (or null) per layout in each pass')
                continue
            if p2 is not None and (p1 is None or accept.accept_layouts(rec, p1)[0] is not None
                                   or not accept.second_pass(accept.accept_layouts(rec, p1)[1])):
                errs.append(w + ': a second pass for a loop that did not fail its first pass by noise')
                continue
        else:
            if isinstance(p1, list) or isinstance(p2, list):
                errs.append(w + ': method benchmark has one line per pass')
                continue
        st, why, v = expected(rec, x, method)
        if x['status'] != st or x['reason'] != why:
            errs.append('%s: status and reason do not follow from its measurements (expected %s: %s)' % (w, st, why))
            continue
        keys = ('cpi', 'pass', 'pair', 'pairs', 'layouts', 'range', 'layout_dependent', 'per_layout')
        if v:
            want = {'cpi': round(v['cpi'], 6), 'pass': v['pass'], 'pair': v['pair'], 'pairs': v['pairs']}
            if 'layouts' in v:
                want.update(layouts=v['layouts'], range=v['range'], layout_dependent=v['layout_dependent'], per_layout=v['per_layout'])
            got = {k: x[k] for k in keys if k in x}
            if got != want:
                errs.append('%s: the accepted value or its layout fields do not follow from its measurements' % w)
        elif any(k in x for k in keys):
            errs.append('%s: a rejected loop carries an accepted value' % w)
        if v and x.get('cpi'):
            if rec['ninstr'] / x['cpi'] > MAX_IPC:
                errs.append('%s: physically impossible: %.1f instructions per cycle (%d instructions at %.4f cycles per iteration; no x86 '
                            'core retires more than %d)' % (w, rec['ninstr'] / x['cpi'], rec['ninstr'], x['cpi'], MAX_IPC))
            elif x['cpi'] > MAX_CPI:
                errs.append('%s: implausible: %.0f cycles per iteration' % (w, x['cpi']))
    # probes
    pn = set()
    evs = set(run['probe_events'].values())
    for i, p in enumerate(res['probes']):
        if probes is not None and p['name'] not in probes:
            errs.append('$.probes[%d]: %s is not a probe of this package' % (i, p['name']))
        if p['name'] in pn:
            errs.append('$.probes[%d]: %s appears twice' % (i, p['name']))
        pn.add(p['name'])
        if not set(p['ev']) <= evs:
            errs.append('$.probes[%d]: a counter value for an event the run did not use' % i)
        if not (0 <= p['cyc'] <= MAX_PROBE_CYC and 0 <= p['ins'] <= MAX_PROBE_CYC) or (p['cyc'] >= 0.99 and p['ins'] / p['cyc'] > MAX_IPC):
            errs.append('$.probes[%d] (%s): physically impossible values (%.4f cycles, %.4f instructions per iteration)' % (i, p['name'], p['cyc'], p['ins']))
    # control loops
    c = res['control']
    if not set(c['loops']) <= set(corpus['control']) or len(set(c['loops'])) != len(c['loops']):
        errs.append('control.loops: not control loops of the corpus, or repeated')
    for k in ('start', 'end'):
        ids = [y['id'] for y in c[k]]
        if not set(ids) <= set(c['loops']) or len(set(ids)) != len(ids):
            errs.append('control.%s: a line for a loop not in control.loops, or repeated' % k)
    # clock readings
    for k, f in res['frequency'].items():
        if not (0 < f['cpu_seconds'] <= 1.05 * f['seconds'] + 0.01) or abs(f['ghz'] - f['cycles'] / f['cpu_seconds'] / 1e9) > 0.001:
            errs.append('frequency.%s: the clock does not follow from its cycles and seconds' % k)
        elif not MIN_GHZ <= f['ghz'] <= MAX_GHZ:
            errs.append('frequency.%s: implausible clock (%.2f GHz)' % (k, f['ghz']))
    for i, s in enumerate(res['stages']):
        if s['child_seconds'] > 1.05 * s['seconds'] + 1 or s['child_cpu_seconds'] > 1.5 * s['child_seconds'] + 1:
            errs.append('$.stages[%d]: the processes\' times exceed the stage\'s' % i)
    # quality
    q = quality.assess(res, corpus)
    if q != res['quality']:
        errs.append('quality: the verdict, reasons or checks do not follow from the file (expected %s)' % q['verdict'])


def validate(res, package=None):
    """the list of problems of a parsed result file ([] if valid); never raises"""
    try:
        root = json.load(open(os.path.join(KIT, 'results.schema.json')))
        if not isinstance(res, dict):
            return ['$: not a JSON object']
        if res.get('format') != FORMAT:
            return ['format: not %r (this validator checks that format only)' % FORMAT]
        errs = check_schema(res, root, root, '$', [])
        if errs:
            return errs[:50]
        if checksum(res) != res['checksum']:
            errs.append('checksum: the content does not match its checksum (the file was changed or damaged after the run)')
        for path, s in strings(res):
            if path in HASH_FIELDS:
                continue
            what = private(s)
            if what:
                errs.append('%s: a string holds what looks like %s: %s' % ('.'.join(p for p in path) or '$', what, ascii(s)[:80]))
                break
        semantic(res, package, errs)
        return errs[:50]
    except Exception as e:  # any failure on a hostile file is a reason, not a crash
        return ['the file could not be checked (%s: %s)' % (type(e).__name__, ascii(str(e))[:120])]


def main(argv):
    import argparse
    ap = argparse.ArgumentParser(description='check a wuica-calibrate result file (format %s; results.json or results.json.gz)' % FORMAT)
    ap.add_argument('results')
    ap.add_argument('--package', help='the package directory (default: the one this script is in)')
    a = ap.parse_args(argv)
    try:
        res = load(a.results)
        errs = validate(res, a.package)
    except Invalid as e:
        errs = [str(e)]
    except RecursionError:
        errs = ['nested too deeply']
    except (OSError, MemoryError) as e:
        errs = ['could not be read (%s)' % type(e).__name__]
    except Exception as e:
        errs = ['the file could not be checked (%s)' % type(e).__name__]
    if errs:
        print('INVALID:')
        for e in errs:
            print('  ' + ascii(e)[1:-1])
        return 1
    print('valid: %s, %d loops, %d probes, quality: %s' % (res['format'], len(res['loops']), len(res['probes']), res['quality']['verdict']))
    return 0


if __name__ == '__main__':
    try:
        sys.exit(main(sys.argv[1:]))
    except KeyboardInterrupt:
        sys.exit(130)
    except BrokenPipeError:  # the output piped into a program that stopped reading
        os.dup2(os.open(os.devnull, os.O_WRONLY), sys.stdout.fileno())
        sys.exit(1)
