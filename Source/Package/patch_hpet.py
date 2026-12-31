#!/usr/bin/env python3
"""Apple's AppleHPET of 10.5 - 10.7: take out one late write that lands in another driver's stack (OpenCore Kernel > Patch).

AppleHPET::start() waits for AppleIntelCPUPowerManagement with addNotification(..., cpuDriverPublished, this, &done), and
`done` is one byte on its own stack. When the power driver comes up after start() has returned, cpuDriverPublished() still
writes 1 there, into whatever driver is starting on that stack by then. Seen on the 5920G, 10.6.8 64-bit, 1 Jan 2027: the
byte was the top of the Ethernet driver's card pointer (ff -> 01), general protection fault in safeMetaCast 2.6 s after
the kernel start. The patch turns that one write into NOPs; only start() itself ever reads the byte, and then merely to
drop a notifier that has done its work. 10.4.11 has no such code; in 10.8 and newer Apple repaired it.
Checked against AppleHPET 1.4 (10.5.8), 1.5 (10.6.8), 1.7 (10.7.5) from Apple's updates: one place per slice. In another
release's file that differs, OpenCore finds nothing and changes nothing."""

IDENTIFIER = 'com.apple.driver.AppleHPET'
# release, arch, Darwin, the write + what follows it, mask (00 = address the kernel fills in; '' = compare all)
_TABLE = (
    ('10.5', 'i386', 9, 'c60001 83c47c b801000000', ''),
    ('10.6', 'x86_64', 10, '41c6450001 b801000000', ''),
    ('10.6', 'i386', 10, 'c60001 b801000000', ''),
    ('10.7', 'x86_64', 11, 'c60301 488b05 00000000 488b00', 'ffffff ffffff 00000000 ffffff'),
    ('10.7', 'i386', 11, 'c60701 a1 00000000 3b45f0 750d', 'ffffff ff 00000000 ffffff ffff'),
)


def hpet_entries():
    out = []
    for rel, arch, darwin, find, mask in _TABLE:
        n = len(find.split()[0]) // 2
        f, m = bytes.fromhex(find.replace(' ', '')), bytes.fromhex(mask.replace(' ', ''))
        r = b'\x90' * n + f[n:]
        assert len(m) in (0, len(f)) and (not m or all(a & ~b & 255 == 0 for a, b in zip(f, m))), rel
        out.append({'Arch': arch, 'Base': '', 'Comment': 'AppleHPET: no late write into the stack of another driver (start-up panic), %s %s' % (rel, arch),
                    'Count': 1, 'Enabled': True, 'Find': f, 'Identifier': IDENTIFIER, 'Limit': 0, 'Mask': m,
                    'MaxKernel': '%d.99.99' % darwin, 'MinKernel': '%d.0.0' % darwin, 'Replace': r, 'ReplaceMask': m, 'Skip': 0})
    return out
