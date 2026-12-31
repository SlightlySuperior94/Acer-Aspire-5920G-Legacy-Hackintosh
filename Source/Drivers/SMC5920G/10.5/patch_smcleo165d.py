#!/usr/bin/env python3
"""patch_smcleo165d.py <tools dir> [--check]: every edit this round needs in tools/. Copy the folder smcleo165d there as well.

Exact replacements; nothing is written unless all of them match. Needs round smc161b in the tree; round smcleo165 (smc165leo) must be out of it.
  build-unified.py         calls apply_smcleo165d.py right after apply_smc161; LEOPARD_ADD comment and kext_banner_check name 1.6.5-leo and the Prev kext
  altconfig-catalog.tsv    2 rows, 10.5 only
  gates/flavour_gate.py    SMC5920G-Leopard-Prev.kext is RELEASE in debug configs too, like SMC5920G-Leopard.kext
  leo-bootset-allow.txt    1 row for the Prev kext; the note at the top says the binary under SMC5920G-Leopard.kext is 1.6.5-leo
  check-leo-bootset.py     ONLY: the Prev kext in its extra setups and on the a5920 / a5920g-ati alone, SMC5920G-Leopard.kext never under LAPTOPS/
  smcdbg/                  apply_smc_flavour.py (text only), README.md, MD5.txt, kexts/SMC5920G-Leopard-dbg.kext = the 1.6.5-leo DEBUG twin
  kexts-extra/             SMC5920G-Leopard.kext = 1.6.5-leo (the build's source of it)
shipped-md5.txt is left to the build (EFI5920G_WRITE_MD5=1): -Leopard 474b65d2, -Leopard-dbg 8c6c97df, new row -Leopard-Prev bcc427ca, -D10 stays bcc427ca."""
import hashlib, os, shutil, sys
A = [a for a in sys.argv[1:] if a != '--check']
if len(A) != 1 or A[0].startswith('-'): sys.exit(__doc__)
T, H, CHECK = A[0], os.path.dirname(os.path.abspath(__file__)), '--check' in sys.argv
B, C, G, L, K = 'build-unified.py', 'altconfig-catalog.tsv', 'gates/flavour_gate.py', 'leo-bootset-allow.txt', 'check-leo-bootset.py'
F, R, M = 'smcdbg/apply_smc_flavour.py', 'smcdbg/README.md', 'smcdbg/MD5.txt'
new = {f: open(os.path.join(T, f), encoding='utf-8').read() for f in (B, C, G, L, K, F, R, M)}
for f, t in new.items():
    if 'smcleo165' in t or 'SMC5920G-Leopard-165' in t or 'SMC5920G-Leopard-Prev' in t: sys.exit('%s already holds this round or round smc165leo; nothing changed' % f)
def md5(p): return hashlib.md5(open(p, 'rb').read()).hexdigest()
def rep(f, a, b):
    if new[f].count(a) != 1: sys.exit('%s: expected one match, found %d; nothing changed: %s' % (f, new[f].count(a), a[:90]))
    new[f] = new[f].replace(a, b)
COPY = [('kexts/SMC5920G-Leopard.kext', 'kexts-extra/SMC5920G-Leopard.kext', 'bcc427caba23d17f4ee3837beac41a89'),
        ('smcdbg/SMC5920G-Leopard-dbg.kext', 'smcdbg/kexts/SMC5920G-Leopard-dbg.kext', 'eb89c29bd3f6dae194f8b54a313c359b')]
for s, t, old in COPY:
    b = os.path.join(T, t, 'Contents/MacOS/SMC5920G')
    if not os.path.isfile(b) or md5(b) != old: sys.exit('%s is missing or not the expected one (%s); nothing changed' % (t, old[:8]))
rep(B, "    _pl('apply_smc161')\n", "    _pl('apply_smc161')\n"
    "    # smcleo165d (the owner, 24 Dec): SMC5920G-Leopard 1.6.5-leo is the 5920G's 10.5 driver; 1.5.49-leo = SMC5920G-Leopard-Prev, in two extra setups\n"
    "    subprocess.check_call([sys.executable, '-I', os.path.join(TOOLS, 'smcleo165d', 'apply_smcleo165d.py'), ONE])\n"
    "    _pl('apply_smcleo165d')\n")
rep(B, "     'SMC5920G 1.5.49-leo (1530d cloud build, i386, 10.5 ABI; chk105 / gate105 / abi105 / xcheck1228 clean): the 10.6+ '\n",
       "     'SMC5920G 1.6.5-leo (smc-unify-1/6-1.6.5 cloud build, i386, 10.5 ABI; gate105 clean): the 10.6+ '\n")
rep(B, "'lid, SATA PCS and BT restore after wake.", "'lid, SATA PCS, IDE registers and BT restore after wake.")
rep(B, "'SMC5920G-Leopard': b'SMC5920G: started ',", "'SMC5920G-Leopard': b'SMC5920G: started ', 'SMC5920G-Leopard-Prev': b'SMC5920G: started ',")
row = "                  'SMC5920G-Leopard.kext',   # Leopard boot set frozen (1530d): Darwin <= 9 debug configs keep the RELEASE build\n"
rep(G, row, row + "                  'SMC5920G-Leopard-Prev.kext',   # smcleo165d: 1.5.49-leo, the same rule\n")
rep(L, '# Leopard boot set known to boot (SMC5920G-Leopard 1.5.49 / PLimitSync-Leopard 1.1.3 changed binary only, same entries).\n',
       '# Leopard boot set known to boot (SMC5920G-Leopard 1.5.49 / PLimitSync-Leopard 1.1.3 changed binary only, same entries).\n'
       '# 24 Dec, smcleo165d: the binary under SMC5920G-Leopard.kext is now 1.6.5-leo, the owner\'s decision; NOT started on a laptop yet (entry unchanged).\n')
row = 'SMC5920G-Leopard.kext\t9.0.0\t9.99.99\n'
rep(L, row, 'SMC5920G-Leopard-Prev.kext\t9.0.0\t9.99.99\t# smcleo165d: 1.5.49-leo, has started on the laptop; only the setups in check-leo-bootset.py ONLY\n' + row)
rep(K, "ONLY = {'BCM5764M': ('LAPTOPS/a8730g/', 'LAPTOPS/a8730g-ati/')}",
    "ONLY = {'SMC5920G-Leopard-Prev.kext': tuple(t + 'alt-configs/config-%sleo-driver-previous.plist' % m for t in ('', 'RELEASE/', 'DEV/') for m in ('', 'installed-mkext-'))\n"
    "            + ('LAPTOPS/a5920/LEOPARD/', 'LAPTOPS/a5920g-ati/LEOPARD/'),     # smcleo165d: 1.5.49-leo\n"
    "        'SMC5920G-Leopard.kext': ('EFI/', 'alt-configs/', 'LEOPARD/', 'RELEASE/', 'DEV/'),     # smcleo165d: 1.6.5-leo, the 5920G only\n"
    "        'BCM5764M': ('LAPTOPS/a8730g/', 'LAPTOPS/a8730g-ati/')}")
rep(F, 'Leopard bcc427ca,', 'Leopard 474b65d2,')
rep(R, '| SMC5920G-Leopard.kext (10.5) | bcc427ca | SMC5920G-Leopard-dbg.kext eb89c29b (Extras kexts/debug only, never in a Darwin 9 config) | 1.5.49 (-leo) |',
       '| SMC5920G-Leopard.kext (10.5) | 474b65d2 | SMC5920G-Leopard-dbg.kext 8c6c97df (Extras kexts/debug only, never in a Darwin 9 config) | 1.6.5 (-leo) |')
new[C] = new[C].rstrip('\n') + '\n' + open(os.path.join(H, 'catalog.tsv'), encoding='utf-8').read()
D = os.path.join(H, 'smcdbg/SMC5920G-Leopard-dbg.kext/Contents')
rows = []
for l in new[M].split('\n'):
    if l.endswith('SMC5920G-Leopard-dbg.kext/Contents/Info.plist'): l = md5(D + '/Info.plist') + l[32:]
    if l.endswith('SMC5920G-Leopard-dbg.kext/Contents/MacOS/SMC5920G'): l = md5(D + '/MacOS/SMC5920G') + l[32:]
    if l.endswith('  ./README.md'): l = hashlib.md5(new[R].encode()).hexdigest() + l[32:]
    if l.endswith('  ./apply_smc_flavour.py'): l = hashlib.md5(new[F].encode()).hexdigest() + l[32:]
    rows.append(l)
new[M] = '\n'.join(rows)
for f in new:
    if f.endswith('.py'): compile(new[f], f, 'exec')
for f in new:
    a = md5(os.path.join(T, f))
    print('%s %-32s %s -> %s' % ('would edit' if CHECK else 'edit', f, a[:8], hashlib.md5(new[f].encode()).hexdigest()[:8]))
    if not CHECK: open(os.path.join(T, f), 'w', encoding='utf-8', newline='').write(new[f])
for s, t, old in COPY:
    print('%s %s %s -> %s' % ('would replace' if CHECK else 'replace', t, old[:8], md5(os.path.join(H, s, 'Contents/MacOS/SMC5920G'))[:8]))
    if not CHECK: shutil.rmtree(os.path.join(T, t)); shutil.copytree(os.path.join(H, s), os.path.join(T, t))
