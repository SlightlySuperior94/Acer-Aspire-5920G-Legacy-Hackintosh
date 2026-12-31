#!/usr/bin/env python3
"""P8 for VoodooSDHC-5920G: run-time class name VoodooSDHC -> AppleSDXC, so System Profiler lists the reader.

10.6.8/10.7 SPCardReaderReporter does IOServiceMatching("AppleSDXC") (and Apple's USB reader classes) and
keeps entries whose subtree has Protocol Characteristics/Physical Interconnect == "Secure Digital"
(VoodooSDHC's personality already has it). Vendor/device/revision/subsystem IDs come from the parent
IOPCIDevice (search options 3). Card details need AppleSDXCSlot children, which VoodooSDHC has no class for.

The string at __cstring 0x34dd is referenced only by the three OSMetaClass constructor calls
(static init 0x4e8, MetaClassC1 0x125e, MetaClassC2 0x1294); the kmod name "org.voodoo.VoodooSDHC" and the
log strings are separate. C++ symbol names keep VoodooSDHC. IOClass in Info.plist must match.
Apple's AppleSDXC.kext (10.6.8 1.0.3, Lion) matches only pci14e4,16bc, so it never loads here and the two
classes never meet. Usage: patch_voodoosdhc_sdxc.py <VoodooSDHC-5920G.kext>   (idempotent)
"""
import plistlib, sys, os
k = sys.argv[1]
b = os.path.join(k, 'Contents', 'MacOS', 'VoodooSDHC')
d = bytearray(open(b, 'rb').read())
OFF, OLD, NEW = 0x34dd, b'VoodooSDHC\x00', b'AppleSDXC\x00\x00'
refs = {0x4e8: 0x2fee, 0x125e: 0x2278, 0x1294: 0x2242}      # lea rsi,[rip+disp]: 48 8d 35 disp32
for at, disp in refs.items():
    assert d[at:at + 3] == b'\x48\x8d\x35' and int.from_bytes(d[at + 3:at + 7], 'little') == disp and at + 7 + disp == OFF, hex(at)
if d[OFF:OFF + 11] == OLD:
    d[OFF:OFF + 11] = NEW
    open(b, 'wb').write(d)
    print('binary: class name -> AppleSDXC')
elif d[OFF:OFF + 11] == NEW:
    print('binary: already AppleSDXC')
else:
    sys.exit('unexpected bytes at 0x34dd')
ip = os.path.join(k, 'Contents', 'Info.plist')
p = plistlib.load(open(ip, 'rb'))
pers = p['IOKitPersonalities']['VoodooSDHC']
pers['IOClass'] = 'AppleSDXC'
pers['Device Characteristics'] = {'Product Name': 'Built In SD Card Reader', 'Vendor Name': 'Ricoh'}
p['CFBundleShortVersionString'] = '1.1.2-5920G-2'
plistlib.dump(p, open(ip, 'wb'), sort_keys=True)
print('plist: IOClass AppleSDXC')
