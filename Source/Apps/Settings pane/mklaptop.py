#!/usr/bin/env python3
"""mklaptop.py Acer_Laptop.icns Laptop.icns - the pane header's laptop picture: the owner's icns (Acer icons/Acer_Laptop)
cut down to the elements a 48-point image view can use (16-128 px and their @2x), byte for byte, no re-encoding."""
import struct, sys
KEEP = {b'is32', b's8mk', b'il32', b'l8mk', b'ih32', b'h8mk', b'it32', b't8mk', b'ic07', b'ic11', b'ic12'}
d = open(sys.argv[1], 'rb').read()
assert d[:4] == b'icns' and struct.unpack('>I', d[4:8])[0] == len(d)
i, out = 8, []
while i < len(d):
    t, n = d[i:i + 4], struct.unpack('>I', d[i + 4:i + 8])[0]
    if t in KEEP:
        out.append(d[i:i + n])
    i += n
body = b''.join(out)
open(sys.argv[2], 'wb').write(b'icns' + struct.pack('>I', len(body) + 8) + body)
print(sys.argv[2], len(body) + 8, 'bytes,', len(out), 'elements')
