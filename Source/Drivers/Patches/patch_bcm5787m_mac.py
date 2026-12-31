#!/usr/bin/env python3
"""Give AppleBCM5787MEthernet (class BCM5751Enet, iAtkos v7, 10.5) the chip's real MAC address.

The iAtkos build disabled the NVRAM path in getAdapterInfo (jmp at i386 0x9ed8 skips
InitNVRam / CheckNVRam, whose magic 0xaa559966 check fails on the 5787M self-boot image)
and hard-coded getHardwareAddress to ba:ad:f0:0d:ba:ad. The permanent-address field at
this+0x318 is therefore never filled, and SetMacAddress programs zeros into MAC_ADDR_0..3.

This patch adds ensureMac(this), the same order the Linux tg3 driver uses
(tg3_get_device_address) minus the NVRAM step:
  1. keep this+0x318 if it already is a non-zero unicast address;
  2. else, when the registers are mapped (this+0xe1c != 0), the bootcode mailbox in NIC SRAM
     0x0c14 / 0x0c18 through the driver's own memRdInd (PCI config window 0x7c / 0x84),
     used only when the high word carries the 0x484b signature;
  3. else MAC_ADDR_0_HIGH / LOW (BAR0 + 0x410 / 0x414), as the bootcode left them;
  4. else leave this+0x318 zero and try again on the next call.
ensureMac runs at the entry of SetMacAddress (before the driver's first write of the MAC
registers) and of getHardwareAddress, so every consumer sees the same address.

Code placement (i386 __text addresses; the slice is MH_OBJECT, so no byte we write may sit
under a relocation entry; the script checks this against the relocation table):
  0x1292..0x12d9  getHardwareAddress + SetMacAddress stub (0x12da is a _bcopy reloc slot, untouched)
  0x416d..0x4173  SetMacAddress: "movl $0,-0x1c(%ebp)" -> "call stub; 2-byte nop"
  0xd532..0xd5a7  ensureMac, and 0xd5ac..0xd5d9 store/valid helpers, both inside CheckNVRam,
                  which is dead code (its only caller is behind the jmp at 0x9ed8).

Usage: patch_bcm5787m_mac.py <original MacOS binary> <patched output>
"""
import hashlib
import struct
import sys

ORIG_MD5 = 'c260e0403c59dcc27a0fb19a3f151971'

# (i386 __text address, original bytes, new bytes)
PATCHES = [
    (0x1292,
     '5589e58b55088b4d0cb8ba00000090908801b8ad0000009090884101b8f00000009090884102'
     'b80d0000009090884103b8ba0000009090884104b8ad000000909088410531c0c9c3',
     # getHardwareAddress: ensureMac(this); *addr = this+0x318 (6 bytes); return 0
     '5589e5ff7508e895c200008b55088b4d0c8b821803000089010fb7821c030000668941043'
     '1c0c9c3'
     # setMacStub: movl $0,-0x1c(%ebp); push %esi; call ensureMac; pop %ecx; ret
     'c745e40000000056e86bc2000059c3'
     + '90' * 17),
    (0x416d, 'c745e400000000', 'e848d1ffff6690'),
    (0xd532,
     '8b9558fdffff891424ff90f00000008b955cfdffff8b02891424ff501c8b9560fdffff8b0289'
     '1424ff501c8b9564fdffff8b02891424ff501c8b9568fdffff8b02891424ff501c8b956cfdff'
     'ff8b02891424ff501c8b9570fdffff8b02891424ff501c8b550c8b028b9558fdffff89542408'
     'c7442404',
     # ensureMac
     '5589e5565383ec088b7508e87e000000755d80be1c0e0000007454893424c7442404140c0000'
     'e84159ffff89c3c1e810663d4b4875118344240404e82c59ffffe83500000075288b8ea40000'
     '008b99100400008b8114040000e81c000000750f31c08986180300006689861c03000083c408'
     '5b5e5dc3'),
    (0xd5ac,
     '8b550c891424ff90240100008b9558fdffff8b02891424ff501c6683bfa40000005a75438b55'
     '080fb782c0030000',
     # store (bswap lo; +0x31a = lo; +0x319 = bl; +0x318 = bh) falling into valid
     '0fc889861a030000889e1903000088be18030000f6861803000001750e0fb7861c0300000b86'
     '18030000c331c0c3'),
]
# Must hold for the CheckNVRam body to be dead (iAtkos: jne 0x9f4b -> jmp 0x9f4b).
GUARDS = [(0x9ed8, 'eb71')]


def i386_slice(data):
    magic, n = struct.unpack_from('>2I', data, 0)
    assert magic == 0xcafebabe, 'not a fat binary'
    for i in range(n):
        cpu, sub, off, size, align = struct.unpack_from('>5i', data, 8 + 20 * i)
        if cpu == 7:
            return off, size
    raise AssertionError('no i386 slice')


def text_section(sl):
    assert struct.unpack_from('<I', sl, 0)[0] == 0xfeedface
    ncmds = struct.unpack_from('<I', sl, 16)[0]
    off = 28
    secs = []
    for _ in range(ncmds):
        cmd, cs = struct.unpack_from('<2I', sl, off)
        if cmd == 1:
            for j in range(struct.unpack_from('<I', sl, off + 48)[0]):
                so = off + 56 + 68 * j
                name = sl[so:so + 16].rstrip(b'\0')
                addr, size, fo, al, ro, nr, fl = struct.unpack_from('<7I', sl, so + 32)
                secs.append((name, addr, size, fo, ro, nr))
        off += cs
    text = [s for s in secs if s[0] == b'__text']
    assert len(text) == 1
    return text[0]


def reloc_slots(sl, ro, nr):
    slots = set()
    for k in range(nr):
        a, b = struct.unpack_from('<2I', sl, ro + 8 * k)
        if a & 0x80000000:
            addr, length = a & 0xffffff, (a >> 28) & 3
        else:
            addr, length = a, (b >> 25) & 3
        slots.update(range(addr, addr + (1 << length)))
    return slots


def patch(data):
    assert hashlib.md5(data).hexdigest() == ORIG_MD5, 'input is not the original AppleBCM5787MEthernet binary'
    off, size = i386_slice(data)
    sl = data[off:off + size]
    name, taddr, tsize, tfo, ro, nr = text_section(sl)
    assert taddr == 0
    slots = reloc_slots(sl, ro, nr)
    out = bytearray(data)
    for addr, want in GUARDS:
        want = bytes.fromhex(want)
        assert sl[tfo + addr:tfo + addr + len(want)] == want, 'guard at 0x%x changed' % addr
    for addr, old, new in PATCHES:
        old, new = bytes.fromhex(old), bytes.fromhex(new)
        assert len(old) == len(new), 'length mismatch at 0x%x' % addr
        assert addr + len(new) <= tsize
        fo = off + tfo + addr
        assert bytes(out[fo:fo + len(old)]) == old, 'unexpected original bytes at 0x%x' % addr
        hit = slots.intersection(range(addr, addr + len(new)))
        assert not hit, 'patch at 0x%x overlaps relocation bytes %s' % (addr, sorted(hex(h) for h in hit))
        out[fo:fo + len(new)] = new
    return bytes(out)


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    data = open(sys.argv[1], 'rb').read()
    out = patch(data)
    open(sys.argv[2], 'wb').write(out)
    print('patched', sys.argv[2], hashlib.md5(out).hexdigest())


if __name__ == '__main__':
    main()
