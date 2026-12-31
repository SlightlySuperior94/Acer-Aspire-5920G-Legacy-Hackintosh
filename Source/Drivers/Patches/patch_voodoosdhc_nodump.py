#!/usr/bin/env python3
"""P9 for VoodooSDHC-5920G: skip the boot-time "dump PCI" config-space print (17 kernel.log lines every boot).

VoodooSDHC::start at 0x2840: lea rdi,"VoodooSDHC: dump PCI"; IOLog; then a 16-row loop of IOLog("(%02x)=%08x ...")
that ends at 0x28a8 (movq %r14,%rsi = the normal start path). 0x2840: 48 8d 3d -> eb 66 (jmp short 0x28a8).
The skipped bytes keep their relocations (applied by kxld, never executed). Nothing else changes.
Usage: patch_voodoosdhc_nodump.py <VoodooSDHC-5920G.kext>   (idempotent)"""
import os, sys
b = os.path.join(sys.argv[1], 'Contents', 'MacOS', 'VoodooSDHC')
d = bytearray(open(b, 'rb').read())
AT, OLD, NEW = 0x2840, bytes.fromhex('488d3d2b150000'), bytes.fromhex('eb663d2b150000')
assert d[0x28a8:0x28ae] == bytes.fromhex('4c89f64c89ff'), 'unexpected target'
assert 0x2842 + 0x66 == 0x28a8
if d[AT:AT + 7] == OLD:
    d[AT:AT + 2] = NEW[:2]
    open(b, 'wb').write(d)
    print('VoodooSDHC: PCI dump skipped')
elif d[AT:AT + 7] == NEW:
    print('VoodooSDHC: already patched')
else:
    sys.exit('unexpected bytes at 0x2840')
