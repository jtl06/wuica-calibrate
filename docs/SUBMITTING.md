<!-- SPDX-License-Identifier: MIT -->
# Sending your results

Nothing is uploaded by the runner. If you want to contribute, open an issue at
**https://github.com/jtl06/wuica-calibrate/issues** and attach `wuica-results/results.json.gz` (GitHub's file attachments in
issues include compressed files; if the upload is refused, put `results.json` into a zip file, `zip results.zip results.json`, and
attach that). Title the issue

```
wuica-calibrate results: <CPU model name> (<vendor> family <F> model <M>), <mode>
```

for example `wuica-calibrate results: AMD Ryzen 7 7735U with Radeon Graphics (AuthenticAMD family 25 model 68), full`. All of it
is printed at the top of the report. In the text, please say whether the machine is a laptop, desktop or server, the package
version, and anything unusual (BIOS settings, undervolting, a disabled core, a virtual machine).

The attachment is public once you post it. It is plain JSON (`gzip -d results.json.gz` or `zcat` shows it): check it first if you
like. `RESULT-FORMAT.md` lists every field; it holds no host name, user name, address, serial number or path.

Please do not send a result the runner said not to send (it ends with an error and keeps that file only as
`work/results-INVALID.json`); report the problem in an issue instead, with the messages it printed.

## What happens next

A maintainer checks the file with `kit/validate.py` and rebuilds its report with `kit/report.py`. A file that validates and whose
quality verdict is "usable" or "usable with warnings" is accepted and added to `results/` (see `results/README.md`), with your
agreement. A "not usable" run is not added; the maintainer will say what to change (usually: close other programs, or let the
machine cool).
