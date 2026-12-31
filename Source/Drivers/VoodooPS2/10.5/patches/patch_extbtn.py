#!/usr/bin/env python3
# patch_extbtn.py <RehabMan VoodooPS2 tree>: Synaptics "extended buttons" (query 0x09, bits 12-15) -> the 5920G's 4-way
# scroll button between the trackpad buttons. Decoding as Linux synaptics_parse_ext_buttons: when (byte0 ^ byte3) & 2,
# the low (n+1)/2 bits of byte 4 are buttons 0,2,4.. and of byte 5 buttons 1,3,5.. Held direction = wheel steps with repeat.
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
    // 5920G: Synaptics extended buttons (4-way scroll button)
    int _extbtncount, _extbtnenable, _extbtnlog;
    int _extbtnup, _extbtndown, _extbtnleft, _extbtnright, _extbtnmiddle;
    int _extbtnstep, _extbtndelay, _extbtnrepeat;
    UInt32 _extbtns;
    int _extbtnstuck;                   // 26 Nov: seconds of repeat with no packet from the pad before it stops (0 = never)
    uint64_t _extLastPkt;               // uptime of the last packet that reached the extended-button decoder
    IOTimerEventSource* _extTimer;
    void onExtTimer(void);
    void extButtonScroll(bool first);
""", 1)])

patch('VoodooPS2Trackpad/VoodooPS2SynapticsTouchPad.cpp', [
("    momentumscrolltimer = 10000000;\n", """    momentumscrolltimer = 10000000;
    _extbtncount = 0; _extbtnenable = 1; _extbtnlog = 0; _extbtns = 0; _extTimer = 0;
    _extbtnup = 0; _extbtndown = 1; _extbtnleft = 2; _extbtnright = 3; _extbtnmiddle = 4;
    _extbtnstuck = 30; _extLastPkt = 0;
    _extbtnstep = 30; _extbtndelay = 250; _extbtnrepeat = 40;    // scroll counts (the pad is a 400 dpi "continuous" device: ~40 = one line), ms, ms
""", 1),
("    // determine ClickPad type\n", """    // 5920G: number of extended buttons (ext capabilities, query 0x09, bits 12-15)
    if (nExtendedQueries >= 1 && getTouchPadData(0x9, buf3))
    {
        _extbtncount = (buf3[1] >> 4) & 0xf;
        if (_extbtncount > 8)
            _extbtncount = 0;
        IOLog("VoodooPS2Trackpad: 5920G ext caps %02x%02x%02x, %d extended buttons\\n", buf3[0], buf3[1], buf3[2], _extbtncount);
    }

    // determine ClickPad type
""", 1),
("    if (scrollTimer)\n        pWorkLoop->addEventSource(scrollTimer);\n", """    if (scrollTimer)
        pWorkLoop->addEventSource(scrollTimer);
    _extTimer = IOTimerEventSource::timerEventSource(this, OSMemberFunctionCast(IOTimerEventSource::Action, this, &ApplePS2SynapticsTouchPad::onExtTimer));
    if (_extTimer)
        pWorkLoop->addEventSource(_extTimer);
""", 1),
("        if (scrollTimer)\n        {\n", """        if (_extTimer)
        {
            pWorkLoop->removeEventSource(_extTimer);
            _extTimer->release();
            _extTimer = 0;
        }
        if (scrollTimer)
        {
""", 1),
("void ApplePS2SynapticsTouchPad::onScrollTimer(void)\n", """// 5920G: one wheel step for the held direction of the 4-way button, then re-arm (first repeat after ExtButtonDelay ms)
void ApplePS2SynapticsTouchPad::extButtonScroll(bool first)
{
    int v = 0, h = 0;
    if (_extbtnup >= 0 && (_extbtns & (1u << _extbtnup))) v += _extbtnstep;
    if (_extbtndown >= 0 && (_extbtns & (1u << _extbtndown))) v -= _extbtnstep;
    if (_extbtnleft >= 0 && (_extbtns & (1u << _extbtnleft))) h += _extbtnstep;
    if (_extbtnright >= 0 && (_extbtns & (1u << _extbtnright))) h -= _extbtnstep;
    if (!_extTimer)
        return;
    if (!v && !h)
    {
        cancelTimer(_extTimer);
        return;
    }
    uint64_t now_abs;
    clock_get_uptime(&now_abs);
    // 26 Nov (idle sleep audit): a held direction repeats until a packet says it was let go. If that packet is lost
    // (a resync, a dropped byte), the repeat would scroll for ever and keep the machine from idle sleep. After
    // ExtButtonStuck seconds with no packet at all from the pad, the button counts as released.
    if (!first && _extbtnstuck > 0 && _extLastPkt && now_abs > _extLastPkt)
    {
        uint64_t quiet_ns;
        absolutetime_to_nanoseconds(now_abs - _extLastPkt, &quiet_ns);
        if (quiet_ns > (uint64_t)_extbtnstuck * 1000000000ULL)
        {
            IOLog("VoodooPS2Trackpad: 5920G ext buttons %02x held %d s with no packet from the pad: released\\n",
                  (unsigned)_extbtns, _extbtnstuck);
            _extbtns = 0;
            cancelTimer(_extTimer);
            return;
        }
    }
    dispatchScrollWheelEventX(v, h, 0, now_abs);
    setTimerTimeout(_extTimer, (uint64_t)(first ? _extbtndelay : _extbtnrepeat) * 1000000ULL);
}

void ApplePS2SynapticsTouchPad::onExtTimer(void)
{
    extButtonScroll(false);
}

void ApplePS2SynapticsTouchPad::onScrollTimer(void)
""", 1),
("""        dispatchEventsWithPacketEW(packet, packetSize);
        return;
    }
""", """        dispatchEventsWithPacketEW(packet, packetSize);
        return;
    }

    // 5920G: extended buttons (not in pass through packets, w == 3)
    if (_extbtncount > 0 && _extbtnenable && 3 != w)
    {
        UInt32 eb = 0;
        clock_get_uptime(&_extLastPkt);
        if ((packet[0] ^ packet[3]) & 0x02)
        {
            int bits = (_extbtncount + 1) >> 1;
            for (int i = 0; i < bits; i++)
                eb |= (UInt32)((packet[4] >> i) & 1) << (2 * i) | (UInt32)((packet[5] >> i) & 1) << (2 * i + 1);
        }
        if (eb != _extbtns)
        {
            if (_extbtnlog < 32)
            {
                ++_extbtnlog;
                IOLog("VoodooPS2Trackpad: 5920G ext buttons %02x -> %02x (packet %02x %02x %02x %02x %02x %02x)\\n", (unsigned)_extbtns,
                      (unsigned)eb, packet[0], packet[1], packet[2], packet[3], packet[4], packet[5]);
            }
            _extbtns = eb;
            extButtonScroll(true);
        }
    }
""", 1),
("    buttons |= passbuttons;\n", """    buttons |= passbuttons;
    if (_extbtnmiddle >= 0 && (_extbtns & (1u << _extbtnmiddle)))
        buttons |= 0x4;                 // 5920G: centre of the 4-way button = middle click
""", 2),
("    passbuttons = 0;\n    _clickbuttons = 0;", """    passbuttons = 0;
    _extbtns = 0;
    if (_extTimer)
        cancelTimer(_extTimer);
    _clickbuttons = 0;""", 1),
("""        {"ButtonCount",                     &_buttonCount},
""", """        {"ButtonCount",                     &_buttonCount},
        {"ExtButtons",                      &_extbtnenable},
        {"ExtButtonUp",                     &_extbtnup},
        {"ExtButtonDown",                   &_extbtndown},
        {"ExtButtonLeft",                   &_extbtnleft},
        {"ExtButtonRight",                  &_extbtnright},
        {"ExtButtonMiddle",                 &_extbtnmiddle},
        {"ExtButtonStep",                   &_extbtnstep},
        {"ExtButtonDelay",                  &_extbtndelay},
        {"ExtButtonRepeat",                 &_extbtnrepeat},
        {"ExtButtonStuck",                  &_extbtnstuck},
""", 1),
])
