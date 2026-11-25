#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""pack.py DIR > OUT.tar: a reproducible tar of DIR (its last path component is the top directory in the archive): entries in
sorted order, modification time SOURCE_DATE_EPOCH (default 0), owner and group 0 with no names, mode 0755 for executables and
directories and 0644 for other files, no extended headers. The same tree gives the same bytes."""
import io, os, sys, tarfile


def main(d):
    d = os.path.abspath(d)
    top = os.path.basename(d)
    mtime = int(os.environ.get('SOURCE_DATE_EPOCH', '0'))
    out = sys.stdout.buffer
    tf = tarfile.open(fileobj=out, mode='w|', format=tarfile.GNU_FORMAT)
    entries = []
    for dp, dns, fns in os.walk(d):
        dns.sort()
        rel = os.path.relpath(dp, d)
        entries.append(rel)
        entries += [os.path.join(rel, f) for f in fns]
    for rel in sorted(entries, key=lambda p: p.split(os.sep)):
        p = os.path.normpath(os.path.join(d, rel))
        name = os.path.normpath(os.path.join(top, rel))
        ti = tarfile.TarInfo(name)
        ti.mtime, ti.uid, ti.gid, ti.uname, ti.gname = mtime, 0, 0, '', ''
        if os.path.islink(p):
            raise SystemExit('symbolic link in the package: %s' % rel)
        if os.path.isdir(p):
            ti.type, ti.mode = tarfile.DIRTYPE, 0o755
            tf.addfile(ti)
        else:
            ti.size = os.path.getsize(p)
            ti.mode = 0o755 if os.access(p, os.X_OK) else 0o644
            with open(p, 'rb') as f:
                tf.addfile(ti, f)
    tf.close()


if __name__ == '__main__':
    main(sys.argv[1])
