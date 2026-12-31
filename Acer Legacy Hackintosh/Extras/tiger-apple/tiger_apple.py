# tiger_apple.py: Apple's own 10.4.11 kernel, drivers and NVIDIA driver on the 5920G's Tiger volume (from tiger-1's volume.py, 30 Dec 2026). Python 2.6, 2.7 and 3.
# Two parts: "system" (kernel, drivers, start-up file) and "nvidia" (graphics driver, stands on "system").
#   need  <Tiger volume> [nv]      the parts it lacks, one per line, without those that were switched off by hand
#   state <Tiger volume> [nv]      "system<tab>nvidia", each: on (put in by us), off (lacking), own (Apple's is there already), na (another graphics card)
#   get   <part> <dir>             Apple's Software Update file on standard input -> only the files needed, in <dir>; fails unless the whole file is Apple's (SHA-256)
#   put   <Tiger volume> <dir>     what <dir> holds onto the volume      out <Tiger volume> <part>   that part back as it was ("system" takes "nvidia" along)
# Whatever is replaced or set aside is moved to "Tiger-1 backup/<part>" on that volume. The list there is written before each step.
from __future__ import print_function
import filecmp, hashlib, os, re, shutil, struct, subprocess, sys, tarfile, zlib
E = 'System/Library/Extensions'; CS = 'System/Library/CoreServices'; KEEP = 'Tiger-1 backup'; OFF = 'Tiger-1 undone.txt'; PARTS = ['system', 'nvidia']
SHA = {'system': '288141410fa9f0a6854766b867c87480dd541742361dd467607b8db0764a897b', 'nvidia': 'f6713b3de8c4e680c25a057ba78b4036c70dc31ae79b3fcfc3d1d4ae87798892'}
CORE = ['System', 'AppleACPIPlatform', 'AppleSMBIOS', 'AppleEFIRuntime', 'AppleRTC', 'AppleHPET', 'AppleAPIC', 'AppleSMC', 'AppleLPC', 'IOSMBusFamily',
        'IOPCIFamily', 'IOPlatformPluginFamily', 'IOAHCIFamily', 'AppleAHCIPort', 'IOATAFamily', 'IOStorageFamily', 'IOUSBFamily', 'IOHIDFamily', 'IOGraphicsFamily', 'IONDRVSupport',
        'IOAudioFamily', 'IONetworkingFamily', 'IO80211Family', 'AppleIntelCPUPowerManagement', 'Dont Steal Mac OS X']
CORE = [E + '/' + k + '.kext' for k in CORE]
STAYOUT = E + '/AppleIntelCPUPowerManagement.kext'      # when it is gone it stays gone: Tiger's is from before this processor, and it isn't needed to start
NV = [E + '/' + k for k in ('GeForce.kext', 'GeForce8xxxGLDriver.bundle', 'GeForceGA.plugin', 'GeForceVADriver.bundle', 'NVDANV50Hal.kext', 'NVDAResman.kext')] + [
      'System/Library/Frameworks/OpenGL.framework', 'usr/libexec/oah/translate', 'usr/libexec/oah/Shims/GLEngine.bundle']      # all of the MacBook Pro Software Update 1.2
WANT = {'system': ['mach_kernel', CS + '/boot.efi', 'usr/standalone/i386/boot.efi'] + CORE, 'nvidia': NV}
# set aside: a second dsmos, sound and graphics injectors (they fight OpenCore's properties). Apple's own PS/2 and HDA drivers stay: OpenCore blocks them on 10.4
OURS = re.compile(r'^(VoodooHDA|VoodooPS2.*|FakeSMC|fakesmc|dsmos|.*ALC888.*|ALCinject|HDAEnabler.*|NVinject.*|Natit)\.kext$')
CLOCK = '''b9980100000f3289d0c1e80883e01f8945c0c745c4000000008b45c08b55c4a340e34300891544e3430089442408
           8954240ca168e343008b156ce3430089042489542404'''      # tiger_penryn.py's 10.4.11 _tsc_init patch looks for this; the build compares the two
def say(s): print(s); sys.stdout.flush()
def data(p):
    with open(p, 'rb') as f: return f.read()
def md5(p): return hashlib.md5(data(p)).hexdigest()
def fits(p):                            # Apple's own 10.4.11 kernel by its name, and the T9300's clock patch finds its place in it
    b = data(p) if os.path.isfile(p) else b''
    return bool(re.search(b'Darwin Kernel Version 8\\.11\\.1:[ -~]*root:xnu-792\\.25\\.20', b)) and b.count(bytes(bytearray.fromhex(u''.join(CLOCK.split())))) == 1
def short(k):
    p = os.path.join(k, 'Contents/version.plist'); m = re.search(b'<key>CFBundleShortVersionString</key>\\s*<string>([0-9.]+)', data(p)) if os.path.isfile(p) else None
    return [int(x) for x in m.group(1).decode('ascii').split('.') if x] if m else [0]
def x64(p):                             # a start-up file with 64-bit code: this OpenCore can start no other
    b = data(p) if os.path.isfile(p) else b''; at = 0
    if b[:4] == b'\xb9\xfa\xf1\x0e':
        for i in range(min(struct.unpack('<I', b[4:8])[0], 8)):
            cpu, _, at, size = struct.unpack('<4I', b[8 + 20 * i:24 + 20 * i])
            if cpu == 0x1000007 and at + size <= len(b): break
        else: return False
    o = at + struct.unpack('<I', b[at + 60:at + 64])[0] if b[at:at + 2] == b'MZ' and len(b) >= at + 64 else 0
    return bool(o) and b[o:o + 6] == b'PE\0\0\x64\x86'
def lacks(vol, part):
    ext = os.path.join(vol, E)
    if part == 'nvidia': return short(os.path.join(ext, 'GeForce.kext')) < [1, 5, 8] or not os.path.isdir(os.path.join(ext, 'NVDANV50Hal.kext'))
    return not fits(os.path.join(vol, 'mach_kernel')) or not x64(os.path.join(vol, CS, 'boot.efi')) or bool([k for k in os.listdir(ext) if OURS.match(k)] or
                [k for k in CORE if k != STAYOUT and not os.path.isdir(os.path.join(vol, k))])
def byhand(vol, part=None, off=None):   # the parts somebody switched off: the installer leaves them alone
    p = os.path.join(vol, OFF); l = [x for x in PARTS if os.path.isfile(p) and x in data(p).decode('utf-8', 'replace').split('\n')]
    if part and (part in l) != off:
        l = [x for x in PARTS if (off if x == part else x in l)]
        if l:
            with open(p, 'w') as f: f.write('Switched off by hand, so the installer leaves these alone. Switch them on again in the preference pane, or delete this file.\n' + '\n'.join(l) + '\n')
        else: os.remove(p)
    return l
def need(vol, nv=''):
    for part in [] if 'system' in byhand(vol) else PARTS[:2 if nv else 1]:
        if part not in byhand(vol) and lacks(vol, part): print(part)
    return 0
def state(vol, nv=''):
    print('\t'.join(['off' if lacks(vol, part) else 'on' if Log(vol, part).read() else 'own' for part in PARTS[:2 if nv else 1]] + ([] if nv else ['na']))); return 0
class Hashed(object):                   # standard input, counted into the checksum as it goes by
    def __init__(self, f): self.f = f; self.h = hashlib.sha256()
    def read(self, n): b = self.f.read(n); self.h.update(b); return b
class Unzipped(object):
    def __init__(self, f): self.f = f; self.z = zlib.decompressobj(31); self.b = b''
    def read(self, n):
        got = [self.b]; k = len(self.b)
        while k < n:
            c = self.f.read(1 << 18)
            if not c: break
            c = self.z.decompress(c); got.append(c); k += len(c)
        a = b''.join(got); self.b = a[n:]; return a[:n]
def unpack(f, out, want):               # the archive inside: old-style cpio, one 76-character header per file
    n = 0
    while True:
        h = f.read(76)
        if len(h) < 76 or h[:6] != b'070707': raise IOError('Apple\'s archive ends too early')
        mode, size = int(h[18:24], 8), int(h[65:76], 8); name = f.read(int(h[59:65], 8))[:-1].decode('utf-8', 'replace'); b = f.read(size)
        if name == 'TRAILER!!!': return n
        name = re.sub(r'^\./', '', name); p = os.path.join(out, name)
        if '..' in name.split('/') or not [w for w in want if name == w or name.startswith(w + '/')]: continue
        d = p if mode & 0o170000 == 0o040000 else os.path.dirname(p)
        if not os.path.isdir(d): os.makedirs(d)
        if mode & 0o170000 == 0o120000: os.symlink(b.decode('utf-8'), p)
        elif mode & 0o170000 == 0o100000:
            with open(p, 'wb') as o: o.write(b)
            os.chmod(p, mode & 0o755); n += 1
def get(kind, out):
    src = Hashed(getattr(sys.stdin, 'buffer', sys.stdin)); n = 0
    try:
        outer = tarfile.open(fileobj=src, mode='r|')
        for m in outer:
            if not (m.isfile() and m.name.endswith('.pkg.tar')): continue
            inner = tarfile.open(fileobj=outer.extractfile(m), mode='r|')
            for p in inner:
                if p.isfile() and re.match(r'^(\./)?[^/]+\.pkg/Contents/Archive\.pax\.gz$', p.name): n = unpack(Unzipped(inner.extractfile(p)), out, WANT[kind]); break
            break
        while src.read(1 << 20): pass
    except (tarfile.TarError, zlib.error, ValueError, IOError): pass                    # the checksum below says it
    if src.h.hexdigest() != SHA[kind] or not n: say('  What came is not Apple\'s file, or not all of it.'); return 1
    return 0
def tree(p):
    out = {}
    for d, ds, fs in os.walk(p):
        for x in fs + [y for y in ds if os.path.islink(os.path.join(d, y))]: out[os.path.relpath(os.path.join(d, x), p)] = os.path.join(d, x)
    return out
def alike(a, b):
    if os.path.islink(a) or os.path.islink(b): return os.path.islink(a) and os.path.islink(b) and os.readlink(a) == os.readlink(b)
    if os.path.isdir(a): t = tree(b); return os.path.isdir(b) and not [r for r, p in tree(a).items() if r not in t or not alike(p, t[r])]      # b may hold more
    return os.path.isfile(a) and os.path.isfile(b) and filecmp.cmp(a, b, False)
class Log(object):                      # one line per step, written before the step is made
    def __init__(self, vol, part): self.dir = os.path.join(vol, KEEP, part); self.path = os.path.join(self.dir, 'steps.txt'); self.vol = vol
    def read(self): return [l.split('\t') for l in data(self.path).decode('utf-8').split('\n') if l] if os.path.isfile(self.path) else []
    def add(self, *a):
        if not os.path.isdir(self.dir): os.makedirs(self.dir)
        with open(self.path, 'ab') as f: f.write((u'\t'.join(a) + u'\n').encode('utf-8')); f.flush(); os.fsync(f.fileno())
    def cut(self, n):
        l = self.read()[:n]
        with open(self.path + '.new', 'wb') as f: f.write((u''.join(u'\t'.join(x) + u'\n' for x in l)).encode('utf-8')); f.flush(); os.fsync(f.fileno())
        os.rename(self.path + '.new', self.path)
    def gone(self):
        shutil.rmtree(self.dir, True)
        try: os.rmdir(os.path.dirname(self.dir))        # only when the other part has nothing in it
        except OSError: pass
def root(p):                            # as Apple's are: root and wheel, nobody else may write
    if os.environ.get('TIGER_TEST'): return
    subprocess.check_call(['/usr/bin/chflags', '-R', 'nouchg', p])
    subprocess.check_call(['/usr/sbin/chown', '-R', '0:0', p]); subprocess.check_call(['/bin/chmod', '-R', 'go-w', p])
def copy(a, b): subprocess.check_call(['/bin/cp', '-Rp', a, b])
def swapin(vol, log, rel, ready):       # rel's old one to the backup, the new one (none: just set aside) in its place
    old = os.path.join(vol, rel); keep = os.path.join(log.dir, 'was', rel); had = os.path.lexists(old)
    if had and os.path.lexists(keep): raise IOError('there is a backup of %s already' % rel)
    for d in ([os.path.dirname(keep)] if had else []) + [os.path.dirname(old)]:
        if not os.path.isdir(d): os.makedirs(d)
    log.add(('swap' if had else 'new') if ready else 'aside', rel, md5(ready) if ready and os.path.isfile(ready) else '')
    if had:
        if os.path.isfile(old) and not os.environ.get('TIGER_TEST'): subprocess.call(['/usr/bin/chflags', 'nouchg', old])
        os.rename(old, keep)
    if ready: os.rename(ready, old)
def put(vol, new):
    part = 'system' if os.path.isfile(os.path.join(new, 'mach_kernel')) else 'nvidia'; log = Log(vol, part); start = len(log.read()); stage = os.path.join(log.dir, 'ready'); shutil.rmtree(stage, True); os.makedirs(stage)
    try: n = steps(vol, new, log, stage)
    except (IOError, OSError, subprocess.CalledProcessError) as e:
        say('  Stopped (%s): putting back what was changed.' % e)
        if not undo(vol, log, start) and not start: log.gone()
        shutil.rmtree(stage, True); return 1
    shutil.rmtree(stage, True)
    if not n and not start: log.gone()
    byhand(vol, part, False); return 0
def steps(vol, new, log, stage):
    n = 0; k = os.path.join(vol, 'mach_kernel'); system = os.path.isfile(os.path.join(new, 'mach_kernel'))
    def ready(src, base=None):          # a copy on that volume, over a copy of what is there, so parts Apple's file doesn't bring stay
        s = os.path.join(stage, os.path.basename(src)); copy(base or src, s)
        for r, p in tree(src).items() if base else ():
            t = os.path.join(s, r)
            if not os.path.isdir(os.path.dirname(t)): os.makedirs(os.path.dirname(t))
            if os.path.lexists(t): os.remove(t)
            copy(p, t)
        root(s)
        if not alike(src, s): raise IOError(os.path.basename(src) + ' did not copy right')
        return s
    if system:
        if not fits(os.path.join(new, 'mach_kernel')): raise IOError('the kernel in Apple\'s file is not the expected one')
        if not fits(k): swapin(vol, log, 'mach_kernel', ready(os.path.join(new, 'mach_kernel'))); say('  Kernel: now Apple\'s own'); n += 1
        b = CS + '/boot.efi'; own = [f for f in (os.path.join(vol, 'usr/standalone/i386/boot.efi'), os.path.join(new, 'usr/standalone/i386/boot.efi')) if x64(f)]
        if not x64(os.path.join(vol, b)):
            if not own: raise IOError('no start-up file with 64-bit code')
            swapin(vol, log, b, ready(own[0])); say('  Start-up file: Apple\'s own for 10.4.11 is in place'); n += 1
    rec = os.path.join(vol, 'Library/Receipts'); later = system and os.path.isdir(rec) and [x for x in os.listdir(rec) if re.match(r'SecUpd200[89]', x)]    # their drivers are newer
    for rel in (CORE if system else NV):
        src, old = os.path.join(new, rel), os.path.join(vol, rel)
        if not os.path.lexists(src) or alike(src, old) or (os.path.lexists(old) and later) or (rel == STAYOUT and not os.path.lexists(old)): continue
        if system and not os.path.isfile(os.path.join(src, 'Contents/Info.plist')) and not os.path.isdir(old): continue      # the updater brings only a part of it
        had = os.path.lexists(old); swapin(vol, log, rel, ready(src, old if os.path.isdir(old) and not os.path.islink(old) else None)); n += 1
        say('  %s: %s' % (os.path.basename(rel), 'Apple\'s again' if had and system else 'was gone, Apple\'s is back' if system else 'from Apple\'s MacBook Pro update'))
    for x in sorted(os.listdir(os.path.join(vol, E))) if system else ():
        if OURS.match(x): swapin(vol, log, E + '/' + x, None); say('  %s: set aside, it clashes with what OpenCore brings' % x); n += 1
    if n:
        for c in (E + '.mkext', 'System/Library/Caches/com.apple.kernelcaches'):        # old driver caches. Tiger makes new ones
            if os.path.lexists(os.path.join(vol, c)):
                if os.path.lexists(os.path.join(log.dir, 'was', c)):
                    p = os.path.join(vol, c); shutil.rmtree(p) if os.path.isdir(p) and not os.path.islink(p) else os.remove(p)
                else: swapin(vol, log, c, None)
        os.utime(os.path.join(vol, E), None)
    return n
def undo(vol, log, down=0):
    bad = 0; l = log.read()
    while len(l) > down:
        kind, rel, m = (l.pop() + ['', ''])[:3]; cur = os.path.join(vol, rel); keep = os.path.join(log.dir, 'was', rel); there = os.path.lexists(cur); cache = rel.endswith('.mkext') or 'kernelcaches' in rel
        if m and os.path.isfile(cur) and md5(cur) != m and (kind == 'new' or os.path.lexists(keep)): say('  %s was changed since, so it was left.' % rel); bad = 1
        elif kind == 'aside' and there and os.path.lexists(keep) and not cache: say('  %s is there again already, so both were left.' % rel); bad = 1
        elif kind == 'new' or os.path.lexists(keep):
            if there: shutil.rmtree(cur) if os.path.isdir(cur) and not os.path.islink(cur) else os.remove(cur)
            if kind != 'new': os.rename(keep, cur)
        log.cut(len(l))
    os.utime(os.path.join(vol, E), None); return bad
def out(vol, part):
    bad = 0
    for x in ['nvidia', 'system'] if part == 'system' else [part]:                      # last in, first out: the graphics driver stands on the others
        log = Log(vol, x)
        if not log.read(): continue
        b = undo(vol, log); bad |= b; byhand(vol, x, True)
        if not b: log.gone()
    say('  Tiger\'s own files are back%s.' % (', except for the above; the older parts stay in "%s"' % KEEP if bad else '')); return bad
if __name__ == '__main__':
    os.umask(0o022)
    try: sys.exit({'need': need, 'state': state, 'get': get, 'put': put, 'out': out}[sys.argv[1]](*sys.argv[2:]))
    except (IOError, OSError, subprocess.CalledProcessError) as e: say('  Stopped: %s' % e); sys.exit(4)
