#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""licenses.py ROOT [OUT] | licenses.py --md-only OUT: the licenses bundle of the redistributed real-loop corpus, generated from the sources.

Run on the build machine (ROOT = the set's root, required; OUT default ROOT/dist). For every
library in the build lines (tools/libs.txt, tools/libs.d/*.txt):

1. The files compiled into its binaries: the compiler's own dependency list (-M) of every source and of the driver, with the
   build flags of two configurations (gcc-O2 and gcc-O3-v4, so that ISA-specific headers are included), as build.sh compiles
   them.
2. Each compiled file of a library source tree is read for the license its header names; a file that names another license than
   the library's declared SPDX expression is listed, and one that names only a copyleft license (GPL, LGPL, AGPL, MPL), or a
   library whose compiled files come from another source tree, is reported.
3. The license texts: the license/copying/notice files of the library's repository at the recorded commit (git ls-tree / git
   show, so sparse checkouts work), at its root and in every directory on the path of a compiled file; for a dual license only
   the option used (provenance "license"); for a library without such files, the license comment of its compiled sources.
4. OUT/LICENSES/<library>/... and OUT/THIRD-PARTY-LICENSES.md (library, commit, SPDX expression, source URL, the compiled files,
   flagged files, provenance notes), and OUT/licenses.json (the same, machine-readable).

--md-only rewrites OUT/THIRD-PARTY-LICENSES.md from OUT/licenses.json alone (no sources needed).

Exits with status 1, naming them, when a library of the redistributed set (provenance "redistribute" not false) has no license
text, or has a compiled file with no license or a copyleft-only license that the provenance does not already exclude.
"""
import fnmatch, glob, json, os, re, subprocess, sys

if len(sys.argv) < 2:
    sys.exit('usage: licenses.py ROOT [OUT] | licenses.py --md-only OUT')
MD_ONLY = sys.argv[1] == '--md-only'
ROOT = '' if MD_ONLY else sys.argv[1]
OUT = sys.argv[2] if len(sys.argv) > 2 else os.path.join(ROOT, 'dist')
T = os.path.join(ROOT, 'tools')
CONFIGS_FOR_DEPS = ('gcc-O2', 'gcc-O3-v4')

LICFILE = re.compile(r'^(licen[cs]e|copying|copyright|notice|unlicense|patents|authors)([._-].*)?$', re.I)
SKIP_LICFILE = re.compile(r'\.(py|sh|c|cc|cpp|h|hpp|in|cmake|yml|yaml|json)$', re.I)

# the families a header can name, and how they appear
FAMILIES = [
    ('AGPL', r'GNU AFFERO GENERAL PUBLIC LICENSE|\bAGPL'),
    ('LGPL', r'GNU (Lesser|Library) General Public License|\bLGPL'),
    ('GPL', r'GNU General Public License|\bGPL-[23]\.0|licensed under (the )?GPLv?[23]|SPDX-License-Identifier:[^\n]*\bGPL'),
    ('MPL', r'Mozilla Public License|\bMPL-2\.0|\bMPL2'),
    ('Apache', r'Apache License|Apache[- ]2\.0|Apache License,? Version 2'),
    ('MIT', r'Permission is hereby granted, free of charge|\bMIT[- ]License|SPDX-License-Identifier:[^\n]*\bMIT\b|\bMIT-0\b'),
    ('BSD', r'Redistribution and use in source and binary forms|\bBSD-[234]-Clause|\b0BSD\b|BSD[- ]style|BSD license'),
    ('ISC', r'Permission to use, copy, modify, and(/or)? distribute this software for any|ISC License|SPDX-License-Identifier:[^\n]*\bISC'),
    ('Zlib', r"provided 'as-is', without any express or implied|zlib License|SPDX-License-Identifier:[^\n]*\bZlib"),
    ('BSL', r'Boost Software License|BSL-1\.0'),
    ('PD', r'public[\s/*#]+domain|CC0|Unlicense|This is free and unencumbered software'),
    ('curl', r'curl\.se/docs/copyright|SPDX-License-Identifier: curl'),
    ('IJG', r'Independent JPEG Group|\bIJG\b'),
    ('libpng', r'libpng license|PNG Reference Library License|libpng-2\.0'),
]
COPYLEFT = {'AGPL', 'LGPL', 'GPL', 'MPL'}
# the license option actually used, where the repository's top-level files describe another one
OVERRIDE_ADD = {'nolibc': ['LICENSES/preferred/MIT']}   # nolibc is "LGPL-2.1 OR MIT"; used under MIT
OVERRIDE_DROP = {'nolibc': ['COPYING']}                 # the Linux kernel's GPL-2.0 COPYING
# SPDX tokens of the declared expression -> families
SPDX_FAMILY = [
    (r'AGPL', 'AGPL'), (r'LGPL', 'LGPL'), (r'\bGPL', 'GPL'), (r'MPL', 'MPL'), (r'Apache', 'Apache'), (r'\bMIT', 'MIT'),
    (r'BSD|0BSD|SunPro|FFTPACK|Battelle|Clear|LicenseRef', 'BSD'), (r'\bISC', 'ISC'), (r'Zlib', 'Zlib'), (r'BSL', 'BSL'),
    (r'public domain|Public-Domain|CC0|Unlicense|LicenseRef-Public', 'PD'), (r'\bcurl', 'curl'), (r'IJG', 'IJG'),
    (r'libpng', 'libpng'),
]
# families that are close enough not to be reported against each other (BSD-style texts, notices that only cite a license)
COMPATIBLE = {'BSD': {'ISC', 'Zlib', 'IJG', 'libpng', 'curl', 'MIT'}, 'MIT': {'ISC', 'BSD'}, 'PD': {'BSL'}, 'Zlib': {'BSD'},
              'curl': {'MIT', 'BSD'}, 'IJG': {'BSD', 'Zlib'}, 'libpng': {'BSD', 'Zlib'}}


def sh(cmd, cwd=None):
    r = subprocess.run(cmd, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, universal_newlines=True, errors='replace')
    return r.returncode, r.stdout, r.stderr


def families_of_text(text):
    return {f for f, pat in FAMILIES if re.search(pat, text, re.I)}


def declared_families(spdx):
    return {f for pat, f in SPDX_FAMILY if re.search(pat, spdx or '', re.I)}


def header(path, n=120):
    try:
        with open(path, errors='replace') as f:
            return ''.join(f.readline() for _ in range(n))
    except OSError:
        return ''


def build_lines():
    out = []
    files = [os.path.join(T, 'libs.txt')] + sorted(glob.glob(os.path.join(T, 'libs.d', '*.txt')))
    for fn in files:
        for line in open(fn):
            if line.startswith('#') or '|' not in line:
                continue
            lib, d, srcs, incs, extra, lang = [x.strip() for x in line.rstrip('\n').split('|')]
            out.append(dict(lib=lib, dir=d, srcs=srcs.split(), incs=incs.split(), extra=extra, lang=lang))
    return out


def configs():
    c = {}
    for line in open(os.path.join(T, 'configs.txt')):
        if line.strip() and not line.startswith('#'):
            p = line.split()
            c[p[0]] = (p[1], p[2:])
    return c


def provenance():
    p = {}
    for fn in [os.path.join(T, 'provenance.json')] + sorted(glob.glob(os.path.join(T, 'prov.d', '*.json'))):
        if os.path.exists(fn):
            p.update(json.load(open(fn)))
    return p


def compiled_files(b, cfgs):
    """realpaths of every file the compiler reads for this library's binary (sources, driver, and their includes)."""
    deps, errors = set(), []
    src = os.path.join(ROOT, 'src', b['dir'])
    I = ['-I' + os.path.join(T, 'harness')]
    for i in b['incs']:
        I.append('-I' + (os.path.join(T, 'cfg', i[1:]) if i.startswith('@') else os.path.join(src, i)))
    units = []
    for s in b['srcs']:
        f, _, pf = s.partition(':')
        for g in sorted(glob.glob(os.path.join(src, f))):
            units.append((g, pf.replace(',', ' ').split()))
    drv = os.path.join(T, 'drivers', b['lib'] + '.cc')
    if not os.path.exists(drv):
        drv = os.path.join(T, 'drivers', b['lib'] + '.c')
    units.append((drv, []))
    for cfg in CONFIGS_FOR_DEPS:
        cc, flags = cfgs[cfg]
        for path, pf in units:
            cpp = path.endswith(('.cc', '.cpp'))
            comp = cc.replace('gcc', 'g++') if cpp else cc
            std = [] if path.endswith('.S') else (['-std=gnu++17'] if cpp else ['-std=gnu11'])
            cmd = [comp] + std + flags + b['extra'].split() + pf + I + ['-M', path]
            rc, out, err = sh(cmd, cwd=ROOT)
            if rc != 0:
                errors.append('%s (%s): %s' % (os.path.relpath(path, ROOT), cfg, err.strip().splitlines()[-1] if err.strip() else rc))
                continue
            for tok in out.replace('\\\n', ' ').split()[1:]:
                deps.add(os.path.realpath(os.path.join(ROOT, tok)))
    return deps, errors


def tree_of(path):
    """(kind, name, relative path): a library source tree, the project's own files, a config header, or the toolchain."""
    p = os.path.realpath(path)
    for base in (os.path.join(ROOT, 'src'), os.path.realpath(os.path.join(ROOT, '..', 'src'))):
        if p.startswith(base + os.sep):
            rel = os.path.relpath(p, base)
            d = rel.split(os.sep)[0]
            return 'library', d, os.path.relpath(p, os.path.join(base, d))
    if p.startswith(os.path.join(T, 'cfg') + os.sep):
        rel = os.path.relpath(p, os.path.join(T, 'cfg'))
        return 'cfg', rel.split(os.sep)[0], rel
    if p.startswith(T + os.sep):
        return 'project', '', os.path.relpath(p, T)
    return 'toolchain', '', p


def git_files(repo):
    """{relative path: text getter} of license-like files of a repository at HEAD (the recorded commit), or of a directory."""
    rc, out, _ = sh(['git', '-C', repo, 'rev-parse', '--show-toplevel'])
    if rc == 0 and os.path.realpath(out.strip()) == os.path.realpath(repo):
        rc, out, _ = sh(['git', '-C', repo, 'ls-tree', '-r', '--name-only', 'HEAD'])
        names = out.split('\n') if rc == 0 else []
        commit = sh(['git', '-C', repo, 'rev-parse', 'HEAD'])[1].strip()
        get = lambda n: sh(['git', '-C', repo, 'show', 'HEAD:' + n])[1]
    else:
        names = [os.path.relpath(os.path.join(dp, f), repo) for dp, _, fs in os.walk(repo) for f in fs]
        commit = ''
        get = lambda n: open(os.path.join(repo, n), errors='replace').read()
    lic = [n for n in names if n and LICFILE.match(os.path.basename(n)) and not SKIP_LICFILE.search(n) and '/test' not in n.lower()]
    return lic, get, commit


def comment_block(path):
    """the license comment of a source file (for libraries with no license file): the first comment block in its first 120
    lines that names a license."""
    h = header(path, 120)
    for m in re.finditer(r'/\*.*?\*/|(?://[^\n]*\n[ \t]*)+', h, re.S):
        if families_of_text(m.group(0)):
            return m.group(0)
    return ''


def choose(lib, prov, name, text):
    """license files of the option actually used for dual-licensed projects; None drops the file."""
    lic = prov.get('license', '')
    fams = families_of_text(text)
    gpl_text = bool(re.search(r'GNU (GENERAL|LESSER|LIBRARY) (GENERAL )?PUBLIC LICENSE\s*\n\s*Version', text, re.I)) and not (fams & {'MIT', 'BSD', 'Apache', 'Zlib', 'BSL', 'ISC'} and 'dual' in text.lower())
    if gpl_text and not re.search(r'GPL', lic.split(' OR ')[0] if ' OR ' in lic else lic):
        return None  # a GPL/LGPL text of a dual license whose permissive option is used, or of an unrelated part of the tree
    if lib == 'mbedtls':
        return text.split('GNU GENERAL PUBLIC LICENSE')[0].rstrip() + '\n\n[GPL-2.0-or-later text omitted: used under Apache-2.0]\n'
    if lib == 'eigen' and 'MPL' in name.upper():
        return text
    return text


def main():
    os.makedirs(os.path.join(OUT, 'LICENSES'), exist_ok=True)
    cfgs, prov, lines = configs(), provenance(), build_lines()
    manifest, failures = [], []
    for b in lines:
        lib = b['lib']
        p = prov.get(lib, {})
        redistribute = p.get('redistribute', True)
        deps, errors = compiled_files(b, cfgs)
        own_dir = b['dir'].split('/')[0]  # the repository (a build line may name a subdirectory)
        by_tree = {}
        for f in sorted(deps):
            kind, name, rel = tree_of(f)
            by_tree.setdefault((kind, name), []).append((rel, f))
        declared = declared_families(p.get('license', ''))
        flagged, nolicense = [], []
        trees = sorted({name for kind, name in by_tree if kind == 'library'})
        for (kind, name), files in by_tree.items():
            if kind != 'library':
                continue
            for rel, f in files:
                fam = families_of_text(header(f))
                if not fam:
                    continue
                # public-domain statements add no obligation; every other license that differs from the declared one is listed
                other = (fam - {'PD'}) - declared - set().union(*[COMPATIBLE.get(d, set()) for d in declared]) if declared else fam - {'PD'}
                copyleft_only = bool(fam & COPYLEFT) and not (fam - COPYLEFT)
                if (name != own_dir and fam - {'PD'}) or other or copyleft_only:
                    flagged.append(dict(tree=name, file=rel, licences=sorted(fam), copyleft_only=copyleft_only))
        # license texts of every library tree compiled in
        texts, missing = {}, []
        for name in trees:
            repo = os.path.realpath(os.path.join(ROOT, 'src', name))
            lic, get, commit = git_files(repo)
            compiled = [rel for rel, _ in by_tree[('library', name)]]
            dirs = {''} | {os.path.dirname(r) for r in compiled for _ in [0]}
            prefixes = set()
            for r in compiled:
                parts = r.split('/')[:-1]
                for k in range(len(parts) + 1):
                    prefixes.add('/'.join(parts[:k]))
            chosen = [n for n in lic if os.path.dirname(n) in prefixes and n not in OVERRIDE_DROP.get(lib, [])] + OVERRIDE_ADD.get(lib, [])
            got = 0
            for n in chosen:
                t = get(n)
                t = choose(lib, p, n, t) if t else None
                if t:
                    texts[(name, n)] = t
                    got += 1
            if not got:
                # no license file: the license comments of the compiled sources (first one per distinct text)
                seen = set()
                for rel, f in by_tree[('library', name)]:
                    c = comment_block(f)
                    if c and c not in seen:
                        seen.add(c)
                        texts[(name, 'header-of-' + rel)] = c
                        got += 1
                    if got >= 3:
                        break
            if not got:
                missing.append(name)
        if redistribute is not False:
            if missing:
                failures.append('%s: no license text found for %s' % (lib, ', '.join(missing)))
            for fl in flagged:
                if fl['copyleft_only']:
                    failures.append('%s: compiled file %s/%s names only %s' % (lib, fl['tree'], fl['file'], '/'.join(fl['licenses'])))
        # vendored files under another license: their own notice (the comment that names it) goes into the bundle too
        for fl in flagged:
            if not fl['copyleft_only']:
                c = comment_block(os.path.join(ROOT, 'src', fl['tree'], fl['file']))
                if c:
                    texts[(fl['tree'], 'notice-of-' + fl['file'])] = c
        d = os.path.join(OUT, 'LICENSES', lib)
        os.makedirs(d, exist_ok=True)
        for (name, n), t in texts.items():
            fn = (name + '__' if name != own_dir else '') + n.replace('/', '__')
            with open(os.path.join(d, fn), 'w') as f:
                f.write(t)
        manifest.append(dict(library=lib, name=p.get('name', lib), commit=p.get('commit', ''), date=p.get('date', ''),
                             license=p.get('license', '?'), url=p.get('url', '?'), redistribute=redistribute,
                             reason=p.get('redistribute_reason', ''), provenance_note=p.get('provenance_note', ''),
                             trees=trees, compiled={name: sorted(rel for rel, _ in by_tree[('library', name)]) for name in trees},
                             cfg_headers=sorted(rel for (kind, _), fs in by_tree.items() if kind == 'cfg' for rel, _ in fs),
                             licence_files=sorted('%s/%s' % k for k in texts), flagged=flagged, dep_errors=errors))
    json.dump(manifest, open(os.path.join(OUT, 'licenses.json'), 'w'), indent=1)
    write_md(manifest)
    if failures:
        sys.stderr.write('licenses bundle: problems in the redistributed set:\n  ' + '\n  '.join(failures) + '\n')
        sys.exit(1)
    print('%d libraries, %d redistributed; bundle in %s' % (len(manifest), sum(m['redistribute'] is not False for m in manifest), OUT))


def write_md(manifest):
    o = ['# Third-party licenses of the real-loop corpus', '',
         'Generated by `corpus/licenses.py` of the wuica-calibrate repository (https://github.com/jtl06/wuica-calibrate) from the '
         'library sources at the recorded commits; do not edit. Each shipped binary contains the harness (`corpus/harness`, MIT), one '
         'driver (`corpus/drivers`, MIT unless its header says otherwise), the listed files of one library (and of the extra source '
         'trees named in its row), configuration headers adapted from that library (`corpus/cfg/<library>`, under the library\'s '
         'license), and the static runtime of the toolchain (see the end). Libraries marked "not redistributed" are listed because the '
         'benchmark measured them; no code of theirs is in the packages, and their license texts are not shipped.', '',
         '| Library | Commit | License (SPDX) | Source | Compiled files | Extra source trees | Redistributed |', '|---|---|---|---|---:|---|---|']
    for m in manifest:
        n = sum(len(v) for v in m['compiled'].values())
        extra = ', '.join(t for t in m['trees'] if t != m['compiled'] and t not in (m['library'],) and len(m['trees']) > 1)
        o.append('| %s | %s | %s | %s | %d | %s | %s |' % (m['name'], (m['commit'] or m['date'] or '–')[:12], m['license'], m['url'], n,
                                                         ', '.join(m['trees'][1:]) if len(m['trees']) > 1 else '', 'not redistributed: ' + m['reason'] if m['redistribute'] is False else 'yes'))
    o += ['', '## Files whose header names another license than the library\'s', '',
          '| Library | Tree | File | Licenses named | Copyleft only |', '|---|---|---|---|---|']
    for m in manifest:
        for f in m['flagged']:
            o.append('| %s%s | %s | %s | %s | %s |' % (m['library'], ' (not redistributed)' if m['redistribute'] is False else '', f['tree'], f['file'],
                                                      ', '.join(f['licences']), 'yes' if f['copyleft_only'] else ''))
    o += ['', '## Provenance notes', '']
    for m in manifest:
        if m['provenance_note']:
            o.append('- **%s**: %s' % (m['name'], m['provenance_note']))
    o += ['', '## Compiled files per library', '']
    for m in manifest:
        o.append('<details><summary>%s%s</summary>\n' % (m['name'], ' (not redistributed)' if m['redistribute'] is False else ''))
        for t, fs in m['compiled'].items():
            o.append('- `%s`: %s' % (t, ', '.join('`%s`' % f for f in fs)))
        if m['cfg_headers']:
            o.append('- configuration headers: %s' % ', '.join('`cfg/%s`' % f for f in m['cfg_headers']))
        o.append('- license files%s: %s\n</details>' % (' (not shipped)' if m['redistribute'] is False else '', ', '.join('`%s`' % f for f in m['licence_files'])))
    o += ['', '## Toolchain runtime (in every binary)', '',
          'The binaries are linked `-static` with GCC 15.2 (and the C++ ones built with clang 22 link with g++ 15.2 too) and glibc '
          'on Ubuntu: they contain parts of glibc (LGPL-2.1-or-later, with some files under other permissive terms), libstdc++ and '
          'libgcc (GPL-3.0-or-later WITH GCC-exception-3.1, which permits distributing the compiled program under any terms) and libm. '
          'The compilers\' intrinsic headers (GCC: GPL-3.0-or-later WITH GCC-exception-3.1; clang: Apache-2.0 WITH LLVM-exception) and '
          'the Linux kernel\'s user-space API headers (GPL-2.0 WITH Linux-syscall-note) are compiled in where a source includes them; '
          'both exceptions permit this. The package\'s `licenses/toolchain/` holds these texts, the exact versions, and how the '
          'package provides for relinking against a modified glibc (the relink archive: every binary\'s object files and link '
          'command).']
    open(os.path.join(OUT, 'THIRD-PARTY-LICENSES.md'), 'w').write('\n'.join(o) + '\n')


if __name__ == '__main__':
    if MD_ONLY:
        write_md(json.load(open(os.path.join(OUT, 'licenses.json'))))
    else:
        main()
