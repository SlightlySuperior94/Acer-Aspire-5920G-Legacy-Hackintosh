#!/usr/bin/env python3
"""patch_remap.py <RehabMan 1.9.2 tree>: the AspireSMC pane's keyboard controls (3 Dec 2026), after patch_pane.py.

Owner (2 Dec 23:53): "add any and all settings options and buttons keyboard and trackpad wise" in the pane.

- "5920G Key Remap" (string): "kkk=aa,kkk=aa" in hex, the key's index (1-1ff: 0-ff normal, 100-1ff e0-extended, after
  the Custom PS2 Map) and the Mac key code it sends; 80 = the key does nothing. Each set replaces the whole list, "" = none.
  It sits on top of every Info.plist map and swap, so the pane cannot break the profile's own keys.
- "5920G learn" = 1: the next key pressed is not typed (nor its release); ioreg "5920G last key" = index << 8 | its Mac code.
- "5920G swipe custom" (bool): true = the pane chose the swipe actions, so the Trackpad pane's gesture choices (kbd32) no
  longer replace them.
"""
import sys, os

t = sys.argv[1]
cpp = os.path.join(t, 'VoodooPS2Keyboard', 'VoodooPS2Keyboard.cpp')
h = os.path.join(t, 'VoodooPS2Keyboard', 'VoodooPS2Keyboard.h')
s, hs = open(cpp, encoding='latin-1').read(), open(h, encoding='latin-1').read()

def rep(src, old, new, what):
    assert src.count(old) == 1, 'patch_remap: %s not found once' % what
    return src.replace(old, new)

hs = rep(hs, """    UInt8                       _ledMask;       // 5920G: lock lights allowed to light (kLED_* bits), "LEDMask"
""", """    UInt8                       _ledMask;       // 5920G: lock lights allowed to light (kLED_* bits), "LEDMask"
    UInt16                      _userADB[ADB_CONVERTER_LEN];    // 5920G 3 Dec: the pane's key remap, 0xFFFF = keep
    UInt16                      _learnUp;       // 5920G 3 Dec: the learned key, its release is eaten too
    bool                        _learnKey, _swipeCustom;
""", 'header members')

s = rep(s, """    setProperty("LEDMask", 0x07ULL, 32);     // 5920G: published from the start (the Acer 5920G pane / menu bar read it)
""", """    setProperty("LEDMask", 0x07ULL, 32);     // 5920G: published from the start (the Acer 5920G pane / menu bar read it)
    for (int i = 0; i < ADB_CONVERTER_LEN; i++)
        _userADB[i] = 0xFFFF;
    _learnUp = 0;
    _learnKey = _swipeCustom = false;
    setProperty("5920G Key Remap", "");      // 5920G 3 Dec: published so the pane shows the remapper
    setProperty("5920G swipe custom", kOSBooleanFalse);
""", 'init')

s = rep(s, """//REVIEW: this code needs cleanup (should be table driven like mouse/trackpad)
""", """    // 5920G 3 Dec: the pane's key remap, "kkk=aa,kkk=aa" (hex); replaces the whole list
    if (OSString* rm = OSDynamicCast(OSString, dict->getObject("5920G Key Remap")))
    {
        for (int i = 0; i < ADB_CONVERTER_LEN; i++)
            _userADB[i] = 0xFFFF;
        const char* p = rm->getCStringNoCopy();
        unsigned count = 0;
        while (p && *p)
        {
            unsigned k = 0, a = 0;
            int dk = 0, da = 0, c;
            while (*p == ' ' || *p == ',')
                p++;
            for (; (c = *p) && ((c >= '0' && c <= '9') || ((c | 0x20) >= 'a' && (c | 0x20) <= 'f')) && dk < 4; p++, dk++)
                k = k * 16 + (c <= '9' ? c - '0' : (c | 0x20) - 'a' + 10);
            if (*p == '=')
                for (p++; (c = *p) && ((c >= '0' && c <= '9') || ((c | 0x20) >= 'a' && (c | 0x20) <= 'f')) && da < 2; p++, da++)
                    a = a * 16 + (c <= '9' ? c - '0' : (c | 0x20) - 'a' + 10);
            if (dk && da && k >= 1 && k < ADB_CONVERTER_LEN && count < 64)
            {
                _userADB[k] = (UInt16)a;
                count++;
            }
            while (*p && *p != ',')
                p++;
        }
        setProperty("5920G Key Remap", rm);
        setProperty("5920G Key Remap count", count, 32);
    }
    if (OSNumber* num = OSDynamicCast(OSNumber, dict->getObject("5920G learn")))
    {
        _learnKey = num->unsigned32BitValue() != 0;
        if (_learnKey)
            removeProperty("5920G last key");
    }
    if (OSBoolean* b = OSDynamicCast(OSBoolean, dict->getObject("5920G swipe custom")))
    {
        _swipeCustom = b->isTrue();
        setProperty("5920G swipe custom", b);
    }

//REVIEW: this code needs cleanup (should be table driven like mouse/trackpad)
""", 'param keys')

s = rep(s, """    if (version_major >= 11)
    {
        OSNumber* h3 = OSDynamicCast(OSNumber, dict->getObject("TrackpadThreeFingerHorizSwipeGesture"));""",
"""    if (version_major >= 11 && !_swipeCustom)
    {
        OSNumber* h3 = OSDynamicCast(OSNumber, dict->getObject("TrackpadThreeFingerHorizSwipeGesture"));""", 'swipe gate')

s = rep(s, """    // map scan code to Apple code
    UInt8 adbKeyCode = _PS2ToADBMap[keyCode];
    bool eatKey = false;
""", """    // 5920G 3 Dec: the pane's "Press a key": the next key is reported, not typed (its repeats and release are eaten too)
    if (keyCode && keyCode < ADB_CONVERTER_LEN && (_learnKey || _learnUp == keyCode))
    {
        if (goingDown && _learnKey)
        {
            _learnKey = false;
            _learnUp = keyCode;
            setProperty("5920G last key", ((UInt32)keyCode << 8) | _PS2ToADBMap[keyCode], 32);
        }
        else if (!goingDown)
            _learnUp = 0;
        keyCode = 0;
    }

    // map scan code to Apple code (5920G 3 Dec: the pane's remap first)
    bool userMapped = keyCode && keyCode < ADB_CONVERTER_LEN && _userADB[keyCode] != 0xFFFF;
    UInt8 adbKeyCode = userMapped ? (UInt8)_userADB[keyCode] : _PS2ToADBMap[keyCode];
    bool eatKey = userMapped && adbKeyCode == DEADKEY;
""", 'dispatch')

open(cpp, 'w', encoding='latin-1').write(s)
open(h, 'w', encoding='latin-1').write(hs)
print('patch_remap: ok')
