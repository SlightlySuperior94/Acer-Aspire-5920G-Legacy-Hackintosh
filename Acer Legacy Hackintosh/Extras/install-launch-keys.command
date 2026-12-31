#!/bin/sh
# Acer 5920G launch keys (VoodooPS2 profile "Acer5920G" in the EFI), 14 Nov 20:15:
#   blue "e" key        (scancode e0 74) -> F18 -> AspireSMC opens the AspireSMC preference pane
#   little-man key      (e0 73)          -> F19 -> AspireSMC locks the screen (login window, session kept)
#   Arcade / media key  (e0 0a)          -> F9  -> Expose "All windows" on 10.6 out of the box,
#                                                  this script binds F9 to Mission Control on 10.7
# The e and little-man keys are Carbon hot keys of the menu bar app (install-acer5920g-monitor.command), so they work
# while it runs and need no setting here. This script only:
#   - takes back the F18 shortcut the earlier version of it set (Front Row on 10.6, Launchpad on 10.7), so F18 reaches
#     the app; only when F18 is still what that version set - a shortcut you changed yourself is left alone;
#   - 19 Nov: puts Mission Control back on Control-Up (the earlier version moved it to F9, which broke Control-Up and
#     the three-finger swipe); the Arcade key is the Mission Control key itself now.
# Run as your user (no sudo):  sh install-launch-keys.command      Undo the F9 binding: sh install-launch-keys.command remove
# install-all-extras.command runs it. Log out and back in afterwards.
# 15 Nov: macOS 12.3+ has no /usr/bin/python (with PyObjC): the shortcut edits are skipped there, the keys themselves
# work through the menu bar app (the same on 10.4, whose Python has no PyObjC); macOS 11+ counts as "10.7 or later" (it used to read 13.6 as 10.6).
echo "Setting up the launch keys…"
if ! { [ -x /usr/bin/python ] && /usr/bin/python -c 'from Foundation import NSUserDefaults' 2>/dev/null; }; then
    echo "Shortcut changes skipped: they need Apple's Python, which Mac OS X 10.5 to macOS 12.2 has."
    echo "The blue e key opens the AspireSMC pane and the little-man key locks the screen while AspireSMC runs."
    exit 0
fi
/usr/bin/python - "$1" <<'PY'
import sys, platform
from Foundation import NSUserDefaults, NSMutableDictionary
undo = len(sys.argv) > 1 and sys.argv[1] == 'remove'
ver = (platform.mac_ver()[0] + '.0.0').split('.')
minor = int(ver[1]) if ver[0] == '10' else 99   # macOS 11+ (Mission Control on F9 as on 10.7+)
FN = 8388608                                   # NSFunctionKeyMask, set for F-keys
def hk(code, mods=FN, on=True):
    return {'enabled': on, 'value': {'parameters': [65535, code, mods], 'type': 'standard'}}
def params(v):
    try:
        return [int(x) for x in v['value']['parameters']]
    except Exception:
        return None
ud = NSUserDefaults.standardUserDefaults()
d = NSMutableDictionary.dictionaryWithDictionary_(ud.persistentDomainForName_('com.apple.symbolichotkeys') or {})
keys = NSMutableDictionary.dictionaryWithDictionary_(d.get('AppleSymbolicHotKeys') or {})
done = []
# the old F18 binding (73 Front Row on 10.6, 160 Launchpad on 10.7): back to the system default
for k, orig in (('73', hk(53, 1048576)), ('160', None)):
    if k in keys and params(keys[k]) == [65535, 79, FN]:
        if orig is None:
            del keys[k]
        else:
            keys[k] = orig
        done.append('F18 freed (%s)' % ('Front Row back to Cmd+Esc' if k == '73' else 'Launchpad shortcut removed'))
# 19 Nov: the earlier version moved Mission Control (32) from Control-Up to F9 for the Arcade key. That killed
# Control-Up and the trackpad's three-finger swipe up, which types Control-Up. The Arcade key now sends the Mission
# Control key itself (key map e00a = a0), so 32 goes back to the system default (the entry is removed), and the same
# for the brightness shortcuts if they were put on F16 / F17 (the Euro and Dollar keys are brightness keys now).
if '32' in keys and params(keys['32']) == [65535, 101, FN]:
    del keys['32']
    done.append('Mission Control back on Control-Up (F9 binding removed)')
for k in ('53', '54'):
    if k in keys and params(keys[k]) in ([65535, 106, FN], [65535, 64, FN]):
        del keys[k]
        done.append('brightness shortcut %s back to default' % k)
d['AppleSymbolicHotKeys'] = keys
ud.setPersistentDomain_forName_(d, 'com.apple.symbolichotkeys')
ud.synchronize()
if done:
    print('Changed the shortcuts on %s: %s.' % (platform.mac_ver()[0], ', '.join(done)))
    print('Log out and back in for the shortcut changes to take effect.')
PY
echo "The blue e key opens the AspireSMC pane and the little-man key locks the screen while AspireSMC runs."

