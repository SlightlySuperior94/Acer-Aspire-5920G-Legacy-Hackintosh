#!/usr/bin/env python3
"""logslist.py PACKAGE   Collect Logs runs "All Logs" only with every file of its built-in list, unchanged: checks that."""
import sys, re, os, hashlib
bad = n = 0
for r, dd, ff in os.walk(sys.argv[1]):
    if not r.endswith('Collect Logs.app/Contents/MacOS'): continue
    d = open(os.path.join(r, 'CollectLogs'), 'rb').read(); res = os.path.join(os.path.dirname(r), 'Resources')
    for f, h in sorted({(a.decode(), b.decode()) for a, b in re.findall(rb'([A-Za-z0-9._/-]+)\0([0-9a-f]{32})\0', d)}):
        p = os.path.join(res, f); n += 1; ok = os.path.exists(p) and hashlib.md5(open(p, 'rb').read()).hexdigest() == h
        if not ok: bad += 1; print('FAULT', p)
print(n, 'files checked,', bad, 'missing or different'); sys.exit(bad > 0 or n == 0)
