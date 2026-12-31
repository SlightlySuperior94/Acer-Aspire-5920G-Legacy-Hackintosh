#!/usr/bin/env python3
"""make_zip.py FOLDER ZIP   one plain zip that also opens in the Archive Utility of old Mac OS X: no Zip64, no data
descriptors, Unix modes kept, folders listed. Then reads it back the old way and compares every file."""
import os, sys, time, zipfile, zlib, struct
src, out = sys.argv[1:3]; top = os.path.basename(src.rstrip('/')); when = (2027, 1, 1, 12, 0, 0)
z = zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED, allowZip64=False, compresslevel=9); n = 0
for r, dd, ff in os.walk(src):
    dd.sort(); rel = os.path.relpath(r, src); base = top + ('' if rel == '.' else '/' + rel)
    i = zipfile.ZipInfo(base + '/', when); i.create_system = 3; i.external_attr = (0o40755 << 16) | 0x10; z.writestr(i, b'')
    for f in sorted(ff):
        p = os.path.join(r, f)
        if os.path.islink(p): i = zipfile.ZipInfo(base + '/' + f, when); i.create_system = 3; i.external_attr = 0o120755 << 16; z.writestr(i, os.readlink(p).encode()); continue
        i = zipfile.ZipInfo(base + '/' + f, when); i.create_system = 3; i.compress_type = zipfile.ZIP_DEFLATED
        i.external_attr = (0o100755 if os.stat(p).st_mode & 0o111 else 0o100644) << 16; z.writestr(i, open(p, 'rb').read()); n += 1
z.close(); d = open(out, 'rb').read(); e = d.rfind(b'PK\5\6'); cnt, size, off = struct.unpack('<HII', d[e+10:e+20]); p = off; seen = 0
assert b'PK\6\6' not in d[off:] and cnt != 0xffff and off != 0xffffffff
for _ in range(cnt):
    assert d[p:p+4] == b'PK\1\2'; flg, m = struct.unpack('<HH', d[p+8:p+12]); crc, cs, us, nl, xl, cl = struct.unpack('<IIIHHH', d[p+16:p+34]); lo, = struct.unpack('<I', d[p+42:p+46]); name = d[p+46:p+46+nl].decode()
    assert not flg & 8 and xl == 0 and 0xffffffff not in (cs, us, lo), name
    a, b = struct.unpack('<HH', d[lo+26:lo+30]); q = lo+30+a+b; assert d[lo+30:lo+30+a].decode() == name; raw = d[q:q+cs]; raw = zlib.decompress(raw, -15) if m == 8 else raw
    assert zlib.crc32(raw) == crc and len(raw) == us, name
    if not name.endswith('/'):
        x = os.path.join(os.path.dirname(src.rstrip('/')), name); assert (os.readlink(x).encode() if os.path.islink(x) else open(x, 'rb').read()) == raw, name; seen += 1
    p += 46+nl+xl+cl
print(n, 'files in,', seen, 'read back the same,', len(d)//1000000, 'MB, no Zip64')
