#!/usr/bin/env python3
# patch_mediapad.py <tree patched by patch_extbtn.py>: 27 Nov 2026 (round 1529). On the 5920G the touch media keys come in
# on the same four Synaptics extended-button bits as the 4-way scroll button (on request). The
# logs from 19 - 27 Nov show the scroll button only ever sets one bit at a time (01 / 04 / 08), while a touch on the
# media keys sets two or three at once (0e 0a 08, 0d 09, 0c). So:
#   - a touch (from no bits to no bits again) that shows two or more bits at any moment is a media key touch: it never
#     scrolls (ExtButtonMediaPad = 1, the default; 0 = as before);
#   - a one-bit press waits ExtButtonHold ms (default 80) before its first wheel step, so a media touch that starts on
#     one bit (04 -> 0c) does not scroll either; then ExtButtonDelay / ExtButtonRepeat as before;
#   - one line per touch in the kernel log (the bits in order, how long, scroll or media) for the first 64 touches, and
#     the raw packet lines are cut to the first 16, so one test of every key fits in one boot's log.
# Which media key each touch is (play, stop, previous, next) is not known yet: no key is sent for a media touch.
import sys, os
T = sys.argv[1]
def patch(rel, pairs):
    p = os.path.join(T, rel); s = open(p).read()
    for a, b, n in pairs:
        assert s.count(a) == n, (rel, a[:60], s.count(a))
        s = s.replace(a, b)
    open(p, 'w').write(s)

patch('VoodooPS2Trackpad/VoodooPS2SynapticsTouchPad.h', [
("    uint64_t _extLastPkt;               // uptime of the last packet that reached the extended-button decoder\n",
"""    uint64_t _extLastPkt;               // uptime of the last packet that reached the extended-button decoder
    // 27 Nov: touch media keys on the same bits (patch_mediapad.py)
    int _extbtnmediapad, _extbtnhold, _extTouchLog;
    bool _extTouchMedia, _extHoldPending;
    UInt8 _extSeq[10];
    int _extSeqN;
    uint64_t _extTouchStart;
""", 1)])

patch('VoodooPS2Trackpad/VoodooPS2SynapticsTouchPad.cpp', [
("    _extbtnstuck = 30; _extLastPkt = 0;\n",
"""    _extbtnstuck = 30; _extLastPkt = 0;
    _extbtnmediapad = 1; _extbtnhold = 80; _extTouchLog = 0; _extTouchMedia = false; _extHoldPending = false;
    _extSeqN = 0; _extTouchStart = 0;
""", 1),
# no wheel steps for a media key touch; the first step of a one-bit press waits ExtButtonHold ms
("""    if (!_extTimer)
        return;
    if (!v && !h)
    {
        cancelTimer(_extTimer);
        return;
    }
    uint64_t now_abs;
    clock_get_uptime(&now_abs);
""", """    if (!_extTimer)
        return;
    if ((!v && !h) || _extTouchMedia)
    {
        cancelTimer(_extTimer);
        _extHoldPending = false;
        return;
    }
    if (first && _extbtnhold > 0)
    {
        _extHoldPending = true;         // 27 Nov: a media key touch can start on one bit; wait before the first step
        setTimerTimeout(_extTimer, (uint64_t)_extbtnhold * 1000000ULL);
        return;
    }
    bool afterHold = _extHoldPending;
    _extHoldPending = false;
    uint64_t now_abs;
    clock_get_uptime(&now_abs);
""", 1),
("    if (!first && _extbtnstuck > 0 && _extLastPkt && now_abs > _extLastPkt)\n",
 "    if (!first && !afterHold && _extbtnstuck > 0 && _extLastPkt && now_abs > _extLastPkt)\n", 1),
("    setTimerTimeout(_extTimer, (uint64_t)(first ? _extbtndelay : _extbtnrepeat) * 1000000ULL);\n",
 "    setTimerTimeout(_extTimer, (uint64_t)(first || afterHold ? _extbtndelay : _extbtnrepeat) * 1000000ULL);\n", 1),
# the decoder: track the touch, one summary line per touch
("""        if (eb != _extbtns)
        {
            if (_extbtnlog < 32)
""", """        if (eb != _extbtns)
        {
            if (!_extbtns && eb)
            {
                _extTouchMedia = false;
                _extSeqN = 0;
                _extTouchStart = _extLastPkt;
            }
            if (eb)
            {
                if (_extSeqN < (int)sizeof(_extSeq))
                    _extSeq[_extSeqN++] = (UInt8)eb;
                if (_extbtnmediapad && (eb & (eb - 1)))
                    _extTouchMedia = true;      // two or more bits at once: the touch media keys, not the scroll button
            }
            else if (_extSeqN && _extTouchLog < 64)
            {
                ++_extTouchLog;
                char seq[3 * sizeof(_extSeq) + 4];
                int k = 0;
                for (int i = 0; i < _extSeqN && k + 4 < (int)sizeof(seq); i++)
                    k += snprintf(seq + k, sizeof(seq) - k, " %02x", (unsigned)_extSeq[i]);
                uint64_t ns = 0;
                if (_extLastPkt > _extTouchStart)
                    absolutetime_to_nanoseconds(_extLastPkt - _extTouchStart, &ns);
                IOLog("VoodooPS2Trackpad: 5920G touch%s%s, %u ms: %s\\n", seq, _extSeqN >= (int)sizeof(_extSeq) ? " ..." : "",
                      (unsigned)(ns / 1000000ULL), _extTouchMedia ? "media keys (no scroll)" : "scroll button");
            }
            if (_extbtnlog < 16)
""", 1),
("""    _extbtns = 0;
    if (_extTimer)
        cancelTimer(_extTimer);
    _scrollPhase = 0;""", """    _extbtns = 0;
    _extTouchMedia = false;
    _extHoldPending = false;
    _extSeqN = 0;
    if (_extTimer)
        cancelTimer(_extTimer);
    _scrollPhase = 0;""", 1),
("""        {"ExtButtonStuck",                  &_extbtnstuck},
""", """        {"ExtButtonStuck",                  &_extbtnstuck},
        {"ExtButtonMediaPad",               &_extbtnmediapad},
        {"ExtButtonHold",                   &_extbtnhold},
""", 1),
])
