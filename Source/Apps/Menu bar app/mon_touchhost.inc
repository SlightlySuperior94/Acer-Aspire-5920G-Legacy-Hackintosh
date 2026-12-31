/* mon_touchhost.inc - tcha1 (24 Dec 2026): the XPS's Touch Assist (mon_touch.inc, mon_touch27.inc, mon_touchlog.inc) in
 * this app, for the laptops of the package that have a touchscreen. Included once by mon_app.c, x86_64 only.
 *
 * Nothing of it runs without all of these: macOS 26 or later (on request), a touchscreen whose driver is VoodooI2CHID's touchscreen
 * driver (Touch Assist builds on how that driver turns a finger into clicks), and every function below found. They are
 * looked up by name then, so the program itself needs nothing new to start on any system. A laptop without a touchscreen
 * is looked at once at the start, once 30 s later and once after each wake; there is no timer in between. */
/* the shared files' "extern ... Name(...)" lines below become declarations of these pointers */
#define IOHIDManagerCreate (*p_IOHIDManagerCreate)
#define IOHIDManagerSetDeviceMatching (*p_IOHIDManagerSetDeviceMatching)
#define IOHIDManagerRegisterInputValueCallback (*p_IOHIDManagerRegisterInputValueCallback)
#define IOHIDManagerScheduleWithRunLoop (*p_IOHIDManagerScheduleWithRunLoop)
#define IOHIDManagerUnscheduleFromRunLoop (*p_IOHIDManagerUnscheduleFromRunLoop)
#define IOHIDManagerOpen (*p_IOHIDManagerOpen)
#define IOHIDManagerClose (*p_IOHIDManagerClose)
#define IOHIDValueGetElement (*p_IOHIDValueGetElement)
#define IOHIDValueGetIntegerValue (*p_IOHIDValueGetIntegerValue)
#define IOHIDElementGetUsagePage (*p_IOHIDElementGetUsagePage)
#define IOHIDElementGetUsage (*p_IOHIDElementGetUsage)
#define IOHIDElementGetParent (*p_IOHIDElementGetParent)
#define IOHIDElementGetLogicalMin (*p_IOHIDElementGetLogicalMin)
#define IOHIDElementGetLogicalMax (*p_IOHIDElementGetLogicalMax)
#define CGEventTapCreate (*p_CGEventTapCreate)
#define CGEventTapEnable (*p_CGEventTapEnable)
#define CGEventTapIsEnabled (*p_CGEventTapIsEnabled)
#define CGEventGetLocation (*p_CGEventGetLocation)
#define CGEventSetLocation (*p_CGEventSetLocation)
#define CGEventSetType (*p_CGEventSetType)
#define CGEventSetFlags (*p_CGEventSetFlags)
#define CGEventPost (*p_CGEventPost)
#define CGEventSetIntegerValueField (*p_CGEventSetIntegerValueField)
#define CGEventCreateKeyboardEvent (*p_CGEventCreateKeyboardEvent)
#define CGEventCreateScrollWheelEvent (*p_CGEventCreateScrollWheelEvent)
#define CFMachPortCreateRunLoopSource (*p_CFMachPortCreateRunLoopSource)
#define CFMachPortInvalidate (*p_CFMachPortInvalidate)
#define CGGetActiveDisplayList (*p_CGGetActiveDisplayList)
#define CGDisplayIsBuiltin (*p_CGDisplayIsBuiltin)
#define CGDisplayBounds (*p_CGDisplayBounds)
#define CGDisplayRotation (*p_CGDisplayRotation)
#define CGMainDisplayID (*p_CGMainDisplayID)
#define CGDisplayHideCursor (*p_CGDisplayHideCursor)
#define CGDisplayShowCursor (*p_CGDisplayShowCursor)
#define CFArrayGetTypeID (*p_CFArrayGetTypeID)
#define CFArrayGetCount (*p_CFArrayGetCount)
#define CFArrayGetValueAtIndex (*p_CFArrayGetValueAtIndex)
#define dispatch_queue_create (*p_dispatch_queue_create)
#define dispatch_async_f (*p_dispatch_async_f)
#define _dispatch_main_q (*p__dispatch_main_q)
typedef struct __CGEvent *CGEventRef;
typedef struct __CFMachPort *CFMachPortRef;
typedef const struct __CFArray *CFArrayRef;
typedef CGEventRef (*CGEventTapCallBack)(void *proxy, uint32_t type, CGEventRef event, void *info);
extern CFMachPortRef CGEventTapCreate(uint32_t tap, uint32_t place, uint32_t options, uint64_t mask, CGEventTapCallBack cb, void *info);
extern void CGEventTapEnable(CFMachPortRef tap, unsigned char enable);
extern CGEventRef CGEventCreateKeyboardEvent(void *source, uint16_t key, unsigned char down);
extern void CGEventSetFlags(CGEventRef e, uint64_t flags);
extern void CGEventPost(uint32_t tap, CGEventRef e);
extern CFRunLoopSourceRef CFMachPortCreateRunLoopSource(CFAllocatorRef a, CFMachPortRef port, CFIndex order);
extern CFTypeID CFArrayGetTypeID(void);
extern CFIndex CFArrayGetCount(CFArrayRef a);
extern const void *CFArrayGetValueAtIndex(CFArrayRef a, CFIndex i);
static int osdIsDark(void) { return hudIsDark(hudDarwin()); }
static int responds(id o, const char *sel) {
	return o && ((BOOL (*)(id, SEL, SEL))objc_msgSend)(o, S("respondsToSelector:"), S(sel));
}
/* 0 = allowed (no such permission before 10.15). The first touchscreen found asks once: only the system's own prompt */
static int accHid(int type) {
	int (*f)(int) = (int (*)(int))dlsym((void *)-2, "IOHIDCheckAccess");   /* sym-ok: 10.15+, NULL-tested */
	int r = f ? f(type) : 0;
	if (r && !mon_pref_get_int("TouchAskedInput", 0, 1, 0)) {
		unsigned char (*ask)(int) = (unsigned char (*)(int))dlsym((void *)-2, "IOHIDRequestAccess");   /* sym-ok: 10.15+, NULL-tested */
		mon_pref_set_int("TouchAskedInput", 1);
		if (ask) ask(type);
	}
	return r;
}
extern int open(const char *path, int flags, ...);
extern long write(int fd, const void *buf, size_t n);
extern int close(int fd);
extern long lseek(int fd, long off, int whence);
extern int ftruncate(int fd, long len);
struct wl_tm { int sec, min, hour, mday, mon, year, wday, yday, isdst; long gmtoff; char *zone; };   /* app_tm by its other names */
#define localtime_r(t, r) ((struct wl_tm *)localtime_r(t, (struct app_tm *)(r)))
#define WL_WRONLY 0x0001                         /* Darwin <fcntl.h> */
#define WL_APPEND 0x0008
#define WL_CREAT  0x0200
#define gScreensOff gScreensAsleep
static int gSysOff;                                /* between "going to sleep" and the power-on */
static CFRunLoopTimerRef gDrvTimer;               /* one-shot: 10 s after a wake */
static void drvTimer(CFRunLoopTimerRef t, void *info);
#include "mon_touch.inc"
#undef localtime_r
/* one AppleSymbolicHotKeys entry: 1 on, 0 off, -1 not set (the system default applies); key / modifiers when set */
static int symHotKey(int n, int *key, unsigned long *mods) {
	CFStringRef k = CFStringCreateWithCString(0, "AppleSymbolicHotKeys", kCFStringEncodingUTF8);
	CFStringRef a = CFStringCreateWithCString(0, "com.apple.symbolichotkeys", kCFStringEncodingUTF8);
	if (a)
		CFPreferencesAppSynchronize(a);            /* System Settings (or we) may have just changed it */
	CFTypeRef all = (k && a) ? CFPreferencesCopyAppValue(k, a) : 0;
	int on = -1;
	if (all && CFGetTypeID(all) == CFDictionaryGetTypeID()) {
		char nb[8];
		snprintf(nb, sizeof(nb), "%d", n);
		CFStringRef nk = CFStringCreateWithCString(0, nb, kCFStringEncodingUTF8);
		CFTypeRef e = nk ? CFDictionaryGetValue((CFDictionaryRef)all, nk) : 0;
		if (e && CFGetTypeID(e) == CFDictionaryGetTypeID()) {
			CFStringRef en = CFStringCreateWithCString(0, "enabled", kCFStringEncodingUTF8);
			CFTypeRef b = en ? CFDictionaryGetValue((CFDictionaryRef)e, en) : 0;
			if (b && CFGetTypeID(b) == CFBooleanGetTypeID())
				on = CFBooleanGetValue((CFBooleanRef)b) ? 1 : 0;
			else if (b && CFGetTypeID(b) == CFNumberGetTypeID()) {
				long long v = 0;
				CFNumberGetValue((CFNumberRef)b, kCFNumberSInt64Type, &v);
				on = v != 0;
			}
			CFStringRef vk = CFStringCreateWithCString(0, "value", kCFStringEncodingUTF8);
			CFStringRef pk = CFStringCreateWithCString(0, "parameters", kCFStringEncodingUTF8);
			CFTypeRef v = vk ? CFDictionaryGetValue((CFDictionaryRef)e, vk) : 0;
			CFTypeRef pa = (v && CFGetTypeID(v) == CFDictionaryGetTypeID() && pk) ? CFDictionaryGetValue((CFDictionaryRef)v, pk) : 0;
			if (pa && CFGetTypeID(pa) == CFArrayGetTypeID() && CFArrayGetCount((CFArrayRef)pa) >= 3 && key && mods) {
				long long kc = -1, md = -1;
				CFTypeRef x1 = CFArrayGetValueAtIndex((CFArrayRef)pa, 1), x2 = CFArrayGetValueAtIndex((CFArrayRef)pa, 2);
				if (x1 && CFGetTypeID(x1) == CFNumberGetTypeID()) CFNumberGetValue((CFNumberRef)x1, kCFNumberSInt64Type, &kc);
				if (x2 && CFGetTypeID(x2) == CFNumberGetTypeID()) CFNumberGetValue((CFNumberRef)x2, kCFNumberSInt64Type, &md);
				if (kc >= 0 && kc < 128 && md >= 0) {
					*key = (int)kc;
					*mods = (unsigned long)md;
				}
			}
			if (vk) CFRelease(vk);
			if (pk) CFRelease(pk);
			if (en) CFRelease(en);
		}
		if (nk) CFRelease(nk);
	}
	if (all) CFRelease(all);
	if (k) CFRelease(k);
	if (a) CFRelease(a);
	return on;
}
__typeof__(p_IOHIDManagerCreate) p_IOHIDManagerCreate;
__typeof__(p_IOHIDManagerSetDeviceMatching) p_IOHIDManagerSetDeviceMatching;
__typeof__(p_IOHIDManagerRegisterInputValueCallback) p_IOHIDManagerRegisterInputValueCallback;
__typeof__(p_IOHIDManagerScheduleWithRunLoop) p_IOHIDManagerScheduleWithRunLoop;
__typeof__(p_IOHIDManagerUnscheduleFromRunLoop) p_IOHIDManagerUnscheduleFromRunLoop;
__typeof__(p_IOHIDManagerOpen) p_IOHIDManagerOpen;
__typeof__(p_IOHIDManagerClose) p_IOHIDManagerClose;
__typeof__(p_IOHIDValueGetElement) p_IOHIDValueGetElement;
__typeof__(p_IOHIDValueGetIntegerValue) p_IOHIDValueGetIntegerValue;
__typeof__(p_IOHIDElementGetUsagePage) p_IOHIDElementGetUsagePage;
__typeof__(p_IOHIDElementGetUsage) p_IOHIDElementGetUsage;
__typeof__(p_IOHIDElementGetParent) p_IOHIDElementGetParent;
__typeof__(p_IOHIDElementGetLogicalMin) p_IOHIDElementGetLogicalMin;
__typeof__(p_IOHIDElementGetLogicalMax) p_IOHIDElementGetLogicalMax;
__typeof__(p_CGEventTapCreate) p_CGEventTapCreate;
__typeof__(p_CGEventTapEnable) p_CGEventTapEnable;
__typeof__(p_CGEventTapIsEnabled) p_CGEventTapIsEnabled;
__typeof__(p_CGEventGetLocation) p_CGEventGetLocation;
__typeof__(p_CGEventSetLocation) p_CGEventSetLocation;
__typeof__(p_CGEventSetType) p_CGEventSetType;
__typeof__(p_CGEventSetFlags) p_CGEventSetFlags;
__typeof__(p_CGEventPost) p_CGEventPost;
__typeof__(p_CGEventSetIntegerValueField) p_CGEventSetIntegerValueField;
__typeof__(p_CGEventCreateKeyboardEvent) p_CGEventCreateKeyboardEvent;
__typeof__(p_CGEventCreateScrollWheelEvent) p_CGEventCreateScrollWheelEvent;
__typeof__(p_CFMachPortCreateRunLoopSource) p_CFMachPortCreateRunLoopSource;
__typeof__(p_CFMachPortInvalidate) p_CFMachPortInvalidate;
__typeof__(p_CGGetActiveDisplayList) p_CGGetActiveDisplayList;
__typeof__(p_CGDisplayIsBuiltin) p_CGDisplayIsBuiltin;
__typeof__(p_CGDisplayBounds) p_CGDisplayBounds;
__typeof__(p_CGDisplayRotation) p_CGDisplayRotation;
__typeof__(p_CGMainDisplayID) p_CGMainDisplayID;
__typeof__(p_CGDisplayHideCursor) p_CGDisplayHideCursor;
__typeof__(p_CGDisplayShowCursor) p_CGDisplayShowCursor;
__typeof__(p_CFArrayGetTypeID) p_CFArrayGetTypeID;
__typeof__(p_CFArrayGetCount) p_CFArrayGetCount;
__typeof__(p_CFArrayGetValueAtIndex) p_CFArrayGetValueAtIndex;
__typeof__(p_dispatch_queue_create) p_dispatch_queue_create;
__typeof__(p_dispatch_async_f) p_dispatch_async_f;
__typeof__(p__dispatch_main_q) p__dispatch_main_q;
static int tcFns(void) {                           /* every function there? looked up once */
	static int got;                                /* 1 yes, -1 no */
	if (got)
		return got > 0;
	got = 1;
#define TC(f, p) if (!(f = (__typeof__(f))(p))) { got = -1; syslog(LOGN, "AspireSMC: touch assist: off, not on this system: " #f); }
	TC(p_IOHIDManagerCreate, dlsym((void *)-2, "IOHIDManagerCreate"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p_IOHIDManagerSetDeviceMatching, dlsym((void *)-2, "IOHIDManagerSetDeviceMatching"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p_IOHIDManagerRegisterInputValueCallback, dlsym((void *)-2, "IOHIDManagerRegisterInputValueCallback"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p_IOHIDManagerScheduleWithRunLoop, dlsym((void *)-2, "IOHIDManagerScheduleWithRunLoop"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p_IOHIDManagerUnscheduleFromRunLoop, dlsym((void *)-2, "IOHIDManagerUnscheduleFromRunLoop"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p_IOHIDManagerOpen, dlsym((void *)-2, "IOHIDManagerOpen"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p_IOHIDManagerClose, dlsym((void *)-2, "IOHIDManagerClose"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p_IOHIDValueGetElement, dlsym((void *)-2, "IOHIDValueGetElement"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p_IOHIDValueGetIntegerValue, dlsym((void *)-2, "IOHIDValueGetIntegerValue"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p_IOHIDElementGetUsagePage, dlsym((void *)-2, "IOHIDElementGetUsagePage"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p_IOHIDElementGetUsage, dlsym((void *)-2, "IOHIDElementGetUsage"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p_IOHIDElementGetParent, dlsym((void *)-2, "IOHIDElementGetParent"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p_IOHIDElementGetLogicalMin, dlsym((void *)-2, "IOHIDElementGetLogicalMin"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p_IOHIDElementGetLogicalMax, dlsym((void *)-2, "IOHIDElementGetLogicalMax"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p_CGEventTapCreate, dlsym((void *)-2, "CGEventTapCreate"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p_CGEventTapEnable, dlsym((void *)-2, "CGEventTapEnable"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p_CGEventTapIsEnabled, dlsym((void *)-2, "CGEventTapIsEnabled"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p_CGEventGetLocation, dlsym((void *)-2, "CGEventGetLocation"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p_CGEventSetLocation, dlsym((void *)-2, "CGEventSetLocation"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p_CGEventSetType, dlsym((void *)-2, "CGEventSetType"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p_CGEventSetFlags, dlsym((void *)-2, "CGEventSetFlags"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p_CGEventPost, dlsym((void *)-2, "CGEventPost"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p_CGEventSetIntegerValueField, dlsym((void *)-2, "CGEventSetIntegerValueField"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p_CGEventCreateKeyboardEvent, dlsym((void *)-2, "CGEventCreateKeyboardEvent"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p_CGEventCreateScrollWheelEvent, dlsym((void *)-2, "CGEventCreateScrollWheelEvent"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p_CFMachPortCreateRunLoopSource, dlsym((void *)-2, "CFMachPortCreateRunLoopSource"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p_CFMachPortInvalidate, dlsym((void *)-2, "CFMachPortInvalidate"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p_CGGetActiveDisplayList, dlsym((void *)-2, "CGGetActiveDisplayList"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p_CGDisplayIsBuiltin, dlsym((void *)-2, "CGDisplayIsBuiltin"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p_CGDisplayBounds, dlsym((void *)-2, "CGDisplayBounds"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p_CGDisplayRotation, dlsym((void *)-2, "CGDisplayRotation"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p_CGMainDisplayID, dlsym((void *)-2, "CGMainDisplayID"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p_CGDisplayHideCursor, dlsym((void *)-2, "CGDisplayHideCursor"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p_CGDisplayShowCursor, dlsym((void *)-2, "CGDisplayShowCursor"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p_CFArrayGetTypeID, dlsym((void *)-2, "CFArrayGetTypeID"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p_CFArrayGetCount, dlsym((void *)-2, "CFArrayGetCount"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p_CFArrayGetValueAtIndex, dlsym((void *)-2, "CFArrayGetValueAtIndex"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p_dispatch_queue_create, dlsym((void *)-2, "dispatch_queue_create"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p_dispatch_async_f, dlsym((void *)-2, "dispatch_async_f"));   /* sym-ok: 0 = Touch Assist stays off */
	TC(p__dispatch_main_q, dlsym((void *)-2, "_dispatch_main_q"));   /* sym-ok: 0 = Touch Assist stays off */
#undef TC
	return got > 0;
}
/* tcha2: only for the VoodooI2CHID builds that handle a finger the way Touch Assist expects (press 50 ms after the lift, click
 * area 1500, double tap 450 ms, right click 500 ms). The older builds press as soon as the finger lands and have none of these
 * times; there, and with a build not listed here, touch stays the driver's own. Known by the UUID of the loaded driver. */
static int tcBuild(void) {
	static const unsigned char ok[3][16] = {
		{0xCF,0x28,0xFA,0x9E,0xCA,0xDA,0x3C,0x88,0xBB,0x54,0x9E,0x5A,0x78,0x3A,0x34,0x1B},   /* sha1 ccab89ad, the XPS's */
		{0x84,0xED,0x0F,0x48,0x94,0x96,0x3A,0xBA,0x80,0x58,0x72,0x8A,0xD4,0xBC,0x49,0x2A},   /* f7572c52 */
		{0x92,0xD5,0xDD,0xB4,0xD6,0xCC,0x3D,0x21,0x89,0x2D,0xDD,0x1B,0xDF,0xF8,0x16,0x76}};  /* 0428af20 */
	static int known = -1;
	if (known >= 0 || darwinMajor() < 25 || !mon_drv_present("VoodooI2CTouchscreenHIDEventDriver"))
		return known > 0;
	CFDictionaryRef (*get)(CFTypeRef, CFTypeRef) = (CFDictionaryRef (*)(CFTypeRef, CFTypeRef))dlsym((void *)-2, "KextManagerCopyLoadedKextInfo");
	id name = ns("com.alexandred.VoodooI2CHID");
	CFDictionaryRef all = get ? get((CFTypeRef)m1(C("NSArray"), "arrayWithObject:", name), 0) : 0;
	CFTypeRef one = all ? CFDictionaryGetValue(all, name) : 0;
	CFTypeRef u = one && CFGetTypeID(one) == CFDictionaryGetTypeID() ? CFDictionaryGetValue((CFDictionaryRef)one, ns("OSBundleUUID")) : 0;
	if (u && CFGetTypeID(u) == CFDataGetTypeID() && CFDataGetLength((CFDataRef)u) == 16) {
		const unsigned char *b = CFDataGetBytePtr((CFDataRef)u);
		int i, k;
		for (known = 0, i = 0; i < 3 && !known; i++) {
			for (k = 0; k < 16 && b[k] == ok[i][k]; k++) ;
			known = k == 16;
		}
		syslog(5, "AspireSMC: touch assist: touch driver build %02X%02X%02X%02X %s", b[0], b[1], b[2], b[3],
			known ? "known" : "not known, stays off");
	} else {
		static int told;
		if (!told++) syslog(5, "AspireSMC: touch assist: touch driver build could not be read, stays off");
	}
	if (all)
		CFRelease(all);
	return known > 0;
}
static int gTcHere;                                /* a touchscreen with VoodooI2CHID's touchscreen driver was found */
static int tcLook(void) {
	if (!gTcHere && tcBuild()) {
		io_object_t it = 0, o;
		if (IOServiceGetMatchingServices(0, (CFDictionaryRef)IOServiceMatching("VoodooI2CTouchscreenHIDEventDriver"), &it) == 0 && it) {
			while ((o = IOIteratorNext(it))) {
				gTcHere = 1;                       /* its pen driver too: it also handles fingers on screens with a pen */
				IOObjectRelease(o);
			}
			IOObjectRelease(it);
		}
		if (gTcHere && !tcFns())
			gTcHere = 0;
	}
	return gTcHere;
}
static void drvTimer(CFRunLoopTimerRef t, void *info) { if (tcLook()) touchWake(); }
/* What mon_app.c calls. Each returns at once on a laptop without a touchscreen. */
static void tcArm(void) { if (darwinMajor() >= 25) touchArmWake(); }
static void tcTick(void) {                         /* from tick, every 10 s: until the listener is open */
	static int n;
	if (n < 3 && ++n == 3) tcLook();               /* a USB touchscreen can come up after the login */
	if (gTcHere && !gTchAsleep) touchWatch();
}
static void tcFus(int off) { if (gTcHere) { if (off) touchClose(); else if (!gTchAsleep) touchWatch(); } }
static void tcPower(int on) {
	gSysOff = !on;
	if (on) tcArm();
	else if (gTcHere) touchSleep();                /* let go of the touchscreen before the sleep */
}
static void tcScreens(int on) {
	if (on) tcArm();
	else if (gTcHere) touchSleep();
}
