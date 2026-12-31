#!/usr/bin/env python3
"""vtcheck.py <darwin-kernel> <kext binary> <dep binary>...: i386 vtable-slot check for old (pre-kxld) linkers.
For every vtable slot in the kext that names a symbol the dependencies do not define, look up the declaring class's
vtable (kernel: absolute pointers; kext/family MH_OBJECT: relocations) at the same index. A pad slot there
(_RESERVED...) means the kext was built against newer headers: the linker refuses it ('superclass vtable out of date')."""
import sys, os, struct, subprocess, re
sys.path.insert(0, '/opt/build/work/audit/tools'); os.environ['OSA_ARCH'] = 'i386'
from sl_audit import macho_x64
def load(p, tag):
    s, _ = macho_x64(p)
    if s is None: return None
    f = '/tmp/_vc_%s.o' % tag; open(f, 'wb').write(s); return f, s
def nm(f, extra=()):
    out = []
    for l in subprocess.run(['llvm-nm', '-n'] + list(extra) + [f], capture_output=True, text=True).stdout.splitlines():
        t = l.split()
        if len(t) >= 3: out.append((int(t[0], 16), t[1], t[2]))
        elif len(t) == 2: out.append((None, t[0], t[1]))
    return out
def sections(f):
    r = []
    for l in subprocess.run(['llvm-objdump', '--macho', '--section-headers', f], capture_output=True, text=True).stdout.splitlines():
        t = l.split()
        if len(t) >= 4 and t[0].isdigit(): r.append((t[1], int(t[3], 16), int(t[2], 16)))
    return r
def obj_vtables(f):
    """{vtable symbol: {index: symbol}} from relocations (MH_OBJECT) or absolute pointers (executable)."""
    syms = nm(f, ['--defined-only']); vts = sorted((a, n) for a, t, n in syms if a is not None and n.startswith('__ZTV'))
    out = {n: {} for a, n in vts}
    secs = sections(f); cur = None; constbase = [va for n, va, sz in secs if n == '__const']
    rel = subprocess.run(['llvm-objdump', '--macho', '-r', f], capture_output=True, text=True).stdout.splitlines()
    for l in rel:
        if l.startswith('Relocation information ('):
            cur = l.split('(')[1].split(')')[0].split(',')[1]; continue
        t = l.split()
        if cur == '__const' and len(t) >= 7 and not t[0].startswith('address'):
            try: off = int(t[0], 16)
            except ValueError: continue
            for b in constbase:
                a = b + off; c = [(va, n) for va, n in vts if va <= a]
                if c:
                    va, n = max(c); out[n][(a - va) // 4] = t[-1]; break
    return out, syms
def kernel_vtable(f, s, vt):
    syms = nm(f, ['--defined-only']); byaddr = {}
    for a, t, n in syms:
        if a is not None: byaddr.setdefault(a, n)
    st = [a for a, t, n in syms if n == vt]
    if not st: return None
    start = st[0]; nxt = min(a for a, t, n in syms if a is not None and a > start)
    mg, ct, cst, ft, ncmds, sz, fl = struct.unpack('<IiiIIII', s[:28]); off = 28; fo = None
    for i in range(ncmds):
        c, l = struct.unpack('<II', s[off:off + 8])
        if c == 1:
            ns = struct.unpack('<I', s[off + 48:off + 52])[0]
            for j in range(ns):
                so = off + 56 + j * 68; sa, ss, sfo = struct.unpack('<III', s[so + 32:so + 44])
                if sa <= start < sa + ss: fo = sfo + (start - sa)
        off += l
    n = (nxt - start) // 4
    return {i: byaddr.get(p, '?') for i, p in enumerate(struct.unpack('<%dI' % n, s[fo:fo + 4 * n]))}

def obj_vtables_full(f):
    """MH_OBJECT i386: {vtable: {index: symbol}} including locally defined entries (local relocations carry the
    target address in the section data)."""
    import struct
    d = open(f, 'rb').read()
    mg, ct, cst, ft, ncmds, sz, fl = struct.unpack('<IiiIIII', d[:28]); off = 28; secs = []
    for i in range(ncmds):
        c, l = struct.unpack('<II', d[off:off + 8])
        if c == 1:
            ns = struct.unpack('<I', d[off + 48:off + 52])[0]
            for j in range(ns):
                so = off + 56 + j * 68
                sect, seg = d[so:so + 16].rstrip(b'\0').decode(), d[so + 16:so + 32].rstrip(b'\0').decode()
                sa, ssz, sfo = struct.unpack('<III', d[so + 32:so + 44])
                secs.append((sect, seg, sa, ssz, sfo))
        off += l
    ext, syms = obj_vtables(f)
    byaddr = {}
    for a, t, n in syms:
        if a is not None and t.upper() in ('T', 'S', 'D', 't', 's', 'd'): byaddr.setdefault(a, n)
    vts = sorted((a, n) for a, t, n in syms if a is not None and n.startswith('__ZTV'))
    out = {}
    for k, (a, n) in enumerate(vts):
        sec = next((s for s in secs if s[2] <= a < s[2] + s[3]), None)
        if not sec: continue
        end = min([x for x, _ in vts if x > a] + [sec[2] + sec[3]])
        ents = {}
        for idx in range((end - a) // 4):
            if idx < 2: continue          # offset-to-top, typeinfo (kVTablePreambleLen)
            if idx in ext.get(n, {}) and not ext[n][idx].startswith('('): ents[idx] = ext[n][idx]; continue
            w = struct.unpack('<I', d[sec[4] + (a - sec[2]) + idx * 4: sec[4] + (a - sec[2]) + idx * 4 + 4])[0]
            if w and w in byaddr: ents[idx] = byaddr[w]
        out[n] = ents
    return out, syms
