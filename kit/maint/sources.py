#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""sources.py CLONES.tsv OUT.json: the source manifest that fetch.sh reads: every source tree the redistributed corpus is built
from (the build lines' directories, and the second trees they include with ../NAME), with the repository and the commit it was
built at, and the steps that generate files the build needs. CLONES.tsv: lines "DIR<TAB>ORIGIN<TAB>COMMIT<TAB>SHALLOW" listed on
the build machine from its clones (git remote get-url origin; git rev-parse HEAD). Libraries marked redistribute: false are listed
with "redistribute": false: they are not built for the package, but licenses.py checks every library of the build lines. Trees without a repository (xoshiro) list their files with a download URL and the sha256 the provenance records."""
import collections, json, os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
RL = os.path.dirname(os.path.dirname(HERE))
if os.path.isdir(os.path.join(RL, 'corpus')):
    RL = os.path.join(RL, 'corpus')
HO = os.path.join(RL, 'holdout') if os.path.isdir(os.path.join(RL, 'holdout')) else RL

# files generated in a checkout before the build (the provenance's "files" notes say how each was made)
PREPARE = {
    'crcany': 'make crcall && ./crcall < allcrcs-abbrev.txt',
    'sleef': ('CC=gcc-15 cmake -S . -B build-inline -DCMAKE_INSTALL_PREFIX=$PWD/build-inline/inst -DSLEEF_BUILD_INLINE_HEADERS=ON '
              '-DSLEEF_BUILD_TESTS=OFF -DSLEEF_ENABLE_TESTER4=OFF -DSLEEF_BUILD_SHARED_LIBS=OFF -DSLEEF_ENABLE_OPENMP=OFF '
              '-DSLEEF_ENABLE_TLFLOAT=OFF -DSLEEF_ENABLE_SSE2=ON > /dev/null 2>&1; make -C build-inline inline_headers_util > /dev/null'),
}


def build_lines():
    files = [os.path.join(RL, 'libs.txt')] + [os.path.join(HO, 'libs.d', f) for f in sorted(os.listdir(os.path.join(HO, 'libs.d')))]
    for f in files:
        for line in open(f):
            if line.startswith('#') or '|' not in line:
                continue
            lib, d, srcs, incs = [x.strip() for x in line.split('|')[:4]]
            yield lib, d, srcs + ' ' + incs


def main(clones, out):
    prov = json.load(open(os.path.join(RL, 'provenance.json')))
    for f in sorted(os.listdir(os.path.join(HO, 'prov.d'))):
        prov.update(json.load(open(os.path.join(HO, 'prov.d', f))))
    tsv = {}
    for line in open(clones):
        d, url, commit, shallow = line.rstrip('\n').split('\t')
        tsv[d] = (url, commit)
    need, own = collections.OrderedDict(), {}
    excluded = set()
    for lib, d, rest in build_lines():
        if prov[lib].get('redistribute') is False:  # not built for the package, but licenses.py reads its tree too
            excluded.add(d.split('/')[0])
        need.setdefault(d.split('/')[0], set()).add(lib)  # a build line may point into a subdirectory of the clone
        own.setdefault(d.split('/')[0], set()).add(lib)
        for extra in re.findall(r'\.\./([A-Za-z0-9_.-]+)', rest):
            need.setdefault(extra.split('/')[0], set()).add(lib)
    out_l = []
    for d in sorted(need):
        libs = sorted(need[d])
        e = collections.OrderedDict([('dir', d), ('libraries', libs)])
        url, commit = tsv[d]
        if url == '-':  # no repository: the provenance's file list with sha256
            p = prov[libs[0]]
            base = p['url'].rstrip('/') + '/'
            e['files'] = [collections.OrderedDict([('name', n), ('url', base + n), ('sha256', h)])
                          for n, h in re.findall(r'([\w.]+\.c) sha256 ([0-9a-f]{64})', p['files'])]
        else:
            e['url'], e['commit'] = url, commit
            for lib in own.get(d, ()):  # the library's own tree must be at its provenance commit
                pc = prov[lib].get('commit', '')
                if re.match(r'^[0-9a-f]{40}$', pc) and pc != commit:
                    sys.exit('%s: the clone (%s) is not at the provenance commit of %s (%s)' % (d, commit, lib, pc))
        if d in PREPARE:
            e['prepare'] = PREPARE[d]
        if d in excluded:
            e['redistribute'] = False  # fetched for the license bundle's check only; its binaries are not shipped
        out_l.append(e)
    doc = collections.OrderedDict([
        ('format', 'wuica-calibrate-sources 1'),
        ('note', 'the source trees of the redistributed real-loop corpus, each at the commit its binaries were built from; '
                 'fetch.sh checks them out under ROOT/src/DIR and runs each "prepare" step in the checkout'),
        ('sources', out_l)])
    with open(out, 'w') as f:
        json.dump(doc, f, indent=1)
        f.write('\n')
    print(len(out_l), 'source trees for', len({l for e in out_l for l in e['libraries']}), 'libraries')


if __name__ == '__main__':
    main(*sys.argv[1:])
