#!/usr/bin/env python3
"""vtlayout.py <kernel> <kext.o> <childVT>=<parentVT> ... -- <dep binaries>: slot-by-slot vtable layout check of i386
MH_OBJECT kext classes against the running OS's parent classes. A local override at slot i must be the same method
(name + parameters, class prefix ignored) as the parent's slot i; otherwise the class was built against a different
header layout and the override would be called for another virtual."""
import sys, re
import os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from vtcheck_lib import load, obj_vtables_full as obj_vtables, kernel_vtable, nm
args = sys.argv[1:]; kern = load(args[0], 'k'); kext = load(args[1], 'x')
pairs = []; i = 2
while args[i] != '--': pairs.append(args[i].split('=')); i += 1
deps = [load(p, 'd%d' % j) for j, p in enumerate(args[i + 1:])]
cvt, csyms = obj_vtables(kext[0]); defined_local = {n for a, t, n in csyms if a is not None}
pv = {}
for d in deps:
    if d:
        v, _ = obj_vtables(d[0]); pv.update({k: x for k, x in v.items() if x})
pv.update({k: x for k, x in cvt.items() if x})      # parents defined in the same object (ApplePS2Device)
import subprocess
_dm = {}
def method(sym):
    """demangled 'name(params) const' without the class prefix"""
    if sym not in _dm:
        d = subprocess.run(['llvm-cxxfilt', '-_', sym], capture_output=True, text=True).stdout.strip()
        m = re.match(r'^(?:[\w:<>~]+::)?([~\w]+\(.*)$', d)
        _dm[sym] = m.group(1) if m else d
    return _dm[sym]
bad = 0
for child, parent in pairs:
    c = cvt.get(child) or {}
    p = pv.get(parent) or kernel_vtable(kern[0], kern[1], parent) or {}
    if not c or not p: print('MISSING', child, bool(c), parent, bool(p)); bad += 1; continue
    n = 0
    for idx in sorted(c):
        if idx not in p or idx < 2 or p[idx] == '?': continue
        cs, ps = c[idx], p[idx]
        if cs in defined_local and cs.startswith('__ZN'):
            n += 1
            if 'RESERVED' in ps or method(cs) != method(ps):
                if method(cs).startswith('~') and method(ps).startswith('~'): continue      # destructors
                print('MISMATCH %s slot %d: override %s, parent %s' % (child, idx, cs, ps)); bad += 1
    print('%s vs %s: %d local overrides checked, child %d slots, parent %d slots' % (child, parent, n, max(c) + 1, max(p) + 1))
print('%d layout problems' % bad)
