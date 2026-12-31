#!/usr/bin/env python3
"""Write mon_laps_pc.h, the names of the laptops tools/hplenovo builds (26 Nov 2026), for mon_model.c.

usage: mklaps.py <models.json> [<models-more.json> ...] -o mon_laps_pc.h   (tools/hplenovo)

One row per models.json entry: the id (NVRAM acer5920g-model), the display name with the maker in front, and the
header icon family. Ids not in the table still get a name: mon_model.c builds one from the id itself."""
import json, sys

FAM = {'hp': 'MON_FAM_HP', 'lenovo': 'MON_FAM_LENOVO'}
MAKER = {'Asus': 'ASUS'}                                        # how the maker is written in a name
WORD = {'Matebook': 'MateBook', 'Corebook': 'CoreBook', 'thin': 'Thin', 'RAIDER': 'Raider'}


def cstr(s):
    return '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'


def main():
    a = sys.argv[1:]
    out = a[a.index('-o') + 1] if '-o' in a else 'mon_laps_pc.h'
    if '-o' in a:
        del a[a.index('-o'):a.index('-o') + 2]
    models, seen = [], set()
    for p in a:
        for m in json.load(open(p)):
            if m['id'] in seen:
                sys.exit(f'duplicate id {m["id"]}')
            seen.add(m['id']); models.append(m)
    rows = []
    for m in sorted(models, key=lambda m: m['id']):
        mk = MAKER.get(m['maker'], m['maker'])
        nm = ' '.join(WORD.get(w, w) for w in m['name'].split())
        full = nm if nm.lower().startswith(mk.lower() + ' ') else mk + ' ' + nm
        if len(m['id']) > 47:
            sys.exit(f'id too long for MonSysInfo.lap (47): {m["id"]}')
        rows.append(f'\t{{{cstr(m["id"])}, {cstr(full)}, {FAM.get(mk.lower(), "MON_FAM_PC")}}},')
    with open(out, 'w') as f:
        f.write('/* made by mklaps.py from tools/hplenovo/models.json - do not edit */\n')
        f.write('static const struct { const char *id, *name; int fam; } PCLAPS[] = {\n')
        f.write('\n'.join(rows) + '\n};\n')
    print(f'{out}: {len(rows)} models')


main()
