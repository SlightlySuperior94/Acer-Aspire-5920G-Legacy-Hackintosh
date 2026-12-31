#!/usr/bin/env python3
"""pad104.py in out: i386 slice of a kext binary (fat or thin MH_OBJECT) -> thin MH_OBJECT for Mac OS X 10.4 (Darwin 8).
Every undefined reference to IOService::systemWillShutdown(unsigned long), a 10.5 virtual, is renamed to the 10.4 reserved
pad at the same vtable slot, IOService::_RESERVEDIOService4() (xnu-792: pads 0-3 used, 4 unused; xnu-1228 put
systemWillShutdown in pad 4 and added no other IOService virtual). Without it the 10.4 linker (libsa/kld_patch.c
symbolCompare: superclass entry is a _RESERVED pad, subclass entry differs -> kSymbolMismatch) refuses the kext with
"<class> is not compatible with its superclass, IOService superclass changed?". The undefined symbols are re-sorted by
name and every external relocation is remapped, so the object stays well-formed. Code is not touched, but for CODE below.
Derived from pad105.py (build/1529q/leopard-sensors/src)."""
import sys, struct
REN = {b'__ZN9IOService18systemWillShutdownEm': b'__ZN9IOService19_RESERVEDIOService4Ev',
       # tiger-sd-1: 10.5's newer doAsyncReadWrite sits at IOBlockStorageDevice pad 3 of 10.4 (IOSDHCIBlockDevice, the SD reader)
       b'__ZN20IOBlockStorageDevice16doAsyncReadWriteEP18IOMemoryDescriptoryyP19IOStorageAttributesP19IOStorageCompletion':
       b'__ZN20IOBlockStorageDevice30_RESERVEDIOBlockStorageDevice3Ev'}
# tiger-sd-1: 10.4 calls setPowerState inside joinPMtree, before the SD reader's start() has made its lock (10.5 calls it later):
# IOLockLock(NULL), panic. "state != 0" becomes "state != 0 and the lock is there"; start() sets the card up itself.
CODE = {bytes.fromhex('8b450c8b5d0885c0742d8b4354890424'): bytes.fromhex('8b450c8b5d08f7d8234354742a890424')}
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
for old, new in CODE.items():
    if b'__ZN18IOSDHCIBlockDevice13setPowerStateEmP9IOService' in d:
        assert d.count(old) + d.count(new) == 1, 'setPowerState is not the known one'
        d = d.replace(old, new)
open(sys.argv[2], 'wb').write(d)
print('%s: %d renamed (%s)' % (sys.argv[2].split('/')[-1], renamed, 'dysymtab, re-sorted' if sort else 'symtab only'))
