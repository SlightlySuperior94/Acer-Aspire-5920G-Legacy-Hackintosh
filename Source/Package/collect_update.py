#!/usr/bin/env python3
"""collect_update.py PACKAGE FOLDER   puts newer Collect Logs files into a finished package, at every place that holds the
older one, renews their sums in the app's built-in list, and seals the apps again. FOLDER: files by name, and tests/ if it changed. A new file name stops it."""
import os, re, sys, hashlib, subprocess
import fixes, reseal
from private_words import NAMES
J = os.path.join; out, src = sys.argv[1:3]
def clean(p):
    b = open(p, 'rb').read()
    if b'\0' not in b[:4096]:
        for x, y in NAMES + [(rb"Copy it to the project's NEW LOGS folder\.", b'Look through it before you share it.')]: b = re.sub(x, y, b)
    return b
def places(name): return [J(r, name) for r, dd, ff in os.walk(out) if name in ff]
sums = {}
def put(p, b):
    m = os.stat(p).st_mode; a = open(p, 'rb').read(); new = a != b
    if new: sums[hashlib.md5(a).hexdigest().encode()] = hashlib.md5(b).hexdigest().encode()
    if new: open(p, 'wb').write(b); os.chmod(p, m)
    return new
for r, dd, ff in os.walk(src):
    rel = os.path.relpath(r, src)
    for f in sorted(ff):
        if f.endswith(('.md', '.md5')) or f == 'MD5SUMS': continue
        b = clean(J(r, f)); t = [out] + [J(out, a, 'Contents/Resources') for a in fixes.APPS]
        pp = places(f) if rel == '.' else [J(x, rel, f) for x in t]
        if not pp or not all(map(os.path.exists, pp)): sys.exit('new file, decide by hand: ' + J(rel, f))
        print('%-34s %d places, %d changed' % (J(rel, f), len(pp), sum([put(p, b) for p in pp])))
        if f.endswith(('.command', '.sh')): subprocess.run(['bash', '-n', pp[0]], check=True)
for a in fixes.APPS:
    p = J(out, a, 'Contents/MacOS/CollectLogs'); b = open(p, 'rb').read(); n = 0
    for x, y in sums.items(): n += b.count(x); b = b.replace(x, y)
    put(p, b); print('sums in the app:', n)
for b in fixes.APPS[0], 'Extras/AspireSMC.prefPane': print('sealed', reseal.seal(J(out, b)).hex()[:12], b)
