#!/usr/bin/env python3
"""patch_tp49.py <tree>: tp49. <tree> is a tp46, tp47 or tp48 tree (src-tp43 + patch_tp44..46, + patch_tp47, + patch_tp48).
A tp46 or tp47 tree is first brought to tp48 with patch_tp47.py / patch_tp48.py, taken from this script's directory or
from ../tp47 and ../tp48; a tree that already has tp49 is refused untouched.

Owner, first boot on the 1530 zip (10.9.5, tp47): "80 pps rate bit cleared (40 pps ...)" at 11:50:23, then "the lower
rate did not cure the slow bytes" at 11:50:38, and the pad stayed at 40 pps. 10.8 stays at 80 healthy; on 10.9 the slow
gaps are not cured by 40 pps, so 40 only costs smoothness.

tp49, all in btTick (workloop, packetReady):
  - "did not cure" (slow gaps still dominate 5 active s at 40) now also asks for 80 pps back. The rate is set back at the
    next idle second, the same test as tp47's probe (no resync, no finger packet or a pause, and the last dispatched
    packet has Z 0, _btLastZ), so the rate never changes with a finger down. The mode byte goes back exactly as
    rateProbe does it (rate bit, setTouchpadModeByte, byte count and ring reset, btPublish), with one log line.
  - After that the slow-gap trip may not fire for a back-off of active seconds at 80 (the resync trip stays armed; a
    resync trip ends the back-off and, being why 2, never asks for a restore, so it runs tp48's 40 + probe cycle): 300 the first time, doubled each time 40
    again does not cure, capped at 1800 (tp47's rule, _rateOffWait >= 900 ? 1800 : * 2). It goes back to 300 when a clean
    stretch at 40 makes a probe due (40 did cure). The end of the back-off is logged once. Back-off seconds do not
    count in _rateHighN (the probe window), so a later trip cannot take them for a held probe.
  - Review 2: after the first restore, a later one comes only if 80 lost no bytes (no resync event) between the last
    restore and the trip (_rateBackY = _syncBadN at the restore, against rateValve's _btPreSyncN); otherwise the pad
    stays at 40 (logged once per trip) and tp48's probe cycle takes over. A restore also zeroes _rateHighN.
  - Review 3: rateProbe also sets _rateBackY = _syncBadN, so the test counts only resyncs since the last return to 80
    (restore or probe); resyncs at 80 before a held probe no longer refuse a later restore.
  - Probe, trip lines, "did not cure", "stay at 40/s", the probe results and tp48's trip ring are unchanged; the new members go
    last in the class. No timer, event source, power call or assertion, so nothing can keep the machine awake."""
import sys, os, subprocess

t = sys.argv[1]
H = 'VoodooPS2Trackpad/VoodooPS2SynapticsTouchPad.h'
C = 'VoodooPS2Trackpad/VoodooPS2SynapticsTouchPad.cpp'
here = os.path.dirname(os.path.abspath(__file__))

def rd(rel): return open(os.path.join(t, rel), encoding='latin-1').read()
for rel in (H, C):
    assert 'tp49' not in rd(rel), 'patch_tp49: %s already has tp49' % rel

def run(v):
    for d in (here, os.path.join(here, '..', 'tp%d' % v)):
        p = os.path.join(d, 'patch_tp%d.py' % v)
        if os.path.exists(p):
            subprocess.run([sys.executable, '-I', p, t], check=True)
            return
    sys.exit('patch_tp49: tree needs patch_tp%d.py first, not found next to this script or in ../tp%d' % (v, v))
base = 48
if '_rateProbeRes' not in rd(H):
    base = 46; run(47)
if 'tp48' not in rd(H):
    base = min(base, 47); run(48)

src = {rel: rd(rel) for rel in (H, C)}
def patch(rel, pairs):
    s = src[rel]
    for a, b in pairs:
        assert s.count(a) == 1, 'patch_tp49: %s: %r not found once' % (rel, a[:60])
        s = s.replace(a, b)
    src[rel] = s

patch(H, [
("    UInt32              _gsT[10], _gsF[10], _gsS[10], _gsN;     // tp48: last 10 seconds with gaps: uptime s, <= 2 ms, >= 3 ms\n",
 "    UInt32              _gsT[10], _gsF[10], _gsS[10], _gsN;     // tp48: last 10 seconds with gaps: uptime s, <= 2 ms, >= 3 ms\n"
 "    UInt8               _rateBack;                              // tp49: 40 pps did not cure: back to 80 at the next idle second\n"
 "    UInt32              _rateBacks, _rateOffLeft, _rateOffWait; // tp49: restores, active s at 80 before the valve may trip, back-off\n"
 "    UInt32              _rateBackY;                             // tp49: _syncBadN at the last restore\n"),
])

patch(C, [
# init
("    _gsSec = _gsF0 = _gsS0 = _gsFL = _gsSL = _gsN = 0;   // tp48\n",
 "    _gsSec = _gsF0 = _gsS0 = _gsFL = _gsSL = _gsN = 0;   // tp48\n"
 "    _rateBack = 0;                              // tp49\n"
 "    _rateBacks = _rateOffLeft = _rateBackY = 0;\n"
 "    _rateOffWait = 300;\n"),
# a clean stretch at 40 made a probe due: 40 did cure, so the next restore back-off starts at 300 again
("                            _rateDue = 1;       // tp45: due; performed at the first idle second, never mid-gesture\n",
 "                        {\n"
 "                            _rateDue = 1;       // tp45: due; performed at the first idle second, never mid-gesture\n"
 "                            _rateOffWait = 300; // tp49: 40 cured this time; the restore back-off starts again\n"
 "                        }\n"),
# idle second: a pending restore goes first, through the probe's own idle test (never with a finger down)
("            if (_rateDue && sync == _btRY[p] && !_btLastZ &&\n"
 "                (df + ds < 60 || touch == _btTouchAt || span >= 2000000000ULL))\n"
 "            {\n"
 "                // tp45: idle second (no finger activity, no resync): the mode byte write cannot cut a gesture\n"
 "                _rateDue = 0;\n",
 "            if ((_rateDue || _rateBack) && sync == _btRY[p] && !_btLastZ &&\n"
 "                (df + ds < 60 || touch == _btTouchAt || span >= 2000000000ULL))\n"
 "            {\n"
 "                // tp45: idle second (no finger activity, no resync): the mode byte write cannot cut a gesture\n"
 "                _rateDue = 0;\n"
 "                if (_rateBack)\n"
 "                {\n"
 "                    // tp49: 40 pps did not cure the slow bytes, so it only costs smoothness: 80 pps again, set the way\n"
 "                    // rateProbe sets it, and the valve stays off for _rateOffLeft active s at 80 (workloop, once)\n"
 "                    _rateBack = 0;\n"
 "                    if (_rateWant)\n"
 "                    {\n"
 "                        _rateLow = 0;\n"
 "                        _rateWhy = 0;\n"
 "                        _rateBacks++;\n"
 "                        _rateBackY = _syncBadN;     // resyncs seen at 80 after this restore refuse the next one\n"
 "                        _rateOffLeft = _rateOffWait;\n"
 "                        _rateOffWait = _rateOffWait >= 900 ? 1800 : _rateOffWait * 2;   // tp47's back-off, cap 30 min\n"
 "                        _rateHighN = 0;\n"
 "                        _btRN = 0;\n"
 "                        _btSlowRun = 0;\n"
 "                        _touchPadModeByte |= 1<<6;\n"
 "                        IOLog(\"%s: 5920G trackpad: 40/s did not cure the slow bytes; 80 pps rate bit set again (restore %u), \"\n"
 "                              \"valve off for %u active s at 80/s\\n\", getName(), (unsigned)_rateBacks, (unsigned)_rateOffLeft);\n"
 "                        setTouchpadModeByte();\n"
 "                        _packetByteCount = 0;\n"
 "                        _ringBuffer.reset();\n"
 "                        btPublish();\n"
 "                        return;\n"
 "                    }\n"
 "                }\n"),
# "did not cure": ask for 80 back (performed at the idle test above, on a later tick)
("                      \"the lower rate did not cure the slow bytes\\n\", getName());\n"
 "                btPublish();\n",
 "                      \"the lower rate did not cure the slow bytes\\n\", getName());\n"
 "                // tp49: back to 80 at the next idle second, after a slow-gap trip only; after the first restore only if\n"
 "                // 80 lost no bytes (no resync) between the last restore and this trip (rateValve sets _btPreSyncN)\n"
 "                _rateBack = 1 == _rateWhy && (!_rateBacks || _btPreSyncN == _rateBackY);\n"
 "                if (1 == _rateWhy && !_rateBack)\n"
 "                    IOLog(\"%s: 5920G trackpad: 40/s did not cure, but 80/s lost bytes after the last restore: staying at 40\\n\",\n"
 "                          getName());\n"
 "                btPublish();\n"),
# at 80: the back-off counts active seconds
("            _rateHighN++;                       // tp44: backoff window after a probe\n",
 "            if (_rateOffLeft)                   // tp49: back-off seconds do not count toward the probe window\n"
 "            {\n"
 "                if (!--_rateOffLeft)\n"
 "                    IOLog(\"%s: 5920G trackpad: restore %u: back-off over, the valve may trip again\\n\", getName(),\n"
 "                          (unsigned)_rateBacks);\n"
 "            }\n"
 "            else\n"
 "                _rateHighN++;                   // tp44: backoff window after a probe\n"),
# the slow-gap trip does not fire during the back-off; the resync trip (why 2) stays armed, as in tp48
("    if (_rateLow || !(_touchPadModeByte & (1<<6)))\n        return;\n    if (_btSlowRun >= 5)\n        rateValve(1);\n",
 "    if (_rateLow || !(_touchPadModeByte & (1<<6)))\n        return;\n"
 "    if (_btSlowRun >= 5 && !_rateOffLeft)       // tp49: no slow-gap trip during a restore back-off\n"
 "        rateValve(1);\n"),
# a trip (a resync trip during the back-off) ends the back-off; with why 2 no restore follows (tp48 behaviour)
("    _rateWhy = why;\n",
 "    _rateWhy = why;\n"
 "    _rateOffLeft = 0;                           // tp49\n"),
# review 3: a probe is a return to 80 too, so the restore test counts resyncs since it, not since an older restore
("    _rateHighN = 0;\n    _btRN = 0;\n    _btSlowRun = 0;\n    _touchPadModeByte |= 1<<6;\n",
 "    _rateHighN = 0;\n"
 "    _rateBackY = _syncBadN;                     // a later restore looks at resyncs since this return to 80 only\n"
 "    _btRN = 0;\n    _btSlowRun = 0;\n    _touchPadModeByte |= 1<<6;\n"),
# ioreg
("BT(\"Rate clean s\", (UInt32)(ns / 1000000000ULL))\n",
 "BT(\"Rate clean s\", (UInt32)(ns / 1000000000ULL))\n"
 "        BT(\"Rate restores\", _rateBacks) BT(\"Rate restore pending\", _rateBack)   // tp49\n"
 "        BT(\"Valve off active s left\", _rateOffLeft) BT(\"Restore back-off s\", _rateOffWait)\n"),
])

s = src[C]
# interrupt context stays free of logging and of the new members (tp41 rule)
for f in ('PS2InterruptResult ApplePS2SynapticsTouchPad::interruptOccurred(UInt8 data)\n{',
          'void ApplePS2SynapticsTouchPad::syncBad(int pos, UInt8 data)\n{'):
    a = s.index(f)
    body = '\n'.join(l.split('//')[0] for l in s[a:s.index('\n}\n', a)].split('\n'))
    for bad in ('IOLog', 'snprintf', 'btTick', 'btPublish', 'rateProbe', 'rateValve', '_gs', '_rateBack', '_rateOff',
                'OSArray', 'setProperty', '_touchPadModeByte'):
        assert bad not in body, 'patch_tp49: %s in %s' % (bad, f.split('(')[0])
# the rate changes only in btTick's idle branch (restore), rateValve and rateProbe, as before plus the restore
a = s.index('void ApplePS2SynapticsTouchPad::btTick()'); b = s.index('void ApplePS2SynapticsTouchPad::rateValve(')
assert s.count('(restore %u)') == 1 and a < s.index('(restore %u)') < b
assert s.count('_rateBack = 1 == _rateWhy && (!_rateBacks || _btPreSyncN == _rateBackY);') == 1
assert s.count('_rateBackY = _syncBadN;') == 2 and s.count('80/s lost bytes after the last restore') == 1 and s.count('_rateOffLeft = _rateOffWait;') == 1
i = s.index('if ((_rateDue || _rateBack) && sync == _btRY[p] && !_btLastZ &&')
assert i < s.index('_touchPadModeByte |= 1<<6;', i) < s.index('(restore %u)') < s.index('rateProbe(ns);', i)
# every earlier log line is still there once
for line in ('stay at 40/s', 'did not cure the slow bytes\\n', '80 pps rate bit set again (probe', '80 pps rate bit cleared',
             'probe %u held', 'probe %u failed', 'intra-packet gaps per uptime s'):
    assert s.count(line) == 1, line
for rel in (H, C):
    open(os.path.join(t, rel), 'w', encoding='latin-1').write(src[rel])
print('patch_tp49: ok (tp%d tree)' % base)
