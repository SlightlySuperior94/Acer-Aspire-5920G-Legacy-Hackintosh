/*
 * UVC5920G 1.3.4 (4 Dec 2026; first release 1.0.0, 21 Nov 2026) - Acer Aspire 5920G Crystal Eye webcam (Suyin / Sonix
 * 064e:a101, 064e:a103), UVC 1.0, YUY2 640x480 / 352x288 / 320x240 / 176x144 / 160x120. Mac OS X 10.6 - 10.10
 * (IOUSBFamily 4.x - 720.x; 10.11's IOUSBHostFamily has no IOUSBDevice of this kind).
 *
 * 1.3.4 (4 Dec): default mode by OS when no uvc5920g= boot-arg is given:
 *   Darwin 10 - 13 (10.6 - 10.9): "stock" - the camera's descriptors are not edited - with the rate cap at 15 fps
 *     (below) and the PROBE / COMMIT prime. 10.9.5 Photo Booth 6.0 threw "The activeFormat passed is not supported by the device" (AVFoundation
 *     -[AVCaptureDALDevice setActiveFormat:]) on every edit that removed 640x480 at 30 fps (1.0.x cif 21 / 23 Nov,
 *     1.2.0 and 1.3.1 vga15 3 Dec) and never on the camera's own list (19 Nov: no crash, black). The 10.5 / 10.6
 *     workarounds that make Photo Booth show 640x480 (CamTwist "Force camera resolution", iChat started while Photo
 *     Booth is open, the netkas CrystalEye primer) all re-negotiate the stock camera; none edits a descriptor.
 *   Darwin 14 (10.10): vga15 in place, as 1.3.3 (reported working at High / Maximum).
 *   uvc5920g=vga15 / vga30 / cif / qvga / off and uvc5920g-layout still override; uvc5920g=stock forces it on 10.10.
 * Rate cap, uvc5920g-cap=15|10|7|5 (fps; default 15 with stock on 10.6 - 10.9, 0 turns it off): arms the pipe-zero
 * hook (as uvc5920g-watch=1) and holds the rate
 * the camera streams 640x480 at to that cap, while every PROBE / COMMIT reply reads back the rate the application set
 * (uvc_cap_out / uvc_cap_in, uvcpatch.h). This is for 10.9: Photo Booth needs 640x480 at 30 fps listed, and 640x480 at
 * 30 fps on alt 6 has never shown a picture there, while 640x480 at 15 fps works on 10.10. Where the hook cannot be
 * armed (another IOUSBPipe layout, uvc5920g-hook=0) nothing is hooked and the camera is stock + prime.
 * Prime (1.3.4): up to 30 s after each attach it waits until the camera is configured and idle, leaves a usable COMMIT
 * another client set (an application, the uvc-autokick agent's boot prime) and otherwise primes, giving up a round
 * when another client negotiates meanwhile; it no longer skips because another client spoke first.
 * Counters: property "uvc5920g-hook". Where the hook is armed, the first 40 PROBE / COMMIT SET_CUR and SET_INTERFACE
 * requests to the camera after each attach are logged ("UVC5920G 1.3.4: trace ..."), so one session shows what VDC
 * negotiates and when it starts the stream.
 *
 * Owner, 21 Nov 04:17: "work on getting photobooth to receive the medium stream". On 10.9.5 the 640x480 stream never
 * shows a picture (committed at 30 fps on alt 6, 18.4 MB/s; 19 Nov uvc-autokick logs) while the smaller sizes play
 * (QuickTime "Medium" = 320x240). Photo Booth and FaceTime always ask for the largest frame the camera lists.
 *
 * It matches the camera's IOUSBDevice ahead of the USB composite driver, edits the device's cached configuration
 * descriptor (IOUSBDevice::GetFullConfigurationDescriptor - the copy IOUSBLib's GetConfigurationDescriptorPtr hands to
 * every application and VDC / VDCAssistant) in place, then declines the device (probe returns NULL), so Apple's drivers
 * attach as always. The camera is not touched.
 *   uvc5920g=vga15 (10.10)   640x480 stays, limited to 15 fps (9.2 MB/s); nothing renumbered, no hook: a pure
 *                  descriptor edit, every request passes untouched. Darwin 13+ (10.9 / 10.10): rates rewritten in
 *                  place (1.1.0 bytes); Darwin 10 - 12 (10.6 - 10.8): faster rates cut out (1.2.0 bytes)
 *   uvc5920g=vga30 (opt-in, 1.3.0) every size and rate stays listed (640x480 at 30 fps included, which has never
 *                  shown a picture); the 640x480 default rate is 15 fps; nothing cut or renumbered, no translation
 *   uvc5920g=cif   640x480 hidden: the largest size is 352x288
 *   uvc5920g=qvga  640x480 and 352x288 hidden: the largest size is 320x240 (the size QuickTime's Medium played)
 *   uvc5920g=off   nothing is changed
 *
 * 1.1.0 (on request): 1.0.1's cif / qvga left the frame indices 2 - 5, and
 * Photo Booth 10.9.5 quit at open (06:04, and 06:29 on 1.0.1 cif): "The activeFormat passed is not supported by the
 * device" - VDC numbers the frames by position (UVC 1.0: 1..bNumFrameDescriptors). 1.1 numbers the frames left 1..n
 * and translates bFrameIndex in the video PROBE / COMMIT control requests between the applications' numbers and the
 * camera's (SET_CUR out; GET_CUR / MIN / MAX / DEF in; a frame the applications do not see - the camera powers up on
 * frame 1, 640x480 - reads as their default frame, so no "activeFormat not supported" either).
 *   Where: every control request to the camera ends in its pipe zero, IOUSBPipe::ControlRequest(request, noDataTimeout,
 *   completionTimeout, completion) - the IOUSBRequest and IOUSBDevRequestDesc forms (IOUSBDevice::DeviceRequest and
 *   IOUSBInterfaceUserClient(V2)::ControlRequestIn/Out both call it; the 2-argument forms tail-call these through the
 *   vtable: slots 56 / 57 on IOUSBFamily 4.2.4 (10.6.8), 5.1.0 (10.7.5), 635.4.0 (10.8.5), 686.4.1 (10.9.5), 720.4.4
 *   (10.10.5), disassembled). The pipe-zero class's two vtable entries point to this kext, which handles requests to
 *   the camera's current pipe zero (IOUSBDevice::GetPipeZero, so a device reset, which makes a new pipe zero, keeps it)
 *   and forwards everything else unchanged. Hooked only when the slots hold IOUSBPipe's own functions (checked against
 *   the linked symbols), only in cif / qvga (opt-in), and the kext then stays loaded
 *   (OSKextRetainKextWithLoadTag). Off: uvc5920g-hook=0. Counters: property "uvc5920g-hook" on the camera.
 * 1.3.3 (3 Dec): once per attach (the first device object and each one after a wake), a kernel thread (probe never
 * waits) primes the camera with PROBE SET_CUR / GET_CUR and COMMIT SET_CUR: format 1, frame 1 (640x480),
 * dwFrameInterval 666666 (15 fps), dwMaxPayloadTransferSize from the VS alt setting 6 endpoint. It runs 2 s after
 * probe (up to 5 tries, 2 s apart, until Apple's composite driver has configured the camera), only in the modes that
 * renumber nothing (vga15, vga30), only if no application has the camera's video interfaces or the device open (and,
 * where the hook is armed, none has sent a request yet), and not at all with uvc5920g-prime=0. Result: IOLog line and
 * property "uvc5920g-prime". Where the hook is armed (cif / qvga, or uvc5920g-watch=1 in vga15 / vga30, which arms
 * it pass-through only), the first application GET_CUR or SET_CUR to the camera is logged once per attach. The
 * default vga15 arms no hook (1.3.2 rule), so there that line needs uvc5920g-watch=1. No polling beyond those
 * five tries, no power assertion, no user activity. All version strings come from MODULE_VERSION (build.sh).
 * 1.3.2 (3 Dec, owner): 10.8.5's camera app spins forever on 1.3.1 (1.2.0 worked), 10.9.5 Photo Booth still quits
 * with "activeFormat ... not supported", and the hook must not run in the default mode. The 1.3.1 rate hold is
 * removed: it rewrote SET_CUR PROBE / COMMIT dwFrameInterval under the application and every GET_* reply, so a host
 * that probes a rate and reads it back (VDC's PROBE loop) got another rate than it set and probed again, for ever;
 * the 640x480 descriptors were the same as 1.2.0's, so the hook was the only change 10.8 saw. vga15 arms no hook.
 * (Probable, not proven: 1.3.1 held only a rate outside the listed range, so the loop needs VDC to ask 640x480
 * faster than 15 fps on 10.8, which no 10.8 log shows; 1.3.1 also re-edited the camera after a wake, 1.2.0 did not.)
 * 10.9 (inferred, weakly): the 1.2.0 and 1.3.1 vga15 crashes both cut bytes and shrank bLength and the wTotalLengths;
 * 1.1.0's vga15 (no crash report, 25 - 27 Nov, a handful of edited sessions from unknown applications) moved nothing.
 * On Darwin 13+ vga15 is that in-place edit again; 10.6 - 10.8 keep the 1.2.0 cut. uvc5920g-layout=inplace|cut
 * overrides that choice on any OS, so one session can compare the two without a rebuild.
 * After the edit the kext keeps itself loaded (OSKextRetainKextWithLoadTag, once; no hook, timer or power assertion):
 * up to 1.3.1 an unhooked kext unloaded about a minute after boot, and after a wake the camera came back as a new
 * IOUSBDevice with stock descriptors (kextd: "Kext id as.acer5920g.UVC5920G not found; removing personalities",
 * 10.9 system.log, 25 - 27 Nov), so every session after a sleep ran unedited. Kept loaded, it edits that one too.
 * 1.3.1 (rate hold removed again in 1.3.2; 3 Dec; Photo Booth 10.9.5 "activeFormat ... not supported" again, 3 Dec 00:07, on 1.2.0 vga15): the
 * descriptors were not the only thing the applications read. 26 Nov 17:07 (1.1.0 vga15, whose list had no 30 fps)
 * 640x480 was still committed at 333333 on alt 6 three times, and the camera answers GET_CUR / MIN / MAX / DEF with
 * whatever was last set; VDC takes the camera's current setting as the active format (21 Nov 05:40 note), so a rate
 * the list does not have came back as an active format no listed one matches. In vga15 the PROBE / COMMIT hook now
 * also holds dwFrameInterval to the range each listed frame has (uvc_clamp_iv): a SET_CUR asking 640x480 faster than
 * 15 fps goes to the camera at 666666 (the application's buffer is put back), and every GET_* reply reads back a
 * listed rate. So the camera commits and streams only frame sizes and rates the applications were shown, with no
 * re-commit under the application (what the auto-kick agent's variant E did, 19 Nov: the stream still closed after
 * 4 s). It arms the hook in the default mode for the first time (it stays loaded); uvc5920g-hook=0 gives 1.2.0.
 * 1.3.0 (3 Dec): adds uvc5920g=vga30; the default stays vga15. The four "activeFormat ... not supported" crashes
 * (21 Nov 06:07, 06:29, 06:29; 23 Nov 00:40, all 10.9.5) fall on days when the EFI carried 1.0.x cif, whose frames
 * were numbered 2 - 5 (10.9.5's own kernel log for those days is gone; 10.6.8's kernel.log shows 1.0.x cif from the
 * same EFI); no crash report exists for vga15 (1.1.0, 25 - 27 Nov). So the 1.2.0 cut answers a cause the logs do
 * not show, but it is kept: 15, 10, ... fps is a valid list. vga30 lists 640x480 at 30 fps again, as the camera lists
 * it, and only moves its dwDefaultFrameInterval to 666666. It is not the default because 640x480 at 30 fps has never
 * shown a picture (104 commits on alt 6 across the auto-kick logs), and with the auto-kick agent's variant E (the one install-all-extras
 * installs) a 30 fps commit is re-committed at 15 fps under the application, which is the 19 Nov setup that still
 * failed. (The camera's GET_DEF is no evidence of its default: it answers GET_MIN / MAX / DEF with GET_CUR.)
 * 1.2.0 (2 Dec; Photo Booth "activeFormat ... not supported" on 21 and 27 Nov in the default vga15): uvcpatch.h no longer
 * rewrites the faster 640x480 intervals to 666666 (the list read 15, 15, 15, 10 ... fps: one rate three times) but cuts
 * them out of the frame descriptor, shrinking bLength and both wTotalLengths; 15 fps stays first.
 * 1.0.1: probe() declines every device, so the kernel unloads an unhooked UVC5920G about a minute after it loads; built
 * with -fno-register-global-dtors-with-atexit the metaclass destructor sits in __mod_term_func and the class leaves the
 * dictionary with the kext (1.0.0 left it registered: system_profiler / ioreg panic, 21 Nov 06:07 / 06:22 photos).
 */
#include <IOKit/IOService.h>
#include <IOKit/IOLib.h>
#include <IOKit/IOMemoryDescriptor.h>
#include <libkern/c++/OSNumber.h>
#include <libkern/OSKextLib.h>
#include <libkern/OSAtomic.h>
#include <pexpert/pexpert.h>
#include <mach/kmod.h>

/* IOUSBFamily USB.h (stable since 10.0): the request blocks and the completion */
typedef void (*IOUSBCompletionAction)(void *target, void *parameter, IOReturn status, UInt32 bufferSizeRemaining);
struct IOUSBCompletion { void *target; IOUSBCompletionAction action; void *parameter; };
struct IOUSBDevRequest { UInt8 bmRequestType; UInt8 bRequest; UInt16 wValue; UInt16 wIndex; UInt16 wLength; void *pData;
                         UInt32 wLenDone; };
struct IOUSBDevRequestDesc { UInt8 bmRequestType; UInt8 bRequest; UInt16 wValue; UInt16 wIndex; UInt16 wLength;
                             IOMemoryDescriptor *pData; UInt32 wLenDone; };
typedef IOReturn (*CRReqFn)(void *pipe, IOUSBDevRequest *req, UInt32 noData, UInt32 completion, IOUSBCompletion *c);
typedef IOReturn (*CRDescFn)(void *pipe, IOUSBDevRequestDesc *req, UInt32 noData, UInt32 completion, IOUSBCompletion *c);

extern "C" {
/* IOUSBFamily 1.8 compatible (10.6 4.x - 10.10 720.x), called as plain functions (this first) */
void *_ZN11IOUSBDevice30GetFullConfigurationDescriptorEh(IOService *self, UInt8 index);
void *_ZN11IOUSBDevice11GetPipeZeroEv(IOService *self);
IOReturn _ZN11IOUSBDevice13DeviceRequestEP15IOUSBDevRequestjjP15IOUSBCompletion(IOService *self, IOUSBDevRequest *,
                                                                               UInt32, UInt32, IOUSBCompletion *);
IOReturn _ZN9IOUSBPipe14ControlRequestEP15IOUSBDevRequestjjP15IOUSBCompletion(void *, IOUSBDevRequest *, UInt32, UInt32,
                                                                                 IOUSBCompletion *);
IOReturn _ZN9IOUSBPipe14ControlRequestEP19IOUSBDevRequestDescjjP15IOUSBCompletion(void *, IOUSBDevRequestDesc *, UInt32,
                                                                                     UInt32, IOUSBCompletion *);
extern const OSMetaClass *_ZN11IOUSBDevice9metaClassE;
extern kmod_info_t kmod_info;
int strcmp(const char *, const char *);
size_t strlen(const char *);
size_t strlcpy(char *, const char *, size_t);
void *memmove(void *, const void *, size_t);
void *memcpy(void *, const void *, size_t);
int memcmp(const void *, const void *, size_t);
void bzero(void *, size_t);
extern const int version_major;                  /* Darwin major: 10 = 10.6 ... 14 = 10.10 */
kern_return_t kernel_thread_start(thread_continue_t continuation, void *parameter, thread_t *new_thread);
void thread_deallocate(thread_t thread);
thread_t current_thread(void);
}
#define UVC_STR2(x) #x
#define UVC_STR(x) UVC_STR2(x)
#define UVC_VER UVC_STR(MODULE_VERSION)

class UVC5920G : public IOService {
    OSDeclareDefaultStructors(UVC5920G)
public:
    virtual IOService *probe(IOService *provider, SInt32 *score) override;
};
OSDefineMetaClassAndStructors(UVC5920G, IOService)

#include "uvcpatch.h"

enum { SLOT_DESC = 56, SLOT_REQ = 57 };          /* 0x1c0 / 0x1c8: IOUSBFamily 4.2.4 - 720.4.4 (see the header) */
static UvcMap gMap;                              /* written before the hook is armed, read-only afterwards */
static CRReqFn gOrigReq;
static CRDescFn gOrigDesc;
static void **gVtbl;
static IOService *gDev[4];                       /* the camera's IOUSBDevice objects (retained; [0] newest) */
static bool gKept;                               /* the kext retained itself after the first edit */
static volatile SInt32 gOut, gIn, gPass;         /* translated SET_CUR, translated GET_*, camera requests passed */
static volatile UInt32 gSeen[4];                 /* 1.3.3: gDev[i]'s first application GET_CUR / SET_CUR was logged */
static volatile SInt32 gTrace[4];                /* 1.3.4: trace lines logged for gDev[i] (at most kTraceMax) */
static volatile SInt32 gNeg[4];                  /* 1.3.4: SET_CUR PROBE / COMMIT another client sent to gDev[i] */
static UvcCapState gCap;                         /* 1.3.4: the rate the application set, per selector (cap only) */
static IOLock *gArmLock;                         /* 1.3.4: serializes probe's hook section (arm, gMap, gDev) */
enum { kTraceMax = 40 };

/* 1.3.3: log the first class GET_CUR / SET_CUR an application sends to the camera, once per device object */
static void noteFirst(void *pipe, UInt8 rt, UInt8 rq, UInt16 v, UInt16 ix, UInt16 len, const UInt8 *out) {
    if (!((rt == 0x21 && rq == 0x01) || (rt == 0xA1 && rq == 0x81) || (rt == 0x01 && rq == 0x0B)))
        return;
    for (int i = 0; i < 4; i++) {
        IOService *d = gDev[i];
        if (!d || _ZN11IOUSBDevice11GetPipeZeroEv(d) != pipe)
            continue;
        /* 1.3.4 trace: SET_CUR PROBE / COMMIT (values as the application sent them) and SET_INTERFACE */
        bool pc = rt == 0x21 && rq == 0x01 && ((v >> 8) == 1 || (v >> 8) == 2) && !(v & 0xFF);
        bool si = rt == 0x01 && rq == 0x0B;
        if (pc)
            OSIncrementAtomic(&gNeg[i]);
        if ((pc || si) && gTrace[i] < kTraceMax && OSIncrementAtomic(&gTrace[i]) < kTraceMax) {
            if (si)
                IOLog("UVC5920G " UVC_VER ": trace %d: SET_INTERFACE interface %u alt %u\n", (int)gTrace[i], ix & 0xFF, v);
            else if (out && len >= 26)
                IOLog("UVC5920G " UVC_VER ": trace %d: SET_CUR %s hint 0x%04x format %u frame %u interval %u frameSize %u "
                      "payload %u (%u bytes)\n", (int)gTrace[i], (v >> 8) == 1 ? "PROBE" : "COMMIT", out[0] | (out[1] << 8),
                      out[2], out[3], out[4] | (out[5] << 8) | (out[6] << 16) | ((UInt32)out[7] << 24),
                      out[18] | (out[19] << 8) | (out[20] << 16) | ((UInt32)out[21] << 24),
                      out[22] | (out[23] << 8) | (out[24] << 16) | ((UInt32)out[25] << 24), len);
            else
                IOLog("UVC5920G " UVC_VER ": trace %d: SET_CUR %s, %u bytes\n", (int)gTrace[i],
                      (v >> 8) == 1 ? "PROBE" : "COMMIT", len);
        }
        if (!((rt == 0x21 && rq == 0x01) || (rt == 0xA1 && rq == 0x81)))
            return;
        if (gSeen[i] || !OSCompareAndSwap(0, 1, &gSeen[i]))
            return;
        if (out && rq == 0x01 && len >= 8 && ((v >> 8) == 1 || (v >> 8) == 2))   /* SET_CUR PROBE / COMMIT */
            IOLog("UVC5920G " UVC_VER ": first application request: SET_CUR selector %u wIndex 0x%04x, %u bytes "
                  "(format %u, frame %u, interval %u)\n", v >> 8, ix, len, out[2], out[3],
                  out[4] | (out[5] << 8) | (out[6] << 16) | ((UInt32)out[7] << 24));
        else
            IOLog("UVC5920G " UVC_VER ": first application request: %s selector %u wIndex 0x%04x, %u bytes\n",
                  rq == 0x01 ? "SET_CUR" : "GET_CUR", v >> 8, ix, len);
        return;
    }
}

static bool camPipe(void *pipe) {
    for (int i = 0; i < 4; i++) {
        IOService *d = gDev[i];
        if (d && _ZN11IOUSBDevice11GetPipeZeroEv(d) == pipe)
            return true;
    }
    return false;
}

/* the one write into IOUSBFamily: one aligned 8-byte store, CR0.WP off on this CPU with interrupts off around it */
static void storeSlot(void **slot, void *fn) {
    unsigned long fl, cr0;
    __asm__ volatile("pushfq; popq %0; cli" : "=r"(fl) : : "memory");
    __asm__ volatile("movq %%cr0, %0" : "=r"(cr0));
    __asm__ volatile("movq %0, %%cr0" : : "r"(cr0 & ~(1UL << 16)) : "memory");
    __atomic_store_n(slot, fn, __ATOMIC_SEQ_CST);
    __asm__ volatile("movq %0, %%cr0" : : "r"(cr0) : "memory");
    if (fl & 0x200)
        __asm__ volatile("sti" : : : "memory");
}

/* an asynchronous translated request: the caller's completion, and what to do before calling it. Two references, the
   submit's and the completion's (a completion can run before the submit returns); the last one frees it. A SET_CUR is
   sent as q with our own copy in data: the caller's buffer is never written. */
struct Ctx {
    IOUSBCompletion orig;
    volatile SInt32 refs;
    int kind;                                    /* UVC_OUT: copy wLenDone back; UVC_IN: translate the reply */
    UInt8 bRequest;
    UInt8 cs;                                    /* 1.3.4: control selector (1 PROBE, 2 COMMIT) */
    UInt16 wLength;
    void *buf;                                   /* GET, IOUSBDevRequest: the caller's pData (the reply) */
    IOMemoryDescriptor *md;                      /* GET, IOUSBDevRequestDesc: the caller's descriptor (the reply) */
    IOUSBDevRequest *rq;                         /* SET, IOUSBDevRequest: the caller's block (wLenDone) */
    IOUSBDevRequestDesc *rd;                     /* SET, IOUSBDevRequestDesc: the caller's block (wLenDone) */
    IOUSBDevRequest q;                           /* SET: what is sent */
    UInt8 data[64];
};

/* 1.3.4: frame index translation (cif / qvga) or rate cap (uvc5920g-cap); never both (the cap needs no renumbering) */
static int xlateOut(unsigned cs, UInt8 *buf, unsigned len) {
    return uvc_xlate_out(&gMap, buf, len) | uvc_cap_out(&gMap, &gCap, cs, buf, len);
}
static int xlateIn(unsigned cs, UInt8 bRequest, UInt8 *buf, unsigned len) {
    return uvc_xlate_in(&gMap, bRequest, buf, len) | uvc_cap_in(&gMap, &gCap, cs, bRequest, buf, len);
}

static void ctxPut(Ctx *x) {
    if (OSDecrementAtomic(&x->refs) == 1)        /* returns the value before: 1 = this was the last reference */
        IOFree(x, sizeof(Ctx));
}

static Ctx *ctxNew(const IOUSBCompletion *c, int kind, UInt8 bRequest, unsigned cs, UInt16 wLength) {
    Ctx *x = (Ctx *)IOMalloc(sizeof(Ctx));
    if (!x)
        return NULL;
    bzero(x, sizeof(Ctx));
    x->orig = *c; x->refs = 2; x->kind = kind; x->bRequest = bRequest; x->cs = (UInt8)cs; x->wLength = wLength;
    return x;
}

static void ctxDone(void *target, void *parameter, IOReturn status, UInt32 remaining) {
    Ctx *x = (Ctx *)target;
    if (x->kind == UVC_OUT) {
        if (x->rq) x->rq->wLenDone = x->q.wLenDone;
        if (x->rd) x->rd->wLenDone = x->q.wLenDone;
    } else if (status == kIOReturnSuccess && x->wLength > remaining) {
        unsigned done = x->wLength - remaining;
        UInt8 b[8];
        if (done > 8) done = 8;
        if (x->buf) {
            if (xlateIn(x->cs, x->bRequest, (UInt8 *)x->buf, done)) OSIncrementAtomic(&gIn);
        } else if (done >= 4 && x->md->readBytes(0, b, done) == done && xlateIn(x->cs, x->bRequest, b, done)) {
            if (x->md->writeBytes(0, b, done) == done) OSIncrementAtomic(&gIn);
        }
    }
    IOUSBCompletion c = x->orig;                 /* action is never NULL here (those requests are not translated) */
    ctxPut(x);
    c.action(c.target, c.parameter, status, remaining);
}

/* submit with our completion; a refused submit calls no completion, so its reference simply goes (if one still
   comes, the completion's reference frees the context, never twice) */
static IOReturn ctxSubmitReq(Ctx *x, void *pipe, IOUSBDevRequest *q, UInt32 t1, UInt32 t2) {
    IOUSBCompletion mine = {x, ctxDone, NULL};
    IOReturn e = gOrigReq(pipe, q, t1, t2, &mine);
    ctxPut(x);
    return e;
}
static IOReturn ctxSubmitDesc(Ctx *x, void *pipe, IOUSBDevRequestDesc *q, UInt32 t1, UInt32 t2) {
    IOUSBCompletion mine = {x, ctxDone, NULL};
    IOReturn e = gOrigDesc(pipe, q, t1, t2, &mine);
    ctxPut(x);
    return e;
}

static void publish() {                          /* probe or the SET_CUR caller's thread, never a completion */
    IOService *d = gDev[0];
    if (!d) return;
    char b[120];
    if (gMap.capIv)
        snprintf(b, sizeof(b), "on: rate cap %u: %u SET_CUR held, %u replies read back as set; %d other requests passed",
                 (unsigned)gMap.capIv, (unsigned)gCap.nOut, (unsigned)gCap.nIn, (int)gPass);
    else
        snprintf(b, sizeof(b), "on: %d SET_CUR and %d GET translated, %d other camera class requests passed", (int)gOut,
                 (int)gIn, (int)gPass);
    d->setProperty("uvc5920g-hook", b);
}

static int kindOf(void *pipe, UInt8 rt, UInt8 rq, UInt16 v, UInt16 ix, UInt16 len) {
    if (!(gMap.renumbered || gMap.capIv) || !camPipe(pipe))
        return UVC_NONE;
    int k = uvc_req_kind(&gMap, rt, rq, v, ix, len);
    if (k == UVC_NONE && (rt & 0x60) == 0x20)
        OSIncrementAtomic(&gPass);
    return k;
}

/* 1.3.4: the prime threads; their requests (IOUSBDevice::DeviceRequest -> pipe zero) pass the hook untouched */
static thread_t volatile gPrimeTh[4];
static bool ownThread() {
    thread_t t = current_thread();
    for (int i = 0; i < 4; i++)
        if (gPrimeTh[i] == t)
            return true;
    return false;
}

/* IOUSBDevRequest: pData is a kernel pointer. SET_CUR: a translated copy is sent; GET: the reply is translated */
static IOReturn hookReq(void *pipe, IOUSBDevRequest *r, UInt32 t1, UInt32 t2, IOUSBCompletion *c) {
    if (!r || ownThread())
        return gOrigReq(pipe, r, t1, t2, c);
    noteFirst(pipe, r->bmRequestType, r->bRequest, r->wValue, r->wIndex, r->wLength, (const UInt8 *)r->pData);
    int kind = r->pData && !(c && !c->action) ? kindOf(pipe, r->bmRequestType, r->bRequest, r->wValue, r->wIndex,
                                                         r->wLength) : UVC_NONE;
    if (kind == UVC_NONE || (kind == UVC_OUT && r->wLength > 64))
        return gOrigReq(pipe, r, t1, t2, c);
    unsigned cs = r->wValue >> 8;
    if (kind == UVC_OUT) {
        UInt8 d[64];
        memcpy(d, r->pData, r->wLength);
        if (!xlateOut(cs, d, r->wLength))
            return gOrigReq(pipe, r, t1, t2, c);
        OSIncrementAtomic(&gOut);
        publish();
        if (!c) {
            IOUSBDevRequest q = *r;
            q.pData = d; q.wLenDone = 0;
            IOReturn e = gOrigReq(pipe, &q, t1, t2, NULL);
            r->wLenDone = q.wLenDone;
            return e;
        }
        Ctx *x = ctxNew(c, kind, r->bRequest, cs, r->wLength);
        if (!x)                                  /* no memory: as the caller wrote it */
            return gOrigReq(pipe, r, t1, t2, c);
        memcpy(x->data, d, r->wLength);
        x->q = *r; x->q.pData = x->data; x->q.wLenDone = 0; x->rq = r;
        return ctxSubmitReq(x, pipe, &x->q, t1, t2);
    }
    if (!c) {                                    /* GET_*, synchronous: only what the camera said it sent */
        IOReturn e = gOrigReq(pipe, r, t1, t2, NULL);
        if (e == kIOReturnSuccess && r->wLenDone && r->wLenDone <= r->wLength &&
            xlateIn(cs, r->bRequest, (UInt8 *)r->pData, r->wLenDone < 8 ? r->wLenDone : 8))
            OSIncrementAtomic(&gIn);
        return e;
    }
    Ctx *x = ctxNew(c, kind, r->bRequest, cs, r->wLength);
    if (!x)
        return gOrigReq(pipe, r, t1, t2, c);
    x->buf = r->pData;
    return ctxSubmitReq(x, pipe, r, t1, t2);
}

/* IOUSBDevRequestDesc: SET_CUR is sent as an IOUSBDevRequest with our own copy (an output descriptor is wired
   read-only: writeBytes refuses it); GET_* is translated in the caller's (input, writable) descriptor */
static IOReturn hookDesc(void *pipe, IOUSBDevRequestDesc *r, UInt32 t1, UInt32 t2, IOUSBCompletion *c) {
    if (!r || ownThread() || !camPipe(pipe))     /* nothing of another device's request is read */
        return gOrigDesc(pipe, r, t1, t2, c);
    UInt8 tb[26];                                /* 1.3.4: the trace shows the SET_CUR values of this form too */
    bool got = r->bmRequestType == 0x21 && r->bRequest == 0x01 && r->pData && r->wLength >= 26 && r->wLength <= 48 &&
               r->pData->readBytes(0, tb, 26) == 26;
    noteFirst(pipe, r->bmRequestType, r->bRequest, r->wValue, r->wIndex, r->wLength, got ? tb : NULL);
    int kind = r->pData && !(c && !c->action) ? kindOf(pipe, r->bmRequestType, r->bRequest, r->wValue, r->wIndex,
                                                         r->wLength) : UVC_NONE;
    if (kind == UVC_NONE || (kind == UVC_OUT && r->wLength > 64))
        return gOrigDesc(pipe, r, t1, t2, c);
    IOMemoryDescriptor *md = r->pData;
    unsigned cs = r->wValue >> 8;
    if (kind == UVC_OUT) {
        UInt8 d[64];
        if (md->readBytes(0, d, r->wLength) != r->wLength || !xlateOut(cs, d, r->wLength))
            return gOrigDesc(pipe, r, t1, t2, c);
        OSIncrementAtomic(&gOut);
        publish();
        IOUSBDevRequest q = {r->bmRequestType, r->bRequest, r->wValue, r->wIndex, r->wLength, d, 0};
        if (!c) {
            IOReturn e = gOrigReq(pipe, &q, t1, t2, NULL);
            r->wLenDone = q.wLenDone;
            return e;
        }
        Ctx *x = ctxNew(c, kind, r->bRequest, cs, r->wLength);
        if (!x)
            return gOrigDesc(pipe, r, t1, t2, c);
        memcpy(x->data, d, r->wLength);
        x->q = q; x->q.pData = x->data; x->rd = r;
        return ctxSubmitReq(x, pipe, &x->q, t1, t2);
    }
    if (!c) {                                    /* GET_*, synchronous: only what the camera said it sent */
        IOReturn e = gOrigDesc(pipe, r, t1, t2, NULL);
        if (e == kIOReturnSuccess && r->wLenDone && r->wLenDone <= r->wLength) {
            unsigned done = r->wLenDone < 8 ? r->wLenDone : 8;
            UInt8 b[8];
            if (done >= 4 && md->readBytes(0, b, done) == done && xlateIn(cs, r->bRequest, b, done) &&
                md->writeBytes(0, b, done) == done)
                OSIncrementAtomic(&gIn);
        }
        return e;
    }
    Ctx *x = ctxNew(c, kind, r->bRequest, cs, r->wLength);
    if (!x)
        return gOrigDesc(pipe, r, t1, t2, c);
    x->md = md;
    return ctxSubmitDesc(x, pipe, r, t1, t2);
}

/* arm the hook on the class of this device's pipe zero (once), or only remember the device. Called with gArmLock
   held. The device dropped off the end of gDev is released here only while nothing is hooked; once hooked, the hook
   reads gDev without a lock on every USB request, so it goes back in *drop for the prime thread to release later. */
static const char *arm(IOService *dev, IOService **drop) {
    *drop = NULL;
    void *pipe = _ZN11IOUSBDevice11GetPipeZeroEv(dev);
    if (!pipe)
        return "no pipe zero";
    void **vt = *(void ***)pipe;
    dev->retain();
    IOService *old = gDev[3];
    gDev[3] = gDev[2]; gDev[2] = gDev[1]; gDev[1] = gDev[0]; gDev[0] = dev;
    gSeen[3] = gSeen[2]; gSeen[2] = gSeen[1]; gSeen[1] = gSeen[0]; gSeen[0] = 0;
    gTrace[3] = gTrace[2]; gTrace[2] = gTrace[1]; gTrace[1] = gTrace[0]; gTrace[0] = 0;
    gNeg[3] = gNeg[2]; gNeg[2] = gNeg[1]; gNeg[1] = gNeg[0]; gNeg[0] = 0;
    bzero((void *)&gCap, sizeof(gCap));          /* a new camera object (boot, wake): no rate set on it yet */
    if (old) {
        if (gVtbl)
            *drop = old;
        else
            old->release();
    }
    if (gVtbl) {
        if (vt == gVtbl || (vt[SLOT_REQ] == (void *)hookReq && vt[SLOT_DESC] == (void *)hookDesc))
            return "on";
        return "off: pipe zero has another class than at the first arming";
    }
    if (vt[SLOT_REQ] != (void *)_ZN9IOUSBPipe14ControlRequestEP15IOUSBDevRequestjjP15IOUSBCompletion ||
        vt[SLOT_DESC] != (void *)_ZN9IOUSBPipe14ControlRequestEP19IOUSBDevRequestDescjjP15IOUSBCompletion)
        return "off: IOUSBPipe::ControlRequest is not in vtable slots 56 / 57 here";
    gOrigReq = (CRReqFn)vt[SLOT_REQ];
    gOrigDesc = (CRDescFn)vt[SLOT_DESC];
    if (OSKextRetainKextWithLoadTag(kmod_info.id) != kOSReturnSuccess)
        return "off: could not keep the kext loaded";
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    storeSlot(&vt[SLOT_DESC], (void *)hookDesc);
    storeSlot(&vt[SLOT_REQ], (void *)hookReq);
    gVtbl = vt;
    return "on";
}

/* 1.3.3: the PROBE / COMMIT prime, on its own kernel thread (probe never waits for it) */
struct PrimeJob { IOService *dev; IOService *drop; UvcPrime p; char res[160]; };

/* an application (or any driver but Apple's composite driver) has the camera open; *configured: video interfaces
   exist (the composite driver has set the configuration) */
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

/* 1.3.4: PROBE / COMMIT SET_CUR other clients sent to dev (seen only where the hook is armed; 0 elsewhere) */
static SInt32 negCount(IOService *dev) {
    for (int i = 0; i < 4; i++)
        if (gDev[i] == dev)
            return gNeg[i];
    return 0;
}

/* one synchronous control request through IOUSBDevice::DeviceRequest (the device's own gate and pipe zero); the
   hook passes it untouched (ownThread) */
static IOReturn primeReq(IOService *dev, UInt8 rt, UInt8 rq, UInt16 v, UInt16 ix, UInt8 *buf, UInt16 len) {
    if (dev->isInactive())
        return kIOReturnNotAttached;
    IOUSBDevRequest r = {rt, rq, v, ix, len, buf, 0};
    return _ZN11IOUSBDevice13DeviceRequestEP15IOUSBDevRequestjjP15IOUSBCompletion(dev, &r, 1000, 1000, NULL);
}

/* 1.3.4: the COMMIT the camera holds now (past the hook); true and res set when it is usable (uvc_commit_valid) */
static bool commitOk(IOService *d, const UvcPrime &p, char *res, unsigned rn, const char *who) {
    UInt8 cur[34];
    bzero(cur, sizeof(cur));
    if (primeReq(d, 0xA1, 0x81, 0x0200, p.vsIf, cur, p.len) != kIOReturnSuccess ||
        !uvc_commit_valid(cur, p.len, gVtbl ? gMap.capFrame : 0, gVtbl ? gMap.capIv : 0))
        return false;
    snprintf(res, rn, "%s: format 1 frame %u interval %u, frame size %u, payload %u bytes", who, cur[3],
             (unsigned)rd32(cur + 4), (unsigned)rd32(cur + 18), (unsigned)rd32(cur + 22));
    return true;
}

/* one PROBE / COMMIT round; true when the camera ends it holding a usable COMMIT. Another client (an application, the
   uvc-autokick agent) negotiating meanwhile makes it give up this round: the caller looks again 2 s later. */
static bool primeRun(PrimeJob *j) {
    IOService *d = j->dev;
    UvcPrime &p = j->p;
    UInt8 got[34], *commit = p.data;
    SInt32 n0 = negCount(d);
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
    if (camBusy(d, &cfg) || negCount(d) != n0) {
        snprintf(j->res, sizeof(j->res), "not done: another client negotiated during the prime");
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

/* 1.3.4: up to 30 s after the attach, every 2 s, until the camera ends idle with a usable COMMIT: wait while the
   composite driver has not configured it or an application has a video interface open (its own negotiation stands);
   leave a usable COMMIT another client set (the uvc-autokick agent's boot prime, an application that has closed);
   otherwise prime. One thread per attach, IOSleep only: no timer, no power assertion, no user activity. */
static void primeThread(void *arg, wait_result_t) {
    PrimeJob *j = (PrimeJob *)arg;
    thread_t me = current_thread();
    int slot = -1;
    for (int i = 0; i < 4 && slot < 0; i++)
        if (__sync_bool_compare_and_swap(&gPrimeTh[i], (thread_t)NULL, me))
            slot = i;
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
    if (slot >= 0)
        __atomic_store_n(&gPrimeTh[slot], (thread_t)NULL, __ATOMIC_SEQ_CST);
    if (j->drop)                                 /* the device arm() dropped, 2 - 30 s ago: no hook call reads it now */
        j->drop->release();
    j->dev->release();
    IOFree(j, sizeof(PrimeJob));
}                                                /* returning ends the thread */

/* schedule the prime for this device object; returns what the probe line says about it. Takes *drop (arm's dropped
   device) to release when it ends; where no thread starts, *drop stays and the caller keeps it. */
static const char *primeStart(IOService *dev, const UInt8 *cd, unsigned total, IOService **drop) {
    PrimeJob *j = (PrimeJob *)IOMalloc(sizeof(PrimeJob));
    if (!j)
        return "prime: no memory";
    bzero(j, sizeof(PrimeJob));
    const char *why = uvc_prime_build(cd, total, &j->p);
    if (why) {
        IOFree(j, sizeof(PrimeJob));
        return why;
    }
    j->dev = dev;
    j->drop = *drop;
    dev->retain();
    thread_t th;
    if (kernel_thread_start((thread_continue_t)primeThread, j, &th) != KERN_SUCCESS) {
        dev->release();
        IOFree(j, sizeof(PrimeJob));
        return "prime: no thread";
    }
    *drop = NULL;
    thread_deallocate(th);
    return "prime scheduled";
}

IOService *UVC5920G::probe(IOService *provider, SInt32 *score)
{
    char mode[16] = "";
    int hook = 1, watch = 0, prime = 1, capFps = -1;
    PE_parse_boot_argn("uvc5920g", mode, sizeof(mode));
    if (!mode[0])                                /* 1.3.4: 10.6 - 10.9 stock, 10.10 vga15 (see the header) */
        strlcpy(mode, version_major >= 14 ? "vga15" : "stock", sizeof(mode));
    PE_parse_boot_argn("uvc5920g-cap", &capFps, sizeof(capFps));    /* 1.3.4: 15 | 10 | 7 | 5; 0 = off */
    bool capDefault = capFps < 0;                /* 1.3.4: 15 fps by default with stock on 10.6 - 10.9 */
    if (capDefault)
        capFps = version_major <= 13 && !strcmp(mode, "stock") ? 15 : 0;
    UInt32 capIv = capFps == 15 ? 666666 : capFps == 10 ? 1000000 : capFps == 7 ? 1333333 : capFps == 5 ? 2000000 : 0;
    PE_parse_boot_argn("uvc5920g-hook", &hook, sizeof(hook));
    PE_parse_boot_argn("uvc5920g-watch", &watch, sizeof(watch));     /* 1.3.3: vga15 / vga30: pass-through hook, logs only */
    PE_parse_boot_argn("uvc5920g-prime", &prime, sizeof(prime));     /* 1.3.3: 0 = no PROBE / COMMIT prime */
    char layout[8] = "";                         /* inplace | cut: overrides the OS-version choice (vga15 only) */
    PE_parse_boot_argn("uvc5920g-layout", layout, sizeof(layout));
    bool inPlace = !strcmp(layout, "inplace") ? true : !strcmp(layout, "cut") ? false : version_major >= 13;
    if (!strcmp(mode, "off") || !provider || !provider->metaCast(_ZN11IOUSBDevice9metaClassE))
        return NULL;
    if (provider->getProperty("uvc5920g"))                           /* done for this device object already */
        return NULL;
    UInt8 *cd = (UInt8 *)_ZN11IOUSBDevice30GetFullConfigurationDescriptorEh(provider, 0);
    if (!cd || cd[1] != 2 || rd16(cd + 2) < 9 || rd16(cd + 2) > 4096) {
        IOLog("UVC5920G: no configuration descriptor from the camera: nothing changed\n");
        return NULL;
    }
    char what[96], prop[256];
    unsigned before = 0, after = 0;
    UvcMap m;
    int n = uvc_patch(cd, mode, what, sizeof(what), &before, &after, &m, inPlace);
    const char *cs = "";
    char hb[96];
    if (capFps && n > 0) {                       /* 1.3.4: only where nothing is renumbered and 640x480 lists the rate */
        UInt8 cf = m.renumbered ? 0 : uvc_cap_frame(cd, after, capIv);
        if (!capIv)
            cs = "; rate cap off: uvc5920g-cap takes 15, 10, 7, 5 or 0";
        else if (m.renumbered)
            cs = "; rate cap off: frames renumbered in this mode";
        else if (!cf)
            cs = "; rate cap off: 640x480 does not list that rate";
        else if (!hook)
            cs = "; rate cap off: uvc5920g-hook=0";
        else {
            m.capFrame = cf;
            m.capIv = capIv;
        }
    }
    if (n > 0 && !gKept && OSKextRetainKextWithLoadTag(kmod_info.id) == kOSReturnSuccess)
        gKept = true;                            /* stay loaded so a camera that comes back after a wake is edited too */
    const char *hs = "not needed (no frame renumbered)";
    IOService *drop = NULL;                      /* 1.3.4: a device arm() dropped while hooked (released later) */
    bool locked = (n > 0 && (m.renumbered || ((watch || m.capIv) && hook))) && gArmLock;
    if (locked)
        IOLockLock(gArmLock);
    bool rehook = gVtbl != NULL;                 /* a later device object while hooked: same edit, same map expected */
    if (n > 0 && (m.renumbered || ((watch || m.capIv) && hook)) && !gArmLock)
        hs = "off: no lock";
    else
    if (n > 0 && !m.renumbered && (watch || m.capIv) && hook) {    /* pass-through (log) or 1.3.4 rate cap */
        if (rehook && memcmp(&m, &gMap, sizeof(m))) {
            hs = "off: this camera's frames differ from the first one's";
        } else {
            if (!rehook)
                gMap = m;
            hs = arm(provider, &drop);           /* refused: nothing is hooked, the camera stays stock + prime */
            if (!strcmp(hs, "on")) {
                snprintf(hb, sizeof(hb), "rate cap %s fps at 640x480 (%s)", capFps == 7 ? "7.5" : capFps == 15 ? "15" :
                         capFps == 10 ? "10" : "5", capDefault ? "default; uvc5920g-cap=0 turns it off" : "uvc5920g-cap");
                hs = m.capIv ? hb : "pass-through only (uvc5920g-watch=1)";
                publish();
            } else if (m.capIv) {
                snprintf(hb, sizeof(hb), "%s; rate cap not armed, stock", hs);
                hs = hb;
            }
        }
    } else if (n > 0 && m.renumbered) {
        if (!hook) {
            hs = "off (uvc5920g-hook=0): applications and camera number the frames differently";
        } else if (rehook && memcmp(&m, &gMap, sizeof(m))) {
            hs = "off: this camera's frames differ from the first one's";
        } else {
            if (!rehook)
                gMap = m;
            hs = arm(provider, &drop);
            if (!strcmp(hs, "on"))
                publish();                       /* the counters show from boot, not only after a translated SET_CUR */
        }
    }
    if (locked)
        IOLockUnlock(gArmLock);
    if (n < 0)
        snprintf(prop, sizeof(prop), "nothing changed: no YUY2 frame descriptors (configuration %u bytes)", rd16(cd + 2));
    else
        snprintf(prop, sizeof(prop), "%s (mode %s, layout %s; configuration %u -> %u bytes; %d frame sizes, numbered 1-%d; "
                 "PROBE/COMMIT hook %s%s)%s", what, mode, strcmp(mode, "vga15") ? "-" : inPlace ? "in place" : "cut", before,
                 after, n, n, hs, cs, n ? "" : " - CHECK FAILED");
    const char *ps = "off (uvc5920g-prime=0)";
    if (n > 0 && prime) {
        if (m.renumbered)
            ps = "not in cif / qvga (frame 1 is hidden there)";
        else if (!gKept)
            ps = "not done: the kext could not keep itself loaded";
        else
            ps = primeStart(provider, cd, after, &drop);
    }
    /* drop not handed to a prime thread: kept retained (one IOUSBDevice object per such attach, never freed while a
       lock-free hook reader could still hold it) */
    if (n > 0) {
        unsigned o = strlen(prop);
        if (o + 12 < sizeof(prop))
            snprintf(prop + o, sizeof(prop) - o, "; %s", ps);
    }
    provider->setProperty("uvc5920g", prop);
    if (n > 0 && m.renumbered) {
        char mp[64]; unsigned o = 0;
        for (unsigned h = 1; h <= m.n && o + 8 < sizeof(mp); h++)
            o += snprintf(mp + o, sizeof(mp) - o, "%s%u=%u", h > 1 ? " " : "", h, m.h2c[h]);
        provider->setProperty("uvc5920g-frames", mp);                 /* applications' index = camera's index */
    }
    IOLog("UVC5920G " UVC_VER ": camera %s\n", prop);
    return NULL;
}

extern "C" kern_return_t UVC5920G_start(kmod_info_t *, void *) {
    gArmLock = IOLockAlloc();                    /* none: the hook is never armed (stock + prime) */
    return KERN_SUCCESS;
}
extern "C" kern_return_t UVC5920G_stop(kmod_info_t *, void *) {
    if (gVtbl)
        return KERN_FAILURE;
    if (gArmLock) {
        IOLockFree(gArmLock);
        gArmLock = NULL;
    }
    return KERN_SUCCESS;
}
extern "C" {
__attribute__((visibility("default"))) kmod_info_t kmod_info = {
    nullptr, KMOD_INFO_VERSION, static_cast<uint32_t>(-1), "as.acer5920g.UVC5920G", UVC_VER, -1, 0, 0, 0, 0,
    UVC5920G_start, UVC5920G_stop
};
}
