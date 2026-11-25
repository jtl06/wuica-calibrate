<!-- SPDX-License-Identifier: MIT -->
# Accepted result files

This directory will hold the result files that people send in (`docs/SUBMITTING.md`) once a maintainer has accepted them. It is
empty until the first one arrives.

**Accepted** means: the file validates with `kit/validate.py` against the package version it was made with, its quality verdict
is "usable" or "usable with warnings", and its sender agreed to its publication under this repository's license.

**Layout**, one directory per CPU model and one file per run:

```
results/<vendor>-<family>-<model>/<model name, lower case, spaces as dashes>/<finished_utc date>-<first 12 hex digits of checksum>.json.gz
```

for example `results/AuthenticAMD-25-68/amd-ryzen-7-7735u-with-radeon-graphics/2026-11-25-0123456789ab.json.gz`. The file is the
submitted `results.json.gz`, unchanged (a `results.json` sent uncompressed is stored compressed with `gzip -9n`), so its
checksum still verifies. Each directory's `index.md`
lists its runs: date, package version, mode, method, quality verdict and the issue it came from.

Files stay in the format they were made with; a later format will come with a converter, not with rewritten files.
