# hibnv.py (acer-everything-3, 29 Dec 2026): the hibernate record and the plist work around it. Python 2.7 and 3.
#   arm   <hibernate.rec> <nvram text>        the record for HibernateGuard.efi: where the image is, and Mavericks' start-up entry
#   state <hibernate.rec>                     "ready", "used", "none" or "damaged"
#   clear <nvram.plist>                       takes out what versions 1 to 3 kept there; prints "cleared" or "was clear"
#   guard <config.plist>                      exit 0 when HibernateGuard.efi is switched on in it
#   acpi  <config.plist> <table>              exit 0 when that ACPI table is switched on in it
#   both  <config.plist> <table>              (acer-hib6b) acpi and guard in one start: exit 0 both, 3 the table but no guard, 1 no table
#   have  <nvram text>                prints the boot-image as hex when boot-image and Boot0082 are both there
#   schema <config.plist>                     exit 0 when NVRAM > LegacySchema has "*" for both GUIDs
#   place <image> <boot-device-path hex> <whole disk> [look]   what OS X would say of the image's place, as nvram text; 10.10 and 10.11 take it
#                                             out at the wake. Only when the disk holds an image's header there (look: not checked)
#   mode  <config.plist> [VALUE]              prints Misc > Boot > HibernateMode, or sets it by editing only that line
#   tables <5920G|8730G> (ioreg -lw0 on stdin)  exit 0 when hibernating cannot reach the BIOS settings; else says why not
import os, re, sys, struct, zlib, plistlib, binascii

APPLE = '7C436110-AB2A-4BBB-A880-FE41995C9F82'
EFI = '8BE4DF61-93CA-11D2-AA0D-00E098032B8C'
PY3 = sys.version_info[0] >= 3

def load(p):
    if PY3:
        f = open(p, 'rb')
        try: return plistlib.load(f)
        finally: f.close()
    return plistlib.readPlist(p)

def raw(v): return v if PY3 else getattr(v, 'data', v)
def data(b): return b if PY3 else plistlib.Data(b)

def save(obj, p):
    n = p + '.new'
    if PY3:
        f = open(n, 'wb')
        try: plistlib.dump(obj, f)
        finally: f.close()
    else:
        plistlib.writePlist(obj, n)
    load(n)                       # must read back
    os.rename(n, p)

def unescape(t):                  # nvram prints data as text, with %xx for bytes that are not printable
    return binascii.unhexlify(''.join(m.group(1) if m.group(1) else '%02x' % ord(m.group(2))
        for m in re.finditer(r'%([0-9a-f]{2})|(.)', t, re.S)))

def path_ok(b):                   # a device path: nodes that fit exactly, closed by 7F FF 04 00
    b, i = bytearray(b), 0
    while i + 4 <= len(b):
        n = b[i + 2] + 256 * b[i + 3]
        if n < 4: return False
        if b[i] == 0x7f and b[i + 1] == 0xff: return i + n == len(b) and i > 0
        i += n
    return False

TABLES = {'5920G': '43524553544c4e45', '8730G': '43414e5449474120'}      # the BIOS's own name for its DSDT: CRESTLNE, CANTIGA
IDS = {'5920G': '21010000', '8730G': '7e010000'}      # Acer's own number for the laptop, on the LPC bridge: 0121, 017e
def node(t, name):                                    # one device's own properties in ioreg's text, up to the next device
    m = re.search(r'\+-o %s[ @][^\n]*\n(.*?)(?=\+-o |\Z)' % name, t, re.S)
    return m.group(1) if m else ''

def tables(model):
    t = getattr(sys.stdin, 'buffer', sys.stdin).read().decode('latin-1')
    m = re.search(r'"DSDT"=<([0-9a-f]+)', t); d = m.group(1) if m else ''
    if not d:      # 10.10 and newer keep the tables out of ioreg: ask the LPC bridge for the laptop and the clock for the ports OS X gave it
        lpc, ports = node(t, 'LPCB'), re.findall(r'"IODeviceMemory" = ([^\n]*)', node(t, 'RTC'))
        mine = '"subsystem-vendor-id" = <25100000>' in lpc and '"subsystem-id" = <%s>' % IDS[model] in lpc
        two = [p.strip() for p in ports] == ['(({"address"=112,"length"=2}))']
    else:
        mine = TABLES[model] in d[:72]
        two = not re.search('470170007000[0-9a-f]{2}0[48]', d) and re.search('470170007000[0-9a-f]{2}02', d)
    if not mine: why = 'this is not the %s, or OS X does not show its tables.' % model
    elif not two:
        why = "OS X can reach the BIOS settings in the clock chip with this OpenCore setup. Install the newest Acer EFI first."
    elif not re.search(r'"HibernateAssist" = 0\b', t): why = "the fan driver's own hibernation help is on. Install the newest Acer EFI first."
    else: return
    print(why); sys.exit(1)

def ram(txt):
    f = open(txt); v = dict(l.rstrip('\n').split('\t', 1) for l in f if '\t' in l); f.close()
    out = []
    for k, skip in (('boot-image', 0), (EFI + ':Boot0082', 8)):
        b = unescape(v[k]) if k in v else b''
        ok = path_ok(b[skip:]) and (not skip or bytearray(b)[4] + 256 * bytearray(b)[5] == len(b) - 8)
        out.append(b if ok else None)
    return out[0], out[1]

def place(img, path, disk, look=None):
    import fcntl
    b = bytearray(binascii.unhexlify(path.encode('ascii'))); i = hd = 0
    if not path_ok(b): sys.exit('the start-up device path does not read')
    while b[i] != 0x7f:                                       # the partition's node
        n = b[i + 2] + 256 * b[i + 3]
        if (b[i], b[i + 1], n) == (4, 1, 42): hd = i; break
        i += n
    if not hd: sys.exit('no partition in the start-up device path')
    f = open(img, 'rb')
    try: at = os.environ.get('FIX_L2P') or struct.unpack('<Iqq', fcntl.fcntl(f.fileno(), 49, struct.pack('<Iqq', 0, 0, 0)))[2]      # F_LOG2PHYS
    finally: f.close()
    at = int(at) + 512 * struct.unpack('<Q', bytes(b[hd + 8:hd + 16]))[0]
    if not look:
        try: d = open(disk, 'rb', 0); d.seek(at); there = d.read(4096); d.close()      # the raw disk: the file may still show what was cached before the sleep
        except (IOError, OSError): there = b'emis'; sys.stderr.write('could not read %s, so the place is not checked here. HibernateGuard checks it\n' % disk)
        if not (b'zzzz' in there[:512] or b'emis' in there[:512]): sys.exit('the disk does not hold an image at %x' % at)
    v = bytearray(b[:hd]); i = 0
    while i < hd:                                             # OS X writes "no port multiplier" as 0 in this path
        if (v[i], v[i + 1]) == (3, 18) and v[i + 6:i + 8] == b'\xff\xff': v[i + 6:i + 8] = b'\0\0'
        i += v[i + 2] + 256 * v[i + 3]
    n = ('%x' % at).encode('utf-16-le') if PY3 else ''.join(c + '\0' for c in '%x' % at)
    v = bytes(v) + struct.pack('<BBH', 4, 4, len(n) + 6) + n + b'\0\0\x7f\xff\x04\0'
    esc = lambda x: ''.join('%%%02x' % c for c in bytearray(x))
    print('boot-image\t' + esc(v)); print(EFI + ':Boot0082\t' + esc(struct.pack('<IHH', 1, len(b), 0) + bytes(b)))

def arm(p, txt):                  # one 512-byte sector, laid out as in HibernateGuard.h
    img, b82 = ram(txt)
    if img is None or b82 is None: sys.exit('boot-image or Boot0082 is missing in the running NVRAM')
    if len(img) + len(b82) > 492: sys.exit('the record does not fit')
    d = struct.pack('<HH', len(img), len(b82)) + (img + b82).ljust(492, b'\0')
    f = open(p + '.new', 'wb'); f.write(b'HIBREC01RADY' + d + struct.pack('<I', zlib.crc32(d) & 0xffffffff)); f.flush(); os.fsync(f.fileno()); f.close()
    os.rename(p + '.new', p)

def state(p):
    if not os.path.exists(p): return 'none'
    f = open(p, 'rb'); b = f.read(); f.close()
    if len(b) != 512 or b[:8] != b'HIBREC01' or struct.unpack('<I', b[508:])[0] != zlib.crc32(b[12:508]) & 0xffffffff: return 'damaged'
    return {b'RADY': 'ready', b'USED': 'used'}.get(b[8:12], 'damaged')

def guard(p):
    return [1 for d in load(p).get('UEFI', {}).get('Drivers', []) if d.get('Path') == 'HibernateGuard.efi' and d.get('Enabled') is True] == [1]

def ours(nv):
    a = nv.get('Add', {})
    return [(g, k) for g, k in ((APPLE, 'boot-image'), (APPLE, 'IOHibernateRTCVariables'), (EFI, 'Boot0082'), (EFI, 'BootNext'))
            if k in a.get(g, {})]

def clear(p):
    nv = load(p)
    hit = ours(nv)
    for g, k in hit: del nv['Add'][g][k]
    if hit: save(nv, p)
    print('cleared' if hit else 'was clear')

def mode(p, val=None):
    s = open(p).read()
    m = re.findall(r'(<key>HibernateMode</key>\s*<string>)([^<]*)(</string>)', s)
    if len(m) != 1: sys.exit('HibernateMode not found once in ' + p)
    if val is None: print(m[0][1]); return
    t = re.sub(r'(<key>HibernateMode</key>\s*<string>)[^<]*(</string>)', lambda x: x.group(1) + val + x.group(2), s)
    n = p + '.new'; f = open(n, 'w'); f.write(t); f.close()
    if open(n).read() != t: sys.exit('read-back failed')
    os.rename(n, p)

cmd, a = sys.argv[1], sys.argv[2:]
if cmd == 'tables': tables(sys.argv[2]); sys.exit(0)
if cmd == 'arm': arm(a[0], a[1])
elif cmd == 'clear': clear(a[0])
elif cmd == 'state': print(state(a[0]))
elif cmd == 'guard': sys.exit(0 if guard(a[0]) else 1)
elif cmd == 'both':               # acer-hib6b: "acpi" and "guard" from one start and one read: 0 both, 3 the table but no guard, 1 no table
    c = load(a[0])
    if not [1 for d in c.get('ACPI', {}).get('Add', []) if d.get('Path') == a[1] and d.get('Enabled') is True]: sys.exit(1)
    sys.exit(0 if [1 for d in c.get('UEFI', {}).get('Drivers', []) if d.get('Path') == 'HibernateGuard.efi' and d.get('Enabled') is True] == [1] else 3)
elif cmd == 'acpi': sys.exit(0 if [1 for d in load(a[0]).get('ACPI', {}).get('Add', []) if d.get('Path') == a[1] and d.get('Enabled') is True] else 1)
elif cmd == 'have':
    img, b82 = ram(a[0])
    if img is None or b82 is None: sys.exit(1)
    print(binascii.hexlify(img).decode('ascii'))
elif cmd == 'place': place(*a)
elif cmd == 'schema':
    ls = load(a[0]).get('NVRAM', {}).get('LegacySchema', {})
    sys.exit(0 if '*' in ls.get(APPLE, []) and '*' in ls.get(EFI, []) else 1)
elif cmd == 'mode': mode(a[0], a[1] if len(a) > 1 else None)
else: sys.exit('unknown: ' + cmd)
