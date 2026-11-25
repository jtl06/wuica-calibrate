# SPDX-License-Identifier: MIT
"""Every file of kit/ reaches the package (kit/package.sh) and the repository (kit/maint/make_repo.sh), or is left out on purpose;
every file the runner checks against SHA256SUMS is one the package ships; the documents the runner and the README point to are
shipped."""
import os, re, sys, unittest

KIT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, KIT)
import runner  # noqa: E402

PKG_SH = open(os.path.join(KIT, 'package.sh')).read()
# kit files the package does not carry, and why
NOT_IN_PACKAGE = {'package.sh': 'builds the package', 'VERSION': 'copied to the top as VERSION', 'maint': 'maintainers only',
                  'tests': 'run from the repository', 'repo': 'its documents are copied to the top and docs/', 'pkg': 'copied to the top and licenses/',
                  'probes': 'gen.py and harness.c are copied, probes.json and the probe binary built', '__pycache__': 'never'}


def listed(var_line_prefix):
    m = re.search(r'for f in ([^;]+); do cp "\$KIT/\$f" "\$P/kit/\$f"', PKG_SH)
    return set(m.group(1).split())


class Shipping(unittest.TestCase):
    def test_every_kit_file_is_packaged_or_excluded(self):
        packaged = listed('') | {'run.sh'}
        for f in os.listdir(KIT):
            if f.startswith('.'):
                continue
            self.assertTrue(f in packaged or f in NOT_IN_PACKAGE, '%s: neither packaged nor excluded on purpose' % f)

    def test_runner_checks_only_shipped_files(self):
        packaged = {'kit/' + f for f in listed('')} | {'run.sh', 'kit/probes/probe', 'kit/probes/probes.json', 'data/corpus.json',
                                                      'data/predictions.json', 'data/reference.json'}
        self.assertLessEqual(set(runner.OWN_FILES), packaged)

    def test_documents_are_shipped(self):
        m = re.search(r'for f in ([^;]+); do cp "\$DOCS/docs/\$f"', PKG_SH)
        docs = set(m.group(1).split())
        self.assertEqual(docs, {f for f in os.listdir(os.path.join(KIT, 'repo', 'docs')) if f.endswith('.md')} if os.path.isdir(os.path.join(KIT, 'repo'))
                         else {f for f in os.listdir(os.path.join(os.path.dirname(KIT), 'docs')) if f.endswith('.md')})
        self.assertIn('CHANGELOG.md', PKG_SH)
        self.assertIn('THIRD-PARTY-NOTICES.md', PKG_SH)
        for ref in re.findall(r'docs/([A-Z-]+\.md)', open(os.path.join(KIT, 'runner.py')).read() + open(os.path.join(KIT, 'pkg', 'README.md')).read()):
            self.assertIn(ref, docs)

    def test_repository_takes_every_kit_file(self):
        sh = open(os.path.join(KIT, 'maint', 'make_repo.sh')).read()
        m = re.search(r'for f in ([^;]+); do cp "\$KIT/\$f" "\$OUT/kit/"', sh)
        top = set(m.group(1).split())
        for f in os.listdir(KIT):
            if f.startswith('.') or f == '__pycache__':
                continue
            if os.path.isfile(os.path.join(KIT, f)):
                self.assertIn(f, top, '%s is not copied into the repository' % f)
        self.assertIn('predict.py', sh)  # the one maint file left out (it drives wuica, AGPL)


if __name__ == '__main__':
    unittest.main()
