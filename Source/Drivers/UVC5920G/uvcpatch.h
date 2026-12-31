/* uvcpatch.h - the descriptor edit and the PROBE / COMMIT translation of UVC5920G 1.1 - 1.3.4, plain C (no kernel
   types): also built by test_uvcpatch.cpp on the host. Needs UInt8, UInt32, snprintf, strcmp, memmove.
   1.3.4: mode "stock" edits nothing (the default on Darwin 10 - 13); uvc_cap_out / uvc_cap_in hold the 640x480 rate
   the camera streams to capIv while every reply reads back the rate the application set (opt-in uvc5920g-cap).
   1.3.2: the 1.3.1 rate hold (uvc_clamp_iv) is gone; the translation runs only where frames are renumbered (cif /
   qvga, opt-in). keepLayout (vga15 on Darwin 13+) edits 640x480's rates in place: no byte moves, 543 -> 543.
   uvc_patch() returns -1 (no YUY2 VS descriptors: nothing changed) or the number of frame sizes left; *before / *after =
   configuration wTotalLength; *map = the host <-> camera frame numbering after the edit. */
static inline unsigned rd16(const UInt8 *p) { return p[0] | (p[1] << 8); }
static inline UInt32 rd32(const UInt8 *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((UInt32)p[3] << 24); }
static inline void wr16(UInt8 *p, unsigned v) { p[0] = v & 0xFF; p[1] = (v >> 8) & 0xFF; }
static inline void wr32(UInt8 *p, UInt32 v) { p[0] = v & 0xFF; p[1] = (v >> 8) & 0xFF; p[2] = (v >> 16) & 0xFF; p[3] = v >> 24; }

#define UVC_MAXF 16
/* frame numbering between the applications (the edited descriptors) and the camera (its own descriptors) */
struct UvcMap {
    UInt8 vsIf;                 /* bInterfaceNumber of the video streaming interface */
    UInt8 fmt;                  /* bFormatIndex of the uncompressed (YUY2) format */
    UInt8 n;                    /* frame descriptors the applications see, numbered 1..n */
    UInt8 hostDefault;          /* the applications' bDefaultFrameIndex */
    UInt8 renumbered;           /* 1 = some frame has a different number on the two sides (translation needed) */
    UInt8 h2c[UVC_MAXF + 1];    /* applications' frame index -> camera's */
    UInt8 c2h[UVC_MAXF + 1];    /* camera's -> applications' (0 = hidden from the applications) */
    UInt8 capFrame;             /* 1.3.4: camera frame index of 640x480 whose rate is held (0 = no cap) */
    UInt32 capIv;               /* 1.3.4: the interval the camera gets instead of any faster one */
};

/* one pass over the configuration: VS (class 0x0E / subclass 2) alt 0 class-specific descriptors */
struct VsMap {
    unsigned hdr, fmt, nframes, vsIf;
    unsigned frame[UVC_MAXF], fw[UVC_MAXF], fh[UVC_MAXF], fi[UVC_MAXF];
    bool gone[UVC_MAXF];
};
static bool map_vs(const UInt8 *cd, unsigned total, VsMap &m) {
    unsigned i = 0;
    int cls = -1, sub = -1, alt = -1, ifn = -1;
    m.hdr = m.fmt = m.nframes = 0;
    m.vsIf = 0xFF;
    while (i + 2 <= total) {
        unsigned bl = cd[i], bt = cd[i + 1];
        if (bl < 2 || i + bl > total)
            return false;
        if (bt == 4 && bl >= 9) {
            ifn = cd[i + 2]; alt = cd[i + 3]; cls = cd[i + 5]; sub = cd[i + 6];
        } else if (bt == 0x24 && cls == 0x0E && sub == 2 && alt == 0 && bl >= 3) {
            unsigned st = cd[i + 2];
            if (st == 0x01 && bl >= 13 && !m.hdr) {
                m.hdr = i;
                m.vsIf = (unsigned)ifn;
            } else if (st == 0x04 && bl >= 27 && !m.fmt)              /* the (only) uncompressed format */
                m.fmt = i;
            else if (st == 0x05 && bl >= 26 && m.fmt && m.nframes < UVC_MAXF) {
                m.frame[m.nframes] = i;
                m.fi[m.nframes] = cd[i + 3];
                m.fw[m.nframes] = rd16(cd + i + 5);
                m.fh[m.nframes] = rd16(cd + i + 7);
                m.gone[m.nframes] = false;
                m.nframes++;
            } else if (st == 0x05 && m.fmt && m.nframes >= UVC_MAXF)
                return false;
        }
        i += bl;
    }
    return m.hdr && m.fmt && m.nframes;
}

/* remove frame descriptor k (frames are dropped last first, so m.frame[k] is still where it was); returns the new
   configuration length */
static unsigned drop_frame(UInt8 *cd, unsigned total, VsMap &m, unsigned k) {
    unsigned pos = m.frame[k], bl = cd[pos], idx = m.fi[k];
    m.gone[k] = true;
    memmove(cd + pos, cd + pos + bl, total - pos - bl);
    for (unsigned j = total - bl; j < total; j++)
        cd[j] = 0;
    total -= bl;
    wr16(cd + 2, total);
    wr16(cd + m.hdr + 4, rd16(cd + m.hdr + 4) - bl);                  /* VS input header wTotalLength */
    cd[m.fmt + 4]--;                                                  /* bNumFrameDescriptors */
    if (cd[m.fmt + 22] == idx) {                                      /* bDefaultFrameIndex: the largest one left */
        unsigned best = 0, area = 0;
        for (unsigned j = 0; j < m.nframes; j++)
            if (!m.gone[j] && m.fw[j] * m.fh[j] > area) {
                area = m.fw[j] * m.fh[j];
                best = m.fi[j];
            }
        if (best)
            cd[m.fmt + 22] = best;
    }
    return total;
}

/* 1.1: the frames left are numbered 1..n in descriptor order (UVC 1.0 3.9.2.3: "bFrameIndex ... 1-based index of the
   frame descriptor"; Apple's VDC addresses them by position, 21 Nov 06:04 / 06:29 Photo Booth). The camera keeps its
   own numbers: map->h2c / c2h translate the PROBE / COMMIT bFrameIndex both ways (uvc_xlate_out / uvc_xlate_in). */
static void renumber(UInt8 *cd, unsigned total, UvcMap *map) {
    VsMap m;
    for (unsigned j = 0; j <= UVC_MAXF; j++) map->h2c[j] = map->c2h[j] = 0;
    map->n = map->renumbered = 0;
    if (!map_vs(cd, total, m))
        return;
    map->vsIf = (UInt8)m.vsIf;
    map->fmt = cd[m.fmt + 3];
    UInt8 def = cd[m.fmt + 22], hdef = 0;
    for (unsigned k = 0; k < m.nframes; k++) {
        unsigned cam = m.fi[k], host = k + 1;
        if (cam == 0 || cam > UVC_MAXF)
            continue;
        if (cam == def)
            hdef = (UInt8)host;
        map->h2c[host] = (UInt8)cam;
        map->c2h[cam] = (UInt8)host;
        if (cam != host) {
            cd[m.frame[k] + 3] = (UInt8)host;
            map->renumbered = 1;
        }
        map->n = (UInt8)host;
    }
    if (!hdef)
        hdef = 1;
    cd[m.fmt + 22] = hdef;
    map->hostDefault = hdef;
}

static int uvc_patch(UInt8 *cd, const char *mode, char *what, unsigned long wn, unsigned *pbefore, unsigned *pafter,
                     UvcMap *map, bool keepLayout) {
    unsigned total = rd16(cd + 2), before = total;
    VsMap m;
    for (unsigned j = 0; j < UVC_MAXF; j++) m.frame[j] = 0;
    for (unsigned j = 0; j < sizeof(*map); j++) ((UInt8 *)map)[j] = 0;   /* all of it: probe() memcmp()s two maps */
    if (total < 9 || total > 4096 || !map_vs(cd, total, m)) {
        return -1;
    }
    snprintf(what, wn, "nothing to change");
    bool qvga = !strcmp(mode, "qvga"), vga15 = !strcmp(mode, "vga15"), vga30 = !strcmp(mode, "vga30");
    if (!strcmp(mode, "stock")) {
        /* 1.3.4: the camera's own descriptors, byte for byte (Darwin 10 - 13 default). 10.9 Photo Booth quit with
           "activeFormat ... not supported" on every build that took 640x480 at 30 fps out of the list (1.0.x cif,
           1.2.0 / 1.3.1 vga15) and never on the stock list; 10.6 Photo Booth shows 640x480 on the stock list once the
           camera has been negotiated (the priming workarounds, see UVC5920G.cpp). */
        snprintf(what, wn, "camera descriptors not edited");
    } else if (vga30) {
        /* 1.3.0: every 640x480 rate stays listed (30 fps included, the camera's own list: nothing cut, renumbered or
           duplicated); only dwDefaultFrameInterval moves to 15 fps (the camera's own GET_DEF answer), or the nearest
           listed slower rate, so an application that takes the default gets the rate that fits, and one that asks for
           30 fps gets it. */
        for (unsigned k = 0; k < m.nframes; k++) {
            if (m.fw[k] != 640 || m.fh[k] != 480) continue;
            UInt8 *f = cd + m.frame[k];
            unsigned n = f[25];
            UInt32 def = rd32(f + 21), pick = 0;
            if (def >= 666666) break;
            if (n == 0) {                                                  /* continuous: min, max, step */
                if (f[0] >= 38 && rd32(f + 30) >= 666666) pick = 666666;
            } else {
                for (unsigned j = 0; j < n && 26 + 4 * j + 4 <= f[0]; j++) {
                    UInt32 v = rd32(f + 26 + 4 * j);
                    if (v >= 666666 && (!pick || v < pick)) pick = v;
                }
            }
            if (pick) {
                wr32(f + 21, pick);
                snprintf(what, wn, "640x480 at up to 30 fps, default %u fps", (unsigned)((10000000 + pick / 2) / pick));
            }
            break;
        }
    } else if (vga15) {
        for (unsigned k = 0; k < m.nframes; k++) {
            if (m.fw[k] != 640 || m.fh[k] != 480) continue;
            UInt8 *f = cd + m.frame[k];
            unsigned n = f[25];
            if (rd32(f + 21) < 666666) wr32(f + 21, 666666);               /* dwDefaultFrameInterval */
            if (n == 0) {                                                  /* continuous: dwMinFrameInterval */
                if (f[0] >= 38 && rd32(f + 26) < 666666) wr32(f + 26, 666666);
            } else if (keepLayout) {
                /* 1.3.2, Darwin 13+ or uvc5920g-layout=inplace (10.9 Photo Booth "activeFormat ... not supported" on
                   1.2.0 and 1.3.1 vga15, which both cut bytes and shrank bLength / wTotalLength; no crash report on
                   1.1.0's vga15, which moved nothing - a weak, untested inference). So, as 1.1.0: each faster
                   interval becomes 666666 where it is (15, 15, 15, 10, ... fps), every descriptor keeps its length
                   and offset, and every listed rate is one the camera streams. */
                for (unsigned j = 0; j < n && 26 + 4 * j + 4 <= f[0]; j++)
                    if (rd32(f + 26 + 4 * j) < 666666) wr32(f + 26 + 4 * j, 666666);
            } else {
                /* 1.2.0 (Photo Booth "activeFormat ... not supported", 21 and 27 Nov, both vga15): 1.1 rewrote each
                   faster interval to 666666, so the list read 15, 15, 15, 10, ... fps and the duplicated rate made a
                   format the device refuses. The faster entries are now cut out of the list (bLength, the VS header's
                   and the configuration's wTotalLength shrink with it); one 666666 is kept as the first entry. */
                unsigned keep = 0, cut = 0;
                for (unsigned j = 0; j < n && 26 + 4 * j + 4 <= f[0]; j++) {
                    UInt32 v = rd32(f + 26 + 4 * j);
                    if (v < 666666) continue;
                    if (v == 666666 && keep) continue;
                    wr32(f + 26 + 4 * keep++, v);
                }
                if (!keep || rd32(f + 26) != 666666) {                     /* 15 fps first, as the default */
                    if (keep < n) {
                        memmove(f + 30, f + 26, 4 * keep);
                        keep++;
                    } else if (!keep)
                        keep = 1;
                    wr32(f + 26, 666666);
                }
                if (keep < n) {
                    cut = 4 * (n - keep);
                    unsigned pos = (unsigned)(f - cd) + f[0];
                    memmove(cd + pos - cut, cd + pos, total - pos);
                    for (unsigned j = total - cut; j < total; j++) cd[j] = 0;
                    total -= cut;
                    f[0] -= (UInt8)cut;
                    f[25] = (UInt8)keep;
                    wr16(cd + 2, total);
                    wr16(cd + m.hdr + 4, rd16(cd + m.hdr + 4) - cut);
                }
            }
            wr32(f + 13, 640 * 480 * 16 * 15);                             /* dwMaxBitRate */
            snprintf(what, wn, "640x480 limited to 15 fps");
            break;                                                         /* the frames after it moved */
        }
    } else {
        unsigned dropped = 0;
        for (int k = (int)m.nframes - 1; k >= 0; k--) {                   /* last first: earlier positions stay valid */
            bool big = (m.fw[k] == 640 && m.fh[k] == 480) || (qvga && m.fw[k] == 352 && m.fh[k] == 288);
            if (!big || m.nframes - dropped <= 1) continue;
            total = drop_frame(cd, total, m, (unsigned)k);
            dropped++;
        }
        if (dropped)
            snprintf(what, wn, "%s hidden: the largest size is %s", qvga ? "640x480 and 352x288" : "640x480",
                     qvga ? "320x240" : "352x288");
    }
    renumber(cd, total, map);
    VsMap n;
    for (unsigned j = 0; j < UVC_MAXF; j++) n.frame[j] = 0;
    bool ok = map_vs(cd, total, n);
    for (unsigned k = 0; ok && k < n.nframes; k++)                      /* 1..n, as UVC numbers them */
        if (n.fi[k] != k + 1)
            ok = false;
    *pbefore = before; *pafter = total;
    return ok ? (int)n.nframes : 0;
}

/* --- PROBE / COMMIT translation (UVC 1.0 4.3.1.1, video probe and commit controls) ---
   Requests to the VS interface with wValue = VS_PROBE_CONTROL (1) or VS_COMMIT_CONTROL (2) << 8:
   out SET_CUR (bmRequestType 0x21, bRequest 0x01); in GET_CUR / MIN / MAX / RES / DEF (0xA1, 0x81 - 0x84, 0x87).
   Data: bmHint (2), bFormatIndex (1) at 2, bFrameIndex (1) at 3, dwFrameInterval (4) at 4, ... */
enum { UVC_NONE = 0, UVC_OUT = 1, UVC_IN = 2 };
static int uvc_req_kind(const UvcMap *map, UInt8 bmRequestType, UInt8 bRequest, unsigned wValue, unsigned wIndex,
                        unsigned wLength) {
    if (!(map->renumbered || map->capIv) || wLength < 4 || (wIndex & 0xFF) != map->vsIf || (wIndex >> 8))
        return UVC_NONE;
    unsigned cs = wValue >> 8;
    if ((cs != 1 && cs != 2) || (wValue & 0xFF))
        return UVC_NONE;
    if (bmRequestType == 0x21 && bRequest == 0x01)
        return UVC_OUT;
    if (bmRequestType == 0xA1 && ((bRequest >= 0x81 && bRequest <= 0x84) || bRequest == 0x87))
        return UVC_IN;
    return UVC_NONE;
}
/* applications -> camera (SET_CUR); returns 1 if the buffer changed */
static int uvc_xlate_out(const UvcMap *map, UInt8 *buf, unsigned len) {
    if (len < 4 || buf[2] != map->fmt)
        return 0;
    unsigned h = buf[3];
    if (h < 1 || h > map->n || !map->h2c[h] || map->h2c[h] == h)
        return 0;
    buf[3] = map->h2c[h];
    return 1;
}
/* camera -> applications (GET_*); a frame the applications do not see (the camera powers up on 640x480, frame 1) is
   reported as their default frame (GET_CUR / GET_DEF), the first (GET_MIN) or the last (GET_MAX) */
static int uvc_xlate_in(const UvcMap *map, UInt8 bRequest, UInt8 *buf, unsigned len) {
    if (len < 4 || (buf[2] != map->fmt && buf[2] != 0))
        return 0;
    unsigned c = buf[3], h;
    if (bRequest == 0x84)                                   /* GET_RES: a step, not an index */
        return 0;
    if (c >= 1 && c <= UVC_MAXF && map->c2h[c])
        h = map->c2h[c];
    else if (bRequest == 0x82)
        h = 1;
    else if (bRequest == 0x83)
        h = map->n;
    else
        h = map->hostDefault;
    if (h == c)
        return 0;
    buf[3] = (UInt8)h;
    return 1;
}

/* 1.3.3: the PROBE / COMMIT data the kext sets once per attach (UVC 1.0 4.3.1.1): bmHint 1 (dwFrameInterval fixed),
   format 1, frame 1, dwFrameInterval 666666 (15 fps), dwMaxVideoFrameSize = frame 1's dwMaxVideoFrameBufferSize,
   dwMaxPayloadTransferSize = the VS interface's alt setting 6 isochronous IN endpoint (wMaxPacketSize bits 0-10 times
   1 + bits 11-12). 26 bytes for UVC 1.0 (bcdUVC < 1.1), 34 otherwise. Reads the edited descriptors (total = their
   wTotalLength). Returns NULL, or why nothing is to be primed. */
struct UvcPrime { UInt8 vsIf, len; UInt32 payload; UInt8 data[34]; };
static const char *uvc_prime_build(const UInt8 *cd, unsigned total, UvcPrime *p) {
    VsMap m;
    if (!map_vs(cd, total, m))
        return "no YUY2 video streaming descriptors";
    if (cd[m.fmt + 3] != 1)
        return "format 1 is not the YUY2 format";
    const UInt8 *f = 0;
    for (unsigned k = 0; k < m.nframes; k++)
        if (m.fi[k] == 1)
            f = cd + m.frame[k];
    if (!f)
        return "no frame 1";
    bool listed = false;
    if (f[25] == 0)
        listed = f[0] >= 38 && rd32(f + 26) <= 666666 && 666666 <= rd32(f + 30);
    else
        for (unsigned j = 0; j < f[25] && 26 + 4 * j + 4 <= f[0]; j++)
            if (rd32(f + 26 + 4 * j) == 666666)
                listed = true;
    if (!listed)
        return "frame 1 does not list 666666 (15 fps)";
    unsigned i = 0, bcd = 0, payload = 0;
    int cls = -1, sub = -1, alt = -1, ifn = -1;
    while (i + 2 <= total && cd[i] >= 2 && i + cd[i] <= total) {
        unsigned bl = cd[i], bt = cd[i + 1];
        if (bt == 4 && bl >= 9) {
            ifn = cd[i + 2]; alt = cd[i + 3]; cls = cd[i + 5]; sub = cd[i + 6];
        } else if (bt == 0x24 && cls == 0x0E && sub == 1 && bl >= 5 && cd[i + 2] == 0x01 && !bcd) {
            bcd = rd16(cd + i + 3);
        } else if (bt == 5 && bl >= 7 && ifn == (int)m.vsIf && alt == 6 && (cd[i + 2] & 0x80) && (cd[i + 3] & 3) == 1
                   && !payload) {
            unsigned mps = rd16(cd + i + 4);
            payload = (mps & 0x7FF) * (1 + ((mps >> 11) & 3));
        }
        i += bl;
    }
    if (!payload)
        return "no isochronous endpoint on alt setting 6";
    for (unsigned j = 0; j < sizeof(p->data); j++)
        p->data[j] = 0;
    p->vsIf = (UInt8)m.vsIf;
    p->len = bcd >= 0x0110 ? 34 : 26;
    p->payload = payload;
    wr16(p->data, 1);
    p->data[2] = 1;
    p->data[3] = 1;
    wr32(p->data + 4, 666666);
    wr32(p->data + 18, rd32(f + 17));
    wr32(p->data + 22, payload);
    return 0;
}

/* 1.3.4: rate cap (opt-in, uvc5920g-cap=15|10|7|5): a SET_CUR PROBE / COMMIT for the camera's 640x480 frame asking a
   faster interval than capIv goes to the camera with capIv; the interval the application asked is kept per selector,
   and a GET_CUR / MIN / MAX / DEF reply for that frame that reads capIv is given back the application's own interval.
   So the application sees exactly what a camera that accepted its rate would answer (this camera answers MIN / MAX /
   DEF with CUR), unlike the 1.3.1 hold, which read back a rate the application had not set (VDC PROBE loop, 10.8).
   Only where no frame is renumbered (the camera's frame index = the applications'). cs = control selector (1 PROBE,
   2 COMMIT). Returns 1 if buf changed. */
struct UvcCapState { volatile UInt32 host[3]; volatile UInt32 frame[3]; volatile UInt32 nOut, nIn; };
static int uvc_cap_out(const UvcMap *map, UvcCapState *s, unsigned cs, UInt8 *buf, unsigned len) {
    if (!map->capIv || map->renumbered || cs < 1 || cs > 2 || len < 8 || buf[2] != map->fmt)
        return 0;
    UInt32 iv = rd32(buf + 4);
    s->frame[cs] = buf[3];
    s->host[cs] = iv;
    if (buf[3] != map->capFrame || !iv || iv >= map->capIv)
        return 0;
    wr32(buf + 4, map->capIv);
    s->nOut++;
    return 1;
}
static int uvc_cap_in(const UvcMap *map, UvcCapState *s, unsigned cs, UInt8 bRequest, UInt8 *buf, unsigned len) {
    if (!map->capIv || map->renumbered || cs < 1 || cs > 2 || len < 8 || bRequest == 0x84 || buf[2] != map->fmt ||
        buf[3] != map->capFrame || rd32(buf + 4) != map->capIv)
        return 0;
    unsigned k = (s->frame[cs] == map->capFrame && s->host[cs]) ? cs : 1;   /* COMMIT read before any COMMIT: PROBE's */
    UInt32 h = s->frame[k] == map->capFrame ? s->host[k] : 0;
    if (!h || h >= map->capIv)
        return 0;
    wr32(buf + 4, h);
    s->nIn++;
    return 1;
}
/* the camera frame index of 640x480 if it lists capIv (discrete) or covers it (continuous), else 0 */
static UInt8 uvc_cap_frame(const UInt8 *cd, unsigned total, UInt32 capIv) {
    VsMap m;
    if (!capIv || !map_vs(cd, total, m))
        return 0;
    for (unsigned k = 0; k < m.nframes; k++) {
        if (m.fw[k] != 640 || m.fh[k] != 480) continue;
        const UInt8 *f = cd + m.frame[k];
        if (f[25] == 0)
            return (f[0] >= 38 && rd32(f + 26) <= capIv && capIv <= rd32(f + 30)) ? (UInt8)m.fi[k] : 0;
        for (unsigned j = 0; j < f[25] && 26 + 4 * j + 4 <= f[0]; j++)
            if (rd32(f + 26 + 4 * j) == capIv) return (UInt8)m.fi[k];
        return 0;
    }
    return 0;
}

/* 1.3.4: a COMMIT the camera holds is usable when it names format 1, a frame, a rate, a frame size and a payload (the
   power-on state has dwMaxVideoFrameSize 0 and dwMaxPayloadTransferSize 0), and, under a rate cap (capIv != 0), does
   not stream frame capFrame faster than capIv. Read past the hook, so these are the camera's own values. */
static bool uvc_commit_valid(const UInt8 *b, unsigned len, UInt8 capFrame, UInt32 capIv) {
    if (len < 26 || b[2] != 1 || !b[3] || !rd32(b + 4) || !rd32(b + 18) || !rd32(b + 22))
        return false;
    return !(capIv && b[3] == capFrame && rd32(b + 4) < capIv);
}
