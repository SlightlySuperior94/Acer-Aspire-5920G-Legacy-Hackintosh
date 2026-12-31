#!/usr/bin/env python3
"""patch_resync.py <RehabMan 1.9.2 tree>: Synaptics packet resync for the 5920G (26 Nov 2026).

Owner (26 Nov 13:58): the trackpad is "still quite a bit noticably laggy". The 26 Nov logs on 10.9.5 have bursts of
"Unexpected byte0 / byte3 data" (780, 344, 138 and 77 lines) whenever the shared EC/KBC is busy (USB writes, a
Bluetooth reset, the WLAN switch). Stock 1.9.2 throws the byte at position 3 away even when it is the start of the next
packet, and keeps a half packet across a pause, so it can stay out of step for many packets.

- Byte 3 that looks like byte 0 (10xx0xxx) starts a new packet instead of being dropped: back in step at once.
- A half packet followed by more than 20 ms of silence is stale (bytes of one packet arrive about 1 ms apart): drop it
  and let the new byte start a packet.
- The two "Unexpected" lines are logged for the first 8 bad bytes, then every 512th, with a running total; the total
  is published as "5920G resync drops" on the trackpad (ioreg) from the work loop.
- Bad bytes no longer queue an empty packet for the work loop (it ignored them anyway).
"""
import sys, os

t = sys.argv[1]
cpp = os.path.join(t, 'VoodooPS2Trackpad', 'VoodooPS2SynapticsTouchPad.cpp')
h = os.path.join(t, 'VoodooPS2Trackpad', 'VoodooPS2SynapticsTouchPad.h')
s, hs = open(cpp).read(), open(h).read()

def rep(src, old, new, what):
    assert src.count(old) == 1, 'patch_resync: %s not found once' % what
    return src.replace(old, new)

hs = rep(hs, """    UInt32              _packetByteCount;
    UInt8               _lastdata;
""", """    UInt32              _packetByteCount;
    UInt8               _lastdata;
    uint64_t            _syncLastAbs;       // 5920G resync: time of the previous byte
    UInt32              _syncDrops;         // bytes thrown away to get back in step
    UInt32              _syncShown;         // last total published in ioreg
    void syncBad(int pos, UInt8 data);
""", 'header members')

s = rep(s, """    _packetByteCount = 0;
    _lastdata = 0;
    _touchPadModeByte = 0x80;""", """    _packetByteCount = 0;
    _lastdata = 0;
    _syncLastAbs = 0;
    _syncDrops = 0;
    _syncShown = 0;
    _touchPadModeByte = 0x80;""", 'init')

old = s[s.index('    // Ignore all bytes until we see the start of a packet, otherwise the'):s.index('#ifdef PACKET_DEBUG\n    if (_packetByteCount == 0)')]
assert 'Unexpected byte3 data' in old and old.count('return kPS2IR_packetReady;') == 2
s = s.replace(old, """    // 5920G resync (26 Nov): a half packet followed by more than 20 ms of silence lost a byte; start again here.
    uint64_t syncNow, syncGap;
    clock_get_uptime(&syncNow);
    absolutetime_to_nanoseconds(syncNow - _syncLastAbs, &syncGap);
    _syncLastAbs = syncNow;
    if (_packetByteCount && syncGap > 20000000ULL)
    {
        _syncDrops += _packetByteCount;
        _packetByteCount = 0;
    }

    // Ignore all bytes until we see the start of a packet, otherwise the
    // packets may get out of sequence and things will get very confusing.
    if (0 == _packetByteCount && (data & 0xc8) != 0x80)
    {
        syncBad(0, data);
        return kPS2IR_packetBuffering;
    }
    if (3 == _packetByteCount && (data & 0xc8) != 0xc0)
    {
        syncBad(3, data);
        _syncDrops += 3;
        _packetByteCount = 0;
        if ((data & 0xc8) != 0x80)
            return kPS2IR_packetBuffering;
        // 5920G: this byte is the start of the next packet; keep it as byte 0 (falls through)
    }

""")

s = rep(s, """void ApplePS2SynapticsTouchPad::packetReady()
{
""", """void ApplePS2SynapticsTouchPad::syncBad(int pos, UInt8 data)
{
    // primary interrupt context: keep it short, log only the first 8 and then every 512th
    _syncDrops++;
    if (_syncDrops <= 8 || (_syncDrops & 511) == 0)
        IOLog("%s: Unexpected byte%d data (%02x) from PS/2 controller (5920G resync, %u bytes dropped so far)\\n",
              getName(), pos, data, (unsigned)_syncDrops);
}

void ApplePS2SynapticsTouchPad::packetReady()
{
    if (_syncDrops != _syncShown)
    {
        _syncShown = _syncDrops;
        setProperty("5920G resync drops", _syncShown, 32);
    }
""", 'packetReady')

open(cpp, 'w').write(s)
open(h, 'w').write(hs)
print('patch_resync: ok')
