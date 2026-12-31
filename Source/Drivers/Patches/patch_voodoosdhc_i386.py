#!/usr/bin/env python3
"""Build VoodooSDHC-i386.kext: the i386 slice of EDP VoodooSDHC 1.1.2 (rev 20110208) with the VoodooSDHC-5920G fixes.

  python3 tools/patch_voodoosdhc_i386.py tools/kexts-extra/VoodooSDHC.kext tools/kexts-extra/VoodooSDHC-5920G.kext \
          tools/kexts-extra/VoodooSDHC-i386.kext

For the Ricoh R5C822 SD host (1180:0822) on a 32-bit kernel (Dell Inspiron 1525, Mac model MacBook4,1: OpenCore forbids
the 64-bit kernel there on 10.6 and 10.7, and VoodooSDHC-5920G is x86_64 only, so the reader had no driver: owner's
10.6.8 log of 30 Nov 2026, "No driver: PCI 2:9:1 1180:0822 CRD1@9,1"). The slice links _IOLockUnlock_darwin10, so it is
for Darwin 10 and later; 10.5 keeps IOSDHCIBlockDevice.

The i386 slice is an MH_OBJECT (kxld links it at load). Each patch below is the 32-bit twin of the same-numbered patch
in tools/patch_voodoosdhc_5920g.py (P1-P7), patch_voodoosdhc_sdxc.py (P8) and patch_voodoosdhc_nodump.py (P9); every one
checks the original bytes first and refuses anything else. Addresses are __text addresses (section address 0).

  P1 parseCSD, CSD v2 (0x345): C_SIZE was built from the wrong bytes, so every SDHC card got a bogus size.
     Now C_SIZE = (R1 >> 8) & 0x3fffff, last block = (C_SIZE + 1) * 1024 - 1.
  P2 dumpRegs (0x844) returns at once (register dump on every setup / wake); its body becomes the code caves, and its
     40 relocation entries are dropped so kxld leaves the caves alone.
  P3 setup (0x2236) / P4 reportMediaState (0x2130): the ResetAll spin also ends when the register reads 0xff
     (function not decoded yet after sleep), with PAUSE in the loop.
  P5 setPowerState(0) (0x2334): the 1 s card-poll timer is disabled before the I/O lock is taken.
  P6 setPowerState(on) (0x2373): the timer is enabled again before it is re-armed.
     enable() is vtable offset 0xb0 and disable() 0xb4 in this slice: the original start() calls *0xb0 on both event
     sources (this+0x78 interrupt, this+0x7c timer) at 0x25cf / 0x25e0 and stop() calls *0xb4 on both at 0xb9e / 0xbed.
     (The x86_64 slice uses 0x150 / 0x158; the offsets do NOT scale by two, so they are taken from this slice's own calls.)
  P7 start (0x247a): the 64 KB SDMA buffer comes from IOBufferMemoryDescriptor::inTaskWithPhysicalMask(kernel_task,
     InOut | PhysicallyContiguous, 64K, 0xFFFFF000) instead of withCapacity(64K, InOut, true): the driver keeps its
     physical address in 32 bits. Two undefined symbols are appended, the withCapacity call relocation is moved to the
     new call and retargeted, and one absolute relocation is added for _kernel_task.
  P8 the run-time class name VoodooSDHC becomes AppleSDXC (System Profiler > Card Reader), as in the x86_64 kext; the
     string at __cstring 0x37d0 is referenced only by the three OSMetaClass constructor calls (0xdc0, 0xdf8, 0xef9).
  P9 start (0x23d8) skips the 17-line "dump PCI" print.
"""
import os
import plistlib
import shutil
import struct
import sys


def thin_i386(d):
    if struct.unpack('>I', d[:4])[0] == 0xcafebabe:
        for i in range(struct.unpack('>I', d[4:8])[0]):
            ct, cs, off, sz, al = struct.unpack('>5I', d[8 + 20 * i:28 + 20 * i])
            if ct == 7:
                return bytearray(d[off:off + sz])
        raise SystemExit('no i386 slice')
    raise SystemExit('expected the fat EDP binary')


def rel32(frm, to):          # displacement field of a 5-byte jmp / call at frm
    return struct.pack('<i', to - (frm + 5))


def main(src_kext, plist_kext, dst_kext):
    b = thin_i386(open(os.path.join(src_kext, 'Contents/MacOS/VoodooSDHC'), 'rb').read())
    assert b'rev 20110208' in b, 'not the EDP 1.1.2 rev 20110208 build'
    magic, cpu, sub, ftype, ncmds, szcmds, flags = struct.unpack_from('<7I', b, 0)
    assert (magic, cpu, ftype) == (0xfeedface, 7, 1), 'not an i386 MH_OBJECT'
    off = 28
    sects, symcmd = [], None
    for _ in range(ncmds):
        cmd, cs = struct.unpack_from('<II', b, off)
        if cmd == 1:
            for s in range(struct.unpack_from('<I', b, off + 48)[0]):
                so = off + 56 + 68 * s
                nm = b[so + 16:so + 32].rstrip(b'\0').decode() + ',' + b[so:so + 16].rstrip(b'\0').decode()
                sects.append([nm, so] + list(struct.unpack_from('<7I', b, so + 32)))   # addr size foff align reloff nreloc flags
        elif cmd == 2:
            symcmd = off
        off += cs
    S = {s[0]: s for s in sects}
    tname, tso, taddr, tsize, tfoff, _, treloff, tnreloc, _ = S['__TEXT,__text']
    assert (taddr, tsize, treloff, tnreloc) == (0, 0x273c, 0x4504, 322)
    symoff, nsyms, stroff, strsize = struct.unpack_from('<4I', b, symcmd + 8)
    assert stroff + strsize == len(b) and symoff + 12 * nsyms == stroff
    with_rel = [s for s in sects if s[7]]
    assert with_rel[0][0] == '__TEXT,__text' and min(s[6] for s in with_rel) == treloff
    assert max(s[6] + 8 * s[7] for s in with_rel) == symoff, 'relocation tables are not directly before the symbol table'

    def T(a):                 # file offset of a __text address
        return tfoff + a

    def patch(a, old, new, name):
        old = bytes.fromhex(old.replace(' ', ''))
        new = bytes(new)
        assert b[T(a):T(a) + len(old)] == old, '%s: unexpected bytes at %#x: %s' % (name, a, b[T(a):T(a) + len(old)].hex())
        assert len(new) <= len(old), name
        b[T(a):T(a) + len(old)] = new + b'\x90' * (len(old) - len(new))

    syms = [list(struct.unpack_from('<IBBHI', b, symoff + 12 * i)) for i in range(nsyms)]
    strtab = bytearray(b[stroff:stroff + strsize])

    def sname(i):
        o = syms[i][0]
        return strtab[o:strtab.index(b'\0', o)].decode()
    names = [sname(i) for i in range(nsyms)]
    trel = [list(struct.unpack_from('<II', b, treloff + 8 * i)) for i in range(tnreloc)]

    def scat(r):              # scattered entry: address in the low 24 bits of the first word
        return bool(r[0] & 0x80000000)

    def raddr(r):
        return r[0] & 0xffffff if scat(r) else r[0]
    assert sorted(raddr(r) for r in trel if scat(r)) == [0xf2a, 0x2688, 0x2692, 0x269c], 'unexpected scattered relocations'

    # P1 parseCSD v2
    patch(0x345, '8b4e14 8b5614 8b4618 83e03f c1e010 81e20000ff00 c1ea08 09d0 c1e918 09c8 40 c1e00a 898718010000',
          bytes.fromhex('8b4614' 'c1e808' '25ffff3f00' '40' 'c1e00a' '48' '898718010000'), 'P1')
    # P2 dumpRegs returns at once; its relocations go, its body is cave space
    patch(0x844, '55 89e5', b'\xc3', 'P2')
    DEAD_LO, DEAD_HI = 0x847, 0xb28
    dead = [r for r in trel if DEAD_LO <= raddr(r) < DEAD_HI]
    assert not any(scat(r) for r in dead)
    assert len(dead) == 40 and names.index('__ZN10VoodooSDHC4Lock4lockEv') and \
        [n for n in names if n.endswith('8dumpRegsEh')] == ['__ZN10VoodooSDHC8dumpRegsEh']
    lock_sym = next(i for i in range(nsyms) if names[i] == '__ZN10VoodooSDHC4Lock4lockEv')
    assert syms[lock_sym][4] == 0xb28, 'dumpRegs does not end at 0xb28'
    trel = [r for r in trel if not (DEAD_LO <= raddr(r) < DEAD_HI)]
    b[T(DEAD_LO):T(DEAD_HI)] = b'\xcc' * (DEAD_HI - DEAD_LO)
    # P3 setup ResetAll spin: eax already holds the slot's register base
    patch(0x2236, '8b949e84000000 0fb6422f 84c0 75f8', bytes.fromhex('89c2' 'f390' '8a422f' '2481' '3c01' '74f5'), 'P3')
    # P4 reportMediaState ResetAll spin: esi holds the register base
    patch(0x2130, '8b9384000000 0fb6422f 84c0 75f8', bytes.fromhex('89f2' 'f390' '8a422f' '2481' '3c01' '74f5'), 'P4')

    cave = [0x850]

    def put(code):
        a = cave[0]
        assert DEAD_LO <= a and a + len(code) <= DEAD_HI
        b[T(a):T(a) + len(code)] = code
        cave[0] = (a + len(code) + 15) & ~15
        return a

    # the slice's own enable() / disable() calls fix the vtable offsets used below
    assert b[T(0x25d8):T(0x25e6)] == bytes.fromhex('8b417c' '8b10' '890424' 'ff92b0000000'), 'start: timer->enable()'
    assert b[T(0xb92):T(0xba4)] == bytes.fromhex('8b537c' '85d2' '7448' '8b02' '891424' 'ff90b4000000'), 'stop: timer->disable()'
    # P5 sleep: timer->disable(), then the original lea / mov, back to the Lock::lock call at 0x233a
    c = bytearray(bytes.fromhex('8b437c' '8b10' '890424' 'ff92b4000000' '8d4354' '890424'))
    a5 = cave[0]
    c += b'\xe9' + rel32(a5 + len(c), 0x233a)
    put(bytes(c))
    patch(0x2334, '8d4354 890424', b'\xe9' + rel32(0x2334, a5), 'P5')
    # P6 wake: timer->enable(), then the original mov / mov, back to 0x2378 (setTimeoutMS(50))
    c = bytearray(bytes.fromhex('8b437c' '8b10' '890424' 'ff92b0000000' '8b437c' '8b10'))
    a6 = cave[0]
    c += b'\xe9' + rel32(a6 + len(c), 0x2378)
    put(bytes(c))
    patch(0x2373, '8b437c 8b10', b'\xe9' + rel32(0x2373, a6), 'P6')
    # P7 SDMA buffer below 4 GB
    a7 = cave[0]
    c = bytearray(bytes.fromhex('a100000000' '890424'                 # mov _kernel_task,%eax ; mov %eax,(%esp)
                                'c744240413000000'                    # options: kIODirectionInOut | kIOMemoryPhysicallyContiguous
                                'c744240800000100' 'c744240c00000000'  # capacity 0x10000 (64-bit)
                                'c744241000f0ffff' 'c744241400000000'))  # physical mask 0xFFFFF000 (64-bit)
    task_field = a7 + 1
    call_at = a7 + len(c)
    c += b'\xe8' + struct.pack('<i', -(call_at + 5))                   # extern pc-relative: the field holds -(next address)
    c += b'\xe9' + rel32(a7 + len(c), 0x2496)
    put(bytes(c))
    assert b[T(0x2491):T(0x2496)] == bytes.fromhex('e86adbffff') and struct.unpack_from('<i', b, T(0x2492))[0] == -0x2496
    patch(0x247a, 'c744240801000000 c744240403000000 c7042400000100', b'\xe9' + rel32(0x247a, a7), 'P7')
    und = syms[names.index('_IOLog')]
    assert und[1:] == [1, 0, 0, 0]

    def add_undef(name):
        assert name not in names
        syms.append([len(strtab), 1, 0, 0, 0])
        strtab.extend(name.encode() + b'\0')
        names.append(name)
        return len(syms) - 1
    i_task = add_undef('_kernel_task')
    i_bmd = add_undef('__ZN24IOBufferMemoryDescriptor22inTaskWithPhysicalMaskEP4taskmyy')
    old = [r for r in trel if not scat(r) and r[0] == 0x2492]
    assert len(old) == 1 and names[old[0][1] & 0xffffff] == '__ZN24IOBufferMemoryDescriptor12withCapacityEj11IODirectionb'
    assert old[0][1] >> 24 == 0x0d                                     # pcrel 1, length 2, extern 1, type VANILLA
    old[0][0] = call_at + 1
    old[0][1] = (0x0d << 24) | i_bmd
    trel.append([task_field, (0x0c << 24) | i_task])                   # pcrel 0, length 2, extern 1, type VANILLA
    # every __text entry is GENERIC_RELOC_VANILLA (no PAIR entries), so entries are independent; the original order is kept
    assert all(((r[0] >> 24) & 0xf if scat(r) else r[1] >> 28) == 0 for r in trel)
    while len(strtab) % 4:
        strtab.append(0)
    # P8 class name
    cname, caddr, csize, cfoff = S['__TEXT,__cstring'][0], S['__TEXT,__cstring'][2], S['__TEXT,__cstring'][3], S['__TEXT,__cstring'][4]
    so = cfoff + 0x37d0 - caddr
    assert b[so - 1:so + 11] == b'\0VoodooSDHC\0'
    refs = [r[0] for r in trel if not scat(r) and not (r[1] >> 27) & 1 and not (r[1] >> 24) & 1
            and struct.unpack_from('<I', b, T(r[0]))[0] == 0x37d0]
    assert sorted(refs) == [0xdc0, 0xdf8, 0xef9], [hex(x) for x in refs]
    for sec in ('__TEXT,__const', '__DATA,__data'):
        _, _, sa, ssz, sfo = S[sec][:5]
        assert all(struct.unpack_from('<I', b, sfo + o)[0] != 0x37d0 for o in range(0, ssz - 3, 4)), sec
    b[so:so + 11] = b'AppleSDXC\0\0'
    # P9 no "dump PCI" print: jump from its IOLog to the code after the loop (0x2432)
    assert b[T(0x2432):T(0x2436)] == bytes.fromhex('897c2404')
    patch(0x23d8, 'c70424', b'\xeb' + bytes([0x2432 - 0x23da]) + b'\x24', 'P9')

    # ---------- rebuild the tail: relocation tables | symbol table | string table ----------
    out = bytearray(b[:treloff])
    for s in sects:
        if not s[7]:
            continue
        ents = trel if s[0] == '__TEXT,__text' else [struct.unpack_from('<II', b, s[6] + 8 * i) for i in range(s[7])]
        struct.pack_into('<II', out, s[1] + 32 + 16, len(out), len(ents))          # reloff, nreloc
        for r in ents:
            out += struct.pack('<II', *r)
    n_symoff = len(out)
    for s in syms:
        out += struct.pack('<IBBHI', *s)
    n_stroff = len(out)
    out += strtab
    struct.pack_into('<4I', out, symcmd + 8, n_symoff, len(syms), n_stroff, len(strtab))

    if os.path.exists(dst_kext):
        shutil.rmtree(dst_kext)
    os.makedirs(os.path.join(dst_kext, 'Contents/MacOS'))
    exe = os.path.join(dst_kext, 'Contents/MacOS/VoodooSDHC')
    open(exe, 'wb').write(out)
    os.chmod(exe, 0o755)
    p = plistlib.load(open(os.path.join(plist_kext, 'Contents/Info.plist'), 'rb'))
    assert p['IOKitPersonalities']['VoodooSDHC']['IOClass'] == 'AppleSDXC' and p['CFBundleIdentifier'] == 'org.voodoo.VoodooSDHC'
    p['CFBundleShortVersionString'] = '1.1.2-i386-1'
    p['CFBundleGetInfoString'] = 'VoodooSDHC 1.1.2 (rev 20110208) i386 with the VoodooSDHC-5920G fixes, for 32-bit kernels (10.6 / 10.7)'
    with open(os.path.join(dst_kext, 'Contents/Info.plist'), 'wb') as f:
        plistlib.dump(p, f, sort_keys=True)
    open(os.path.join(dst_kext, 'Contents/SOURCES.txt'), 'w').write(
        __doc__.strip() + '\n\nSource binary: OSXLatitude/EDP kextpacks/USB/VoodooSDHC 1.1.2 (rev 20110208), i386 slice only.\n')
    print('wrote', dst_kext, 'exe', len(out), 'bytes; syms', len(syms), '__text relocs', len(trel), 'caves', hex(a5), hex(a6), hex(a7))


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2], sys.argv[3])
