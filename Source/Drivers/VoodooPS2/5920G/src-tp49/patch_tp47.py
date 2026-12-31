#!/usr/bin/env python3
"""patch_tp47.py <tree = src-tp43 + patch_tp44.py + patch_tp45.py + patch_tp46.py>: tp47.

Owner log 10 Dec: 9 valve trips, 7 "did not cure", and once at 40 packets/s the pad never went back to 80. In tp46 the
clean stretch at 40 pps restarted on ANY active second with 25 % or more slow gaps or a single resync (btTick), and a
stretch that did reach the wait was thrown away again when its slow share was 10 % or more. On this pad 40 pps is itself
slow (that is what "did not cure" says), so neither test can pass and rateProbe never runs; the backoff (up to 3600 s of
unbroken clean time) only made it worse.

tp47, all in btTick / rateValve / rateProbe (workloop, packetReady):
  - the stretch restarts only where the valve itself would trip at 80: slow gaps dominating 5 active seconds in a row
    (_btSlow40Run >= 5) or 10 or more resync events in 10 s (_btSync10); every other active second just counts;
  - at the wait (300 s, at least 60 active s) the stretch is due when its slow share is under the valve's threshold
    (slow gaps do not dominate: S * 2 < F + S); the probe still waits for the next idle second (tp45);
  - the idle second: tp45 only took a tick whose byte gaps since the previous tick were < 60, i.e. a pause that began
    within ~0.3 s of the previous tick; a pause later than that, or a pad streaming finger-off (Z 0) packets, never
    qualified, so a due probe could stay pending for hours. tp47 also takes a tick that comes 2 s or more after the
    previous one (no packet for a second or more) and a tick in which no packet had Z > 0 (_btTouchN, counted in
    packetReady's dispatch loop, workloop, not in interruptOccurred); every idle clause also needs the last
    dispatched packet to have Z 0 (_btLastZ, set next to _btTouchN), so the probe never fires with a finger down;
  - a probe that trips the valve again within 600 active seconds at 80 doubles the wait, capped at 1800 s (was 3600);
  - one line per probe result: "probe N failed ..." from rateValve or "probe N held ..." after 600 active s at 80.
The probe line, the trip line, "did not cure" and tp46's "stay at 40/s" are unchanged. The framer and interrupt context
are unchanged; the new member goes last in the class, so no earlier field moves."""
import sys, os

t = sys.argv[1]
H = 'VoodooPS2Trackpad/VoodooPS2SynapticsTouchPad.h'
C = 'VoodooPS2Trackpad/VoodooPS2SynapticsTouchPad.cpp'

def patch(rel, pairs):
    p = os.path.join(t, rel)
    s = open(p, encoding='latin-1').read()
    for a, b in pairs:
        assert s.count(a) == 1, 'patch_tp47: %s: %r not found once' % (rel, a[:60])
        s = s.replace(a, b)
    open(p, 'w', encoding='latin-1').write(s)

patch(H, [
("    UInt8               _rateHoldLog;                           // tp46: \"stay at 40/s\" logged since the last probe\n",
 "    UInt8               _rateHoldLog;                           // tp46: \"stay at 40/s\" logged since the last probe\n"
 "    UInt8               _rateProbeRes;                          // tp47: the last probe's result is not logged yet\n"
 "    UInt32              _btTouchN, _btTouchAt;                  // tp47: finger packets (Z > 0), count at the last tick\n"
 "    UInt8               _btLastZ;                               // tp47: Z of the last dispatched packet (probe needs 0)\n"),
])

patch(C, [
# init
("    _rateHoldLog = 0;\n    _syncShown = 0;\n",
 "    _rateHoldLog = 0;\n    _rateProbeRes = 0;\n    _btTouchN = _btTouchAt = 0;\n    _btLastZ = 0;\n    _syncShown = 0;\n"),
# packetReady (workloop): count finger packets; byte 3 is Z in absolute mode
("            dispatchEventsWithPacket(_ringBuffer.tail(), kPacketLength);\n"
 "            if ((++_btPubN & 127) == 0)\n",
 "            dispatchEventsWithPacket(_ringBuffer.tail(), kPacketLength);\n"
 "            _btLastZ = packet[2];               // tp47: btTick probes only while the last packet had Z 0\n"
 "            if (packet[2])\n"
 "                _btTouchN++;                    // tp47: finger on (Z > 0); btTick's idle test\n"
 "            if ((++_btPubN & 127) == 0)\n"),
("    UInt32 fast = _btIntra[0], slow = _btIntra[1] + _btIntra[2], sync = _syncBadN;\n",
 "    UInt32 fast = _btIntra[0], slow = _btIntra[1] + _btIntra[2], sync = _syncBadN, touch = _btTouchN;\n"),
# idle second: also a second of finger-off packets (the pad streams Z 0 packets), not only one with < 60 gaps
("            else if (_rateDue && sync == _btRY[p])\n",
 "            // tp47: idle also when no packet came for a second or more (this tick is the first after a pause; ticks\n"
 "            // come about every second while bytes flow) or every packet since the last tick had Z 0 (no finger).\n"
 "            // Every clause also needs the last dispatched packet (the one this tick runs after) to have Z 0: the\n"
 "            // first packet after a pause is often a finger landing, and the mode byte write must not cut it\n"
 "            uint64_t span;\n"
 "            absolutetime_to_nanoseconds(now - _btRT[p], &span);\n"
 "            if (_rateDue && sync == _btRY[p] && !_btLastZ &&\n"
 "                (df + ds < 60 || touch == _btTouchAt || span >= 2000000000ULL))\n"),
# stale comment (tp45 wording; tp47 holds only when slow gaps dominate)
("                            // long enough but 10 % or more slow overall: start again (published once per stretch)\n",
 "                            // long enough but slow gaps dominate (half or more): start again (published once per stretch)\n"),
("    _btRT[r] = now; _btRB[r] = _btBytes; _btRP[r] = _btPkts; _btRF[r] = fast; _btRS[r] = slow; _btRY[r] = sync;\n",
 "    _btRT[r] = now; _btRB[r] = _btBytes; _btRP[r] = _btPkts; _btRF[r] = fast; _btRS[r] = slow; _btRY[r] = sync;\n"
 "    _btTouchAt = touch;\n"),
# btTick at 40: the stretch breaks only at the valve's own trip conditions
("                // tp44: clean stretch: < 25 % slow gaps and no resync in every active second\n"
 "                if ((uint64_t)ds * 4 >= df + ds || sync != _btRY[p])\n",
 "                // tp47: the stretch restarts only where the valve would trip at 80 (slow gaps dominating 5 active s\n"
 "                // in a row, or 10 resync events in 10 s); tp44 restarted it on any 25 %-slow or resync second, which a\n"
 "                // pad that is still slow at 40 always has, so the probe never came\n"
 "                if (_btSlow40Run >= 5 || _btSync10 >= 10)\n"),
# due when the stretch's slow share is under the valve's threshold (was 10 %)
("                        if ((uint64_t)_rateCleanS * 10 < (uint64_t)_rateCleanF + _rateCleanS)\n",
 "                        if ((uint64_t)_rateCleanS * 2 < (uint64_t)_rateCleanF + _rateCleanS)   // tp47: slow does not dominate\n"),
# btTick at 80: result line for a probe that held
("            _rateHighN++;                       // tp44: backoff window after a probe\n",
 "            _rateHighN++;                       // tp44: backoff window after a probe\n"
 "            if (_rateProbeRes && _rateHighN >= 600)\n"
 "            {\n"
 "                // tp47: workloop, once per probe\n"
 "                _rateProbeRes = 0;\n"
 "                IOLog(\"%s: 5920G trackpad: probe %u held, 80/s for 600 active s without a trip\\n\", getName(),\n"
 "                      (unsigned)_rateProbes);\n"
 "            }\n"),
# rateValve: backoff x2, cap 1800 s; result line for a probe that failed
("        _rateWait = _rateHighN < 600 ? (_rateWait >= 1800 ? 3600 : _rateWait * 2) : 300;\n"
 "    }\n",
 "        _rateWait = _rateHighN < 600 ? (_rateWait >= 900 ? 1800 : _rateWait * 2) : 300;   // tp47: cap 30 min\n"
 "    }\n"
 "    if (_rateProbeRes)\n"
 "    {\n"
 "        // tp47: workloop (btTick), once per probe\n"
 "        _rateProbeRes = 0;\n"
 "        IOLog(\"%s: 5920G trackpad: probe %u failed, 80/s still slow after %u active s; back to 40/s, next probe after %u s\\n\",\n"
 "              getName(), (unsigned)_rateProbes, (unsigned)_rateHighN, (unsigned)_rateWait);\n"
 "    }\n"),
# rateProbe arms the result line
("    _rateHoldLog = 0;                           // tp46: the next rejected stretch may log once again\n",
 "    _rateHoldLog = 0;                           // tp46: the next rejected stretch may log once again\n"
 "    _rateProbeRes = 1;                          // tp47: one result line (held / failed) follows\n"),
])

# interrupt context stays free of logging (tp41 rule)
s = open(os.path.join(t, C), encoding='latin-1').read()
for f in ('PS2InterruptResult ApplePS2SynapticsTouchPad::interruptOccurred(UInt8 data)\n{',
          'void ApplePS2SynapticsTouchPad::syncBad(int pos, UInt8 data)\n{'):
    a = s.index(f)
    body = '\n'.join(l.split('//')[0] for l in s[a:s.index('\n}\n', a)].split('\n'))
    for bad in ('IOLog', 'snprintf', 'btTick', 'btPublish', 'rateProbe', 'rateValve', '_rateHoldLog', '_rateProbeRes', '_btTouch', '_btLastZ'):
        assert bad not in body, 'patch_tp47: %s in %s' % (bad, f.split('(')[0])
for line in ('stay at 40/s', 'did not cure', '80 pps rate bit set again', '80 pps rate bit cleared',
             'probe %u held', 'probe %u failed'):
    assert s.count(line) == 1, line
print('patch_tp47: ok')
