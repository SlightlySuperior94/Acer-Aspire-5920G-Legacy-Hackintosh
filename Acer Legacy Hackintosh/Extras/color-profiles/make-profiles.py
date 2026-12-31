#!/usr/bin/env python3
"""make-profiles.py - ICC v2 display profiles for the Acer Aspire 5920G panel (Samsung 154AT01-001, 15.4" 1280x800).

21 Nov 2026 (on request): the
19 Nov profiles carried the EDID's primaries (R 0.580 / 0.340, G 0.310 / 0.550, B 0.155 / 0.155). That blue is far
greener than any real blue (sRGB 0.150 / 0.060), so ColorSync "corrected" every blue by adding red: sRGB 52,120,246
(the system blue) went to 105,0,255 in the framebuffer (LittleCMS, relative colorimetric) - purple on the panel, in
screenshots and over screen sharing. OS X's own EDID-generated "Color LCD" profile does the same. Now every profile
describes the panel with the sRGB colorants (what Windows assumes: content goes out unchanged, no hue shift) and only
its 'vcgt' moves the white. The panel primaries below are used only to work out those gains.
Primaries from the panel's own EDID (ioreg IODisplayEDID, 19 Nov log): R 0.580 / 0.340, G 0.310 / 0.550,
B 0.155 / 0.155, gamma 2.2. The EDID's white (0.3135 / 0.3291) is the generic D65 entry; the panel has never been
measured, and uncalibrated CCFL panels of 2007 are bluer than that. NATIVE_K is the assumed native white (7000 K).
Each profile carries a 'vcgt' video-card table that pulls the white to its target by lowering blue (and a little
green), which is what makes a MacBook of the time look warmer next to this panel, plus colorants for that white.
Without a colorimeter this is an informed guess: pick the one that looks right. Re-run with another NATIVE_K to shift
all of them.  python3 make-profiles.py [native kelvin]"""
import struct, sys, datetime

R, G, B = (0.580, 0.340), (0.310, 0.550), (0.155, 0.155)       # EDID (for the vcgt gains only)
# a8730g color2: mean of the CMO N184H4-L01 and Samsung LTN184HT01 data sheets (18.4-inch 1080p; the fitted one is not known)
P8730 = (0.6505, 0.325), (0.242, 0.639), (0.151, 0.076)
SRGB_D50 = ((0.4360747, 0.2225045, 0.0139322), (0.3850649, 0.7168786, 0.0971045), (0.1430804, 0.0606169, 0.7141733))
NATIVE_K = float(sys.argv[1]) if len(sys.argv) > 1 else 7000.0
D50 = (0.9642, 1.0, 0.8249)

def daylight_xy(T):
    if T <= 7000: x = -4.6070e9 / T**3 + 2.9678e6 / T**2 + 0.09911e3 / T + 0.244063
    else: x = -2.0064e9 / T**3 + 1.9018e6 / T**2 + 0.24748e3 / T + 0.237040
    return x, -3.0 * x * x + 2.87 * x - 0.275

def xyz(xy): return (xy[0] / xy[1], 1.0, (1 - xy[0] - xy[1]) / xy[1])
def mul(m, v): return tuple(sum(m[i][k] * v[k] for k in range(3)) for i in range(3))
def mm(a, b): return [[sum(a[i][k] * b[k][j] for k in range(3)) for j in range(3)] for i in range(3)]
def inv(m):
    (a, b, c), (d, e, f), (g, h, i) = m
    det = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g)
    return [[(e * i - f * h) / det, (c * h - b * i) / det, (b * f - c * e) / det],
            [(f * g - d * i) / det, (a * i - c * g) / det, (c * d - a * f) / det],
            [(d * h - e * g) / det, (b * g - a * h) / det, (a * e - b * d) / det]]

def rgb_matrix(white, prim=None):
    """columns = XYZ of full R, G, B so that R + G + B = white"""
    p = [xyz(c) for c in (prim or (R, G, B))]
    m = [[p[j][i] for j in range(3)] for i in range(3)]
    s = mul(inv(m), white)
    return [[m[i][j] * s[j] for j in range(3)] for i in range(3)]

BRAD = [[0.8951, 0.2664, -0.1614], [-0.7502, 1.7135, 0.0367], [0.0389, -0.0685, 1.0296]]
def adapt(src_white, dst_white):
    s, d = mul(BRAD, src_white), mul(BRAD, dst_white)
    diag = [[d[0] / s[0], 0, 0], [0, d[1] / s[1], 0], [0, 0, d[2] / s[2]]]
    return mm(inv(BRAD), mm(diag, BRAD))

def s15(v): return struct.pack('>i', int(round(v * 65536)))
def tag_xyz(v): return b'XYZ \0\0\0\0' + b''.join(s15(c) for c in v)
def tag_desc(t):
    a = t.encode('ascii') + b'\0'
    return b'desc\0\0\0\0' + struct.pack('>I', len(a)) + a + b'\0' * 4 + b'\0' * 4 + b'\0' * 2 + b'\0' + b'\0' * 67
def tag_text(t): return b'text\0\0\0\0' + t.encode('ascii') + b'\0'
def tag_curve(g): return b'curv\0\0\0\0' + struct.pack('>IH', 1, int(round(g * 256)))
def tag_curve_srgb(n=1024):  # the sRGB transfer curve as a table (v2 has no parametric curves): sRGB content stays exact
    def eotf(v): return v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4
    return b'curv\0\0\0\0' + struct.pack('>I', n) + b''.join(struct.pack('>H', int(round(eotf(i / (n - 1.0)) * 65535))) for i in range(n))
def tag_vcgt(gains):      # formula type: out = min + (max - min) * in ^ gamma, per channel (gamma, min, max)
    return b'vcgt\0\0\0\0' + struct.pack('>I', 1) + b''.join(s15(1.0) + s15(0.0) + s15(g) for g in gains)

def profile(name, target_xy, gamma=2.2, prim=None):
    native = rgb_matrix(xyz(daylight_xy(NATIVE_K)), prim)
    if target_xy is None:
        white, gains = xyz(daylight_xy(NATIVE_K)), (1.0, 1.0, 1.0)
    else:
        white = xyz(target_xy)
        lin = mul(inv(native), white)                   # linear drive of each channel that gives the target white
        top = max(lin)
        gains = tuple((c / top) ** (1.0 / gamma) for c in lin)      # as video-signal scale factors
    # colorants: sRGB's (D65, Bradford-adapted to the D50 PCS), the same for every profile - sRGB content passes
    # through unchanged; the vcgt alone sets the white
    tags = [(b'desc', tag_desc(name)), (b'cprt', tag_text('Public domain. Generated by tools/color/make-profiles.py')),
            (b'wtpt', tag_xyz(white)), (b'rXYZ', tag_xyz(SRGB_D50[0])),
            (b'gXYZ', tag_xyz(SRGB_D50[1])), (b'bXYZ', tag_xyz(SRGB_D50[2])),
            (b'rTRC', tag_curve_srgb()), (b'gTRC', tag_curve_srgb()), (b'bTRC', tag_curve_srgb()), (b'vcgt', tag_vcgt(gains))]
    if prim is P8730:       # a8730g color3: Apple's make and model tag, vendor and product as in the EDID of the CMO N184H4-L04
        tags.append((b'mmod', b'mmod\0\0\0\0' + struct.pack('>8I', 0x0DAF, 0x1803, 0, 0, 0, 0, 0, 0)))
    body, table, off = b'', b'', 128 + 4 + 12 * len(tags)
    for sig, data in tags:
        data += b'\0' * (-len(data) % 4)
        table += sig + struct.pack('>II', off + len(body), len(data))
        body += data
    now = datetime.datetime(2026, 11, 21)
    head = struct.pack('>I4sI4s4s4s6H4s4sI4s4sQI', 128 + 4 + len(table) + len(body), b'appl', 0x02100000, b'mntr', b'RGB ', b'XYZ ',
                       now.year, now.month, now.day, 0, 0, 0, b'acsp', b'APPL', 0, b'ACER', b'5920', 0, 0)
    head += b''.join(s15(c) for c in D50) + b'5920' + b'\0' * 44
    assert len(head) == 128, len(head)
    return head + struct.pack('>I', len(tags)) + table + body, gains

OUT = (('Acer 5920G - MacBook-like (6500K)', 'Acer5920G-MacBook-6500K.icc', (0.3127, 0.3290)),
       ('Acer 5920G - Warm (5800K)', 'Acer5920G-Warm-5800K.icc', daylight_xy(5800.0)),
       ('Acer 5920G - D50 (5000K)', 'Acer5920G-D50-5000K.icc', (0.3457, 0.3585)),
       ('Acer 5920G - Panel as it is', 'Acer5920G-Native.icc', None))      # sRGB colorants, no white correction
OUT8730 = (('Acer 8730G - MacBook-like (6500K)', 'Acer8730G-MacBook-6500K.icc', (0.3127, 0.3290)),
           ('Acer 8730G - Warm (5800K)', 'Acer8730G-Warm-5800K.icc', daylight_xy(5800.0)),
           ('Acer 8730G - D50 (5000K)', 'Acer8730G-D50-5000K.icc', (0.3457, 0.3585)),
           ('Acer 8730G - Panel as it is', 'Acer8730G-Native.icc', None))
if __name__ == '__main__':
    for name, fn, xy, prim in [o + (None,) for o in OUT] + [o + (P8730,) for o in OUT8730]:
        data, gains = profile(name, xy, prim=prim)
        open(fn, 'wb').write(data)
        print('%-28s %5d bytes  video gains R %.3f G %.3f B %.3f' % (fn, len(data), gains[0], gains[1], gains[2]))
