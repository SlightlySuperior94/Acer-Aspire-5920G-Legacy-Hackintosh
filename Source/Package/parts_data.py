"""sources.tsv, pictures.txt for Missing Parts: parts_data.py OUT DOWNLOADED-ZIPS OCBINARYDATA-CLONE"""
import sys, os, json, hashlib, subprocess
out, dl, ocbd = sys.argv[1:4]; OCLP = '5ef1676043139a0c2962d9cf96f5e49da8b2ff95'; OCB = '0da9bd63a631908d7986b184f442bc44802a3169'
F = json.load(open(out + '.json'))['fetch']; sha = lambda b: hashlib.sha256(b).hexdigest(); L = ['# kind\tname\tsha-256\taddress']
for n, p in sorted(F.items()):
    L.append('\t'.join(('kext', n + '.kext', sha(open(os.path.join(dl, os.path.basename(p)), 'rb').read()), 'https://raw.githubusercontent.com/dortania/OpenCore-Legacy-Patcher/%s/payloads/Kexts/%s' % (OCLP, p))))
git = lambda *a: subprocess.run(['git', '-C', ocbd, *a], capture_output=True, check=True).stdout
for n in ('HfsPlusLegacy.efi', 'apfs_aligned.efi', 'ExFatDxeLegacy.efi'): L.append('\t'.join(('efi', n, sha(git('show', OCB + ':Drivers/' + n)), 'https://raw.githubusercontent.com/acidanthera/OcBinaryData/%s/Drivers/%s' % (OCB, n))))
L.append('\t'.join(('pictures', 'OcBinaryData', '-', 'https://github.com/acidanthera/OcBinaryData/archive/%s.zip' % OCB)))
open(os.path.join(out, 'Missing Parts/sources.tsv'), 'w').write('\n'.join(L) + '\n')
P = ['# the start-up picker pictures, letters and sounds of acidanthera/OcBinaryData, each checked against these sums']
for f in git('ls-tree', '-r', '--name-only', OCB, 'Resources').decode().splitlines():
    r = f[len('Resources/'):]
    if r.startswith('Audio/') and '_en_' not in r and not r.endswith(('Boot.mp3', 'Beep.mp3', 'Click.mp3')): continue
    P.append(sha(git('show', OCB + ':' + f)) + ' ' + r)
open(os.path.join(out, 'Missing Parts/pictures.txt'), 'w').write('\n'.join(P) + '\n'); print(len(L)-1, 'sources', len(P)-1, 'pictures')
