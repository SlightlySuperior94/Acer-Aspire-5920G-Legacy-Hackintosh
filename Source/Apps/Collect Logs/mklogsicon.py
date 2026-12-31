#!/usr/bin/env python3
"""mklogsicon.py out.png out.icns - the Collect Logs icon (1.0.0, 9 Dec 2026): the family's flat laptop (the same
bezel, screen and base as USB Installer Maker's usb.icns, measured from its 1024 px element) with a teal screen and a
white line-art document under a magnifier. Drawn here, no Apple artwork. The icns comes from mkicns2.py (next to this
file, from build/1529/tools/icons) without ic08 / ic09, which Mac OS X 10.5 would read as JPEG 2000 and reject the
whole icon over (as ../icons/strip105.py does for usb.icns)."""
import os
import struct
import sys
from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mkicns2  # noqa: E402

K = 4                                    # drawn at 4096 px, then resampled to 1024
BEZEL = (48, 52, 58, 255)
SCREEN = (24, 140, 134, 255)             # teal (Install Acer EFI green, USB Installer Maker amber)
BASE = (160, 166, 174, 255)
HINGE = (120, 126, 134, 255)
INK = (255, 255, 255, 255)


def s(v):
    return [int(round(x * K)) for x in v] if isinstance(v, (list, tuple)) else int(round(v * K))


def master():
    im = Image.new('RGBA', (1024 * K, 1024 * K), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle(s((143, 163, 881, 717)), radius=s(40), fill=BEZEL)          # the lid
    d.rounded_rectangle(s((180, 200, 844, 686)), radius=s(16), fill=SCREEN)
    d.polygon([tuple(s(p)) for p in ((52, 737), (972, 737), (904, 830), (120, 830))], fill=BASE)   # the base
    d.rectangle(s((430, 737, 592, 762)), fill=HINGE)
    lw = 22                                                                          # the glyph's stroke, as usb.icns
    # a page with a folded corner and four lines of text
    x0, y0, x1, y1, f = 354, 236, 572, 528, 62
    page = [(x0, y0), (x1 - f, y0), (x1, y0 + f), (x1, y1), (x0, y1)]
    d.line([tuple(s(p)) for p in page + [page[0]]], fill=INK, width=s(lw), joint='curve')
    d.line([tuple(s(p)) for p in ((x1 - f, y0), (x1 - f, y0 + f), (x1, y0 + f))], fill=INK, width=s(lw), joint='curve')
    for i, w in enumerate((150, 150, 104, 120)):
        y = 326 + i * 48
        d.line([tuple(s((x0 + 40, y))), tuple(s((x0 + 40 + w, y)))], fill=INK, width=s(lw))
    # a magnifier over the page's lower right corner, on a screen-coloured disc so the lines stop at the rim
    cx, cy, r = 572, 488, 84
    d.ellipse(s((cx - r - lw, cy - r - lw, cx + r + lw, cy + r + lw)), fill=SCREEN)
    d.ellipse(s((cx - r, cy - r, cx + r, cy + r)), outline=INK, width=s(lw))
    a = 0.7071
    hx0, hy0 = cx + (r + lw / 2 - 4) * a, cy + (r + lw / 2 - 4) * a
    d.line([tuple(s((hx0, hy0))), tuple(s((hx0 + 80, hy0 + 80)))], fill=INK, width=s(lw * 1.7))
    for p in ((hx0, hy0), (hx0 + 80, hy0 + 80)):                                     # round ends
        rr = lw * 1.7 / 2
        d.ellipse(s((p[0] - rr, p[1] - rr, p[0] + rr, p[1] + rr)), fill=INK)
    return im.resize((1024, 1024), Image.LANCZOS)


def icns(im, dst):
    parts = []
    for tag, mtag, sz in ((b'is32', b's8mk', 16), (b'il32', b'l8mk', 32), (b'ih32', b'h8mk', 48), (b'it32', b't8mk', 128)):
        body, mask = mkicns2.classic(im, sz)
        if tag == b'it32':
            body = b'\0\0\0\0' + body
        parts += [mkicns2.elem(tag, body), mkicns2.elem(mtag, mask)]
    for tag, sz in ((b'ic07', 128), (b'ic10', 1024), (b'ic11', 32), (b'ic12', 64), (b'ic13', 256), (b'ic14', 512)):
        parts.append(mkicns2.elem(tag, mkicns2.png(im, sz)))
    data = b''.join(parts)
    open(dst, 'wb').write(b'icns' + struct.pack('>I', len(data) + 8) + data)
    print('mklogsicon: %s %d bytes' % (dst, len(data) + 8))


if __name__ == '__main__':
    m = master()
    m.save(sys.argv[1], optimize=True)
    icns(m, sys.argv[2])
