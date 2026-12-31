#!/usr/bin/env python3
# patch_swipe.py <RehabMan VoodooPS2 tree>: 5920G trackpad, after patch_extbtn.py / patch_scrollphase.py.
# 1. "SwipeNatural" (default 1): on 10.7+ (Darwin 11+) a three-finger swipe left / right sends the other direction's
#    action, so the Space follows the fingers the way a Mac trackpad does (fingers to the left -> the Space on the right
#    slides in: Control-Right). 10.6 keeps the classic direction (its Spaces grid has no swipe convention). 0 = classic.
# 2. Logs the pad's own resolution (Synaptics query 0x08: x / y units per mm when byte 1 bit 7 is set) at start, so the
#    pointer scale (DivisorX/Y, Resolution) can be matched to the real pad size from a kernel.log.
import sys, os
T = sys.argv[1]
def patch(rel, pairs):
    p = os.path.join(T, rel); s = open(p).read()
    for a, b, n in pairs:
        assert s.count(a) == n, (rel, a[:50], s.count(a))
        s = s.replace(a, b)
    open(p, 'w').write(s)

patch('VoodooPS2Trackpad/VoodooPS2SynapticsTouchPad.h', [
("    UInt32 _extbtns;\n", "    UInt32 _extbtns;\n    int _swipenatural;               // 5920G: three-finger left / right follow the fingers on 10.7+\n", 1)])

patch('VoodooPS2Trackpad/VoodooPS2SynapticsTouchPad.cpp', [
("    _extbtncount = 0; _extbtnenable = 1;", "    _swipenatural = 1;\n    _extbtncount = 0; _extbtnenable = 1;", 1),
('        {"ExtButtons",                      &_extbtnenable},\n',
 '        {"ExtButtons",                      &_extbtnenable},\n        {"SwipeNatural",                    &_swipenatural},\n', 1),
("                        _device->dispatchMessage(kPS2M_swipeRight, &now_abs);\n",
 "                        _device->dispatchMessage(_swipenatural && version_major >= 11 ? kPS2M_swipeLeft : kPS2M_swipeRight, &now_abs);\n", 1),
("                        _device->dispatchMessage(kPS2M_swipeLeft, &now_abs);\n",
 "                        _device->dispatchMessage(_swipenatural && version_major >= 11 ? kPS2M_swipeRight : kPS2M_swipeLeft, &now_abs);\n", 1),
("""    // get resolution data for scaling x -> y or y -> x depending
""", """    // 5920G: the pad's own resolution, for matching DivisorX/Y and Resolution to the real pad
    if (getTouchPadData(0x8, buf3))
        IOLog("VoodooPS2Trackpad: 5920G pad resolution query %02x %02x %02x (%s)\\n", buf3[0], buf3[1], buf3[2],
              (buf3[1] & 0x80) ? "x / y units per mm in bytes 0 / 2" : "not reported");

    // get resolution data for scaling x -> y or y -> x depending
""", 1),
])
print('patch_swipe: ok')
