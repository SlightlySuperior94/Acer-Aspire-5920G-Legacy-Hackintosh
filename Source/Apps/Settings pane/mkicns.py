#!/usr/bin/env python3
"""mkicns.py master.png out.icns - 10.6-compatible icns: is32/s8mk, il32/l8mk, it32/t8mk (RLE + 8-bit masks),
ic08 (256 PNG), ic09 (512 PNG)."""
import io, struct, sys
from PIL import Image


def rle(chan):
    out = bytearray(); i = 0; n = len(chan)
    while i < n:
        run = 1
        while i + run < n and run < 130 and chan[i + run] == chan[i]:
            run += 1
        if run >= 3:
            out += bytes((run + 125, chan[i])); i += run
            continue
        j = i; lit = bytearray()
        while j < n and len(lit) < 128:
            if j + 2 < n and chan[j] == chan[j + 1] == chan[j + 2]:
                break
            lit.append(chan[j]); j += 1
        out.append(len(lit) - 1); out += lit; i = j
    return bytes(out)


def unrle(data, count):
    out = bytearray(); i = 0
    while len(out) < count:
        c = data[i]; i += 1
        if c < 128:
            out += data[i:i + c + 1]; i += c + 1
        else:
            out += bytes((data[i],)) * (c - 125); i += 1
    return bytes(out[:count]), i


def classic(im, size):
    t = im.resize((size, size), Image.LANCZOS)
    r, g, b, a = t.split()
    body = b''.join(rle(c.tobytes()) for c in (r, g, b))
    # round-trip check
    pos = 0
    for c in (r, g, b):
        dec, used = unrle(body[pos:], size * size)
        assert dec == c.tobytes()
        pos += used
    return body, a.tobytes()


def elem(tag, data):
    return tag + struct.pack('>I', len(data) + 8) + data


def png(im, size):
    b = io.BytesIO()
    (im if im.size == (size, size) else im.resize((size, size), Image.LANCZOS)).save(b, 'PNG', optimize=True)
    return b.getvalue()


def main(src, dst):
    im = Image.open(src).convert('RGBA')
    assert im.size == (512, 512)
    parts = []
    for tag, mtag, s in ((b'is32', b's8mk', 16), (b'il32', b'l8mk', 32), (b'it32', b't8mk', 128)):
        body, mask = classic(im, s)
        if tag == b'it32':
            body = b'\0\0\0\0' + body
        parts += [elem(tag, body), elem(mtag, mask)]
    parts += [elem(b'ic08', png(im, 256)), elem(b'ic09', png(im, 512))]
    data = b''.join(parts)
    open(dst, 'wb').write(b'icns' + struct.pack('>I', len(data) + 8) + data)


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])
