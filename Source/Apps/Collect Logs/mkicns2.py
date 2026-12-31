#!/usr/bin/env python3
"""mkicns2.py master.png out.icns - an icns for every release 10.4 - 26 from one square master (AspireSMC 2.8).

  classic RLE + 8-bit masks   is32/s8mk 16, il32/l8mk 32, ih32/h8mk 48, it32/t8mk 128   (10.0+, all 10.4 reads)
  PNG                         ic08 256, ic09 512 (10.5+); ic07 128, ic10 1024 (512@2x),
                              ic11 32 (16@2x), ic12 64 (32@2x), ic13 256 (128@2x), ic14 512 (256@2x)  (10.7+)
No icp4 / icp5 / icp6 (16 / 32 / 64 px PNG): 10.7 - 10.11 draw them as scrambled colours (the owner's El Capitan
notification icon, 27 Nov 2026); the classic is32 / il32 cover 16 and 32 px everywhere. stripicp.py drops them from
an existing icns. Older systems skip the element types they do not know. The master is resampled with Lanczos; the classic elements are
checked by decoding them back."""
import io
import struct
import sys
from PIL import Image


def rle(chan):
    out = bytearray()
    i, n = 0, len(chan)
    while i < n:
        run = 1
        while i + run < n and run < 130 and chan[i + run] == chan[i]:
            run += 1
        if run >= 3:
            out += bytes((run + 125, chan[i]))
            i += run
            continue
        j, lit = i, bytearray()
        while j < n and len(lit) < 128:
            if j + 2 < n and chan[j] == chan[j + 1] == chan[j + 2]:
                break
            lit.append(chan[j])
            j += 1
        out.append(len(lit) - 1)
        out += lit
        i = j
    return bytes(out)


def unrle(data, count):
    out, i = bytearray(), 0
    while len(out) < count:
        c = data[i]
        i += 1
        if c < 128:
            out += data[i:i + c + 1]
            i += c + 1
        else:
            out += bytes((data[i],)) * (c - 125)
            i += 1
    return bytes(out[:count]), i


def sized(im, size):
    return im if im.size == (size, size) else im.resize((size, size), Image.LANCZOS)


def classic(im, size):
    r, g, b, a = sized(im, size).split()
    seen = a.point(lambda v: 255 if v else 0)
    black = Image.new('L', (size, size), 0)
    r, g, b = (Image.composite(c, black, seen) for c in (r, g, b))
    # the classic elements are not premultiplied; fully transparent pixels get black so the RLE runs stay long
    body = b''.join(rle(c.tobytes()) for c in (r, g, b))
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
    sized(im, size).save(b, 'PNG', optimize=True)
    return b.getvalue()


def main(src, dst):
    im = Image.open(src).convert('RGBA')
    if im.size[0] != im.size[1] or im.size[0] < 512:
        sys.exit('mkicns2: the master must be square, 512 px or more')
    if im.size[0] < 1024:
        im = im.resize((1024, 1024), Image.LANCZOS)
    parts = []
    for tag, mtag, s in ((b'is32', b's8mk', 16), (b'il32', b'l8mk', 32), (b'ih32', b'h8mk', 48), (b'it32', b't8mk', 128)):
        body, mask = classic(im, s)
        if tag == b'it32':
            body = b'\0\0\0\0' + body
        parts += [elem(tag, body), elem(mtag, mask)]
    for tag, s in ((b'ic07', 128), (b'ic08', 256), (b'ic09', 512), (b'ic10', 1024), (b'ic11', 32), (b'ic12', 64), (b'ic13', 256), (b'ic14', 512)):
        parts.append(elem(tag, png(im, s)))
    data = b''.join(parts)
    open(dst, 'wb').write(b'icns' + struct.pack('>I', len(data) + 8) + data)
    print('mkicns2: %s %d bytes' % (dst, len(data) + 8))


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])
