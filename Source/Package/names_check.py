#!/usr/bin/env python3
"""names_check.py ZIP-OR-FOLDER NAME...   looks for account names in what Collect Logs made: file names, text, UTF-16, and
the archives inside. A NAME with a / in it, such as /Users/jane, is searched as a path. Exit 1 when one is found."""
import bz2, gzip, io, os, re, sys, tarfile, zipfile
rx = re.compile('|'.join(r'(?<![A-Za-z0-9])%s(?![A-Za-z0-9])' % re.escape(x) if '/' not in x else re.escape(x) + r'(?![A-Za-z0-9])' for x in sys.argv[2:]).encode(), re.I)
n = bad = 0
def text(where, b):
    global bad
    for m in list(rx.finditer(b))[:3]:
        bad += 1; print('NAME in %s: %r' % (where, b[max(0, m.start() - 40):m.end() + 40].decode('latin-1')))
def look(where, b, deep=0):
    global n
    n += 1; text(where, b)
    if b'\0' in b[:4096]: text(where + ' (UTF-16)', b.replace(b'\0', b''))
    if deep > 4: return
    if b[:4] == b'PK\3\4':
        with zipfile.ZipFile(io.BytesIO(b)) as z:
            for i in z.infolist(): text('a file name', i.filename.encode()); i.is_dir() or look(where + '!' + i.filename, z.read(i), deep + 1)
    elif b[:2] == b'\x1f\x8b': look(where + '!gz', gzip.decompress(b), deep + 1)
    elif b[:3] == b'BZh': look(where + '!bz2', bz2.decompress(b), deep + 1)
    elif b[257:262] == b'ustar':
        with tarfile.open(fileobj=io.BytesIO(b)) as t:
            for m in t: text('a file name', ('%s %s %s' % (m.name, m.uname, m.linkname)).encode()); m.isfile() and look(where + '!' + m.name, t.extractfile(m).read(), deep + 1)
top = sys.argv[1]
for p in [top] if os.path.isfile(top) else sorted(os.path.join(r, f) for r, _, ff in os.walk(top) for f in ff):
    text('a file name', os.path.relpath(p, os.path.dirname(top) or '.').encode()); look(os.path.basename(p), open(p, 'rb').read())
print('%d files looked at, %d places with a name' % (n, bad)); sys.exit(bad > 0 or n == 0)
