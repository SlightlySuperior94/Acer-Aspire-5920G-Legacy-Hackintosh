#!/usr/bin/env python3
"""patch_ledmask.py <RehabMan OS-X-Voodoo-PS2-Controller tree>: Acer Aspire 5920G keyboard light switch.

"LEDMask" (keyboard driver property, set from the Acer 5920G pane / menu bar through IORegistry setProperties):
which lock lights may light. Bit 0 Scroll Lock, bit 1 Num Lock, bit 2 Caps Lock (PS/2 ED command bits); default 7 = all.
0 = keyboard lights always off. Only the light is masked: Caps Lock / Num Lock themselves keep working.
"""
import sys, os
root = sys.argv[1]


def edit(rel, old, new, count=1):
    p = os.path.join(root, rel)
    s = '\n'.join(l.rstrip() for l in open(p, encoding='latin-1').read().split('\n'))
    old = '\n'.join(l.rstrip() for l in old.split('\n'))
    n = s.count(old)
    if n != count:
        sys.exit('%s: expected %d match(es), found %d for: %r' % (rel, count, n, old[:80]))
    open(p, 'w', encoding='latin-1').write(s.replace(old, new))


K = 'VoodooPS2Keyboard/VoodooPS2Keyboard.cpp'
KH = 'VoodooPS2Keyboard/VoodooPS2Keyboard.h'

edit(KH, """    UInt8                       _ledState;
""", """    UInt8                       _ledState;
    UInt8                       _ledMask;       // 5920G: lock lights allowed to light (kLED_* bits), "LEDMask"
""")
edit(K, """    _ledState                  = 0;
""", """    _ledState                  = 0;
    _ledMask                   = 0x07;
    setProperty("LEDMask", 0x07ULL, 32);     // 5920G: published from the start (the Acer 5920G pane / menu bar read it)
""")
edit(K, """    request->commands[2].inOrOut = ledState;
""", """    request->commands[2].inOrOut = ledState & _ledMask;     // 5920G: lights switched off in the pane stay off
""")
edit(K, """void ApplePS2Keyboard::setParamPropertiesGated(OSDictionary * dict)
{
    if (NULL == dict)
        return;
""", """void ApplePS2Keyboard::setParamPropertiesGated(OSDictionary * dict)
{
    if (NULL == dict)
        return;

    // 5920G: which lock lights may light (bit 0 Scroll, 1 Num, 2 Caps); the lock state itself is unchanged
    if (OSNumber* num = OSDynamicCast(OSNumber, dict->getObject("LEDMask")))
    {
        _ledMask = num->unsigned32BitValue() & 0x07;
        setProperty("LEDMask", _ledMask, 32);
        if (_device)
            setLEDs(_ledState);
    }
""")
print('patch_ledmask: ok')
