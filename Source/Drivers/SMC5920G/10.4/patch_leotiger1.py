#!/usr/bin/env python3
"""patch_leotiger1.py <tools dir> [--check]: every edit this round needs in tools/. Copy the folder leotiger1 there as well.

Exact replacements; nothing is written unless all of them match. Needs round smcleo165d in the tree.
  build-unified.py         calls apply_leotiger1.py right after apply_smcleo165d; removes the last build's *-driver-previous.plist at the start;
                           TIGER_ADD comment names 1.6.6-tiger
  altconfig-catalog.tsv    6 rows (10.4 pair in the main EFI, a pair each in LEOPARD and TIGER); the two 10.5 rows say what else is the earlier one
  gates/flavour_gate.py    SMC5920G-Tiger.kext beside the 10.5 drivers that stay RELEASE in debug configs (1.6.6 carries the build mark, 1.5.48 had none)
  leo-bootset-allow.txt    1 row for the earlier 10.4 driver; the note at the top says the binary under SMC5920G-Tiger.kext is 1.6.6-tiger
  check-leo-bootset.py     ONLY: the earlier drivers in the *-driver-previous setups alone, the new 10.4 driver never under LAPTOPS/
  smcdbg/                  README.md and its line in MD5.txt (text only)
  kexts-extra/             SMC5920G-Tiger.kext = 1.6.6-tiger (the build's source of it)
shipped-md5.txt is left to the build (EFI5920G_WRITE_MD5=1): SMC5920G-Tiger b39ccaa5 -> 13221f07, new row SMC5920G-Tiger-Prev b39ccaa5."""
import hashlib, os, shutil, sys
A = [a for a in sys.argv[1:] if a != '--check']
if len(A) != 1 or A[0].startswith('-'): sys.exit(__doc__)
T, H, CHECK = A[0], os.path.dirname(os.path.abspath(__file__)), '--check' in sys.argv
B, C, G, L, K, R, M = ('build-unified.py', 'altconfig-catalog.tsv', 'gates/flavour_gate.py', 'leo-bootset-allow.txt', 'check-leo-bootset.py',
                       'smcdbg/README.md', 'smcdbg/MD5.txt')
new = {f: open(os.path.join(T, f), encoding='utf-8').read() for f in (B, C, G, L, K, R, M)}
for f, t in new.items():
    if 'leotiger1' in t or 'SMC5920G-Tiger-Prev' in t: sys.exit('%s already holds this round; nothing changed' % f)
def md5(p): return hashlib.md5(open(p, 'rb').read()).hexdigest()
def rep(f, a, b):
    if new[f].count(a) != 1: sys.exit('%s: expected one match, found %d; nothing changed: %s' % (f, new[f].count(a), a[:90]))
    new[f] = new[f].replace(a, b)
SRC, DST = os.path.join(H, 'kexts/SMC5920G-Tiger.kext'), os.path.join(T, 'kexts-extra/SMC5920G-Tiger.kext')
b = os.path.join(DST, 'Contents/MacOS/SMC5920G')
if not os.path.isfile(b) or md5(b) != 'b39ccaa5818f1409514ca4043fc79005': sys.exit('%s is missing or not 1.5.48-tiger (b39ccaa5); nothing changed' % b)
rep(B, "    _pl('apply_smcleo165d')\n", "    _pl('apply_smcleo165d')\n"
    "    # leotiger1 (the owner, 24 Dec: \"on by default now\"): SMC5920G-Tiger 1.6.6-tiger is the 5920G's 10.4 driver; the earlier sets as *-driver-previous\n"
    "    subprocess.check_call([sys.executable, '-I', os.path.join(TOOLS, 'leotiger1', 'apply_leotiger1.py'), ONE])\n"
    "    _pl('apply_leotiger1')\n")
rep(B, "    for _n in ('smc-160', 'smc-previous'):\n", "    for _n in ('smc-160', 'smc-previous', 'driver-previous'):     # driver-previous: leotiger1, smcleo165d\n")
rep(B, "              'SMC5920G-Tiger 1.5.48-tiger (i386, Darwin 8 KPIs + com.apple.kernel.6.0): fan curve, thermal guard, Wi-Fi LED, '\n"
       "              'lid, BT wake as SMC5920G-Leopard;",
       "              'SMC5920G-Tiger 1.6.6-tiger (i386, Darwin 8 KPIs + com.apple.kernel.6.0): fan curve, thermal guard, Wi-Fi LED, '\n"
       "              'lid, SATA PCS, IDE registers and BT wake as SMC5920G-Leopard;")
row = "                  'SMC5920G-Leopard-Prev.kext',   # smcleo165d: 1.5.49-leo, the same rule\n"
rep(G, row, row + "                  'SMC5920G-Tiger.kext',   # leotiger1: 1.6.6-tiger is the first Tiger build with a build mark; no debug twin, the same rule\n")
row = 'SMC5920G-Tiger.kext\t8.0.0\t8.99.99\n'
rep(L, row, 'SMC5920G-Tiger-Prev.kext\t8.0.0\t8.99.99\t# leotiger1: 1.5.48-tiger, the driver under SMC5920G-Tiger.kext until 24 Dec; only the setups in check-leo-bootset.py ONLY\n' + row)
rep(L, '# A new line needs a boot-test note', "# 24 Dec, leotiger1: the binary under SMC5920G-Tiger.kext is now 1.6.6-tiger, the owner's decision; NOT started on a laptop yet (entry unchanged).\n"
    '# A new line needs a boot-test note')
rep(K, "for t in ('', 'RELEASE/', 'DEV/') for m in ('', 'installed-mkext-'))\n            + ('LAPTOPS/a5920/LEOPARD/',",
    "for t in ('', 'RELEASE/', 'DEV/') for m in ('', 'installed-mkext-'))\n"
    "            + tuple(t + 'LEOPARD/alt-configs/config-%sdriver-previous.plist' % m for t in ('', 'RELEASE/', 'DEV/') for m in ('', 'installer-'))     # leotiger1\n"
    "            + ('LAPTOPS/a5920/LEOPARD/',")
rep(K, "        'BCM5764M': (",
    "        'SMC5920G-Tiger-Prev.kext': tuple(t + p for t in ('', 'RELEASE/', 'DEV/') for p in ('alt-configs/config-tiger-driver-previous.plist',\n"
    "            'alt-configs/config-installed-mkext-tiger-driver-previous.plist', 'TIGER/alt-configs/config-driver-previous.plist',\n"
    "            'TIGER/alt-configs/config-installer-driver-previous.plist')),     # leotiger1: 1.5.48-tiger\n"
    "        'SMC5920G-Tiger.kext': ('EFI/', 'alt-configs/', 'TIGER/', 'RELEASE/', 'DEV/'),     # leotiger1: 1.6.6-tiger, the 5920G only\n"
    "        'BCM5764M': (")
rep(R, 'SMC5920G-Tiger (1.5.48-tiger)', 'SMC5920G-Tiger (1.6.6-tiger), SMC5920G-Tiger-Prev (1.5.48-tiger)')
for a in ("the normal start-up with the earlier fan and temperature driver.", "the start-up without a kernel cache, with the earlier fan and temperature driver."):
    rep(C, a, a[:-1] + ' and without the newer brightness and microphone parts.')     # the two 10.5 rows of smcleo165d
new[C] = new[C].rstrip('\n') + '\n' + open(os.path.join(H, 'catalog.tsv'), encoding='utf-8').read()
old = [l for l in new[M].split('\n') if l.endswith('  ./README.md')]
if len(old) != 1: sys.exit('smcdbg/MD5.txt has no single README.md line; nothing changed')
rep(M, old[0], hashlib.md5(new[R].encode()).hexdigest() + old[0][32:])
for f in new:
    if f.endswith('.py'): compile(new[f], f, 'exec')
for f in new:
    a = md5(os.path.join(T, f))
    print('%s %-24s %s -> %s' % ('would edit' if CHECK else 'edit', f, a, hashlib.md5(new[f].encode()).hexdigest()))
    if not CHECK: open(os.path.join(T, f), 'w', encoding='utf-8', newline='').write(new[f])
print('%s kexts-extra/SMC5920G-Tiger.kext b39ccaa5 -> %s' % ('would replace' if CHECK else 'replace', md5(os.path.join(SRC, 'Contents/MacOS/SMC5920G'))[:8]))
if not CHECK: shutil.rmtree(DST); shutil.copytree(SRC, DST)
