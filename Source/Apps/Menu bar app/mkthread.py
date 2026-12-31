#!/usr/bin/env python3
"""mkthread.py exe: replace ld64.lld's LC_MAIN with LC_UNIXTHREAD (x86_64, rip = the LC_MAIN entry, which build.sh
points at start.s's `start`). 10.6 / 10.7 dyld only knows LC_UNIXTHREAD for executables (LC_MAIN is 10.8+)."""
import struct, sys
LC_MAIN, LC_UNIXTHREAD, LC_SEGMENT_64 = 0x80000028, 0x5, 0x19
p = sys.argv[1]
b = bytearray(open(p, 'rb').read())
magic, cpu, sub, ftype, ncmds, size, flags, _ = struct.unpack_from('<IiiIIIII', b, 0)
assert magic == 0xFEEDFACF and ftype == 2, 'not a 64-bit MH_EXECUTE'
off = 32; cmds = []; text_vm = None; first_sect = None; entry = None
for _ in range(ncmds):
    cmd, cs = struct.unpack_from('<II', b, off)
    raw = bytes(b[off:off + cs])
    if cmd == LC_SEGMENT_64:
        seg = raw[8:24].rstrip(b'\0')
        vmaddr, vmsize, fileoff, filesize, _, _, nsects, _ = struct.unpack_from('<QQQQiiII', raw, 24)
        if seg == b'__TEXT':
            text_vm = vmaddr
        for i in range(nsects):
            so = struct.unpack_from('<I', raw, 72 + 80 * i + 48)[0]
            if so and (first_sect is None or so < first_sect):
                first_sect = so
    if cmd == LC_MAIN:
        entry = struct.unpack_from('<Q', raw, 8)[0]
    else:
        cmds.append(raw)
    off += cs
assert entry is not None and text_vm is not None, 'no LC_MAIN / __TEXT'
regs = [0] * 21
regs[16] = text_vm + entry                                   # rip
th = struct.pack('<IIII', LC_UNIXTHREAD, 16 + 21 * 8, 4, 42) + struct.pack('<21Q', *regs)
cmds.append(th)
new = b''.join(cmds)
assert 32 + len(new) <= first_sect, 'no room for LC_UNIXTHREAD: link with a larger -headerpad'
b[32:32 + size] = b'\0' * size
b[32:32 + len(new)] = new
struct.pack_into('<II', b, 16, len(cmds), len(new))
open(p, 'wb').write(b)
print('LC_UNIXTHREAD rip 0x%x, %d load commands, %d bytes (room up to %d)' % (regs[16], len(cmds), len(new), first_sect - 32))
