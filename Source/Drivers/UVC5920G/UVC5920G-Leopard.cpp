/*
 * UVC5920G-Leopard 1.3.4 (4 Dec 2026) - Mac OS X 10.5 (Darwin 9, i386 kernel) twin of UVC5920G 1.3.4, prime only.
 * Acer Aspire 5920G Crystal Eye webcam (Suyin / Sonix 064e:a101, 064e:a103), UVC 1.0, YUY2.
 *
 * What it does: once per camera device object (at boot and after every wake, when the camera comes back as a new
 * IOUSBDevice), it looks every 2 s for up to 30 s until Apple's composite driver has configured the camera and no
 * application has a video interface open; then it leaves a usable COMMIT another client set (an application, the
 * uvc-autokick agent's boot prime) and otherwise sends PROBE SET_CUR / GET_CUR and COMMIT SET_CUR and reads COMMIT
 * back (format 1, frame 1 = 640x480, 666666 = 15 fps, dwMaxVideoFrameSize of frame 1, dwMaxPayloadTransferSize of VS
 * alt setting 6). It never edits a descriptor and hooks nothing. One short-lived kernel thread per camera attach
 * (IOSleep only); no timer, no power assertion, no user activity.
 *
 * Why (hypothesis, see REPORT.md): the camera powers up with a COMMIT state Apple's VDC cannot use (frame 1, interval
 * 1000000, bmHint 0x0100, dwMaxVideoFrameSize 0, dwMaxPayloadTransferSize 0: every uvc-autokick log, 10.9 and 10.11),
 * and the known Leopard / Snow Leopard fixes for this camera family all re-negotiate it from a second client (iChat
 * started while Photo Booth is open, CamTwist "Force camera resolution", the netkas CrystalEye primer).
 *
 * 10.5 has no OSKextRetainKextWithLoadTag, so instead of declining the camera in probe() (x86_64 build) this is one
 * resident IOService on IOResources that watches IOUSBDevice publication (IOService::addNotification, 10.5 KPI).
 * Built with build-leo-abi105.sh (10.5 i386 C++ kext ABI, gate105 against the xnu-1228.9.59 KPI lists).
 * Boot-args: uvc5920g=off or uvc5920g-prime=0: nothing at all. ioreg: "uvc5920g" and "uvc5920g-prime" on the camera.
 */
#include <IOKit/IOService.h>
#include <IOKit/IOLib.h>
#include <libkern/c++/OSNumber.h>
#include <pexpert/pexpert.h>

extern "C" {
/* IOUSBFamily (10.5 3.x: IOUSBDevice.h declares the timeout DeviceRequest; i386: UInt32 = unsigned long, 'm') */
void *_ZN11IOUSBDevice30GetFullConfigurationDescriptorEh(IOService *self, UInt8 index);
struct IOUSBCompletion;
struct IOUSBDevRequest { UInt8 bmRequestType; UInt8 bRequest; UInt16 wValue; UInt16 wIndex; UInt16 wLength; void *pData;
                         UInt32 wLenDone; };
IOReturn _ZN11IOUSBDevice13DeviceRequestEP15IOUSBDevRequestmmP15IOUSBCompletion(IOService *, IOUSBDevRequest *, UInt32,
                                                                               UInt32, IOUSBCompletion *);
extern const OSMetaClass *_ZN11IOUSBDevice9metaClassE;
kern_return_t kernel_thread_start(thread_continue_t continuation, void *parameter, thread_t *new_thread);
void thread_deallocate(thread_t thread);
}

#define UVC_VER "1.3.4 (10.5)"
#include "../src/uvcpatch.h"

class UVC5920GLeo : public IOService {
    OSDeclareDefaultStructors(UVC5920GLeo)
    IONotifier *note;
    static bool published(void *target, void *ref, IOService *dev);
public:
    virtual bool start(IOService *provider);
    virtual void stop(IOService *provider);
};
OSDefineMetaClassAndStructors(UVC5920GLeo, IOService)
#define super IOService

struct PrimeJob { IOService *dev; OSObject *owner; UvcPrime p; char res[160]; };   /* owner: unload guard */

/* anything but Apple's composite driver has the camera or a video interface open; *configured: video interfaces exist */
static bool camBusy(IOService *dev, bool *configured) {
    *configured = false;
    bool busy = false;
    OSIterator *it = dev->getChildIterator(gIOServicePlane);
    if (!it)
        return true;
    while (OSObject *o = it->getNextObject()) {
        IOService *c = OSDynamicCast(IOService, o);
        if (!c)
            continue;
        OSNumber *cls = OSDynamicCast(OSNumber, c->getProperty("bInterfaceClass"));
        if (cls && cls->unsigned32BitValue() == 0x0E) {
            *configured = true;
            if (c->isOpen())
                busy = true;
        } else if (dev->isOpen(c) && strcmp(c->getMetaClass()->getClassName(), "IOUSBCompositeDriver")) {
            busy = true;
        }
    }
    it->release();
    return busy;
}

static IOReturn primeReq(IOService *dev, UInt8 rt, UInt8 rq, UInt16 v, UInt16 ix, UInt8 *buf, UInt16 len) {
    if (dev->isInactive())
        return kIOReturnNotAttached;
    IOUSBDevRequest r = {rt, rq, v, ix, len, buf, 0};  /* through the device's own gate and pipe zero */
    return _ZN11IOUSBDevice13DeviceRequestEP15IOUSBDevRequestmmP15IOUSBCompletion(dev, &r, 1000, 1000, 0);
}

/* the COMMIT the camera holds now; true and res set when it is usable (uvc_commit_valid) */
static bool commitOk(IOService *d, const UvcPrime &p, char *res, unsigned rn, const char *who) {
    UInt8 cur[34];
    bzero(cur, sizeof(cur));
    if (primeReq(d, 0xA1, 0x81, 0x0200, p.vsIf, cur, p.len) != kIOReturnSuccess ||
        !uvc_commit_valid(cur, p.len, 0, 0))
        return false;
    snprintf(res, rn, "%s: format 1 frame %u interval %u, frame size %u, payload %u bytes", who, cur[3],
             (unsigned)rd32(cur + 4), (unsigned)rd32(cur + 18), (unsigned)rd32(cur + 22));
    return true;
}

/* one PROBE / COMMIT round; true when the camera ends it holding a usable COMMIT. An application opening the camera
   meanwhile makes it give up this round: the caller looks again 2 s later. */
static bool primeRun(PrimeJob *j) {
    IOService *d = j->dev;
    UvcPrime &p = j->p;
    UInt8 got[34], *commit = p.data;
    IOReturn e = primeReq(d, 0x21, 0x01, 0x0100, p.vsIf, p.data, p.len);
    if (e != kIOReturnSuccess) {
        snprintf(j->res, sizeof(j->res), "not done: PROBE SET_CUR failed (0x%x)", e);
        return false;
    }
    bzero(got, sizeof(got));
    e = primeReq(d, 0xA1, 0x81, 0x0100, p.vsIf, got, p.len);
    if (e == kIOReturnSuccess && got[2] == 1 && got[3] == 1)
        commit = got;                            /* what the camera agreed to (UVC: COMMIT the negotiated PROBE) */
    bool cfg;
    if (camBusy(d, &cfg)) {
        snprintf(j->res, sizeof(j->res), "not done: an application opened the camera during the prime");
        return false;
    }
    IOReturn c = primeReq(d, 0x21, 0x01, 0x0200, p.vsIf, commit, p.len);
    if (c != kIOReturnSuccess) {
        snprintf(j->res, sizeof(j->res), "not done: COMMIT SET_CUR failed (0x%x)", c);
        return false;
    }
    if (!commitOk(d, p, j->res, sizeof(j->res), e != kIOReturnSuccess ? "committed (PROBE read back failed)" :
                  commit == got ? "committed" : "committed (own values: PROBE read back another frame)")) {
        snprintf(j->res, sizeof(j->res), "not done: COMMIT read back unusable after SET_CUR");
        return false;
    }
    return true;
}

/* up to 30 s after the attach, every 2 s, until the camera ends idle with a usable COMMIT: wait while the
   composite driver has not configured it or an application has a video interface open (its own negotiation stands);
   leave a usable COMMIT another client set (the uvc-autokick agent's boot prime, an application that has closed);
   otherwise prime. One thread per attach, IOSleep only: no timer, no power assertion, no user activity. */
static void primeThread(void *arg, wait_result_t) {
    PrimeJob *j = (PrimeJob *)arg;
    snprintf(j->res, sizeof(j->res), "not done: camera not configured within 30 s");
    for (int t = 0; t < 15; t++) {
        IOSleep(2000);
        bool cfg;
        if (j->dev->isInactive()) {
            snprintf(j->res, sizeof(j->res), "not done: camera went away");
            break;
        }
        if (camBusy(j->dev, &cfg)) {
            snprintf(j->res, sizeof(j->res), "not done: an application kept the camera open for 30 s (its own "
                     "negotiation stands)");
            continue;
        }
        if (!cfg)
            continue;
        if (commitOk(j->dev, j->p, j->res, sizeof(j->res), "left as found (set by another client)"))
            break;
        if (primeRun(j))
            break;
    }
    IOLog("UVC5920G " UVC_VER ": PROBE / COMMIT prime %s\n", j->res);
    if (!j->dev->isInactive())
        j->dev->setProperty("uvc5920g-prime", j->res);
    j->dev->release();
    OSObject *owner = j->owner;
    IOFree(j, sizeof(PrimeJob));
    owner->release();                            /* last: while it is retained the kext cannot unload */
}


bool UVC5920GLeo::published(void *target, void *ref, IOService *dev) {
    if (!dev || !dev->metaCast(_ZN11IOUSBDevice9metaClassE))
        return true;
    OSNumber *v = OSDynamicCast(OSNumber, dev->getProperty("idVendor"));
    OSNumber *p = OSDynamicCast(OSNumber, dev->getProperty("idProduct"));
    if (!v || !p || v->unsigned32BitValue() != 0x064e ||
        (p->unsigned32BitValue() != 0xa101 && p->unsigned32BitValue() != 0xa103))
        return true;
    if (dev->getProperty("uvc5920g"))                                /* this device object is done already */
        return true;
    const char *ps = "prime: no memory";
    UInt8 *cd = (UInt8 *)_ZN11IOUSBDevice30GetFullConfigurationDescriptorEh(dev, 0);
    if (!cd || cd[1] != 2 || rd16(cd + 2) < 9 || rd16(cd + 2) > 4096) {
        ps = "no configuration descriptor from the camera";
    } else if (PrimeJob *j = (PrimeJob *)IOMalloc(sizeof(PrimeJob))) {
        bzero(j, sizeof(PrimeJob));
        const char *why = uvc_prime_build(cd, rd16(cd + 2), &j->p);
        thread_t th;
        if (why) {
            ps = why;
            IOFree(j, sizeof(PrimeJob));
        } else {
            j->dev = dev;
            dev->retain();
            j->owner = (OSObject *)target;       /* the UVC5920GLeo instance: a live instance blocks the unload */
            j->owner->retain();
            if (kernel_thread_start((thread_continue_t)primeThread, j, &th) != KERN_SUCCESS) {
                dev->release();
                j->owner->release();
                IOFree(j, sizeof(PrimeJob));
                ps = "prime: no thread";
            } else {
                thread_deallocate(th);
                ps = "prime scheduled";
            }
        }
    }
    char prop[160];
    snprintf(prop, sizeof(prop), "10.5: descriptors not edited, no hook; %s", ps);
    dev->setProperty("uvc5920g", prop);
    IOLog("UVC5920G " UVC_VER ": camera %s\n", prop);
    return true;
}

bool UVC5920GLeo::start(IOService *provider) {
    char mode[16] = "";
    int prime = 1;
    note = 0;
    PE_parse_boot_argn("uvc5920g", mode, sizeof(mode));
    PE_parse_boot_argn("uvc5920g-prime", &prime, sizeof(prime));
    if (!strcmp(mode, "off") || !prime) {
        IOLog("UVC5920G " UVC_VER ": off (%s)\n", prime ? "uvc5920g=off" : "uvc5920g-prime=0");
        return false;
    }
    if (!super::start(provider))
        return false;
    OSDictionary *m = serviceMatching("IOUSBDevice");
    if (!m)
        return false;
    note = addNotification(gIOPublishNotification, m, &UVC5920GLeo::published, this, 0, 0);   /* consumes m */
    if (!note) {
        IOLog("UVC5920G " UVC_VER ": no IOUSBDevice notification\n");
        return false;
    }
    IOLog("UVC5920G " UVC_VER ": watching for the Crystal Eye camera (prime only)\n");
    return true;
}

void UVC5920GLeo::stop(IOService *provider) {
    if (note) {
        note->remove();
        note = 0;
    }
    super::stop(provider);
}
