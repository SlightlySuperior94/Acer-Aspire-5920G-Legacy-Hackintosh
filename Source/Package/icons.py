#!/usr/bin/env python3
"""Every picture of the public package that was a product photo or somebody else's artwork, drawn in code instead.
icons.py PACKAGE-DIR   (needs Pillow and tools/laptop-icons: render.py, specs.py, icns.py beside it or in LAPICONS)"""
import os, sys, math, io
sys.path.insert(0, os.environ.get('LAPICONS', os.path.join(os.path.dirname(os.path.abspath(__file__)), 'laptop-icons')))
from PIL import Image, ImageDraw, ImageFilter
import render, specs, icns

A, B = specs.look('a5720g'), specs.look('a7730g')
WHITE = (255, 255, 255, 255)


def badge(size, kind, col):
    """a round button with one glyph, drawn four times too large"""
    n = max(16, size) * 4
    im = Image.new('RGBA', (n, n), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    d.ellipse((n*.03, n*.05, n*.97, n*.99), fill=(0, 0, 0, 70)); im = im.filter(ImageFilter.GaussianBlur(n*.012)); d = ImageDraw.Draw(im)
    d.ellipse((n*.03, n*.02, n*.97, n*.96), fill=WHITE)
    g = Image.new('RGBA', (n, n)); gd = ImageDraw.Draw(g)
    for y in range(n):
        k = y / n; gd.line((0, y, n, y), fill=tuple(int(c*(1.18-.42*k)) if c*(1.18-.42*k) < 255 else 255 for c in col) + (255,))
    m = Image.new('L', (n, n), 0); ImageDraw.Draw(m).ellipse((n*.085, n*.075, n*.915, n*.905), fill=255); im.paste(g, (0, 0), m)
    p = lambda *q: [(n*x, n*(y-.01)) for x, y in q]
    w = int(n*.085)
    def line(pts): d.line(p(*pts), fill=WHITE, width=w, joint='curve'); [d.ellipse((n*x-w/2, n*(y-.01)-w/2, n*x+w/2, n*(y-.01)+w/2), fill=WHITE) for x, y in pts]
    if kind == 'down':
        line([(.5, .24), (.5, .5)]); d.polygon(p((.3, .47), (.7, .47), (.5, .69)), fill=WHITE); line([(.32, .76), (.68, .76)])
    elif kind == 'check': line([(.29, .52), (.44, .67), (.72, .35)])
    elif kind == 'gauge':
        d.arc((n*.24, n*.27, n*.76, n*.79), 160, 380, fill=WHITE, width=w); line([(.5, .56), (.62, .4)])
    elif kind == 'list':
        for y in (.34, .5, .66): line([(.42, y), (.7, y)]); d.ellipse((n*.27, n*(y-.055), n*.36, n*(y+.035)), fill=WHITE)
    elif kind == 'up':
        d.arc((n*.25, n*.24, n*.75, n*.74), 300, 600, fill=WHITE, width=w); a = math.radians(300); x, y = .5+.215*math.cos(a), .49+.215*math.sin(a)
        d.polygon(p((x-.12, y-.13), (x+.13, y-.02), (x-.08, y+.13)), fill=WHITE)
    elif kind == 'lens':
        d.ellipse((n*.27, n*.26, n*.73, n*.72), outline=WHITE, width=w); d.ellipse((n*.42, n*.41, n*.58, n*.57), fill=WHITE)
    return im.resize((size, size), Image.LANCZOS)


def with_badge(look, kind, col):
    def f(s):
        im = render.render(look, s).convert('RGBA'); b = max(7, int(s*.46)); im.alpha_composite(badge(b, kind, col), (s-b, s-b)); return im
    return f


def stick(s):
    """a USB stick, cap up"""
    n = max(16, s)*4; im = Image.new('RGBA', (n, n), (0, 0, 0, 0)); d = ImageDraw.Draw(im); r = lambda *q: tuple(n*v for v in q)
    d.rounded_rectangle(r(.29, .37, .73, .97), n*.07, fill=(0, 0, 0, 90)); im = im.filter(ImageFilter.GaussianBlur(n*.015)); d = ImageDraw.Draw(im)
    d.rounded_rectangle(r(.36, .04, .64, .4), n*.02, fill=(190, 196, 203, 255), outline=(120, 126, 134, 255), width=max(1, int(n*.008)))
    for x in (.415, .525): d.rectangle(r(x, .12, x+.06, .2), fill=(70, 76, 84, 255))
    body = Image.new('RGBA', (n, n)); bd = ImageDraw.Draw(body)
    for x in range(n):
        k = abs(x/n-.42)*1.9; bd.line((x, 0, x, n), fill=(int(52-30*k), int(126-60*k), int(214-80*k), 255))
    m = Image.new('L', (n, n), 0); ImageDraw.Draw(m).rounded_rectangle(r(.28, .33, .72, .94), n*.07, fill=255); im.paste(body, (0, 0), m)
    d = ImageDraw.Draw(im); w = int(n*.045); W = (255, 255, 255, 235)
    d.line([(n*.5, n*.46), (n*.5, n*.68)], fill=W, width=w); d.polygon([(n*.39, n*.65), (n*.61, n*.65), (n*.5, n*.78)], fill=W); d.line([(n*.38, n*.84), (n*.62, n*.84)], fill=W, width=w)
    return im.resize((s, s), Image.LANCZOS)


def full(path, f):
    """icns.write plus the large PNG sizes the originals had (10.5 skips ic07, 10.7+ reads them)"""
    icns.write(path, f); b = open(path, 'rb').read()[8:]
    for t, s in ((b'ic07', 128), (b'ic14', 512), (b'ic10', 1024)): b += icns.chunk(t, icns.png(f(s), True))
    open(path, 'wb').write(b'icns' + (len(b)+8).to_bytes(4, 'big') + b)


def screen(w, h, dark, bezel):
    im = Image.new('RGBA', (w, h), bezel + (255,)); b = 6
    wp = render.wallpaper(w-2*b, h-b, 'night' if dark else 'blue')
    wp = wp.convert('RGBA').resize((w-2*b, h-b)); im.paste(wp, (b, b)); a = Image.new('L', (w, h), 255); d = ImageDraw.Draw(a)
    for y in range(int(h*.72), h): d.line((0, y, w, y), fill=max(0, int(255*(1-(y-h*.72)/(h*.27)))))
    im.putalpha(a); return im


GREEN, BLUE, ORANGE, TEAL, GREY = (52, 160, 72), (38, 112, 210), (226, 126, 30), (24, 150, 160), (96, 104, 116)
JOBS = {
    'Install Acer EFI.app/Contents/Resources/AppIcon.icns': with_badge(A, 'down', BLUE),
    'Extras/Acer Setup.app/Contents/Resources/AppIcon.icns': with_badge(A, 'check', GREEN),
    'USB Installer Maker.app/Contents/Resources/AppIcon.icns': stick,
    'Extras/AspireSMC.app/Contents/Resources/Acer5920G.icns': with_badge(A, 'gauge', GREEN),
    'Extras/Collect Logs.app/Contents/Resources/AppIcon.icns': with_badge(B, 'list', ORANGE),
    'Extras/Legacy Software Update.app/Contents/Resources/AppIcon.icns': with_badge(A, 'up', TEAL),
    'Extras/AspireSMC.prefPane/Contents/Resources/Acer5920G.icns': lambda s: render.render(A, s),
    'Extras/AspireSMC.prefPane/Contents/Helpers/Camera Preview.app/Contents/Resources/Acer5920G.icns': with_badge(A, 'lens', GREY),
}
COPIES = {
    'Install Acer EFI.app/Contents/Resources/AppIcon.icns': ['Install Acer EFI.app/Contents/Resources/AppIcon-11.icns', 'Apple Silicon/Install Acer EFI.app/Contents/Resources/AppIcon.icns'],
    'Extras/Acer Setup.app/Contents/Resources/AppIcon.icns': ['Extras/Acer Setup.app/Contents/Resources/AppIcon-11.icns'],
    'USB Installer Maker.app/Contents/Resources/AppIcon.icns': ['Apple Silicon/USB Installer Maker.app/Contents/Resources/AppIcon.icns'],
    'Extras/AspireSMC.app/Contents/Resources/Acer5920G.icns': ['Extras/legacy-10.4-10.5/AspireSMC.app/Contents/Resources/Acer5920G.icns'],
    'Extras/Collect Logs.app/Contents/Resources/AppIcon.icns': ['Extras/AspireSMC.prefPane/Contents/Resources/Collect Logs.app/Contents/Resources/AppIcon.icns'],
    'Extras/Legacy Software Update.app/Contents/Resources/AppIcon.icns': ['Extras/AspireSMC.prefPane/Contents/Resources/Legacy Software Update.app/Contents/Resources/AppIcon.icns'],
}


def run(top):
    n = 0
    for k, f in JOBS.items():
        cache = {}; g = lambda s, f=f, c=cache: c[s] if s in c else c.setdefault(s, f(s))
        for p in [k] + COPIES.get(k, []):
            q = os.path.join(top, p); assert os.path.isfile(q), p
            if p == k: full(q, g); data = open(q, 'rb').read()
            else: open(q, 'wb').write(data)
            n += 1
    R = os.path.join(top, 'Extras/AspireSMC.prefPane/Contents/Resources/')
    icns.write(R+'Laptop.icns', lambda s: render.render(A, s)); icns.write(R+'Lap-a8730g.icns', lambda s: render.render(B, s))
    icns.write_dark(R+'Lap-a8730g-dark.icns', lambda s: render.render(B, s, dark=True))
    for f, w, h, bz in (('Laptop-screen', 240, 150, (176, 180, 178)), ('Lap-a8730g-screen', 240, 139, (16, 16, 18))):
        screen(w, h, False, bz).save(R+f+'.png', optimize=True); screen(w, h, True, bz).save(R+f+'-dark.png', optimize=True)
    x = specs.look('dell-latitude-e6230') if not isinstance(specs.look('dell-latitude-e6230'), str) else B
    render.render(x, 512).save(R+'Preview-XPS9550.png', optimize=True); render.render(x, 512, dark=True).save(R+'Preview-XPS9550-dark.png', optimize=True)
    return n + 9


if __name__ == '__main__': print(run(sys.argv[1]), 'pictures drawn')
