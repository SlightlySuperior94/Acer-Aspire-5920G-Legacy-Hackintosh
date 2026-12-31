#!/usr/bin/env python3
"""patch_pane.py <RehabMan 1.9.2 tree>: System Preferences > Trackpad on the 5920G (2 Dec 2026), after patch_mediapad3.py.

Owner (2 Dec 23:02): "I don't think changing settings in the trackpad preference pane does anything like tracking speed
etc. scrolling and gestures could be much more reliable." The 29 Nov 10.9.5 logs show the pane's tracking speed reaching
IOHIDSystem (HIDTrackpadAcceleration 65536 against the default 45056), but nothing on the trackpad itself shows what it
was given, and three-finger swipes always sent the profile's fixed key combinations, whatever the pane said.

1. Trackpad: every parameter set IOHIDSystem hands the trackpad (the pane's tracking and scrolling speed, tap to click,
   dragging, secondary click, scrolling, gestures) is copied into "5920G pane settings" in ioreg with an update count, so
   a Collect Logs run proves the pane reaches the driver. The values themselves are still applied as before (IOHIPointing
   takes the speeds, the driver's own keys the rest).
2. Keyboard: on 10.7 and later the three-finger swipes follow the pane, which sends its gesture choices to every HID
   device. "Swipe between full-screen apps" (3 fingers, or 4 when 3 is not used for anything else: this pad cannot tell
   four fingers) = Control-Left / Control-Right. "Swipe between pages" with 3 fingers = Command-[ / Command-]. "Mission
   Control" and "App Expose" = Control-Up / Control-Down. A gesture switched off in the pane sends nothing. Without those
   keys (10.6, or a pane that sends none) the profile's ActionSwipe strings stay as they are.
"""
import sys, os

t = sys.argv[1]

def patch(rel, pairs):
    p = os.path.join(t, rel)
    s = open(p, encoding='latin-1').read()
    for a, b in pairs:
        assert s.count(a) == 1, 'patch_pane: %s: %r not found once' % (rel, a[:60])
        s = s.replace(a, b)
    open(p, 'w', encoding='latin-1').write(s)

# ---- trackpad: record what the pane sent
patch('VoodooPS2Trackpad/VoodooPS2SynapticsTouchPad.h', [
("    UInt32 _extbtns;\n", "    UInt32 _extbtns;\n    UInt32 _paneUpdates;             // 5920G: parameter sets from IOHIDSystem (System Preferences)\n"),
])
patch('VoodooPS2Trackpad/VoodooPS2SynapticsTouchPad.cpp', [
("    _swipenatural = 1;\n", "    _swipenatural = 1;\n    _paneUpdates = 0;\n"),
("""IOReturn ApplePS2SynapticsTouchPad::setParamProperties(OSDictionary* dict)
{
""", """IOReturn ApplePS2SynapticsTouchPad::setParamProperties(OSDictionary* dict)
{
    // 5920G (2 Dec 2026): what System Preferences sent, so a log proves the pane reaches the driver
    static const char* const paneKeys[] = {
        "HIDTrackpadAcceleration", "HIDTrackpadScrollAcceleration", "HIDMouseAcceleration", "HIDScrollAcceleration",
        "Clicking", "Dragging", "DragLock", "TrackpadRightClick", "TrackpadCornerSecondaryClick", "TrackpadScroll",
        "TrackpadHorizScroll", "TrackpadMomentumScroll", "TrackpadThreeFingerDrag", "TrackpadThreeFingerTapGesture",
        "TrackpadThreeFingerHorizSwipeGesture", "TrackpadThreeFingerVertSwipeGesture",
        "TrackpadFourFingerHorizSwipeGesture", "TrackpadFourFingerVertSwipeGesture",
        "TrackpadTwoFingerFromRightEdgeSwipeGesture", "TrackpadPinch", "TrackpadRotate",
    };
    if (dict)
    {
        OSDictionary* seen = 0;
        for (unsigned i = 0; i < sizeof(paneKeys) / sizeof(paneKeys[0]); i++)
            if (OSObject* o = dict->getObject(paneKeys[i]))
            {
                if (!seen)
                    seen = OSDictionary::withCapacity(24);
                if (seen)
                    seen->setObject(paneKeys[i], o);
            }
        if (seen)
        {
            ++_paneUpdates;
            if (OSNumber* n = OSNumber::withNumber(_paneUpdates, 32))
            {
                seen->setObject("Updates", n);
                n->release();
            }
            setProperty("5920G pane settings", seen);
            seen->release();
        }
    }
"""),
])

# ---- keyboard: three-finger swipes follow the pane on 10.7+
patch('VoodooPS2Keyboard/VoodooPS2Keyboard.cpp', [
("""    str = OSDynamicCast(OSString, dict->getObject(kActionSwipeRight));
    if (str)
    {
        parseAction(str->getCStringNoCopy(), _actionSwipeRight, countof(_actionSwipeRight));
        setProperty(kActionSwipeRight, str);
    }
}
""", """    str = OSDynamicCast(OSString, dict->getObject(kActionSwipeRight));
    if (str)
    {
        parseAction(str->getCStringNoCopy(), _actionSwipeRight, countof(_actionSwipeRight));
        setProperty(kActionSwipeRight, str);
    }

    // 5920G (owner 2 Dec 2026: the pane's settings should do something): on 10.7+ System Preferences > Trackpad sends its
    // gesture choices to every HID device; the three-finger swipes follow them. 4-finger choices apply when the 3-finger
    // one is off (this pad cannot tell four fingers). Off in the pane = nothing sent.
    if (version_major >= 11)
    {
        OSNumber* h3 = OSDynamicCast(OSNumber, dict->getObject("TrackpadThreeFingerHorizSwipeGesture"));
        OSNumber* h4 = OSDynamicCast(OSNumber, dict->getObject("TrackpadFourFingerHorizSwipeGesture"));
        OSNumber* v3 = OSDynamicCast(OSNumber, dict->getObject("TrackpadThreeFingerVertSwipeGesture"));
        OSNumber* v4 = OSDynamicCast(OSNumber, dict->getObject("TrackpadFourFingerVertSwipeGesture"));
        if (h3 || h4)
        {
            unsigned a = h3 ? h3->unsigned32BitValue() : 0, b = h4 ? h4->unsigned32BitValue() : 0;
            const char *l = "", *r = "", *what = "off";
            if (a == 2 || (a == 0 && b == 2))
                l = "3b d, 7b d, 7b u, 3b u", r = "3b d, 7c d, 7c u, 3b u", what = "full-screen apps / Spaces";
            else if (a == 1)
                l = "37 d, 21 d, 21 u, 37 u", r = "37 d, 1e d, 1e u, 37 u", what = "pages (Command-[ / ])";
            if (*l) { parseAction(l, _actionSwipeLeft, countof(_actionSwipeLeft)); parseAction(r, _actionSwipeRight, countof(_actionSwipeRight)); }
            else _actionSwipeLeft[0] = _actionSwipeRight[0] = 0;
            setProperty("5920G swipe left / right", what);
        }
        if (v3 || v4)
        {
            unsigned a = v3 ? v3->unsigned32BitValue() : 0, b = v4 ? v4->unsigned32BitValue() : 0;
            if (a == 2 || (a == 0 && b == 2))
            {
                parseAction("3b d, 7e d, 7e u, 3b u", _actionSwipeUp, countof(_actionSwipeUp));
                parseAction("3b d, 7d d, 7d u, 3b u", _actionSwipeDown, countof(_actionSwipeDown));
                setProperty("5920G swipe up / down", "Mission Control / App Expose");
            }
            else
            {
                _actionSwipeUp[0] = _actionSwipeDown[0] = 0;
                setProperty("5920G swipe up / down", "off");
            }
        }
    }
}
"""),
])
print('patch_pane: ok')
