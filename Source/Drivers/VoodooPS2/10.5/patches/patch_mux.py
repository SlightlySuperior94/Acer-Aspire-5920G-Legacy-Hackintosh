#!/usr/bin/env python3
"""patch_mux.py <RehabMan OS-X-Voodoo-PS2-Controller tree>: Acer Aspire 5920G edits for VoodooPS2Controller 1.9.2.

Active PS/2 multiplexing (the WPC8769L keyboard controller has four AUX ports, like Linux's i8042 "MUX") and a driver
for the Acer touch media pad on the right of the keyboard. On the 5920G the touchpad and the media pad are two Synaptics
devices on two multiplexed AUX ports (Linux: two "SynPS/2 Synaptics TouchPad", serio3 / serio4; the media pad's four
touch keys come out as mouse buttons 4-7 = play, stop, previous, next). In legacy mode (what 1.9.2 uses) the media pad
is unreachable. With MUX on:
  - every byte to the pointing device the mouse / trackpad driver talks to goes through 0x90 + its port instead of 0xD4
    (kPS2C_WriteCommandPort(kCP_TransmitToMouse) and kPS2C_SendMouseCommandAndCompareAck), so the drivers are unchanged;
  - AUX bytes are routed by the source port in status bits 7:6: the driver's port as before, the media pad's to the
    media pad parser, any other port dropped;
  - the media pad runs in Synaptics absolute mode; each change of its buttons (left / right / middle, up / down of the
    four-button capability, extended buttons) is typed as a PS/2 media key into the keyboard driver (E0 22 play/pause,
    E0 24 stop, E0 10 previous, E0 19 next by default; "MediaKeyMap" changes it). The first 64 changes and touches
    are logged with the raw packet, so the mapping can be checked in kernel.log.
The driver's port is the one whose Synaptics identity matches what the legacy (0xD4) path answered before MUX was
turned on; MUX is turned off again (legacy, exactly as before) when no such port is found.
Off: boot argument -ps2nomux, or "MuxMode" = false in the controller's configuration ("Controller" section).
Overrides: "MuxMainPort" / "MuxMediaPort" (0-3, -1 = automatic). ioreg: "PS2 MUX" on ApplePS2Controller.
MUX is set up again after every controller reset (boot and wake: FULL_INIT_AFTER_WAKE).
"""
import sys, os
root = sys.argv[1]


def edit(rel, old, new, count=1):
    p = os.path.join(root, rel)
    # trailing blanks are dropped on both sides first (the tree has "    " lines; harmless for C++)
    s = '\n'.join(l.rstrip() for l in open(p, encoding='latin-1').read().split('\n'))
    old = '\n'.join(l.rstrip() for l in old.split('\n'))
    n = s.count(old)
    if n != count:
        sys.exit('%s: expected %d match(es), found %d for: %r' % (rel, count, n, old[:80]))
    open(p, 'w', encoding='latin-1').write(s.replace(old, new))


H = 'VoodooPS2Controller/VoodooPS2Controller.h'
C = 'VoodooPS2Controller/VoodooPS2Controller.cpp'

# ---- header: data and helpers at the end of the private part (no new virtual function: vtable unchanged)
edit(H, '''  IOReturn setPropertiesGated(OSObject* props);
  void submitRequestAndBlockGated(PS2Request* request);
''', '''  IOReturn setPropertiesGated(OSObject* props);
  void submitRequestAndBlockGated(PS2Request* request);

  // 5920G (patch_mux.py): active PS/2 multiplexing + Acer touch media pad
  bool     _muxOff;               // -ps2nomux / MuxMode false
  bool     _muxPresent;           // MUX on and the pointing device found on _muxMain
  UInt8    _muxMain;              // AUX port the mouse / trackpad driver talks to
  SInt8    _muxMedia;             // AUX port of the media pad, -1 none
  SInt8    _muxMainCfg, _muxMediaCfg;   // overrides, -1 automatic
  UInt8    _muxVersion;
  UInt8    _mediaPkt[6];
  UInt8    _mediaLen;
  UInt32   _mediaBtn;             // last button state
  UInt32   _mediaCaps, _mediaExtCaps;
  UInt8    _mediaMap[16];         // button bit -> E0 scancode (0 = none)
  UInt32   _mediaLogged;
  UInt32   _mediaPackets, _mediaBad;
  bool     _mediaTouch;

  bool  muxSetMode(bool on);
  bool  kbdEcho();
  bool  muxRead(UInt8 &b, int port, unsigned ms);
  bool  muxSend(int port, UInt8 cmd);
  bool  synSliced(int port, UInt8 arg);
  bool  synQuery(int port, UInt8 q, UInt8 r[3]);
  void  muxSetup();
  bool  mediaInit();
  void  mediaByte(UInt8 b);
  void  mediaKey(UInt8 code, bool down);
  bool  muxRoute(UInt8 status, UInt8 data)
  {
      if (!_muxPresent || !(status & kMouseData))
          return false;
      UInt8 port = (status >> 6) & 3;
      if (port == _muxMain)
          return false;
      if ((SInt8)port == _muxMedia)
          mediaByte(data);
      return true;                // the media pad's byte, or a port nobody drives: not for the mouse driver
  }
  UInt8 muxTransmit() { return _muxPresent ? (UInt8)(0x90 + _muxMain) : (UInt8)kCP_TransmitToMouse; }
''')

# ---- defaults in init()
edit(C, '''  _wakedelay = 10;
  _mouseWakeFirst = false;
''', '''  _wakedelay = 10;
  _mouseWakeFirst = false;
  _muxOff = true;                 // 14 Nov 23:35: opt-in (MUX lost keyboard + touchpad on the 5920G at the first test)
  _muxPresent = false;
  _muxMain = 0;
  _muxMedia = -1;
  _muxMainCfg = -1;
  _muxMediaCfg = -1;
  {
      // media pad button bit -> PS/2 E0 scancode: bit 3 up -> E0 22 play/pause, bit 4 down -> E0 24 stop,
      // bits 8 / 9 (extended buttons 0 / 1) -> E0 10 previous / E0 19 next; 10 / 11 the same again
      static const UInt8 dmap[16] = {0, 0, 0, 0x22, 0x24, 0, 0, 0, 0x10, 0x19, 0x10, 0x19, 0, 0, 0, 0};
      for (int i = 0; i < 16; i++) _mediaMap[i] = dmap[i];
  }
''')

# ---- configuration
edit(C, '''    // get mouseWakeFirst
    if (OSBoolean* flag = OSDynamicCast(OSBoolean, dict->getObject("MouseWakeFirst")))
    {
        _mouseWakeFirst = flag->isTrue();
        setProperty("MouseWakeFirst", _mouseWakeFirst);
    }
''', '''    // get mouseWakeFirst
    if (OSBoolean* flag = OSDynamicCast(OSBoolean, dict->getObject("MouseWakeFirst")))
    {
        _mouseWakeFirst = flag->isTrue();
        setProperty("MouseWakeFirst", _mouseWakeFirst);
    }
    // 5920G: MUX / media pad configuration
    if (OSBoolean* flag = OSDynamicCast(OSBoolean, dict->getObject("MuxMode")))
        _muxOff = !flag->isTrue();      // MuxMode true = on (default off)
    if (OSNumber* num = OSDynamicCast(OSNumber, dict->getObject("MuxMainPort")))
        _muxMainCfg = (SInt8)num->unsigned32BitValue();
    if (OSNumber* num = OSDynamicCast(OSNumber, dict->getObject("MuxMediaPort")))
        _muxMediaCfg = (SInt8)num->unsigned32BitValue();
    if (OSArray* arr = OSDynamicCast(OSArray, dict->getObject("MediaKeyMap")))
    {
        for (unsigned i = 0; i < 16 && i < arr->getCount(); i++)
            if (OSNumber* n = OSDynamicCast(OSNumber, arr->getObject(i)))
                _mediaMap[i] = (UInt8)n->unsigned32BitValue();
    }
''')

# ---- MUX set up at the end of every controller reset (boot and wake)
edit(C, '''    writeCommandPort(kCP_TransmitToMouse);
    writeDataPort(kDP_SetDefaultsAndDisable);
    readDataPort(kDT_Mouse);          // (discard acknowledge; success irrelevant)

    //
    // Clear out garbage in the controller's input streams, before starting up
    // the work loop.
    //

    while ( inb(kCommandPort) & kOutputReady )
    {
        IODelay(kDataDelay);
        inb(kDataPort);
        IODelay(kDataDelay);
    }
}
''', '''    writeCommandPort(kCP_TransmitToMouse);
    writeDataPort(kDP_SetDefaultsAndDisable);
    readDataPort(kDT_Mouse);          // (discard acknowledge; success irrelevant)

    //
    // Clear out garbage in the controller's input streams, before starting up
    // the work loop.
    //

    while ( inb(kCommandPort) & kOutputReady )
    {
        IODelay(kDataDelay);
        inb(kDataPort);
        IODelay(kDataDelay);
    }

    muxSetup();         // 5920G: active multiplexing + media pad (legacy mode as before when there is none)
}
''')

# ---- writes to the pointing device
edit(C, '''      case kPS2C_WriteCommandPort:
        writeCommandPort(request->commands[index].inOrOut);
        if (request->commands[index].inOrOut == kCP_TransmitToMouse)
          transmitToMouse = true; // preparing to transmit data to mouse
        break;''', '''      case kPS2C_WriteCommandPort:
        if (request->commands[index].inOrOut == kCP_TransmitToMouse)
        {
          writeCommandPort(muxTransmit());    // 5920G: 0x90 + port in MUX mode
          transmitToMouse = true; // preparing to transmit data to mouse
        }
        else
          writeCommandPort(request->commands[index].inOrOut);
        break;''')
edit(C, '''      case kPS2C_SendMouseCommandAndCompareAck:
        writeCommandPort(kCP_TransmitToMouse);''', '''      case kPS2C_SendMouseCommandAndCompareAck:
        writeCommandPort(muxTransmit());      // 5920G: 0x90 + port in MUX mode''')

# ---- reads: route AUX bytes by port
edit(C, '''        if (status & kMouseData)
        {
            // Dispatch the data to the mouse driver.
            if (kPS2IR_packetReady == _dispatchDriverInterrupt(kDT_Mouse, data))
                wakeMouse = true;
        }''', '''        if (status & kMouseData)
        {
            if (muxRoute(status, data))     // 5920G: media pad / unused MUX port
                continue;
            // Dispatch the data to the mouse driver.
            if (kPS2IR_packetReady == _dispatchDriverInterrupt(kDT_Mouse, data))
                wakeMouse = true;
        }''')
edit(C, '''	if (_suppressTimeout)		// startup mode w/o interrupts
		return readByte;

    if ( (status & kMouseData) )
    {
      if (deviceType == kDT_Mouse)  return readByte;
    }''', '''	if (_suppressTimeout)		// startup mode w/o interrupts
		return readByte;

    if (muxRoute(status, readByte))     // 5920G: media pad / unused MUX port
      continue;

    if ( (status & kMouseData) )
    {
      if (deviceType == kDT_Mouse)  return readByte;
    }''')
edit(C, '''    readByte        = inb(kDataPort);
    requestedStream = false;
''', '''    readByte        = inb(kDataPort);
    requestedStream = false;

    if (muxRoute(status, readByte))     // 5920G: media pad / unused MUX port
      continue;
''')

# ---- the MUX / media pad code
MUXCODE = r'''
// =============================================================================
// 5920G (patch_mux.py): active PS/2 multiplexing and the Acer touch media pad
//

#define kMuxPfx 0x90

// one byte from the controller; port: -2 any AUX byte (the D3 loopback), -1 legacy AUX, 0-3 that MUX port.
// Keyboard bytes go to the keyboard driver, AUX bytes of other ports are dropped (they are disabled during the probe).
bool ApplePS2Controller::muxRead(UInt8 &b, int port, unsigned ms)
{
    for (unsigned t = ms * 100; t; t--)
    {
        UInt8 status = inb(kCommandPort);
        if (!(status & kOutputReady))
        {
            IODelay(10);
            continue;
        }
        IODelay(kDataDelay);
        UInt8 d = inb(kDataPort);
        if (!(status & kMouseData))
        {
            dispatchDriverInterrupt(kDT_Keyboard, d);
            continue;
        }
        if (port >= 0 && (int)((status >> 6) & 3) != port)
            continue;
        b = d;
        return true;
    }
    return false;
}

// a command byte (or a command's parameter) to an AUX device; true when it answered ACK
bool ApplePS2Controller::muxSend(int port, UInt8 cmd)
{
    UInt8 b = 0;
    for (int tries = 0; tries < 2; tries++)
    {
        writeCommandPort(port < 0 ? (UInt8)kCP_TransmitToMouse : (UInt8)(kMuxPfx + port));
        writeDataPort(cmd);
        if (!muxRead(b, port, 30))
            return false;
        if (b == kSC_Acknowledge)
            return true;
        if (b != 0xFE)              // 0xFE = resend
            return false;
    }
    return false;
}

// Synaptics "special command": E6, then the argument as four 2-bit E8 parameters (Linux ps2_sliced_command)
bool ApplePS2Controller::synSliced(int port, UInt8 arg)
{
    if (!muxSend(port, kDP_SetMouseScaling1To1))
        return false;
    for (int i = 6; i >= 0; i -= 2)
        if (!muxSend(port, kDP_SetMouseResolution) || !muxSend(port, (arg >> i) & 3))
            return false;
    return true;
}

bool ApplePS2Controller::synQuery(int port, UInt8 q, UInt8 r[3])
{
    if (!synSliced(port, q) || !muxSend(port, kDP_GetMouseInformation))
        return false;
    for (int i = 0; i < 3; i++)
        if (!muxRead(r[i], port, 30))
            return false;
    return true;
}

// Linux i8042_set_mux_mode: F0, 56 (or F6), A4 (or A5) through the D3 loopback; MUX on answers its version
bool ApplePS2Controller::muxSetMode(bool on)
{
    static const UInt8 seqOn[3] = {0xF0, 0x56, 0xA4}, seqOff[3] = {0xF0, 0xF6, 0xA5};
    const UInt8 *seq = on ? seqOn : seqOff;
    UInt8 b = 0;
    for (int i = 0; i < 3; i++)
    {
        writeCommandPort(kCP_WriteMouseOutputBuffer);
        writeDataPort(seq[i]);
        if (!muxRead(b, -2, 30))
            return false;
        if (i < 2 && b != seq[i])
            return false;
    }
    if (on)
    {
        _muxVersion = b;
        return b != seq[2];         // a controller without MUX echoes A4
    }
    return true;
}

// 26 Nov: keyboard ECHO (EE -> EE), polled; AUX bytes are dropped (the ports are disabled during the probe)
bool ApplePS2Controller::kbdEcho()
{
    for (int tries = 0; tries < 3; tries++)
    {
        writeDataPort(0xEE);
        for (unsigned t = 3000; t; t--)          // 30 ms
        {
            UInt8 status = inb(kCommandPort);
            if (!(status & kOutputReady))
            {
                IODelay(10);
                continue;
            }
            IODelay(kDataDelay);
            UInt8 d = inb(kDataPort);
            if (status & kMouseData)
                continue;
            if (d == 0xEE)
                return true;
            if (d == 0xFE)                       // resend
                break;
        }
    }
    return false;
}

void ApplePS2Controller::muxSetup()
{
    bool was = _muxPresent;
    _muxPresent = false;
    _muxMedia = -1;
    _mediaLen = 0;
    _mediaBtn = 0;
    char arg[8];
    bool want = !_muxOff || PE_parse_boot_argn("-ps2mux", arg, sizeof(arg));
    // 26 Nov: a safe boot (Shift + Enter in the OpenCore picker adds -x) always runs legacy mode - the way back in when
    // a MUX test leaves the keyboard or the touchpad dead
    if (!want || PE_parse_boot_argn("-ps2nomux", arg, sizeof(arg)) || PE_parse_boot_argn("-x", arg, sizeof(arg)))
    {
        setProperty("PS2 MUX", "off (default; boot argument -ps2mux or MuxMode true turns it on)");
        return;
    }
    ++_ignoreInterrupts;
    // what the legacy path talks to today (the touchpad the trackpad driver has always driven)
    UInt8 legacy[3] = {0, 0, 0}, lcap[3] = {0, 0, 0};
    bool haveLegacy = muxSend(-1, kDP_SetDefaultsAndDisable) && synQuery(-1, 0x00, legacy);
    if (haveLegacy)
        synQuery(-1, 0x02, lcap);
    if (!muxSetMode(true))
    {
        --_ignoreInterrupts;
        setProperty("PS2 MUX", "not supported by the keyboard controller: legacy mode");
        if (!was) IOLog("%s: no active PS/2 multiplexing on this keyboard controller\n", getName());
        return;
    }
    for (int i = 0; i < 4; i++)                 // Linux i8042_enable_mux_ports
    {
        writeCommandPort(kMuxPfx + i);
        writeCommandPort(kCP_EnableMouseClock);
    }
    bool dev[4] = {}, syn[4] = {};
    UInt8 id[4][3] = {}, cap[4][3] = {}, ext[4][3] = {}, model[4][3] = {};
    for (int i = 0; i < 4; i++)
    {
        if (!muxSend(i, kDP_SetDefaultsAndDisable))
            continue;
        dev[i] = true;
        if (synQuery(i, 0x00, id[i]) && id[i][1] == 0x47)
        {
            syn[i] = true;
            synQuery(i, 0x02, cap[i]);
            synQuery(i, 0x03, model[i]);
            if (((cap[i][0] & 0x70) >> 4) >= 1)     // SYN_EXT_CAP_REQUESTS
                synQuery(i, 0x09, ext[i]);
        }
    }
    IOLog("%s: MUX %x.%x probe, legacy AUX %s id %02x %02x %02x caps %02x %02x %02x\n", getName(), _muxVersion >> 4,
          _muxVersion & 15, haveLegacy ? "Synaptics" : "no answer", legacy[0], legacy[1], legacy[2], lcap[0], lcap[1], lcap[2]);
    for (int i = 0; i < 4; i++)
        IOLog("%s: MUX AUX %d: %s id %02x %02x %02x caps %02x %02x %02x model %02x %02x %02x ext %02x %02x %02x\n", getName(), i,
              !dev[i] ? "no device" : syn[i] ? "Synaptics" : "PS/2", id[i][0], id[i][1], id[i][2], cap[i][0], cap[i][1], cap[i][2],
              model[i][0], model[i][1], model[i][2], ext[i][0], ext[i][1], ext[i][2]);
    // the driver's port: the one that answers like the legacy path did (identity and capabilities)
    auto same3 = [](const UInt8* x, const UInt8* y) { return x[0] == y[0] && x[1] == y[1] && x[2] == y[2]; };   // no memcmp (10.4 / 10.5 kernels)
    int main = -1, media = -1, matches = 0;
    if (_muxMainCfg >= 0 && _muxMainCfg < 4 && dev[(int)_muxMainCfg])
        main = _muxMainCfg;
    else
    {
        // exactly one port may answer like the legacy touchpad; two look-alikes (touchpad and media pad with the same
        // firmware) = no guess: legacy mode, the log shows both (then MuxMainPort picks one)
        for (int i = 0; i < 4; i++)
            if (dev[i] && haveLegacy && syn[i] && same3(id[i], legacy) && same3(cap[i], lcap))
                { matches++; if (main < 0) main = i; }
        if (matches == 0)
            for (int i = 0; i < 4; i++)
                if (dev[i] && haveLegacy && syn[i] && same3(id[i], legacy))
                    { matches++; if (main < 0) main = i; }
        if (matches > 1)
            main = -1;
    }
    if (main >= 0)
    {
        if (_muxMediaCfg >= 0 && _muxMediaCfg < 4 && _muxMediaCfg != main && dev[(int)_muxMediaCfg])
            media = _muxMediaCfg;
        for (int i = 0; i < 4 && media < 0; i++)
            if (i != main && syn[i])
                media = i;
    }
    char buf[200];
    if (main < 0)
    {
        muxSetMode(false);
        snprintf(buf, sizeof(buf), "MUX %x.%x present, %s the legacy AUX device (%02x %02x %02x): legacy mode",
                 _muxVersion >> 4, _muxVersion & 15, matches > 1 ? "two or more ports answer like" : "no port answers like",
                 legacy[0], legacy[1], legacy[2]);
        setProperty("PS2 MUX", buf);
        IOLog("%s: %s\n", getName(), buf);
        --_ignoreInterrupts;
        return;
    }
    // 26 Nov: the keyboard must still answer an ECHO with MUX on (the 14 Nov build lost it); if not, legacy mode
    if (!kbdEcho())
    {
        muxSetMode(false);
        setProperty("PS2 MUX", "MUX on, but the keyboard stopped answering: legacy mode");
        IOLog("%s: MUX: keyboard did not answer ECHO, back to legacy mode\n", getName());
        --_ignoreInterrupts;
        return;
    }
    _muxMain = (UInt8)main;
    _muxMedia = (SInt8)media;
    _muxPresent = true;
    if (media >= 0)
    {
        _mediaCaps = ((UInt32)cap[media][0] << 16) | ((UInt32)cap[media][1] << 8) | cap[media][2];
        _mediaExtCaps = ((UInt32)ext[media][0] << 16) | ((UInt32)ext[media][1] << 8) | ext[media][2];
        if (!mediaInit())
            _muxMedia = -1;
    }
    snprintf(buf, sizeof(buf), "MUX %x.%x: touchpad on AUX %d (%02x %02x %02x), media pad %s%d (%02x %02x %02x, caps %06x ext %06x)%s",
             _muxVersion >> 4, _muxVersion & 15, main, id[main][0], id[main][1], id[main][2],
             _muxMedia >= 0 ? "on AUX " : "none ", (int)_muxMedia, media >= 0 ? id[media][0] : 0, media >= 0 ? id[media][1] : 0,
             media >= 0 ? id[media][2] : 0, (unsigned)_mediaCaps, (unsigned)_mediaExtCaps,
             (media >= 0 && _muxMedia < 0) ? " - media pad did not take absolute mode" : "");
    setProperty("PS2 MUX", buf);
    if (!was) IOLog("%s: %s\n", getName(), buf);
    for (int i = 0; i < 4; i++)
        if (dev[i] && i != main && i != _muxMedia)
            IOLog("%s: AUX %d: %s device %02x %02x %02x, left disabled\n", getName(), i, syn[i] ? "Synaptics" : "PS/2",
                  id[i][0], id[i][1], id[i][2]);
    // drain anything left before the drivers take over
    while (inb(kCommandPort) & kOutputReady)
    {
        IODelay(kDataDelay);
        inb(kDataPort);
        IODelay(kDataDelay);
    }
    --_ignoreInterrupts;
}

// media pad: Synaptics absolute + W mode (Linux synaptics_set_mode: 0x80 absolute, 0x40 80 packets/s, 0x04 no gestures,
// 0x01 W mode when the capabilities are extended), then stream mode on
bool ApplePS2Controller::mediaInit()
{
    int p = _muxMedia;
    UInt8 mode = 0xC4 | ((_mediaCaps & 0x800000) ? 0x01 : 0x00);
    if (!synSliced(p, mode) || !muxSend(p, kDP_SetMouseSampleRate) || !muxSend(p, 0x14))
        return false;
    _mediaLen = 0;
    _mediaBtn = 0;
    return muxSend(p, kDP_Enable);
}

void ApplePS2Controller::mediaKey(UInt8 code, bool down)
{
    dispatchDriverInterrupt(kDT_Keyboard, 0xE0);
    dispatchDriverInterrupt(kDT_Keyboard, down ? code : (UInt8)(code | 0x80));
}

// 6-byte absolute packets: byte 0 = 10xx 0xxx, byte 3 = 11xx 0xxx (Linux synaptics_validate_byte, new absolute)
void ApplePS2Controller::mediaByte(UInt8 b)
{
    if (_mediaLen == 0 && (b & 0xC8) != 0x80) { _mediaBad++; return; }
    if (_mediaLen == 3 && (b & 0xC8) != 0xC0) { _mediaBad++; _mediaLen = 0; return; }
    _mediaPkt[_mediaLen++] = b;
    if (_mediaLen < 6)
        return;
    _mediaLen = 0;
    _mediaPackets++;
    const UInt8 *k = _mediaPkt;
    if ((k[0] & 0xFC) == 0x84 && (k[3] & 0xCC) == 0xC4)
        return;                                  // pass-through packet (W = 3): none on this pad
    UInt32 btn = (k[0] & 0x03);                  // left, right
    UInt8 x3 = k[0] ^ k[3];
    if (_mediaCaps & (1 << 18))                  // SYN_CAP_MIDDLE_BUTTON
        btn |= (x3 & 0x01) ? 0x04 : 0;
    if (_mediaCaps & (1 << 3))                   // SYN_CAP_FOUR_BUTTON: up / down
        btn |= ((x3 & 0x01) ? 0x08 : 0) | ((x3 & 0x02) ? 0x10 : 0);
    UInt32 nb = (_mediaExtCaps & 0x00F000) >> 12;   // SYN_CAP_MULTI_BUTTON_NO
    if (nb && (x3 & 0x02))
    {
        UInt32 bits = (nb + 1) >> 1, mask = (1U << bits) - 1;
        UInt32 e = (k[4] & mask) | ((k[5] & mask) << bits);
        btn = (btn & ~0x10U) | (e << 8);         // with extended buttons, x3 bit 1 announces them (not "down")
    }
    UInt32 z = k[2];
    UInt32 x = ((k[3] & 0x10) << 8) | ((k[1] & 0x0F) << 8) | k[4];
    UInt32 y = ((k[3] & 0x20) << 7) | ((k[1] & 0xF0) << 4) | k[5];
    bool touch = z > 0;
    if ((btn != _mediaBtn || touch != _mediaTouch) && _mediaLogged < 64)
    {
        _mediaLogged++;
        IOLog("%s: media pad %02x %02x %02x %02x %02x %02x: buttons %04x z %u x %u y %u\n", getName(),
              k[0], k[1], k[2], k[3], k[4], k[5], (unsigned)btn, (unsigned)z, (unsigned)x, (unsigned)y);
    }
    _mediaTouch = touch;
    UInt32 diff = btn ^ _mediaBtn;
    _mediaBtn = btn;
    for (int i = 0; i < 16; i++)
        if ((diff & (1U << i)) && _mediaMap[i])
            mediaKey(_mediaMap[i], (btn & (1U << i)) != 0);
}
'''
s = open(os.path.join(root, C), encoding='latin-1').read()
open(os.path.join(root, C), 'w', encoding='latin-1').write(s + MUXCODE)
print('patch_mux: ok')
