#!/usr/bin/env python3
# 1529v3: ship AudioDxe.efi built from OpenCorePkg 1.0.8 with finer HDA response polling
# (10 us x 5000 instead of 5 ms x 10; the 50 ms timeout and the timeout path are unchanged).
# Usage: patch-audiodxe-1529v3.py [--generator tools/build-unified.py]
# Expects tools/audiodxe-fastpoll/AudioDxe-DEBUG.efi and AudioDxe-RELEASE.efi next to the generator.
# Exit: 0 done / already applied, 2 missing or wrong file, 3 anchor problem, 4 does not compile.
import hashlib, os, py_compile, shutil, sys, tempfile

MARK = '# --- 1529v3 AudioDxe fast poll'
SHA = {'AudioDxe-DEBUG.efi': '2a81820c91296f4a', 'AudioDxe-RELEASE.efi': '66a05696ff773393'}

gen = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'build-unified.py')
if '--generator' in sys.argv:
    gen = sys.argv[sys.argv.index('--generator') + 1]
gen = os.path.abspath(gen)
src_dir = os.path.join(os.path.dirname(gen), 'audiodxe-fastpoll')
for f, pre in SHA.items():
    p = os.path.join(src_dir, f)
    if not os.path.isfile(p):
        sys.exit(print('missing ' + p) or 2)
    if hashlib.sha256(open(p, 'rb').read()).hexdigest()[:16] != pre:
        sys.exit(print('wrong sha256 for ' + p + ' (want ' + pre + ')') or 2)

s = open(gen, encoding='utf-8', newline='').read()
if MARK in s:
    print('already applied')
    sys.exit(0)

HELPER = MARK + '''
FASTPOLL = os.path.join(TOOLS, 'audiodxe-fastpoll')   # AudioDxe 1.0.8, HDA response poll 10 us x 5000 (was 5 ms x 10)
FASTPOLL_SHA = {'DEBUG': '2a81820c91296f4a', 'RELEASE': '66a05696ff773393'}


def fastpoll_audiodxe(build):
    p = os.path.join(FASTPOLL, 'AudioDxe-' + build + '.efi')
    if hashlib.sha256(open(p, 'rb').read()).hexdigest()[:16] != FASTPOLL_SHA[build]:
        sys.exit('AudioDxe fast-poll ' + build + ': sha256 mismatch')
    return p


'''

EDITS = [
    ('\ndef copy_tree(cfg, dst):\n', '\n' + HELPER + 'def copy_tree(cfg, dst):\n'),
    ("        rel = oc_file('OC', 'Drivers', d['Path'])        # apfs_aligned / ExFatDxeLegacy (OCLP 3.0.0) from kexts-modern\n",
     "        rel = oc_file('OC', 'Drivers', d['Path'])        # apfs_aligned / ExFatDxeLegacy (OCLP 3.0.0) from kexts-modern\n"
     "        if d['Path'] == 'AudioDxe.efi':                  # 1529v3: fast-poll build matching OC_BUILD\n"
     "            rel = fastpoll_audiodxe(OC_BUILD)\n"),
    ("            cur, src = os.path.join(ONE, 'EFI', sub, f), os.path.join(OCRELEASE, sub, f)\n",
     "            cur, src = os.path.join(ONE, 'EFI', sub, f), os.path.join(OCRELEASE, sub, f)\n"
     "            if f == 'AudioDxe.efi':\n"
     "                src = fastpoll_audiodxe('RELEASE')\n"),
    ("                cur, src = os.path.join(tree, 'EFI', sub, f), os.path.join(OCRELEASE, sub, f)\n",
     "                cur, src = os.path.join(tree, 'EFI', sub, f), os.path.join(OCRELEASE, sub, f)\n"
     "                if f == 'AudioDxe.efi':\n"
     "                    src = fastpoll_audiodxe('RELEASE')\n"),
]
for old, _ in EDITS:
    n = s.count(old)
    if n != 1:
        sys.exit(print('anchor found %d times (need 1): %r' % (n, old.strip()[:90])) or 3)
for old, new in EDITS:
    s = s.replace(old, new, 1)
if '\nimport hashlib' not in s and 'import hashlib' not in s.split('\ndef ', 1)[0]:
    s = s.replace('\nimport ', '\nimport hashlib\nimport ', 1)

fd, tmp = tempfile.mkstemp(suffix='.py', dir=os.path.dirname(gen))
os.close(fd)
open(tmp, 'w', encoding='utf-8', newline='').write(s)
try:
    py_compile.compile(tmp, doraise=True)
except py_compile.PyCompileError as e:
    os.remove(tmp)
    sys.exit(print('patched generator does not compile: %s' % e) or 4)
bak = gen + '.pre1529v3-audiodxe'
if not os.path.exists(bak):
    shutil.copy2(gen, bak)
shutil.copymode(gen, tmp)
os.replace(tmp, gen)
print('applied: AudioDxe fast-poll (4 edits), backup ' + bak)
