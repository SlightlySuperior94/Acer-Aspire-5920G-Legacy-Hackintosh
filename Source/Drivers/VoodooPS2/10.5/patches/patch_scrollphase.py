#!/usr/bin/env python3
# patch_scrollphase.py <RehabMan VoodooPS2 tree>: scroll phases for the two-finger scroll and its momentum, so that
# AppKit (10.7+) treats it as a gesture and scrolls elastically ("rubber band"). IOHIDFamily's own HID trackpads do it
# the same way (IOHIDPointing::dispatchScrollWheelEvent): IOHIPointing::setScrollType(bits) before each
# dispatchScrollWheelEvent(); bits from IOHIDevicePrivateKeys.h (10.7: IOHIDFamily-368). setScrollType is exported by
# IOHIDFamily 308 (10.6.0) - 10.11.6. Darwin 10 is left exactly as it was (no call, no extra events).
# x86_64 build only (the 10.5 IOHIDFamily has no setScrollType).
import sys, os
T = sys.argv[1]
def patch(rel, pairs):
    p = os.path.join(T, rel); s = open(p).read()
    for a, b, n in pairs:
        assert s.count(a) == n, (rel, a[:50], s.count(a))
        s = s.replace(a, b)
    open(p, 'w').write(s)

patch('VoodooPS2Trackpad/VoodooPS2SynapticsTouchPad.h', [
("    UInt32 passbuttons;\n", """    UInt32 passbuttons;
    // 5920G: scroll phases (elastic scrolling on 10.7+). _scrollPhase: 0 none, 1 gesture (began sent), 2 momentum
    int _scrollphases, _scrollPhase;
    void scrollGesture(int dv, int dh, uint64_t now_abs);
    void scrollGestureEnd(uint64_t now_abs);
    void scrollMomentumEnd(uint64_t now_abs);
""", 1)])

patch('VoodooPS2Trackpad/VoodooPS2SynapticsTouchPad.cpp', [
("    momentumscrolltimer = 10000000;\n", """    momentumscrolltimer = 10000000;
    _scrollphases = 1; _scrollPhase = 0;
""", 1),
("void ApplePS2SynapticsTouchPad::onScrollTimer(void)\n", """// 5920G: scroll phases. IOHIDevicePrivateKeys.h: momentum continue 0x04, start 0x10, end 0x20; phase began 0x100,
// changed 0x200, ended 0x400. IOHIDSystem (10.7+) holds a "began" back until there is movement and lets an "ended"
// with no movement through.
#define PH_ON (_scrollphases && version_major >= 11)
// setScrollType is a private member in the header (IOHIDFamily's own subclass IOHIDPointing is a friend); it is an
// ordinary exported function, called here by its symbol with the object as first argument (x86_64).
extern "C" void _ZN12IOHIPointing13setScrollTypeEj(IOHIPointing *, UInt32);
#define setScrollTypeX(t) _ZN12IOHIPointing13setScrollTypeEj(this, (t))
void ApplePS2SynapticsTouchPad::scrollMomentumEnd(uint64_t now_abs)
{
    if (2 != _scrollPhase)
        return;
    _scrollPhase = 0;
    if (PH_ON)
    {
        setScrollTypeX(0x20);
        dispatchScrollWheelEventX(0, 0, 0, now_abs);
    }
}

void ApplePS2SynapticsTouchPad::scrollGestureEnd(uint64_t now_abs)
{
    if (1 != _scrollPhase)
        return;
    _scrollPhase = 0;
    if (PH_ON)
    {
        setScrollTypeX(0x400);
        dispatchScrollWheelEventX(0, 0, 0, now_abs);
    }
}

void ApplePS2SynapticsTouchPad::scrollGesture(int dv, int dh, uint64_t now_abs)
{
    scrollMomentumEnd(now_abs);                 // a new scroll while the last one still coasts
    if (PH_ON)
        setScrollTypeX(1 == _scrollPhase ? 0x200 : 0x100);
    _scrollPhase = 1;
    dispatchScrollWheelEventX(dv, dh, 0, now_abs);
}

void ApplePS2SynapticsTouchPad::onScrollTimer(void)
""", 1),
("""    if (!momentumscrollcurrent)
        return;
    
    uint64_t now_abs;
	clock_get_uptime(&now_abs);
""", """    uint64_t now_abs;
	clock_get_uptime(&now_abs);

    if (!momentumscrollcurrent)
    {
        scrollMomentumEnd(now_abs);             // cancelled (touch, key) while the timer was pending
        return;
    }
""", 1),
("""        // dispatch the scroll event
        dispatchScrollWheelEventX(wvdivisor ? dy / wvdivisor : 0, 0, 0, now_abs);
""", """        // dispatch the scroll event (5920G: as momentum start / continue)
        if (PH_ON)
            setScrollTypeX(2 == _scrollPhase ? 0x04 : 0x10);
        _scrollPhase = 2;
        dispatchScrollWheelEventX(wvdivisor ? dy / wvdivisor : 0, 0, 0, now_abs);
""", 1),
("""        // no more scrolling...
        momentumscrollcurrent = 0;
""", """        // no more scrolling...
        momentumscrollcurrent = 0;
        scrollMomentumEnd(now_abs);
""", 1),
("""                        dispatchScrollWheelEventX(wvdivisor ? dy / wvdivisor : 0, (whdivisor && hscroll) ? dx / whdivisor : 0, 0, now_abs);
""", """                        scrollGesture(wvdivisor ? dy / wvdivisor : 0, (whdivisor && hscroll) ? dx / whdivisor : 0, now_abs);
""", 1),
("""        // any touch cancels momentum scroll
        momentumscrollcurrent = 0;
""", """        // any touch cancels momentum scroll
        momentumscrollcurrent = 0;
        scrollMomentumEnd(now_abs);
""", 1),
("""	if (touchmode==MODE_NOTOUCH && z>z_finger)
		touchmode=MODE_MOVE;
""", """	if (touchmode==MODE_NOTOUCH && z>z_finger)
		touchmode=MODE_MOVE;

    // 5920G: the two-finger scroll is over (fingers up, or one finger left): gesture ended; momentum may follow
    if (1 == _scrollPhase && MODE_MTOUCH != touchmode)
        scrollGestureEnd(now_abs);
""", 1),
("""        cancelTimer(_extTimer);
    _clickbuttons = 0;""", """        cancelTimer(_extTimer);
    _scrollPhase = 0;                           // wake / reset (applied after patch_extbtn.py)
    _clickbuttons = 0;""", 1),
("""        {"ButtonCount",                     &_buttonCount},
""", """        {"ButtonCount",                     &_buttonCount},
        {"ScrollPhases",                    &_scrollphases},
""", 1),
])
