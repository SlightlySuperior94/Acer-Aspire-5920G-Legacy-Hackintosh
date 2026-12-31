#!/bin/bash
# share-bluetooth-pairing.command - AspireSMC 3.4 (the pane's AirPods tab: Share Pairing...)
#
# AirPods (and any Bluetooth headphones, mice or keyboards) keep ONE pairing per laptop: its Bluetooth radio has one
# address, so the link key of the last OS X that paired them is the only one they still accept. Every other OS X on
# this laptop then holds a stale key and the AirPods are refused there until they are paired again - which in turn
# breaks the first system. This copies the pairing that works into the other systems, so pairing once is enough.
#
# What it touches, per system (only after you say yes, each file backed up first as <file>.aspire-<date>):
#   - the link key: private/var/root/Library/Preferences/com.apple.bluetoothd.plist (10.12 and later),
#     .../blued.plist (10.4 - 10.11; 3.6: Tiger 10.4.11's blued keeps them there too and looks in
#     Library/Preferences/com.apple.Bluetooth.plist only when blued.plist has no LinkKeys entry, so 10.4 is written like 10.5)
#   - the device's entry in Library/Preferences/com.apple.Bluetooth.plist (name, class; its PairedDevices list)
# The keys themselves are never printed: a fingerprint (the first two bytes) shows which systems hold the same one.
#   --report   only list what each system holds (Collect Logs uses this); changes nothing
# Works on 10.4 - 10.15 (the systems' own /usr/bin/python 2.3 - 2.7 and plutil).
# 3.3: device names with non-ASCII letters (the curly apostrophe in "Your Name's AirPods") no longer stop it on 10.6
# (an ASCII Terminal under sudo); every run is kept in ~/Library/Logs/5920G-share-pairing.log for Collect Logs.
# 3.4: a 10.5 - 10.11 system that never paired anything has no blued.plist: it is created (empty, root:wheel 0600,
# only where its folder exists, never over a file) instead of skipping that system. The end of a run lists each system
# as COPIED / SAME / FAILED from what is really in its file afterwards (read back), and the exit status is 1 when any
# system did not get the pairing.
# 3.5 (7d): a window mode for the pane's Share Pairing sheet. With EFI5920G_GUI=1 it never asks anything and prints only
# lines for the pane (UTF-8, fields after the tag separated by tabs); Terminal and --report are unchanged without it:
#   EFI5920G_SHARE_ACTION=list     @@SYSTEM <n> <root> <version> <name>   one per system ("/" = the running one; <name>
#                                    as the window shows it, "OS X 10.9.5 (Mavericks)")
#                                  @@DEVICE <address> <name>              one per paired device (aa-bb-cc-dd-ee-ff)
#                                  @@KEY <address> <n> <fingerprint>      system n holds a key for it (2 bytes in hex)
#                                  @@LACKS <address> <n,n,...>            the systems with no key for it
#                                  then "@@DONE list", or "@@FAIL <reason>"
#   EFI5920G_SHARE_ACTION=copy     EFI5920G_SHARE_DEVICE=<address>, EFI5920G_SHARE_FROM=<root>, EFI5920G_SHARE_TO=<root>
#                                  or "all" (every other system); each strictly checked (hex pairs; "/" or a mounted
#                                  /Volumes/<name> that this run lists as a system), never passed to a shell. Prints
#                                  "@@STEP <k>/<n> <words>", "@@RESULT <copied|same|failed> <root> <name> <sentence>" per
#                                  system, "@@RESTART" when the running system changed, then "@@DONE <log file>" or
#                                  "@@FAIL <reason>"
#   EFI5920G_SHARE_ACTION=session  one password for the whole run: list, then wait (at most 30 minutes, no polling) for
#                                  the answer on the FIFO EFI5920G_SHARE_ANSWER: the lines "copy", <address>, <from>, <to>
#                                  (anything else: nothing is changed, "@@DONE cancelled"), then copy as above
# Run as root (the pane runs it through "do shell script ... with administrator privileges"); the keys are root's.
cd "$(dirname "$0")" 2>/dev/null
REPORT=0
[ "$1" = "--report" ] && REPORT=1
T=$(mktemp -d /tmp/aspire-bt.XXXXXX) || exit 1
trap 'rm -rf "$T"' EXIT
cat > "$T/share.py" <<'PY'
# Python 2.3 - 2.7 (Tiger's 2.3: no "with", no "x if c else y", no subprocess)
import os, sys, time, plistlib

REPORT = len(sys.argv) > 2 and sys.argv[2] == '1'
TMP = sys.argv[1]
GUI = ''               # 3.5: 'gui-list' / 'gui-copy' (the pane's window), with the test folder and the log file
if len(sys.argv) > 2 and sys.argv[2] in ('gui-list', 'gui-copy'):
    GUI = sys.argv[2]
BASE = ''              # a folder standing in for / (only the tests, never as root: the shell part sees to that)
if GUI and len(sys.argv) > 3:
    BASE = sys.argv[3]
LOGFILE = ''
if GUI and len(sys.argv) > 4:
    LOGFILE = sys.argv[4]
CODE = ['']            # why shareTo failed, for the window's plain sentence
KEYFILES = ['private/var/root/Library/Preferences/com.apple.bluetoothd.plist',
            'private/var/root/Library/Preferences/blued.plist',
            'Library/Preferences/com.apple.Bluetooth.plist']
BTPREF = 'Library/Preferences/com.apple.Bluetooth.plist'
n_tmp = [0]
LOG = []

def u8(x):
    """text as UTF-8 bytes: plistlib hands back unicode for any name that is not plain ASCII"""
    if isinstance(x, unicode):
        return x.encode('utf-8', 'replace')
    return x

def cut(n, w):
    """a name cut and padded to w letters (not bytes, so a UTF-8 letter is never split)"""
    try:
        t = u8(n).decode('utf-8')
    except Exception:
        return (str(n) + ' ' * w)[:w]
    return (t[:w] + u' ' * w)[:w].encode('utf-8')

def say(s):
    s = u8(s)
    LOG.append(s)
    if GUI:            # the window mode: the log only; its output is the @@ lines
        return
    try:
        sys.stdout.write(s + '\n')
        sys.stdout.flush()
    except Exception:
        pass

def ask(prompt):
    a = raw_input(prompt)
    LOG.append(prompt + a)
    return a

def saveLog():
    try:
        f = open(os.path.join(TMP, 'run.log'), 'w')
        f.write('\n'.join(LOG) + '\n')
        f.close()
    except Exception:
        pass

def sq(x):
    """x in single quotes for /bin/sh (os.system): nothing in it is expanded"""
    return "'" + str(x).replace("'", "'\\''") + "'"

def readPlist(path):
    """a plist as a dict (binary ones through plutil); None when it cannot be read"""
    n_tmp[0] = n_tmp[0] + 1
    t = os.path.join(TMP, 'p%d.plist' % n_tmp[0])
    if os.system('/bin/cp %s %s 2>/dev/null' % (sq(path), sq(t))) != 0:
        return None
    f = open(t, 'rb')
    head = f.read(8)
    f.close()
    if head[:6] == 'bplist' and os.system('/usr/bin/plutil -convert xml1 %s >/dev/null 2>&1' % sq(t)) != 0:
        return None
    try:
        return plistlib.readPlist(t)
    except Exception:
        return None

def isBinary(path):
    try:
        f = open(path, 'rb')
        h = f.read(6)
        f.close()
        return h == 'bplist'
    except Exception:
        return 0

def writePlist(d, path, binary):
    st = os.stat(path)
    t = path + '.aspire-new'
    plistlib.writePlist(d, t)
    if binary:
        os.system('/usr/bin/plutil -convert binary1 %s >/dev/null 2>&1' % sq(t))
    os.chown(t, st.st_uid, st.st_gid)
    os.chmod(t, st.st_mode & int('7777', 8))
    os.rename(t, path)

def keyBytes(v):
    if hasattr(v, 'data'):
        return v.data
    return str(v)

def norm(a):
    """a Bluetooth address in one spelling: 00-1f-3a-ab-cd-ef"""
    h = ''
    for c in str(a).lower():
        if c in '0123456789abcdef':
            h = h + c
    if len(h) != 12:
        return str(a).lower()
    return '-'.join([h[i:i + 2] for i in range(0, 12, 2)])

def fp(b):
    s = ''
    for c in b[:2]:
        s = s + '%02x' % ord(c)
    return s

def version(root):
    d = readPlist(os.path.join(root, 'System/Library/CoreServices/SystemVersion.plist'))
    if not d:
        return None
    return d.get('ProductVersion', '?')

def systems(base=''):
    out = []
    seen = []
    vols = os.listdir(base + '/Volumes')
    vols.sort()
    for root in [base + '/'] + [os.path.join(base + '/Volumes', n) for n in vols]:
        if GUI and root != base + '/' and os.path.islink(root):
            continue       # 3.5, the window: a link in /Volumes is not a volume (and must not hide the one it points to)
        try:
            st = os.stat(root)
        except Exception:
            continue
        ident = (st.st_dev, st.st_ino)
        if ident in seen:
            continue
        v = version(root)
        if not v:
            continue
        seen.append(ident)
        out.append((root, v))
    return out

class System:
    pass

def load(root, v):
    s = System()
    s.root, s.version = root, v
    s.keys = {}            # device address (normalised) -> (controller key, device key spelling, key bytes, file)
    s.files = {}           # file -> its dict
    s.names = {}
    for kf in KEYFILES:
        p = os.path.join(root, kf)
        if not os.path.exists(p):
            continue
        d = readPlist(p)
        if d is None:
            continue
        s.files[p] = d
        lk = d.get('LinkKeys')
        if not lk:
            continue
        for ctl in lk.keys():
            devs = lk[ctl]
            for dev in devs.keys():
                a = norm(dev)
                if not s.keys.has_key(a):
                    s.keys[a] = (ctl, dev, keyBytes(devs[dev]), p)
    bp = os.path.join(root, BTPREF)
    d = s.files.get(bp)
    if d is None and os.path.exists(bp):
        d = readPlist(bp)
        if d is not None:
            s.files[bp] = d
    if d is not None:
        dc = d.get('DeviceCache') or {}
        for dev in dc.keys():
            e = dc[dev]
            nm = e.get('displayName') or e.get('Name') or ''
            s.names[norm(dev)] = u8(nm)
    return s

def label(s):
    if s.root == '/':
        return 'OS X %s (this system)' % s.version
    return 'OS X %s (%s)' % (s.version, s.root)

# 3 Dec 1529w (patterns 10): 10.7.5's blued crashed at boot (heap corruption in +[NSString stringWithUTF8String:] from an
# HCI name event) after a pairing from a newer system was shared to it. A 10.4 - 10.7 target gets only the classic
# device-cache keys, and the name in plain ASCII (the curly apostrophe of "AirPods" names becomes ').
OLDKEYS = ('Name', 'ClassOfDevice', 'LastNameUpdate', 'LastInquiryUpdate', 'PageScanMode', 'PageScanPeriod',
           'PageScanRepetitionMode', 'ClockOffset', 'Manufacturer', 'LMPVersion', 'LMPSubversion', 'VendorID',
           'ProductID', 'Services', 'BatteryPercent')
def slimEntry(s, e):
    parts = (s.version + '.0.0').split('.')
    try:
        old = int(parts[0]) == 10 and int(parts[1]) <= 7
    except Exception:
        old = 0
    if not old or not hasattr(e, 'keys'):
        return e
    n = {}
    for k in OLDKEYS:
        if e.has_key(k):
            n[k] = e[k]
    nm = e.get('Name') or e.get('displayName')
    if nm:
        if not isinstance(nm, unicode):
            nm = str(nm).decode('utf-8', 'replace')
        nm = nm.replace(u'\u2019', u"'").replace(u'\u2018', u"'")
        n['Name'] = nm.encode('ascii', 'ignore')
    return n

def keyFileFor(s):
    """where this system keeps link keys: the file that has them, else by version"""
    for kf in KEYFILES[:2]:
        p = os.path.join(s.root, kf)
        d = s.files.get(p)
        if d is not None and d.get('LinkKeys'):
            return p
    parts = (s.version + '.0.0').split('.')
    try:
        minor = int(parts[1])
    except Exception:
        minor = 6
    if minor >= 12:
        return os.path.join(s.root, KEYFILES[0])
    if minor >= 4:
        return os.path.join(s.root, KEYFILES[1])
    return os.path.join(s.root, KEYFILES[2])

def main():
    sl = []
    for root, v in systems():
        sl.append(load(root, v))
    if not sl:
        say('No Mac OS X system was found, so there is nothing to share. Mount the other systems in Disk Utility and use Share Pairing again.')
        return 1
    devs = []
    for s in sl:
        for a in s.keys.keys():
            if a not in devs:
                devs.append(a)
    devs.sort()
    names = {}
    for s in sl:
        for a in s.names.keys():
            if s.names[a] and not names.has_key(a):
                names[a] = s.names[a]
    say('')
    say('Bluetooth pairings on this laptop (key fingerprints: the same 4 letters = the same pairing)')
    say('')
    for i in range(len(sl)):
        s = sl[i]
        say('  %d. %s' % (i + 1, label(s)))
        if not s.keys:
            kp = keyFileFor(s)
            if not os.path.exists(kp) and isBlued(s) and os.path.isdir(os.path.dirname(kp)):
                say('       no pairings (no %s yet: Share Pairing creates it)' % os.path.basename(kp))
            else:
                say('       no pairings')
        for a in devs:
            if s.keys.has_key(a):
                say('       %s %s  key %s' % (cut(names.get(a) or '(no name)', 32), a, fp(s.keys[a][2])))
    say('')
    say('Systems on volumes that are not mounted are not listed: mount them in Disk Utility first.')
    if REPORT:
        return 0
    if len(sl) < 2 or not devs:
        say('There is nothing to share: it takes at least two systems and one pairing. Nothing was changed.')
        return 0
    pods = []
    for a in devs:
        n = (names.get(a) or '').lower()
        if n.find('airpods') >= 0 or n.find('beats') >= 0:
            pods.append(a)
    say('Which device? Type its number, or press Return for %s.' % (pods and 'the AirPods' or 'all of them'))
    for i in range(len(devs)):
        say('  %d. %s %s' % (i + 1, names.get(devs[i]) or '(no name)', devs[i]))
    ans = ask('> ').strip()
    if ans:
        try:
            pick = [devs[int(ans) - 1]]
        except Exception:
            say('Stopped. Nothing was changed: that is not a number on the list.')
            return 1
    elif pods:
        pick = pods
    else:
        pick = devs
    say('')
    say('Where do they work now (the system you paired them in last)? Type its number.')
    have = []
    for i in range(len(sl)):
        if sl[i].keys.has_key(pick[0]):
            have.append(i)
            say('  %d. %s' % (i + 1, label(sl[i])))
    if not have:
        say('No system has that pairing. Nothing was changed.')
        return 1
    ans = ask('> ').strip()
    try:
        k = int(ans) - 1
    except Exception:
        k = -1
    if k not in have:
        say('Stopped. Nothing was changed: that is not a number on the list.')
        return 1
    src = sl[k]
    targets = []
    for s in sl:
        if s is not src:
            targets.append(s)
    say('')
    for s in targets:
        say('  Copy to %s' % label(s))
    if ask('Type COPY to copy the pairing to these systems (each file is backed up first), or press Return to cancel: ').strip().lower() != 'copy':
        say('Stopped. Nothing was changed.')
        return 0
    stamp = time.strftime('%Y%m%d-%H%M%S')
    srcbt = src.files.get(os.path.join(src.root, BTPREF)) or {}
    srccache = srcbt.get('DeviceCache') or {}
    restart = 0
    results = []           # (label, 'copied' / 'same' / 'failed', what happened)
    for s in targets:
        say('')
        say(label(s) + ':')
        try:
            st, why, rs = shareTo(s, src, pick, names, srccache, stamp)
        except KeyboardInterrupt:          # Tiger's 2.3 / 2.4: KeyboardInterrupt is an Exception, so stop here too
            raise
        except Exception:
            t, v, tb = sys.exc_info()
            st, why, rs = 'failed', 'stopped on an error (%s: %s); its files are as they were or as backed up' % (t.__name__, v), 0
            say('  ' + why)
        if rs and s.root == '/':
            restart = 1
        results.append((label(s), st, why))
    say('')
    say('Result per system:')
    nfail = 0
    for lb, st, why in results:
        if st == 'failed':
            nfail = nfail + 1
        say('  %-8s %s: %s' % (st.capitalize(), lb, why))
    say('')
    if restart:
        say('Restart this system for its Bluetooth to read the new pairing.')
    if nfail:
        say('%d of %d systems did not get the pairing (the lines above say why); the others did.' % (nfail, len(results)))
    else:
        say('The pairing is shared. Start the other systems as usual: the AirPods connect there without pairing again.')
    say('To undo, put back the .aspire-%s files.' % stamp)
    if nfail:
        return 1
    return 0

def isBlued(s):
    """10.5 - 10.11 keep the link keys in blued.plist"""
    parts = (s.version + '.0.0').split('.')
    try:
        return int(parts[0]) == 10 and 4 <= int(parts[1]) <= 11
    except Exception:
        return 0

def newBlued(kp):
    """3.4: blued.plist is only written once something is paired, so a 10.5 - 10.11 system that never paired anything
    has none. Create it empty (root:wheel 0600, like blued's own) only where its folder is there; never over a file."""
    if not os.path.isdir(os.path.dirname(kp)):
        return 'its folder %s is missing' % os.path.dirname(kp)
    t = kp + '.aspire-new'
    try:
        os.unlink(t)
    except Exception:
        pass
    plistlib.writePlist({'LinkKeys': {}}, t)
    os.chown(t, 0, 0)
    os.chmod(t, int('600', 8))
    try:
        os.link(t, kp)     # fails if the file appeared meanwhile: then it is left alone
    except Exception:
        os.unlink(t)
        if os.path.exists(kp):
            return ''
        return 'it could not be created'
    os.unlink(t)
    return ''

def shareTo(s, src, pick, names, srccache, stamp):
    """one target system: returns (status, what happened, restart needed)"""
    kp = keyFileFor(s)
    created = 0
    if not os.path.exists(kp):
        if not isBlued(s):
            why = '%s is missing: turn Bluetooth on once in that system, then use Share Pairing again' % kp
            CODE[0] = 'nobt'
            say('  ' + why)
            return 'failed', why, 0
        err = newBlued(kp)
        if err:
            why = '%s is missing and %s: turn Bluetooth on once in that system, then use Share Pairing again' % (kp, err)
            CODE[0] = 'nobt'
            say('  ' + why)
            return 'failed', why, 0
        created = 1
        say('  Created %s (it was missing: nothing was paired there yet).' % kp)
    d = s.files.get(kp)
    if d is None or created:
        d = readPlist(kp)
    if d is None:
        why = 'could not read %s' % kp
        CODE[0] = 'unreadable'
        say('  ' + why)
        return 'failed', why, 0
    lk = d.get('LinkKeys')
    if lk is None:
        lk = {}
        d['LinkKeys'] = lk
    copied, same, absent = [], [], []
    for a in pick:
        nm = names.get(a) or a
        if not src.keys.has_key(a):
            absent.append(nm)
            say('  %s: skipped, it is not paired in the source system' % nm)
            continue
        sctl, sdev, kb, sfile = src.keys[a]
        ctl = sctl
        for c in lk.keys():                  # the controller spelled as this system spells it
            if norm(c) == norm(sctl):
                ctl = c
        if not lk.has_key(ctl):
            lk[ctl] = {}
        dev = sdev
        for x in lk[ctl].keys():
            if norm(x) == a:
                dev = x
        if lk[ctl].has_key(dev) and keyBytes(lk[ctl][dev]) == kb:
            same.append(nm)
            say('  %s: already the same pairing' % nm)
            continue
        lk[ctl][dev] = plistlib.Data(kb)
        copied.append((nm, a, ctl, dev, kb))
    rs = 0
    if copied:
        bak = kp + '.aspire-' + stamp
        if os.system('/bin/cp -p %s %s' % (sq(kp), sq(bak))) != 0:
            why = 'no backup of %s could be made, so it was not changed' % kp
            CODE[0] = 'nobackup'
            say('  ' + why)
            return 'failed', why, 0
        writePlist(d, kp, isBinary(kp))
        chk = readPlist(kp)                  # read it back: the report says only what is really in the file
        bad = []
        for nm, a, ctl, dev, kb in copied:
            ok = 0
            try:
                ok = keyBytes(chk['LinkKeys'][ctl][dev]) == kb
            except Exception:
                ok = 0
            if ok:
                say('  %s: key %s copied' % (nm, fp(kb)))
            else:
                bad.append(nm)
                say('  %s: the key is not in %s after writing it' % (nm, kp))
        say('  Wrote %s (backup %s).' % (kp, os.path.basename(bak)))
        rs = 1
        if bad:
            CODE[0] = 'verify'
            return 'failed', 'the key of %s is not in %s after writing it' % (', '.join(bad), kp), rs
    # the device's entry and the paired list (so Bluetooth preferences shows it)
    note = ''
    bp = os.path.join(s.root, BTPREF)
    if os.path.exists(bp):
        bd = s.files.get(bp)
        if bd is None or bp == kp:
            bd = readPlist(bp)
        if bd is None:
            note = '; could not read %s for the device entry' % BTPREF
        else:
            ch = 0
            dc = bd.get('DeviceCache')
            if dc is None:
                dc = {}
                bd['DeviceCache'] = dc
            pl = bd.get('PairedDevices')
            if pl is None:
                pl = []
                bd['PairedDevices'] = pl
            for a in pick:
                if not src.keys.has_key(a):
                    continue
                sk = None
                for x in srccache.keys():
                    if norm(x) == a:
                        sk = x
                there = 0
                for x in dc.keys():
                    if norm(x) == a:
                        there = 1
                if sk is not None and not there:
                    dc[sk] = slimEntry(s, srccache[sk])
                    ch = 1
                inl = 0
                for x in pl:
                    if norm(x) == a:
                        inl = 1
                if not inl:
                    pl.append(sk or a)
                    ch = 1
            if ch:
                bak = bp + '.aspire-' + stamp
                if (bp != kp or not copied) and os.system('/bin/cp -p %s %s' % (sq(bp), sq(bak))) != 0:   # 10.4: kp was backed up only if a key was written
                    note = '; no backup of %s could be made, so its device entry was not added' % BTPREF
                else:
                    writePlist(bd, bp, isBinary(bp))
                    say('  Device entry added to %s.' % BTPREF)
                    rs = 1
    else:
        note = '; %s is missing, so Bluetooth preferences there may not list the device' % BTPREF
    if note:
        say('  ' + note[2:])
    if not copied and not same:
        CODE[0] = 'absent'
        return 'failed', 'nothing to copy (%s not paired in the source system)' % ', '.join(absent) + note, rs
    parts = []
    if copied:
        parts.append('key copied for ' + ', '.join([c[0] for c in copied]))
    if same:
        parts.append('already the same for ' + ', '.join(same))
    if absent:
        parts.append('not in the source for ' + ', '.join(absent))
    if created:
        parts.append('blued.plist created')
    if copied:
        return 'copied', '; '.join(parts) + note, rs
    return 'same', '; '.join(parts) + note, rs

# ---- 3.5: the window mode (EFI5920G_GUI=1, the pane's Share Pairing sheet): no questions, @@ lines only
PLAIN = {'nobt': 'Turn Bluetooth on once in that system, then share again.',
         'unreadable': 'Its Bluetooth settings could not be read.',
         'nobackup': 'No backup of its Bluetooth settings could be made, so nothing was changed there.',
         'verify': 'The pairing was not there after it was written.',
         'absent': 'The device is not paired in the system it is copied from.',
         'link': 'Its Bluetooth settings are not where they should be, so nothing was changed there.',
         'error': 'Something went wrong there; the details are in the log.'}

def clean(x):
    """one field of an @@ line: UTF-8, no tabs or line breaks"""
    x = u8(x)
    if not isinstance(x, str):
        x = str(x)
    for c in '\t\r\n':
        x = x.replace(c, ' ')
    return x

def emit(tag, *fields):
    line = tag
    for f in fields:
        line = line + '\t' + clean(f)
    sys.stdout.write(line + '\n')
    sys.stdout.flush()

def emitWords(tag, words):
    """@@STEP / @@DONE / @@FAIL: the tag, a space, the words (Collect Logs' contract)"""
    sys.stdout.write(tag + ' ' + clean(words) + '\n')
    sys.stdout.flush()

def plainName(x):
    """no control characters: such a volume could not be named safely in the window or passed back"""
    for c in x:
        if ord(c) < 32 or ord(c) == 127:
            return 0
    return 1

def guiName(s):
    """"OS X 10.9.5 (Mavericks)", "macOS 10.14.6 (this system)": the window's name for a system"""
    v = clean(s.version)
    p = (v + '.0.0').split('.')
    try:
        ma = int(p[0])
        mi = int(p[1])
    except Exception:
        ma, mi = 10, 99
    if ma == 10 and mi <= 7:
        w = 'Mac OS X'
    elif ma == 10 and mi <= 11:
        w = 'OS X'
    else:
        w = 'macOS'
    if s.vroot == '/':
        return '%s %s (this system)' % (w, v)
    return '%s %s (%s)' % (w, v, clean(os.path.basename(s.vroot)))

def mountedRoot(root, vroot):
    if vroot == '/':
        return 1
    if os.path.islink(root):
        return 0
    if BASE:
        return os.path.isdir(root)
    return os.path.ismount(root)

def guiSystems():
    out = []
    for root, v in systems(BASE):
        vroot = root[len(BASE):]
        if vroot != '/' and vroot[:9] != '/Volumes/':
            continue
        if not plainName(vroot) or not mountedRoot(root, vroot):
            continue
        s = load(root, v)
        s.vroot = vroot
        out.append(s)
    return out

def guiDevices(sl):
    devs = []
    for s in sl:
        for a in s.keys.keys():
            if a not in devs:
                devs.append(a)
    devs.sort()
    names = {}
    for s in sl:
        for a in s.names.keys():
            if s.names[a] and a not in names:
                names[a] = s.names[a]
    return devs, names

def guiList():
    sl = guiSystems()
    if not sl:
        emitWords('@@FAIL', 'No system was found on this laptop.')
        return 1
    devs, names = guiDevices(sl)
    say('Share Pairing (window): the list')
    for i in range(len(sl)):
        s = sl[i]
        emit('@@SYSTEM', str(i + 1), s.vroot, s.version, guiName(s))
        say('  %d. %s' % (i + 1, label(s)))
        for a in devs:
            if a in s.keys:
                say('       %s %s  key %s' % (cut(names.get(a) or '(no name)', 32), a, fp(s.keys[a][2])))
    for a in devs:
        emit('@@DEVICE', a, names.get(a) or '')
    for a in devs:
        lacks = []
        for i in range(len(sl)):
            if a in sl[i].keys:
                emit('@@KEY', a, str(i + 1), fp(sl[i].keys[a][2]))
            else:
                lacks.append(str(i + 1))
        emit('@@LACKS', a, ','.join(lacks))
    emitWords('@@DONE', 'list')
    return 0

def guiAddr(a):
    """aa-bb-cc-dd-ee-ff or aa:bb:cc:dd:ee:ff (hex pairs, one kind of separator), else None"""
    if len(a) != 17:
        return None
    sep = a[2]
    if sep not in '-:':
        return None
    for i in range(17):
        c = a[i].lower()
        if i % 3 == 2:
            if c != sep:
                return None
        elif c not in '0123456789abcdef':
            return None
    return norm(a)

def guiRoot(r):
    """"/" or /Volumes/<one name>, else None (whether it is a mounted system is checked against the list)"""
    if r == '/':
        return r
    if r[:9] != '/Volumes/' or len(r) > 255:
        return None
    n = r[9:]
    if not n or n in ('.', '..') or n.find('/') >= 0 or not plainName(n):
        return None
    return r

def guiLinked(s):
    """1 when a folder or file that copying writes in this system is a link (review 7d-v): root would then write
    outside that system's own Bluetooth files, so it is left alone"""
    for rel in KEYFILES + [BTPREF]:
        p = s.root
        for c in rel.split('/'):
            p = os.path.join(p, c)
            if os.path.islink(p):
                return 1
    return 0

def guiFail(words):
    say('Share Pairing (window): ' + words)
    emitWords('@@FAIL', words)
    return 1

def guiCopy():
    env = os.environ
    a = guiAddr(env.get('EFI5920G_SHARE_DEVICE', ''))
    frm = guiRoot(env.get('EFI5920G_SHARE_FROM', ''))
    to = env.get('EFI5920G_SHARE_TO', '')
    if not a:
        return guiFail('The device was not given correctly; nothing was changed.')
    if not frm:
        return guiFail('The system to copy from was not given correctly; nothing was changed.')
    if to != 'all' and not guiRoot(to):
        return guiFail('The system to copy to was not given correctly; nothing was changed.')
    if to == frm:
        return guiFail('The systems to copy from and to are the same; nothing was changed.')
    sl = guiSystems()
    src = None
    for s in sl:
        if s.vroot == frm:
            src = s
    if src is None:
        return guiFail('The system to copy from is not there any more (is its disk still mounted?); nothing was changed.')
    if a not in src.keys:
        return guiFail('That device is not paired in %s; nothing was changed.' % guiName(src))
    targets = []
    for s in sl:
        if s is not src and (to == 'all' or s.vroot == to):
            targets.append(s)
    if not targets:
        if to == 'all':
            return guiFail('There is no other system on this laptop to copy to.')
        return guiFail('The system to copy to is not there any more (is its disk still mounted?); nothing was changed.')
    devs, names = guiDevices(sl)
    say('Share Pairing (window): copy %s (%s) from %s' % (names.get(a) or '(no name)', a, label(src)))
    stamp = time.strftime('%Y%m%d-%H%M%S')
    srcbt = src.files.get(os.path.join(src.root, BTPREF)) or {}
    srccache = srcbt.get('DeviceCache') or {}
    restart = 0
    nfail = 0
    for k in range(len(targets)):
        s = targets[k]
        emitWords('@@STEP', '%d/%d Copying to %s' % (k + 1, len(targets), guiName(s)))
        say('')
        say(label(s) + ':')
        CODE[0] = ''
        try:
            if guiLinked(s):
                CODE[0] = 'link'
                st, why, rs = 'failed', 'a folder or file of its Bluetooth settings is a link; nothing was changed there', 0
                say('  ' + why)
            else:
                st, why, rs = shareTo(s, src, [a], names, srccache, stamp)
        except KeyboardInterrupt:
            raise
        except Exception:
            t, v, tb = sys.exc_info()
            st, why, rs = 'failed', 'stopped on an error (%s: %s); its files are as they were or as backed up' % (t.__name__, v), 0
            CODE[0] = 'error'
            say('  ' + why)
        if rs and s.vroot == '/':
            restart = 1
        if st == 'failed':
            nfail = nfail + 1
            words = PLAIN.get(CODE[0]) or PLAIN['error']
        elif st == 'same':
            words = 'It already had the same pairing.'
        else:
            words = ''
        say('  %-8s %s' % (st.upper(), why))
        emit('@@RESULT', st, s.vroot, guiName(s), words)
    say('To undo, put back the .aspire-%s files.' % stamp)
    if restart:
        emit('@@RESTART')
    if nfail:
        return guiFail('%d of %d systems did not get the pairing.' % (nfail, len(targets)))
    emitWords('@@DONE', LOGFILE or 'copied')
    return 0

def run():
    try:
        if GUI == 'gui-list':
            r = guiList()
        elif GUI == 'gui-copy':
            r = guiCopy()
        else:
            r = main()
    except KeyboardInterrupt:
        say('')
        say('Stopped. Nothing after this point was changed.')
        r = 1
    except Exception:
        import traceback
        t, v, tb = sys.exc_info()
        say('')
        say('Share Pairing stopped on an error; nothing after this point was changed. The details, for the logs:')
        for l in ''.join(traceback.format_exception(t, v, tb)).split('\n'):
            if l.strip():
                say('  ' + l)
        if GUI:
            emitWords('@@FAIL', 'Share Pairing stopped on an error; the details are in the log.')
        r = 1
    saveLog()
    return r

sys.exit(run())
PY
if [ "${EFI5920G_GUI:-}" = 1 ]; then
	# 3.5: the window mode (contract above). POSIX sh (bash and dash), nothing read from the keyboard.
	B=
	PY=/usr/bin/python
	if [ "$(id -u)" != 0 ]; then
		# not root: only the tests, on stand-in folders (EFI5920G_SHARE_TESTROOT holds a Volumes folder)
		if [ -n "${EFI5920G_SHARE_TESTROOT:-}" ] && [ -d "$EFI5920G_SHARE_TESTROOT/Volumes" ]; then
			B=$EFI5920G_SHARE_TESTROOT
			PY=${EFI5920G_SHARE_TESTPY:-$PY}
		else
			echo "@@FAIL Share Pairing needs the administrator password."
			exit 1
		fi
	fi
	if [ ! -x "$PY" ]; then
		echo "@@FAIL This system has no Python 2 (Apple took it out in macOS 12.3). Share from an older system on this laptop."
		exit 1
	fi
	L="$HOME/Library/Logs/5920G-share-pairing.log"
	GU=
	if [ "$(id -u)" = 0 ]; then                      # the log is written as the owner of the home folder, never as root
		# (no such owner, or root's own home: no log, rather than root writing in a folder named by $HOME)
		GU=$(ls -ldn "$HOME" 2>/dev/null | awk '{print $3}')
		case $GU in ''|0|*[!0-9]*) GU= ;; esac
	fi
	glog() {
		[ -s "$T/run.log" ] && [ -d "$HOME/Library/Logs" ] || return 0
		{ echo "== $(date '+%Y-%m-%d %H:%M:%S'): Share Pairing (window: $1) on OS X $(sw_vers -productVersion 2>/dev/null)"
		  cat "$T/run.log"; echo; } | if [ -n "$GU" ]; then sudo -u "#$GU" /bin/sh -c "$GLOG" sh "$L"; elif [ "$(id -u)" != 0 ]; then /bin/sh -c "$GLOG" sh "$L"; else cat > /dev/null; fi
	}
	GLOG='[ -h "$1" ] && exit 1; cat >> "$1" || exit 1
		if [ "$(wc -l < "$1")" -gt 600 ] 2>/dev/null; then tail -n 400 "$1" > "$1.new" && mv "$1.new" "$1"; fi'
	gpy() { "$PY" -E "$T/share.py" "$T" "$1" "$B" "$L"; }   # -E: no PYTHONPATH and the like reach root's Python
	case ${EFI5920G_SHARE_ACTION:-} in
	list)
		gpy gui-list; r=$?; glog list 2>/dev/null ;;
	copy)
		gpy gui-copy; r=$?; glog copy 2>/dev/null ;;
	session)
		A=${EFI5920G_SHARE_ANSWER:-}
		if [ -z "$A" ] || [ -h "$A" ] || [ ! -p "$A" ]; then
			echo "@@FAIL The answer channel is missing; nothing was changed."
			exit 1
		fi
		exec 3<>"$A" || { echo "@@FAIL The answer channel could not be opened; nothing was changed."; exit 1; }
		gpy gui-list; r=$?; glog list 2>/dev/null
		[ "$r" = 0 ] || exit "$r"
		# no answer in 30 minutes (the window was closed without one): nothing is changed
		# (bash runs the EXIT trap in a subshell too, even when a TERM ends it before its first command: so the subshell
		# is started with no EXIT trap at all, or a quick answer removed $T and share.py; a TERM before $s is known is
		# kept in k; the sleep gets KILL, which it cannot catch: forked but not yet sleep, it still has the subshell's
		# TERM trap, and a TERM then left a sleep of 30 minutes behind)
		trap - EXIT
		( k=; trap 'k=1' TERM; sleep 1800 & s=$!; trap 'kill -9 $s 2>/dev/null; exit 0' TERM
		  [ -z "$k" ] || { kill -9 $s 2>/dev/null; exit 0; }; wait $s; echo cancel >&3 ) < /dev/null > /dev/null 2>&1 &
		W=$!
		trap 'rm -rf "$T"' EXIT
		act= dev= frm= to=
		IFS= read -r act <&3
		if [ "$act" = copy ]; then
			IFS= read -r dev <&3; IFS= read -r frm <&3; IFS= read -r to <&3
		fi
		kill "$W" 2>/dev/null
		exec 3<&-
		if [ "$act" = copy ]; then
			EFI5920G_SHARE_DEVICE=$dev; EFI5920G_SHARE_FROM=$frm; EFI5920G_SHARE_TO=$to
			export EFI5920G_SHARE_DEVICE EFI5920G_SHARE_FROM EFI5920G_SHARE_TO
			gpy gui-copy; r=$?; glog copy 2>/dev/null
		else
			echo "@@DONE cancelled"; r=0
		fi ;;
	*)
		echo "@@FAIL Unknown action; nothing was changed."; r=1 ;;
	esac
	exit "$r"
fi
if [ ! -x /usr/bin/python ]; then
	echo "This macOS has no Python 2 (Apple took it out in macOS 12.3), which Share Pairing needs."
	echo "Run Share Pairing from one of the older systems on this laptop: it shares with every system it can see."
	[ "$REPORT" = 1 ] || { echo; echo "You can close this window."; }
	exit 1
fi
echo "AspireSMC Share Pairing: your password is needed to read the Bluetooth keys (they belong to the system)."
if [ "$REPORT" = 1 ] && [ "$(id -u)" != 0 ]; then
	sudo -n true 2>/dev/null || { echo "The pairing report was skipped: it needs the administrator password, which was not given."; exit 0; }

fi
sudo /usr/bin/python "$T/share.py" "$T" "$REPORT"
r=$?
# keep what it listed (names, addresses and 2-byte key fingerprints, never the keys) for Collect Logs
L="$HOME/Library/Logs/5920G-share-pairing.log"
if [ -s "$T/run.log" ] && mkdir -p "$HOME/Library/Logs" 2>/dev/null; then
	{ echo "== $(date '+%Y-%m-%d %H:%M:%S'): Share Pairing$([ "$REPORT" = 1 ] && echo ' --report') on OS X $(sw_vers -productVersion 2>/dev/null), exit $r"
	  cat "$T/run.log"; echo; } >> "$L" 2>/dev/null
	if [ "$(wc -l < "$L" 2>/dev/null)" -gt 600 ] 2>/dev/null; then
		tail -n 400 "$L" > "$L.new" 2>/dev/null && mv "$L.new" "$L"
	fi
fi
[ "$REPORT" = 1 ] || { echo; echo "You can close this window."; }
exit $r
