#!/bin/sh
# Acer Aspire 5920G: the internal panel shows up as "Display" because its EDID (Samsung LTN154AT01, vendor 4ca3 product
# 3945) carries no name. A display override gives it the name Apple's own panels have, "Color LCD" (OS X localises it,
# e.g. "Colour LCD"). Only the name is overridden; resolution, colour and everything else stay the panel's own.
# 19 Nov: the EFI-side EDID injection (AAPL00,override-no-connect) was not picked up by the GeForce driver on 10.9.5,
# so this is the way.
# 21 Nov (on request): OS X builds
# the panel's "Color LCD" profile from the EDID's chromaticity, and this EDID's blue primary (0.155 / 0.155) is far
# greener than a real blue (sRGB 0.150 / 0.060). ColorSync then "corrects" every blue by adding red: the system blue
# 52,120,246 reaches the framebuffer as about 105,0,255 - purple on the panel, in screenshots and over screen sharing.
# The override now also carries the panel's EDID with the sRGB chromaticity (and "Color LCD" as its name
# descriptor), so the generated profile leaves sRGB content as it is - what Windows shows. Timings, size, vendor and
# product are the panel's own, so modes and saved display settings stay. The profile OS X made from the old EDID is
# moved to /Library/ColorSync/Profiles/Displays/old-5920G (it is made again at the next login). Run with sudo:  sudo sh install-display-name.command     Remove: sudo sh install-display-name.command remove
# 10.6 - 10.10: /System/Library/Displays/Overrides. 10.11+: /System/Library/Displays/Contents/Resources/Overrides, which
# System Integrity Protection must allow writing to; from 10.15 /Library/Displays/Contents/Resources/Overrides is used.
if [ "$(id -u)" != 0 ]; then echo "Run with sudo."; exit 1; fi
V=$(sw_vers -productVersion); MAJ=${V%%.*}; R=${V#*.}; MIN=${R%%.*}
if [ "$MAJ" != 10 ] || [ "$MIN" -ge 15 ]; then D=/Library/Displays/Contents/Resources/Overrides
elif [ "$MIN" -ge 11 ]; then D=/System/Library/Displays/Contents/Resources/Overrides
else D=/System/Library/Displays/Overrides; fi
T="$D/DisplayVendorID-4ca3"; F="$T/DisplayProductID-3945"
if [ "$1" = remove ]; then
    rm -f "$F"; rmdir "$T" 2>/dev/null
    echo "Display name override removed. Log out and back in."
    exit 0
fi
mkdir -p "$T" 2>/dev/null || { echo "Cannot write to $D (System Integrity Protection?). Nothing changed."; exit 1; }
cat > "$F" <<'PLIST' || { echo "Cannot write $F. Nothing changed."; exit 1; }
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>DisplayProductID</key>
	<integer>14661</integer>
	<key>DisplayProductName</key>
	<string>Color LCD</string>
	<key>DisplayVendorID</key>
	<integer>19619</integer>
	<key>IODisplayEDID</key>
	<data>AP///////wBMo0U5AAAAAAARAQOAIRV4Cu6Ro1RMmSYPUFQAAAABAQEBAQEBAQEBAQEBAQEB7hoAgFAgEDAQMBMAS88QAAAZAAAADwAAAAAAAAAAACOHAmQAAAAA/ABDb2xvciBMQ0QKICAgAAAA/gAxNTRBVDAxLTAwMQogAE0=</data>
</dict>
</plist>
PLIST
chown -R root:wheel "$T"; chmod 755 "$T"; chmod 644 "$F"
echo "Display override installed (name Color LCD, sRGB colour description): $F"
# the profile OS X generated from the old EDID: made again from the new one at the next login
PD=/Library/ColorSync/Profiles/Displays
if [ -d "$PD" ] && [ -x /usr/bin/python ]; then
    /usr/bin/python - "$PD" <<'PYX2'
import os, sys, struct
d = sys.argv[1]; old = os.path.join(d, 'old-5920G'); moved = 0
for f in os.listdir(d):
    p = os.path.join(d, f)
    if not f.lower().endswith('.icc') or not os.path.isfile(p):
        continue
    b = open(p, 'rb').read()
    if len(b) < 132 or b[36:40] != 'acsp'.encode('ascii'):
        continue
    hit = False
    n = struct.unpack('>I', b[128:132])[0]
    for i in range(min(n, 64)):
        sig, off, ln = struct.unpack('>4sII', b[132 + 12 * i:144 + 12 * i])
        if sig == 'mmod'.encode('ascii') and off + 16 <= len(b):
            ven, mod = struct.unpack('>II', b[off + 8:off + 16])
            hit = ven == 0x4ca3 and mod == 0x3945
    if hit:
        if not os.path.isdir(old):
            os.mkdir(old)
        os.rename(p, os.path.join(old, f)); moved += 1
print('%d generated profile(s) of this panel moved to %s' % (moved, old))
PYX2
fi
echo "Log out and back in (or restart). Displays preferences and System Information show the panel by name, and its"
echo "Color LCD profile no longer turns blues purple. A profile you picked yourself stays picked: choose \"Color LCD\" or"
echo "one of the Acer 5920G profiles (21 Nov versions) in System Preferences > Displays > Color."
