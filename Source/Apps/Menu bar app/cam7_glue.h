/* cam7_glue.h (ui-round 7m-b, 17 Dec 2026): the webcam thread's header-free direct UVC path (cam_direct.h 12ced9d3,
   uvcctl.h 5188bbba, build/uvc140/pane) inside the SDK-less pane and menu bar app. The three CoreFoundation / IOKit
   calls the i386 link (mlink32) has no tbd row for are reached by dlsym; every wrapper fails safe when the symbol is
   missing. Define CAM7_APPLY before including it for cam7ApplySaved() (the menu bar app: login and 3 s after wake). */
#ifndef CAM7_GLUE_H
#define CAM7_GLUE_H
typedef unsigned char UInt8;
typedef unsigned short UInt16;
typedef unsigned int UInt32;
typedef int SInt32;
typedef const void *CFUUIDRef;
extern void *dlsym(void *handle, const char *symbol);
extern void bzero(void *s, size_t n);
static void *cam7Sym(const char *n) { return dlsym((void *)-2, n); }   /* sym-ok: RTLD_DEFAULT; every caller tests the result */
typedef CFUUIDRef (*Cam7UuidFn)(const void *, UInt8, UInt8, UInt8, UInt8, UInt8, UInt8, UInt8, UInt8, UInt8, UInt8, UInt8,
	UInt8, UInt8, UInt8, UInt8, UInt8);
static CFUUIDRef cam7Uuid(const void *al, UInt8 a, UInt8 b, UInt8 c, UInt8 d, UInt8 e, UInt8 f, UInt8 g, UInt8 h, UInt8 i,
	UInt8 j, UInt8 k, UInt8 l, UInt8 m, UInt8 n, UInt8 o, UInt8 p) {
	static Cam7UuidFn fn;
	if (!fn) fn = (Cam7UuidFn)cam7Sym("CFUUIDGetConstantUUIDWithBytes");
	return fn ? fn(al, a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p) : 0;
}
static void cam7DictSet(CFMutableDictionaryRef dct, const void *k, const void *v) {
	static void (*fn)(CFMutableDictionaryRef, const void *, const void *);
	if (!fn) fn = (void (*)(CFMutableDictionaryRef, const void *, const void *))cam7Sym("CFDictionarySetValue");
	if (fn && dct) fn(dct, k, v);
}
static int cam7Plug(io_object_t s, CFUUIDRef t, CFUUIDRef i, void ***out, SInt32 *score) {
	static int (*fn)(io_object_t, CFUUIDRef, CFUUIDRef, void ***, SInt32 *);
	if (!fn) fn = (int (*)(io_object_t, CFUUIDRef, CFUUIDRef, void ***, SInt32 *))cam7Sym("IOCreatePlugInInterfaceForService");
	return fn && t && i ? fn(s, t, i, out, score) : -1;
}
#define CAMD_HAVE_DECLS
#define CFUUIDGetConstantUUIDWithBytes cam7Uuid
#define CFDictionarySetValue cam7DictSet
#define IOCreatePlugInInterfaceForService cam7Plug
#include "uvcctl.h"
#include "cam_direct.h"
#undef CFUUIDGetConstantUUIDWithBytes
#undef CFDictionarySetValue
#undef IOCreatePlugInInterfaceForService

#ifdef CAM7_APPLY
/* CameraSaved (the pane's dictionary in org.acer5920g.monitor) to the camera: UVC5920G's UVC5920GCtl takes it whole
   ({Set: dict}) and keeps it over sleep itself; any other UVC camera gets each value by SET_CUR (direct path). */
static void cam7ApplySaved(int afterWake) {
	CFStringRef app = CFStringCreateWithCString(0, "org.acer5920g.monitor", kCFStringEncodingUTF8);
	CFStringRef nm = CFStringCreateWithCString(0, "CameraSaved", kCFStringEncodingUTF8);
	CFTypeRef sv = app && nm ? CFPreferencesCopyAppValue(nm, app) : 0;
	if (sv && CFGetTypeID(sv) == CFDictionaryGetTypeID()) {
		io_object_t cs = IOServiceGetMatchingService(0, (CFDictionaryRef)IOServiceMatching("UVC5920GCtl"));
		if (cs) {
			if (!afterWake) {
				CFStringRef sk = CFStringCreateWithCString(0, "Set", kCFStringEncodingUTF8);
				if (sk) { IORegistryEntrySetCFProperty(cs, sk, sv); CFRelease(sk); }
			}
			IOObjectRelease(cs);
		} else {
			CamDirect d;
			if (camdOpen(&d)) {
				for (int i = 0; i < UVCC_DEFS; i++) {
					CFStringRef k = CFStringCreateWithCString(0, kUvcCtl[i].key, kCFStringEncodingUTF8);
					CFTypeRef n = k ? CFDictionaryGetValue((CFDictionaryRef)sv, k) : 0;
					SInt32 v = 0;
					if (n && CFGetTypeID(n) == CFNumberGetTypeID() && CFNumberGetValue((CFNumberRef)n, kCFNumberSInt32Type, &v))
						camdSet(&d, kUvcCtl[i].key, v);
					if (k) CFRelease(k);
				}
				camdClose(&d);
			}
		}
	}
	if (sv) CFRelease(sv);
	if (nm) CFRelease(nm);
	if (app) CFRelease(app);
}
#endif
#endif
