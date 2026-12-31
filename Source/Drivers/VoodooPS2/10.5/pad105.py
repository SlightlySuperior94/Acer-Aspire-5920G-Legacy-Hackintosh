#!/usr/bin/env python3
"""pad105.py in out: i386 slice of a kext binary (fat or thin MH_OBJECT) -> thin MH_OBJECT in which every undefined
reference to a 10.6-only IOService virtual is renamed to the 10.5 reserved pad at the same vtable slot (xnu-1228:
slot 133 = _RESERVEDIOService5, 10.6 put copyClientWithCategory there), and every reference that uses the SDK's uint64_t AbsoluteTime to the 10.5 UnsignedWide name. The undefined symbols are re-sorted by name and
every external relocation is remapped, so the object stays well-formed. Code and data are not touched."""
import sys, struct
REN = {b'__ZN9IOService22copyClientWithCategoryEPK8OSSymbol': b'__ZN9IOService19_RESERVEDIOService5Ev',
       # (IOLockLock / IOSimpleLockLock stay: 10.5's IOKit symbol set aliases them to lck_mtx / lck_spin, as Apple's own
       # 10.4 / 10.5 kexts such as AppleBCM5787MEthernet use them)
       # AbsoluteTime is UnsignedWide {lo, hi} on 10.5 i386, uint64_t in the SDK the 10.5 VoodooPS2 build used: same 8 bytes
       # on the stack, other mangled names. The 10.5.8 IOHIDFamily / kernel names (a GUID stays unsigned long long):
       b'__ZN12IOHIKeyboard21dispatchKeyboardEventEjby': b'__ZN12IOHIKeyboard21dispatchKeyboardEventEjb12UnsignedWide',
       b'__ZN12IOHIKeyboard4openEP9IOServicemPFvP8OSObjectjjjjjjjjbyEPFvS3_jjjjybyEPFvS3_jE':
           b'__ZN12IOHIKeyboard4openEP9IOServicemPFvP8OSObjectjjjjjjjjb12UnsignedWideEPFvS3_jjjjybS4_EPFvS3_jE',
       b'__ZN9IOService15nextIdleTimeoutEyyj': b'__ZN9IOService15nextIdleTimeoutE12UnsignedWideS0_j',
       b'__ZN12IOHIPointing24dispatchScrollWheelEventEsssy': b'__ZN12IOHIPointing24dispatchScrollWheelEventEsss12UnsignedWide',
       b'__ZN12IOHIPointing28dispatchAbsolutePointerEventEP8IOGPointP9IOGBoundsmbiiiiy':
           b'__ZN12IOHIPointing28dispatchAbsolutePointerEventEP8IOGPointP9IOGBoundsmbiiii12UnsignedWide',
       b'__ZN12IOHIPointing28dispatchRelativePointerEventEiimy': b'__ZN12IOHIPointing28dispatchRelativePointerEventEiim12UnsignedWide',
       b'__ZN12IOHIPointing4openEP9IOServicemPFvP8OSObjectiiiyEPFvS3_iP8IOGPointP9IOGBoundsbiiyEPFvS3_sssyE':
           b'__ZN12IOHIPointing4openEP9IOServicemPFvP8OSObjectiii12UnsignedWideEPFvS3_iP8IOGPointP9IOGBoundsbiiS4_EPFvS3_sssS4_E'}
d = bytearray(open(sys.argv[1], 'rb').read())
if struct.unpack('>I', d[:4])[0] == 0xcafebabe:                      # fat: take the i386 slice
    n = struct.unpack('>I', d[4:8])[0]
    for i in range(n):
        ct, cs, off, size, al = struct.unpack('>5I', d[8 + 20 * i: 28 + 20 * i])
        if ct == 7: d = bytearray(d[off:off + size]); break
    else: sys.exit('no i386 slice')
magic, ct, cst, ft, ncmds, sz, fl = struct.unpack('<7I', d[:28])
assert magic == 0xfeedface and ct == 7 and ft == 1, 'not an i386 MH_OBJECT'
p = 28; symtab = dysym = None; sects = []
for _ in range(ncmds):
    cmd, csz = struct.unpack('<2I', d[p:p + 8])
    if cmd == 2: symtab = p
    elif cmd == 0xb: dysym = p
    elif cmd == 1:
        nsects = struct.unpack('<I', d[p + 48:p + 52])[0]
        for j in range(nsects): sects.append(p + 56 + 68 * j)
    p += csz
symoff, nsyms, stroff, strsize = struct.unpack('<4I', d[symtab + 8:symtab + 24])
if dysym is None:                       # old gcc objects: LC_SYMTAB only, undefined symbols not grouped
    iund, nund, sort = 0, nsyms, False
else:
    dy = list(struct.unpack('<18I', d[dysym + 8:dysym + 80]))
    iund, nund, sort = dy[4], dy[5], True
    assert dy[12] == 0 and dy[14] == 0, 'indirect / external-reloc tables in the dysymtab: not handled'
def name(i):
    sx = struct.unpack('<I', d[symoff + 12 * i: symoff + 12 * i + 4])[0]
    return bytes(d[stroff + sx: d.index(b'\0', stroff + sx)])
renamed = 0
strtab = bytearray(d[stroff:stroff + strsize])
for i in range(iund, iund + nund):
    ntype = d[symoff + 12 * i + 4]
    if ntype & 0xe0 or (ntype & 0x0e) != 0: continue          # stab or defined: only undefined externals are renamed
    nm = name(i)
    if nm in REN:
        new = REN[nm]
        sx = len(strtab); strtab += new + b'\0'                         # new string at the end (the old one stays unused)
        struct.pack_into('<I', d, symoff + 12 * i, sx); renamed += 1
while len(strtab) % 4: strtab += b'\0'
# re-sort the undefined symbols by name and remap the external relocations
names = {}
def nm2(i):
    sx = struct.unpack('<I', d[symoff + 12 * i: symoff + 12 * i + 4])[0]
    return bytes(strtab[sx: strtab.index(b'\0', sx)])
und = list(range(iund, iund + nund))
order = sorted(und, key=nm2) if sort else und
ents = [bytes(d[symoff + 12 * i: symoff + 12 * i + 12]) for i in order]
remap = {old: iund + k for k, old in enumerate(order)}
for k, e in enumerate(ents): d[symoff + 12 * (iund + k): symoff + 12 * (iund + k) + 12] = e
for s in sects:
    reloff, nreloc = struct.unpack('<2I', d[s + 48:s + 56])
    for r in range(nreloc):
        a = reloff + 8 * r
        addr, info = struct.unpack('<iI', d[a:a + 8])
        if addr & 0x80000000 if addr >= 0 else True:                  # scattered relocation: no symbol index
            if addr < 0: continue
        symnum, ext = info & 0xffffff, (info >> 27) & 1
        if ext and symnum in remap:
            info = (info & ~0xffffff) | remap[symnum]
            struct.pack_into('<I', d, a + 4, info)
# string table moves to the end of the file (it was the last thing in the object; checked)
assert stroff + strsize == len(d) or stroff + strsize >= len(d) - 3, 'string table is not last'
d = d[:stroff] + strtab
struct.pack_into('<I', d, symtab + 20, len(strtab))
open(sys.argv[2], 'wb').write(d)
print('%s: %d renamed (%s)' % (sys.argv[2].split('/')[-1], renamed, 'dysymtab, re-sorted' if sort else 'symtab only'))
