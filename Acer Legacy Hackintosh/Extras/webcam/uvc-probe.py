#!/usr/bin/python
# -*- coding: utf-8 -*-
"""
uvc-probe.py - read what a UVC webcam and Mac OS X negotiate (PROBE/COMMIT), without disturbing it.

For the Acer Aspire 5920G Crystal Eye (Suyin 064e:a101 / a103, Sonix inside), but works for any UVC camera.
Runs with the system Python of Mac OS X 10.6-10.7 (2.6-2.7, ctypes only, nothing to install).

  python uvc-probe.py              one snapshot: device, controller, speed, descriptors, PROBE/COMMIT
  python uvc-probe.py --survey     as the plain run, then try every frame size / rate with PROBE (nothing committed)
  python uvc-probe.py --watch      print a line every time the streaming alt setting or COMMIT changes
                                   (start it, then open Photo Booth / iChat, then do the CamTwist trick)
  python uvc-probe.py --vid 0x064e --pid 0xa101    pick a camera explicitly
  python uvc-probe.py --kick [--variant=A|B|C|D|E]      while Photo Booth shows black: re-negotiate the stream NOW
  python uvc-probe.py --autokick --variant=X        stay running; kick every time an app starts the camera

--kick / --autokick are the only modes that write to the camera (UVC SET_CUR PROBE + COMMIT on endpoint 0,
the same requests a second capture client such as CamTwist sends). They never change the alt setting, never
open the device and never touch the iso pipe the app is using. Variants:
  A  re-commit the values that are committed now
  B  as A, but frame size and payload clamped to what the descriptors allow (Linux uvcvideo does this)
  C  commit another frame size, then the original one again (what CamTwist "Force camera resolution" toggles)

Without --kick/--autokick only GET requests (GET_CUR/MIN/MAX/DEF on VS_PROBE and VS_COMMIT) are sent. The device is never opened,
configured or reset, so a running capture session is not affected. (IOUSBDeviceUserClientV2::DeviceRequestIn
does not require the device to be open; checked against IOUSBFamily-424.4.1 source.) The current alt setting
is read with a standard GET_INTERFACE request, since IOUSBInterface only publishes bAlternateSetting at init.
"""
# no 'from __future__ import print_function' (Python 2.6+): every print() here takes one argument, so it reads
# the same as a Python 2.5 print statement (10.5's /usr/bin/python is 2.5)
import ctypes, ctypes.util, os, stat, struct, sys, time

# 26 Nov: the owner's uvc-autokick.log had grown to 118 KB, because every wake prints the camera's descriptors again and
# the agent never stops. In --autokick mode the log is cut back to its last 60 KB once it passes 200 KB. launchd opens the
# log with O_APPEND, so after the cut its later writes land at the new end. Only the agent's own log file is touched.
LOG_PATH = os.path.expanduser('~/Library/Logs/uvc-autokick.log')

def now():
    """1529k: day and time - the agent's log runs for weeks, and its lines had the time of day only."""
    return time.strftime('%d %b %H:%M:%S')

def trim_log(limit=200000, keep=60000):
    try:
        sys.stdout.flush()
        fd = sys.stdout.fileno()
        st = os.fstat(fd)
        if not stat.S_ISREG(st.st_mode) or st.st_size <= limit:
            return
        lt = os.stat(LOG_PATH)
        if (lt.st_dev, lt.st_ino) != (st.st_dev, st.st_ino):
            return          # stdout is not the agent's log (run from Terminal, or redirected elsewhere)
        f = open(LOG_PATH, 'rb')
        try:
            f.seek(-keep, 2)
            tail = f.read()
        finally:
            f.close()
        cut = tail.find('\n'.encode('ascii'))
        tail = tail[cut + 1:] if cut >= 0 else tail
        os.ftruncate(fd, 0)
        os.write(fd, ('%s log trimmed: it was %d KB, the last %d KB are kept\n' % (
            time.strftime('%d %b %H:%M:%S'), st.st_size // 1024, len(tail) // 1024)).encode('ascii') + tail)
    except (OSError, IOError, ValueError):
        pass

# ---------------------------------------------------------------- frameworks
CF = ctypes.cdll.LoadLibrary('/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation')
IOK = ctypes.cdll.LoadLibrary('/System/Library/Frameworks/IOKit.framework/IOKit')

c_void_p, c_uint32, c_int32, c_uint8, c_uint16, c_char_p = (ctypes.c_void_p, ctypes.c_uint32, ctypes.c_int32,
                                                             ctypes.c_uint8, ctypes.c_uint16, ctypes.c_char_p)
PTR = ctypes.sizeof(c_void_p)

class IOUSBDevRequest(ctypes.Structure):           # IOUSBFamily USB.h
    _fields_ = [('bmRequestType', c_uint8), ('bRequest', c_uint8), ('wValue', c_uint16), ('wIndex', c_uint16),
                ('wLength', c_uint16), ('pData', c_void_p), ('wLenDone', c_uint32)]

CF.CFStringCreateWithCString.restype = c_void_p
CF.CFStringCreateWithCString.argtypes = [c_void_p, c_char_p, c_uint32]
CF.CFUUIDCreateFromString.restype = c_void_p
CF.CFUUIDCreateFromString.argtypes = [c_void_p, c_void_p]
CF.CFGetTypeID.restype = ctypes.c_ulong
CF.CFGetTypeID.argtypes = [c_void_p]
CF.CFNumberGetTypeID.restype = ctypes.c_ulong
CF.CFStringGetTypeID.restype = ctypes.c_ulong
CF.CFNumberGetValue.argtypes = [c_void_p, ctypes.c_int, c_void_p]
CF.CFStringGetCString.argtypes = [c_void_p, c_char_p, ctypes.c_long, c_uint32]
CF.CFRelease.argtypes = [c_void_p]

IOK.IOServiceMatching.restype = c_void_p
IOK.IOServiceMatching.argtypes = [c_char_p]
IOK.IOServiceGetMatchingServices.argtypes = [c_uint32, c_void_p, ctypes.POINTER(c_uint32)]
IOK.IOIteratorNext.restype = c_uint32
IOK.IOIteratorNext.argtypes = [c_uint32]
IOK.IOObjectRelease.argtypes = [c_uint32]
IOK.IOObjectGetClass.argtypes = [c_uint32, ctypes.c_char_p]
IOK.IORegistryEntryCreateCFProperty.restype = c_void_p
IOK.IORegistryEntryCreateCFProperty.argtypes = [c_uint32, c_void_p, c_void_p, c_uint32]
IOK.IORegistryEntryGetParentEntry.argtypes = [c_uint32, c_char_p, ctypes.POINTER(c_uint32)]
IOK.IORegistryEntryGetChildIterator.argtypes = [c_uint32, c_char_p, ctypes.POINTER(c_uint32)]
IOK.IOCreatePlugInInterfaceForService.argtypes = [c_uint32, c_void_p, c_void_p, ctypes.POINTER(c_void_p),
                                                   ctypes.POINTER(c_int32)]

UTF8 = 0x08000100

def cfstr(s):
    return CF.CFStringCreateWithCString(None, s.encode('ascii'), UTF8)

def uuid(s):
    return CF.CFUUIDCreateFromString(None, cfstr(s))

kIOUSBDeviceUserClientTypeID = uuid('9DC7B780-9EC0-11D4-A54F-000A27052861')
kIOCFPlugInInterfaceID = uuid('C244E858-109C-11D4-91D4-0050E4C6426F')

# 19 Nov: no struct by value through ctypes. Python 2.7.5 on 10.9.5 died in ffi_call -> abort() (Apple libffi 18.1) with
# CFUUIDBytes as a return/argument type. A 16-byte CFUUIDBytes by value is two 64-bit integer arguments on x86_64 and the
# same 16 stack bytes on i386, so QueryInterface takes it as two c_uint64 built here from the UUID text.
def uuid_words(s):
    import struct, binascii
    return struct.unpack('<QQ', binascii.unhexlify(s.replace('-', '').encode('ascii')))

IID_IOUSBDeviceInterface = uuid_words('5C8187D0-9EF3-11D4-8B45-000A27052861')

def prop(entry, key):
    ref = IOK.IORegistryEntryCreateCFProperty(entry, cfstr(key), None, 0)
    if not ref:
        return None
    try:
        t = CF.CFGetTypeID(ref)
        if t == CF.CFNumberGetTypeID():
            v = ctypes.c_int64(0)
            CF.CFNumberGetValue(ref, 4, ctypes.byref(v))        # kCFNumberSInt64Type
            return v.value
        if t == CF.CFStringGetTypeID():
            buf = ctypes.create_string_buffer(512)
            if CF.CFStringGetCString(ref, buf, 512, UTF8):
                return buf.value.decode('utf-8', 'replace')
        return '<cf type %d>' % t
    finally:
        CF.CFRelease(ref)

def classname(entry):
    buf = ctypes.create_string_buffer(128)
    IOK.IOObjectGetClass(entry, buf)
    return buf.value.decode('ascii', 'replace')

def services(name):
    it = c_uint32(0)
    IOK.IOServiceGetMatchingServices(0, IOK.IOServiceMatching(name.encode('ascii')), ctypes.byref(it))
    out = []
    while True:
        s = IOK.IOIteratorNext(it.value)
        if not s:
            break
        out.append(s)
    IOK.IOObjectRelease(it.value)
    return out

def children(entry):
    it = c_uint32(0)
    IOK.IORegistryEntryGetChildIterator(entry, 'IOService'.encode('ascii'), ctypes.byref(it))
    out = []
    while True:
        s = IOK.IOIteratorNext(it.value)
        if not s:
            break
        out.append(s)
    IOK.IOObjectRelease(it.value)
    return out

def host_controller(entry):
    """Walk up the IOService plane to the USB host controller driver (AppleUSBEHCI / AppleUSBUHCI ...)."""
    cur = entry
    for _ in range(12):
        p = c_uint32(0)
        if IOK.IORegistryEntryGetParentEntry(cur, 'IOService'.encode('ascii'), ctypes.byref(p)) != 0:
            return '?'
        cur = p.value
        c = classname(cur)
        if 'HCI' in c:
            return c
    return '?'

# ---------------------------------------------------------------- COM-style vtable calls
def vt(obj, index, restype, *argtypes):
    """Function pointer `index` of the vtable of a CFPlugIn object (obj is the C `**` pointer)."""
    table = c_void_p.from_address(obj).value
    fp = c_void_p.from_address(table + index * PTR).value
    return ctypes.CFUNCTYPE(restype, c_void_p, *argtypes)(fp)

QI, RELEASE = 1, 3                       # IUNKNOWN_C_GUTS: _reserved, QueryInterface, AddRef, Release
DEV_GET_SPEED, DEV_GET_CONFDESC, DEV_REQUEST = 18, 21, 26   # IOUSBDeviceInterface (4 + index in struct)

def open_device_interface(service):
    plugin, score = c_void_p(0), c_int32(0)
    kr = IOK.IOCreatePlugInInterfaceForService(service, kIOUSBDeviceUserClientTypeID, kIOCFPlugInInterfaceID,
                                               ctypes.byref(plugin), ctypes.byref(score))
    if kr != 0 or not plugin.value:
        raise RuntimeError('IOCreatePlugInInterfaceForService failed 0x%08x' % (kr & 0xffffffff))
    dev = c_void_p(0)
    hr = vt(plugin.value, QI, c_int32, ctypes.c_uint64, ctypes.c_uint64, ctypes.POINTER(c_void_p))(
        plugin.value, IID_IOUSBDeviceInterface[0], IID_IOUSBDeviceInterface[1], ctypes.byref(dev))
    vt(plugin.value, RELEASE, c_uint32)(plugin.value)
    if hr != 0 or not dev.value:
        raise RuntimeError('QueryInterface(IOUSBDeviceInterface) failed 0x%08x' % (hr & 0xffffffff))
    return dev.value

def control_in(dev, bmRequestType, bRequest, wValue, wIndex, length):
    buf = ctypes.create_string_buffer(length)
    req = IOUSBDevRequest(bmRequestType, bRequest, wValue, wIndex, length, ctypes.cast(buf, c_void_p), 0)
    kr = vt(dev, DEV_REQUEST, c_int32, ctypes.POINTER(IOUSBDevRequest))(dev, ctypes.byref(req))
    if kr != 0:
        return kr & 0xffffffff, None
    return 0, buf.raw[:req.wLenDone]

def control_out(dev, bmRequestType, bRequest, wValue, wIndex, data):
    buf = ctypes.create_string_buffer(data, len(data))
    req = IOUSBDevRequest(bmRequestType, bRequest, wValue, wIndex, len(data), ctypes.cast(buf, c_void_p), 0)
    kr = vt(dev, DEV_REQUEST, c_int32, ctypes.POINTER(IOUSBDevRequest))(dev, ctypes.byref(req))
    return kr & 0xffffffff

def config_descriptor(dev):
    p = c_void_p(0)
    kr = vt(dev, DEV_GET_CONFDESC, c_int32, c_uint8, ctypes.POINTER(c_void_p))(dev, 0, ctypes.byref(p))
    if kr != 0 or not p.value:
        return None
    total = struct.unpack('<H', ctypes.string_at(p.value + 2, 2))[0]
    return ctypes.string_at(p.value, total)

# ---------------------------------------------------------------- UVC
GET_CUR, GET_MIN, GET_MAX, GET_DEF = 0x81, 0x82, 0x83, 0x87
VS_PROBE, VS_COMMIT = 1, 2
FIELDS = ('bmHint', 'bFormatIndex', 'bFrameIndex', 'dwFrameInterval', 'wKeyFrameRate', 'wPFrameRate',
          'wCompQuality', 'wCompWindowSize', 'wDelay', 'dwMaxVideoFrameSize', 'dwMaxPayloadTransferSize')

def decode_ctrl(b):
    if not b or len(b) < 26:
        return None
    return dict(zip(FIELDS, struct.unpack('<HBBIHHHHHII', b[:26])))

def parse_config(cd):
    """Return VS interface number, {alt: effective max bytes per microframe}, formats {idx: (kind, {frame: (w,h,fs)})}."""
    i, cur_if, cur_alt, cur_cls, cur_sub = 0, None, None, None, None
    vs_if, alts, formats, fmt = None, {}, {}, None
    while i + 2 <= len(cd):
        bl, bt = ord(cd[i:i+1]), ord(cd[i+1:i+2])
        if bl < 2:
            break
        d = cd[i:i+bl]
        if bt == 4 and bl >= 9:                                     # interface
            cur_if, cur_alt, cur_cls, cur_sub = ord(d[2:3]), ord(d[3:4]), ord(d[5:6]), ord(d[6:7])
            if cur_cls == 14 and cur_sub == 2:
                vs_if = cur_if
        elif bt == 5 and bl >= 7 and cur_cls == 14 and cur_sub == 2:  # endpoint in VS interface
            w = struct.unpack('<H', d[4:6])[0]
            alts[cur_alt] = (w & 0x7ff) * (1 + ((w >> 11) & 3))
        elif bt == 0x24 and cur_cls == 14 and cur_sub == 2 and bl >= 3:
            sub = ord(d[2:3])
            if sub in (4, 6, 0x10):                                 # uncompressed / MJPEG / frame-based format
                fmt = ord(d[3:4])
                formats[fmt] = ({4: 'uncompressed', 6: 'MJPEG', 0x10: 'frame-based'}[sub], {})
                if sub == 4:
                    formats[fmt] = ('uncompressed ' + guid_fourcc(d[5:21]), {})
            elif sub in (5, 7, 0x11) and fmt is not None and bl >= 9:
                fi = ord(d[3:4])
                w, h = struct.unpack('<HH', d[5:9])
                fs = struct.unpack('<I', d[17:21])[0] if bl >= 21 and sub in (5, 7) else 0
                formats[fmt][1][fi] = (w, h, fs)
        i += bl
    return vs_if, alts, formats

def guid_fourcc(g):
    try:
        cc = g[:4].decode('ascii')
        return cc if cc.isalnum() else g[:4].hex() if hasattr(g, 'hex') else repr(g[:4])
    except Exception:
        return '?'

def check(ctrl, alts, formats):
    """Flag values that a strict UVC host (Apple's DAL path) could trip over."""
    notes = []
    if not ctrl:
        return ['no data']
    maxpkt = max(alts.values()) if alts else 0
    f = formats.get(ctrl['bFormatIndex'])
    if f is None:
        notes.append('bFormatIndex %d not in descriptors' % ctrl['bFormatIndex'])
    else:
        fr = f[1].get(ctrl['bFrameIndex'])
        if fr is None:
            notes.append('bFrameIndex %d not in format %d' % (ctrl['bFrameIndex'], ctrl['bFormatIndex']))
        else:
            w, h, fs = fr
            if 'uncompressed' in f[0] and ctrl['dwMaxVideoFrameSize'] != w * h * 2:
                notes.append('dwMaxVideoFrameSize %d != %dx%dx2 = %d' % (ctrl['dwMaxVideoFrameSize'], w, h, w * h * 2))
            if ctrl['dwFrameInterval'] == 0:
                notes.append('dwFrameInterval 0')
    if maxpkt and ctrl['dwMaxPayloadTransferSize'] > maxpkt:
        notes.append('dwMaxPayloadTransferSize %d > largest alt setting %d bytes/uframe: a strict host finds no alt '
                     'setting (Linux clamps this; see uvc_video.c "UVC non compliance")' % (ctrl['dwMaxPayloadTransferSize'], maxpkt))
    if ctrl['dwMaxPayloadTransferSize'] == 0:
        notes.append('dwMaxPayloadTransferSize 0')
    return notes or ['looks sane']

def fmt_ctrl(c):
    if not c:
        return 'n/a'
    return ('fmt %(bFormatIndex)d frame %(bFrameIndex)d interval %(dwFrameInterval)d hint 0x%(bmHint)04x '
            'frameSize %(dwMaxVideoFrameSize)d payload %(dwMaxPayloadTransferSize)d delay %(wDelay)d' % c)

SET_CUR = 0x01

def encode_ctrl(c):
    return struct.pack('<HBBIHHHHHII', *[c[f] for f in FIELDS])

def negotiate(dev, vs_if, fmt, frame, interval, maxpkt, frames, clamp):
    """UVC 1.0 4.3.1.1: SET_CUR PROBE (hint: keep frame interval), GET_CUR PROBE, SET_CUR COMMIT."""
    want = dict((f, 0) for f in FIELDS)
    want.update(bmHint=1, bFormatIndex=fmt, bFrameIndex=frame, dwFrameInterval=interval)
    kr = control_out(dev, 0x21, SET_CUR, VS_PROBE << 8, vs_if, encode_ctrl(want))
    if kr:
        return 'SET_CUR PROBE error 0x%08x' % kr
    kr, data = control_in(dev, 0xA1, GET_CUR, VS_PROBE << 8, vs_if, 26)
    got = decode_ctrl(data) if not kr else None
    if not got:
        return 'GET_CUR PROBE error 0x%08x' % kr
    note = 'camera answered ' + fmt_ctrl(got)
    if clamp:
        w, h, fs = frames.get(got['bFrameIndex'], (0, 0, 0))
        if w and got['dwMaxVideoFrameSize'] != w * h * 2:
            got['dwMaxVideoFrameSize'] = w * h * 2
        if maxpkt and (got['dwMaxPayloadTransferSize'] > maxpkt or got['dwMaxPayloadTransferSize'] == 0):
            got['dwMaxPayloadTransferSize'] = maxpkt
        note += ' | committing clamped ' + fmt_ctrl(got)
    kr = control_out(dev, 0x21, SET_CUR, VS_COMMIT << 8, vs_if, encode_ctrl(got))
    if kr:
        return note + ' | SET_CUR COMMIT error 0x%08x' % kr
    return note + ' | committed'

def big_frame(frames):
    """the largest frame size the descriptors list (21 Nov: UVC5920G hides 640x480, so it is not always frame 1)"""
    return max(frames, key=lambda k: frames[k][0] * frames[k][1]) if frames else 1

RATE_LIMIT = 10e6      # bytes per second of video the E variant allows (640x480 YUY2: 15 fps = 9.2 MB/s)

def kick(dev, vs_if, alts, formats, variant):
    """Re-negotiate the running stream the way a second capture client (CamTwist) does.
    A: re-commit what is committed now.  B: same, with frame size / payload clamped to the descriptors.
    C: commit another frame size, then the original one (the 'Force camera resolution' toggle).
    D: UVCProbeFix-style recovery: if the committed frame index is not a real frame of the format, or the
       frame size / payload is garbage, negotiate frame 1 (640x480) instead, with the payload clamped to the
       packet size of the alt setting the app has actually selected."""
    kr, data = control_in(dev, 0xA1, GET_CUR, VS_COMMIT << 8, vs_if, 26)
    cur = decode_ctrl(data) if not kr else None
    if not cur or cur['bFormatIndex'] not in formats:
        fmt = sorted(formats)[0] if formats else 1
        cur = dict((f, 0) for f in FIELDS)
        cur.update(bFormatIndex=fmt, bFrameIndex=big_frame(formats.get(fmt, ('', {}))[1]), dwFrameInterval=333333)
    fmt, frame = cur['bFormatIndex'], cur['bFrameIndex'] or 1
    interval = cur['dwFrameInterval'] or 333333
    frames = formats.get(fmt, ('', {}))[1]
    maxpkt = max(alts.values()) if alts else 0
    log = ['before: ' + fmt_ctrl(cur)]
    if variant in ('D', 'E'):
        w, h, fs = frames.get(frame, (0, 0, 0))
        bad = (frame not in frames or not w or cur['dwMaxVideoFrameSize'] != w * h * 2
               or cur['dwMaxPayloadTransferSize'] == 0 or (maxpkt and cur['dwMaxPayloadTransferSize'] > maxpkt))
        if bad:
            frame = big_frame(frames)
            log.append('committed values invalid -> frame %d' % frame)
            interval = 333333
        alt = current_alt(dev, vs_if)
        if alt and alts.get(alt):
            maxpkt = alts[alt]
            log.append('app is on alt %d (%d B/uframe); payload clamped to that' % (alt, maxpkt))
    if variant == 'E':
        # 19 Nov 14:20, from the owner's uvc-autokick.log: 320x240 and 640x480 are both committed at 30 fps with
        # payload 2848 on alt 6 (3000 B/uframe); 320x240 (4.6 MB/s) plays, 640x480 (18.4 MB/s, every microframe full)
        # never shows a picture. So keep the size and lower the rate until the stream needs at most RATE_LIMIT.
        w, h, fs = frames.get(frame, (0, 0, 0))
        for iv in (interval, 666666, 1000000, 2000000):
            if iv >= interval and w * h * 2 * (10000000.0 / iv) <= RATE_LIMIT:
                if iv != interval:
                    log.append('%dx%d at %d fps is %.1f MB/s -> %d fps' % (w, h, 10000000 // interval,
                               w * h * 2 * (10000000.0 / interval) / 1e6, 10000000 // iv))
                interval = iv
                break
    if variant == 'C':
        other = [k for k in sorted(frames) if k != frame]
        if other:
            log.append('bounce to frame %d: ' % other[-1] + negotiate(dev, vs_if, fmt, other[-1], interval, maxpkt, frames, False))
            time.sleep(0.5)
    log.append('variant %s: ' % variant + negotiate(dev, vs_if, fmt, frame, interval, maxpkt, frames, variant in ('B', 'D', 'E')))
    return log

def survey(dev, vs_if, alts, formats):
    """19 Nov: what does the camera answer to each PROBE an application can send? SET_CUR PROBE + GET_CUR PROBE for
    every frame at 30 / 15 / 10 fps, in the two styles hosts use (sizes left 0; sizes filled in from the descriptors).
    Nothing is committed and the alt setting is not touched; skipped while an application is streaming."""
    alt = current_alt(dev, vs_if)
    if alt in alts:        # this camera answers 232 / 233 when idle and the real alt (6) while streaming
        print('  survey skipped: an application is streaming (alt %s)' % alt)
        return
    maxpkt = max(alts.values()) if alts else 0
    kr, keep = control_in(dev, 0xA1, GET_CUR, VS_PROBE << 8, vs_if, 26)
    print('  survey (PROBE only, no COMMIT):')
    for fi in sorted(formats):
        frames = formats[fi][1]
        for fr in sorted(frames):
            w, h, fs = frames[fr]
            for interval in (333333, 666666, 1000000):
                for style in ('zero', 'filled'):
                    want = dict((f, 0) for f in FIELDS)
                    want.update(bmHint=1, bFormatIndex=fi, bFrameIndex=fr, dwFrameInterval=interval)
                    if style == 'filled':
                        want.update(dwMaxVideoFrameSize=w * h * 2, dwMaxPayloadTransferSize=maxpkt)
                    kr = control_out(dev, 0x21, SET_CUR, VS_PROBE << 8, vs_if, encode_ctrl(want))
                    if kr:
                        print('    %dx%d %2d fps %-6s SET_CUR error 0x%08x' % (w, h, 10000000 // interval, style, kr))
                        continue
                    kr, data = control_in(dev, 0xA1, GET_CUR, VS_PROBE << 8, vs_if, 26)
                    c = decode_ctrl(data) if not kr else None
                    if not c:
                        print('    %dx%d %2d fps %-6s GET_CUR error 0x%08x' % (w, h, 10000000 // interval, style, kr))
                        continue
                    need = c['dwMaxPayloadTransferSize']
                    fits = [a for a in sorted(alts) if alts[a] >= need] if 0 < need <= maxpkt else []
                    print('    %dx%d %2d fps %-6s -> %s | alt %s | %s' % (
                        w, h, 10000000 // interval, style, fmt_ctrl(c), fits[0] if fits else 'NONE',
                        '; '.join(check(c, alts, formats))))
    if keep and len(keep) == 26:
        control_out(dev, 0x21, SET_CUR, VS_PROBE << 8, vs_if, keep)
    sys.stdout.flush()

def current_alt(dev, vs_if):
    """Standard GET_INTERFACE to the camera itself (the IORegistry property is only set at init)."""
    kr, data = control_in(dev, 0x81, 0x0A, 0, vs_if, 1)
    if kr or not data:
        return None
    return ord(data[0:1])

def find_cameras(vid=None, pid=None):
    cams = []
    for s in services('IOUSBDevice'):
        v, p = prop(s, 'idVendor'), prop(s, 'idProduct')
        if vid is not None:
            keep = v == vid and (pid is None or p == pid)
        else:
            # any device with a Video Streaming interface child
            kids = children(s)
            keep = any(classname(ch).startswith('IOUSBInterface') and prop(ch, 'bInterfaceClass') == 14 for ch in kids)
            for ch in kids:
                IOK.IOObjectRelease(ch)
        if keep:
            cams.append(s)
        else:
            IOK.IOObjectRelease(s)      # 21 Nov: the auto-kick looks again after every wake: no leaked handles
    return cams

def release_device(dev):
    try:
        vt(dev, RELEASE, c_uint32)(dev)
    except Exception:
        pass

def run_camera(s, argv, dokick, watch, autokick, variant):
    """One camera: snapshot / kick / watch. 'skip' = not usable, 'gone' = it stopped answering (auto-kick looks again)."""
    speed = prop(s, 'Device Speed')
    print('=== %s  %04x:%04x  speed %s  location 0x%08x  controller %s' % (
        prop(s, 'USB Product Name'), prop(s, 'idVendor') or 0, prop(s, 'idProduct') or 0,
        {0: 'low (1.5 Mb/s)', 1: 'FULL (12 Mb/s) - too slow for 640x480 YUY2', 2: 'high (480 Mb/s)'}.get(speed, speed),
        (prop(s, 'locationID') or 0) & 0xffffffff, host_controller(s)))
    try:
        dev = open_device_interface(s)
    except Exception:
        e = sys.exc_info()[1]
        print('  cannot open IOUSBDeviceInterface: %s' % (e,))
        return 'skip'
    try:
        return camera_session(dev, argv, dokick, watch, autokick, variant)
    finally:
        release_device(dev)

def cam_apps(limit=5):
    """(an app has the camera open, it opened it less than limit s ago): VDCAssistant / AppleCameraAssistant in ps.
    3 Dec 1529w (patterns 4) / 1529x (A-UVC-1): no USB request is needed to know this."""
    present = young = False
    try:
        for line in os.popen('/bin/ps -axo etime=,comm= 2>/dev/null').read().splitlines():
            if 'VDCAssistant' not in line and 'AppleCameraAssistant' not in line:
                continue
            present = True
            secs = 0
            for part in line.split()[0].replace('-', ':').split(':'):
                secs = secs * 60 + int(part)      # a day field only ever makes it larger than limit
            if secs < limit:
                young = True
    except Exception:
        pass
    return present, young

def camera_session(dev, argv, dokick, watch, autokick, variant):
    if autokick:
        trim_log()
    cd = config_descriptor(dev)
    if not cd:
        print('  no configuration descriptor')
        return 'skip'
    vs_if, alts, formats = parse_config(cd)
    print('  VS interface %s; alt settings (bytes per microframe): %s' % (vs_if, ', '.join(
        '%d=%d' % (a, alts[a]) for a in sorted(alts))))
    for fi in sorted(formats):
        kind, frames = formats[fi]
        print('  format %d %s: %s' % (fi, kind, ', '.join('%d:%dx%d(%d)' % (k, frames[k][0], frames[k][1], frames[k][2])
                                                          for k in sorted(frames))))
    if vs_if is None:
        return 'skip'
    if dokick:
        for line in kick(dev, vs_if, alts, formats, variant):
            print('  ' + line)
        a = current_alt(dev, vs_if)
        print('  streaming alt setting now: %s' % (a if a in alts or a is None else '%s (idle: the camera answers 232 / 233 when not streaming)' % a))
        return 'done'
    if not watch:
        for name, sel in (('PROBE', VS_PROBE), ('COMMIT', VS_COMMIT)):
            for qn, q in (('CUR', GET_CUR), ('MIN', GET_MIN), ('MAX', GET_MAX), ('DEF', GET_DEF)):
                if sel == VS_COMMIT and q != GET_CUR:
                    continue
                kr, data = control_in(dev, 0xA1, q, sel << 8, vs_if, 26)
                if kr:
                    print('  %-6s GET_%s  error 0x%08x' % (name, qn, kr))
                    continue
                c = decode_ctrl(data)
                print('  %-6s GET_%s  %s' % (name, qn, fmt_ctrl(c)))
                print('                 -> %s   raw %s' % ('; '.join(check(c, alts, formats)),
                                                          ''.join('%02x' % ord(data[k:k+1]) for k in range(len(data)))))
        a = current_alt(dev, vs_if)
        print('  streaming alt setting now: %s' % (a if a in alts or a is None else '%s (idle: the camera answers 232 / 233 when not streaming)' % a))
        if '--survey' in argv:
            survey(dev, vs_if, alts, formats)
        return 'done'
    print('  watching (Ctrl-C to stop). %s' % ('auto-kick variant %s on every stream start' % variant if autokick
          else 'Open Photo Booth now; then do the CamTwist trick.'))
    sys.stdout.flush()
    last = None
    last_alt = 0
    kicked = None
    primes = 0
    fails = 0
    ticks = 0
    # 1529x (A-UVC-1): after the first 15 s (the attach prime) no USB request at all while no app has the camera:
    # ps every 2 s; a jump in the clock (sleep / wake) re-finds the camera, which primes it again. While an app has
    # it, GET_CUR every 0.25 s as before, and one more prime is allowed in the 15 s after the app opened it.
    attach_t = time.time()
    app_t = None
    stream_primed = False
    while True:
        ticks += 1
        if autokick and ticks % 4800 == 0:          # 20 minutes streaming, longer idle
            trim_log()
        if autokick and time.time() - attach_t > 15:
            t0 = time.time()
            present, young = cam_apps()
            if not present:
                app_t = None
                last = None
                last_alt = 0
                time.sleep(2.0)
                if time.time() - t0 > 10:
                    print('%s clock jumped %d s (sleep / wake): looking for the camera again' % (now(), time.time() - t0))
                    sys.stdout.flush()
                    return 'gone'
                continue
            if app_t is None:
                app_t = time.time()
        alt = current_alt(dev, vs_if)
        if alt is not None and alt not in alts:
            alt = 0          # idle: this camera answers GET_INTERFACE with 232 / 233
        kr, data = control_in(dev, 0xA1, GET_CUR, VS_COMMIT << 8, vs_if, 26)
        c = decode_ctrl(data) if not kr else None
        # 21 Nov (logs 03:19:25, 03:37:58, 04:21:48, 16:44:33): at every wake the camera is attached anew and this
        # handle answers 0xe00002ed for ever, so the kick was gone until the next login. 2 s without any answer:
        # let go of it and look for the camera again.
        if alt is None and kr:
            fails += 1
            if autokick and fails >= 8:
                print('%s camera stopped answering (0x%08x, the wake attaches it anew): looking for it again' % (
                    now(), kr))
                sys.stdout.flush()
                return 'gone'
        else:
            fails = 0
        key = (alt, data)
        changed = key != last
        if key != last:
            last = key
            bw = alts.get(alt, 0) if alt is not None else 0
            print('%s alt %s (%d B/uframe)  COMMIT %s  -> %s' % (
                now(), alt, bw, fmt_ctrl(c) if c else 'error 0x%08x' % kr,
                '; '.join(check(c, alts, formats)) if c else ''))
            sys.stdout.flush()
        # 19 Nov 17:15: after power-on the camera answers every PROBE / COMMIT GET with frameSize 0 payload 0
        # (owner's log 17:01: Photo Booth opened, VDCAssistant started, no commit and no alt change followed).
        # One PROBE + COMMIT while idle makes its answers valid, as the old login-time kick did by accident.
        # 21 Nov 06:07 (owner's photo, 10.9.5 with UVC5920G): Photo Booth quit at open - AVFoundation "The activeFormat
        # passed is not supported by the device" in -[AVCaptureDALDevice activeVideoMinFrameDuration]. VDC takes the
        # camera's current setting as the active format; the camera powers up on (and the old prime left it on) frame 1,
        # 640x480, which UVC5920G no longer lists. So while idle the camera is also primed whenever its committed
        # format / frame is not one the descriptors list.
        unlisted = bool(c) and (c['bFormatIndex'] not in formats or
                                c['bFrameIndex'] not in formats.get(c['bFormatIndex'], ('', {}))[1])
        # 3 Dec 1529w (patterns 4: Photo Booth 10.9.5 "activeFormat ... not supported" on 1.1.0, 1.2.0 and 1.3.1 alike,
        # with "prime ... committing clamped" at every attach): the prime COMMITted while VDC was still reading the
        # formats. It now runs only in the first 15 s after the camera attached, and never within 5 s of an app
        # opening the camera (a young VDCAssistant).
        if autokick and not alt and c and (c['dwMaxPayloadTransferSize'] == 0 or unlisted) and primes < 3 \
                and not cam_apps()[1] and (time.time() - attach_t <= 15 or
                                           (app_t and time.time() - app_t <= 15 and not stream_primed)):
            primes += 1
            if app_t:
                stream_primed = True
            fmt1 = c['bFormatIndex'] if c['bFormatIndex'] in formats else sorted(formats)[0]
            print('%s   prime (%s) %s' % (now(),
                                         'frame %d is not listed' % c['bFrameIndex'] if unlisted else 'no valid answer yet',
                                         negotiate(dev, vs_if, fmt1, big_frame(formats[fmt1][1]), 666666,
                                                   max(alts.values()), formats[fmt1][1], True)))
            kr, data = control_in(dev, 0xA1, GET_CUR, VS_COMMIT << 8, vs_if, 26)
            last = (alt, data)
            sys.stdout.flush()
        # kick on stream start and when the app commits something new while streaming (quality switch).
        # 2 Dec (Photo Booth "activeFormat ... not supported", 21 and 27 Nov): an app that has the camera open keeps its
        # own negotiation; the kick only steps in when what it committed is unusable (no payload, or a frame the
        # descriptors do not list), so it never renegotiates under a working Photo Booth / FaceTime stream.
        bad = not c or c['dwMaxPayloadTransferSize'] == 0 or unlisted
        if autokick and alt and bad and (not last_alt or changed) and data != kicked:
            time.sleep(0.4)          # after the app's own negotiation (14:11 log: it gives up 3 s after the start)
            for line in kick(dev, vs_if, alts, formats, variant):
                print('%s   kick %s' % (now(), line))
            kr, kicked = control_in(dev, 0xA1, GET_CUR, VS_COMMIT << 8, vs_if, 26)
            last = (alt, kicked)
            sys.stdout.flush()
        last_alt = alt or 0
        # 3 Dec 1529u (sleep-1529u.md): 4 Hz polling kept the USB controller and CPU out of deep idle all day. 1 Hz while
        # no app streams (a stream start is still caught within a second; the kick waits 0.4 s anyway), 4 Hz while streaming.
        time.sleep(0.25 if (alt or app_t) else 1.0)

def main(argv):
    vid = pid = None
    watch = '--watch' in argv or '--autokick' in argv
    autokick = '--autokick' in argv
    variant = 'A'
    for a in argv:
        if a.startswith('--variant='):
            variant = a.split('=', 1)[1].upper()
    dokick = '--kick' in argv
    if '--vid' in argv:
        vid = int(argv[argv.index('--vid') + 1], 0)
    if '--pid' in argv:
        pid = int(argv[argv.index('--pid') + 1], 0)
    # 1529v (iMac 10.9.5 log: an old agent kicked Apple's FaceTime HD 05ac:850b, 21 errors): the modes that WRITE to a
    # camera only ever pick the Acer Crystal Eye (Suyin 064e) unless --vid or --any says otherwise; snapshots list all
    if (dokick or autokick) and vid is None and '--any' not in argv:
        vid = 0x064e
    waiting = False
    try:
        while True:
            cams = find_cameras(vid, pid)
            if not cams:
                if not autokick:
                    print('No UVC camera found in the IORegistry (is it powered/enumerated? check System Profiler > USB).')
                    return 1
                # 21 Nov: the auto-kick waits for the camera (at login before it is attached, after a wake)
                if not waiting:
                    print('%s no UVC camera in the IORegistry: waiting for it' % now())
                    sys.stdout.flush()
                    waiting = True
                time.sleep(2)
                continue
            waiting = False
            result = 'skip'
            for s in cams:
                if result == 'skip' or not watch:          # a snapshot / kick: every camera; watching: the first usable one
                    result = run_camera(s, argv, dokick, watch, autokick, variant)
            for s in cams:
                IOK.IOObjectRelease(s)
            if not (autokick and result == 'gone'):
                return 0
            # 1529v (10.11.6 logs: all 6 "VDCAssistant ... not able to start it up" fell in the second the agent saw the
            # camera stop answering after a wake): leave the newly attached camera to VDCAssistant for 5 s before priming
            time.sleep(5)
    except KeyboardInterrupt:
        pass
    return 0

if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
