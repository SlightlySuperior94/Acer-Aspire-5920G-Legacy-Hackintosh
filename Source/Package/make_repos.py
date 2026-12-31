#!/usr/bin/env python3
"""Collects the source code, tables and set-ups for the two public repositories.
  make_repos.py SOURCES ROUNDS-DIR MIXEDWIFI-SRC PACKAGE OUT-DIR
SOURCES is the last full copy of the sources; ROUNDS-DIR holds the later changes (whole files), laid over it in order.
Only text source files are taken, and names, chat ids and serial templates are taken out of them."""
import os, sys, re, glob, zipfile, shutil, collections
T, R, MW, P, OUT = (os.path.abspath(x) for x in sys.argv[1:6]); J = os.path.join; assert not os.path.exists(OUT)
EXT = ('.c', '.cpp', '.h', '.inc', '.m', '.dsl', '.sh', '.py', '.command', '.plist', '.txt', '.tsv', '.md', '.s', '.S', '.awk', '.patch', '.def')
rounds = ['acer-next34'] + ['acer-next34' + c for c in 'bcdefghij'] + ['acer-next35'] + ['acer-next35' + c for c in 'bcd'] + ['acer-next36'] + ['acer-next36' + c for c in 'bcdefghijkl']
files = {}
for r, dd, ff in os.walk(T):
    for f in ff: files[os.path.relpath(J(r, f), T)] = J(r, f)
new = 0
for d in rounds:
    for z in glob.glob(J(R, d, 'payload-*.zip')):
        with zipfile.ZipFile(z) as zf:
            for n in zf.namelist():
                m = re.search(r'/new/tools/(.+)$', n)
                if m and n.endswith(EXT): files[m[1]] = zf.read(n); new += 1
print(len(files), 'files,', new, 'newer ones from the rounds')

SKIPDIR = re.compile(r'\.(kext|app|prefPane|bundle|framework)/|(^|/)(tbd|tbd-arm64|kexts|Debug|Apple Silicon|test|tests|__pycache__|1548|check|out|build|payload|kexts-extra)/')
SKIPFILE = re.compile(r'tesla|MD5|SUMS|-allow\.|\.(pre-|bak)|apply_|_post\.py$|catalog.*\.tsv$|special-rows|00-ABOUT|proof|evo', re.I)
from private_words import SOURCE as SUB
stat = collections.Counter()
def clean(b):
    import fixes; b = b.replace(fixes.OLD[:-1], fixes.NEW[:-1])   # the public package's own name line
    for x, y in SUB: b = re.sub(x, y, b)
    return b
def put(rel, dst):
    a = files[rel]; b = a if isinstance(a, bytes) else open(a, 'rb').read()
    if b'\0' in b[:8192] or len(b) > 3e6: stat['not text'] += 1; return
    os.makedirs(os.path.dirname(dst), exist_ok=True); open(dst, 'wb').write(clean(b)); stat[dst[len(OUT) + 1:].split('/')[0]] += 1
    if dst.endswith(('.sh', '.command')): os.chmod(dst, 0o755)
def tree(src, dst, only=None):
    n = 0
    for rel in sorted(files):
        if not rel.startswith(src + '/') or not rel.endswith(EXT) or SKIPDIR.search(rel) or SKIPFILE.search(rel[len(src):]): continue
        if only and not re.search(only, os.path.basename(rel)): continue
        put(rel, J(dst, rel[len(src) + 1:])); n += 1
    print('%4d  %s -> %s' % (n, src, os.path.relpath(dst, OUT)))
def one(rel, dst):
    if rel in files: put(rel, dst)
    else: print('  not there:', rel)

A, B = J(OUT, '5920g'), J(OUT, '8730g'); D = J(A, 'Source/Drivers'); E = J(B, 'Source/Drivers')
for s, d in (('smc5920g', 'SMC5920G'), ('smc161', 'SMC5920G/1.6'), ('smcdbg/src', 'SMC5920G/debug'), ('smcdbg', 'SMC5920G/debug'), ('smcleo165d', 'SMC5920G/10.5'), ('leotiger1', 'SMC5920G/10.4'), ('bcm5722d-5920g', 'BCM5722D'),
             ('uvc5920g', 'UVC5920G'), ('mic5920g', 'Mic5920G'), ('ps2-5920g', 'VoodooPS2/5920G'), ('leopard-ps2', 'VoodooPS2/10.5'), ('backlight-leo', 'ACPIBacklight'), ('plimitfix', 'PLimitFix'),
             ('leopard-plimit', 'PLimitSync'), ('model31', 'Model31-Tiger'), ('tigerfix', 'TigerDisplay'), ('voodoohda-sub', 'VoodooHDA')): tree(s, J(D, d))
for rel in sorted(files):
    if '/' not in rel and re.match(r'patch_(voodoosdhc|bcm5787|kqueue|hpet)\w*\.py$|make_applealc_5920g(_v1)?\.py$|alc_blobs\.py$|pad104\.py$|patch-audiodxe.*\.py$', rel): one(rel, J(D, 'Patches', rel))
for f in ('MixedWiFi.cpp', 'build.sh'): files['mw/' + f] = J(MW, f); one('mw/' + f, J(D, 'MixedWiFi', f))
tree('acpi', J(A, 'Source/ACPI'), r'^(?!.*8730G)(?!SSDT-(DELL|I1525|CST-8730G)).*')
tree('tigerstart', J(A, 'Source/OpenCore/TigerStart')); tree('hib6', J(A, 'Source/OpenCore/Hibernation')); tree('sd', J(A, 'Source/OpenCore/SD card'))
for s, d in (('prefpane', 'Settings pane'), ('menubar', 'Menu bar app'), ('common', 'common'), ('installer', 'Install Acer EFI'), ('usbmaker', 'USB Installer Maker'), ('logcollector', 'Collect Logs'), ('combojack', 'combojack')): tree(s, J(A, 'Source/Apps', d))
tree('smc8730g', J(E, 'SMC8730G')); tree('bcm5764m', J(E, 'BCM5764M'))
for f in ('make_applealc_8730g.py', 'a8730g_picker_post.py'): one(f, J(E, 'Patches', f)) if f != 'a8730g_picker_post.py' else None
tree('acpi', J(B, 'Source/ACPI'), r'8730G')

# set-ups to read without the download
def cfg(rel, dst): os.makedirs(os.path.dirname(dst), exist_ok=True); shutil.copy(J(P, rel), dst)
for r, d in (('TIGER', '10.4 Tiger'), ('LEOPARD', '10.5 Leopard'), ('EFI', '10.4 to 10.11, all in one'), ('MOUNTAINLION-ELCAPITAN', '10.8 to 10.11'), ('SIERRA-TAHOE', '10.12 to 26')):
    base = '' if r == 'EFI' else r + '/'
    cfg(base + 'EFI/OC/config.plist', J(A, 'Set-ups', d, 'config.plist'))
    if os.path.exists(J(P, base, 'README.md')): cfg(base + 'README.md', J(A, 'Set-ups', d, 'README.md'))
    if r == 'EFI': cfg('alt-configs/config-installed-mkext.plist', J(A, 'Set-ups', d, 'config-installed-mkext.plist')); cfg('alt-configs/config-installer.plist', J(A, 'Set-ups', d, 'config-installer.plist'))
L = 'LAPTOPS/a8730g/'
for r, dd, ff in os.walk(J(P, L)):
    for f in ff:
        q = os.path.relpath(J(r, f), J(P, L))
        if re.search(r'config-mbp51(-installer|-installed-mkext|-own-drivers|-other-sound)?\.plist$|README\.md$|CATALOG\.tsv$', q): cfg(L + q, J(B, 'Set-ups', q.replace('/', ' - ') if q.endswith('.plist') else q))
# our own tools that make the package
for f in ('make_public.py', 'parts_data.py', 'icons.py', 'reseal.py', 'fixes.py', 'logslist.py', 'patch_hpet.py', 'names_check.py', 'names_test.sh', 'collect_update.py', 'ocv.py', 'compare.py', 'make_repos.py', 'make_zip.py'): shutil.copy(J(os.path.dirname(os.path.abspath(__file__)), f), J(A, 'Source', 'Package', f)) if os.makedirs(J(A, 'Source/Package'), exist_ok=True) is None else 0
F = J(os.path.dirname(os.path.abspath(__file__)), 'files')
shutil.copytree(F, J(A, 'Source/Package/files'), ignore=shutil.ignore_patterns('LICENSES'))
for X in (A, B): shutil.copytree(J(F, 'LICENSES'), J(X, 'LICENSES'))
# BIOS tools: ours only, no Acer or Phoenix file (bios/, checked by hand)
H = os.path.dirname(os.path.abspath(__file__))
for X, d in ((A, '5920g'), (B, '8730g')): shutil.copytree(J(H, 'bios', d), J(X, 'BIOS-tools'), ignore=shutil.ignore_patterns('__pycache__', '*.efi', '*.obj'))
print(dict(stat))
