#!/usr/bin/env python3
"""Seal a changed .app / .prefPane again, ad hoc (no certificate, no name), on any computer: reseal.py BUNDLE...
Pages, Info.plist and resource hashes are made new; identifier, entitlements and the size of the signature stay."""
import sys, os, struct, hashlib, plistlib

REQ, CMS = struct.pack('>III', 0xfade0c01, 12, 0), struct.pack('>II', 0xfade0b01, 8)
H = {1: (hashlib.sha1, 20), 2: (hashlib.sha256, 32), 3: (hashlib.sha256, 20)}


def slices(b):
    if b[:4] == b'\xca\xfe\xba\xbe': return [struct.unpack_from('>IIIII', b, 8+20*i)[2] for i in range(struct.unpack_from('>I', b, 4)[0])]
    return [0]


def seal_macho(path, info, res):
    b = bytearray(open(path, 'rb').read()); cdh = None
    for a in slices(b):
        mg, _, _, _, n = struct.unpack_from('<IIIII', b, a); q = a + (28 if mg == 0xfeedface else 32); sig = None
        for _ in range(n):
            c, z = struct.unpack_from('<II', b, q)
            if c == 0x1d: sig = struct.unpack_from('<II', b, q+8)
            q += z
        if not sig: continue
        s, size = a + sig[0], sig[1]; _, _, cnt = struct.unpack_from('>III', b, s); blobs = []
        for j in range(cnt):
            t, o = struct.unpack_from('>II', b, s+12+8*j); l, = struct.unpack_from('>I', b, s+o+4); blobs.append([t, bytes(b[s+o:s+o+l])])
        for x in blobs:
            t, d = x
            if t == 2: x[1] = REQ
            elif t == 0x10000: x[1] = CMS
            elif t == 0 or 0x1000 <= t < 0x1005:
                d = bytearray(d); fl, ho = struct.unpack_from('>II', d, 12); ns, nc, lim = struct.unpack_from('>III', d, 24); ht, pg = d[37], d[39]
                fn, hl = H[ht]; assert hl == d[36]; struct.pack_into('>I', d, 12, fl | 2)
                put = lambda k, data: d.__setitem__(slice(ho+k*hl, ho+(k+1)*hl), fn(data).digest()[:hl])
                if ns >= 1: put(-1, info)
                if ns >= 2: put(-2, REQ)
                if ns >= 3: put(-3, res)
                for i in range(nc): put(i, b[a+(i << pg):a+min((i+1) << pg, lim)])
                x[1] = bytes(d); cdh = fn(x[1]).digest()[:20]
        o = 12 + 8*len(blobs); idx = body = b''
        for t, d in blobs: idx += struct.pack('>II', t, o+len(body)); body += d
        new = struct.pack('>III', 0xfade0cc0, o+len(body), len(blobs)) + idx + body; assert len(new) <= size
        b[s:s+size] = new + bytes(size-len(new))
    st = os.stat(path); open(path, 'wb').write(b); os.chmod(path, st.st_mode); return cdh


def seal(bundle):
    C = os.path.join(bundle, 'Contents'); cr = os.path.join(C, '_CodeSignature/CodeResources'); inner = {}
    for r, dd, ff in os.walk(C):                                    # the bundles inside come first
        for d in list(dd):
            p = os.path.join(r, d)
            if d.endswith(('.app', '.prefPane', '.bundle')):
                if os.path.exists(os.path.join(p, 'Contents/_CodeSignature/CodeResources')): inner[os.path.relpath(p, C)] = seal(p)
                dd.remove(d)
    pl = plistlib.load(open(cr, 'rb'))
    for sec in ('files', 'files2'):
        for k, v in list(pl.get(sec, {}).items()):
            p = os.path.join(C, k)
            if isinstance(v, dict) and 'cdhash' in v:
                h = inner[k]; v['cdhash'] = h; v['requirement'] = 'cdhash H"%s"' % h.hex(); continue
            if isinstance(v, dict) and 'symlink' in v: continue
            if not os.path.isfile(p): del pl[sec][k]; continue
            d = open(p, 'rb').read(); h1, h2 = hashlib.sha1(d).digest(), hashlib.sha256(d).digest()
            if isinstance(v, dict):
                if 'hash' in v: v['hash'] = h1
                if 'hash2' in v: v['hash2'] = h2
            else: pl[sec][k] = h1
    res = plistlib.dumps(pl); open(cr, 'wb').write(res)
    info = open(os.path.join(C, 'Info.plist'), 'rb').read(); exe = plistlib.loads(info)['CFBundleExecutable']
    return seal_macho(os.path.join(C, 'MacOS', exe), info, res)


if __name__ == '__main__':
    for x in sys.argv[1:]: print(seal(x.rstrip('/')).hex(), x)
