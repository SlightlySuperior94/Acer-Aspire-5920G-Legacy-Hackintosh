#!/usr/bin/env python3
"""patch_smc161.py <tools dir> [--kinds <check-a8730g-kinds.py>] [--5920g-default] [--check]: every edit this round needs in tools/.

Exact replacements; nothing is written or copied unless all of them match. Prints the old and new md5 of every file, also with --check. For tools/ without round smc160 / smc160-2 in it.
  build-unified.py              calls apply_smc161.py between apply_ps2_default and apply_smc_flavour; the 8730G kext's comment;
                                removes the last build's extra configs first (else the 10.5 merge meets them again and stops)
  smcdbg/apply_smc_flavour.py   PAIRS: SMC8730G 1.6.2, SMC8730G-Prev 1.2.3, SMC5920G-160 1.6.0
  gates/flavour_gate.py         the new DEBUG twins must hold the text 'DEBUG build of' (1.5.56's was built without its logging)
  altconfig-catalog.tsv         3 rows for the 5920G's extra setups
  legacypatch/config_range_gate.py  SPECIAL: 3 rows, so the 8730G's setup list names the fallbacks
  shipped-md5.txt               the md5s of the kexts this round puts into the tree
  kexts-extra, smcdbg/kexts     SMC8730G.kext and SMC8730G-dbg.kext 1.6.2, and the DEBUG twins of the extra kexts
  --kinds FILE                  that copy of check-a8730g-kinds.py expects 1.6.2, and 1.2.3 for -Prev
--5920g-default: only when the owner chose 1.6.0 for the 5920G. Give apply_smc161.py the same option (the call gets it)."""
import hashlib, os, re, shutil, sys
A = sys.argv[1:]; KINDS = A.pop(A.index('--kinds') + 1) if '--kinds' in A else None
F = {x for x in A if x.startswith('--')} - {'--kinds'}; T = [x for x in A if not x.startswith('--')]
if F - {'--5920g-default', '--check'} or len(T) != 1: sys.exit(__doc__)
T = T[0]; NEW5 = '--5920g-default' in F; KX = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'kexts')
def md5(k): return hashlib.md5(open(os.path.join(k, 'Contents/MacOS', os.path.basename(k).split('-')[0].split('.')[0]), 'rb').read()).hexdigest()
R5, P5 = md5(KX + '/SMC5920G-160.kext'), md5(KX + '/SMC5920G-Prev.kext')
R8, P8 = md5(KX + '/SMC8730G.kext'), md5(KX + '/SMC8730G-Prev.kext')
M = 'shipped-md5.txt'
B, S, G, C, L = 'build-unified.py', 'smcdbg/apply_smc_flavour.py', 'gates/flavour_gate.py', 'altconfig-catalog.tsv', 'legacypatch/config_range_gate.py'
src = {f: open(os.path.join(T, f), encoding='utf-8').read() for f in (B, S, G, C, L, M)}
if KINDS: src[KINDS] = open(KINDS, encoding='utf-8').read()
new = dict(src)
for f, t in src.items():
    if 'smc160' in t or 'smc161' in t: sys.exit('%s already holds an smc160 / smc161 edit: start from the file without it; nothing changed' % f)

def rep(f, a, b):
    if new[f].count(a) != 1: sys.exit('%s: expected one match, found %d; nothing changed: %s' % (f, new[f].count(a), a[:90]))
    new[f] = new[f].replace(a, b)

nosd = "    for _f in _g.glob(os.path.join(ONE, '**', 'config-no-sd.plist'), recursive=True):\n"
rep(B, nosd, "    for _n in ('smc-160', 'smc-previous'):\n"
    "        for _f in _g.glob(os.path.join(ONE, '**', 'config*-%s.plist' % _n), recursive=True):\n"
    "            os.remove(_f)    # smc161: apply_smc161.py writes them from the merged configs; a stale one would be merged again\n" + nosd)
rep(B, "    _pl('apply_ps2_default')\n", "    _pl('apply_ps2_default')\n"
    "    # smc161: SMC8730G 1.6.2 in every 8730G config (1.2.3 as SMC8730G-Prev); SMC5920G 1.6.0 %s\n"
    "    subprocess.check_call([sys.executable, '-I', os.path.join(TOOLS, 'smc161', 'apply_smc161.py'), ONE%s])\n"
    "    _pl('apply_smc161')\n" % (('everywhere (1.5.56 as SMC5920G-Prev)', ", '--5920g-default'") if NEW5 else ('as an extra setup', '')))
old = re.findall(r"Comment='SMC8730G 1\.2\.3 \((?:[^\n]*\n){0,3}?[^\n]*' % A8730_SENS\)", new[B])      # the wording differs between rounds
if len(old) != 1: sys.exit('%s: expected one SMC8730G 1.2.3 comment, found %d; nothing changed' % (B, len(old)))
rep(B, old[0], "Comment='SMC8730G 1.6.2 (one source with SMC5920G 1.6.0; ACSM8730 in %s): CPU and GPU temperatures, P-state limit, '\n"
    "                          'Wi-Fi / Bluetooth as Acer WMI does it and on after a start, Wi-Fi light; no CMOS or fan writes, no hibernation' % A8730_SENS)")
row5 = "'SMC5920G.kext': ('SMC5920G-dbg.kext', '%s', 'SMC5920G')," % P5
if NEW5:
    rep(B, "Comment='SMC5920G 1.5.56 (", "Comment='SMC5920G 1.6.0 (")
    rep(S, row5, row5.replace(P5, R5) + "   # smc161: 1.6.0\n         'SMC5920G-Prev.kext': ('SMC5920G-Prev-dbg.kext', '%s', 'SMC5920G')," % P5)
else:
    rep(S, row5, row5 + "\n         'SMC5920G-160.kext': ('SMC5920G-160-dbg.kext', '%s', 'SMC5920G'),   # smc161: 1.6.0" % R5)
row8 = "'SMC8730G.kext': ('SMC8730G-dbg.kext', '%s', 'SMC8730G')," % P8
rep(S, row8, "'SMC8730G-Prev.kext': ('SMC8730G-Prev-dbg.kext', '%s', 'SMC8730G'),   # smc161: 1.2.3\n         " % P8 + row8.replace(P8, R8))
rep(G, "def oc_dir(cfg_path):", "# smc161: a DEBUG twin that must really carry its logging (1.5.56's was built without it and nothing noticed)\n"
    "DEBUG_TEXT = %r\n\ndef oc_dir(cfg_path):" % (('SMC5920G-dbg.kext' if NEW5 else 'SMC5920G-160-dbg.kext', 'SMC8730G-dbg.kext'),))
rep(G, "                    hit = tab.get(h)\n", "                    if name in DEBUG_TEXT and b'DEBUG build of' not in open(p, 'rb').read():\n"
    "                        bad.append('%s: %s has no DEBUG logging in it' % (cp, name))\n                    hit = tab.get(h)\n")
H = os.path.dirname(os.path.abspath(__file__))
new[C] = new[C].rstrip('\n') + '\n' + open('%s/catalog-5920g-%s.tsv' % (H, 'default' if NEW5 else 'pick'), encoding='utf-8').read()
i = new[L].index('\n', new[L].index('SPECIAL = {')) + 1
new[L] = new[L][:i] + open(H + '/special-rows.txt', encoding='utf-8').read() + new[L][i:]
if KINDS:
    rep(KINDS, "            if v != '1.2.3':\n                bad.append('%s/%s is %s, not 1.2.3' % (oc, d, v))\n",
        "            want = '1.2.3' if '-Prev' in d else '1.6.2'      # round smc161\n"
        "            if v != want:\n                bad.append('%s/%s is %s, not %s' % (oc, d, v, want))\n")
copies = [('SMC8730G.kext', 'kexts-extra/SMC8730G.kext', P8), ('SMC8730G-dbg.kext', 'kexts-extra/SMC8730G-dbg.kext', None),
          ('SMC8730G-dbg.kext', 'smcdbg/kexts/SMC8730G-dbg.kext', None), ('SMC8730G-Prev-dbg.kext', 'smcdbg/kexts/SMC8730G-Prev-dbg.kext', None)]
if NEW5: copies += [('SMC5920G-160.kext', 'kexts-extra/SMC5920G.kext', P5), ('SMC5920G-160-dbg.kext', 'smcdbg/kexts/SMC5920G-dbg.kext', None),
                    ('SMC5920G-Prev-dbg.kext', 'smcdbg/kexts/SMC5920G-Prev-dbg.kext', None)]
else: copies += [('SMC5920G-160-dbg.kext', 'smcdbg/kexts/SMC5920G-160-dbg.kext', None)]
ship = {'SMC8730G': 'SMC8730G', 'SMC8730G-Prev': 'SMC8730G-Prev'}              # name in the built tree: the kext here
ship.update({'SMC5920G': 'SMC5920G-160', 'SMC5920G-Prev': 'SMC5920G-Prev'} if NEW5 else {'SMC5920G-160': 'SMC5920G-160'})
ship = {'%s%s.kext/Contents/MacOS/%s' % (n, x, n.split('-')[0]): md5('%s/%s%s.kext' % (KX, k, x)) for n, k in ship.items() for x in ('', '-dbg')}
rows = [l for l in new[M].splitlines() if l.startswith('#') or l.split('  ', 1)[-1] not in ship]
new[M] = '\n'.join([l for l in rows if l.startswith('#')] + sorted([l for l in rows if l.strip() and not l.startswith('#')] +
                   ['%s  %s' % (h, k) for k, h in ship.items()], key=lambda l: l.split('  ', 1)[::-1])) + '\n'
for k, d, old in copies:
    p = os.path.join(T, d)
    if old and md5(p) != old: sys.exit('%s is %s, not the expected %s; nothing changed' % (d, md5(p)[:8], old[:8]))
    if not os.path.isdir(os.path.dirname(p)): sys.exit('no folder for %s; nothing changed' % d)
for f in new:
    if f.endswith('.py'): compile(new[f], f, 'exec')
say = 'would ' if '--check' in F else ''
for f in new:
    print('%sedit %s  %s -> %s' % (say, f, *(hashlib.md5(x[f].encode()).hexdigest() for x in (src, new))))
    if not say: open(os.path.join(T, f) if f != KINDS else f, 'w', encoding='utf-8').write(new[f])
for k, d, _ in copies:
    print('%scopy %s to %s  %s -> %s' % (say, k, d, md5(os.path.join(T, d)) if os.path.isdir(os.path.join(T, d)) else 'new', md5(os.path.join(KX, k))))
    if not say:
        if os.path.isdir(os.path.join(T, d)): shutil.rmtree(os.path.join(T, d))
        shutil.copytree(os.path.join(KX, k), os.path.join(T, d))
