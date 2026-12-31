#!/usr/bin/env python3
# patch_mediapad2.py <tree patched by patch_mediapad.py>: 27 Nov 2026 evening (round 1529j). Owner, 10.11 with tp29:
# "the light up capacitive media control keys ... still do scrolling". tp29's boot logged only one-bit touches (01, 02),
# and the earlier media touches pass through one-bit states at their start and end (0a -> 08 -> 00, 09 -> 01, 0c -> 04).
#   - a touch that starts within ExtButtonMediaGap ms (default 700) of the end of a media touch is a media touch too
#     (a finger moving along the strip, or lifting off it), so it never scrolls;
#   - ExtButtonHold default 150 ms (was 80): a one-bit start waits longer for a second bit before it scrolls;
#   - (from the Mavericks touches of 18:34 and 20:28) a media touch can carry a bit above the four buttons' own in
#     packet byte 4 or 5 (c2 04 02: a plain "08" to the decoder, which reads only their low two bits). With no finger
#     on the pad (Z, byte 2, under 8) such a bit marks the touch as media ("ExtButtonMediaHigh" 1, the default; 0 off);
#   - setProperties "ExtButtonLog" = N (1 - 400) logs the next N touches and N / 4 raw packet lines again, without a
#     restart (Collect Logs > Media keys test sets it), and every touch line says why it was or was not a scroll.
import sys, os
T = sys.argv[1]
def patch(rel, pairs):
    p = os.path.join(T, rel); s = open(p).read()
    for a, b, n in pairs:
        assert s.count(a) == n, (rel, a[:60], s.count(a))
        s = s.replace(a, b)
    open(p, 'w').write(s)

patch('VoodooPS2Trackpad/VoodooPS2SynapticsTouchPad.h', [
("    uint64_t _extTouchStart;\n",
"""    uint64_t _extTouchStart;
    int _extbtngap, _extLogMax, _extLogReq, _extbtnmediahi;   // 27 Nov evening (patch_mediapad2.py)
    bool _extTouchGap, _extTouchHi;
    uint64_t _extMediaEnd;
""", 1)])

patch('VoodooPS2Trackpad/VoodooPS2SynapticsTouchPad.cpp', [
("""        UInt32 eb = 0;
        clock_get_uptime(&_extLastPkt);
        if ((packet[0] ^ packet[3]) & 0x02)
        {
            int bits = (_extbtncount + 1) >> 1;
            for (int i = 0; i < bits; i++)
                eb |= (UInt32)((packet[4] >> i) & 1) << (2 * i) | (UInt32)((packet[5] >> i) & 1) << (2 * i + 1);
        }
""", """        UInt32 eb = 0;
        bool hiPkt = false;
        clock_get_uptime(&_extLastPkt);
        if ((packet[0] ^ packet[3]) & 0x02)
        {
            int bits = (_extbtncount + 1) >> 1;
            for (int i = 0; i < bits; i++)
                eb |= (UInt32)((packet[4] >> i) & 1) << (2 * i) | (UInt32)((packet[5] >> i) & 1) << (2 * i + 1);
            // 27 Nov evening: a bit above the buttons' own with no finger on the pad: the media strip
            hiPkt = _extbtnmediapad && _extbtnmediahi && packet[2] < 8 && ((packet[4] | packet[5]) >> bits) != 0;
        }
        if (hiPkt && _extbtns && eb == _extbtns && !_extTouchMedia)
        {
            _extTouchMedia = _extTouchHi = true;   // seen mid-touch: stop what this touch scrolls
            extButtonScroll(true);
        }
""", 1),
("    _extbtnmediapad = 1; _extbtnhold = 80; ",
 "    _extbtngap = 700; _extLogMax = 64; _extLogReq = 0; _extTouchGap = false; _extMediaEnd = 0;\n"
 "    _extbtnmediahi = 1; _extTouchHi = false;\n"
 "    _extbtnmediapad = 1; _extbtnhold = 150; ", 1),
("""            if (!_extbtns && eb)
            {
                _extTouchMedia = false;
                _extSeqN = 0;
                _extTouchStart = _extLastPkt;
            }
""", """            if (_extbtns && !eb && _extTouchMedia)
                _extMediaEnd = _extLastPkt;     // 27 Nov evening: when the last media touch ended
            if (!_extbtns && eb)
            {
                _extTouchMedia = false;
                _extTouchGap = false;
                _extTouchHi = false;
                _extSeqN = 0;
                _extTouchStart = _extLastPkt;
                if (_extbtnmediapad && _extbtngap > 0 && _extMediaEnd && _extLastPkt > _extMediaEnd)
                {
                    uint64_t gap_ns;
                    absolutetime_to_nanoseconds(_extLastPkt - _extMediaEnd, &gap_ns);
                    if (gap_ns < (uint64_t)_extbtngap * 1000000ULL)
                        _extTouchMedia = _extTouchGap = true;   // right after a media touch: the same finger on the strip
                }
            }
""", 1),
("""                if (_extbtnmediapad && (eb & (eb - 1)))
                    _extTouchMedia = true;      // two or more bits at once: the touch media keys, not the scroll button
""", """                if (_extbtnmediapad && (eb & (eb - 1)))
                    _extTouchMedia = true;      // two or more bits at once: the touch media keys, not the scroll button
                if (hiPkt && !_extTouchMedia)
                    _extTouchMedia = _extTouchHi = true;   // 27 Nov evening: the strip's own bit
""", 1),
("            else if (_extSeqN && _extTouchLog < 64)\n", "            else if (_extSeqN && _extTouchLog < _extLogMax)\n", 1),
("""                      (unsigned)(ns / 1000000ULL), _extTouchMedia ? "media keys (no scroll)" : "scroll button");""",
"""                      (unsigned)(ns / 1000000ULL), !_extTouchMedia ? "scroll button" : _extTouchGap ?
                      "media keys (no scroll: right after a media touch)" : _extTouchHi ? "media keys (no scroll: strip bit)" :
                      "media keys (no scroll: two or more at once)");""", 1),
("            if (_extbtnlog < 16)\n", "            if (_extbtnlog < _extLogMax / 4)\n", 1),
("""        {"ExtButtonHold",                   &_extbtnhold},
""", """        {"ExtButtonHold",                   &_extbtnhold},
        {"ExtButtonMediaGap",               &_extbtngap},
        {"ExtButtonMediaHigh",              &_extbtnmediahi},
        {"ExtButtonLog",                    &_extLogReq},
""", 1),
("""    // lowbit config items
	for (int i = 0; i < countof(lowbitvars); i++)""", """    // 27 Nov evening: "ExtButtonLog" N: log the next N touches again (Collect Logs > Media keys test)
    if (_extLogReq > 0)
    {
        _extLogMax = _extLogReq > 400 ? 400 : _extLogReq;
        _extTouchLog = 0;
        _extbtnlog = 0;
        _extLogReq = 0;
        IOLog("VoodooPS2Trackpad: 5920G touch log armed for the next %d touches (hold %d ms, media gap %d ms)\\n",
              _extLogMax, _extbtnhold, _extbtngap);
    }
    // lowbit config items
	for (int i = 0; i < countof(lowbitvars); i++)""", 1),
])
