#!/usr/bin/env python3
"""patch_resync2.py <RehabMan 1.9.2 tree>: the 5920G resync keeps delayed half packets (2 Dec 2026), after patch_resync.py.

Owner (2 Dec 23:02): the trackpad on 10.9 "still isn't perfect or smooth", scrolling and gestures "could be much more
reliable". 226 desync events in the 20 Nov - 2 Dec logs: 49 % within 3 s of a 4-way button / strip packet, 23 % within
3 s of an SMC5920G thermal guard step, others in disk I/O bursts. The time between two bytes is measured when the
interrupt runs, so it is the host's delay as much as the wire's: a byte the KBC held while the machine was busy looks
the same as a lost one, and the 26 Nov rule (more than 20 ms of silence = stale half packet) threw good packets away.

- After a pause, the half packet is dropped only when the new byte can start a packet (10xx0xxx) and is not byte 3
  (that case is the byte-3 check's). Any other byte cannot be a packet start, so the old rule only lost it as well:
  now it continues the packet, and the byte-3 check still catches a real loss. Never worse than 1.5.x/26 Nov.
- The last 16 bytes and the ms before each are kept; the first 8 "Unexpected" lines print them, so the next logs say
  exactly what the pad sent around a desync.
- ioreg on the trackpad: "5920G resync pauses" = {Kept, Dropped}, how often a pause was ridden out or ended a packet.
"""
import sys, os

t = sys.argv[1]
cpp = os.path.join(t, 'VoodooPS2Trackpad', 'VoodooPS2SynapticsTouchPad.cpp')
h = os.path.join(t, 'VoodooPS2Trackpad', 'VoodooPS2SynapticsTouchPad.h')
s, hs = open(cpp, encoding='latin-1').read(), open(h, encoding='latin-1').read()

def rep(src, old, new, what):
    assert src.count(old) == 1, 'patch_resync2: %s not found once' % what
    return src.replace(old, new)

hs = rep(hs, """    UInt32              _syncShown;         // last total published in ioreg
""", """    UInt32              _syncShown;         // last total published in ioreg
    UInt32              _syncGapKept, _syncGapDropped, _syncGapShown;   // 5920G 2 Dec: pauses ridden out / ending a packet
    UInt8               _syncHist[16], _syncHistMs[16];                 // last bytes and the ms before each
    UInt32              _syncHistN;
""", 'header members')

s = rep(s, """    _syncShown = 0;
""", """    _syncShown = 0;
    _syncGapKept = _syncGapDropped = _syncGapShown = 0;
    _syncHistN = 0;
""", 'init')

s = rep(s, """    _syncLastAbs = syncNow;
    if (_packetByteCount && syncGap > 20000000ULL)
    {
        _syncDrops += _packetByteCount;
        _packetByteCount = 0;
    }
""", """    _syncLastAbs = syncNow;
    {
        uint64_t ms = syncGap / 1000000ULL;
        _syncHist[_syncHistN & 15] = data;
        _syncHistMs[_syncHistN & 15] = ms > 255 ? 255 : (UInt8)ms;
        _syncHistN++;
    }
    if (_packetByteCount && syncGap > 20000000ULL)
    {
        // 5920G 2 Dec: a pause ends the half packet only if this byte can start one (byte 3's own check is below)
        if ((data & 0xc8) == 0x80 && 3 != _packetByteCount)
        {
            _syncGapDropped++;
            _syncDrops += _packetByteCount;
            _packetByteCount = 0;
        }
        else
            _syncGapKept++;
    }
""", 'gap rule')

s = rep(s, """    _syncDrops++;
    if (_syncDrops <= 8 || (_syncDrops & 511) == 0)
        IOLog("%s: Unexpected byte%d data (%02x) from PS/2 controller (5920G resync, %u bytes dropped so far)\\n",
              getName(), pos, data, (unsigned)_syncDrops);
""", """    _syncDrops++;
    if (_syncDrops <= 8)
    {
        // 5920G 2 Dec: what came before, oldest first, as byte(ms since the byte before)
        char hist[16 * 9 + 1];
        int k = 0;
        UInt32 n = _syncHistN < 16 ? _syncHistN : 16;
        for (UInt32 i = _syncHistN - n; i != _syncHistN && k + 9 < (int)sizeof(hist); i++)
            k += snprintf(hist + k, sizeof(hist) - k, " %02x(%u)", _syncHist[i & 15], (unsigned)_syncHistMs[i & 15]);
        hist[k] = 0;
        IOLog("%s: Unexpected byte%d data (%02x) from PS/2 controller (5920G resync, %u bytes dropped so far; last bytes:%s)\\n",
              getName(), pos, data, (unsigned)_syncDrops, hist);
    }
    else if ((_syncDrops & 511) == 0)
        IOLog("%s: Unexpected byte%d data (%02x) from PS/2 controller (5920G resync, %u bytes dropped so far)\\n",
              getName(), pos, data, (unsigned)_syncDrops);
""", 'syncBad log')

s = rep(s, """        setProperty("5920G resync drops", _syncShown, 32);
    }
""", """        setProperty("5920G resync drops", _syncShown, 32);
    }
    if (_syncGapKept + _syncGapDropped != _syncGapShown)
    {
        _syncGapShown = _syncGapKept + _syncGapDropped;
        if (OSDictionary* g = OSDictionary::withCapacity(2))
        {
            if (OSNumber* n = OSNumber::withNumber(_syncGapKept, 32)) { g->setObject("Kept", n); n->release(); }
            if (OSNumber* n = OSNumber::withNumber(_syncGapDropped, 32)) { g->setObject("Dropped", n); n->release(); }
            setProperty("5920G resync pauses", g);
            g->release();
        }
    }
""", 'publish')

open(cpp, 'w', encoding='latin-1').write(s)
open(h, 'w', encoding='latin-1').write(hs)
print('patch_resync2: ok')
