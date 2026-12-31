#!/usr/bin/env python3
"""setupmap.py CHIP-COPY [FOLDER]   lists every BIOS setup option in a UEFI BIOS, the hidden ones too.

CHIP-COPY: flash-spi.bin, bios-chip.bin or rom-top4m.bin from a LaptopDump folder (hii.bin works too, without what is set now).
A vars folder beside it is read as well. FOLDER: where setup-map.txt and setup-map.csv go (default: beside the chip copy).
It only reads that file, nothing on the laptop. Python 3.6 or later, nothing else needed.
For each option: its variable and place in it, its choices, the default, and what is set now when the chip copy holds that variable.
Passwords and typed-in texts are never printed. With --roms the video BIOS and the other option ROMs are written out too.
"""
import csv, lzma, os, re, struct, sys, uuid

GUIDS = {'a04a27f4-df00-4d42-b552-39511302113d': 'Insyde Setup', 'ec87d643-eba4-4bb5-a1e5-3f3e36b20da9': 'AMI / Intel Setup'}
G_LZMA, G_LZMA86 = 'ee4e5898-3914-4259-9d6e-dc7bd79403cf', 'd42ae6bd-1352-4bfb-909a-ca72a6eae889'
G_TIANO, G_NVFV = 'a31280ad-481e-41b6-95e8-127f4c984779', 'fff12b8d-7696-4c8b-a985-2747075b4f50'
LIMIT = 256 << 20                                   # no unpacked part is larger than this
notes = []


def guid(b, o=0):
    return str(uuid.UUID(bytes_le=bytes(b[o:o + 16])))


def u16(b, o): return struct.unpack_from('<H', b, o)[0]
def u24(b, o): return b[o] | b[o + 1] << 8 | b[o + 2] << 16
def u32(b, o): return struct.unpack_from('<I', b, o)[0]
def u64(b, o): return struct.unpack_from('<Q', b, o)[0]


# ---- unpacking ------------------------------------------------------------------------------------------------------
def unlzma(d, x86=False):
    if len(d) < 14 or d[0] >= 225:
        return None
    size, dic = u64(d, 5), u32(d, 1)
    if not 0 < size <= LIMIT:
        return None
    p = d[0]
    f = [{'id': lzma.FILTER_LZMA1, 'dict_size': max(4096, min(dic, LIMIT)), 'lc': p % 9, 'lp': p // 9 % 5, 'pb': p // 45}]
    try:
        out = lzma.LZMADecompressor(lzma.FORMAT_RAW, filters=f).decompress(bytes(d[13:]), size)
    except (lzma.LZMAError, ValueError, MemoryError):
        return None
    if len(out) != size:
        return None
    return unx86(out) if x86 else out


def unx86(d):
    """the x86 branch filter of the LZMA SDK (x86_Convert, decoding)"""
    b, n, i, mask, last = bytearray(d), len(d), 0, 0, -1
    ok, bit = (1, 1, 1, 0, 1, 0, 0, 0), (0, 1, 2, 2, 3, 3, 3, 3)
    while i + 5 <= n:
        a, c = b.find(b'\xe8', i), b.find(b'\xe9', i)
        i = min(x for x in (a, c, n) if x >= 0)
        if i + 5 > n:
            break
        gap = i - last
        if gap > 3:
            mask = 0
        else:
            mask = (mask << (gap - 1)) & 7
            if mask:
                t = b[i + 4 - bit[mask]]
                if not ok[mask] or t in (0, 255):
                    last, mask, i = i, (mask << 1 & 7) | 1, i + 1
                    continue
        last = i
        if b[i + 4] in (0, 255):
            s = u32(b, i + 1)
            while True:
                v = (s - (i + 5)) & 0xFFFFFFFF
                if not mask:
                    break
                sh = bit[mask] * 8
                if (v >> (24 - sh)) & 255 not in (0, 255):
                    break
                s = v ^ ((1 << (32 - sh)) - 1)
            struct.pack_into('<I', b, i + 1, (v & 0x1FFFFFF) | (0xFE000000 if v & 0x1000000 else 0))
            b[i + 4] = 0 if not v & 0x1000000 else 255
            i, mask = i + 5, 0
        else:
            mask, i = (mask << 1 & 7) | 1, i + 1
    return bytes(b)


def huff(lens, bits):
    """canonical Huffman code as a table with `bits` index bits: entry = (symbol, length)"""
    cnt = [0] * 17
    for x in lens:
        cnt[x] += 1
    code, start = 0, [0] * 18
    for i in range(1, 17):
        start[i] = code
        code = code + cnt[i] << 1
    if code != 1 << 17:
        raise ValueError('code table')
    tab = {}
    for s, x in enumerate(lens):
        if x:
            tab[x, start[x]] = s
            start[x] += 1
    flat, slow = [None] * (1 << bits), {}
    for (x, c), s in tab.items():
        if x <= bits:
            for k in range(c << bits - x, c + 1 << bits - x):
                flat[k] = (s, x)
        else:
            slow[x, c] = s
    return flat, slow, bits


def untiano(d, pbit):
    """EFI 1.1 (pbit 4) and Tiano (pbit 5) compression"""
    if len(d) < 8:
        return None
    csize, size = u32(d, 0), u32(d, 4)
    if not 0 < size <= LIMIT or csize < 1 or csize + 8 > len(d):
        return None
    v = int.from_bytes(bytes(d[8:8 + csize]) + bytes(8), 'big') if csize < 1 << 12 else None
    src = bytes(d[8:8 + csize]) + bytes(16)
    end, pos, out = (csize + 8) * 8, 0, bytearray()

    def peek(n):
        o = pos >> 3
        return int.from_bytes(src[o:o + 4], 'big') >> 32 - (pos & 7) - n & (1 << n) - 1

    def sym(t):
        nonlocal pos
        flat, slow, bits = t
        e = flat[peek(bits)]
        if e:
            pos += e[1]
            return e[0]
        for x in range(bits + 1, 17):
            s = slow.get((x, peek(x)))
            if s is not None:
                pos += x
                return s
        raise ValueError('code')

    def get(n):
        nonlocal pos
        r = peek(n) if n else 0
        pos += n
        return r

    def ptlen(nn, nbit, special):
        n = get(nbit)
        if not n:
            c = get(nbit)
            return [(c, 0)], {}, 0
        ln = []
        while len(ln) < n:
            c = get(3)
            if c == 7:
                while get(1):
                    c += 1
            ln.append(c)
            if len(ln) == special:
                ln += [0] * get(2)
        if len(ln) > nn or max(ln) > 16:
            raise ValueError('lengths')
        return huff(ln, 8)

    try:
        block = 0
        while len(out) < size:
            if pos > end:
                return None
            if not block:
                block = get(16) or 65536
                t = ptlen(19, 5, 3)
                n = get(9)
                if not n:
                    c = get(9)
                    ct = [(c, 0)], {}, 0
                else:
                    ln = []
                    while len(ln) < n:
                        c = sym(t)
                        if c <= 2:
                            ln += [0] * (1 if c == 0 else get(4) + 3 if c == 1 else get(9) + 20)
                        else:
                            ln.append(c - 2)
                    if len(ln) > 510:
                        return None
                    ct = huff(ln, 12)
                pt = ptlen((1 << pbit) - 1, pbit, -1)
            block -= 1
            c = sym(ct)
            if c < 256:
                out.append(c)
                continue
            p = sym(pt)
            if p > 1:
                p = (1 << p - 1) + get(p - 1)
            p += 1
            n = c - 253
            if p > len(out):
                return None
            for _ in range(n):
                out.append(out[-p])
        return bytes(out[:size])
    except (ValueError, IndexError, TypeError):
        return None


# ---- firmware volumes, files, sections ------------------------------------------------------------------------------
class Blob:
    """one program or raw part of the BIOS: what the option lists are searched in"""
    def __init__(self, name, gid, data):
        self.name, self.gid, self.data = name, gid, data


blobs, volumes, seen = [], [], set()


def volume_at(d, o):
    """length and header length of a firmware volume whose _FVH is at o + 40"""
    if o < 0 or o + 72 > len(d):
        return None
    n, h = u64(d, o + 32), u16(d, o + 48)
    if h < 72 or h & 1 or n < h or o + h > len(d) or sum(struct.unpack_from('<%dH' % (h // 2), d, o)) & 0xFFFF:
        return None
    return min(n, len(d) - o), h


def scan(d, depth=0, where=''):
    """every firmware volume in d, wherever it starts"""
    i, end, found = 0, 0, 0
    while True:
        i = d.find(b'_FVH', i)
        if i < 0:
            return found
        o = i - 40
        v = volume_at(d, o)
        if v and o >= end:
            volume(d[o:o + v[0]], v[1], depth, where or '%06x' % o)
            end, i, found = o + v[0], max(i + 4, o + v[0]), found + 1
        else:
            i += 4


def volume(d, h, depth, where):
    key = hash(bytes(d))
    if key in seen or depth > 12:
        return
    seen.add(key)
    volumes.append((where, guid(d, 16), len(d), depth))
    big = guid(d, 16) == '5473c07a-3dcb-4dca-bd6f-1e9689e7349a'
    ext, o = u16(d, 52), h
    if ext and h <= ext < len(d) - 20:
        o = ext + u32(d, ext + 16)
    o = o + 7 & ~7
    while o + 24 <= len(d):
        if d[o:o + 24] == b'\xff' * 24 or d[o:o + 24] == bytes(24):
            break
        n, hs, typ = u24(d, o + 20), 24, d[o + 18]
        if big and d[o + 19] & 1 and o + 32 <= len(d):
            n, hs = u64(d, o + 24), 32
        if sum(d[o:o + 23]) - d[o + 17] & 255 or n < hs or o + n > len(d):
            break                                            # not a file system, or its free end
        if typ != 0xF0:
            ffs(d[o + hs:o + n], typ, guid(d, o), depth)
        o = o + n + 7 & ~7


def ffs(d, typ, gid, depth):
    got = []
    if typ == 1 or not sections(d, gid, depth, got):
        raw_part(d, gid, depth, got)
    name = next((s.decode('utf-16-le', 'replace').split('\0')[0] for t, s in got if t == 0x15), '')
    for t, s in got:
        if t != 0x15 and len(s) > 16:
            blobs.append(Blob(name, gid, s))


def raw_part(s, gid, depth, got):
    if not scan(s, depth + 1, gid[:8]):                      # a volume's own files are listed instead of the volume
        got.append((0x19, s))


def sections(d, gid, depth, got):
    o, any_ = 0, False
    while o + 4 <= len(d):
        n, t, h = u24(d, o), d[o + 3], 4
        if n == 0xFFFFFF and o + 8 <= len(d):
            n, h = u32(d, o + 4), 8
        if n < h or o + n > len(d) or not (1 <= t <= 0x1C or 0x50 <= t <= 0x5F):
            return any_
        s, any_ = d[o + h:o + n], True
        if t == 1 and len(s) > 5:
            packed(s[5:], s[4], u32(s, 0), gid, depth, got)
        elif t == 2 and len(s) > 20:
            g, at = guid(s), u16(s, 16) - h
            body = s[at:] if 0 <= at < len(s) else s[20:]
            if g in (G_LZMA, G_LZMA86):
                inner(unlzma(body, g == G_LZMA86), gid, depth, got)
            elif g == G_TIANO:
                packed(body, 1, 0, gid, depth, got)
            else:
                inner(body, gid, depth, got)
        elif t == 0x17:
            scan(s, depth + 1, gid[:8])
        elif t == 0x18 and len(s) > 16:
            raw_part(s[16:], gid, depth, got)
        elif t == 0x19:
            raw_part(s, gid, depth, got)
        elif t in (0x10, 0x11, 0x12, 0x15):
            got.append((t, s))
        o = o + n + 3 & ~3
    return any_


def packed(s, kind, size, gid, depth, got):
    if kind == 0:
        return inner(s, gid, depth, got)
    tries = [lambda: untiano(s, 4), lambda: untiano(s, 5), lambda: unlzma(s), lambda: unlzma(s[4:])]
    if kind == 2:
        tries = tries[2:] + tries[:2]
    bad = None
    for f in tries:
        r = f()
        if r is None or size and len(r) != size:
            continue
        if whole(r):
            return inner(r, gid, depth, got)
        bad = bad or r
    if bad is None:
        notes.append('File %s holds a packed part that could not be unpacked.' % gid)
    else:
        inner(bad, gid, depth, got)


def whole(d):
    """do the sections in d follow each other to its end?"""
    o = 0
    while o + 4 <= len(d):
        n = u24(d, o)
        if n == 0xFFFFFF and o + 8 <= len(d):
            n = u32(d, o + 4)
        if n < 4 or o + n > len(d) or not (1 <= d[o + 3] <= 0x1C or 0x50 <= d[o + 3] <= 0x5F):
            return False
        o = o + n + 3 & ~3
    return True


def inner(s, gid, depth, got):
    if s is None:
        notes.append('File %s holds a packed part that could not be unpacked.' % gid)
    elif depth < 12 and not sections(s, gid, depth + 1, got):
        raw_part(s, gid, depth, got)


# ---- texts ----------------------------------------------------------------------------------------------------------
def strings(d):
    """every UEFI text package in d: [offset, end, language, {number: text}]"""
    out, i = [], 0
    while True:
        i = d.find(b'\x04', i)
        if i < 0:
            return out
        p, i = i - 3, i + 1
        if p < 0 or p + 52 > len(d):
            continue
        n, h = u24(d, p), u32(d, p + 4)
        if n < 52 or p + n > len(d) or not 47 <= h <= 200 or h != u32(d, p + 8):
            continue
        lang = bytes(d[p + 46:p + h]).split(b'\0')[0]
        if not lang or not all(48 <= c < 123 or c == 45 for c in lang):
            continue
        t = blocks(d, p + h, p + n)
        if t:
            out.append([p, p + n, lang.decode(), t])
            i = p + n
    return out


def blocks(d, o, end):
    t, n = {}, 1

    def ucs(o):
        e = o
        while e + 2 <= end and d[e:e + 2] != b'\0\0':
            e += 2
        return bytes(d[o:e]).decode('utf-16-le', 'replace'), e + 2

    def asc(o):
        e = d.find(b'\0', o, end)
        e = end if e < 0 else e
        return bytes(d[o:e]).decode('latin-1'), e + 1

    while o < end:
        b, o = d[o], o + 1
        try:
            if b == 0:
                return t
            if b in (0x10, 0x11, 0x14, 0x15):                 # one text (with a font number)
                o += b & 1
                t[n], o = (ucs if b & 4 else asc)(o)
                n += 1
            elif b in (0x12, 0x13, 0x16, 0x17):               # several texts
                o += b & 1
                c, o = u16(d, o), o + 2
                for _ in range(c):
                    t[n], o = (ucs if b & 4 else asc)(o)
                    n += 1
            elif b == 0x20:
                t[n] = t.get(u16(d, o), '')
                n, o = n + 1, o + 2
            elif b == 0x21:
                n, o = n + u16(d, o), o + 2
            elif b == 0x22:
                n, o = n + d[o], o + 1
            elif b == 0x30:
                o += 1 + d[o + 1]
            elif b == 0x31:
                o += 1 + u16(d, o + 1)
            elif b == 0x32:
                o += 1 + u32(d, o + 1)
            else:
                return t
        except (IndexError, struct.error):
            return t
    return t


def strings_fw(d):
    """the same for the older (Framework) text packages, which laptops of 2008 to 2012 have"""
    out, i = [], 0
    while True:
        i = d.find(b'\x02\0', i)
        if i < 0:
            return out
        p, i = i - 4, i + 1
        if p < 0 or p + 26 > len(d):
            continue
        n, lang, count = u32(d, p), u32(d, p + 6), u32(d, p + 14)
        if not 30 < n <= len(d) - p or not 0 < count < 65536 or lang < 22 + 4 * count or lang + 8 > n:
            continue
        o = [u32(d, p + 22 + 4 * k) for k in range(count)]
        if max(o) >= n or min(o) < 22 + 4 * count:
            continue
        name = bytes(d[p + lang:p + lang + 6]).decode('utf-16-le', 'replace')
        if len(name) != 3 or not name.isalpha():
            continue
        t = {}
        for k, x in enumerate(o):
            e = x = p + x
            while e + 2 <= p + n and d[e:e + 2] != b'\0\0':
                e += 2
            t[k] = bytes(d[x:e]).decode('utf-16-le', 'replace')
        out.append([p, p + n, name, t])
        i = p + n


# ---- the option lists (IFR) -----------------------------------------------------------------------------------------
QUESTION = {5: 'choice', 6: 'on/off', 7: 'number', 8: 'password', 0x0C: 'action', 0x0F: 'link', 0x1A: 'date', 0x1B: 'time', 0x1C: 'text', 0x23: 'order'}
SIZE = (1, 2, 4, 8)
BINARY = {0x15: 'and', 0x16: 'or', 0x2F: '==', 0x30: '!=', 0x31: '>', 0x32: '>=', 0x33: '<', 0x34: '<=', 0x35: '&', 0x36: '|', 0x37: '<<',
          0x38: '>>', 0x39: '+', 0x3A: '-', 0x3B: '*', 0x3C: '/', 0x3D: '%', 0x4E: 'cat', 0x4B: 'match'}


def opcodes(d, p, end):
    """(offset, opcode, length, scope) up to the end of the form set; None if it isn't one"""
    out, depth = [], 0
    while p + 2 <= end:
        n = d[p + 1] & 127
        if n < 2 or p + n > end or d[p] > 0x64:
            return None
        out.append((p, d[p], n, d[p + 1] >> 7))
        depth += (d[p + 1] >> 7) - (d[p] == 0x29)
        p += n
        if depth <= 0:
            return out if depth == 0 and len(out) > 2 else None
    return None


def formsets(d):
    """every form set in d: [offset, end, opcodes]"""
    out, i = [], 0
    while True:
        i = d.find(b'\x0e', i)
        if i < 0:
            return out
        n = d[i + 1] if i + 1 < len(d) else 0
        if n & 128 and 22 <= n & 127 <= 24 + 48 and i >= 4 and d[i - 1] == 2 and u24(d, i - 4) >= 28 and i - 4 + u24(d, i - 4) <= len(d):
            ops = opcodes(d, i, i - 4 + u24(d, i - 4))
            if ops:
                out.append([i - 4, ops[-1][0] + 2, ops])
                i = out[-1][1]
                continue
        i += 1


class Q:
    pass


def value(d, o, t):
    """a value of IFR type t"""
    if t < 4:
        return int.from_bytes(d[o:o + SIZE[t]], 'little')
    if t == 4:
        return d[o]
    return None


def parse(d, ops):
    """the questions of one form set, with the conditions around each"""
    fs = Q()
    p = ops[0][0]
    fs.gid, fs.title, fs.stores, fs.forms, fs.qs, fs.defaults = guid(d, p + 2), u16(d, p + 18), {}, {}, [], {}
    scopes, form, q, cond = [], None, None, None              # scopes: what each open scope is
    stack = []

    def close_cond():
        nonlocal cond
        if cond is not None:
            for s in reversed(scopes):
                if s[0] == 'if' and s[2] is None:
                    s[2] = stack[-1] if stack else '?'
                    break
            cond = None

    for p, op, n, sc in ops[1:]:
        b, kind = d[p:p + n], None
        if op == 0x29:
            if scopes:
                k = scopes.pop()
                if k[0] == 'if' and k[2] is None:
                    cond = None
                if k[0] == 'q':
                    q = None
                if k[0] == 'form':
                    form = None
            continue
        # expressions
        e = None
        if op in (0x12, 0x13) and n >= 6:
            e = '[%x] == %s' % (u16(b, 2), '[%x]' % u16(b, 4) if op == 0x13 else '%Xh' % u16(b, 4))
        elif op == 0x14 and n >= 6:
            e = '[%x] in {%s}' % (u16(b, 2), ' '.join('%Xh' % u16(b, k) for k in range(6, min(n - 1, 6 + 2 * u16(b, 4)), 2)))
        elif op in (0x46, 0x47):
            e = 'always' if op == 0x46 else 'never'
        elif op in (0x42, 0x43, 0x44, 0x45):
            e = '%Xh' % int.from_bytes(b[2:], 'little')
        elif op in (0x52, 0x53, 0x54, 0x55):
            e = {0x52: '0', 0x53: '1', 0x54: 'FFh', 0x55: 'undefined'}[op]
        elif op == 0x40 and n >= 4:
            e = '[%x]' % u16(b, 2)
        elif op in (0x58, 0x3F, 0x60, 0x28, 0x4D, 0x41, 0x2B, 0x51):
            e = 'this' if op == 0x58 else 'secure state' if op == 0x60 else 'rule' if op == 0x3F else 'value %02X' % op
        elif op == 0x17:
            e = 'not (%s)' % (stack.pop() if stack else '?')
        elif op in BINARY:
            r = stack.pop() if stack else '?'
            e = '(%s %s %s)' % (stack.pop() if stack else '?', BINARY[op], r)
        elif op in (0x48, 0x49, 0x4A, 0x4C, 0x4F, 0x50, 0x56, 0x57, 0x59, 0x5E, 0x3E, 0x2A, 0x2C, 0x64, 0x20, 0x21, 0x22, 0x35, 0x36):
            e = 'f%02X(%s)' % (op, stack.pop() if stack else '')
        if e is not None:
            stack.append(e)
            if sc:
                scopes.append(['expr'])
            continue
        close_cond()
        if op in (0x0A, 0x19, 0x1E, 0x11, 0x10):
            kind = {0x0A: 'hidden', 0x19: 'greyed out', 0x1E: 'off', 0x11: 'warning', 0x10: 'refused'}[op]
            stack.clear()
            cond = True
            if sc:
                scopes.append(['if', kind, None])
            continue
        if op == 0x24 and n >= 22:
            fs.stores[u16(b, 18)] = (bytes(b[22:]).split(b'\0')[0].decode('latin-1'), guid(b, 2), u16(b, 20))
        elif op == 0x26 and n >= 22:
            fs.stores[u16(b, 2)] = (bytes(b[26:]).split(b'\0')[0].decode('latin-1') if n > 26 else '(by name)', guid(b, 4), u16(b, 24) if n >= 26 else 0)
        elif op == 0x25 and n >= 20:
            fs.stores[u16(b, 2)] = ('(name = value)', guid(b, 4), 0)
        elif op == 0x5C and n >= 6:
            fs.defaults[u16(b, 4)] = u16(b, 2)
        elif op in (0x01, 0x5D) and n >= 4:
            form = u16(b, 2)
            fs.forms[form] = u16(b, 4) if op == 1 and n >= 6 else 0
            kind = 'form'
        elif op in QUESTION and n >= 13:
            q = Q()
            q.kind, q.prompt, q.help, q.id, q.store, q.off, q.form, q.flags = QUESTION[op], u16(b, 2), u16(b, 4), u16(b, 6), u16(b, 8), u16(b, 10), form, b[12]
            q.conds = [(s[1], s[2] or '?') for s in scopes if s[0] == 'if' and s[1] in ('hidden', 'greyed out', 'off')]
            q.choices, q.defs, q.width, q.range, q.at = [], {}, 0, None, p
            if op == 6:
                q.width = 1
                f = b[13] if n > 13 else 0
                if f & 1:
                    q.defs[0] = 1
                if f & 2:
                    q.defs[1] = 1
            elif op in (5, 7) and n >= 17:
                q.width = SIZE[b[13] & 3]
                w = q.width
                if n >= 14 + 3 * w:
                    q.range = tuple(int.from_bytes(b[14 + k * w:14 + k * w + w], 'little') for k in range(3))
                if op == 5:
                    q.range = None
            elif op == 0x23 and n >= 15:
                q.width = b[13]
            elif op == 0x0F:
                q.to = u16(b, 13) if n >= 15 else 0
            fs.qs.append(q)
            kind = 'q'
        elif op == 9 and q is not None and n >= 6:
            t = b[5]
            hid = [s for s in scopes if s[0] == 'if' and s[1] == 'hidden' and s[2] and ['q', q] in [x[:2] for x in scopes[:scopes.index(s)]]]
            v = value(b, 6, t)
            if v is None:
                v = int.from_bytes(b[6:], 'little')
            q.choices.append((v, u16(b, 2), bool(hid)))
            if b[4] & 0x10:
                q.defs[0] = v
            if b[4] & 0x20:
                q.defs[1] = v
        elif op == 0x5B and q is not None and n >= 5:
            v = value(b, 5, b[4]) if n > 5 else None
            if v is not None:
                q.defs[u16(b, 2)] = v
        if sc:
            scopes.append(['q', q] if kind == 'q' else ['form'] if kind == 'form' else ['other'])
        elif kind == 'q':
            q = None if op != 5 else q
    return fs


def formsets_fw(d):
    """every form set of the older (Framework) kind: [offset, end, opcodes]"""
    out, i = [], 0
    while True:
        i = d.find(b'\x03\0\x0e\x24', i)
        if i < 0:
            return out
        p, i = i - 4, i + 1
        if p < 0 or not 44 <= u32(d, p) <= len(d) - p:
            continue
        end, o, ops = p + u32(d, p), p + 6, []
        while o + 2 <= end and d[o + 1] >= 2 and o + d[o + 1] <= end:
            ops.append((o, d[o], d[o + 1], 0))
            o += d[o + 1]
            if ops[-1][1] == 0x0D:
                break
        if ops[-1][1] == 0x0D:
            out.append([p, end, ops])
            i = end


def parse_fw(d, ops):
    """like parse(). A question's number is its place in the variable; a condition stands before what it covers, operators last"""
    fs = Q()
    p = ops[0][0]
    fs.gid, fs.title, fs.forms, fs.qs, fs.defaults = guid(d, p + 2), u16(d, p + 18), {}, [], {}
    size = u16(d, p + 34)
    fs.stores = {0: ('Setup', fs.gid, size)}
    form, q, scopes, stack, opened, store = None, None, [], [], False, 0
    for p, op, n, _ in ops[1:]:
        b, e = d[p:p + n], None
        if op == 0x12 and n >= 7:
            e = '[%x] == %Xh' % (u16(b, 2), u16(b, 5))
        elif op == 0x13 and n >= 8:
            e = '[%x] == [%x]' % (u16(b, 2), u16(b, 5))
        elif op == 0x14 and n >= 7:
            e = '[%x] in {%s}' % (u16(b, 2), ' '.join('%Xh' % u16(b, k) for k in range(7, n - 1, 2)))
        elif op == 0x22 and n >= 6:
            e = 'variable %Xh == %Xh' % (u16(b, 2), u16(b, 4))
        elif op in (0x27, 0x28):
            e = 'always' if op == 0x27 else 'never'
        elif op == 0x17:
            e = 'not (%s)' % (stack.pop() if stack else '?')
        elif op in (0x15, 0x16, 0x29, 0x2A):
            r = stack.pop() if stack else '?'
            e = '(%s %s %s)' % (stack.pop() if stack else '?', {0x15: 'and', 0x16: 'or', 0x29: '>', 0x2A: '>='}[op], r)
        if e is not None:
            stack.append(e)
            if opened and scopes:
                scopes[-1][-1][1] = e
            continue
        if op in (0x0A, 0x11, 0x19):
            kind = {0x0A: 'hidden', 0x11: 'refused', 0x19: 'greyed out'}[op]
            stack.clear()
            if opened and scopes and scopes[-1][-1][0] != kind:
                scopes[-1].append([kind, '?'])               # "greyed out if .. hidden if .." share one end
            else:
                scopes.append([[kind, '?']])
            opened = True
            continue
        opened = False
        if op == 0x18:
            if scopes:
                scopes.pop()
        elif op == 1 and n >= 6:
            form = u16(b, 2)
            fs.forms[form] = u16(b, 4)
        elif op == 0x24 and n >= 22:
            for g, i, w in ((2, 18, 20), (4, 2, 20)):        # both orders were in use
                if u16(b, i) < 0x8000 and u16(b, w) and i + 2 <= n:
                    fs.stores[u16(b, i)] = (bytes(b[22:]).split(b'\0')[0].decode('latin-1') or 'Setup', guid(b, g), u16(b, w))
                    break
        elif op in (0x25, 0x26) and n >= 4:
            store = u16(b, 2)
        elif op == 0x0F and n >= 8:
            q = Q()
            q.kind, q.to, q.prompt, q.help, q.id, q.off = 'link', u16(b, 2), u16(b, 4), u16(b, 6), 0, 0
        elif op in (5, 6, 7, 8, 0x1C, 0x23) and n >= 9:
            q = Q()
            q.kind = {5: 'choice', 6: 'on/off', 7: 'number', 8: 'password', 0x1C: 'text', 0x23: 'order'}[op]
            q.id = q.off = u16(b, 2)
            q.prompt, q.help = u16(b, 5), u16(b, 7)
        if op == 0x10:
            q = None
        elif op == 9 and q is not None and n >= 7:
            q.choices.append((u16(b, 4), u16(b, 2), False))
            if b[6] & 1:
                q.defs[0] = u16(b, 4)
        elif op in (5, 6, 7, 8, 0x0F, 0x1C, 0x23) and n >= 8:
            q.form, q.choices, q.defs, q.range, q.at, q.flags = form, [], {}, None, p, 0
            q.width = b[4] if op in (5, 6, 7) and b[4] in SIZE else 0
            q.store = store if op == 0x0F or q.off < fs.stores.get(store, ('', '', 65536))[2] else -1
            q.conds = [(k, c) for s in scopes for k, c in s if k != 'refused']
            if op == 6 and n >= 10:
                q.defs[0] = b[9] & 1
            if op == 7 and n >= 20:
                q.range, q.defs[0] = (u16(b, 12), u16(b, 14), u16(b, 16)), u16(b, 18)
            fs.qs.append(q)
    fs.balanced = not scopes
    return fs


def used(fs):
    ids = {fs.title} | set(fs.forms.values())
    for q in fs.qs:
        ids |= {q.prompt, q.help} | {c[1] for c in q.choices}
    ids.discard(0)
    return ids


def texts_for(ids, packs, at):
    """the text package that belongs to a form set: all of its numbers are there and as few as possible are left over"""
    best, rest = None, []
    for i, (p, e, lang, t) in enumerate(packs):
        hit = sum(1 for x in ids if x in t)
        rest.append((-(hit * 1000 // max(1, len(ids))), 0 if lang.lower().startswith('en') else 1, len(t) - len(ids), abs(p - at), i))
    rest.sort()
    if rest and rest[0][0] <= -900:
        best = packs[rest[0][4]]
    sure = best is not None and (len(rest) < 2 or rest[1][:2] != rest[0][:2] or rest[1][2] > rest[0][2] or packs[rest[1][4]][3] == best[3])
    return (best[3] if best else {}), sure


# ---- what is set now ------------------------------------------------------------------------------------------------
STATE = {0x3F: 0, 0x3E: 1, 0x3D: 2, 0x3C: 2}


def stored(raw, name, gid, size):
    """the variable's contents in a chip copy: (bytes, offset, live) of the newest valid one"""
    g, nm, out, i = uuid.UUID(gid).bytes_le, name.encode('utf-16-le') + b'\0\0', [], 0
    while True:
        i = raw.find(g + nm, i)
        if i < 0:
            break
        for back in (16, 44):                               # plain and signed variable headers
            h = i - back
            if h >= 0 and raw[h:h + 2] == b'\xaa\x55' and u32(raw, i - 8) == len(nm):
                n, o = u32(raw, i - 4), i + 16 + len(nm)
                if 0 < n <= 65536 and o + n <= len(raw) and raw[h + 2] in STATE:
                    out.append((STATE[raw[h + 2]], -o, bytes(raw[o:o + n])))
                break
        i += 16
    out.sort(key=lambda x: x[:2])
    return (out[0][2], -out[0][1], out[0][0] == 0) if out else None


def from_folder(folder, name, gid):
    try:
        for f in sorted(os.listdir(folder)):
            if f.lower().endswith('.bin') and f.lower()[:-4].rsplit('-', 1)[0] == name.lower() and gid[:8] in f.lower():
                with open(os.path.join(folder, f), 'rb') as h:
                    return h.read()
    except OSError:
        pass
    return None


# ---- option ROMs ----------------------------------------------------------------------------------------------------
def option_roms(parts):
    got = {}
    for d in parts:
        i = 0
        while True:
            i = d.find(b'\x55\xaa', i)
            if i < 0:
                break
            p = i + u16(d, i + 24) if i + 26 <= len(d) else 0
            if p and p + 24 <= len(d) and d[p:p + 4] == b'PCIR':
                n = max(u16(d, p + 16), d[i + 2]) * 512
                if 0 < n <= len(d) - i:
                    got.setdefault((u16(d, p + 4), u16(d, p + 6), d[p + 20], bytes(d[i:i + n])), 0)
            i += 2
    return sorted(got)


# ---- output ---------------------------------------------------------------------------------------------------------
def one(s):
    return ' '.join(str(s).split())


def main(argv):
    roms = '--roms' in argv
    argv = [a for a in argv if a != '--roms']
    if not 1 <= len(argv) <= 2:
        print(__doc__)
        return 2
    with open(argv[0], 'rb') as f:
        raw = f.read()
    here = os.path.dirname(os.path.abspath(argv[0]))
    out = argv[1] if len(argv) > 1 else here
    scan(raw)
    parts = blobs or [Blob('', '', raw)]
    lines, rows, count, done, state = [], [], 0, set(), {}
    for b in parts:
        d = b.data
        sets = [(s, parse, strings) for s in formsets(d)] + [(s, parse_fw, strings_fw) for s in formsets_fw(d)]
        packs = {f: f(d) for f in {s[2] for s in sets}}
        for (p, e, ops), read, texts in sets:
            key = hash(bytes(d[p:e]))
            if key in done:
                continue
            done.add(key)
            fs = read(d, ops)
            t, sure = texts_for(used(fs), packs[texts], p)

            def tx(n, t=t):
                return one(t[n]) if n in t else '(text %d)' % n if n else ''
            byid, choices, ways = {}, {}, {}
            for q in fs.qs:
                if q.kind == 'link' and q.to != q.form:
                    ways.setdefault(q.to, (q.form, tx(q.prompt)))
                elif q.kind != 'link':
                    if q.id and (q.id not in byid or tx(q.prompt)):
                        byid[q.id] = q
                    choices.setdefault(q.id, set()).update([0, 1] if q.kind == 'on/off' else [c[0] for c in q.choices])

            def page(f):                                      # how one gets to a page: "Advanced > Video Configuration"
                w, k, been = [], f, {next(iter(fs.forms), None)}
                while k in ways and k not in been:
                    been.add(k)
                    w.insert(0, ways[k][1])
                    k = ways[k][0]
                return ' > '.join(x for x in w if x) or tx(fs.forms.get(f, 0)) or 'page %s' % f

            def certain(c):                                   # true whatever is set
                if c == 'always':
                    return True
                m = re.match(r'^\[(\w+)\] in \{([0-9A-Fh ]+)\}$', c)
                have = choices.get(int(m.group(1), 16)) if m else None
                return bool(have) and have <= {int(x.rstrip('h'), 16) for x in m.group(2).split()}

            def cond(c):
                k = 0
                while True:                                   # [id] -> the option's name
                    a = c.find('[', k)
                    z = c.find(']', a)
                    if a < 0 or z < 0:
                        return c
                    try:
                        q = byid.get(int(c[a + 1:z], 16))
                    except ValueError:
                        q = None
                    r = '"%s"' % tx(q.prompt).replace('[', '(').replace(']', ')') if q and tx(q.prompt) else 'question %s' % c[a + 1:z]
                    c, k = c[:a] + r + c[z + 1:], a + len(r)
            lines += ['', '=' * 100, '%s   (%s%s)' % (tx(fs.title), b.name or b.gid, '' if sure else '; TEXTS MAY BELONG TO ANOTHER MENU'), '=' * 100]
            linked = {q.to for q in fs.qs if q.kind == 'link'}
            for s, (nm, g, n) in sorted(fs.stores.items()):
                if not n and read is parse_fw:
                    continue
                key = nm, g
                if key not in state:
                    v = from_folder(os.path.join(here, 'vars'), nm, g)
                    state[key] = (v, 0, True) if v else stored(raw, nm, g, n)
                v = state[key]
                lines.append('Variable %d: %s %s, %d bytes%s' % (s, nm, g, n, '; what is set now is known' + ('' if v[2] else ' (an older copy, not the live one)') if v else '; not in this copy, so only defaults'))
            form = None
            for q in fs.qs:
                if q.form != form:
                    form = q.form
                    first = next(iter(fs.forms))
                    lines += ['', '--- %s%s' % (page(form), '' if form == first or form in linked else '   (no link leads here: a hidden page)')]
                if q.kind == 'link' or q.kind == 'action':
                    continue
                nm, g, _ = fs.stores.get(q.store, ('', '', 0))
                always = any(k in ('hidden', 'off') and certain(c) for k, c in q.conds)
                v, now, label = state.get((nm, g)), None, {c[0]: tx(c[1]) for c in q.choices}
                if nm and v and q.width and q.kind in ('choice', 'on/off', 'number') and q.off + q.width <= len(v[0]):
                    now = int.from_bytes(v[0][q.off:q.off + q.width], 'little')

                def show(x, label=label, q=q):
                    if x is None:
                        return ''
                    if q.kind == 'on/off':
                        return 'on' if x else 'off'
                    return label[x] if x in label else str(x) if q.kind == 'number' else '%Xh' % x
                dflt = q.defs.get(0, q.defs[min(q.defs)] if q.defs else None)
                if dflt is None and q.kind == 'on/off' and q.width:
                    dflt = 0
                count += 1
                place = '%s+%Xh' % (nm, q.off) if nm else 'no variable'
                s = '%-52s %-7s %-20s' % (tx(q.prompt)[:52], q.kind, place + ('/%d' % q.width if q.width else ''))
                if dflt is not None:
                    s += ' default %s' % show(dflt)
                if now is not None:
                    s += '%s now %s%s' % (',' if dflt is not None else '', show(now), '   <- changed' if dflt is not None and now != dflt else '')
                if always:
                    s += '   HIDDEN'
                lines.append(s.rstrip())
                if q.choices:
                    lines.append('      ' + ', '.join('%Xh %s%s' % (c[0], tx(c[1]), ' (hidden)' if c[2] else '') for c in q.choices))
                elif q.range and q.range[1]:
                    lines.append('      %d to %d%s' % (q.range[0], q.range[1], ', step %d' % q.range[2] if q.range[2] > 1 else ''))
                if tx(q.help) and tx(q.help) != tx(q.prompt) and q.help in t:
                    lines.append('      ' + tx(q.help))
                for k, c in q.conds:
                    lines.append('      %s: %s' % (k, cond(c) if c in ('always', 'never') else 'when ' + cond(c)))
                rows.append([tx(fs.title), page(q.form), tx(q.prompt), q.kind, nm, g, '%X' % q.off if nm else '', q.width or '',
                             show(dflt), show(now), 'yes' if always else '', '; '.join('%X=%s' % (c[0], tx(c[1])) for c in q.choices) or ('%d-%d' % q.range[:2] if q.range else ''),
                             '; '.join('%s: %s' % (k, cond(c)) for k, c in q.conds), tx(q.help)])
    rl = option_roms([raw] + [b.data for b in blobs])
    head = ['Every BIOS setup option in %s' % os.path.basename(argv[0]), '%d firmware volumes, %d programs and parts, %d option menus, %d options, %d of them always hidden'
            % (len(volumes), len(blobs), len(done), count, sum(1 for r in rows if r[10])),
            'A line: name, kind, variable + place / bytes, default, what is set now. Reading only: changing one of these can stop a laptop from starting.',
            'HIDDEN: always hidden by the list itself. A BIOS can also leave out a whole menu by its program, which this list can\'t show.']
    head += sorted(set(notes))
    if rl:
        head.append('Option ROMs: ' + ', '.join('%04x:%04x %s %d KB' % (a, c, {0: 'BIOS', 3: 'EFI'}.get(k, 'type %d' % k), len(d) // 1024) for a, c, k, d in rl))
    if not done:
        head.append('NO OPTION LIST FOUND: this BIOS keeps its setup in another form, or this copy is incomplete.')
    os.makedirs(out, exist_ok=True)
    with open(os.path.join(out, 'setup-map.txt'), 'w', encoding='utf-8') as f:
        f.write('\n'.join(head + lines) + '\n')
    with open(os.path.join(out, 'setup-map.csv'), 'w', encoding='utf-8-sig', newline='') as f:
        w = csv.writer(f)
        w.writerow('menu,page,option,kind,variable,guid,offset (hex),bytes,default,now,always hidden,choices (hex) or range,shown when,help'.split(','))
        w.writerows(rows)
    if roms:
        os.makedirs(os.path.join(out, 'option-roms'), exist_ok=True)
        for k, (a, c, y, d) in enumerate(rl):
            with open(os.path.join(out, 'option-roms', '%04x-%04x-%d-%d.rom' % (a, c, y, k)), 'wb') as f:
                f.write(d)
    print('\n'.join(head))
    print('Written: ' + os.path.join(out, 'setup-map.txt') + ' and setup-map.csv')
    return 0 if done else 1


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
