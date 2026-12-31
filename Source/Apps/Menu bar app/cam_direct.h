/* cam_direct.h - UVC5920G 1.4.0 Camera section, direct path, header-free (no SDK): any UVC camera on any OS
 * 10.4 - 26, i386 + x86_64, through IOUSBLib's IOUSBDeviceInterface reached by raw vtable slots.
 * Include after uvcctl.h. The pane's own CoreFoundation / IOKit declarations win: define CAMD_HAVE_DECLS before the
 * include to skip the ones below (they use the SDK's C types and calling conventions, so either set links the same).
 *
 * Slots (pointer-sized entries from the start of the vtable; IUNKNOWN_C_GUTS = _reserved, QueryInterface, AddRef,
 * Release; IOUSBDeviceInterface (IOUSBLib.h, unchanged since 10.0) follows): the same numbers tools/webcam/uvc-probe.py
 * has used on 10.6 - 10.11 since 19 Nov (DEV_GET_CONFDESC 21, DEV_REQUEST 26).
 *   1 QueryInterface  3 Release  8 USBDeviceOpen  9 USBDeviceClose  21 GetConfigurationDescriptorPtr  26 DeviceRequest
 * UUIDs: kIOUSBDeviceUserClientTypeID 9DC7B780-9EC0-11D4-A54F-000A27052861, kIOCFPlugInInterfaceID
 * C244E858-109C-11D4-91D4-0050E4C6426F, kIOUSBDeviceInterfaceID 5C8187D0-9EF3-11D4-8B45-000A27052861.
 * IOUSBDevRequest (USB.h, natural alignment): u8 bmRequestType, u8 bRequest, u16 wValue, u16 wIndex, u16 wLength,
 * void *pData (offset 8 on both archs), u32 wLenDone. QueryInterface takes the 16-byte CFUUIDBytes by value (two
 * integer registers on x86_64, 16 stack bytes on i386: a plain C struct of 16 bytes passes the same way).
 * Device found by its VideoControl interface (class 14, subclass 1): IOUSBHostInterface on 10.11+, IOUSBInterface before;
 * its parent is the device. IOUSBLib's device user client works on 10.11+ (IOUSBHostFamily keeps it).
 */
#ifndef CAM_DIRECT_H
#define CAM_DIRECT_H

#ifndef CAMD_HAVE_DECLS
typedef const void *CFTypeRef;
typedef const void *CFAllocatorRef;
typedef const void *CFUUIDRef;
typedef const void *CFStringRef;
typedef void *CFMutableDictionaryRef;
typedef unsigned int io_object_t;               /* mach_port_t: 32 bits on i386 and x86_64 */
extern CFUUIDRef CFUUIDGetConstantUUIDWithBytes(CFAllocatorRef, UInt8, UInt8, UInt8, UInt8, UInt8, UInt8, UInt8, UInt8,
                                                UInt8, UInt8, UInt8, UInt8, UInt8, UInt8, UInt8, UInt8);
extern CFStringRef CFStringCreateWithCString(CFAllocatorRef, const char *, UInt32);
extern CFTypeRef CFNumberCreate(CFAllocatorRef, long, const void *);
extern void CFDictionarySetValue(CFMutableDictionaryRef, const void *, const void *);
extern void CFRelease(CFTypeRef);
extern CFMutableDictionaryRef IOServiceMatching(const char *);
extern io_object_t IOServiceGetMatchingService(io_object_t, CFMutableDictionaryRef);   /* 10.0+: consumes the dict */
extern int IORegistryEntryGetParentEntry(io_object_t, const char *, io_object_t *);
extern int IOObjectRelease(io_object_t);
extern int IOCreatePlugInInterfaceForService(io_object_t, CFUUIDRef, CFUUIDRef, void ***, SInt32 *);
#endif

typedef struct { UInt8 b[16]; } CamdIID;        /* CFUUIDBytes */
typedef struct {                                /* IOUSBDevRequest */
    UInt8 bmRequestType, bRequest;
    UInt16 wValue, wIndex, wLength;
    void *pData;
    UInt32 wLenDone;
} CamdReq;

typedef long (*CamdQIFn)(void *self, CamdIID iid, void **out);
typedef UInt32 (*CamdRelFn)(void *self);
typedef int (*CamdOpenFn)(void *self);
typedef int (*CamdConfFn)(void *self, UInt8 index, void **desc);
typedef int (*CamdReqFn)(void *self, CamdReq *req);
enum { CAMD_QI = 1, CAMD_RELEASE = 3, CAMD_OPEN = 8, CAMD_CLOSE = 9, CAMD_CONFDESC = 21, CAMD_REQUEST = 26 };
#define CAMD_SLOT(obj, i) ((*(void ***)(obj))[i])  /* obj is the C ** interface pointer */
#define CAMD_NOT_OPEN ((int)0xE00002CD)          /* kIOReturnNotOpen */

typedef struct {
    void *dev;                                  /* IOUSBDeviceInterface ** (as void *), NULL when none */
    UvcCtlMap map;
} CamDirect;

/* the first device with a UVC VideoControl interface */
static io_object_t camdFind(void) {
    static const char *const cls[2] = {"IOUSBHostInterface", "IOUSBInterface"};
    SInt32 c14 = 14, c1 = 1;
    for (int k = 0; k < 2; k++) {
        CFMutableDictionaryRef m = IOServiceMatching(cls[k]);
        if (!m) continue;
        CFStringRef kc = CFStringCreateWithCString(0, "bInterfaceClass", 0x08000100);   /* kCFStringEncodingUTF8 */
        CFStringRef ks = CFStringCreateWithCString(0, "bInterfaceSubClass", 0x08000100);
        CFTypeRef n14 = CFNumberCreate(0, 3, &c14), n1 = CFNumberCreate(0, 3, &c1);     /* kCFNumberSInt32Type */
        if (kc && ks && n14 && n1) {
            CFDictionarySetValue(m, kc, n14);
            CFDictionarySetValue(m, ks, n1);
        }
        if (kc) CFRelease(kc);
        if (ks) CFRelease(ks);
        if (n14) CFRelease(n14);
        if (n1) CFRelease(n1);
        io_object_t intf = IOServiceGetMatchingService(0, m);   /* kIOMasterPortDefault; consumes m */
        if (!intf) continue;
        io_object_t parent = 0;
        IORegistryEntryGetParentEntry(intf, "IOService", &parent);
        IOObjectRelease(intf);
        if (parent) return parent;
    }
    return 0;
}

/* 1: a UVC camera with a VC interface was opened (d->map filled); 0: none */
static int camdOpen(CamDirect *d) {
    bzero(d, sizeof(*d));
    io_object_t svc = camdFind();
    if (!svc) return 0;
    CFUUIDRef type = CFUUIDGetConstantUUIDWithBytes(0, 0x9D, 0xC7, 0xB7, 0x80, 0x9E, 0xC0, 0x11, 0xD4, 0xA5, 0x4F, 0x00,
                                                    0x0A, 0x27, 0x05, 0x28, 0x61);
    CFUUIDRef plugIID = CFUUIDGetConstantUUIDWithBytes(0, 0xC2, 0x44, 0xE8, 0x58, 0x10, 0x9C, 0x11, 0xD4, 0x91, 0xD4, 0x00,
                                                       0x50, 0xE4, 0xC6, 0x42, 0x6F);
    static const CamdIID devIID = {{0x5C, 0x81, 0x87, 0xD0, 0x9E, 0xF3, 0x11, 0xD4, 0x8B, 0x45, 0x00, 0x0A, 0x27, 0x05,
                                    0x28, 0x61}};
    void **plug = 0;
    SInt32 score = 0;
    int kr = IOCreatePlugInInterfaceForService(svc, type, plugIID, (void ***)&plug, &score);
    IOObjectRelease(svc);
    if (kr || !plug) return 0;
    void *dev = 0;
    long hr = ((CamdQIFn)CAMD_SLOT(plug, CAMD_QI))(plug, devIID, &dev);
    ((CamdRelFn)CAMD_SLOT(plug, CAMD_RELEASE))(plug);
    if (hr || !dev) return 0;
    void *cd = 0;
    if (((CamdConfFn)CAMD_SLOT(dev, CAMD_CONFDESC))(dev, 0, &cd) || !cd ||
        uvcc_parse((const UInt8 *)cd, (unsigned)(((const UInt8 *)cd)[2] | ((const UInt8 *)cd)[3] << 8), &d->map) < 0) {
        ((CamdRelFn)CAMD_SLOT(dev, CAMD_RELEASE))(dev);
        return 0;
    }
    d->dev = dev;
    return 1;
}

static void camdClose(CamDirect *d) {
    if (d->dev) ((CamdRelFn)CAMD_SLOT(d->dev, CAMD_RELEASE))(d->dev);
    bzero(d, sizeof(*d));
}

/* one class request to the VC interface for control i (uvcctl.h index); the device is opened only if the system
   refuses the request without it, and closed again at once (a running capture app keeps its own session) */
static int camdReq(CamDirect *d, int i, UInt8 rq, UInt8 *b, UInt16 len) {
    if (!d->dev) return CAMD_NOT_OPEN;
    CamdReq r;
    r.bmRequestType = (rq & 0x80) ? 0xA1 : 0x21;
    r.bRequest = rq;
    r.wValue = uvcc_wvalue(i);
    r.wIndex = uvcc_windex(&d->map, i);
    r.wLength = len;
    r.pData = b;
    r.wLenDone = 0;
    int e = ((CamdReqFn)CAMD_SLOT(d->dev, CAMD_REQUEST))(d->dev, &r);
    if (e == CAMD_NOT_OPEN && ((CamdOpenFn)CAMD_SLOT(d->dev, CAMD_OPEN))(d->dev) == 0) {
        e = ((CamdReqFn)CAMD_SLOT(d->dev, CAMD_REQUEST))(d->dev, &r);
        ((CamdOpenFn)CAMD_SLOT(d->dev, CAMD_CLOSE))(d->dev);
    }
    return e;
}

/* GET_INFO (0x86, 1 byte) / GET_CUR 0x81 / MIN 0x82 / MAX 0x83 / RES 0x84 / DEF 0x87; 0 = success */
static int camdGet(CamDirect *d, int i, UInt8 rq, SInt32 *v) {
    UInt8 b[4] = {0, 0, 0, 0};
    int e = camdReq(d, i, rq, b, rq == 0x86 ? 1 : kUvcCtl[i].size);
    if (!e) *v = rq == 0x86 ? b[0] : uvcc_get(i, b);
    return e;
}

/* SET_CUR, clamped to the camera's own MIN / MAX / RES (AE mode: to its GET_RES bitmap) */
static int camdSet(CamDirect *d, const char *key, SInt32 v) {
    int i = uvcc_find(key);
    if (i < 0) return -1;
    SInt32 mn = 0, mx = 0, res = 1, def = 0;
    int mode = kUvcCtl[i].where == UVC_CT && kUvcCtl[i].sel == 0x02;
    if (!mode && (camdGet(d, i, 0x82, &mn) || camdGet(d, i, 0x83, &mx))) return -1;
    camdGet(d, i, 0x84, &res);
    camdGet(d, i, 0x87, &def);
    UInt8 b[4] = {0, 0, 0, 0};
    uvcc_put(i, uvcc_clamp(i, v, mn, mx, res, def), b);
    return camdReq(d, i, 0x01, b, kUvcCtl[i].size);
}

#endif
