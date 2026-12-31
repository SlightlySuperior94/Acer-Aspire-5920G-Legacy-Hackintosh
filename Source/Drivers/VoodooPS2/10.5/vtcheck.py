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
kern = load(sys.argv[1], 'k'); kext = load(sys.argv[2], 'x')
if kext is None: print('no i386 slice'); sys.exit(0)
deps = [load(p, 'd%d' % i) for i, p in enumerate(sys.argv[3:])]
defined = set()
for d in [kern] + deps:
    if d: defined |= {n for a, t, n in nm(d[0], ['--defined-only'])}
cvt, _ = obj_vtables(kext[0])
dep_vts = {}
for d in deps:
    if d:
        v, _ = obj_vtables(d[0]); dep_vts.update({k: x for k, x in v.items() if x})
bad = []; patched = []
for vt, ents in cvt.items():
    for i, sym in sorted(ents.items()):
        if sym in defined or not sym.startswith('__ZN'): continue
        m = re.match(r'__ZN(\d+)', sym); L = int(m.group(1)); cls = sym[4 + len(m.group(1)):4 + len(m.group(1)) + L]
        pv = '__ZTV%d%s' % (L, cls)
        parent = dep_vts.get(pv) or kernel_vtable(kern[0], kern[1], pv)
        if parent is None: bad.append((vt, i, sym, 'declaring class %s vtable not found' % cls)); continue
        ps = parent.get(i)
        if ps is None: bad.append((vt, i, sym, '%s has no slot %d' % (cls, i)))
        elif 'RESERVED' in ps: bad.append((vt, i, sym, 'pad %s' % ps))
        else: patched.append((vt, i, sym, ps))
for b in bad: print('FATAL', *b)
for p in patched: print('ok-patch', *p)
print('%d fatal, %d patchable' % (len(bad), len(patched)))
