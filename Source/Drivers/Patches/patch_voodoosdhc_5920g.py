#!/usr/bin/env python3
"""Build VoodooSDHC-5920G.kext from the EDP VoodooSDHC 1.1.2 (rev 20110208) binary.

Target: Ricoh R5C822 SD host (1180:0822 rev 22) at 09.1 behind 1E.0 on the Aspire 5920G,
OS X 10.6.3-10.7.5, x86_64 only.

Every patch checks the original bytes first and refuses to run on anything else.
Addresses are x86_64-slice offsets (__TEXT vmaddr 0 == file offset 0).

  P1 parseCSD: SDHC/SDXC (CSD v2) C_SIZE was decoded from the wrong bytes
     ((R1>>24)|((R1&0xff0000)>>8)|((R2&0x3f)<<16)), so every SDHC card got a bogus
     capacity. Now C_SIZE=(R1>>8)&0x3fffff and maxBlock=(C_SIZE+1)*1024-1 (last LBA,
     same meaning as the v1 path).
  P2 setup: drop the per-setup dumpRegs() register dump (log spam on every wake);
     the dead dumpRegs body supplies the code caves used below.
  P3 setup / P4 reportMediaState: the ResetAll spin `while (SoftwareReset)` never
     ended if the function read back 0xFF (BAR not decoded yet after S3). Now it also
     stops on 0xFF, with PAUSE in the loop.
  P5 setPowerState(0): disable the 1 s card-poll timer before taking the I/O lock,
     so the poll cannot touch the controller while it powers down or before PCI
     config is restored on wake (the long-standing VoodooSDHC wake hang).
  P6 setPowerState(on): re-enable the timer before re-arming it.
  P7 start: the SDMA bounce buffer came from withCapacity(64K, InOut, contiguous)
     with no physical limit, and its physical address is stored as 32 bits. This
     machine remaps RAM above 4 GB, so the buffer is now allocated with
     inTaskWithPhysicalMask(kernel_task, InOut|Contiguous, 64K, 0xFFFFF000).
     Adds undefined symbols _kernel_task (kpi.mach) and
     IOBufferMemoryDescriptor::inTaskWithPhysicalMask (kpi.iokit), one __got slot
     with an extern UNSIGNED reloc, and retargets the old BRANCH reloc.
"""
import struct, sys, os, shutil, plistlib

def le32(v): return struct.pack('<i', v)

def thin_x86_64(data):
    magic = struct.unpack('>I', data[:4])[0]
    if magic == 0xcafebabe:
        n = struct.unpack('>I', data[4:8])[0]
        for i in range(n):
            ct, cs, off, sz, al = struct.unpack('>5I', data[8+20*i:28+20*i])
            if ct == 0x01000007:
                return bytearray(data[off:off+sz])
        raise SystemExit('no x86_64 slice')
    if struct.unpack('<I', data[:4])[0] == 0xfeedfacf:
        return bytearray(data)
    raise SystemExit('not Mach-O')

def patch(b, addr, old, new, name):
    old = bytes.fromhex(old.replace(' ', '')); new = bytes(new)
    assert b[addr:addr+len(old)] == old, '%s: unexpected bytes at %#x: %s' % (name, addr, b[addr:addr+len(old)].hex())
    assert len(new) <= len(old), name
    new = new + b'\x90' * (len(old) - len(new))
    b[addr:addr+len(old)] = new

def jmp(frm, to):          # e9 rel32, frm = address of the jmp
    return b'\xe9' + le32(to - (frm + 5))

def main(src_kext, dst_kext):
    exe = os.path.join(src_kext, 'Contents/MacOS/VoodooSDHC')
    b = thin_x86_64(open(exe, 'rb').read())
    assert b'rev 20110208' in b, 'not the EDP 1.1.2 rev 20110208 build'

    # ---------- load commands ----------
    ncmds, sizeofcmds = struct.unpack_from('<II', b, 16)
    assert struct.unpack_from('<I', b, 12)[0] == 0xb, 'not MH_KEXT_BUNDLE'
    off = 32; lc = {}
    for _ in range(ncmds):
        cmd, cs = struct.unpack_from('<II', b, off)
        if cmd == 0x19:
            seg = b[off+8:off+24].rstrip(b'\0').decode(); lc['seg:'+seg] = off
            nsect = struct.unpack_from('<I', b, off+64)[0]
            for s in range(nsect):
                so = off + 72 + 80*s
                lc['sect:%s,%s' % (b[so+16:so+32].rstrip(b'\0').decode(), b[so:so+16].rstrip(b'\0').decode())] = so
        elif cmd == 0x2: lc['symtab'] = off
        elif cmd == 0xb: lc['dysymtab'] = off
        else: assert cmd == 0x1b, 'unexpected load command %#x' % cmd   # UUID only
        off += cs

    symoff, nsyms, stroff, strsize = struct.unpack_from('<IIII', b, lc['symtab']+8)
    dy = list(struct.unpack_from('<18I', b, lc['dysymtab']+8))
    (ilocal, nlocal, iext, next_, iundef, nundef, tocoff, ntoc, modtaboff, nmodtab,
     extrefoff, nextref, indoff, nind, extreloff, nextrel, locreloff, nlocrel) = dy
    assert iundef + nundef == nsyms and nind == 0 and ntoc == 0 and nmodtab == 0 and nextref == 0

    def strat(i):
        e = b.index(b'\0', stroff+i); return b[stroff+i:e].decode()
    syms = [struct.unpack_from('<IBBHQ', b, symoff+16*i) for i in range(nsyms)]
    names = [strat(s[0]) for s in syms]
    extrel = [list(struct.unpack_from('<iI', b, extreloff+8*i)) for i in range(nextrel)]
    locrel = b[locreloff:locreloff+8*nlocrel]
    strtab = bytearray(b[stroff:stroff+strsize])

    # ---------- code patches ----------
    # P1 parseCSD v2 (0x8c0..0x8ed)
    patch(b, 0x8c0,
          '418b4814 418b5014 418b4018 83e03f c1e010 81e20000ff00 c1ea08 09d0 c1e918 09c8 ffc0 c1e00a 898794010000',
          bytes.fromhex('418b4014' 'c1e808' '25ffff3f00' 'ffc0' 'c1e00a' 'ffc8' '898794010000'), 'P1')
    # P2 drop dumpRegs() call in setup
    patch(b, 0x2677, 'e8a0e6ffff', bytes.fromhex('0f1f440000'), 'P2')
    # P3 setup ResetAll spin (0x2694..0x26a4)
    patch(b, 0x2694, '498b94dce8000000 0fb6422f 84c0 75f8',
          bytes.fromhex('4889c2' 'f390' '8a422f' '2481' '3c01' '74f5'), 'P3')
    # P4 reportMediaState ResetAll spin (0x2584..0x2593)
    patch(b, 0x2584, '488b93e8000000 0fb6422f 84c0 75f8',
          bytes.fromhex('4889f2' 'f390' '8a422f' '2481' '3c01' '74f5'), 'P4')

    # caves inside the now-dead dumpRegs body, between its IOLog reloc fields
    CAVE_S, CAVE_W, CAVE_A = 0xe0c, 0xdc3, 0xf36
    ext_addrs = sorted(r[0] for r in extrel)
    def cave_free(a, n):
        assert 0xd1c <= a and a + n <= 0xfaa
        for r in ext_addrs:
            assert not (a - 3 <= r < a + n), 'cave %#x overlaps reloc %#x' % (a, r)

    # P5 sleep path: jmp to cave that disables the timer, then lea lock / call lock
    patch(b, 0x2791, '488dbb90000000', jmp(0x2791, CAVE_S), 'P5')
    cs_ = (bytes.fromhex('488bbbd8000000' '488b07' 'ff9058010000' '488dbb90000000') + jmp(CAVE_S + 23, 0x2798))
    cave_free(CAVE_S, len(cs_)); b[CAVE_S:CAVE_S+len(cs_)] = cs_
    # P6 wake path: enable timer then continue with setTimeoutMS(50)
    patch(b, 0x27d0, '488bbbd8000000', jmp(0x27d0, CAVE_W), 'P6')
    cw = (bytes.fromhex('488bbbd8000000' '488b07' 'ff9050010000' '488bbbd8000000') + jmp(CAVE_W + 23, 0x27d7))
    cave_free(CAVE_W, len(cw)); b[CAVE_W:CAVE_W+len(cw)] = cw

    # P7 SDMA buffer below 4 GB
    got = lc['sect:__DATA,__got']
    gaddr, gsize = struct.unpack_from('<QQ', b, got+32)
    gfoff = struct.unpack_from('<I', b, got+48)[0]
    assert (gaddr, gsize) == (0x4c3c, 0x18)
    slot = gaddr + gsize                                   # 0x4c54
    assert b[gfoff+gsize:gfoff+gsize+8] == b'\0'*8
    common = lc['sect:__DATA,__common']; assert struct.unpack_from('<Q', b, common+32)[0] >= slot + 8
    struct.pack_into('<Q', b, got+40, gsize + 8)
    patch(b, 0x2900, 'ba01000000 be03000000 bf00000100 e800000000', jmp(0x2900, CAVE_A), 'P7')
    ca = bytearray(bytes.fromhex('488b05') + le32(slot - (CAVE_A + 7)) +
                   bytes.fromhex('488b38' 'be13000000' 'ba00000100' 'b900f0ffff' 'e800000000'))
    call_field = CAVE_A + len(ca) - 4
    ca += jmp(CAVE_A + len(ca), 0x2914)
    cave_free(CAVE_A, len(ca)); b[CAVE_A:CAVE_A+len(ca)] = ca

    # ---------- symbols + relocations ----------
    undef_tmpl = syms[iundef]
    assert undef_tmpl[1] == 0x01 and undef_tmpl[2] == 0
    def add_undef(name):
        assert name not in names
        strx = len(strtab); strtab.extend(name.encode() + b'\0')
        syms.append((strx, 0x01, 0, undef_tmpl[3], 0)); names.append(name)
        return len(syms) - 1
    i_task = add_undef('_kernel_task')
    i_bmd = add_undef('__ZN24IOBufferMemoryDescriptor22inTaskWithPhysicalMaskEP4taskjyy')
    old = [r for r in extrel if r[0] == 0x2910]
    assert len(old) == 1 and names[old[0][1] & 0xffffff] == '__ZN24IOBufferMemoryDescriptor12withCapacityEmjb'
    info = old[0][1]; assert (info >> 24) == 0x2d         # pcrel=1 len=2 extern=1 type=BRANCH(2)
    old[0][0] = call_field; old[0][1] = (info & 0xff000000) | i_bmd
    extrel.append([slot, (0x0e << 24) | i_task])          # pcrel=0 len=3 extern=1 type=UNSIGNED(0)
    while len(strtab) % 8: strtab.append(0)

    # ---------- rebuild __LINKEDIT: locrel | symtab | extrel | strtab ----------
    le = lc['seg:__LINKEDIT']
    lfoff = struct.unpack_from('<Q', b, le+40)[0]
    assert lfoff == locreloff and lfoff + struct.unpack_from('<Q', b, le+48)[0] == len(b)
    body = bytearray(b[:lfoff])
    o = lfoff
    body += locrel; n_locreloff = o; o += len(locrel)
    n_symoff = o
    for s in syms: body += struct.pack('<IBBHQ', *s)
    o += 16*len(syms)
    n_extreloff = o
    for a, i in extrel: body += struct.pack('<iI', a, i)
    o += 8*len(extrel)
    n_stroff = o; body += strtab; o += len(strtab)
    lsize = o - lfoff
    struct.pack_into('<QQQQ', body, le+24, struct.unpack_from('<Q', b, le+24)[0], (lsize + 0xfff) & ~0xfff, lfoff, lsize)
    struct.pack_into('<IIII', body, lc['symtab']+8, n_symoff, len(syms), n_stroff, len(strtab))
    dy[5] = nundef + 2; dy[14] = n_extreloff; dy[15] = len(extrel); dy[16] = n_locreloff
    struct.pack_into('<18I', body, lc['dysymtab']+8, *dy)

    # ---------- bundle ----------
    if os.path.exists(dst_kext): shutil.rmtree(dst_kext)
    os.makedirs(os.path.join(dst_kext, 'Contents/MacOS'))
    open(os.path.join(dst_kext, 'Contents/MacOS/VoodooSDHC'), 'wb').write(body)
    os.chmod(os.path.join(dst_kext, 'Contents/MacOS/VoodooSDHC'), 0o755)
    p = plistlib.load(open(os.path.join(src_kext, 'Contents/Info.plist'), 'rb'))
    p['CFBundleShortVersionString'] = '1.1.2-5920G'
    p['CFBundleVersion'] = '1.1.2'
    pers = p['IOKitPersonalities']['VoodooSDHC']
    pers['IONameMatch'] = ['pci1180,822']
    pers['Device Characteristics']['Product Name'] = 'Ricoh R5C822 SD Host'
    for k in list(p):
        if k.startswith('DT') or k == 'BuildMachineOSBuild': del p[k]
    with open(os.path.join(dst_kext, 'Contents/Info.plist'), 'wb') as f:
        plistlib.dump(p, f, sort_keys=True)
    open(os.path.join(dst_kext, 'Contents/SOURCES.txt'), 'w').write(__doc__.strip() + '\n\nSource binary: OSXLatitude/EDP kextpacks/USB/VoodooSDHC 1.1.2 (rev 20110208), x86_64 slice only.\n')
    print('wrote', dst_kext, 'exe', len(body), 'bytes; syms', len(syms), 'extrel', len(extrel))

if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])
