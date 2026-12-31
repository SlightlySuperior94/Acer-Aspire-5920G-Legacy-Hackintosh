#!/usr/bin/env python3
"""checkkext.py obj.o kext.bin ref.dylib

Independent check of mkkext.py's relocation work.
 1. kxld simulation: apply kext.bin's extrel/locrel tables the way xnu-1504 kxld does (x86_64_process_reloc:
    BRANCH/UNSIGNED extern, UNSIGNED sectnum with slide), at a non-zero link address, with fake addresses for
    undefined symbols.
 2. For every relocation of every kept section in the object, compute what the field refers to in the
    simulated image and turn it into a symbolic name (symbol+offset, or the GOT slot's symbol).
 3. Do the same in ref.dylib, linked from the same object by ld64.lld (independent linker), and compare.
Exit status 1 on any mismatch.
"""
import struct, sys, subprocess, bisect
sys.path.insert(0, __import__('os').path.dirname(__file__))
import mkkext as M

def macho_sections(buf):
    ncmds = struct.unpack_from('<I', buf, 16)[0]; off = 32; secs = []; segs = []; symtab = dys = None
    for _ in range(ncmds):
        cmd, size = struct.unpack_from('<II', buf, off)
        if cmd == M.LC_SEGMENT_64:
            name = buf[off + 8:off + 24].rstrip(b'\0').decode()
            vmaddr, vmsize, fileoff, filesize = struct.unpack_from('<QQQQ', buf, off + 24)
            segs.append((name, vmaddr, vmsize, fileoff, filesize))
            n = struct.unpack_from('<I', buf, off + 64)[0]
            for i in range(n):
                so = off + 72 + 80 * i
                sn = buf[so:so + 16].rstrip(b'\0').decode(); sg = buf[so + 16:so + 32].rstrip(b'\0').decode()
                addr, size2, offset, al, reloff, nrel, flags, r1, r2 = struct.unpack_from('<QQIIIIIII', buf, so + 32)
                secs.append(dict(seg=sg, name=sn, addr=addr, size=size2, offset=offset, flags=flags, r1=r1, r2=r2))
        elif cmd == M.LC_SYMTAB:
            symtab = struct.unpack_from('<IIII', buf, off + 8)
        elif cmd == M.LC_DYSYMTAB:
            dys = struct.unpack_from('<18I', buf, off + 8)
        off += size
    return secs, segs, symtab, dys

def read_syms(buf, symtab):
    symoff, nsyms, stroff, _ = symtab; out = []
    for i in range(nsyms):
        strx, t, s, d, v = struct.unpack_from('<IBBHQ', buf, symoff + 16 * i)
        end = buf.index(b'\0', stroff + strx)
        out.append((buf[stroff + strx:end].decode(), t, s, v))
    return out

class Img:
    def __init__(self, mem, base, syms_defined, sections, extra=None):
        self.mem = mem; self.base = base
        self.defs = sorted((v, n) for n, v in syms_defined)
        self.addrs = [v for v, _ in self.defs]
        self.sections = sections
        self.extra = extra or {}      # address -> name (GOT slots, stubs)
    def r64(self, a): return struct.unpack_from('<Q', self.mem, a - self.base)[0]
    def r32(self, a): return struct.unpack_from('<i', self.mem, a - self.base)[0]
    def name(self, a):
        if a in self.extra: return self.extra[a]
        i = bisect.bisect_right(self.addrs, a) - 1
        if i < 0: return 'abs:0x%x' % a
        v, n = self.defs[i]
        sec = next((s for s in self.sections if s['addr'] + self.base <= v < s['addr'] + self.base + max(s['size'], 1)), None)   # 10 Dec: a symbol at the very start of a section that follows another one without padding was put in the one before
        tsec = next((s for s in self.sections if s['addr'] + self.base <= a < s['addr'] + self.base + max(s['size'], 1)), None)
        if (sec is None or tsec is not sec) and tsec is not None and tsec['name'] in ('__cstring', '__const', '__data', '__common', '__mod_init_func'):
            return 'sect:%s+0x%x' % (tsec['name'], a - tsec['addr'] - self.base)
        if sec and not (sec['addr'] + self.base <= a <= sec['addr'] + self.base + sec['size']):
            return 'abs:0x%x' % a
        return n if a == v else '%s+0x%x' % (n, a - v)

def simulate_kxld(path, base, undef_addr):
    buf = bytearray(open(path, 'rb').read())
    secs, segs, symtab, dys = macho_sections(buf)
    syms = read_syms(buf, symtab)
    # memory image of __TEXT + __DATA at link address base (vmaddr 0 -> base)
    vmend = max(v + s for n, v, s, fo, fs in segs if n != '__LINKEDIT')
    mem = bytearray(vmend)
    for n, v, s, fo, fs in segs:
        if n == '__LINKEDIT': continue
        mem[v:v + fs] = buf[fo:fo + fs]
    symaddr = []
    for n, t, s, v in syms:
        symaddr.append(v + base if (t & M.N_TYPE) == M.N_SECT else undef_addr[n])
    extreloff, nextrel, locreloff, nlocrel = dys[14], dys[15], dys[16], dys[17]
    def relocs(off, n):
        for i in range(n):
            a, info = struct.unpack_from('<iI', buf, off + 8 * i)
            yield M.decode_reloc(a, info)
    for a, sn, pc, ln, ex, ty in relocs(extreloff, nextrel):
        assert ex
        P = base + a
        if ty == M.BRANCH:
            assert pc and ln == 2
            d = struct.unpack_from('<i', mem, a)[0] + symaddr[sn] - (P + 4)
            struct.pack_into('<i', mem, a, d)
        elif ty == M.UNSIGNED:
            assert not pc and ln == 3
            struct.pack_into('<Q', mem, a, (struct.unpack_from('<Q', mem, a)[0] + symaddr[sn]) & (2**64 - 1))
        else:
            raise SystemExit('unexpected extrel type %d' % ty)
    for a, sn, pc, ln, ex, ty in relocs(locreloff, nlocrel):
        assert not ex and ty == M.UNSIGNED and ln == 3 and 1 <= sn <= len(secs)
        struct.pack_into('<Q', mem, a, struct.unpack_from('<Q', mem, a)[0] + base)   # slide = base
    defined = [(n, v + base) for n, t, s, v in syms if (t & M.N_TYPE) == M.N_SECT]
    extra = {}
    for s in secs:
        if s['name'] == '__got':
            for i in range(s['size'] // 8):
                extra[base + s['addr'] + 8 * i] = 'GOT(' + Img(mem, base, defined + list(undef_addr.items()), secs).name(
                    struct.unpack_from('<Q', mem, s['addr'] + 8 * i)[0]) + ')'
    names = defined + [(n, v) for n, v in undef_addr.items()]
    return Img(mem, base, names, secs, extra), dict(defined), secs

def load_lld(path, undef_addr):
    buf = open(path, 'rb').read()
    secs, segs, symtab, dys = macho_sections(buf)
    syms = read_syms(buf, symtab)
    vmend = max(v + s for n, v, s, fo, fs in segs if n != '__LINKEDIT')
    mem = bytearray(vmend)
    for n, v, s, fo, fs in segs:
        if n in ('__LINKEDIT', '__PAGEZERO'): continue
        mem[v:v + fs] = buf[fo:fo + fs]
    defined = [(n, v) for n, t, s, v in syms if (t & M.N_TYPE) == M.N_SECT]
    extra = {}
    indoff, nind = dys[12], dys[13]
    ind = [struct.unpack_from('<I', buf, indoff + 4 * i)[0] for i in range(nind)]
    for s in secs:
        st = s['flags'] & 0xFF
        if st in (6, 7):          # non-lazy / lazy symbol pointers
            for i in range(s['size'] // 8):
                si = ind[s['r1'] + i]
                nm = syms[si][0] if si < len(syms) else 'LOCAL'
                extra[s['addr'] + 8 * i] = 'GOT(' + nm + ')'
        elif st == 8:             # stubs
            for i in range(s['size'] // s['r2']):
                si = ind[s['r1'] + i]
                extra[s['addr'] + s['r2'] * i] = syms[si][0]
    return Img(mem, 0, defined, secs, extra), dict(defined), secs

def main(objp, kextp, refp):
    obj = open(objp, 'rb').read()
    osects, osyms = M.parse_object(obj)
    undef = sorted({s['name'] for s in osyms if (s['type'] & M.N_TYPE) == M.N_UNDF and not s['type'] & M.N_STAB})
    undef_addr = {n: 0xffffff8000100000 + 0x40 * i for i, n in enumerate(undef)}
    K, kdef, ksecs = simulate_kxld(kextp, 0xffffff7f80a00000, undef_addr)
    L, ldef, lsecs = load_lld(refp, {})
    # anchor: every relocation location belongs to a defined symbol in the object; find its address in K and L
    anchors = sorted(((s['value'], s['name'], s['sect']) for s in osyms
                      if (s['type'] & M.N_TYPE) == M.N_SECT and not s['type'] & M.N_STAB), key=lambda x: x[0])
    for sec in osects:
        anchors.append((sec.addr, 'sect:' + sec.sectname, sec.index))
        ks = next((x for x in ksecs if x['name'] == sec.sectname and x['seg'] == sec.segname), None)
        ls = next((x for x in lsecs if x['name'] == sec.sectname and x['seg'] == sec.segname), None)
        if ks: kdef['sect:' + sec.sectname] = ks['addr'] + K.base
        if ls: ldef['sect:' + sec.sectname] = ls['addr']
    anchors.sort(key=lambda x: (x[0], x[1].startswith('sect:')))
    bad = n = 0
    for sec in osects:
        if (sec.segname, sec.sectname) in (('__LD', '__compact_unwind'), ('__TEXT', '__eh_frame')): continue
        rel = sec.relocs; i = 0
        while i < len(rel):
            a, sn, pc, ln, ex, ty = M.decode_reloc(*rel[i])
            Pobj = sec.addr + a
            cand = [x for x in anchors if x[2] == sec.index and x[0] <= Pobj]
            cand.sort(key=lambda x: (x[0], not x[1].startswith('sect:')))
            if not cand: raise SystemExit('no anchor for %s+0x%x' % (sec.sectname, a))
            av, an, _ = cand[-1]
            if an not in kdef or an not in ldef:
                i += 1; continue
            PK = kdef[an] + (Pobj - av); PL = ldef[an] + (Pobj - av)
            if ty == M.SUBTRACTOR:
                i += 2; continue
            if ln == 3:
                tk = K.name(K.r64(PK)); tl = L.name(L.r64(PL)) if L.r64(PL) else None
                if tl is None:      # lld leaves bound pointers zero; name comes from the object symbol
                    tl = osyms[sn]['name'] if ex else '?'
                    tk2 = tk
                    tk = tk.split('+')[0]
                    ok = tk == tl
                else:
                    ok = tk == tl
            else:
                k = {M.SIGNED_1: 1, M.SIGNED_2: 2, M.SIGNED_4: 4}.get(ty, 0)
                tk = K.name(PK + 4 + k + K.r32(PK))
                tl = L.name(PL + 4 + k + L.r32(PL))
                norm = lambda x: x[4:-1] if x.startswith('GOT(') else x
                ok = tk == tl or norm(tk) == norm(tl)
            n += 1
            if not ok:
                bad += 1
                if bad <= 20: print('MISMATCH %s+0x%x type %d: kext -> %s, lld -> %s' % (an, Pobj - av, ty, tk, tl))
            i += 1
    print('checked %d relocations, %d mismatches' % (n, bad))
    sys.exit(1 if bad else 0)

if __name__ == '__main__':
    main(*sys.argv[1:4])
