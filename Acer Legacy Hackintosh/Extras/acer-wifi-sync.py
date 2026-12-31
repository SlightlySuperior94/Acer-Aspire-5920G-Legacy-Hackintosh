#!/usr/bin/python
# -*- coding: utf-8 -*-
"""acer-wifi-sync 2.5 - Acer Aspire 5920G: keep the WLAN radio (EC) and OS X AirPort power in step.

The EC radio switch (wireless button, EC 0x60 WLST, SMI 0x91 / EC 0x23-0x24) is ONE switch for the machine. OS X can
have more than one AirPort: the DW1390 in the WLAN socket (RP04) and the DW1395 in the second mini-PCIe socket (RP02).

  at start                          -> WiFi on by default: the radio is switched on and every AirPort is powered on
  wireless button (EC radio change) -> every AirPort follows the radio (button off = real radio kill, LED off)
  AirPort switched off in OS X      -> software power-off of that card only; the radio stays on
  "Turn AirPort On" while the button had the radio off
                                    -> seen as AirPort power reading On or PowerEnabled turning 1 in
                                       SystemConfiguration's preferences.plist: radio on, then AirPort powered on
  an AirPort appears later          -> it is set to the current radio state

2.1: every external command has a timeout (2.0 could block for ever in networksetup); AirPort devices come from the
IORegistry (IO80211Interface BSD names), not from networksetup port names; every step is logged.

  sudo python acer-wifi-sync.py status   -> one-shot report (radio, each AirPort device and its power), then exit
  sudo python acer-wifi-sync.py          -> runs the daemon in the foreground, log lines also printed (Ctrl-C stops)
  sudo python acer-wifi-sync.py wifi on|off|cycle    -> switch the WLAN radio (cycle = W_DISABLE# off 0.5 s, on,
                                                        then AirPort power off/on: the "force it back on" path)
  sudo python acer-wifi-sync.py bt on|off|cycle      -> the same for Bluetooth
  python acer-wifi-sync.py trace         -> SMC5920G's sleep / wake trace (last-sleep) and radio state

2.2 (14 Nov 2026): the wireless / Bluetooth BUTTONS now turn the radios back on (SSDT-RADIO v5 keeps the EC's
button gate set; v4 cleared it on every "off", so every later press was ignored). Command-line switching added.
A radio power-cycle (Acer 5920G preference pane "Restart Radio", or "wifi cycle") is too short for the 2 s poll; the
daemon watches SMC5920G's wlan-radio-cycles counter instead and restarts AirPort power when it changes.

2.3 (14 Nov 2026, 20:00): a button press inside the 3 s settle window after the previous one was swallowed (log
19:39:54 off, the "on" a few seconds later never acted: AirPort stayed off / not associated). Radio changes are now
handled at any time; only the AirPort power readings are settled. Button "on" restarts AirPort power (off, 1 s, on)
so the driver comes up on a radio that is really on and rejoins, the way the Bluetooth module re-attaches. Poll 1 s.

2.4 (14 Nov 2026, 22:30): the first "Restart Radio" after boot was missed: SMC5920G 1.5.5 only published
wlan-radio-cycles after the first cycle, so the counter went from "absent" to 1 and was taken as the starting value.
A missing counter now counts as 0 (SMC5920G 1.5.6 publishes 0 from start).

Runs as a LaunchDaemon (org.acer5920g.wifisync). Mac OS X 10.6 / 10.7 system Python 2.6/2.7, no extra modules.
Log: /var/log/system.log, tag acer-wifi-sync.
"""
import ctypes
import os
import re
import subprocess
import sys
import syslog
import tempfile
import time

VERSION = '2.7'       # 2.7 (1529r): Wi-Fi on at every start again (owner); 2.6 kept the saved state. 2.5 (1529k): one copy at a time (lock file)
POLL = 1.0
SETTLE = 3.0
RESCAN = 15          # polls between device rescans (late AirPort devices)
CMD_TIMEOUT = 10.0   # seconds; a networksetup call that takes longer is killed and logged

IOKit = ctypes.cdll.LoadLibrary('/System/Library/Frameworks/IOKit.framework/IOKit')
CF = ctypes.cdll.LoadLibrary('/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation')

IOKit.IOServiceMatching.restype = ctypes.c_void_p
IOKit.IOServiceMatching.argtypes = [ctypes.c_char_p]
IOKit.IOServiceGetMatchingService.restype = ctypes.c_uint32
IOKit.IOServiceGetMatchingService.argtypes = [ctypes.c_uint32, ctypes.c_void_p]
IOKit.IORegistryEntryCreateCFProperty.restype = ctypes.c_void_p
IOKit.IORegistryEntryCreateCFProperty.argtypes = [ctypes.c_uint32, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_uint32]
IOKit.IORegistryEntrySetCFProperty.restype = ctypes.c_int
IOKit.IORegistryEntrySetCFProperty.argtypes = [ctypes.c_uint32, ctypes.c_void_p, ctypes.c_void_p]
IOKit.IOObjectRelease.restype = ctypes.c_int
IOKit.IOObjectRelease.argtypes = [ctypes.c_uint32]
CF.CFStringCreateWithCString.restype = ctypes.c_void_p
CF.CFStringCreateWithCString.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_uint32]
CF.CFGetTypeID.restype = ctypes.c_ulong
CF.CFGetTypeID.argtypes = [ctypes.c_void_p]
CF.CFBooleanGetTypeID.restype = ctypes.c_ulong
CF.CFBooleanGetValue.restype = ctypes.c_ubyte
CF.CFBooleanGetValue.argtypes = [ctypes.c_void_p]
CF.CFNumberGetTypeID.restype = ctypes.c_ulong
CF.CFNumberGetValue.restype = ctypes.c_ubyte
CF.CFNumberGetValue.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_void_p]
CF.CFRelease.argtypes = [ctypes.c_void_p]
kCFBooleanTrue = ctypes.c_void_p.in_dll(CF, 'kCFBooleanTrue')
kCFBooleanFalse = ctypes.c_void_p.in_dll(CF, 'kCFBooleanFalse')
kCFStringEncodingUTF8 = 0x08000100

KEY_WLAN = CF.CFStringCreateWithCString(None, b'wlan-radio', kCFStringEncodingUTF8)

ECHO = False
PREFS = '/Library/Preferences/SystemConfiguration/preferences.plist'


def log(msg):
    syslog.syslog(syslog.LOG_NOTICE, msg)
    if ECHO:
        sys.stdout.write(time.strftime('%H:%M:%S ') + msg + '\n')
        sys.stdout.flush()


def onoff(b):
    return b and 'on' or 'off'


def kext_service():
    m = IOKit.IOServiceMatching(b'SMC5920G')
    if not m:
        return 0
    return IOKit.IOServiceGetMatchingService(0, m)     # consumes m


def get_radio(svc):
    ref = IOKit.IORegistryEntryCreateCFProperty(svc, KEY_WLAN, None, 0)
    if not ref:
        return None
    try:
        if CF.CFGetTypeID(ref) != CF.CFBooleanGetTypeID():
            return None
        return bool(CF.CFBooleanGetValue(ref))
    finally:
        CF.CFRelease(ref)


def set_radio(svc, on):
    val = kCFBooleanTrue if on else kCFBooleanFalse
    kr = IOKit.IORegistryEntrySetCFProperty(svc, KEY_WLAN, val)
    log('radio %s (kern_return 0x%x)' % (onoff(on), kr & 0xffffffff))
    return kr == 0


def set_key(svc, key, on):
    """Set one boolean property on SMC5920G (wlan-radio, bt-radio, wlan-radio-cycle, bt-radio-cycle)."""
    k = CF.CFStringCreateWithCString(None, key.encode('ascii'), kCFStringEncodingUTF8)
    try:
        kr = IOKit.IORegistryEntrySetCFProperty(svc, k, kCFBooleanTrue if on else kCFBooleanFalse)
    finally:
        CF.CFRelease(k)
    return kr & 0xffffffff


def get_key_num(svc, key):
    """Integer property of SMC5920G, None if missing."""
    k = CF.CFStringCreateWithCString(None, key.encode('ascii'), kCFStringEncodingUTF8)
    try:
        ref = IOKit.IORegistryEntryCreateCFProperty(svc, k, None, 0)
    finally:
        CF.CFRelease(k)
    if not ref:
        return None
    try:
        if CF.CFGetTypeID(ref) != CF.CFNumberGetTypeID():
            return None
        v = ctypes.c_longlong(0)
        if not CF.CFNumberGetValue(ref, 4, ctypes.byref(v)):     # kCFNumberSInt64Type
            return None
        return v.value
    finally:
        CF.CFRelease(ref)


def get_key_bool(svc, key):
    k = CF.CFStringCreateWithCString(None, key.encode('ascii'), kCFStringEncodingUTF8)
    try:
        ref = IOKit.IORegistryEntryCreateCFProperty(svc, k, None, 0)
    finally:
        CF.CFRelease(k)
    if not ref:
        return None
    try:
        if CF.CFGetTypeID(ref) != CF.CFBooleanGetTypeID():
            return None
        return bool(CF.CFBooleanGetValue(ref))
    finally:
        CF.CFRelease(ref)


def run(args, timeout=CMD_TIMEOUT):
    """Output of args (stdout+stderr), or None if it could not run or took longer than timeout (then killed)."""
    f = tempfile.TemporaryFile()
    try:
        try:
            p = subprocess.Popen(args, stdout=f, stderr=subprocess.STDOUT, stdin=open(os.devnull))
        except OSError:
            log('cannot run %s' % args[0])
            return None
        end = time.time() + timeout
        while p.poll() is None:
            if time.time() > end:
                try:
                    p.kill()
                except OSError:
                    pass
                p.wait()
                log('timeout after %ds, killed: %s' % (timeout, ' '.join(args)))
                return None
            time.sleep(0.1)
        f.seek(0)
        out = f.read()
    finally:
        f.close()
    if not isinstance(out, str):
        out = out.decode('utf-8', 'replace')
    return out


def ioreg_devices():
    """BSD names of every IO80211Interface (one per AirPort card with a driver attached)."""
    out = run(['/usr/sbin/ioreg', '-r', '-c', 'IO80211Interface', '-d', '1']) or ''
    devs = []
    for d in re.findall(r'"BSD Name" = "([^"]+)"', out):
        if d not in devs:
            devs.append(d)
    devs.sort()
    return devs


def networksetup_ports():
    """[(hardware port, device)] for every AirPort / Wi-Fi port networksetup lists."""
    res, port = [], None
    for line in (run(['/usr/sbin/networksetup', '-listallhardwareports']) or '').splitlines():
        if line.startswith('Hardware Port:'):
            port = line.split(':', 1)[1].strip()
        elif line.startswith('Device:') and port and (port.startswith('AirPort') or port.startswith('Wi-Fi')):
            res.append((port, line.split(':', 1)[1].strip()))
    return res


def airport_devices():
    devs = ioreg_devices()
    if not devs:
        devs = sorted(set([d for p, d in networksetup_ports() if d]))
    return devs


def airport_power_raw(dev):
    return (run(['/usr/sbin/networksetup', '-getairportpower', dev]) or '').strip()


def airport_power(dev):
    out = airport_power_raw(dev)
    if out.endswith(': On'):
        return True
    if out.endswith(': Off'):
        return False
    return None


def set_airport_power(dev, on):
    t = time.time()
    out = run(['/usr/sbin/networksetup', '-setairportpower', dev, onoff(on)])
    if out is None:
        res = 'timed out'
    else:
        res = out.strip().replace('\n', ' | ') or 'ok'
    log('AirPort %s power %s: %s (%.1fs)' % (dev, onoff(on), res, time.time() - t))
    return out is not None


def read_prefs():
    import plistlib
    try:
        return plistlib.readPlist(PREFS)                    # XML (normal on 10.6/10.7)
    except Exception:
        pass
    tmp = tempfile.mktemp(suffix='.plist')
    try:
        try:
            if run(['/usr/bin/plutil', '-convert', 'xml1', '-o', tmp, PREFS]) is None:
                return None
            return plistlib.readPlist(tmp)
        except Exception:
            return None
    finally:
        try:
            os.unlink(tmp)
        except OSError:
            pass


def power_enabled():
    """Any AirPort with PowerEnabled = 1 in SystemConfiguration preferences (airportd's saved on/off). None if unknown."""
    p = read_prefs()
    if not p:
        return None
    vals = []
    for svc in (p.get('NetworkServices') or {}).values():
        ap = isinstance(svc, dict) and svc.get('AirPort')
        if isinstance(ap, dict) and 'PowerEnabled' in ap:
            vals.append(bool(ap['PowerEnabled']))
    for itf in (((p.get('System') or {}).get('Network') or {}).get('Interface') or {}).values():
        ap = isinstance(itf, dict) and itf.get('AirPort')
        if isinstance(ap, dict) and 'PowerEnabled' in ap:
            vals.append(bool(ap['PowerEnabled']))
    if not vals:
        return None
    return True in vals


def powers(devs):
    res = {}
    for d in devs:
        p = airport_power(d)
        if p is not None:
            res[d] = p
    return res


def status():
    svc = kext_service()
    print('acer-wifi-sync %s status' % VERSION)
    if svc:
        print('SMC5920G: found, wlan-radio = %s' % get_radio(svc))
    else:
        print('SMC5920G: NOT found (daemon waits for it)')
    print('IORegistry AirPort devices (IO80211Interface): %s' % (', '.join(ioreg_devices()) or 'none'))
    print('networksetup AirPort ports: %s' % (', '.join(['%s = %s' % pd for pd in networksetup_ports()]) or 'none'))
    for d in airport_devices():
        t = time.time()
        print('  %s: %s (%.1fs)' % (d, airport_power_raw(d) or 'no answer / timeout', time.time() - t))
    print('preferences.plist PowerEnabled (any AirPort): %s' % power_enabled())
    out = run(['/bin/launchctl', 'list']) or ''
    print('daemon org.acer5920g.wifisync loaded: %s' % ('org.acer5920g.wifisync' in out))


def main():
    log('%s started' % VERSION)
    svc = 0
    devs = []
    last = {}                    # device -> last seen AirPort power
    last_radio = None
    expect_radio = None          # radio state we set ourselves (not a button press)
    quiet_until = 0.0
    started = False
    last_pe = None
    last_cycles = None           # SMC5920G wlan-radio-cycles: a radio power-cycle (prefpane / CLI "wifi cycle")
    waiting = False
    n = 0
    while True:
        time.sleep(POLL)
        n += 1
        if not svc:
            svc = kext_service()
            if not svc:
                if not waiting:
                    log('waiting for SMC5920G')
                    waiting = True
                continue
            log('SMC5920G found')
        if not devs or n % RESCAN == 0:
            found = airport_devices()
            if found != devs:
                log('AirPort devices: %s' % (', '.join(found) or 'none'))
                for d in found:
                    if d not in devs and started and last_radio is not None:
                        set_airport_power(d, last_radio)       # late device follows the radio
                devs = found
            if not devs:
                continue
        cycles = get_key_num(svc, 'wlan-radio-cycles')
        if cycles is None:
            cycles = 0                           # SMC5920G <= 1.5.5 publishes the counter only after the first cycle
        if cycles is not None and last_cycles is not None and cycles != last_cycles and started:
            # the card was switched off and on (W_DISABLE#) faster than this loop polls: restart AirPort power
            log('WLAN radio power-cycled (count %d): restarting AirPort power' % cycles)
            time.sleep(SETTLE)
            for d in devs:
                set_airport_power(d, False)
            time.sleep(1.0)
            for d in devs:
                set_airport_power(d, True)
            last = dict([(d, True) for d in devs])
            last_radio = True
            quiet_until = time.time() + SETTLE
        if cycles is not None:
            last_cycles = cycles
        radio = get_radio(svc)
        if radio is None:
            log('SMC5920G wlan-radio unreadable, re-matching')
            IOKit.IOObjectRelease(svc)
            svc = 0
            continue
        cur = powers(devs)
        if not cur:
            log('no AirPort power readable for %s, rescanning' % ', '.join(devs))
            devs = []
            continue
        now = time.time()
        if not started:
            # WiFi on by default
            log('start: radio %s, AirPort %s' % (onoff(radio), ', '.join(['%s %s' % (d, onoff(cur.get(d))) for d in devs])))
            if not radio:
                expect_radio = True
                set_radio(svc, True)
                time.sleep(SETTLE)
            for d in devs:
                if not cur.get(d):
                    set_airport_power(d, True)
            started = True
            last_radio = True
            last = dict([(d, True) for d in devs])
            quiet_until = time.time() + SETTLE
            log('start done')
            continue
        button = radio != last_radio and radio != expect_radio
        if now < quiet_until and not button:
            # settling after our own change: AirPort power readings may still move; the radio is what we expect
            last = cur
            if radio == expect_radio:
                expect_radio = None
            last_radio = radio
            continue
        if button:
            # wireless button (also inside the settle window of the previous press): every AirPort follows
            log('wireless button: radio %s' % onoff(radio))
            if radio:
                # restart AirPort power so the driver comes up on a radio that is really on, then rejoins
                for d in devs:
                    if cur.get(d):
                        set_airport_power(d, False)
                time.sleep(1.0)
            for d in devs:
                set_airport_power(d, radio)      # always: keeps PowerEnabled in step, so a later "Turn AirPort On" is seen
            last_radio, expect_radio = radio, None
            last_pe = radio
            last = dict([(d, radio) for d in devs])
            quiet_until = time.time() + SETTLE
            continue
        if radio == expect_radio:
            expect_radio = None
        last_radio = radio
        changed = [d for d in cur if d in last and cur[d] != last[d]]
        for d in changed:
            log('AirPort %s switched %s in OS X' % (d, onoff(cur[d])))
        pe = None
        if not radio:
            pe = power_enabled()                 # only needed while the radio is off
        asked_on = (True in [cur[d] for d in changed]) or (pe and last_pe is False)
        if not radio and asked_on:
            # "Turn AirPort On" while the button had the radio off: radio on, then power the cards again
            log('AirPort on requested in OS X while the radio is off: radio on')
            expect_radio = True
            set_radio(svc, True)
            time.sleep(SETTLE)
            for d in devs:
                set_airport_power(d, True)
            last_radio = True
            cur = dict([(d, True) for d in devs])
            quiet_until = time.time() + SETTLE
            pe = True
        last_pe = pe
        last = cur


def cli_radio(dev, what):
    """dev 'wifi' / 'bt', what 'on' / 'off' / 'cycle'. Returns the exit status."""
    svc = kext_service()
    if not svc:
        print('SMC5920G not found (EFI without the sensors kext?)')
        return 1
    base = dev == 'wifi' and 'wlan-radio' or 'bt-radio'
    name = dev == 'wifi' and 'WLAN' or 'Bluetooth'
    if what == 'cycle':
        kr = set_key(svc, base + '-cycle', True)
    else:
        kr = set_key(svc, base, what == 'on')
    if kr == 0xE00002D8:                     # kIOReturnNotReady
        print('%s: sleep or wake in progress, try again in a few seconds' % name)
        return 1
    time.sleep(1.0)
    state = get_key_bool(svc, base)
    print('%s radio %s: %s (kern_return 0x%x), radio now %s' % (name, what, kr == 0 and 'ok' or 'FAILED', kr,
                                                               state is None and 'unknown' or onoff(state)))
    daemon = 'org.acer5920g.wifisync' in (run(['/bin/launchctl', 'list']) or '')
    if dev == 'wifi' and state and what in ('on', 'cycle') and daemon:
        print('acer-wifi-sync daemon is running: it powers the AirPort interface back on')
    elif dev == 'wifi' and state and what in ('on', 'cycle'):
        # the card comes back with the AirPort interface still off in OS X: power it like "Turn AirPort On"
        time.sleep(2.0)
        for d in airport_devices():
            if what == 'cycle':
                set_airport_power(d, False)
                time.sleep(1.0)
            set_airport_power(d, True)
            print('AirPort %s: %s' % (d, airport_power_raw(d) or 'no answer'))
    return kr == 0 and 0 or 1


def trace():
    out = run(['/usr/sbin/ioreg', '-rc', 'SMC5920G', '-d', '1']) or ''
    keys = ('"last-sleep"', '"sleep-trace"', '"sleep-wake-interest"', '"wake-count"', '"tsc-skew-boot"', '"tsc-skew-wake"',
            '"tsc-hpet-khz"', '"wake-watchdog-sec"', '"wlan-radio"', '"bt-radio"')
    found = False
    for line in out.splitlines():
        l = line.strip().lstrip('|').strip()
        for k in keys:
            if l.startswith(k):
                print(l)
                found = True
    if not found:
        print('SMC5920G 1.5.0 not loaded (no sleep trace properties)')
    return found and 0 or 1


if __name__ == '__main__':
    if len(sys.argv) > 1 and sys.argv[1] == 'status':
        status()
        sys.exit(0)
    if len(sys.argv) > 1 and sys.argv[1] == 'trace':
        sys.exit(trace())
    if len(sys.argv) > 1 and sys.argv[1] in ('wifi', 'bt'):
        if len(sys.argv) < 3 or sys.argv[2] not in ('on', 'off', 'cycle'):
            print('usage: %s wifi|bt on|off|cycle' % sys.argv[0])
            sys.exit(2)
        ECHO = sys.stdout.isatty()
        sys.exit(cli_radio(sys.argv[1], sys.argv[2]))
    ECHO = sys.stdout.isatty()
    # 2.5: one copy at a time. launchd runs one per job, but a second one started by hand (or by an old copy of the
    # plist under another label) would answer every button press twice. The lock goes with the process.
    try:
        import fcntl
        LOCK = open('/var/run/acer-wifi-sync.lock', 'w')
    except (IOError, OSError, ImportError):
        LOCK = None          # not root: no lock, as before
    if LOCK is not None:
        try:
            fcntl.flock(LOCK, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except (IOError, OSError):
            log('%s: another copy is running, this one stops' % VERSION)
            time.sleep(30)   # (under KeepAlive: no faster than this)
            sys.exit(0)
    try:
        main()
    except KeyboardInterrupt:
        log('stopped (Ctrl-C)')
    except Exception:
        import traceback
        log('stopped: ' + traceback.format_exc().replace('\n', ' | '))
        raise
