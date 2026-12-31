#!/usr/bin/env python3
# patch_mediapad3.py <tree patched by patch_mediapad2.py>: 28 Nov 2026 (round 1529l). The guided key test showed that the
# touch strip and the 4-way scroll button send the very same packets (strip key 1 = up = 01, 2 = down = 02, 3 = left = 04,
# 4 = right = 08), with overlapping hold times, so no rule on the packets can tell them apart. A setting picks instead:
#   - "ExtButtonMode" 1: media keys. No extended button touch ever scrolls. When a touch starts, the pad's
#     clients get the message kSyn5920MediaKey with argument 0x100 | key (key 1 - 4, the touch's lowest bit), and
#     0x000 | key when it ends. AspireSMC listens and sends the media key; nothing is sent from the kernel itself.
#   - "ExtButtonMode" 0 (default; owner 28 Nov 03:27 picked "Scrolling"): the four bits scroll at once, as the scroll
#     button did before tp29 (ExtButtonHold, MediaGap and MediaHigh default to 0; a touch with two or more bits still
#     does not scroll).
# The message goes out with messageClients(), which never waits on a client (a full user queue drops it), so a stalled
# app cannot hold up the pad.
import sys, os
T = sys.argv[1]
def patch(rel, pairs):
    p = os.path.join(T, rel); s = open(p).read()
    for a, b, n in pairs:
        assert s.count(a) == n, (rel, a[:60], s.count(a))
        s = s.replace(a, b)
    open(p, 'w').write(s)

patch('VoodooPS2Trackpad/VoodooPS2SynapticsTouchPad.h', [
("    int _extbtngap, _extLogMax, _extLogReq, _extbtnmediahi;   // 27 Nov evening (patch_mediapad2.py)\n",
"""    int _extbtngap, _extLogMax, _extLogReq, _extbtnmediahi;   // 27 Nov evening (patch_mediapad2.py)
    int _extbtnmode, _extMediaKey;      // 28 Nov (patch_mediapad3.py): 1 = media keys, 0 = scroll; key held now (0 none)
""", 1)])

patch('VoodooPS2Trackpad/VoodooPS2SynapticsTouchPad.cpp', [
# defaults
("    _extbtngap = 700; ", "    _extbtngap = 0; ", 1),
("_extbtnhold = 150; ", "_extbtnhold = 0; ", 1),
("    _extbtnmediahi = 1; _extTouchHi = false;\n",
 "    _extbtnmediahi = 0; _extTouchHi = false;\n    _extbtnmode = 0; _extMediaKey = 0;\n", 1),
# touch end: key up
("""            if (_extbtns && !eb && _extTouchMedia)
                _extMediaEnd = _extLastPkt;     // 27 Nov evening: when the last media touch ended
""", """            if (_extbtns && !eb && _extTouchMedia)
                _extMediaEnd = _extLastPkt;     // 27 Nov evening: when the last media touch ended
            if (_extbtns && !eb && _extMediaKey)
            {
                messageClients(iokit_vendor_specific_msg(0x592), (void*)(uintptr_t)_extMediaKey);   // 28 Nov: key up
                _extMediaKey = 0;
            }
""", 1),
# touch start: media mode decides first
("""                if (hiPkt && !_extTouchMedia)
                    _extTouchMedia = _extTouchHi = true;   // 27 Nov evening: the strip's own bit
""", """                if (hiPkt && !_extTouchMedia)
                    _extTouchMedia = _extTouchHi = true;   // 27 Nov evening: the strip's own bit
                if (_extbtnmode == 1 && !_extbtns)
                {
                    // 28 Nov: strip and scroll button are the same bits; the setting says they are media keys
                    _extTouchMedia = true;
                    int key = 1;
                    while (key < 8 && !(eb & (1u << (key - 1))))
                        ++key;
                    if (key <= 4)
                    {
                        _extMediaKey = key;
                        messageClients(iokit_vendor_specific_msg(0x592), (void*)(uintptr_t)(0x100 | key));
                    }
                }
""", 1),
# log reason
("""(unsigned)(ns / 1000000ULL), !_extTouchMedia ? "scroll button" : _extTouchGap ?""",
 """(unsigned)(ns / 1000000ULL), !_extTouchMedia ? "scroll button" : _extbtnmode == 1 ? "media key (ExtButtonMode 1)" : _extTouchGap ?""", 1),
# wake / reset
("""    _extbtns = 0;
    _extTouchMedia = false;
    _extHoldPending = false;
""", """    _extbtns = 0;
    _extTouchMedia = false;
    _extHoldPending = false;
    _extMediaKey = 0;
""", 1),
# config key
("""        {"ExtButtonLog",                    &_extLogReq},
""", """        {"ExtButtonLog",                    &_extLogReq},
        {"ExtButtonMode",                   &_extbtnmode},
""", 1),
])
print("patch_mediapad3: ok")
