#!/usr/bin/env python3
"""mkkext.py - link one x86_64 Mach-O relocatable object (clang -c, -mkernel -fapple-kext) into an
MH_KEXT_BUNDLE that Mac OS X 10.6 kxld accepts.

What kxld (xnu-1504 libkern/kxld) needs from a 64-bit final kext image, and what this writes:
  load commands  only LC_SEGMENT_64, LC_SYMTAB, LC_UUID, LC_DYSYMTAB (anything else is a hard error)
  segments       __TEXT (vmaddr 0, contains the header), __DATA, __LINKEDIT (removed by kxld)
  relocations    in the LC_DYSYMTAB tables, r_address relative to the first segment (vmaddr 0):
                 extrel  X86_64_RELOC_BRANCH  (calls to undefined symbols, field = addend)
                         X86_64_RELOC_UNSIGNED (8-byte pointers to undefined symbols, field = addend)
                 locrel  X86_64_RELOC_UNSIGNED r_extern=0, r_symbolnum = 1-based section index,
                         field = absolute unslid address (kxld adds the section's slide)
                 PC-relative references inside the image need no relocation (all segments slide together)
  GOT            GOT_LOAD/GOT to any symbol become a slot in __DATA,__got (8-byte pointer with an extrel
                 or locrel) and the instruction displacement is pointed at the slot
  symbols        every local and external symbol with its final address (kxld finds vtable entries by
                 value and needs the class / metaclass symbols), undefined symbols last
  _kmod_info     must be defined (kxld fills address/size; OSKext calls its start pointer)
Sections dropped: __LD,__compact_unwind, __TEXT,__eh_frame, debug sections.
"""
import struct, sys, uuid, hashlib

MH_MAGIC_64 = 0xFEEDFACF
LC_SEGMENT_64, LC_SYMTAB, LC_DYSYMTAB, LC_UUID = 0x19, 0x2, 0xB, 0x1B
N_STAB, N_TYPE, N_EXT, N_UNDF, N_SECT, N_PEXT = 0xE0, 0x0E, 0x01, 0x0, 0xE, 0x10
UNSIGNED, SIGNED, BRANCH, GOT_LOAD, GOT, SUBTRACTOR, SIGNED_1, SIGNED_2, SIGNED_4 = range(9)
S_ZEROFILL, S_MOD_INIT, S_MOD_TERM = 0x1, 0x9, 0xA
PAGE = 0x1000

def align(x, a): return (x + a - 1) & ~(a - 1)

def die(msg): sys.exit('mkkext: ' + msg)

class Sect: pass

def parse_object(buf):
    magic, cpu, sub, ftype, ncmds, sizeofcmds, flags, _ = struct.unpack_from('<IiiIIIII', buf, 0)
    if magic != MH_MAGIC_64 or ftype != 1 or cpu != 0x01000007:
        die('input is not an x86_64 MH_OBJECT')
    off = 32; sects = []; symtab = None
    for _ in range(ncmds):
        cmd, size = struct.unpack_from('<II', buf, off)
        if cmd == LC_SEGMENT_64:
            nsects = struct.unpack_from('<I', buf, off + 64)[0]
            for i in range(nsects):
                so = off + 72 + 80 * i
                s = Sect()
                s.sectname = buf[so:so + 16].rstrip(b'\0').decode()
                s.segname = buf[so + 16:so + 32].rstrip(b'\0').decode()
                s.addr, s.size, s.offset, s.align, s.reloff, s.nreloc, s.flags = struct.unpack_from('<QQIIIII', buf, so + 32)
                s.index = len(sects) + 1
                s.data = bytearray(buf[s.offset:s.offset + s.size]) if (s.flags & 0xFF) != S_ZEROFILL else None
                s.relocs = [struct.unpack_from('<iI', buf, s.reloff + 8 * r) for r in range(s.nreloc)]
                sects.append(s)
        elif cmd == LC_SYMTAB:
            symtab = struct.unpack_from('<IIII', buf, off + 8)
        off += size
    symoff, nsyms, stroff, strsize = symtab
    syms = []
    for i in range(nsyms):
        strx, ntype, nsect, ndesc, nvalue = struct.unpack_from('<IBBHQ', buf, symoff + 16 * i)
        end = buf.index(b'\0', stroff + strx)
        syms.append(dict(name=buf[stroff + strx:end].decode(), type=ntype, sect=nsect, desc=ndesc, value=nvalue, idx=i))
    return sects, syms

def decode_reloc(r_address, info):
    symnum = info & 0xFFFFFF
    pcrel = (info >> 24) & 1
    length = (info >> 25) & 3
    extern = (info >> 27) & 1
    rtype = (info >> 28) & 0xF
    return r_address, symnum, pcrel, length, extern, rtype

def encode_reloc(addr, symnum, pcrel, length, extern, rtype):
    return struct.pack('<iI', addr, (symnum & 0xFFFFFF) | (pcrel << 24) | (length << 25) | (extern << 27) | (rtype << 28))

def link(objpath, outpath):
    buf = open(objpath, 'rb').read()
    sects, syms = parse_object(buf)

    keep = []
    for s in sects:
        if (s.segname, s.sectname) in (('__LD', '__compact_unwind'), ('__TEXT', '__eh_frame')):
            continue
        if s.flags & 0x02000000:   # S_ATTR_DEBUG
            continue
        if s.segname not in ('__TEXT', '__DATA'):
            die('unexpected section %s,%s' % (s.segname, s.sectname))
        keep.append(s)
    kept = {s.index for s in keep}

    # GOT slots: one per symbol referenced through GOT_LOAD / GOT
    got_syms = []
    for s in keep:
        for ra, info in s.relocs:
            a, sn, pc, ln, ex, ty = decode_reloc(ra, info)
            if ty in (GOT_LOAD, GOT):
                if not ex: die('non-extern GOT relocation')
                if sn not in got_syms: got_syms.append(sn)
    got = Sect()
    got.sectname, got.segname, got.size, got.align, got.flags, got.index = '__got', '__DATA', 8 * len(got_syms), 3, 0, -1
    got.data = bytearray(got.size); got.relocs = []; got.addr = 0

    text = [s for s in keep if s.segname == '__TEXT']
    order = {'__mod_init_func': 0, '__const': 1, '__data': 2, '__got': 3, '__mod_term_func': 4}
    data = [s for s in keep if s.segname == '__DATA' and (s.flags & 0xFF) != S_ZEROFILL]
    if got_syms:
        data.append(got)
    data.sort(key=lambda s: order.get(s.sectname, 5))
    zf = [s for s in keep if s.segname == '__DATA' and (s.flags & 0xFF) == S_ZEROFILL]
    data_all = data + zf
    out_sects = text + data_all
    for i, s in enumerate(out_sects):
        s.out_index = i + 1

    # header size (fixed load command set)
    ncmds = 3 + 3
    sizeofcmds = (72 + 80 * len(text)) + (72 + 80 * len(data_all)) + 72 + 24 + 24 + 80
    hdr_end = 32 + sizeofcmds

    # layout __TEXT
    addr = hdr_end
    for s in text:
        addr = align(addr, 1 << s.align)
        s.out_addr = addr
        addr += s.size
    text_vmsize = align(addr, PAGE)
    # layout __DATA
    addr = text_vmsize
    for s in data:
        addr = align(addr, 1 << s.align)
        s.out_addr = addr
        addr += s.size
    data_filesize = align(addr - text_vmsize, PAGE) if data else 0
    for s in zf:
        addr = align(addr, 1 << s.align)
        s.out_addr = addr
        addr += s.size
    data_vmsize = align(addr - text_vmsize, PAGE)
    linkedit_vm = text_vmsize + data_vmsize
    linkedit_off = text_vmsize + data_filesize
    by_obj = {s.index: s for s in keep}

    def obj_addr_to_out(a):
        for s in keep:
            if s.addr <= a < s.addr + max(s.size, 1):
                return a - s.addr + s.out_addr, s
        # one past the end of a section (e.g. end-of-array labels)
        for s in keep:
            if a == s.addr + s.size:
                return a - s.addr + s.out_addr, s
        die('address 0x%x is not in a kept section' % a)

    # symbols
    for sy in syms:
        sy['out_value'] = 0; sy['out_sect'] = 0; sy['defined'] = False
        if sy['type'] & N_STAB:
            continue
        t = sy['type'] & N_TYPE
        if t == N_SECT:
            if sy['sect'] not in kept:
                continue   # symbol in a dropped section (eh_frame labels)
            s = by_obj[sy['sect']]
            sy['out_value'] = sy['value'] - s.addr + s.out_addr
            sy['out_sect'] = s.out_index
            sy['defined'] = True
        elif t != N_UNDF:
            die('unsupported symbol type for %s' % sy['name'])
    locals_ = [sy for sy in syms if sy['defined'] and not (sy['type'] & N_EXT)]
    extdef = [sy for sy in syms if sy['defined'] and (sy['type'] & N_EXT)]
    undef = [sy for sy in syms if not (sy['type'] & N_STAB) and (sy['type'] & N_TYPE) == N_UNDF]
    out_syms = locals_ + extdef + undef
    for i, sy in enumerate(out_syms):
        sy['out_idx'] = i
    if not any(sy['name'] == '_kmod_info' for sy in extdef):
        die('_kmod_info is not defined')

    extrel, locrel = [], []
    got_slot = {}
    for i, sn in enumerate(got_syms):
        got_slot[sn] = got.out_addr + 8 * i
        sy = syms[sn]
        if sy['defined']:
            struct.pack_into('<Q', got.data, 8 * i, sy['out_value'])
            locrel.append(encode_reloc(got.out_addr + 8 * i, sy['out_sect'], 0, 3, 0, UNSIGNED))
        else:
            extrel.append(encode_reloc(got.out_addr + 8 * i, sy['out_idx'], 0, 3, 1, UNSIGNED))

    for s in keep:
        if s.data is None:
            if s.relocs: die('relocations in a zerofill section')
            continue
        rel = s.relocs
        i = 0
        while i < len(rel):
            ra, info = rel[i]
            a, sn, pc, ln, ex, ty = decode_reloc(ra, info)
            if a & 0x80000000: die('scattered relocation')
            P = s.out_addr + a          # final address of the field
            Pobj = s.addr + a
            if ty == SUBTRACTOR:
                # pair: SUBTRACTOR (minuend B) then UNSIGNED (A): value = A - B + field
                ra2, info2 = rel[i + 1]
                a2, sn2, pc2, ln2, ex2, ty2 = decode_reloc(ra2, info2)
                if ty2 != UNSIGNED or a2 != a: die('bad SUBTRACTOR pair')
                def symaddr(snum, isext):
                    if isext:
                        sy = syms[snum]
                        if not sy['defined']: die('SUBTRACTOR against undefined symbol')
                        return sy['out_value']
                    return None
                fmt = '<q' if ln == 3 else '<i'
                field = struct.unpack_from(fmt, s.data, a)[0]
                if not ex or not ex2: die('non-extern SUBTRACTOR not supported')
                val = symaddr(sn2, ex2) - symaddr(sn, ex) + field
                struct.pack_into(fmt, s.data, a, val)
                i += 2
                continue
            if ln == 3:
                if ty != UNSIGNED or pc: die('unexpected 8-byte relocation type %d' % ty)
                field = struct.unpack_from('<q', s.data, a)[0]
                if ex:
                    sy = syms[sn]
                    if sy['defined']:
                        struct.pack_into('<Q', s.data, a, (sy['out_value'] + field) & 0xFFFFFFFFFFFFFFFF)
                        locrel.append(encode_reloc(P, sy['out_sect'], 0, 3, 0, UNSIGNED))
                    else:
                        extrel.append(encode_reloc(P, sy['out_idx'], 0, 3, 1, UNSIGNED))
                else:
                    tgt, ts = obj_addr_to_out(field)
                    struct.pack_into('<Q', s.data, a, tgt)
                    locrel.append(encode_reloc(P, ts.out_index, 0, 3, 0, UNSIGNED))
            elif ln == 2:
                if not pc: die('absolute 32-bit relocation not supported')
                field = struct.unpack_from('<i', s.data, a)[0]
                k = {SIGNED: 0, SIGNED_1: 1, SIGNED_2: 2, SIGNED_4: 4, BRANCH: 0, GOT_LOAD: 0, GOT: 0}.get(ty)
                if k is None: die('unexpected pc-relative type %d' % ty)
                if ty in (GOT_LOAD, GOT):
                    disp = got_slot[sn] + field - (P + 4)
                elif ex:
                    sy = syms[sn]
                    if sy['defined']:
                        disp = sy['out_value'] + field - (P + 4)
                    elif ty == BRANCH:
                        extrel.append(encode_reloc(P, sy['out_idx'], 1, 2, 1, BRANCH))
                        i += 1
                        continue
                    else:
                        die('pc-relative data reference to undefined %s (needs GOT)' % sy['name'])
                else:
                    Tobj = Pobj + 4 + k + field
                    Tout, _ = obj_addr_to_out(Tobj)
                    disp = Tout - (P + 4 + k)
                if not -(1 << 31) <= disp < (1 << 31): die('displacement overflow')
                struct.pack_into('<i', s.data, a, disp)
            else:
                die('unsupported relocation length %d' % ln)
            i += 1

    # string table + nlist
    strtab = bytearray(b' \0')
    nl = bytearray()
    for sy in out_syms:
        strx = len(strtab)
        strtab += sy['name'].encode() + b'\0'
        if sy['defined']:
            ntype = N_SECT | (sy['type'] & (N_EXT | N_PEXT))
            nl += struct.pack('<IBBHQ', strx, ntype, sy['out_sect'], sy['desc'] & 0xFFFF, sy['out_value'])
        else:
            nl += struct.pack('<IBBHQ', strx, N_UNDF | N_EXT, 0, 0, 0)
    while len(strtab) % 8: strtab += b'\0'

    # __LINKEDIT content: locrel, extrel, symtab, strtab
    le = bytearray()
    locreloff = linkedit_off + len(le); le += b''.join(locrel)
    extreloff = linkedit_off + len(le); le += b''.join(extrel)
    while len(le) % 8: le += b'\0'
    symoff = linkedit_off + len(le); le += nl
    stroff = linkedit_off + len(le); le += strtab
    le_size = len(le)

    def seg_cmd(name, vmaddr, vmsize, fileoff, filesize, maxprot, initprot, ss):
        c = struct.pack('<II16sQQQQiiII', LC_SEGMENT_64, 72 + 80 * len(ss), name.encode(), vmaddr, vmsize,
                        fileoff, filesize, maxprot, initprot, len(ss), 0)
        for s in ss:
            zero = (s.flags & 0xFF) == S_ZEROFILL
            c += struct.pack('<16s16sQQIIIIIIII', s.sectname.encode(), s.segname.encode(), s.out_addr, s.size,
                             0 if zero else s.out_addr, s.align, 0, 0, s.flags, 0, 0, 0)
        return c

    cmds = seg_cmd('__TEXT', 0, text_vmsize, 0, text_vmsize, 7, 5, text)
    cmds += seg_cmd('__DATA', text_vmsize, data_vmsize, text_vmsize, data_filesize, 7, 3, data_all)
    cmds += seg_cmd('__LINKEDIT', linkedit_vm, align(le_size, PAGE), linkedit_off, le_size, 7, 1, [])
    u = uuid.UUID(bytes=hashlib.md5(buf).digest()[:16])
    cmds += struct.pack('<II16s', LC_UUID, 24, u.bytes)
    cmds += struct.pack('<IIIIII', LC_SYMTAB, 24, symoff, len(out_syms), stroff, len(strtab))
    cmds += struct.pack('<II18I', LC_DYSYMTAB, 80,
                        0, len(locals_), len(locals_), len(extdef), len(locals_) + len(extdef), len(undef),
                        0, 0, 0, 0, 0, 0, 0, 0,
                        extreloff, len(extrel), locreloff, len(locrel))
    assert len(cmds) == sizeofcmds, (len(cmds), sizeofcmds)
    hdr = struct.pack('<IiiIIIII', MH_MAGIC_64, 0x01000007, 3, 0xB, ncmds, sizeofcmds, 0x85, 0)

    out = bytearray(linkedit_off + le_size)
    out[0:len(hdr)] = hdr
    out[32:32 + len(cmds)] = cmds
    for s in text + data:
        out[s.out_addr:s.out_addr + s.size] = s.data
    out[linkedit_off:] = le
    open(outpath, 'wb').write(out)
    print('mkkext: %s  __TEXT 0x%x __DATA 0x%x  syms %d (local %d, ext %d, undef %d)  extrel %d locrel %d got %d' % (
        outpath, text_vmsize, data_vmsize, len(out_syms), len(locals_), len(extdef), len(undef),
        len(extrel), len(locrel), len(got_syms)))

if __name__ == '__main__':
    link(sys.argv[1], sys.argv[2])
