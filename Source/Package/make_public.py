#!/usr/bin/env python3
"""Makes the public "Acer Legacy Hackintosh" package out of the full Acer package.
  make_public.py FULL-PACKAGE POOL OPENCORE-ZIPS OUT-DIR OCLP-KEXT-ZIPS OCBINARYDATA
Leaves out what may not be shared, switches its config entries off and writes them down in "Missing Parts/parts.tsv",
puts neutral serial templates in, draws the icons, seals the apps again. The full package is only read."""
import os, sys, re, shutil, plistlib, hashlib, zipfile, collections, json
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE]
import icons, reseal, fixes
from patch_hpet import hpet_entries
from private_words import NAMES, ROM_OLD       # your own names and serials to take out: NAMES = [(pattern, replacement), ...] as bytes, ROM_OLD = 6 bytes
src, pool, oczips, out = (os.path.abspath(x) for x in sys.argv[1:5]); assert not os.path.exists(out), 'OUT-DIR exists'
LAPS = ('a5920', 'a5920g-ati', 'a8730g', 'a8730g-ati')
J = os.path.join

# ---- left out: name -> where the reader gets it
FETCH = {   # github.com/dortania/OpenCore-Legacy-Patcher, payloads/Kexts, one commit; the fetch command puts these in
    'AAAMouSSE': 'SSE/AAAMouSSE-v0.95-Dortania.zip', 'telemetrap': 'SSE/telemetrap-v1.0.0.zip', 'USB1.1-Injector': 'USB/USB1.1-Injector-v1.0.0.zip',
    'AirPortAtheros40-Tahoe': 'Wifi/AirPortAtheros40-Tahoe-v1.0.1.zip', 'IO80211ElCap': 'Wifi/IO80211ElCap-v2.0.1.zip', 'corecaptureElCap': 'Wifi/corecaptureElCap-v1.0.2.zip',
    'CatalinaBCM5701Ethernet': 'Ethernet/CatalinaBCM5701Ethernet-v1.0.2.zip', 'MarvelYukonEthernet': 'Ethernet/MarvelYukonEthernet-v1.0.1.zip',
    'AppleIntelCPUPowerManagement': 'Misc/AppleIntelCPUPowerManagement-v1.0.0.zip', 'AppleIntelCPUPowerManagementClient': 'Misc/AppleIntelCPUPowerManagementClient-v1.0.0.zip',
    'AppleIntelPIIXATA': 'Misc/AppleIntelPIIXATA-v1.0.1.zip', 'AppleIntelPIIXATA-Monterey': 'Misc/AppleIntelPIIXATA-Monterey-v1.0.0.zip',
    'NoAVXFSCompressionTypeZlib': 'Misc/NoAVXFSCompressionTypeZlib-v12.3.1.zip', 'NoAVXFSCompressionTypeZlib-AVXpel': 'Misc/NoAVXFSCompressionTypeZlib-AVXpel-v12.6.zip',
    'NoAVXFSCompressionTypeZlib-AVXpel-Tahoe': 'Misc/NoAVXFSCompressionTypeZlib-AVXpel-Tahoe-v26.7.zip'}
OWN = ['AppleACPIPlatform-135-Apple1067', 'IOPCIFamily-261-Apple1067', 'AppleBCM5787MEthernet', 'AppleBCM5787MEthernet-T8', 'NVDANV50HalTesla',
       'NVDAResmanTesla', 'SimpleHDA', 'SimpleBCM', 'AppleHDADisabler-Leopard']      # Missing Parts/My Own Parts
GONE = ['ApplePS2Controller-Leopard']             # replaced by VoodooPS2-10.5-5920G
DROP = ['AppleBCM440XEthernet', 'AppleYukon2-Leopard', 'EHCISleepEnabler', 'VoodooTSCSync', 'AppleAirPortBrcm4311-1068']
UNUSED = ['RealtekR1000', 'RealtekR1000SL', 'RealtekR1000SL-SL', 'AtherosL1eEthernet-x64', 'AttansicL1eEthernet', 'YukonMAC', 'DellSMM', 'DellWWAN-Match', 'SMCDellSensors']
EFIS = {'apfs_aligned.efi', 'ExFatDxeLegacy.efi', 'HfsPlusLegacy.efi'}
LEFT = set(FETCH) | set(OWN) | set(GONE) | set(DROP) | set(UNUSED)
SKIP = {'Debug', 'Extras/Debug', 'Extras/WFH', 'Extras/systemtls', 'Extras/modern', 'Extras/webcam/__pycache__', 'Extras/install-airport-4311.command',
        'Extras/make-rescue-usb.command', 'README-FIRST.txt', 'LAPTOPS/README.md',
        'Extras/AirPlay Speaker Source.zip', 'Extras/AspireSMC.prefPane/Contents/Resources/AirPlay Speaker.app'}       # Apple's AirPort Express key


def ignore(d, names):
    r = os.path.relpath(d, src); r = '' if r == '.' else r + '/'; bad = set()
    for n in names:
        p = r + n
        if p in SKIP or n in ('.DS_Store', '__pycache__') or (n.endswith('.kext') and n[:-5] in LEFT) or n in EFIS or p.endswith('EFI/OC/Resources'): bad.add(n)
        elif r == 'LAPTOPS/' and os.path.isdir(J(d, n)) and n not in LAPS and n != 'gpu-cards': bad.add(n)
        elif n.startswith('._'): bad.add(n)
    return bad


print('copy'); shutil.copytree(src, out, symlinks=True, ignore=ignore)
shutil.copytree(J(pool, 'MORE-LAPTOPS'), J(out, 'MORE-LAPTOPS'))
kinds = {'DEBUG': [], 'RELEASE': []}
for r, dd, ff in os.walk(out):
    if r.endswith('EFI/OC/Drivers') and 'OpenHfsPlus.efi' not in ff: kinds['RELEASE' if '/RELEASE/' in r else 'DEBUG'].append(r)
for k, dirs in kinds.items():
    data = zipfile.ZipFile(J(oczips, '1.0.8-%s.zip' % k)).read('X64/EFI/OC/Drivers/OpenHfsPlus.efi')
    for d in dirs: open(J(d, 'OpenHfsPlus.efi'), 'wb').write(data)

# ---- configs
UUID = '5AC3E5A0-5920-5873-8000-00000000ACE2'       # one fixed, made-up number; "Generate new" in the installer replaces it
def neutral(s, tail): return s[:3] + '0'*(len(s)-3-tail) + s[-tail:]
rows, stat, serials = [], collections.Counter(), {}


def config(p):
    rel = os.path.relpath(p, out); q = '/' + rel; c = plistlib.load(open(p, 'rb'))
    if not isinstance(c, dict) or 'Kernel' not in c: return
    add = c['Kernel']['Add']; names = {k['BundlePath'].split('/')[0][:-5] for k in add if k['Enabled']}; swap = 'ApplePS2Controller-Leopard' in names
    if swap: assert any(k['BundlePath'].startswith('VoodooPS2-10.5-5920G.kext') for k in add), rel
    for k in add:
        n = k['BundlePath'].split('/')[0][:-5]
        if swap and n == 'VoodooPS2-10.5-5920G': k['Enabled'] = True; stat['ps2 swap'] += 1
        if swap and n == 'AppleACPIPS2Nub-Leopard': k['Enabled'] = False
        if n in LEFT and k['Enabled']:
            assert n not in UNUSED and n not in DROP, (rel, n)
            k['Enabled'] = False; stat[n] += 1
            if n != 'ApplePS2Controller-Leopard': rows.append((rel, k['BundlePath']))
    hfs = None
    for d in c['UEFI']['Drivers']:
        if d['Path'] in EFIS and d['Enabled']:
            d['Enabled'] = False; rows.append((rel, d['Path'])); stat[d['Path']] += 1
            if d['Path'] == 'apfs_aligned.efi': c['UEFI']['APFS']['EnableJumpstart'] = True
            if d['Path'] == 'HfsPlusLegacy.efi': hfs = d       # until it is here, OpenCore's own driver does its work
    if hfs:
        L = c['UEFI']['Drivers']; assert not any(d['Path'] == 'OpenHfsPlus.efi' for d in L), rel
        L.insert(L.index(hfs) + 1, dict(hfs, Path='OpenHfsPlus.efi', Enabled=True, Comment='OpenHfsPlus (OpenCorePkg): Mac OS Extended disks, slower than HfsPlusLegacy; only one of the two is on')); stat['OpenHfsPlus'] += 1
    b = c['Misc']['Boot']
    if b['PickerVariant'].startswith('chris1111'): b['PickerVariant'] = 'Acidanthera\\GoldenGate'
    g = c['PlatformInfo']['Generic']
    for k, t in (('SystemSerialNumber', 3), ('MLB', 4)):
        if g.get(k): new = neutral(g[k], t); serials[g[k]] = new; g[k] = new
    if g.get('ROM') == ROM_OLD: g['ROM'] = bytes.fromhex('112233445566')
    if g.get('SystemUUID'): serials[g['SystemUUID']] = UUID; g['SystemUUID'] = UUID
    lo, hi = (8, 8) if '/TIGER/' in q else (9, 9) if '/LEOPARD/' in q else (12, 15) if '/MOUNTAINLION-ELCAPITAN/' in q else (16, 99) if '/SIERRA-TAHOE/' in q else (10, 15)
    leo = (lo, hi) == (10, 15) and any(e['Enabled'] and str(e.get('MinKernel') or '').startswith('9.') for e in add)
    want = [e for e in hpet_entries() if lo <= int(e['MinKernel'].split('.')[0]) <= hi or (leo and e['MinKernel'] == '9.0.0')]
    have = {e['Comment'] for e in want}; pat = c['Kernel'].setdefault('Patch', [])
    c['Kernel']['Patch'] = [e for e in pat if e.get('Comment') not in have] + want; stat['AppleHPET fix'] += bool(want)
    text = plistlib.dumps(c, sort_keys=True); open(p, 'wb').write(text); stat['configs'] += 1


for r, dd, ff in os.walk(out):
    dd[:] = [d for d in dd if not d.endswith(('.kext', '.app', '.prefPane'))]
    for f in ff:
        if f.startswith('config') and f.endswith('.plist'): config(J(r, f))

# ---- text: names, serial templates, the laptop list
old = {}
def digests(b): return {f.__name__: f(b).hexdigest() for f in (hashlib.md5, hashlib.sha1, hashlib.sha256)}
SUBST = NAMES + [(re.escape(a.encode()), b.encode()) for a, b in serials.items()]
def istext(b): return b'\0' not in b[:4096]
for r, dd, ff in os.walk(out):
    dd[:] = [d for d in dd if not d.endswith('.kext') and d != 'pool']
    for f in ff:
        p = J(r, f)
        if os.path.islink(p) or os.path.getsize(p) > 4e6: continue
        a = open(p, 'rb').read()
        if not istext(a): continue
        b = a
        for x, y in SUBST: b = re.sub(x, y, b)
        if f == 'models.txt' and r == J(out, 'LAPTOPS'): b = b''.join(l for l in b.splitlines(True) if l.startswith(b'#') or l.split(b'|')[0].decode() in LAPS)
        if f == 'pool-kexts.txt': pass
        if b != a: old.update({d: digests(b)[k] for k, d in digests(a).items()}); st = os.stat(p); open(p, 'wb').write(b); os.chmod(p, st.st_mode); stat['texts'] += 1
# a changed script's sum may be written down in another script or in an app: put the new sum there
print('sums'); changed_bundles = set()
for turn in range(6):
    hits = 0
    for r, dd, ff in os.walk(out):
        dd[:] = [d for d in dd if not d.endswith('.kext') and d not in ('pool', 'EFI', 'alt-configs')]
        for f in ff:
            p = J(r, f)
            if os.path.islink(p) or os.path.getsize(p) > 6e6 or f.endswith(('.icns', '.png', '.efi')): continue
            a = open(p, 'rb').read(); found = {m for m in re.findall(rb'(?<![0-9a-f])(?:[0-9a-f]{64}|[0-9a-f]{40}|[0-9a-f]{32})(?![0-9a-f])', a) if m.decode() in old}
            if not found: continue
            b = a
            for m in found: b = b.replace(m, old[m.decode()].encode())
            if istext(a): old.update({d: digests(b)[k] for k, d in digests(a).items()})
            st = os.stat(p); open(p, 'wb').write(b); os.chmod(p, st.st_mode); hits += len(found); print('  sum in', os.path.relpath(p, out), len(found))
    if not hits: break
else: raise SystemExit('sums never settle')

print('icons', icons.run(out)); print('fixes', fixes.run(out))
for b in ('Install Acer EFI.app', 'USB Installer Maker.app', 'Apple Silicon/Install Acer EFI.app', 'Apple Silicon/USB Installer Maker.app', 'Extras/AspireSMC.app', 'Extras/AspireSMC.prefPane',
          'Extras/Acer Setup.app', 'Extras/Collect Logs.app', 'Extras/Legacy Software Update.app', 'Extras/legacy-10.4-10.5/AspireSMC.app', 'Extras/tv-tuner/TV Tuner.app', 'Extras/VoodooHDA.prefPane'):
    print('sealed', reseal.seal(J(out, b)).hex()[:12], b)

# ---- Missing Parts
mp = J(out, 'Missing Parts'); os.makedirs(J(mp, 'My Own Parts')); homes = collections.defaultdict(set)
for r, dd, ff in os.walk(src):                                      # which Kexts / Drivers folders held each part
    if '/Debug' in r[len(src):]: continue
    rel = os.path.relpath(r, src)
    if rel.endswith('EFI/OC/Kexts'): [homes[d[:-5]].add(rel) for d in dd if d.endswith('.kext') and d[:-5] in LEFT]
    if rel.endswith('EFI/OC/Drivers'): [homes[f].add(rel) for f in ff if f in EFIS]
open(J(mp, 'parts.tsv'), 'w').write('# config file<tab>the entry that waits for its part\n' + ''.join('%s\t%s\n' % x for x in sorted(rows)))
open(J(mp, 'homes.tsv'), 'w').write('# part<tab>folder it belongs in\n' + ''.join('%s\t%s\n' % (n + ('' if n.endswith('.efi') else '.kext'), h) for n in sorted(homes) if n in FETCH or n in OWN or n in EFIS for h in sorted(homes[n])))
json.dump({'fetch': FETCH, 'own': OWN, 'stat': dict(stat), 'serials': len(serials)}, open(out + '.json', 'w'), indent=1)
F = J(HERE, 'files'); import subprocess
shutil.copy(J(F, 'README-FIRST.txt'), out); shutil.copy(J(F, 'Missing Parts READ ME.txt'), J(mp, 'READ ME.txt'))
open(J(mp, 'My Own Parts', 'Put your parts here.txt'), 'w').write('Put the parts named in "READ ME.txt" here, then run "Get The Missing Parts.command" again.\n')
shutil.copy(J(F, 'Get The Missing Parts.command'), out); os.chmod(J(out, 'Get The Missing Parts.command'), 0o755)
shutil.copytree(J(F, 'LICENSES'), J(out, 'LICENSES')); shutil.copytree(J(out, 'net', 'LICENSES'), J(out, 'LICENSES', 'net'))
subprocess.run([sys.executable, J(HERE, 'parts_data.py'), out] + sys.argv[5:7], check=True)
allf = sorted(os.path.relpath(J(r, f), out) for r, dd, ff in os.walk(out) for f in ff) + ['PACKAGE-FILES.txt']
open(J(out, 'PACKAGE-FILES.txt'), 'w').write('\n'.join(sorted(allf)) + '\n')
print(json.dumps(dict(stat), indent=1)); print(len(rows), 'entries wait for', len({x[1].split('/')[0] for x in rows}), 'parts')
