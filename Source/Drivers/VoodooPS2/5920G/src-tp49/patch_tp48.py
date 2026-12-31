#!/usr/bin/env python3
"""patch_tp48.py <tree>: tp48, logging only. <tree> is the tp47 tree (src-tp43 + patch_tp44..47) or the tp46 tree
(src-tp43 + patch_tp44..46); every anchor is in both, and a tree that already has tp48 is refused untouched.

Owner, 10 Dec: the valve tripped on a cool, idle 10.9 machine (1415 intra-packet gaps <= 2 ms against 1786 of 3-6 ms
before the trip). To line a trip up with SMC5920G's per-second EC call sums, tp48 keeps the fast (<= 2 ms) and slow
(3 ms or more, the valve's own split) intra-packet gap counts per whole uptime second (mach absolute time in whole
seconds since boot, the clock SMC5920G uses; it stops in sleep) and, at each valve trip, logs the last 10 such seconds
plus the second in progress, and publishes the same ring as "5920G gaps at trip".

  - interruptOccurred is not touched: it already counts _btIntra[] (tp41). The per-second split is made in btTick, which
    packetReady (workloop) calls after every batch of packets, before btTick's 1 s rate limit, so every second with
    packets gets its own record. A second with no packets gets none.
  - The log line and the ioreg dictionary are written in rateValve (workloop, called from btTick), once per trip.
  - Nothing else changes: no timer, no event source, no power call; the valve, the probe and every earlier log line
    are as before (asserted below). New members go last in the class, so no earlier field moves."""
import sys, os

t = sys.argv[1]
H = 'VoodooPS2Trackpad/VoodooPS2SynapticsTouchPad.h'
C = 'VoodooPS2Trackpad/VoodooPS2SynapticsTouchPad.cpp'
src = {}
for rel in (H, C):
    src[rel] = open(os.path.join(t, rel), encoding='latin-1').read()
    assert 'tp48' not in src[rel], 'patch_tp48: %s already has tp48' % rel

def patch(rel, pairs):
    s = src[rel]
    for a, b in pairs:
        assert s.count(a) == 1, 'patch_tp48: %s: %r not found once' % (rel, a[:60])
        s = s.replace(a, b)
    src[rel] = s

patch(H, [
("protected:\n\tvirtual IOItemCount buttonCount();\n",
 "    UInt32              _gsSec, _gsF0, _gsS0, _gsFL, _gsSL;     // tp48: uptime s being summed, gap counts at its start / last tick\n"
 "    UInt32              _gsT[10], _gsF[10], _gsS[10], _gsN;     // tp48: last 10 seconds with gaps: uptime s, <= 2 ms, >= 3 ms\n"
 "protected:\n\tvirtual IOItemCount buttonCount();\n"),
])

patch(C, [
# init
("\n    _syncShown = 0;\n",
 "\n    _syncShown = 0;\n    _gsSec = _gsF0 = _gsS0 = _gsFL = _gsSL = _gsN = 0;   // tp48\n"),
# btTick (workloop): split the existing counters by whole uptime second, before the 1 s rate limit
("void ApplePS2SynapticsTouchPad::btTick()\n{\n    uint64_t now, ns;\n    clock_get_uptime(&now);\n",
 "void ApplePS2SynapticsTouchPad::btTick()\n{\n    uint64_t now, ns;\n    clock_get_uptime(&now);\n"
 "    {\n"
 "        // tp48: fast / slow intra-packet gaps per whole uptime second (mach absolute time, as SMC5920G counts its EC\n"
 "        // calls); the gaps counted since the last call belong to this second. Workloop; interruptOccurred unchanged\n"
 "        absolutetime_to_nanoseconds(now, &ns);\n"
 "        UInt32 sec = (UInt32)(ns / 1000000000ULL);\n"
 "        if (sec != _gsSec)\n"
 "        {\n"
 "            if (_gsFL != _gsF0 || _gsSL != _gsS0)\n"
 "            {\n"
 "                UInt32 i = _gsN++ % 10;\n"
 "                _gsT[i] = _gsSec; _gsF[i] = _gsFL - _gsF0; _gsS[i] = _gsSL - _gsS0;\n"
 "            }\n"
 "            _gsSec = sec; _gsF0 = _gsFL; _gsS0 = _gsSL;\n"
 "        }\n"
 "        _gsFL = _btIntra[0]; _gsSL = _btIntra[1] + _btIntra[2];\n"
 "    }\n"),
# rateValve: after the trip line, the ring (log + ioreg), once per trip
('"10 or more resync events in 10 s", (unsigned)_rateTrips, (unsigned)_rateWait);\n    setTouchpadModeByte();\n',
 '"10 or more resync events in 10 s", (unsigned)_rateTrips, (unsigned)_rateWait);\n'
 "    {\n"
 "        // tp48: the last 10 seconds with intra-packet gaps, oldest first, then the trip second so far (workloop, once\n"
 "        // per trip); uptime s = whole seconds of mach absolute time, the clock of SMC5920G's per-second EC sums\n"
 "        char gs[320];\n"
 "        UInt32 n = _gsN < 10 ? _gsN : 10, k = 0;\n"
 "        OSDictionary* g = OSDictionary::withCapacity(5);\n"
 "        OSArray* at = OSArray::withCapacity(11);\n"
 "        OSArray* af = OSArray::withCapacity(11);\n"
 "        OSArray* as = OSArray::withCapacity(11);\n"
 "        for (UInt32 m = n + 1; m; m--)\n"
 "        {\n"
 "            UInt32 i = (_gsN - (m - 1)) % 10;\n"
 "            UInt32 ts = m > 1 ? _gsT[i] : _gsSec, f = m > 1 ? _gsF[i] : _gsFL - _gsF0, sl = m > 1 ? _gsS[i] : _gsSL - _gsS0;\n"
 "            if (k < sizeof(gs))\n"
 "                k += snprintf(gs + k, sizeof(gs) - k, m > 1 ? \" %u:%u/%u\" : \"; trip s %u:%u/%u\", (unsigned)ts,\n"
 "                              (unsigned)f, (unsigned)sl);\n"
 "#define GS(a, v) if (a) if (OSNumber* x = OSNumber::withNumber((v), 32)) { a->setObject(x); x->release(); }\n"
 "            GS(at, ts) GS(af, f) GS(as, sl)\n"
 "#undef GS\n"
 "        }\n"
 "        IOLog(\"%s: 5920G byte timing: trip %u, intra-packet gaps per uptime s (s:<=2ms/>=3ms):%s\\n\", getName(),\n"
 "              (unsigned)_rateTrips, gs);\n"
 "        if (g)\n"
 "        {\n"
 "            if (OSNumber* x = OSNumber::withNumber(_rateTrips, 32)) { g->setObject(\"Trip\", x); x->release(); }\n"
 "            if (OSNumber* x = OSNumber::withNumber(_gsSec, 32)) { g->setObject(\"Trip uptime s\", x); x->release(); }\n"
 "            if (at) g->setObject(\"Uptime s\", at);\n"
 "            if (af) g->setObject(\"Intra <=2ms\", af);\n"
 "            if (as) g->setObject(\"Intra >=3ms\", as);\n"
 "            setProperty(\"5920G gaps at trip\", g);\n"
 "            g->release();\n"
 "        }\n"
 "        if (at) at->release();\n"
 "        if (af) af->release();\n"
 "        if (as) as->release();\n"
 "    }\n"
 "    setTouchpadModeByte();\n"),
])

# interrupt context stays free of logging and of the new members (tp41 rule)
s = src[C]
for f in ('PS2InterruptResult ApplePS2SynapticsTouchPad::interruptOccurred(UInt8 data)\n{',
          'void ApplePS2SynapticsTouchPad::syncBad(int pos, UInt8 data)\n{'):
    a = s.index(f)
    body = '\n'.join(l.split('//')[0] for l in s[a:s.index('\n}\n', a)].split('\n'))
    for bad in ('IOLog', 'snprintf', 'btTick', 'btPublish', 'rateProbe', 'rateValve', '_gs', 'OSArray', 'setProperty'):
        assert bad not in body, 'patch_tp48: %s in %s' % (bad, f.split('(')[0])
# the new code lives only in btTick (counting) and rateValve (output)
for name in ('_gsN++', 'setProperty("5920G gaps at trip"', 'intra-packet gaps per uptime s'):
    assert s.count(name) == 1, name
assert s.index('_gsN++') > s.index('void ApplePS2SynapticsTouchPad::btTick()') and \
       s.index('_gsN++') < s.index('void ApplePS2SynapticsTouchPad::rateValve(')
a = s.index('void ApplePS2SynapticsTouchPad::rateValve('); b = s.index('void ApplePS2SynapticsTouchPad::rateProbe(')
assert a < s.index('setProperty("5920G gaps at trip"') < b
# every earlier log line is still there once (tp47's two only in a tp47 tree)
for line in ('stay at 40/s', 'did not cure', '80 pps rate bit set again', '80 pps rate bit cleared'):
    assert s.count(line) == 1, line
if '_rateProbeRes' in s:
    for line in ('probe %u held', 'probe %u failed'):
        assert s.count(line) == 1, line
for rel in (H, C):
    open(os.path.join(t, rel), 'w', encoding='latin-1').write(src[rel])
print('patch_tp48: ok (%s tree)' % ('tp47' if '_rateProbeRes' in s else 'tp46'))
