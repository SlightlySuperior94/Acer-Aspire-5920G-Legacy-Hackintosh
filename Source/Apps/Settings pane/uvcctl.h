/* uvcctl.h - UVC5920G 1.4.0: the camera's picture controls (UVC 1.0 Camera Terminal and Processing Unit), found in the
 * configuration descriptor the camera itself reports, so the kext (and the pane's direct path on 10.11+ / 10.5) offers
 * exactly what this camera has. Plain C (C99 and C++): no kernel calls, shared with the host test (test_uvcctl.cpp).
 *
 * UVC 1.0 (USB Device Class Definition for Video Devices, rev 1.0a): VC interface (class 0x0E, subclass 1) class-specific
 * descriptors (bDescriptorType 0x24): VC_INPUT_TERMINAL (subtype 2) with wTerminalType 0x0201 = ITT_CAMERA: bControlSize
 * at 14, bmControls at 15 (table 3-6); VC_PROCESSING_UNIT (subtype 5): bUnitID at 3, bControlSize at 7, bmControls at 8
 * (table 3-8). Requests (4.2.1): SET_CUR 0x01, GET_CUR 0x81, GET_MIN 0x82, GET_MAX 0x83, GET_RES 0x84, GET_INFO 0x86,
* GET_DEF 0x87; wValue = selector << 8, wIndex = unit ID << 8 | VC interface number. Values are little endian.
 */
#ifndef UVCCTL_H
#define UVCCTL_H

enum { UVC_CT = 1, UVC_PU = 2 };
enum { UVCC_MAX = 24 };

/* one control the camera describes; bit = its bmControls bit; size in bytes; sgn: signed (brightness, hue) */
typedef struct { UInt8 where, bit, sel, size, sgn, autoOf; const char *key; const char *label; } UvcCtlDef;

/* autoOf: for an "Auto" control, the bit (same unit) of the value it drives (0xFF: none). The pane greys the value's
   slider while its Auto is on. Keys are the IORegistry / pane names (no spaces); labels are plain English. */
static const UvcCtlDef kUvcCtl[] = {
    { UVC_PU, 0,  0x02, 2, 1, 0xFF, "Brightness",          "Brightness" },
    { UVC_PU, 1,  0x03, 2, 0, 0xFF, "Contrast",            "Contrast" },
    { UVC_PU, 2,  0x06, 2, 1, 0xFF, "Hue",                 "Hue" },
    { UVC_PU, 3,  0x07, 2, 0, 0xFF, "Saturation",          "Saturation" },
    { UVC_PU, 4,  0x08, 2, 0, 0xFF, "Sharpness",           "Sharpness" },
    { UVC_PU, 5,  0x09, 2, 0, 0xFF, "Gamma",               "Gamma" },
    { UVC_PU, 6,  0x0A, 2, 0, 0xFF, "WhiteBalance",        "White Balance" },
    { UVC_PU, 8,  0x01, 2, 0, 0xFF, "BacklightComp",       "Backlight Compensation" },
    { UVC_PU, 9,  0x04, 2, 0, 0xFF, "Gain",                "Gain" },
    { UVC_PU, 10, 0x05, 1, 0, 0xFF, "PowerLineFrequency",  "Anti-Flicker" },
    { UVC_PU, 11, 0x10, 1, 0, 2,    "HueAuto",             "Automatic Hue" },
    { UVC_PU, 12, 0x0B, 1, 0, 6,    "WhiteBalanceAuto",    "Automatic White Balance" },
    { UVC_CT, 1,  0x02, 1, 0, 3,    "AutoExposureMode",    "Automatic Exposure" },
    { UVC_CT, 2,  0x03, 1, 0, 0xFF, "AutoExposurePriority","Lower Frame Rate in Dim Light" },
    { UVC_CT, 3,  0x04, 4, 0, 0xFF, "ExposureTime",        "Exposure" },
    { UVC_CT, 5,  0x06, 2, 0, 0xFF, "Focus",               "Focus" },
    { UVC_CT, 17, 0x08, 1, 0, 5,    "FocusAuto",           "Automatic Focus" },
    { UVC_CT, 9,  0x0B, 2, 0, 0xFF, "Zoom",                "Zoom" },
    { UVC_CT, 18, 0x11, 1, 0, 0xFF, "Privacy",             "Privacy Shutter" },
};
enum { UVCC_DEFS = (int)(sizeof(kUvcCtl) / sizeof(kUvcCtl[0])) };

typedef struct {
    UInt8 vcIf;                                  /* VC interface number */
    UInt8 ctId, puId;                            /* 0: not found */
    UInt32 ctBits, puBits;                       /* bmControls (first 3 bytes) */
    UInt8 n;                                     /* controls present */
    UInt8 def[UVCC_MAX];                         /* index into kUvcCtl */
} UvcCtlMap;

static UInt32 uvcc_bits(const UInt8 *p, unsigned size) {
    UInt32 b = 0;
    for (unsigned i = 0; i < size && i < 4; i++)
        b |= (UInt32)p[i] << (8 * i);
    return b;
}

/* walk the configuration descriptor (total bytes); returns the number of controls found, -1 when there is no VC
   interface. Bounds-checked on every descriptor: a zero or overlong bLength ends the walk. */
static int uvcc_parse(const UInt8 *cd, unsigned total, UvcCtlMap *m) {
    bzero(m, sizeof(*m));
    int inVc = 0, seenVc = 0;
    unsigned o = 0;
    while (o + 2 <= total) {
        unsigned l = cd[o];
        if (l < 2 || o + l > total)
            break;
        const UInt8 *d = cd + o;
        if (d[1] == 4 && l >= 9) {               /* INTERFACE */
            inVc = d[5] == 0x0E && d[6] == 1 && !seenVc;
            if (inVc) {
                m->vcIf = d[2];
                seenVc = 1;
            }
        } else if (inVc && d[1] == 0x24) {
            if (d[2] == 2 && l >= 15 && (d[4] | d[5] << 8) == 0x0201 && !m->ctId) {
                unsigned cs = d[14];
                if (15 + cs <= l) {
                    m->ctId = d[3];
                    m->ctBits = uvcc_bits(d + 15, cs);
                }
            } else if (d[2] == 5 && l >= 8 && !m->puId) {
                unsigned cs = d[7];
                if (8 + cs <= l) {
                    m->puId = d[3];
                    m->puBits = uvcc_bits(d + 8, cs);
                }
            }
        }
        o += l;
    }
    if (!seenVc)
        return -1;
    for (int i = 0; i < UVCC_DEFS && m->n < UVCC_MAX; i++) {
        const UvcCtlDef *c = &kUvcCtl[i];
        UInt32 bits = c->where == UVC_CT ? (m->ctId ? m->ctBits : 0) : (m->puId ? m->puBits : 0);
        if (bits & (1u << c->bit))
            m->def[m->n++] = (UInt8)i;
    }
    return m->n;
}

static int uvcc_find(const char *key) {
    for (int i = 0; i < UVCC_DEFS; i++)
        if (!strcmp(kUvcCtl[i].key, key))
            return i;
    return -1;
}

/* wValue / wIndex for control def i */
static UInt16 uvcc_wvalue(int i) { return (UInt16)(kUvcCtl[i].sel << 8); }
static UInt16 uvcc_windex(const UvcCtlMap *m, int i) {
    return (UInt16)((kUvcCtl[i].where == UVC_CT ? m->ctId : m->puId) << 8 | m->vcIf);
}

/* little-endian bytes <-> value, sign-extended for the signed controls */
static SInt32 uvcc_get(int i, const UInt8 *b) {
    unsigned sz = kUvcCtl[i].size;
    UInt32 v = uvcc_bits(b, sz);
    if (kUvcCtl[i].sgn && sz < 4 && (v & (1u << (8 * sz - 1))))
        v |= ~0u << (8 * sz);
    return (SInt32)v;
}
static void uvcc_put(int i, SInt32 v, UInt8 *b) {
    for (unsigned k = 0; k < kUvcCtl[i].size; k++)
        b[k] = (UInt8)((UInt32)v >> (8 * k));
}

/* a value the pane asks for, made one the camera takes: inside [min, max], on the res grid from min. The auto-exposure
   mode is a bitmap (UVC 4.2.2.1.2: 1 manual, 2 auto, 4 shutter priority, 8 aperture priority): exactly one bit that
   GET_RES (the supported modes) lists, else the camera's default. */
static SInt32 uvcc_clamp(int i, SInt32 v, SInt32 mn, SInt32 mx, SInt32 res, SInt32 def) {
    if (kUvcCtl[i].where == UVC_CT && kUvcCtl[i].sel == 0x02) {
        if (v != 1 && v != 2 && v != 4 && v != 8)
            return def;
        return (res & v) ? v : def;
    }
    if (mn > mx) {
        SInt32 t = mn; mn = mx; mx = t;
    }
    if (v < mn) v = mn;
    if (v > mx) v = mx;
    if (res > 1)
        v = mn + ((v - mn) + res / 2) / res * res;
    if (v > mx) v = mx;
    return v;
}

/* GET_INFO bits (4.1.2): D0 GET supported, D1 SET supported, D2 disabled by automatic mode, D3 autoupdate */
static int uvcc_settable(UInt8 info) { return (info & 3) == 3; }

#endif
