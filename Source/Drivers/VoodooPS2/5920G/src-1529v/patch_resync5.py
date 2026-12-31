#!/usr/bin/env python3
"""patch_resync5.py <tree>: tp38 / tp39, after patch_resync4.py. The Synaptics packet framing of interruptOccurred is replaced
by tp_resync5.h (same directory as this script; copied into the tree), which keeps the two half-packet rules that work
on the 5920G and adds a time test so a frame out of step by 1, 2 or 4 bytes cannot pass for many packets.

Why (r1529v): tp35-tp37 recover a lost 3-byte half at once, but after any other loss they slide to the first byte that
could start a packet; with a slowly moving finger the X / Y bytes keep their top bits, so the wrong frame keeps passing
the byte 0 / byte 3 tests and some packets of that touch carry a wrong W / X / Y / Z (two fingers read as one, one as
two). Host harness r1529v/tp39/sim/sim.cpp runs tp37's own interruptOccurred body and tp_resync5.h on the same streams.
At 1 % single-byte loss tp37 and tp39 both deliver about 98.5 % intact, but tp37 sends 1101 mixed packets (62 of them
breaking a two-finger scroll) and tp39 953 (10). (tp38's "tp37 11-38 %" was the harness's 8-packet scoring window
losing track after a long recovery, not tp37.) On pure half-packet loss both deliver all that was not lost.

tp39 fixes (review of tp38): no packet waits for a later byte (tp38 held an out-of-step packet for a 7th byte, so a
no-finger button release could be delivered at the next touch, seconds late); the framer starts in step at every reset
site (rs5_reset); the time guard no longer trips on correct frames with a stall before byte 3; "5920G resync" is
published at start (zeros); syncBad no longer adds to _syncDrops (rs5 counts every byte).

ioreg on the trackpad (all counts since boot): "5920G resync drops" (bytes thrown away), "5920G resync skips" (first
halves lost), "5920G resync pauses" {Kept, Dropped} as before, and "5920G resync" {Events, FirstHalfLost,
SecondHalfLost, FalseStarts, TimeGuard, Relaxed, Bit3, Flushed}, present from start. Bit3 is not a pad signature
(a slipped frame produces it too); Flushed stays 0 since tp39. The "Unexpected byteN" line is written once per
out-of-step episode (at most 4 a minute, tp37's limit), with the last 16 bytes and the ms before each."""
import sys, os, shutil
T = sys.argv[1]
HERE = os.path.dirname(os.path.abspath(__file__))
H = os.path.join(T, 'VoodooPS2Trackpad/VoodooPS2SynapticsTouchPad.h')
C = os.path.join(T, 'VoodooPS2Trackpad/VoodooPS2SynapticsTouchPad.cpp')
shutil.copyfile(os.path.join(HERE, 'tp_resync5.h'), os.path.join(T, 'VoodooPS2Trackpad/tp_resync5.h'))

def rep(path, a, b, count=1):
    s = open(path, encoding='latin-1').read()
    if b in s:
        return
    assert s.count(a) == count, (path, a[:80], s.count(a))
    open(path, 'w', encoding='latin-1').write(s.replace(a, b))

rep(H, '#define kPacketLength 6\n', '#define kPacketLength 6\n#include "tp_resync5.h"           // 5920G tp39 framing\n')
rep(H, '    UInt32              _syncLogN, _syncLogQuiet;   // lines this minute, lines held back\n',
       '    UInt32              _syncLogN, _syncLogQuiet;   // lines this minute, lines held back\n'
       '    RS5State            _rs5;               // 5920G tp39: packet framing (tp_resync5.h)\n'
       '    UInt32              _rs5Shown;          // events + drops last published\n'
       '    void rs5Publish();                      // "5920G resync" dictionary\n')
rep(C, '    _syncSkipsShown = 0;\n    _touchPadModeByte = 0x80;',
       '    _syncSkipsShown = 0;\n    memset(&_rs5, 0, sizeof(_rs5)); rs5_reset(&_rs5); _rs5Shown = 0;\n    _touchPadModeByte = 0x80;')

s = open(C, encoding='latin-1').read()
a = s.index('    // 5920G resync (26 Nov): a half packet followed by more than 20 ms of silence lost a byte; start again here.\n')
b = s.index('void ApplePS2SynapticsTouchPad::syncBad(int pos, UInt8 data)')
b = s.rindex('}\n', a, b)
new = r'''    // 5920G tp39 (patch_resync5.py): framing by tp_resync5.h. The byte history feeds the "Unexpected" line.
    uint64_t syncNow, syncGap;
    clock_get_uptime(&syncNow);
    absolutetime_to_nanoseconds(syncNow - _syncLastAbs, &syncGap);
    if (0 == _syncLastAbs)
        syncGap = 1000000000ULL;
    _syncLastAbs = syncNow;
    {
        uint64_t ms = syncGap / 1000000ULL;
        _syncHist[_syncHistN & 15] = data;
        _syncHistMs[_syncHistN & 15] = ms > 255 ? 255 : (UInt8)ms;
        _syncHistN++;
    }
    _rs5.extbtns = _extbtncount > 0;
    UInt8 out[12];
    int desync;
    UInt8 bad = 0;
    int np = rs5_byte(&_rs5, data, syncGap, out, &desync, &bad);
    _syncDrops = _rs5.drops;
    _syncSkips = _rs5.lone3;
    _syncGapKept = _rs5.gapKept;
    _syncGapDropped = _rs5.gapDropped;
    if (desync >= 0)
        syncBad(desync, bad);
    for (int i = 0; i < np; i++)
    {
        memcpy(_ringBuffer.head(), out + 6 * i, kPacketLength);
        _ringBuffer.advanceHead(kPacketLength);
    }
    _packetByteCount = _rs5.n;
    return np ? kPS2IR_packetReady : kPS2IR_packetBuffering;
'''
s = s[:a] + new + s[b:]
open(C, 'w', encoding='latin-1').write(s)

# syncBad no longer counts: rs5 counts every byte (tp38's rep() call here returned early, because its replacement text
# '    uint64_t ns;' already stood elsewhere in the file, so the line stayed and every "Unexpected" event counted twice)
s = open(C, encoding='latin-1').read()
a = s.index('void ApplePS2SynapticsTouchPad::syncBad(int pos, UInt8 data)')
k = '    _syncDrops++;\n    uint64_t ns;\n'
assert s.count(k) == 1 and s.index(k) > a, k
s = s.replace(k, '    uint64_t ns;\n')
open(C, 'w', encoding='latin-1').write(s)
# every place that clears the packet also clears the framing window (wake, mode byte, AA 00 reset)
s = open(C, encoding='latin-1').read()
for k in ('    _packetByteCount = 0;\n    _ringBuffer.reset();\n', '        _packetByteCount=0;\n        _ringBuffer.reset();\n'):
    assert s.count(k) == 1, k
    ind = k[:len(k) - len(k.lstrip(' '))]
    s = s.replace(k, k.replace('_ringBuffer.reset();\n', '_ringBuffer.reset();\n' + ind + 'rs5_reset(&_rs5);\n'))
open(C, 'w', encoding='latin-1').write(s)
rep(C, '''        _ringBuffer.advanceHead(kPacketLength);
        _packetByteCount = 0;
        return kPS2IR_packetReady;
    }
    _lastdata = data;''', '''        _ringBuffer.advanceHead(kPacketLength);
        _packetByteCount = 0;
        rs5_reset(&_rs5);
        return kPS2IR_packetReady;
    }
    _lastdata = data;''')
# publish the detail dictionary at start (zeros: a clean session still shows the build is loaded) and from the work loop
rep(C, '''    setProperty("HIDScrollResolutionY", _scrollresolution << 16, 32);
''', '''    setProperty("HIDScrollResolutionY", _scrollresolution << 16, 32);
    rs5Publish();                               // 5920G tp39: "5920G resync", zeros
''')
rep(C, '''void ApplePS2SynapticsTouchPad::packetReady()
{''', '''void ApplePS2SynapticsTouchPad::rs5Publish()
{
    _rs5Shown = _rs5.events + _rs5.drops + _rs5.gapFlushed;
    if (OSDictionary* r = OSDictionary::withCapacity(8))
    {
        const struct { const char* k; UInt32 v; } kv[] = {
            {"Events", _rs5.events}, {"FirstHalfLost", _rs5.lone3}, {"SecondHalfLost", _rs5.next0},
            {"FalseStarts", _rs5.falseStarts}, {"TimeGuard", _rs5.guardTrips}, {"Relaxed", _rs5.relaxed},
            {"Bit3", _rs5.bit3}, {"Flushed", _rs5.gapFlushed} };
        for (unsigned i = 0; i < sizeof(kv) / sizeof(kv[0]); i++)
            if (OSNumber* n = OSNumber::withNumber(kv[i].v, 32)) { r->setObject(kv[i].k, n); n->release(); }
        setProperty("5920G resync", r);
        r->release();
    }
}

void ApplePS2SynapticsTouchPad::packetReady()
{''')
rep(C, '''    // empty the ring buffer, dispatching each packet...
    while (_ringBuffer.count() >= kPacketLength)''', '''    if (_rs5.events + _rs5.drops + _rs5.gapFlushed != _rs5Shown)
        rs5Publish();
    // empty the ring buffer, dispatching each packet...
    while (_ringBuffer.count() >= kPacketLength)''')
# every reset site above now goes through rs5_reset (window empty, in step, outBytes 0)
s = open(C, encoding='latin-1').read()
assert s.count('rs5_reset(&_rs5);') == 4 and '_rs5.locked = 0' not in s and 'rs5Publish();' in s
assert s.count('_syncDrops++') == 0, s.count('_syncDrops++')
print('patch_resync5: ok')
