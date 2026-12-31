// tp_resync5.h: Synaptics 6-byte absolute (W mode) packet framing with verified resync, for the 5920G VoodooPS2Trackpad
// (patch_resync5.py, tp39). Plain C, no kernel calls: the same code runs in the kext and in the host test harness
// (r1529v/tp39/sim/sim.cpp), which feeds it and tp37's own interruptOccurred body the same synthetic streams.
//
// The 5920G keyboard controller loses whole 3-byte halves of the pad's 6-byte packets (stock 1.9.2 logs, 26-27 Nov:
// "Unexpected byte0 data (c0)" = a byte 3 where byte 0 belonged, "Unexpected byte3 data (80)" = the next packet's byte 0
// where byte 3 belonged). tp35-tp37 handle exactly those two cases well. What they do not survive is any other loss
// (one byte): they then slide to the first byte that *could* start a packet, and with a slowly moving finger the X / Y
// bytes keep their top bits for many packets, so a frame 1, 2 or 4 bytes out of step keeps passing the byte 0 / byte 3
// tests packet after packet. Those packets are a mix of two packets (wrong W, X, Y, Z): two-finger scrolling sees one
// finger, one finger can look like two. In the harness at 1 % single-byte loss tp37 sends 1101 mixed packets (62 of
// them inside a two-finger scroll), tp39 953 (10); both deliver about 98.5 % intact. (tp38's "tp37 11 %" came from the
// harness's 8-packet scoring window losing track, not from tp37.) Single-byte loss on the 5920G is not yet evidenced.
//
// What can tell a real packet start from a false one is time: the pad sends the 6 bytes back to back (about 1 ms
// apart at the PS/2 clock) and then is quiet until the next packet (7 ms or more at 80 packets/s), so byte 0 is the
// byte after the long gap. Linux checks byte 0 / byte 3 the same way (drivers/input/mouse/synaptics.c,
// synaptics_validate_byte, strict masks c8/80 and c8/c0) and throws away a half packet older than HZ/2
// (psmouse-base.c, psmouse_interrupt); it has no timing test, it relies on "Synaptics can usually stay in sync"
// (synaptics_init_ps2: resync_time = 0), which the 5920G's controller does not.
//
//  - Every packet goes out on its 6th byte or not at all: nothing ever waits for a later byte (tp38 held an out-of-step
//    packet for a 7th byte, so a lone no-finger button release could sit until the next touch). The state starts in
//    step (init, wake, mode byte change, AA 00 reset: rs5_reset).
//  - In step: byte 0 must be 10xx0xxx and byte 3 11xx0xxx; a full packet goes out at once (no added delay).
//  - Lost first half (byte 3 pattern where byte 0 belongs): the next two bytes are bytes 4 / 5, skip them (tp35 rule).
//  - Lost second half (byte 0 pattern where byte 3 belongs): that byte starts the next packet (26 Nov rule) instead of
//    an X / Y byte of the broken one (the tp35-tp37 slide preferred bytes 1 / 2).
//  - Out of step otherwise: bytes stay in a 16-byte window and the start moves one byte at a time. A start is taken
//    only when byte 0 and byte 3 match and the gap before byte 0 is a packet gap: at least 1.5 ms and twice every
//    other gap of the frame, or (the controller holding the second half) a gap of 3 ms or more before byte 3 that is
//    twice every other gap of the frame (byte 0's included). (tp38 took "1.5 ms or the longest" and then needed a
//    7th byte to confirm, because a lost byte leaves a 2 ms gap mid-packet.) The start is delivered on its 6th byte
//    and the state is in step again. After 24 bytes without a start the time test is dropped (a host that delivers
//    bytes in bursts must not lock the pad out).
//  - Guard: in step, 4 packets in a row whose byte 0 came right after the previous byte (under 2 ms) while a gap of
//    3 ms or more sat inside the packet, and the byte after that gap could itself start a frame (byte 0 pattern there,
//    byte 3 pattern three bytes from it, or the other way round) = the frame is out of step although the patterns
//    pass: go out of step. A long gap before byte 3 never counts (tp38 tripped 8 times in 40 correct packets with a
//    7 ms stall before byte 3 at 12.5 ms per packet); a stall elsewhere counts only when the bytes allow that frame.
//  - A no-finger extended-button packet (Z < 8) never has a byte >= 0x80 in bytes 4 / 5 (button bits only): rejected.
//  - Pauses: over 500 ms a partial packet is stale (Linux).
#ifndef TP_RESYNC5_H
#define TP_RESYNC5_H

#include <stdint.h>
#include <string.h>

#define RS5_WIN 16
#ifndef RS5_GRUN
#define RS5_GRUN 4           // guard: frames in a row (the sim tries other values with -D)
#endif
#ifndef RS5_TMUL
#define RS5_TMUL 2           // out of step: the gap before byte 0 must be this many times the frame's longest
#endif

typedef struct
{
    uint8_t  win[RS5_WIN];
    uint16_t gap[RS5_WIN];  // us before each byte (capped)
    uint32_t n;             // bytes in win
    uint8_t  locked;        // in step
    uint8_t  skip;          // bytes 4 / 5 still to skip after a lone byte 3
    uint8_t  extbtns;       // pad has extended buttons (nExtBtn > 0)
    uint8_t  badRun;        // guard: packets in a row that look out of step by their timing
    uint32_t outBytes;      // bytes dropped since out of step (time test dropped after 24); 0 while in step
    // counters (the kext publishes them)
    uint32_t drops;         // bytes thrown away
    uint32_t events;        // in step -> out of step
    uint32_t lone3;         // first half lost (byte 3 pattern where byte 0 belonged)
    uint32_t next0;         // second half lost (next byte 0 where byte 3 belonged)
    uint32_t falseStarts;   // out of step: starts that passed byte 0 / byte 3 but not the time test
    uint32_t guardTrips;    // in step by pattern, out of step by time
    uint32_t relaxed;       // starts taken without the time test
    uint32_t bit3;          // in step, byte 0 / 3 rejected with the right top bits but bit 3 set. Not a pad signature:
                            // a frame that has slipped puts X / Y bytes there and produces it too (sim: hundreds per
                            // run under byte loss), so read it only against Events.
    uint32_t gapKept, gapDropped, gapFlushed;   // gapFlushed stays 0 since tp39 (nothing is held; key kept for ioreg)
} RS5State;

static inline void rs5_drop(RS5State* s, uint32_t k)
{
    if (k > s->n)
        k = s->n;
    memmove(s->win, s->win + k, s->n - k);
    memmove(s->gap, s->gap + k, (s->n - k) * sizeof(s->gap[0]));
    s->n -= k;
    s->drops += k;
    if (!s->locked)
        s->outBytes += k;
}

static inline int rs5_unlock(RS5State* s)
{
    s->badRun = 0;
    if (!s->locked)
        return 0;
    s->locked = 0;
    s->outBytes = 0;
    s->events++;
    return 1;
}

static inline void rs5_lock(RS5State* s)
{
    s->locked = 1;
    s->badRun = 0;
    s->outBytes = 0;
}

// every place that clears the packet (init, wake, mode byte change, AA 00 reset): empty window, in step
static inline void rs5_reset(RS5State* s)
{
    s->n = 0;
    s->skip = 0;
    rs5_lock(s);
}

static inline void rs5_take(RS5State* s, uint8_t* out)
{
    memcpy(out, s->win, 6);
    memmove(s->win, s->win + 6, s->n - 6);
    memmove(s->gap, s->gap + 6, (s->n - 6) * sizeof(s->gap[0]));
    s->n -= 6;
}

#define RS5_IS0(b) (((b) & 0xc8) == 0x80)
#define RS5_IS3(b) (((b) & 0xc8) == 0xc0)

// Feed one byte; gap_ns = time since the previous byte. Complete packets go to out (at most 2 x 6 bytes); returns how
// many. *desync = position of the bad byte when a new out-of-step episode starts (0, 3, 4, 5, or 6 for the time guard),
// else -1; *bad = that byte.
static inline int rs5_byte(RS5State* s, uint8_t data, uint64_t gap_ns, uint8_t out[12], int* desync, uint8_t* bad)
{
    int np = 0;
    *desync = -1;
    uint16_t g = gap_ns / 1000ULL > 65535ULL ? 65535 : (uint16_t)(gap_ns / 1000ULL);
    if (s->n >= 6 && gap_ns > 30000000ULL)
    {
        rs5_take(s, out + 6 * np++);    // cannot happen since tp39 (a 6th byte always delivers or drops); kept safe
        s->gapFlushed++;
        rs5_lock(s);
    }
    if (gap_ns > 20000000ULL)
        s->skip = 0;                    // a pause starts afresh (tp35)
    if (s->n && gap_ns > 500000000ULL)
    {
        s->drops += s->n;               // Linux psmouse: a half packet older than HZ/2 is stale
        s->n = 0;
        s->gapDropped++;
        rs5_unlock(s);
    }
    else if (s->n && gap_ns > 20000000ULL)
        s->gapKept++;                   // 2 Dec finding: the controller holds bytes while the machine is busy
    if (s->skip)
    {
        s->skip--;                      // bytes 4 / 5 of a packet whose first half was lost
        s->drops++;
        s->outBytes++;
        return np;
    }
    if (s->n >= RS5_WIN)
        rs5_drop(s, 1);
    s->win[s->n] = data;
    s->gap[s->n] = g;
    s->n++;
    for (;;)
    {
        if (!s->n)
            return np;
        uint8_t b0 = s->win[0];
        if (!RS5_IS0(b0))
        {
            if (s->locked && 1 == s->n && (b0 & 0xc0) == 0x80)
                s->bit3++;              // in step, the right top bits, only bit 3 wrong
            int ev = rs5_unlock(s);
            if (ev && *desync < 0) { *desync = 0; *bad = b0; }
            if (RS5_IS3(b0) && 1 == s->n && ev)
            {
                s->lone3++;             // in step, a byte 3 where byte 0 belonged: bytes 4 / 5 follow
                s->skip = 2;
            }
            rs5_drop(s, 1);
            continue;
        }
        if (s->n < 4)
            return np;
        uint8_t b3 = s->win[3];
        if (!RS5_IS3(b3))
        {
            if (s->locked && 4 == s->n && (b3 & 0xc0) == 0xc0)
                s->bit3++;
            int wasLocked = s->locked;
            int ev = rs5_unlock(s);
            if (ev && *desync < 0) { *desync = 3; *bad = b3; }
            if (wasLocked && 4 == s->n && RS5_IS0(b3))
            {
                s->next0++;             // second half lost: this byte is the next packet's byte 0
                rs5_drop(s, 3);
            }
            else
                rs5_drop(s, 1);
            continue;
        }
        if (s->extbtns && s->win[2] < 8 && ((b0 ^ b3) & 0x02))
        {
            int k = s->n > 6 ? 6 : (int)s->n, bad45 = 0;
            for (int i = 4; i < k; i++)
                if (RS5_IS0(s->win[i]))
                    bad45 = i;
            if (bad45)
            {
                if (rs5_unlock(s) && *desync < 0) { *desync = bad45; *bad = s->win[bad45]; }
                rs5_drop(s, 1);
                continue;
            }
        }
        if (s->n < 6)
            return np;
        uint16_t gmax = 0;
        int imax = 1;
        for (int i = 1; i < 6; i++)
            if (s->gap[i] > gmax)
                gmax = s->gap[i], imax = i;
        if (s->locked)
        {
            // is the byte after the long gap the real byte 0 (or the real byte 3, held like a stall before byte 3) of a
            // frame that also matches? Never for imax 3: that is this frame with a stall before its byte 3.
            uint8_t x = s->win[imax], y = s->win[imax >= 3 ? imax - 3 : imax + 3];
            int alt = 3 != imax && ((RS5_IS0(x) && RS5_IS3(y)) || (RS5_IS3(x) && RS5_IS0(y)));
            if (s->gap[0] < 2000 && gmax >= 3000 && gmax > 2 * s->gap[0] && alt)
            {
                if (++s->badRun >= RS5_GRUN)
                {
                    s->guardTrips++;
                    rs5_unlock(s);
                    if (*desync < 0) { *desync = 6; *bad = b0; }
                    rs5_drop(s, 1);     // this frame is the wrong one; search again from its byte 1
                    continue;
                }
            }
            else
                s->badRun = 0;
        }
        else
        {
            // a packet gap before byte 0, clearly the longest gap of the frame; or the controller's half-packet hold
            // shape: a stall before byte 3, twice any other gap. That shape cannot come from a wrong frame of an
            // unstalled stream: a byte after a packet gap is a byte 0, and win[3] here has the byte 3 pattern.
            uint16_t g2 = s->gap[0];
            for (int i = 1; i < 6; i++)
                if (3 != i && s->gap[i] > g2)
                    g2 = s->gap[i];
            int timeOk = (s->gap[0] >= 1500 && s->gap[0] >= RS5_TMUL * gmax)
                || (3 == imax && gmax >= 3000 && gmax >= 2 * g2);
            int relax = s->outBytes >= 24;
            if (!timeOk && !relax)
            {
                s->falseStarts++;
                rs5_drop(s, 1);
                continue;
            }
            if (!timeOk)
                s->relaxed++;
            rs5_lock(s);                // delivered now: no packet waits for a later byte
        }
        if (np < 2)
            rs5_take(s, out + 6 * np++);
        else
            rs5_drop(s, 6);
    }
}

#endif
