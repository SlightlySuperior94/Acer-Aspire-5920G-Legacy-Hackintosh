#!/usr/bin/env python3
# mkeglyph2.py (AspireSMC 3.3.6, 2 Dec 2026): the menu bar e's from free OFL italic fonts, drawn wider with the bowl low
# to match the Acer and "empowering technology" e's (owner picked G Petrona, I Old Standard, J Gentium Book). Writes
# mon_eglyph.h: gE18 / gE36 (+ glow) = I, the Empowering-key e of styles 1 and 2; gE<k>18 / 36 plain and gE<k>c18 / 36
# circled for k = G, I, J. Run: python3 mkeglyph2.py > mon_eglyph.h  (Pillow; fonts in eglyph-fonts/).
from PIL import Image, ImageDraw, ImageFont, ImageChops, ImageFilter
import os
D = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'eglyph-fonts')
# 3.3.7 (on request): every e of the two preview rounds, letters as in the previews
FONTS = {'A': ('BodoniModa-Italic.ttf', {'Weight': 520, 'Optical size': 28}), 'B': ('EBGaramond-Italic.ttf', {'Weight': 600}),
         'C': ('CormorantGaramond-Italic.ttf', {'Weight': 650}), 'D': ('CrimsonPro-Italic.ttf', {'Weight': 560}),
         'E': ('Spectral-MediumItalic.ttf', {}), 'F': ('Newsreader-Italic.ttf', {'Weight': 560, 'Optical size': 24}),
         'G': ('Petrona-Italic.ttf', {'Weight': 560}), 'H': ('PlayfairDisplay-Italic.ttf', {'Weight': 560}),
         'I': ('OldStandard-Italic.ttf', {}), 'J': ('GentiumBookPlus-Italic.ttf', {})}
ASPECT = 1.12
def glyph(fn, axes, big=512):
    ft = ImageFont.truetype(os.path.join(D, fn), big)
    if axes:
        va = ft.get_variation_axes()
        ft.set_variation_by_axes([axes.get(a['name'].decode(), a['default']) for a in va])
    im = Image.new('L', (big * 2, big * 2), 0)
    ImageDraw.Draw(im).text((big // 2, big // 4), 'e', font=ft, fill=255)
    g = im.crop(im.getbbox()); w, h = g.size
    return g.resize((w, int(w / ASPECT)), Image.LANCZOS) if w / h < ASPECT else g
def plain(g, px, frac=0.86):
    s = px * frac * 8; w, h = g.size; k = s / max(w, h)
    g2 = g.resize((max(1, int(w * k)), max(1, int(h * k))), Image.LANCZOS)
    c = Image.new('L', (px * 8, px * 8), 0); c.paste(g2, ((px * 8 - g2.size[0]) // 2, (px * 8 - g2.size[1]) // 2))
    return c.resize((px, px), Image.LANCZOS)
def circled(g, px):
    big = px * 8; disc = Image.new('L', (big, big), 0)
    ImageDraw.Draw(disc).ellipse((big * 0.06, big * 0.06, big * 0.94, big * 0.94), fill=255)
    s = big * 0.60; w, h = g.size; k = s / max(w, h); g2 = g.resize((int(w * k), int(h * k)), Image.LANCZOS)
    m = Image.new('L', (big, big), 0); m.paste(g2, ((big - g2.size[0]) // 2 + int(big * 0.01), (big - g2.size[1]) // 2))
    return ImageChops.subtract(disc, m).resize((px, px), Image.LANCZOS)
def glow(c, px):
    b = c.filter(ImageFilter.MaxFilter(3 if px == 18 else 5)).filter(ImageFilter.GaussianBlur(px * 0.09))
    mx = max(b.getdata()) or 1
    return b.point(lambda v: int(v * 216 / mx))
def arr(name, im, px):
    v = list(im.getdata()); rows = []
    for y in range(px):
        rows.append('\t' + ', '.join('%3d' % x for x in v[y * px:(y + 1) * px]))
    return 'static const unsigned char %s[%d] = {\n%s\n};' % (name, px * px, ',\n'.join(rows))
out = ['/* AspireSMC 3.3.7 - the menu bar e\'s: coverage rows top to bottom, made by mkeglyph2.py from free OFL italic fonts',
       '   (A - J as in the 2 Dec previews; owner 2 Dec 2026). gE18 / gE36 = I, with its glow for the lit style. */']
gs = {k: glyph(*v) for k, v in FONTS.items()}
for px in (18, 36):
    c = plain(gs['I'], px)
    out.append(arr('gE%d' % px, c, px)); out.append(arr('gE%dglow' % px, glow(c, px), px))
for k in 'ABCDEFGHIJ':
    for px in (18, 36):
        if k != 'I':
            out.append(arr('gE%s%d' % (k, px), plain(gs[k], px), px))
        out.append(arr('gE%sc%d' % (k, px), circled(gs[k], px), px))
out.append('#define gEI18 gE18\n#define gEI36 gE36')
print('\n'.join(out))
