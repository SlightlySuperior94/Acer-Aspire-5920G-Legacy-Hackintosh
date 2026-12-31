#!/usr/bin/env python3
"""dumpdiff.py: compare two or more LaptopDump folders and say what moved.

Usage: dumpdiff.py BASE DUMP [DUMP ...]
       dumpdiff.py --chain DUMP1 DUMP2 DUMP3 ...   (each against the one before)
       dumpdiff.py --table DUMP1 DUMP2 ...          (one column per dump: setup items, CMOS, PCI)
       add --setup FILE to name BIOS setup items (the 5920G's own list is found by itself)
       add --ec to list embedded-controller bytes too (they are live sensor data, so off by default)

Binary blocks (CMOS, EC, PM/GPIO I/O, RCBA, BDA/EBDA, ACPI tables, SMBIOS) are
compared byte by byte; text files (pci, msr, memmap, uefi-vars, input, audio,
cpu) line by line, with the lines that always change (timestamps, counters,
TSC, RTC seconds) filtered out. Meant for "I changed one BIOS option, which
bytes moved?" work: change one setting per dump, run with --chain.

26 Nov 2026. Read-only; it never writes into a dump folder.
"""
import os, sys, difflib, re

# Bytes that change on every boot or every second, per file. Offsets are the
# ones LaptopDump writes: cmos.bin is index 0x00-0x7F, cmos-ext.bin 0x80-0xFF.
NOISY = {
    'cmos.bin': set(range(0x00, 0x0E)) | {0x40, 0x41},  # RTC time, alarm, status A-D; 40-41 new every boot on the 5920G
    'io-pm.bin': set(range(0x00, 0x04)) | set(range(0x08, 0x0C)) | set(range(0x20, 0x24)) | set(range(0x28, 0x30))
                 | set(range(0x34, 0x38)) | set(range(0x60, 0x62)) | set(range(0x64, 0x68)),
    # Intel PMBASE: PM1 status, PM timer, GPE0 status, SMI status, TCO reload
    # counter and TCO1/TCO2 status. Live counters and latches, not settings.
    'mem-bda.bin': {0x6C, 0x6D, 0x6E, 0x6F, 0x70, 0x17, 0x18, 0x1A, 0x1B, 0x1C, 0x1D} | set(range(0x1E, 0x3E)),
    # BIOS tick count, keyboard flags and buffer
}
TEXT_NOISE = re.compile(r'(time|tsc|timer|tick|counter|elapsed|seconds|uptime|0x10 \(TSC\)|IA32_TIME|MPERF|APERF|ms\b)', re.I)

BINARY = ['cmos.bin', 'cmos-ext.bin', 'ec-1.bin', 'ec-2.bin', 'io-pm.bin', 'io-gpio.bin',
          'rcba.bin', 'mem-bda.bin', 'mem-ebda.bin', 'smbios-bios.bin']
TEXT = ['summary.txt', 'pci.txt', 'msr.txt', 'cpu.txt', 'memmap.txt', 'uefi-vars.txt', 'input.txt', 'audio.txt']

CMOS_NAMES = {0x0E: 'diag status', 0x0F: 'shutdown status', 0x10: 'floppy types', 0x12: 'HDD types',
              0x14: 'equipment', 0x15: 'base mem lo', 0x16: 'base mem hi', 0x17: 'ext mem lo',
              0x18: 'ext mem hi', 0x2E: 'checksum hi', 0x2F: 'checksum lo', 0x32: 'century'}


def rd(p):
    try:
        return open(p, 'rb').read()
    except OSError:
        return None


def bin_diff(name, a, b, base_off=0):
    out = []
    if a is None or b is None:
        if (a is None) != (b is None):
            out.append('  %s: only in %s' % (name, 'second' if a is None else 'first'))
        return out
    if len(a) != len(b):
        out.append('  %s: size %d -> %d' % (name, len(a), len(b)))
    noisy = NOISY.get(name, set())
    runs, cur = [], None
    for i in range(min(len(a), len(b))):
        if a[i] != b[i] and i not in noisy:
            if cur and i == cur[1] + 1:
                cur[1] = i
            else:
                cur = [i, i]
                runs.append(cur)
    for s, e in runs[:40]:
        off = base_off + s
        label = CMOS_NAMES.get(off, '') if name.startswith('cmos') else ''
        if e - s < 8:
            for i in range(s, e + 1):
                o = base_off + i
                bits = a[i] ^ b[i]
                lab = CMOS_NAMES.get(o, '') if name.startswith('cmos') else ''
                out.append('  %s +0x%03X: %02X -> %02X  (bits %s)%s' % (
                    name, o, a[i], b[i], ' '.join(str(k) for k in range(8) if bits >> k & 1),
                    '  ' + lab if lab else ''))
        else:
            out.append('  %s +0x%03X..0x%03X: %d bytes differ%s' % (name, off, base_off + e, e - s + 1,
                                                                    '  ' + label if label else ''))
    if len(runs) > 40:
        out.append('  %s: %d more runs not shown' % (name, len(runs) - 40))
    return out


def txt_lines(p):
    try:
        return [l.rstrip('\n') for l in open(p, encoding='utf-8', errors='replace')]
    except OSError:
        return None


def txt_diff(name, a, b):
    if a is None or b is None:
        return ['  %s: only in %s' % (name, 'second' if a is None else 'first')] if (a is None) != (b is None) else []
    out = []
    for l in difflib.unified_diff(a, b, lineterm='', n=0):
        if l.startswith(('---', '+++', '@@')):
            continue
        if TEXT_NOISE.search(l):
            continue
        out.append('  %s %s' % (name, l[:160]))
    if len(out) > 60:
        out = out[:60] + ['  %s: %d more changed lines not shown' % (name, len(out) - 60)]
    return out


def acpi_diff(da, db):
    out = []
    pa, pb = os.path.join(da, 'acpi'), os.path.join(db, 'acpi')
    fa = set(os.listdir(pa)) if os.path.isdir(pa) else set()
    fb = set(os.listdir(pb)) if os.path.isdir(pb) else set()
    strip = lambda n: re.sub(r'^\d+-', '', n)
    ma = {strip(n): n for n in fa}
    mb = {strip(n): n for n in fb}
    for k in sorted(set(ma) | set(mb)):
        if k not in ma or k not in mb:
            continue  # a table that only one dump staged is not a BIOS change
        a, b = rd(os.path.join(pa, ma[k])), rd(os.path.join(pb, mb[k]))
        if a != b:
            n = sum(1 for x, y in zip(a, b) if x != y) + abs(len(a) - len(b))
            out.append('  acpi/%s: %d bytes differ (size %d -> %d)' % (k, n, len(a), len(b)))
    return out


def compare(da, db, toks=(), ec=False):
    out = []
    for t in toks:
        va, vb = setup_val(da, t), setup_val(db, t)
        if va != vb:
            out.append('  setup %s: %s -> %s' % (t[5], setup_name(t, va), setup_name(t, vb)))
    for n in BINARY:
        if n.startswith('ec-') and not ec:
            continue
        if n == 'pci.txt':
            continue
        a, b = rd(os.path.join(da, n)), rd(os.path.join(db, n))
        if n == 'cmos-ext.bin' and a and b:
            a, b = a[128:], b[128:]          # 00-7F mirrors 80-FF on ICH
        out += bin_diff(n, a, b, 0x80 if n == 'cmos-ext.bin' else 0)
    out += acpi_diff(da, db)
    out += pci_table([da, db])
    for n in TEXT:
        if n == 'pci.txt':
            continue
        out += txt_diff(n, txt_lines(os.path.join(da, n)), txt_lines(os.path.join(db, n)))
    return out


# --- Phoenix TrustedCore setup items (5920G and its MXM V3 family) -------------
# 5920G-setup-options.txt lists every option as
# "number flags byte.bit width name A=... [choices]". Checked against dumps of
# 26 Nov 2026: storage class 0 (flags & 7 == 0) is the RTC bank at the same
# index (cmos.bin), every other class is the extended bank (72/73) at index + 1
# (cmos-ext.bin). That placement explains all 11 extended-bank bits that moved.
def load_setup(path):
    import ast
    toks = []
    for l in open(path, encoding='latin1'):
        m = re.match(r'([0-9a-f]{3})\s+([0-9a-f]{2})\s+([0-9a-f]{3})\.(\d)\s+(\d+)\s+(.*?)\s+A=.*?(\[.*\])?\s*$', l.rstrip())
        if not m:
            continue
        try:
            opts = ast.literal_eval(m[7]) if m[7] else []
        except Exception:
            opts = []
        toks.append((int(m[1], 16), int(m[2], 16), int(m[3], 16), int(m[4]), int(m[5]), m[6].strip().rstrip(':'), opts))
    return toks


def setup_val(d, t):
    _, f, a, s, w, _, _ = t
    buf, i = (rd(os.path.join(d, 'cmos.bin')), a) if f & 7 == 0 else (rd(os.path.join(d, 'cmos-ext.bin')), a + 1)
    if not buf or i + 1 > len(buf):
        return None
    v = int.from_bytes(buf[i:i + 2].ljust(2, b'\0'), 'little')
    return (v >> s) & ((1 << w) - 1)


def setup_name(t, v):
    if v is None:
        return '?'
    return t[6][v] if v < len(t[6]) else str(v)


def setup_bits(toks):
    """CMOS bits that belong to a setup item, as (file, index, bit)."""
    out = set()
    for _, f, a, s, w, _, _ in toks:
        for j in range(w):
            b = a * 8 + s + j
            out.add(('cmos.bin', b >> 3, b & 7) if f & 7 == 0 else ('cmos-ext.bin', (b >> 3) + 1, b & 7))
    return out


# --- PCI, per device and register ----------------------------------------------
# Registers that move by themselves: status words, and on Broadcom NICs the VPD
# address/data pair and the register/memory windows that the last driver left.
PCI_NOISE = {'*': {6, 7}, '14e4': set(range(0x50, 0x60)) | set(range(0x78, 0x80)) | {0x90} | set(range(0xE8, 0x100))}


def pci(d):
    devs, cur = {}, None
    try:
        lines = open(os.path.join(d, 'pci.txt'))
    except OSError:
        return devs
    for l in lines:
        m = re.match(r'([0-9a-f]{2}:[0-9a-f]{2}\.[0-7]) id ([0-9a-f]{4}):(\S+) class (\S+)', l)
        if m:
            cur = m[1]
            devs[cur] = [m[2], m[4], bytearray(256)]
            continue
        m = re.match(r'([0-9a-f]{4}): ((?:[0-9a-f]{2} ?){16})', l)
        if m and cur:
            o = int(m[1], 16)
            devs[cur][2][o:o + 16] = bytes.fromhex(m[2].replace(' ', ''))
    return devs


def pci_table(ds):
    P = [pci(d) for d in ds]
    out = []
    for k in sorted(set().union(*[p.keys() for p in P])):
        if any(k not in p for p in P):
            out.append('  pci %s: %s' % (k, ' '.join('yes' if k in p else '--' for p in P)))
            continue
        ven, cls = P[0][k][0], P[0][k][1]
        noise = PCI_NOISE['*'] | PCI_NOISE.get(ven, set())
        for o in range(256):
            col = [p[k][2][o] for p in P]
            if len(set(col)) > 1 and o not in noise:
                out.append('  pci %s (%s class %s) +%02x: %s' % (k, ven, cls, o, ' '.join('%02x' % c for c in col)))
    return out


def table(ds, toks, ec):
    print('dumps: ' + ' | '.join(os.path.basename(d.rstrip('/')) for d in ds))
    if toks:
        print('BIOS setup items that differ:')
        n = 0
        for t in toks:
            vs = [setup_val(d, t) for d in ds]
            if len(set(vs)) > 1:
                n += 1
                print('  %-34s %s' % (t[5][:34], ' | '.join(setup_name(t, v) for v in vs)))
        if not n:
            print('  none')
    own = setup_bits(toks) if toks else set()
    print('CMOS bytes that differ (bits that no setup item owns, outside the clock and checksum):')
    for fn in ('cmos.bin', 'cmos-ext.bin'):
        bufs = [rd(os.path.join(d, fn)) for d in ds]
        if not all(bufs):
            continue
        rng = range(0x0E, 128) if fn == 'cmos.bin' else range(128, 256)   # ext 00-7F mirrors 80-FF
        for i in rng:
            col = [b[i] for b in bufs]
            if len(set(col)) < 2 or (fn == 'cmos.bin' and i in (0x2E, 0x2F, 0x40, 0x41)):
                continue
            x = 0
            for c in col:
                x |= c ^ col[0]
            free = [b for b in range(8) if x >> b & 1 and (fn, i, b) not in own]
            if free:
                print('  %s %02X bits %s: %s' % (fn, i, ','.join(map(str, free)), ' '.join('%02X' % c for c in col)))
    print('PCI registers that differ:')
    print('\n'.join(pci_table(ds)) or '  none')
    if ec:
        print('EC bytes that differ (live data mostly):')
        for fn in ('ec-1.bin', 'ec-2.bin'):
            bufs = [rd(os.path.join(d, fn)) for d in ds]
            if all(bufs):
                for i in range(min(map(len, bufs))):
                    col = [b[i] for b in bufs]
                    if len(set(col)) > 1:
                        print('  %s %02X: %s' % (fn, i, ' '.join('%02X' % c for c in col)))


def find_setup(dirs):
    """The table of the 5920G's setup options beside this script, when the dumps come from an Aspire 5920G."""
    try:
        if 'Aspire 5920G' not in open(os.path.join(dirs[0], 'summary.txt'), errors='replace').read():
            return None
    except OSError:
        return None
    p = os.path.join(os.path.dirname(os.path.abspath(__file__)), '5920G-setup-options.txt')
    return p if os.path.exists(p) else None


def main(argv):
    chain, tab, ec = '--chain' in argv, '--table' in argv, '--ec' in argv
    setup = None
    if '--setup' in argv:
        i = argv.index('--setup')
        setup = argv[i + 1]
        argv = argv[:i] + argv[i + 2:]
    dirs = [a for a in argv if not a.startswith('--')]
    if len(dirs) < 2:
        print(__doc__)
        return 2
    setup = setup or find_setup(dirs)
    toks = load_setup(setup) if setup else []
    if tab:
        table(dirs, toks, ec)
        return 0
    pairs = list(zip(dirs, dirs[1:])) if chain else [(dirs[0], d) for d in dirs[1:]]
    for a, b in pairs:
        print('== %s -> %s' % (os.path.basename(a.rstrip('/')), os.path.basename(b.rstrip('/'))))
        lines = compare(a, b, toks, ec)
        print('\n'.join(lines) if lines else '  no change outside the always-changing bytes')
        print()
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
