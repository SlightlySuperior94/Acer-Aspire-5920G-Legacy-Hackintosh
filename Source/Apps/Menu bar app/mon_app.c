/*
 * Acer 5920G Monitor - menu bar item for the Acer Aspire 5920G (Mac OS X 10.6 and later, x86_64).
 *
 * Menu bar: an engraved "e" drawn at run time in the system font (dark glyph, white shadow, white when highlighted), and
 * optionally the hottest CPU core + fan RPM ("Show Readings in Menu Bar"). Menu (1.2: 256 pt wide, 12 pt rows): the
 * panel brightness slider first (small sun / large sun, like the system's brightness marks), then sections (Processor,
 * Graphics, Cooling, Battery, System; each header has a small line-art icon drawn by mon_draw.c) of two-column rows -
 * grey label left, value right - drawn as menu item views so they never highlight; then the fan minimum level,
 * WiFi (radio + its front light) / Bluetooth, Lights, Lock Screen, the preference pane, Start at Login, Quit.
 * Keys (1.2): the blue "e" key (VoodooPS2 e074 -> F18) opens the Acer 5920G preference pane, the little-man key
 * (e073 -> F19) locks the screen (login window, session kept) - Carbon hot keys, no accessibility access needed.
 * 1.3: WiFi > Light Pin picks the card GPIO that drives the light (SMC5920G 1.5.5 wlan-led-user), tooltip = its status.
 * 1.4: Lights > All Lights Off / Caps Lock Light / Num Lock Light (VoodooPS2Keyboard "LEDMask", 5920G build), saved
 * and re-applied at login like the WiFi light; Install EFI... and Create USB Installer... (the copies in
 * /Library/Application Support/Acer5920G/EFI-Installer, from install-all-extras.command).
 * 1.8 (19 Nov): on request. The slider is a regular-size control across a wider menu (288 pt,
 * so no value is cut short); Install EFI / Create USB Installer / Collect Logs live in the preference pane only. An
 * on-screen display - a translucent rounded panel low on the screen, white line-art symbol, 16 level blocks or a short
 * caption, fading out after 1.3 s (drawn here, no system artwork) - shows panel brightness changes (the Fn keys go
 * through the EC, so the system shows nothing itself), the WiFi / Bluetooth switches, power adapter in / out, battery at
 * 10 %, and the launch keys. Two more keys: Web (scancode e032 -> F20) opens the default web browser, Mail (e06c ->
 * keycode 0x66) opens Mail. Preference ShowOSD (pane: Lights & Keys) switches the display off.
 * Data: SMC5920G (1.5.4: wlan-led-mode), AppleSmartBattery and the panel's AppleBacklightDisplay (brightness via
 * ACPIBacklight.kext), through mon_io.c. Saved at login and re-applied: fan floor, WiFi light mode.
 *
 * Plain C against the Objective-C runtime (class "AcerMonitor" registered at start), CoreFoundation and IOKit, so it
 * builds without an Apple SDK (build.sh). Refresh: a 0.5 s CFRunLoopTimer in the common modes (keeps running while the
 * menu is open); values are re-read every 2 s while the menu is open, every 5 s otherwise; the on-screen display's
 * three readings (brightness, radios, power) every tick.
 */
#include "mon_sys.h"
#include "../common/flavour7j.h"         /* ui7j: release or debug copy (-DACER_DEBUG=1, flavour/build_debug.sh) */
#include "mon_model.h"
#include "mon_io.h"
#include "mon_draw.h"
#include "mon_audio.h"
#include "mon_store.h"
#include "mon_names.h"                   /* 3.0: what the log calls the machine (now and then a nickname) */

/* ---- Objective-C runtime ---- */
typedef struct objc_object *id;
typedef struct objc_selector *SEL;
typedef struct objc_class *Class;
typedef id (*IMP)(id, SEL, ...);
typedef signed char BOOL;
#ifdef __LP64__
typedef double CGFloat;
#else
typedef float CGFloat;                           /* 2.8: the 32-bit build for 10.4 / 10.5 */
#endif
typedef struct { CGFloat x, y; } NSPoint;
typedef struct { CGFloat width, height; } NSSize;
typedef struct { NSPoint origin; NSSize size; } NSRect;
extern id objc_getClass(const char *name);
extern SEL sel_registerName(const char *name);
extern Class objc_allocateClassPair(Class superclass, const char *name, size_t extraBytes);
extern void objc_registerClassPair(Class cls);
extern BOOL class_addMethod(Class cls, SEL name, IMP imp, const char *types);
extern id objc_msgSend(id self, SEL op, ...);
#if defined(__arm64__) || defined(__aarch64__)
/* arm64-7f ("Apple Silicon/AspireSMC.app"): arm64 has no objc_msgSend_stret - an NSRect (four doubles) comes back in
   d0-d3 through plain objc_msgSend, so every objc_msgSend_stret of this file and osd_hud.inc is bound to _objc_msgSend there */
extern void objc_msgSend_stret(void) __asm("_objc_msgSend");
#endif
extern void objc_msgSend_stret(void);            /* for methods that return an NSRect */
#ifdef __i386__
/* 2.8: 10.4 has no objc_allocateClassPair & co. (weak: NULL there; mon_objc1.h makes the classes the 10.4 way); a
   double comes back in the x87 stack (objc_msgSend_fpret); no menu item views before 10.5 (gClassic: plain items) */
#pragma weak objc_allocateClassPair
#pragma weak objc_registerClassPair
#pragma weak class_addMethod
#include "mon_objc1.h"
extern double objc_msgSend_fpret(id self, SEL op, ...);
#define MSG_FP objc_msgSend_fpret
#define RECT_ENC "{_NSRect={_NSPoint=ff}{_NSSize=ff}}"
#define newClass(s, n) (objc_allocateClassPair ? objc_allocateClassPair(s, n, 0) : (Class)mon_objc1_class((void *)(s), n))
#define addMethod(c, s, i, t) do { if (objc_allocateClassPair) class_addMethod(c, s, i, t); \
	else mon_objc1_method((void *)(c), (void *)(s), (void *)(i), t); } while (0)
#define doneClass(c) do { if (objc_allocateClassPair) objc_registerClassPair(c); } while (0)
static int gClassic;                             /* 10.4: NSMenuItem has no setView: / setHidden: */
#else
#define MSG_FP objc_msgSend
#define RECT_ENC "{CGRect={CGPoint=dd}{CGSize=dd}}"
#define newClass(s, n) objc_allocateClassPair(s, n, 0)
#define addMethod(c, s, i, t) class_addMethod(c, s, i, t)
#define doneClass(c) objc_registerClassPair(c)
#endif
/* ---- AppKit ---- */
extern void NSBeep(void);
extern id NSFontAttributeName, NSForegroundColorAttributeName;

#include "mon_pods.h"
#define CAM7_APPLY
#include "cam7_glue.h"                   /* ui7m-b: CameraSaved to any UVC camera */
#define APP_ID "org.acer5920g.monitor"
#define AGENT "Library/LaunchAgents/" APP_ID ".plist"

/* layout of the info rows (points); 1.2: narrower and tighter (was 300 / 19 / 22, 13 pt) */
#define ROW_W   ((int)(288.0 * osMenuPt() / 12.0 + 0.5))   /* c7b M3: grows with the font, as LABEL_W */
static int th2Menu(void);                       /* acer-tahoe2: 1 on macOS 26+ */
static CGFloat osMenuPt(void);                  /* acer-osgeo1: the running OS's menu font size, 12-14 */
static int darwinMajor(void);
#define ROW_H   (th2Menu() ? 24 : darwinMajor() >= 20 ? 22 : (int)(osMenuPt() * 17.0 / 12.0 + 0.5))   /* acer-meas1: native rows, measured 22 on 15, 24 on 26 */
#define LBL_H   ((int)(osMenuPt() + 4.5))
#define LBL_Y   ((ROW_H - LBL_H) / 2)
#define HEAD_H  20
#define INSET_L 21                              /* lines up with the titles of ordinary menu items */
#define INSET_R 14
#define LABEL_W ((int)(134.0 * osMenuPt() / 12.0 + 0.5))                             /* 2.9.8: 116 cut "Temperature · power" (owner's 10.9.5 screenshot) */
#define FONT_SZ (osMenuPt())

extern void syslog(int, const char *, ...);
/* ---- Carbon hot keys (HIToolbox; tbd/HIToolbox.tbd) ---- */
typedef int32_t OSStatus;
typedef void *EventTargetRef, *EventHandlerRef, *EventHotKeyRef, *EventRef, *EventHandlerCallRef;
typedef struct { uint32_t eventClass, eventKind; } EventTypeSpec;
typedef struct { uint32_t signature, id; } EventHotKeyID;
typedef OSStatus (*EventHandlerProcPtr)(EventHandlerCallRef, EventRef, void *);
extern EventTargetRef GetApplicationEventTarget(void);
extern OSStatus InstallEventHandler(EventTargetRef, EventHandlerProcPtr, unsigned long, const EventTypeSpec *, void *,
	EventHandlerRef *);
extern OSStatus RegisterEventHotKey(uint32_t keyCode, uint32_t modifiers, EventHotKeyID hkid, EventTargetRef target,
	uint32_t options, EventHotKeyRef *out);
extern OSStatus GetEventParameter(EventRef, uint32_t name, uint32_t desiredType, uint32_t *actualType,
	unsigned long bufferSize, unsigned long *actualSize, void *outData);
#define kEventClassKeyboard     0x6B657962u     /* 'keyb' */
#define kEventHotKeyPressed     5
#define kEventParamDirectObject 0x2D2D2D2Du     /* '----' */
#define typeEventHotKeyID       0x686B6964u     /* 'hkid' */
#define kVK_F18 0x4F                            /* VoodooPS2 profile Acer5920G: e074 (blue "e") */
#define kVK_F19 0x50                            /*                              e073 (little-man key) */
#define kVK_F20 0x5A                            /* 1.8:                         e032 (Web key) */
#define kVK_MAILKEY 0x66                        /* 1.8: e06c (Mail key) -> the keycode a JIS keyboard's Eisu key has;
                                                   nothing else on this keyboard sends it */
extern CFStringRef LSCopyDefaultHandlerForURLScheme(CFStringRef scheme);     /* CoreServices (LaunchServices) */
#define CGSESSION "/System/Library/CoreServices/Menu Extras/User.menu/Contents/Resources/CGSession"

static SEL S(const char *n) { return sel_registerName(n); }
static id C(const char *n) { return objc_getClass(n); }
static id m0(id o, const char *s) { return ((id (*)(id, SEL))objc_msgSend)(o, S(s)); }
static id m1(id o, const char *s, id a) { return ((id (*)(id, SEL, id))objc_msgSend)(o, S(s), a); }
static id m2(id o, const char *s, id a, id b) { return ((id (*)(id, SEL, id, id))objc_msgSend)(o, S(s), a, b); }
static BOOL mB1(id o, const char *s, id a) { return ((BOOL (*)(id, SEL, id))objc_msgSend)(o, S(s), a); }
static void mBool(id o, const char *s, BOOL b) { ((void (*)(id, SEL, BOOL))objc_msgSend)(o, S(s), b); }
static void mLong(id o, const char *s, long v) { ((void (*)(id, SEL, long))objc_msgSend)(o, S(s), v); }
static long mGetLong(id o, const char *s) { return ((long (*)(id, SEL))objc_msgSend)(o, S(s)); }
static double mGetDouble(id o, const char *s) { return ((double (*)(id, SEL))MSG_FP)(o, S(s)); }
/* mDouble only for parameters that are double on every CPU (setDoubleValue:, setMinValue:, ...). A CGFloat parameter
   (setAlphaValue:, setCornerRadius:, ...) takes mFloat: on i386 CGFloat is a 4-byte float, and a double sent there is
   read as its low half (27 Nov, 3.3.1: the OSD window's alpha was 0 on 10.4 / 10.5, so no OSD ever showed there) */
static void mDouble(id o, const char *s, double v) { ((void (*)(id, SEL, double))objc_msgSend)(o, S(s), v); }
static void mSel(id o, const char *s, SEL v) { ((void (*)(id, SEL, SEL))objc_msgSend)(o, S(s), v); }
static id mFloat(id o, const char *s, CGFloat v) { return ((id (*)(id, SEL, CGFloat))objc_msgSend)(o, S(s), v); }
static id mRect(id o, const char *s, NSRect r) { return ((id (*)(id, SEL, NSRect))objc_msgSend)(o, S(s), r); }
static NSRect R(CGFloat x, CGFloat y, CGFloat w, CGFloat h) { NSRect r = {{x, y}, {w, h}}; return r; }
static id grey(CGFloat w) { return ((id (*)(id, SEL, CGFloat, CGFloat))objc_msgSend)(C("NSColor"), S("colorWithCalibratedWhite:alpha:"), w, 1.0); }
static int darwinMajor(void);
static const char *wifiText(const char *t) { static char b[160]; return mon_wifi_text(t, b, sizeof(b), darwinMajor()); }   /* airport7d */
/* 2.7: 10.10 and later can have a dark menu bar (10.10 - 10.13 "Use dark menu bar and Dock", 10.14 Dark Mode): the
   menu's text then has to be AppKit's label colours, which follow the menu's own look, and its icons template images.
   10.6 - 10.9 keep the fixed greys and the engraved glyph. */
static int flat(void) { return darwinMajor() >= 14; }
static id tgrey(CGFloat w) {
	if (!flat() || !((BOOL (*)(id, SEL, SEL))objc_msgSend)(C("NSColor"), S("respondsToSelector:"), S("secondaryLabelColor")))
		return grey(w);
	return m0(C("NSColor"), w <= 0.35 ? "labelColor" : w < 0.60 ? "secondaryLabelColor" : "tertiaryLabelColor");
}
static id tmpl(id img) {                       /* a template image on 10.10+ (drawn light in a dark menu) */
	if (img && flat())
		mBool(img, "setTemplate:", 1);
	return img;
}

/* the menu bar glyph. 2.8 (on request): preference MenuIcon (org.acer5920g.monitor, set in the pane's Lights &
   Keys tab, read again every 5 s):
     0 Automatic  - the e on the Acer boards, the D on the Dell ones
     1 e          - the e of the laptop's Empowering key (mon_eglyph.h: coverage masks made by eglyph/mkeglyph.py from
                    the owner's Acer_e_PrefPane icon), in the menu bar's own ink: dark grey on a white 1 px shadow
                    (the engraved look) on 10.4 - 10.9, a template image on 10.10+ (black, white in a dark menu bar)
     2 e, lit blue - the same e as the lit key: light to deep blue with a soft glow (10.4 - 10.9), flat blue (10.10+)
     3 D          - a bold D in a ring (the XPSSMC icon), same inks as 1
     4 classic e  - the bold system-font e of 2.7 and before
     5 letter     - 26 Nov: the maker's first letter in the D's ring (H on HP, L on Lenovo); Automatic on those
     6 - 10       - 26 Nov: cog, spanner, ellipsis, chevron, "x86" chip (shapeImage)
     11           - 2 Dec ("make I, Circled the default for acer"): the e circled (I, Old Standard Italic; Automatic on
                    the Acers). Styles 1 and 2 now use I.
     12 - 29      - 2 Dec 22:02 ("add all the acer icons"): the other e's of the previews, plain then circled, for
                    A Bodoni Moda, B EB Garamond, C Cormorant Garamond, D Crimson Pro, E Spectral, F Newsreader,
                    G Petrona, H Playfair Display, J Gentium Book Plus (the pane lists them under "Other e's...").
                    Masks from menubar/mkeglyph2.py (SIL OFL fonts in menubar/eglyph-fonts).
   Automatic (2 Dec, "the icon should also adapt to the machine"): Acer = 11, the 2007 - 2009 Dells = 3, a real Mac
   (MacintoshSMC tier) = 6, every other maker = 5 (its letter).
   18 x 18 pt; the e styles from an 18 px and, where the system has Retina support (10.7+), a 36 px bitmap.
   Highlighted (the menu open, 10.4 - 10.9 and the blue style) = white. */
#include "mon_eglyph.h"
#include "../common/ui_native.h"       /* ctl7f */
#include "ui_controls.h"                /* ctl7f: uiCtlGlass for the OSD */
#include "../common/ui_tahoe.h"         /* acer-tahoe1 */
static id ns(const char *utf8);
enum { INK_GREY, INK_BLUE, INK_WHITE, INK_TEMPLATE };
static id eRep(const unsigned char *cov, const unsigned char *glow, int px, int ink, int fl) {
	id rep = m0(C("NSBitmapImageRep"), "alloc");
	rep = ((id (*)(id, SEL, unsigned char **, long, long, long, long, BOOL, BOOL, id, long, long))objc_msgSend)(rep,
		S("initWithBitmapDataPlanes:pixelsWide:pixelsHigh:bitsPerSample:samplesPerPixel:hasAlpha:isPlanar:"
		"colorSpaceName:bytesPerRow:bitsPerPixel:"), 0, px, px, 8, 4, 1, 0, ns("NSCalibratedRGBColorSpace"), px * 4, 32);
	if (!rep)
		return 0;
	unsigned char *d = ((unsigned char *(*)(id, SEL))objc_msgSend)(rep, S("bitmapData"));
	int sh = px / 18;                              /* the engraved shadow: 1 pt below */
	for (int y = 0; y < px; y++) {                 /* row 0 = top, as the masks */
		double t = (double)y / (px - 1), r, g, b, gr = 255.0, gg = 255.0, gb = 255.0, gw = 0.0;
		if (ink == INK_WHITE)
			r = g = b = 255.0;
		else if (ink == INK_TEMPLATE)
			r = g = b = 0.0;
		else if (ink == INK_GREY)
			r = g = b = darwinMajor() == 8 ? 0.0 : 33.0;   /* 0.13: the 10.6 menu extras' ink; r1: Tiger's extras are plain black */
		else if (fl) {
			r = 24.0; g = 128.0; b = 245.0;
		} else {
			r = 90.0 - 70.0 * t; g = 185.0 - 75.0 * t; b = 255.0 - 20.0 * t;
			gr = 70.0; gg = 160.0; gw = 0.38;
		}
		for (int x = 0; x < px; x++) {
			double a = cov[y * px + x] / 255.0, w;
			if (ink == INK_BLUE)                   /* the glow shows only where the glyph does not cover */
				w = fl ? 0.0 : glow[y * px + x] / 255.0 * gw * (1.0 - a);
			else if (ink == INK_GREY && !fl && darwinMajor() != 8)   /* white shadow 1 pt below the glyph (r1: none on Tiger) */
				w = (y >= sh ? cov[(y - sh) * px + x] / 255.0 * 0.55 : 0.0) * (1.0 - a);
			else
				w = 0.0;
			unsigned char *q = d + (y * px + x) * 4;
			q[0] = (unsigned char)(r * a + gr * w + 0.5);   /* premultiplied */
			q[1] = (unsigned char)(g * a + gg * w + 0.5);
			q[2] = (unsigned char)(b * a + gb * w + 0.5);
			q[3] = (unsigned char)((a + w) * 255.0 + 0.5);
		}
	}
	NSSize pt = {18.0, 18.0};
	((void (*)(id, SEL, NSSize))objc_msgSend)(rep, S("setSize:"), pt);
	return rep;                                    /* +1 */
}
static id eImageM(const unsigned char *c18, const unsigned char *g18, const unsigned char *c36,
		const unsigned char *g36, int ink, int fl) {
	NSSize sz = {18.0, 18.0};
	id img = ((id (*)(id, SEL, NSSize))objc_msgSend)(m0(C("NSImage"), "alloc"), S("initWithSize:"), sz);
	id r = eRep(c18, g18 ? g18 : c18, 18, ink, fl);
	if (r) {
		m1(img, "addRepresentation:", r);
		m0(r, "release");
	}
	if (((BOOL (*)(id, SEL, SEL))objc_msgSend)(C("NSScreen"), S("instancesRespondToSelector:"), S("backingScaleFactor"))) {
		r = eRep(c36, g36 ? g36 : c36, 36, ink, fl);
		if (r) {
			m1(img, "addRepresentation:", r);
			m0(r, "release");
		}
	}
	return img;
}
static id eImage(int ink, int fl) {
	return eImageM(gE18, gE18glow, gE36, gE36glow, ink, fl);
}
/* the D in a ring (XPSSMC): generic shapes and the system font only */
static id dImage(const char *letter, id ink, int shadow) {   /* 26 Nov: any maker's letter, "D" before */
	NSSize sz = {18.0, 18.0};
	id img = ((id (*)(id, SEL, NSSize))objc_msgSend)(m0(C("NSImage"), "alloc"), S("initWithSize:"), sz);
	CFStringRef d = CFStringCreateWithCString(0, letter, kCFStringEncodingUTF8);
	id font = C("NSFont") && ((BOOL (*)(id, SEL, SEL))objc_msgSend)(C("NSFont"), S("respondsToSelector:"), S("systemFontOfSize:weight:")) ?
		((id (*)(id, SEL, CGFloat, CGFloat))objc_msgSend)(C("NSFont"), S("systemFontOfSize:weight:"), 10.5, 0.56) : 0;   /* heavy, 10.11+ */
	if (!font)
		font = mFloat(C("NSFont"), "boldSystemFontOfSize:", 10.5);
	MonHi hi;
	mon_hi_begin(&hi, img);
	do {
		for (int pass = shadow ? 0 : 1; pass < 2; pass++) {   /* 0: the white shadow 1 pt below, 1: the glyph */
			id c = pass ? ink : ((id (*)(id, SEL, CGFloat, CGFloat))objc_msgSend)(C("NSColor"), S("colorWithCalibratedWhite:alpha:"), 1.0, 0.55);
			CGFloat dy = pass ? 0.0 : -1.0;
			m0(c, "set");
			NSRect o = {{1.6, 1.6 + dy}, {14.8, 14.8}};
			id ring = ((id (*)(id, SEL, NSRect))objc_msgSend)(C("NSBezierPath"), S("bezierPathWithOvalInRect:"), o);
			((void (*)(id, SEL, CGFloat))objc_msgSend)(ring, S("setLineWidth:"), 1.7);
			m0(ring, "stroke");
			id keys[2] = {NSFontAttributeName, NSForegroundColorAttributeName};
			id vals[2] = {font, c};
			id attr = ((id (*)(id, SEL, id *, id *, unsigned long))objc_msgSend)(C("NSDictionary"),
				S("dictionaryWithObjects:forKeys:count:"), vals, keys, 2);
			NSSize ts = ((NSSize (*)(id, SEL, id))objc_msgSend)((id)d, S("sizeWithAttributes:"), attr);
			NSPoint at = {(sz.width - ts.width) / 2.0 + 0.3, (sz.height - ts.height) / 2.0 + 0.2 + dy};
			((void (*)(id, SEL, NSPoint, id))objc_msgSend)((id)d, S("drawAtPoint:withAttributes:"), at, attr);
		}
	} while (mon_hi_next(&hi));
	CFRelease(d);
	return img;
}
/* the e of 2.7 and before: a lowercase e in the bold system font; normal = dark grey on a white 1 pt shadow, alternate
   = white; on 10.10 and later a flat black template e (the system draws it black, white in a dark menu bar) */
static id classicImage(int highlighted, int fl) {
	NSSize sz = {18.0, 18.0};
	id img = ((id (*)(id, SEL, NSSize))objc_msgSend)(m0(C("NSImage"), "alloc"), S("initWithSize:"), sz);
	CFStringRef e = CFStringCreateWithCString(0, "e", kCFStringEncodingUTF8);
	int tiger = darwinMajor() == 8;                /* r1: 10.4's own menu extras are plain black, no engraving */
	id font = mFloat(C("NSFont"), "boldSystemFontOfSize:", fl ? 16.0 : 17.0);
	id keys[2] = {NSFontAttributeName, NSForegroundColorAttributeName};
	id vals[2] = {font, fl ? grey(0.0) : highlighted ? grey(1.0) : grey(tiger ? 0.0 : 0.13)};
	id attr = ((id (*)(id, SEL, id *, id *, unsigned long))objc_msgSend)(C("NSDictionary"),
		S("dictionaryWithObjects:forKeys:count:"), vals, keys, 2);
	NSSize ts = ((NSSize (*)(id, SEL, id))objc_msgSend)((id)e, S("sizeWithAttributes:"), attr);
	NSPoint at = {(sz.width - ts.width) / 2.0, (sz.height - ts.height) / 2.0 + 0.5};
	MonHi hi;
	mon_hi_begin(&hi, img);
	do {
		if (!highlighted && !fl && !tiger) {
			id vs[2] = {font, ((id (*)(id, SEL, CGFloat, CGFloat))objc_msgSend)(C("NSColor"), S("colorWithCalibratedWhite:alpha:"), 1.0, 0.55)};
			id sh = ((id (*)(id, SEL, id *, id *, unsigned long))objc_msgSend)(C("NSDictionary"),
				S("dictionaryWithObjects:forKeys:count:"), vs, keys, 2);
			NSPoint below = {at.x, at.y - 1.0};
			((void (*)(id, SEL, NSPoint, id))objc_msgSend)((id)e, S("drawAtPoint:withAttributes:"), below, sh);
		}
		((void (*)(id, SEL, NSPoint, id))objc_msgSend)((id)e, S("drawAtPoint:withAttributes:"), at, attr);
	} while (mon_hi_next(&hi));
	CFRelease(e);
	return img;
}
/* 26 Nov (#12, owner: menu bar icon choices "cog, spanner, ellipsis, chevron, OSx86-style"): plain vector shapes,
   18 x 18 pt, same inks as the D (dark grey on a white 1 pt shadow on 10.4 - 10.9, a template on 10.10+, white when
   highlighted). 6 cog, 7 spanner, 8 ellipsis, 9 chevron, 10 an "x86" chip badge (OSx86 style, no Apple logo). */
static const CGFloat kCog[32][2] = {{0.9952, -0.0980}, {0.9952, 0.0980}, {0.9569, 0.2903}, {0.8819, 0.4714}, {0.7730, 0.6344}, {0.6344, 0.7730}, {0.4714, 0.8819}, {0.2903, 0.9569}, {0.0980, 0.9952}, {-0.0980, 0.9952}, {-0.2903, 0.9569}, {-0.4714, 0.8819}, {-0.6344, 0.7730}, {-0.7730, 0.6344}, {-0.8819, 0.4714}, {-0.9569, 0.2903}, {-0.9952, 0.0980}, {-0.9952, -0.0980}, {-0.9569, -0.2903}, {-0.8819, -0.4714}, {-0.7730, -0.6344}, {-0.6344, -0.7730}, {-0.4714, -0.8819}, {-0.2903, -0.9569}, {-0.0980, -0.9952}, {0.0980, -0.9952}, {0.2903, -0.9569}, {0.4714, -0.8819}, {0.6344, -0.7730}, {0.7730, -0.6344}, {0.8819, -0.4714}, {0.9569, -0.2903}};
static id bpath(void) { return m0(C("NSBezierPath"), "bezierPath"); }
static void bmove(id p, CGFloat x, CGFloat y) { NSPoint q = {x, y}; ((void (*)(id, SEL, NSPoint))objc_msgSend)(p, S("moveToPoint:"), q); }
static void bline(id p, CGFloat x, CGFloat y) { NSPoint q = {x, y}; ((void (*)(id, SEL, NSPoint))objc_msgSend)(p, S("lineToPoint:"), q); }
static void bwidth(id p, CGFloat w) { ((void (*)(id, SEL, CGFloat))objc_msgSend)(p, S("setLineWidth:"), w); }
static void shapeDraw(int style, CGFloat dy, id ink) {
	m0(ink, "set");
	if (style == 6) {                              /* cog: 8 teeth, a hole in the middle */
		id p = bpath();
		for (int k = 0; k < 32; k++) {
			CGFloat r = (k % 4) < 2 ? 8.1 : 6.0;
			CGFloat x = 9.0 + r * kCog[k][0], y = 9.0 + dy + r * kCog[k][1];
			if (k == 0) bmove(p, x, y); else bline(p, x, y);
		}
		m0(p, "closePath");
		NSRect h = {{6.4, 6.4 + dy}, {5.2, 5.2}};
		((void (*)(id, SEL, NSRect))objc_msgSend)(p, S("appendBezierPathWithOvalInRect:"), h);
		mLong(p, "setWindingRule:", 1);            /* NSEvenOddWindingRule: the hole stays open */
		m0(p, "fill");
	} else if (style == 7) {                       /* spanner: open-end head and handle, at 45 degrees */
		id t = m0(C("NSAffineTransform"), "transform");
		((void (*)(id, SEL, CGFloat, CGFloat))objc_msgSend)(t, S("translateXBy:yBy:"), 9.0, 9.0 + dy);
		((void (*)(id, SEL, CGFloat))objc_msgSend)(t, S("rotateByDegrees:"), 45.0);
		id h = bpath();
		bmove(h, -7.4, 0.0);
		bline(h, 1.6, 0.0);
		bwidth(h, 2.7);
		mLong(h, "setLineCapStyle:", 1);           /* NSRoundLineCapStyle */
		id a = bpath();
		NSPoint c = {4.3, 0.0};
		((void (*)(id, SEL, NSPoint, CGFloat, CGFloat, CGFloat))objc_msgSend)(a,
			S("appendBezierPathWithArcWithCenter:radius:startAngle:endAngle:"), c, 2.55, 42.0, 318.0);
		bwidth(a, 2.5);
		mLong(a, "setLineCapStyle:", 0);           /* butt ends: square jaws */
		m1(h, "transformUsingAffineTransform:", t);
		m1(a, "transformUsingAffineTransform:", t);
		m0(h, "stroke");
		m0(a, "stroke");
	} else if (style == 8) {                       /* ellipsis: three dots */
		for (int i = 0; i < 3; i++) {
			NSRect o = {{2.4 + i * 5.0, 7.3 + dy}, {3.4, 3.4}};
			m0(((id (*)(id, SEL, NSRect))objc_msgSend)(C("NSBezierPath"), S("bezierPathWithOvalInRect:"), o), "fill");
		}
	} else if (style == 9) {                       /* chevron, pointing down like a menu's */
		id p = bpath();
		bmove(p, 4.2, 11.6 + dy);
		bline(p, 9.0, 6.8 + dy);
		bline(p, 13.8, 11.6 + dy);
		bwidth(p, 2.3);
		mLong(p, "setLineCapStyle:", 1);
		mLong(p, "setLineJoinStyle:", 1);          /* NSRoundLineJoinStyle */
		m0(p, "stroke");
	} else {                                       /* 10: "x86" on a chip with pins, the OSx86 look */
		NSRect b = {{1.8, 3.6 + dy}, {14.4, 10.8}};   /* inner 13 pt: room for "x86" at 6.2 pt */
		id r = ((BOOL (*)(id, SEL, SEL))objc_msgSend)(C("NSBezierPath"), S("respondsToSelector:"),
			S("bezierPathWithRoundedRect:xRadius:yRadius:")) ?           /* 10.5+; square corners on 10.4 */
			((id (*)(id, SEL, NSRect, CGFloat, CGFloat))objc_msgSend)(C("NSBezierPath"),
			S("bezierPathWithRoundedRect:xRadius:yRadius:"), b, 2.0, 2.0) :
			((id (*)(id, SEL, NSRect))objc_msgSend)(C("NSBezierPath"), S("bezierPathWithRect:"), b);
		bwidth(r, 1.3);
		m0(r, "stroke");
		id pins = bpath();
		for (int i = 0; i < 3; i++) {
			CGFloat x = 5.6 + i * 3.4;
			bmove(pins, x, 1.4 + dy); bline(pins, x, 3.6 + dy);
			bmove(pins, x, 14.4 + dy); bline(pins, x, 16.6 + dy);
		}
		bwidth(pins, 1.1);
		m0(pins, "stroke");
		CFStringRef t = CFStringCreateWithCString(0, "x86", kCFStringEncodingUTF8);
		id font = mFloat(C("NSFont"), "boldSystemFontOfSize:", 6.2);
		id keys[2] = {NSFontAttributeName, NSForegroundColorAttributeName};
		id vals[2] = {font, ink};
		id attr = ((id (*)(id, SEL, id *, id *, unsigned long))objc_msgSend)(C("NSDictionary"),
			S("dictionaryWithObjects:forKeys:count:"), vals, keys, 2);
		NSSize ts = ((NSSize (*)(id, SEL, id))objc_msgSend)((id)t, S("sizeWithAttributes:"), attr);
		NSPoint at = {(18.0 - ts.width) / 2.0, 9.0 - ts.height / 2.0 + dy};
		((void (*)(id, SEL, NSPoint, id))objc_msgSend)((id)t, S("drawAtPoint:withAttributes:"), at, attr);
		CFRelease(t);
	}
}
static id shapeImage(int style, id ink, int shadow) {
	NSSize sz = {18.0, 18.0};
	id img = ((id (*)(id, SEL, NSSize))objc_msgSend)(m0(C("NSImage"), "alloc"), S("initWithSize:"), sz);
	MonHi hi;
	mon_hi_begin(&hi, img);
	do {
		if (shadow)                                    /* the engraved look: white 1 pt below */
			shapeDraw(style, -1.0, ((id (*)(id, SEL, CGFloat, CGFloat))objc_msgSend)(C("NSColor"),
				S("colorWithCalibratedWhite:alpha:"), 1.0, 0.55));
		shapeDraw(style, 0.0, ink);
	} while (mon_hi_next(&hi));
	return img;                                    /* +1 */
}
static int gIconStyle = -1;                        /* the style the status item shows (MenuIcon resolved) */
static char sMaker;                                /* r1529y: the maker's letter for style 5, read once */
static int iconStyle(void) {
	int st = mon_pref_get_int("MenuIcon", 0, 29, 0);
	static int sAuto = -1;                         /* r1529y (A-APP-2): the automatic choice, worked out once (it was a
	                                                  full hardware scan every 5 s); not from gLapFam / gTier, which are
	                                                  set after the first applyIcon */
	if (st == 0 && sAuto < 0) {
		MonSysInfo si;
		mon_sysinfo(&si);
		int fam = mon_lap_family(si.lap);
		if (mon_lap_is_acer(si.lap) || (fam >= MON_FAM_5920G && fam <= MON_FAM_ACER_MV))
			sAuto = 11;                        /* 2 Dec: the circled e (I) */
		else if (fam == MON_FAM_DELL)
			sAuto = 3;
		else if (si.tier == MON_TIER_VINTAGE && !si.lap[0])
			sAuto = 6;                         /* a real Mac: no maker's mark of ours */
		else
			sAuto = 5;                         /* 26 Nov: HP, Lenovo, ... their letter */
		sMaker = mon_lap_maker(si.lap)[0];
	}
	return st == 0 ? sAuto : st;
}
/* +1 images for the status item; *alt = 0 when the normal one is a template (the system highlights it) */
static id glyphImage(int style, id *alt) {
	int fl = flat(), tiger = darwinMajor() == 8;   /* r1: on 10.4 a plain black image (eRep and classicImage test it too) */
	id img;
	*alt = 0;
	if (style == 2) {
		img = eImage(INK_BLUE, fl);
		*alt = eImage(INK_WHITE, fl);
	} else if (style == 3 || style == 5) {
		/* 5 (26 Nov): the maker's first letter in the same ring - H on HP, L on Lenovo, A on ASUS ... */
		char l[2] = {'D', 0};
		if (style == 5) {
			if (!sMaker) {                         /* r1529y: once */
				MonSysInfo si;
				mon_sysinfo(&si);
				sMaker = mon_lap_maker(si.lap)[0];
			}
			l[0] = sMaker;
		}
		img = dImage(l, grey(fl || tiger ? 0.0 : 0.13), !fl && !tiger);
		if (fl)
			mBool(img, "setTemplate:", 1);
		else
			*alt = dImage(l, grey(1.0), 0);
	} else if (style >= 6 && style <= 10) {
		img = shapeImage(style, grey(fl || tiger ? 0.0 : 0.13), !fl && !tiger);
		if (fl)
			mBool(img, "setTemplate:", 1);
		else
			*alt = shapeImage(style, grey(1.0), 0);
	} else if (style >= 11 && style <= 29) {
		static const unsigned char *m[19][2] = { {gEIc18, gEIc36},
			{gEA18, gEA36}, {gEAc18, gEAc36}, {gEB18, gEB36}, {gEBc18, gEBc36}, {gEC18, gEC36}, {gECc18, gECc36},
			{gED18, gED36}, {gEDc18, gEDc36}, {gEE18, gEE36}, {gEEc18, gEEc36}, {gEF18, gEF36}, {gEFc18, gEFc36},
			{gEG18, gEG36}, {gEGc18, gEGc36}, {gEH18, gEH36}, {gEHc18, gEHc36}, {gEJ18, gEJ36}, {gEJc18, gEJc36} };
		const unsigned char *c18 = m[style - 11][0], *c36 = m[style - 11][1];
		img = eImageM(c18, 0, c36, 0, fl ? INK_TEMPLATE : INK_GREY, fl);
		if (fl)
			mBool(img, "setTemplate:", 1);
		else
			*alt = eImageM(c18, 0, c36, 0, INK_WHITE, fl);
	} else if (style == 4) {
		img = classicImage(0, fl);
		if (fl)
			mBool(img, "setTemplate:", 1);
		else
			*alt = classicImage(1, 0);
	} else {
		img = eImage(fl ? INK_TEMPLATE : INK_GREY, fl);
		if (fl)
			mBool(img, "setTemplate:", 1);
		else
			*alt = eImage(INK_WHITE, fl);
	}
	return img;
}
static id gItem;
static void applyIcon(int force) {                 /* on start, and when the pane changed MenuIcon */
	int st = iconStyle();
	if (!force && st == gIconStyle)
		return;
	gIconStyle = st;
	id alt, img = glyphImage(st, &alt);
	m1(gItem, "setImage:", img);                   /* the status item keeps them */
	m1(gItem, "setAlternateImage:", alt);
	m0(img, "release");
	if (alt)
		m0(alt, "release");
}

/* autoreleased NSString (CFString is toll-free bridged) */
static id ns(const char *utf8) {
	CFStringRef s = CFStringCreateWithCString(0, utf8, kCFStringEncodingUTF8);
	if (!s)
		s = CFStringCreateWithCString(0, "?", kCFStringEncodingUTF8);
	return m0((id)s, "autorelease");
}

static id gSdValue, gSdEject, gSdItemRow;          /* 2.7 */
static char gSdMnt[256];
static id gTarget, gItem, gMenu, gValue[MON_ROWS], gFan[5], gFanParent, gRadioParent[2], gRadio[2][3], gLed[3], gLogin,
	gShowItem, gBright, gPinParent, gPin[MON_LED_GPIO_ITEMS], gLightsParent, gLightsOff;
static MonReadings gR;
/* 26 Nov: LaptopSMC (our HP / Lenovo driver): its submenu, titled with the kind ("ThinkPad", "IdeaPad", "HP") */
static MonLaptop gL;
static id gLapItem, gLapPerfHdr, gLapPerf[3], gLapChgHdr, gLapChg[3], gLapInhibit, gLapDischarge, gLapKbdHdr, gLapKbd[3],
	gLapIdea[4], gLapSep[3];
static int gLapPerfApplied;
static int gLapPolApplied;                 /* hpx7g */
static int gLapFanApplied;                 /* ui7m-b */
static id gCtlSep;                                 /* 26 Nov: the separator under the controls */
static int gAcerTree = 1;                          /* the Acer / Dell laptops of SMC5920G's tree (not a real Mac) */
/* 3.3.5 (2 Dec, Others logs: the Acer keys, the 5920G subwoofer probe and AirPods polling ran on the HP x360, the
   Inspiron 1525 and a real MacBook7,1): MON_FAM_* of this machine's profile, -1 = none; the tier of mon_sysinfo */
static int gLapFam = -1, gTier = MON_TIER_ASPIRE;
static int gIs8730;                               /* a8730g-app1 */
/* r1529v (owner: every feature only where the machine has it): an Acer laptop of SMC5920G's tree with SMC5920G itself
   loaded (AspireSMC tier). A real Mac (MacintoshSMC), LegacySMC, LaptopSMC or any other maker gets no Acer launch keys,
   no subwoofer and no VoodooHDA defaults. Set once in main() from mon_sysinfo, before any of them can start. */
static int gAcerHere;
/* r1529v review: an Acer laptop of SMC5920G's tree, SMC5920G loaded or not (never a real Mac: gLapFam is -1 there). The
   subwoofer (AppleALC's user client) and the VoodooHDA defaults need no SMC5920G, so they go by this */
static int gAcerLap;
static int gNmKind = MON_NM_HACK;                  /* 3.0: mon_names.h kind of this machine (for the log) */
static int gOpen, gTicks, gWantFan = -1, gFanApplied, gWantLed = -1, gLedApplied, gWantPin = -1, gPinApplied, gShowReadings = 1 /* ui7m-b2: on by default */,
	gBrightSent = -1, gKbdReset, gKbdOff;   /* r1529y: gKbdReset = a KbdLedMask left by an older build; gKbdOff = All
	                                           Lights Off had the keyboard lights off (KbdLightsOff), set again once */
static double gBrightHold;                       /* the slider is the user's until then (dragging, ACPIBacklight's fade) */
static id gBrightIt, gBrightWhy;                 /* bri7e: the slider's menu item; the line shown in its place on 10.5 */
static id gBrightSep;                            /* r1: the separator under the slider, hidden with it when nothing shows above */
static id gAvailIt;                              /* r1: Show Unavailable Items (Debug View, or while it is ticked) */
static int gDbgView;                             /* r1: debugView() as refresh() last read it, once per pass */
/* F-consistency#14: the system's own word for its settings window: "Settings" from macOS 13, "Preferences" before */
static const char *settingsWord(void) { return darwinMajor() >= 22 ? "Settings" : "Preferences"; }

static id addItem(id menu, const char *title, const char *action, long tag) {
	id it = m0(C("NSMenuItem"), "alloc");
	it = ((id (*)(id, SEL, id, SEL, id))objc_msgSend)(it, S("initWithTitle:action:keyEquivalent:"), ns(title),
		action ? S(action) : (SEL)0, ns(""));
	if (action)
		m1(it, "setTarget:", gTarget);
	mLong(it, "setTag:", tag);
	mBool(it, "setEnabled:", 1);
	m1(menu, "addItem:", it);
	m0(it, "release");                         /* the menu holds it */
	return it;
}

/* r1: the hover text of a menu item or a view (setToolTip: is in 10.4 for both) */
static id setTip(id it, const char *tip) { m1(it, "setToolTip:", ns(tip)); return it; }

static void addSeparator(id menu) { m1(menu, "addItem:", m0(C("NSMenuItem"), "separatorItem")); }

/* tiger-sethidden (shots7f D): NSMenuItem setHidden: is 10.5+. On 10.4 (gClassic) a hidden item is taken out of its
   menu and put back at its own place, with NSMenu calls 10.4 has (itemAtIndex:, removeItemAtIndex:, addItem:). Each
   item is noted the first time it is hidden or shown: its menu and its index in the full menu (the items taken out
   before it counted back in), so the order never changes. */
#ifdef __i386__
#define CL_MAX 96
static struct { id it, menu; long at; int out; } gCl[CL_MAX];
static int gClN;
static id clAt(id menu, long i) { return ((id (*)(id, SEL, long))objc_msgSend)(menu, S("itemAtIndex:"), i); }
#endif
static void itemHide(id it, BOOL hide) {
	if (!it)
		return;
#ifdef __i386__
	if (gClassic) {
		int k = 0;
		while (k < gClN && gCl[k].it != it)
			k++;
		if (k == gClN) {
			id menu = ((BOOL (*)(id, SEL, SEL))objc_msgSend)(it, S("respondsToSelector:"), S("menu")) ? m0(it, "menu") : 0;
			if (!menu || gClN == CL_MAX)
				return;
			long at = mGetLong(menu, "numberOfItems");
			while (--at >= 0 && clAt(menu, at) != it)
				;
			if (at < 0)
				return;
			for (long lo = -1;;) {                 /* the taken-out items of this menu at or before it, lowest first */
				long nx = -1;
				for (int j = 0; j < gClN; j++)
					if (gCl[j].menu == menu && gCl[j].out && gCl[j].at > lo && (nx < 0 || gCl[j].at < nx))
						nx = gCl[j].at;
				if (nx < 0 || nx > at)
					break;
				at++;
				lo = nx;
			}
			gCl[k].it = it;
			gCl[k].menu = menu;
			gCl[k].at = at;
			gCl[k].out = 0;
			gClN++;
		}
		if (gCl[k].out == (hide != 0))
			return;
		if (hide) {
			long n = mGetLong(gCl[k].menu, "numberOfItems");
			while (--n >= 0 && clAt(gCl[k].menu, n) != it)
				;
			if (n < 0)
				return;
			m0(it, "retain");
			mLong(gCl[k].menu, "removeItemAtIndex:", n);
		} else {
			long at = gCl[k].at;
			for (int j = 0; j < gClN; j++)
				if (gCl[j].menu == gCl[k].menu && gCl[j].out && gCl[j].at < gCl[k].at)
					at--;
			id menu = gCl[k].menu, tail[256];
			long n = mGetLong(menu, "numberOfItems"), t = 0;
			if (n - at > 256)
				return;
			while (n > at) {         /* the items after its place come off, it goes on, they go back */
				tail[t] = m0(clAt(menu, --n), "retain");
				mLong(menu, "removeItemAtIndex:", n);
				t++;
			}
			m1(menu, "addItem:", it);
			m0(it, "release");
			while (t > 0) {
				m1(menu, "addItem:", tail[--t]);
				m0(tail[t], "release");
			}
		}
		gCl[k].out = hide != 0;
		return;
	}
#endif
	mBool(it, "setHidden:", hide);
}

static id newMenu(const char *title) {
	id m = m1(m0(C("NSMenu"), "alloc"), "initWithTitle:", ns(title));
	mBool(m, "setAutoenablesItems:", 0);
	return m;
}

/* a label: no bezel, no background, not editable or selectable */
static id label(id view, NSRect r, const char *text, id font, id color, long align) {
	id f = mRect(m0(C("NSTextField"), "alloc"), "initWithFrame:", r);
	mBool(f, "setBezeled:", 0);
	mBool(f, "setDrawsBackground:", 0);
	mBool(f, "setEditable:", 0);
	mBool(f, "setSelectable:", 0);
	m1(f, "setFont:", font);
	m1(f, "setTextColor:", color);
	mLong(f, "setAlignment:", align);              /* 0 left, 1 right (NSRightTextAlignment) */
	mLong(m0(f, "cell"), "setLineBreakMode:", 4);  /* NSLineBreakByTruncatingTail */
	m1(f, "setStringValue:", ns(text));
	m1(view, "addSubview:", f);
	m0(f, "release");
	return f;
}

/* menu item whose view is v (views in menus never highlight) */
static id gLastViewItem;
static void addViewItem(id menu, id v) {
	id it = addItem(menu, "", 0, 0);
	m1(it, "setView:", v);
	m0(v, "release");
	gLastViewItem = it;
}

/* section header: a 13-point icon (mon_draw.c) and the title in small bold caps */
#ifdef __i386__
static id gRowItem[MON_ROWS];                    /* gClassic: the rows are plain disabled items, "Label  value" */
#endif
static void addHeader(id menu, const char *text, int icon) {
#ifdef __i386__
	if (gClassic) {
		gLastViewItem = addItem(menu, text, 0, 0);   /* tiger-sethidden: gHdrIt goes with its rows on 10.4 too */
		mBool(gLastViewItem, "setEnabled:", 0);
		return;
	}
#endif
	id v = mRect(m0(C("NSView"), "alloc"), "initWithFrame:", R(0, 0, ROW_W, HEAD_H));
	mLong(v, "setAutoresizingMask:", 2);           /* NSViewWidthSizable */
	id iv = mRect(m0(C("NSImageView"), "alloc"), "initWithFrame:", R(INSET_L - 2, 3, 13, 13));
	id img = tmpl((id)mon_icon_image(icon, 13.0, 0.47));
	const char *sym = icon == MON_ICON_CPU ? "cpu" : icon == MON_ICON_GPU ? "display" : icon == MON_ICON_FAN ? "fan" :
		icon == MON_ICON_BATTERY ? "battery.100" : icon == MON_ICON_SYSTEM ? "laptopcomputer" :
		!strcmp(text, "Keep Awake") ? "cup.and.saucer" : 0;
	id sf = sym && ui_ctlDarwin() >= 20 ? uiCtlSymbol(sym, img, text) : 0;   /* ctl7f: SF Symbol on 11+ */
	m1(iv, "setImage:", sf ? sf : img);
	if (img)
		m0(img, "release");
	mLong(iv, "setImageScaling:", sf ? 0 : 2);     /* a symbol: proportionally down into 13 pt; ours: NSImageScaleNone */
	m1(v, "addSubview:", iv);
	m0(iv, "release");
	label(v, R(INSET_L + 15, 2, ROW_W - INSET_L - 15 - INSET_R, 14), text, mFloat(C("NSFont"), "boldSystemFontOfSize:", 11.0),
		  tgrey(0.47), 0);
	addViewItem(menu, v);
}

static id rdFont(CGFloat size, int bold);        /* mon_readings.inc: the system font with digits of one width (10.11+) */
/* 2.7: a row that is not one of mon_model's (the SD card) */
static id addTextRow(id menu, const char *name) {
#ifdef __i386__
	if (gClassic) {
		gSdItemRow = addItem(menu, name, 0, 0);
		mBool(gSdItemRow, "setEnabled:", 0);
		setTip(gSdItemRow, "Whether a card is in the SD card slot, and its size.");
		return 0;
	}
#endif
	id v = mRect(m0(C("NSView"), "alloc"), "initWithFrame:", R(0, 0, ROW_W, ROW_H));
	mLong(v, "setAutoresizingMask:", 2);
	id l = label(v, R(INSET_L - 2, LBL_Y, LABEL_W, LBL_H), name, mFloat(C("NSFont"), "systemFontOfSize:", FONT_SZ), tgrey(0.42), 0);
	mLong(l, "setAutoresizingMask:", 4);
	id val = label(v, R(INSET_L + LABEL_W - 12, LBL_Y, ROW_W - INSET_L - LABEL_W - INSET_R + 12, LBL_H), "\xE2\x80\x94",
		rdFont(FONT_SZ, 0), tgrey(0.0), 1);       /* r1: a value that changes keeps its place (digits of one width) */
	mLong(val, "setAutoresizingMask:", 1);
	setTip(v, "Whether a card is in the SD card slot, and its size.");
	addViewItem(menu, v);
	gSdItemRow = gLastViewItem;
	return val;
}

/* 3.3.5 (on request): a reading row that has
   shown no value in its first three refreshes is hidden, and comes back the moment one appears (a battery put in);
   a section header goes with its last row. The same machine data the pane uses decides, so a Dell with
   SMCDellSensors keeps its fan row, an HP / Lenovo its LaptopSMC values, a real Mac its own SMC's. */
static id gRowIt[MON_ROWS], gHdrIt[4];
static int gRowSeen[MON_ROWS], gRefreshes;
/* r1 (owner, 23 Dec: test and expert readings in Debug View only): the System header (it goes when its rows and the SD
   card row are hidden) and the Turbo row's label (outside Debug View that row only says "Slowed to cool down") */
static id gSysHdr, gTurboLbl;
static int gSdRowOn = 1;                         /* the SD card row shows (sdLine) */
/* r1: the hover text of a reading row; slow = the Turbo row while it says "Slowed to cool down" */
static const char *rowTip(int row, int slow) {
	switch (row) {
		case R_CPU_TEMP: return "How hot the processor is now.";
		case R_CPU_CLOCK: return "The processor\xE2\x80\x99s speed now and how busy it is.";
		case R_CPU_TURBO: return slow ? "The processor is running slower to cool down. Check that the vents are clear." :
			"Seconds in Turbo and seconds slowed down to cool; the speed limit while slowed.";
		case R_CPU_VOLT: return "The processor\xE2\x80\x99s core voltage, worked out from its VID code.";
		case R_GPU_TEMP: return "How hot the graphics chip is now.";
		case R_GPU_CLOCK: return "Graphics clocks in MHz: core \xC2\xB7 shader \xC2\xB7 memory.";
		case R_FAN: return "How fast the fan is turning now.";
		case R_FAN_EC: return "The fan level in use, your minimum, and the sensor beside the processor.";
		case R_BAT_HEALTH: return "How much of its original capacity the battery still holds, and its charge cycles.";
		case R_BAT_POWER: return "The battery\xE2\x80\x99s temperature and the power going in (+) or out (\xE2\x88\x92).";
		case R_SSD: return "Whether the disk\xE2\x80\x99s link power saving (SATA LPM) is on.";
		case R_WAKE: return "How the last wake from sleep went.";
		default: return "";
	}
}
static void addRow(id menu, int row) {
#ifdef __i386__
	if (gClassic) {
		gRowItem[row] = addItem(menu, mon_row_label(row), 0, 0);
		mBool(gRowItem[row], "setEnabled:", 0);
		mLong(gRowItem[row], "setIndentationLevel:", 1);
		gRowIt[row] = gRowItem[row];               /* tiger-sethidden: hidden without a value on 10.4 too */
		setTip(gRowItem[row], rowTip(row, 0));
		return;
	}
#endif
	id v = mRect(m0(C("NSView"), "alloc"), "initWithFrame:", R(0, 0, ROW_W, ROW_H));
	mLong(v, "setAutoresizingMask:", 2);
	id l = label(v, R(INSET_L - 2, LBL_Y, LABEL_W, LBL_H), mon_row_label(row), mFloat(C("NSFont"), "systemFontOfSize:", FONT_SZ),
				 tgrey(0.42), 0);
	mLong(l, "setAutoresizingMask:", 4);           /* NSViewMaxXMargin */
	if (row == R_CPU_TURBO)
		gTurboLbl = l;
	gValue[row] = label(v, R(INSET_L + LABEL_W - 12, LBL_Y, ROW_W - INSET_L - LABEL_W - INSET_R + 12, LBL_H), "\xE2\x80\x94",
						rdFont(FONT_SZ, 0), tgrey(0.0), 1);   /* r1: digits of one width, the value does not jiggle */
	mLong(gValue[row], "setAutoresizingMask:", 1); /* NSViewMinXMargin: stays right-aligned if the menu widens */
	setTip(v, rowTip(row, 0));
	addViewItem(menu, v);
	gRowIt[row] = gLastViewItem;
}

/* an image view showing a sun of the given size (points), centred at y = mid */
static id sun(id view, CGFloat x, CGFloat mid, CGFloat size, long mask) {
	id iv = mRect(m0(C("NSImageView"), "alloc"), "initWithFrame:", R(x, mid - size / 2.0, size, size));
	id img = tmpl((id)mon_sun_image(size, 0.42));
	/* r1: the system's own suns on 11+, as the section headers take their symbols (addHeader); ours before and as the fallback */
	id sf = ui_ctlDarwin() >= 20 ? uiCtlSymbol(size < 16 ? "sun.min" : "sun.max", img, "Brightness") : 0;
	m1(iv, "setImage:", sf ? sf : img);
	if (img)
		m0(img, "release");
	mLong(iv, "setImageScaling:", sf ? 0 : 2);       /* a symbol: proportionally down into its box; ours: NSImageScaleNone */
	mLong(iv, "setAutoresizingMask:", mask);
	m1(view, "addSubview:", iv);
	m0(iv, "release");
	return iv;
}

/* small sun, slider, large sun (built-in panel, 0-100 %): the first item of the menu. 1.8: a regular-size slider
   across the menu, the size of the system's own volume slider */
#define BRIGHT_H 36
static void addBrightRow(id menu) {
#ifdef __i386__
	if (gClassic) {                              /* 10.4: the slider is in the pane (Fn + arrows work as always) */
		gBrightWhy = addItem(menu, "Screen Brightness Isn\xE2\x80\x99t Available", 0, 0);   /* shots7f D: the reason, a plain item; r1: plain words */
		mBool(gBrightWhy, "setEnabled:", 0);
		setTip(gBrightWhy, "The support that sets screen brightness isn\xE2\x80\x99t running.");
		itemHide(gBrightWhy, 1);
		return;
	}
#endif
	id v = mRect(m0(C("NSView"), "alloc"), "initWithFrame:", R(0, 0, ROW_W, BRIGHT_H));
	mLong(v, "setAutoresizingMask:", 2);
	sun(v, INSET_L - 3, BRIGHT_H / 2.0, 14.0, 4);
	gBright = mRect(m0(C("NSSlider"), "alloc"), "initWithFrame:", R(INSET_L + 17, 7, ROW_W - INSET_L - 17 - INSET_R - 27, 22));
	/* VoiceOver: "Brightness, slider" */
	m2(m0(gBright, "cell"), "accessibilitySetOverrideValue:forAttribute:", ns("Brightness"), ns("AXDescription"));
	mDouble(gBright, "setMinValue:", 0.0);
	setTip(gBright, "Sets how bright the built-in screen is.");
	mDouble(gBright, "setMaxValue:", 100.0);
	mBool(gBright, "setContinuous:", 1);
	m1(gBright, "setTarget:", gTarget);
	mSel(gBright, "setAction:", S("brightness:"));
	mBool(gBright, "setEnabled:", 0);
	mLong(gBright, "setAutoresizingMask:", 2);
	m1(v, "addSubview:", gBright);
	m0(gBright, "release");                          /* the view holds it; the menu holds the view */
	sun(v, ROW_W - INSET_R - 21, BRIGHT_H / 2.0, 21.0, 1);
	addViewItem(menu, v);
	/* bri7e: 10.5 and older without a brightness (no display parameter, no ACPIBacklightPanel): the reason in the
	   slider's place, not a greyed slider that says nothing. Both are looked at again at every menu open. */
	gBrightIt = gLastViewItem;
	gBrightWhy = addItem(menu, "Screen Brightness Isn\xE2\x80\x99t Available", 0, 0);
	mBool(gBrightWhy, "setEnabled:", 0);
	setTip(gBrightWhy, "The support that sets screen brightness isn\xE2\x80\x99t running.");
	itemHide(gBrightWhy, 1);
}

static int na(int v) { return v == MON_NA; }
static int imax2(int a, int b) { return na(a) ? b : na(b) ? a : a > b ? a : b; }

static void agentPath(char *out, size_t n) {
	const char *home = getenv("HOME");
	snprintf(out, n, "%s/%s", home ? home : "", AGENT);
}

/* c7d: 10.4 has no per-user LaunchAgents. Its login items are loginwindow's AutoLaunchedApplicationDictionary: the user's
   own list, and one for all accounts (/Library/Preferences), where install-acer-extras puts this app. to: -1 only look,
   0 take every entry of this app out of the user's list, 1 add it there. Answer: 1 in the user's list, 2 in the one for
   all accounts (c7e: only looked at, never changed or copied), 3 both.
   NSMutableArray is toll-free CFArray (as mon_pods.c): no CFArray stubs. */
static int login104(int to) {
	extern void *dlsym(void *, const char *);
	CFTypeRef (*get)(CFStringRef, CFStringRef, CFStringRef, CFStringRef) =
		(CFTypeRef (*)(CFStringRef, CFStringRef, CFStringRef, CFStringRef))dlsym((void *)-2, "CFPreferencesCopyValue");
	void (*set)(CFStringRef, CFTypeRef, CFStringRef, CFStringRef, CFStringRef) =
		(void (*)(CFStringRef, CFTypeRef, CFStringRef, CFStringRef, CFStringRef))dlsym((void *)-2, "CFPreferencesSetValue");
	Boolean (*sync)(CFStringRef, CFStringRef, CFStringRef) =
		(Boolean (*)(CFStringRef, CFStringRef, CFStringRef))dlsym((void *)-2, "CFPreferencesSynchronize");
	CFStringRef *cu = (CFStringRef *)dlsym((void *)-2, "kCFPreferencesCurrentUser"), *ah = (CFStringRef *)dlsym((void *)-2,
		"kCFPreferencesAnyHost"), *au = (CFStringRef *)dlsym((void *)-2, "kCFPreferencesAnyUser"),
		*ch = (CFStringRef *)dlsym((void *)-2, "kCFPreferencesCurrentHost");
	if (!get || !set || !sync || !cu || !ah || !au || !ch)
		return 0;
	CFStringRef k = CFStringCreateWithCString(0, "AutoLaunchedApplicationDictionary", kCFStringEncodingUTF8);
	CFStringRef a = CFStringCreateWithCString(0, "loginwindow", kCFStringEncodingUTF8);
	id me = m0(m0(C("NSBundle"), "mainBundle"), "bundlePath"), arr = m0(m0(C("NSMutableArray"), "alloc"), "init");
	int on = 0;
	for (int all = 0; all < 2 && k && a && me && arr; all++) {
		CFStringRef u = all ? *au : *cu, h = all ? *ch : *ah;
		sync(a, u, h);
		id old = (id)get(k, a, u, h);
		int list = old && ((BOOL (*)(id, SEL, id))objc_msgSend)(old, S("isKindOfClass:"), C("NSArray"));
		for (long i = 0, c = list ? mGetLong(old, "count") : 0; i < c; i++) {
			id e = ((id (*)(id, SEL, unsigned long))objc_msgSend)(old, S("objectAtIndex:"), (unsigned long)i);
			id p = ((BOOL (*)(id, SEL, id))objc_msgSend)(e, S("isKindOfClass:"), C("NSDictionary")) ? m1(e, "objectForKey:", ns("Path")) : 0;
			if (p && ((BOOL (*)(id, SEL, id))objc_msgSend)(p, S("isEqual:"), me))
				on |= all ? 2 : 1;
			else if (!all)
				((void (*)(id, SEL, id))objc_msgSend)(arr, S("addObject:"), e);
		}
		if (!all && to >= 0 && (list || !old)) {       /* a value that is no list is not ours to replace */
			if (to) {
				id d = m0(C("NSMutableDictionary"), "dictionary");
				((void (*)(id, SEL, id, id))objc_msgSend)(d, S("setObject:forKey:"),
					((id (*)(id, SEL, BOOL))objc_msgSend)(C("NSNumber"), S("numberWithBool:"), 0), ns("Hide"));
				((void (*)(id, SEL, id, id))objc_msgSend)(d, S("setObject:forKey:"), me, ns("Path"));
				((void (*)(id, SEL, id))objc_msgSend)(arr, S("addObject:"), d);
			}
			set(k, (CFTypeRef)arr, a, u, h);
			sync(a, u, h);
			on = to;
		}
		if (old) CFRelease((CFTypeRef)old);
	}
	if (arr) m0(arr, "release");
	if (k) CFRelease(k);
	if (a) CFRelease(a);
	return on;
}
static void loginSay(const char *title, const char *text) {
	id al = m0(m0(C("NSAlert"), "alloc"), "init");
	if (!al)
		return;
	m1(al, "setMessageText:", ns(title));
	m1(al, "setInformativeText:", ns(text));
	mBool(m0(C("NSApplication"), "sharedApplication"), "activateIgnoringOtherApps:", 1);
	m0(al, "runModal");
	m0(al, "release");
}

static id gPodsItem, gPodsMode[5], gPodsCa, gPodsEar, gPodsRoute;
static id gPodsLeft, gPodsWorn, gPodsConn, gPodsSeen, gPodsSeen2;   /* 2.9.8, second round: time left, worn today; Connect <name>;
                                                       26 Nov: "Last connected at 17:05: L 80 %, ..." */
/* r1529v (AirPods idea 1): "Recent Connections", the last 5 (PodsHistory): in the AirPods menu while they are connected
   (0) and under "Last connected" while they are away (1). Filled only while the menu is open. */
static id gPodsHistItem[2], gPodsHist[2][5];
static void histFill(int w, int show) {
	if (!gPodsHistItem[w] || !gOpen)
		return;
	int any = 0;
	for (int i = 0; i < 5; i++) {
		char t[96];
		int ok = show && pods_history_short(i, t, sizeof(t));
		itemHide(gPodsHist[w][i], !ok);
		if (ok) {
			m1(gPodsHist[w][i], "setTitle:", ns(t));
			any = 1;
		}
	}
	itemHide(gPodsHistItem[w], !any);
}
/* 2.9.6: the AirPods line opens a menu, as the Bluetooth / volume menu of a newer Mac does: noise control (Off only
   where the firmware allows it; the app allows it first), Conversation Awareness, pause on take-out, sound on put-in. */
/* r1: mon_pods.c writes its status lines in sentence case, right for the help tag they also are (mon_podsbar.inc); as
   menu items they take title case like their neighbours: "About 3 h Left", "Worn Today: 2 h", "Last Connected at 17:05" */
static void podsTitleCase(char *t) {
	size_t n = strlen(t);
	if (!strncmp(t, "Last connected", 14))
		t[5] = 'C';
	else if (!strncmp(t, "Worn today", 10))
		t[5] = 'T';
	else if (n > 5 && !strcmp(t + n - 5, " left"))
		t[n - 4] = 'L';
}
static void podsSub(PodsState *p) {
	if (!gPodsMode[1])
		return;
	for (int m = 1; m <= 4; m++) {                 /* adaptive7b: Adaptive only on AirPods that have it (pods_adaptive) */
		itemHide(gPodsMode[m], m == 4 && pods_adaptive(p) <= 0);
		mLong(gPodsMode[m], "setState:", p->mode == m);
	}
	itemHide(gPodsCa, p->ca == 0);
	mLong(gPodsCa, "setState:", p->ca == 1);
	mLong(gPodsEar, "setState:", pods_earpause_get());
	mLong(gPodsRoute, "setState:", pods_earroute_get());
	char t[64];                                    /* 2.9.8, second round */
	pods_left_text(p, t, sizeof(t));
	podsTitleCase(t);
	itemHide(gPodsLeft, !t[0]);
	if (t[0])
		m1(gPodsLeft, "setTitle:", ns(t));
	pods_worn_text(p, t, sizeof(t));
	podsTitleCase(t);
	itemHide(gPodsWorn, !t[0]);
	if (t[0])
		m1(gPodsWorn, "setTitle:", ns(t));
	histFill(0, 1);                                /* r1529v */
}
static void podsLine(void) {
	PodsState p;
	char t[120], part[3][24];
	static const char *nm[3] = {"L", "R", "Case"};
	pods_get(&p);
	if (!gPodsItem)
		return;
	itemHide(gPodsItem, p.link != 2);
	if (gPodsConn) {                               /* 2.9.8, second round: Connect, as a newer Mac's Bluetooth menu has it */
		char pn[48], ct[80];
		int paired = pods_pair_name(pn, sizeof(pn));
		itemHide(gPodsConn, p.link != 0 || paired <= 0 || !pn[0]);
		if (p.link == 0 && paired > 0 && pn[0]) {
			snprintf(ct, sizeof(ct), "Connect %s", pn);
			m1(gPodsConn, "setTitle:", ns(ct));
		}
		if (gPodsSeen) {
			char st[96];
			int seen = p.link == 0 && paired > 0 && pods_seen_text(st, sizeof(st));
			/* 3.3.5 (on request): two short
			   lines, "Last connected at 17:05" and the levels under it, so the menu keeps its usual width */
			char *lv = seen ? strstr(st, ": ") : 0;
			if (lv)
				*lv = 0, lv += 2;
			itemHide(gPodsSeen, !seen);
			itemHide(gPodsSeen2, !lv);
			histFill(1, seen);                     /* r1529v */
			if (seen) {
				podsTitleCase(st);                 /* r1: "Last Connected at 17:05" */
				m1(gPodsSeen, "setTitle:", ns(st));
			}
			if (lv) {
				char l2[64];
				size_t k = 0;                      /* shots7f M05: indented by the menu (level 1), not by spaces */
				for (const char *q = lv; *q && k + 4 < sizeof(l2); q++)
					if (q[0] == ',' && q[1] == ' ')            /* "L 80 %, R 75 %" -> "L 80 % · R 75 %" */
						l2[k++] = ' ', l2[k++] = '\xC2', l2[k++] = '\xB7';
					else
						l2[k++] = *q;
				l2[k] = 0;
				if (l2[0] == 'l' || l2[0] == 'r')      /* r1: the line starts with a capital */
					l2[0] -= 32;
				char *cs = strstr(l2, "case ");        /* r1: "Case", as the connected line writes it */
				if (cs)
					*cs = 'C';
				m1(gPodsSeen2, "setTitle:", ns(l2));
			}
		}
	}
	if (p.link != 2)
		return;
	for (int i = 0; i < 3; i++) {
		if (p.batt[i] < 0)
			part[i][0] = 0;
		else
			snprintf(part[i], sizeof(part[i]), " \xC2\xB7 %s %d%%%s", nm[i], p.batt[i], p.chg[i] ? "+" : "");
	}
	snprintf(t, sizeof(t), "%s%s%s%s", p.name[0] ? p.name : "AirPods", part[0], part[1], part[2]);
	m1(gPodsItem, "setTitle:", ns(t));
	podsSub(&p);
}

/* 2.7: the SD card reader (Ricoh R5C822): a row in SYSTEM (hidden where there is no such reader) and "Eject" while a
   card's volume is mounted. Read while the menu is open only (it walks the PCI devices and the mounted volumes). */
static void volDisplay(const char *mnt, char *out, size_t n) {
	CFStringRef p = CFStringCreateWithCString(0, mnt, kCFStringEncodingUTF8);
	id nm = p ? m1(m0(C("NSFileManager"), "defaultManager"), "displayNameAtPath:", (id)p) : 0;
	if (p) CFRelease(p);
	const char *u = nm ? ((const char *(*)(id, SEL))objc_msgSend)(nm, S("UTF8String")) : 0;
	snprintf(out, n, "%s", u && u[0] ? u : mon_store_name(mnt));
}
static void sdLine(void) {
	static int read;
	if (!gSdValue || (!gOpen && read))
		return;
	read = 1;
	MonStore st;
	char t[300], nm[96];
	mon_store_read(&st);
#ifdef __i386__
	if (!gClassic)
#endif
	{
		itemHide(gSdItemRow, !st.sd_found);
		gSdRowOn = st.sd_found != 0;               /* r1: the System header goes with its last row (refresh) */
	}
	mon_store_sd_text(&st, t, sizeof(t));
	if (st.sd_card == 1 && st.sd_mounts > 0) {
		volDisplay(st.sd_mnt, nm, sizeof(nm));
		char sz[24];
		mon_store_size(st.sd_bytes, sz, sizeof(sz));
		snprintf(t, sizeof(t), "%s" " \xC2\xB7 " "%s", nm, sz);
	}
#ifdef __i386__
	if (gClassic) {
		char ct[340];
		snprintf(ct, sizeof(ct), "SD card: %s", t);
		m1(gSdItemRow, "setTitle:", ns(ct));
	} else
#endif
	m1(gSdValue, "setStringValue:", ns(t));
	int mounted = st.sd_card == 1 && st.sd_mounts > 0 && st.sd_mnt[0];
#ifdef __i386__
	if (gClassic) {
		mBool(gSdEject, "setEnabled:", mounted);
		if (!mounted)
			m1(gSdEject, "setTitle:", ns("Eject SD Card"));
	} else
#endif
	itemHide(gSdEject, !mounted);
	if (mounted) {
		snprintf(gSdMnt, sizeof(gSdMnt), "%s", st.sd_mnt);
		snprintf(t, sizeof(t), "Eject \xE2\x80\x9C%s\xE2\x80\x9D", nm);
		m1(gSdEject, "setTitle:", ns(t));
	} else
		gSdMnt[0] = 0;
}

static void lapLine(void);
/* 2.9.8 (on request): a notice when SMC5920G starts to
   slow the processor down to cool it (at most every 30 minutes; preference ThrottleNotice 0 = never).
   26 Nov (17:00 log: "held at 2.5 GHz while it is at 68" while the clock modulation really ran it at 0.9 GHz): the
   speed counts the modulation in (SMC5920G 1.5.26 speed-cap-mhz), the Turbo step alone is not a slowdown, and the
   temperatures are the ones the driver goes by: the cores and the sensor beside them (the EC's). */
static void throttleNotice(void) {
	static int was = -1;
	static CFAbsoluteTime last;
	int full = MON_NA, cap = mon_speed_cap(&gR, &full);
	if (na(cap)) return;
	int now = cap > 0;
	/* 3.3.3 (27 Nov logs: "held at 2.4 GHz (96 %)" at 65 degrees): one step under full speed is not worth a notice */
	if (now && !na(full) && full > 0 && cap * 100 >= full * 90)
		now = 0;
	if (now && !na(gR.guard_stage) && gR.guard_stage <= 0 && darwinMajor() != 9)   /* ui7m-b2: the guard is not acting */
		now = 0;
	if (now && was == 0 && mon_pref_get_int("ThrottleNotice", 0, 1, 1)) {
		CFAbsoluteTime t = CFAbsoluteTimeGetCurrent();
		if (!last || t - last > 1800) {
			char body[240], spd[64], tmp[48], up[64];
			int hot = imax2(gR.cpu_t[0], gR.cpu_t[1]), tgt = na(gR.plimit_target) ? 92 : gR.plimit_target;
			int sens = !na(gR.guard_t) ? gR.guard_t : gR.ec_t;
			int h = (cap + 50) / 100;              /* shots7f M03: the body fits a banner's 2 lines (under 90 characters) */
			snprintf(spd, sizeof(spd), "%d.%d GHz", h / 10, h % 10);
			/* 3.3.4 (28 Nov logs: "held at ... while it is at 70\xC2\xB0 (100\xC2\xB0 beside it). It speeds up again by itself
			   below 87\xC2\xB0 (93\xC2\xB0 beside it)"): name the one reason, the sensor beside the processor when that is
			   what is hot, and the one temperature that lets it go */
			int bySens = !na(sens) && (na(hot) || (!na(gR.up_sensor) && sens > gR.up_sensor &&
				(na(gR.up_core) || hot <= gR.up_core + 3)) || (sens >= hot + 8 && (na(gR.up_sensor) || sens > gR.up_sensor)));
			(void)tmp;
			if (bySens) {
				if (!na(gR.up_sensor))
					snprintf(up, sizeof(up), "%d\xC2\xB0", gR.up_sensor + 1);
				else
					snprintf(up, sizeof(up), "%d\xC2\xB0", sens - 6);
				snprintf(body, sizeof(body), "Held at %s while the area beside it is at %d\xC2\xB0. Full speed again below %s.",
					spd, sens, up);
			} else {
				if (!na(gR.up_core))
					snprintf(up, sizeof(up), "%d\xC2\xB0", gR.up_core + 1);
				else
					snprintf(up, sizeof(up), "%d\xC2\xB0", tgt - 6);
				if (darwinMajor() == 9 && (na(gR.guard_stage) || gR.guard_stage <= 0))   /* PLimitSync 1.1.2's release rule */
					snprintf(body, sizeof(body), "Held at %s while it is at %d\xC2\xB0. Full speed again after 20 s below 82\xC2\xB0.",
						spd, na(hot) ? sens : hot);
				else
				snprintf(body, sizeof(body), "Held at %s while it is at %d\xC2\xB0. Full speed again below %s.",
					spd, na(hot) ? sens : hot, up);
			}
			if (!gDbgView) {                       /* r1: plain words outside Debug View; the speed and the release rule stay there */
				int at = bySens || na(hot) ? sens : hot;
				if (na(at))
					snprintf(body, sizeof(body), "It\xE2\x80\x99s hot, so it runs slower for now. It speeds up again by itself as it cools.");
				else
					snprintf(body, sizeof(body), "It\xE2\x80\x99s hot (%d\xC2\xB0), so it runs slower for now. It speeds up again by "
						"itself as it cools.", at);
			}
			mon_notice("Processor slowed down", "Slowing down to cool off", body);
			last = t;
		}
	}
	was = now;
}
/* 3.2 (27 Nov logs: the boot of 26 Nov 19:00 ran on battery from 2796 of 3277 mAh at about 2 A and stopped at 20:25
   with no shutdown, while OS X never put it to sleep first; its own Battery menu does not load on that system either):
   on battery only, a log line at 10, 5 and 3 %, one notice at 10 % or 15 minutes left, and a sleep at the BatterySleepAt
   charge (default 5 %: a worn 2007 pack can fall off the end early; 0 = never) or with 5 minutes left, so the open work waits in memory for the charger instead of
   being lost. Never in the first 2 minutes after a start or a wake (time to plug in), and only after two low readings
   in a row. It only ever asks for sleep: nothing here keeps this laptop awake. Wall-clock paced (at most every 10 s),
   and the power-source notification calls it too, so a napping app (10.9+ slows its timers) still gets there. */
static void osdShow(int icon, int level, const char *text);
static CFAbsoluteTime gBatGraceUntil;
extern void CFRunLoopTimerInvalidate(CFRunLoopTimerRef timer);
static void batSleepTick(CFRunLoopTimerRef t, void *info) {
	int r = mon_system_sleep();
	syslog(5, "AspireSMC: battery: sleep %s (%d)", r == 0 ? "asked" : "failed", r);
	if (t) {
		CFRunLoopTimerInvalidate(t);
		CFRelease(t);
	}
}
static int gFusBg;                               /* fus1: 1 = this session is in the background (another user at the screen) */
static double gFusAwUntil = -1;                  /* fus1: Keep Awake to take back: its end, 0 = until turned off, -1 = none */
static int gFusCamDone, gFusVhdaPending;         /* fus1: camera applied this launch; VoodooHDA defaults left for the screen */
static int fusOnConsole(void);
static void batteryGuard(int force) {
	static int logged = 101, noticed, low, pending;
	static CFAbsoluteTime lastRun;
	CFAbsoluteTime now = CFAbsoluteTimeGetCurrent();
	if (force < 0)                                 /* woke: a sleep may be asked again after the grace */
		pending = low = 0;
	if (!force && lastRun > 0 && now - lastRun < 10.0)
		return;
	lastRun = now;
	int bri, rad, ac, pct;
	mon_read_quick(&bri, &rad, &ac, &pct);
	if (ac == 1)                                   /* plugged in: start over */
		logged = 101, noticed = low = pending = 0;
	if (na(ac) || ac != 0 || na(pct) || pct < 0 || pct > 100)
		return;
	int min = !na(gR.bat_time) && gR.bat_time > 0 && gR.bat_time < 600 && gR.bat_ac != 1 ? gR.bat_time : -1;
	int at = mon_pref_get_int("BatterySleepAt", 0, 10, 5);
	static const int marks[3] = {10, 5, 3};
	for (int i = 0; i < 3; i++)
		if (pct <= marks[i] && logged > marks[i]) {
			logged = marks[i];
			char m[32] = "";
			if (min > 0)
				snprintf(m, sizeof(m), ", about %d min left", min);
			syslog(5, "AspireSMC: battery: %d %% on battery%s (%s)", pct, m,
				at ? "sleeps at the BatterySleepAt charge or 5 min left" : "BatterySleepAt 0: no sleep from AspireSMC");
		}
	if (!noticed && (pct <= 10 || (min > 0 && min <= 15 && pct <= 20))) {
		char left[64], body[220];
		noticed = 1;
		if (min > 0)
			snprintf(left, sizeof(left), "%d %% left, about %d minutes.", pct, min);
		else
			snprintf(left, sizeof(left), "%d %% left.", pct);
		if (at)
			snprintf(body, sizeof(body), "%s Plug in the power adapter: at %d %% this laptop goes to sleep so nothing "
				"open is lost.", left, at);
		else
			snprintf(body, sizeof(body), "%s Plug in the power adapter soon.", left);
		mon_notice("Laptop battery low", "Battery low", body);   /* r1: notice titles are sentence case */
	}
	int empty = at > 0 && (pct <= at || (min > 0 && min <= 5 && pct <= 10));
	low = empty ? low + 1 : 0;
	if (!empty || low < 2 || pending || now < gBatGraceUntil || gFusBg)   /* fus1: the user at the screen's copy asks */
		return;
	pending = 1;                                   /* once per wake: the wake handler clears it */
	/* AirPods idea, 27 Nov: let connected AirPods go before this sleep, so they are free for the phone at once instead of
	   staying tied to a sleeping laptop until the link times out (10.14 and older, where AspireSMC talks to them) */
	if (darwinMajor() <= 18) {
		PodsState ps;
		pods_get(&ps);
		if (ps.link == 2 && pods_disconnect() == 0)
			syslog(5, "AspireSMC: battery: AirPods let go before the low-battery sleep");
	}
	syslog(5, "AspireSMC: battery: %d %% on battery%s - going to sleep before it runs flat (BatterySleepAt %d)", pct,
		min > 0 && min <= 5 ? ", 5 min or less left" : "", at);
	osdShow(MON_ICON_BATTERY, 0, "Battery Empty: Sleeping");
	CFRunLoopTimerRef t = CFRunLoopTimerCreate(0, now + 2.0, 0, 0, 0, batSleepTick, 0);
	if (t)
		CFRunLoopAddTimer(CFRunLoopGetMain(), t, kCFRunLoopCommonModes);
	else
		batSleepTick(0, 0);
}
static void batteryWoke(void) {                    /* from the power events: 2 minutes to plug in, then again */
	gBatGraceUntil = CFAbsoluteTimeGetCurrent() + 120.0;
	batteryGuard(-1);
}
static void rdApply(const char *t);              /* mon_readings.inc */
extern FILE *popen(const char *cmd, const char *mode);
extern int pclose(FILE *f);
extern char *fgets(char *s, int n, FILE *f);
/* r1 (UI overhaul, 23 Dec; on request): the menu bar
   app has no switch of its own. It shows its test and expert rows only while the pane's view is Debug View (the shared
   preference PaneView = 2; the pane posts org.acer5920g.monitor.prefs after each change). Hiding a row never changes
   its setting or what the app does with it. */
static int debugView(void) { return mon_pref_get_int("PaneView", 0, 2, 0) == 2; }
/* r1: the main menu's rows that are test or expert readings (raw counters, a voltage, clocks, the controller's fan step,
   a link power state, the wake stage): shown in Debug View only. Two of them carry something the person can use, and
   say it in plain words in every view: Turbo / slowed while the processor is held back to cool down, Last wake after a
   wake that did not finish. */
static int rowDebugOnly(int row) {
	return row == R_CPU_TURBO || row == R_CPU_VOLT || row == R_GPU_CLOCK || row == R_FAN_EC || row == R_SSD || row == R_WAKE;
}
/* the speed the processor is held to right now, in MHz, when that is clearly under full speed (throttleNotice's own
   tests: one step under full speed does not count, nor a cap while the guard is not acting); 0 = not slowed, or not known */
static int slowedMhz(void) {
	int full = MON_NA, cap = mon_speed_cap(&gR, &full);
	if (na(cap) || cap <= 0 || (!na(full) && full > 0 && cap * 100 >= full * 90))
		return 0;
	if (!na(gR.guard_stage) && gR.guard_stage <= 0 && darwinMajor() != 9)
		return 0;
	return cap;
}
static int gDdcItN;                              /* mon_ddc.inc: the external display rows now in the menu */
#include "../common/wfh7.h"
#include "mon_wfh.inc"
static void refresh(void) {
	gDbgView = debugView();                        /* r1: read once per pass; throttleNotice, lapLine and the rows below use it */
	mon_read(&gR);
	throttleNotice();
	wfhTick();                                  /* wfh7 */
	mon_lsmc_read(&gL);                            /* 26 Nov */
	lapLine();
	podsLine();
	char b[200], t[220];
	mon_title(&gR, b, sizeof(b));
	snprintf(t, sizeof(t), " %s", b);              /* a space between the glyph and the readings */
	rdApply(t);                                    /* 10 Dec: styles, graphs, the tea cup (mon_readings.inc) */
	m1(gShowItem, "setTitle:", ns(gShowReadings ? "Hide Readings in Menu Bar" : "Show Readings in Menu Bar"));   /* HIG: a flipping title, no checkmark */
	/* r1: outside Debug View the Turbo row shows only while the processor is slowed, and Last wake only after a wake
	   that did not finish, both in plain words (the pane says the same with its amber dot) */
	int slow = gDbgView ? 0 : slowedMhz();
	int wakeBad = !gDbgView && !na(gR.wake_stage) && gR.wake_stage >= 1 && gR.wake_stage <= 4;
	static int slowTip;                            /* the Turbo row's hover text goes with its label, set on a change only */
	if (slowTip != (slow != 0)) {
		slowTip = slow != 0;
#ifdef __i386__
		if (gClassic)
			setTip(gRowItem[R_CPU_TURBO], rowTip(R_CPU_TURBO, slowTip));
		else
#endif
		setTip(m0(gTurboLbl, "superview"), rowTip(R_CPU_TURBO, slowTip));
	}
	for (int i = 0; i < MON_ROWS; i++) {
		const char *lb = mon_row_label(i);
		mon_row_value(&gR, i, b, sizeof(b));
		if (strcmp(b, "\xE2\x80\x94"))
			gRowSeen[i] = 1;
		if (i == R_CPU_TURBO && slow) {
			int h = (slow + 50) / 100;
			lb = "Slowed to cool down";
			snprintf(b, sizeof(b), "now up to %d.%d GHz", h / 10, h % 10);
		} else if (i == R_WAKE && wakeBad)
			snprintf(b, sizeof(b), "Did not finish");
#ifdef __i386__
		if (gClassic) {
			snprintf(t, sizeof(t), "%s: %s", lb, b);
			m1(gRowItem[i], "setTitle:", ns(t));
			continue;
		}
#endif
		m1(gValue[i], "setStringValue:", ns(b));
		if (i == R_CPU_TURBO)
			m1(gTurboLbl, "setStringValue:", ns(lb));
	}
	int sysRows = 0;                               /* a System row of mon_model's shows (the header: after sdLine below) */
	gRefreshes++;
	{                                              /* tiger-sethidden: 10.4 too (itemHide) */
		/* a row with no value goes from the third refresh on; a Debug-only row goes at once, so it never shows for the
		   first refreshes after login. A header goes with its last visible row. */
		static const int first[6] = {R_CPU_TEMP, R_GPU_TEMP, R_FAN, R_BAT_HEALTH, R_SSD, MON_ROWS};
		for (int h = 0; h < 5; h++) {
			int any = 0;
			for (int i = first[h]; i < first[h + 1]; i++) {
				int hide = (gRefreshes >= 3 && !gRowSeen[i]) ||
					(rowDebugOnly(i) && !gDbgView && !(i == R_CPU_TURBO && slow) && !(i == R_WAKE && wakeBad));
				itemHide(gRowIt[i], hide);
				any |= !hide;
			}
			if (h < 4)
				itemHide(gHdrIt[h], !any);
			else
				sysRows = any;
		}
	}
	/* fan: needs SMC5920G 1.5.3 (fan-level-rpm + fan-menu-level) */
	int canFan = !na(gR.lvl_rpm[0][0]) && !na(gR.fan_menu);
	/* the saved level is applied once per launch (login); after that the kext's value is the truth, so a change made
	   in the preference pane is not undone here */
	/* ui7m: the pane's camera settings (CameraSaved), once per launch: UVC5920G's UVC5920GCtl takes the dictionary
	   whole and keeps it over sleep; any other UVC camera gets each value by the direct path (cam7_glue.h) */
	static int camApplied;
	if (!camApplied && !gFusBg && !gFusCamDone) { camApplied = gFusCamDone = 1; cam7ApplySaved(0); }   /* fus1 */
	/* 2.9.3: the saved cool mode (the pane's pop-up, CoolModeC), once per launch like the fan level */
	static int coolApplied;
	if (!coolApplied && !na(gR.cool) && !gFusBg) {   /* fus1 */
		int want = mon_pref_get_int("CoolModeC", 0, 100, -1);
		if (want < 0 && gR.cool == 0)
			want = 85;                             /* r1529u: never chosen and no boot-arg: cool mode from 85 C */
		if (want < 0 || want == gR.cool || mon_set_cool(want) == 0)
			coolApplied = 1;
	}
	if (canFan && !gFanApplied && !gFusBg) {   /* fus1 */
		if (gWantFan < 0 || gWantFan == gR.fan_menu || mon_set_fan(gWantFan) == 0)
			gFanApplied = 1;
		if (gWantFan > 0)
			gR.fan_menu = gWantFan;
	}
	MonReadings shown = gR;
	mon_fan_title(&shown, b, sizeof(b));
	m1(gFanParent, "setTitle:", ns(b));
	for (int l = 0; l <= 4; l++) {
		mon_fan_label(&gR, l, b, sizeof(b));
		m1(gFan[l], "setTitle:", ns(b));
		mBool(gFan[l], "setEnabled:", canFan);
		mLong(gFan[l], "setState:", canFan && shown.fan_menu == l);
	}
	mBool(gFanParent, "setEnabled:", canFan);
	int st[2] = {gR.wlan, gR.bt};
	for (int d = 0; d < 2; d++) {
		mon_radio_title(d, st[d], b, sizeof(b));
		m1(gRadioParent[d], "setTitle:", ns(wifiText(b)));
		mBool(gRadio[d][MON_RADIO_ON], "setEnabled:", gR.have_smc && st[d] != 1);
		mBool(gRadio[d][MON_RADIO_OFF], "setEnabled:", gR.have_smc && st[d] != 0);
		mBool(gRadio[d][MON_RADIO_RESTART], "setEnabled:", gR.have_smc);
		mBool(gRadioParent[d], "setEnabled:", gR.have_smc);
	}
	/* WiFi light (SMC5920G 1.5.4): the saved mode is applied once per launch, like the fan floor */
	int canLed = !na(gR.led_mode);
	if (canLed && !gLedApplied && !gFusBg) {   /* fus1 */
		if (gWantLed < 0 || gWantLed == gR.led_mode || mon_set_led(gWantLed) == 0)
			gLedApplied = 1;
		if (gWantLed >= 0)
			gR.led_mode = gWantLed;
	}
	for (int m = 0; m < 3; m++) {
		mBool(gLed[m], "setEnabled:", canLed);
		mLong(gLed[m], "setState:", canLed && gR.led_mode == m);
	}
	/* which GPIO drives it (SMC5920G 1.5.5): saved choice re-applied once per launch */
	int canPin = !na(gR.led_user);
	if (canPin && !gPinApplied && !gFusBg) {   /* fus1 */
		if (gWantPin < 0 || gWantPin == gR.led_user || mon_set_led_gpio(gWantPin) == 0)
			gPinApplied = 1;
		if (gWantPin >= 0)
			gR.led_user = gWantPin;
	}
	int sel = canPin ? mon_led_gpio_index(gR.led_user) : -1;
	for (int i = 0; i < MON_LED_GPIO_ITEMS; i++) {
		mon_led_gpio_label(i, gR.led_gpio, b, sizeof(b));
		m1(gPin[i], "setTitle:", ns(b));
		mBool(gPin[i], "setEnabled:", canPin);
		mLong(gPin[i], "setState:", i == sel);
	}
	mBool(gPinParent, "setEnabled:", canPin);
	setTip(gPinParent, gDbgView && gR.led[0] ? gR.led :   /* r1: the driver's own text in Debug View only */
		"Picks the Wi-Fi card pin that drives the front light. Automatic suits most cards.");
	/* keyboard lock lights (VoodooPS2Keyboard LEDMask, 5920G build). r1529y (A-APP-6, owner: no Caps Lock / Num Lock
	   switches): only All Lights Off uses them now. A mask an older build saved (KbdLedMask) is undone once - both
	   lights allowed again - and deleted, so nobody is left with the lights off for good. */
	int canKbd = !na(gR.kbd_leds);
	if (gKbdReset && !gFusBg && (canKbd || gR.have_smc || gLapFam != MON_FAM_5920G)) {   /* fus1 */
		gKbdReset = 0;
		if (canKbd && !gKbdOff && gR.kbd_leds != MON_KBD_ALL && mon_set_kbd_leds(MON_KBD_ALL) == 0)
			gR.kbd_leds = MON_KBD_ALL;
		mon_pref_set_str("KbdLedMask", 0);
	}
	if (gKbdOff && canKbd && !gFusBg) {   /* fus1 */                       /* r1529y review: All Lights Off kept through a restart */
		gKbdOff = 0;
		if (gR.kbd_leds != 0 && mon_set_kbd_leds(0) == 0)
			gR.kbd_leds = 0;
	}
	int allOff = (canLed || canKbd) && (!canLed || gR.led_mode == MON_LED_OFF) && (!canKbd || gR.kbd_leds == 0);
	mBool(gLightsOff, "setEnabled:", canLed || canKbd);
	mLong(gLightsOff, "setState:", allOff);
	mBool(gLightsParent, "setEnabled:", canLed || canKbd);
#ifdef __i386__
	if (gLapItem || gClassic)                      /* shots7f D: 10.4 too (itemHide) */
#else
	if (gLapItem)
#endif
	{                                              /* 26 Nov: the Acer controls only where they can work */
		/* r1529y (A-APP-7): SMC5920G loaded, or an Acer of its tree without it (the greyed items say what is missing);
		   a Dell gets no greyed Fan / WiFi / Bluetooth / Lights menus. Lights also go where no light can be switched. */
		int acer = gR.have_smc || (gLapFam >= MON_FAM_5920G && gLapFam <= MON_FAM_ACER_SR);
		int lights = canLed || canKbd || acer;
		itemHide(gFanParent, !acer || gIs8730);
		itemHide(gRadioParent[0], !acer);
		itemHide(gRadioParent[1], !acer);
		itemHide(gLightsParent, !lights);
		itemHide(gCtlSep, !acer && !lights && !gL.loaded);
	}
	{                                              /* ui7i (owner, 16 Dec): a greyed menu that cannot work here is hidden,
		                                             unless Show Unavailable Items is ticked (MenuShowUnavailable) */
		static int hid[4];
		int all = mon_pref_get_int("MenuShowUnavailable", 0, 1, 0);
		id it[4] = {gFanParent, gRadioParent[0], gRadioParent[1], gLightsParent};
		int off[4] = {!canFan, !gR.have_smc, !gR.have_smc, !(canLed || canKbd)};
		for (int i = 0; i < 4; i++) {
			int h = off[i] && !all;
			if (h == hid[i] || !it[i])
				continue;
			if (h || !gLapItem || !ui_responds(it[i], "isHidden") || !((BOOL (*)(id, SEL))objc_msgSend)(it[i], S("isHidden")))   /* NSMenuItem isHidden: 10.5 */
				itemHide(it[i], h);
			hid[i] = h;
		}
		/* r1: two expert rows, in Debug View only. Each stays in every view while its own non-default choice is active,
		   so nobody is left with a setting they cannot see: Light Pin while a pin is picked by hand (not Automatic),
		   Show Unavailable Items while it is ticked. Hiding changes no setting. */
		itemHide(gPinParent, gIs8730 /* voodoo1 */ || (!canPin && !all) || (!gDbgView && sel <= 0));
		itemHide(gAvailIt, !gDbgView && !all);
	}
	sdLine();                                      /* 2.7 */
	itemHide(gSysHdr, !(sysRows || gSdRowOn));     /* r1: the System header goes with its last visible row */
	agentPath(b, sizeof(b));
	mLong(gLogin, "setState:", darwinMajor() == 8 ? login104(-1) != 0 : access(b, 0) == 0);
	if (gBrightWhy) {                              /* bri7e; shots7f D (Top 25 #10): on every OS, a hackintosh laptop's */
		int why = na(gR.bright) && gTier != MON_TIER_VINTAGE && gNmKind == MON_NM_LAPTOP && mon_bright_via() == 0;   /* shots7f E: a missed read or closed lid is not a missing driver */
		/* r1: a machine with no screen of its own (a desktop, a Mac mini) that has never given a brightness gets no dead
		   slider; a laptop (a MacBook too: it has a battery) keeps it greyed through a missed read or a closed lid, and a
		   value seen once keeps it for good */
		static int brightRead;
		if (!na(gR.bright))
			brightRead = 1;
		int noPanel = !why && na(gR.bright) && gNmKind != MON_NM_LAPTOP && !(gR.bat_present > 0) && !brightRead;
		itemHide(gBrightIt, why || noPanel);
		itemHide(gBrightWhy, !why);
		if (gBrightIt)                               /* 10.5+: the separator under the slider goes when nothing is left above it */
			itemHide(gBrightSep, noPanel && gDdcItN == 0);
	}
	mBool(gBright, "setEnabled:", !na(gR.bright));
	if (!na(gR.bright) && CFAbsoluteTimeGetCurrent() >= gBrightHold) {
		mDouble(gBright, "setDoubleValue:", (double)gR.bright);
		gBrightSent = gR.bright;
	}
}

static void osdPoll(void);
/* 2.1: keeps the subwoofer (pin 0x16) following the speakers under AppleHDA when the pane's Subwoofer switch is on
   (prefs SubOn, SubTrim = trim + 24). Nothing is sent to the codec while the switch is off or nothing is playing. */
static int gSubWasOn;
static void subLog(const char *why) {
	static char last[200];
	char d[200];
	sub_describe(d, sizeof(d));
	if (strcmp(d, last)) {
		snprintf(last, sizeof(last), "%s", d);
		syslog(5, "AspireSMC: subwoofer (%s): %s", why, d);
	}
}
static void subTick(void) {
	static int n;
	if (n++ == 10)
		/* once, 10 s after login; 2.8.3: what the codec says then - nothing is sent before the first sound plays */
		subLog(mon_pref_get_int("SubOn", 0, 1, 0) ? "switch on, codec at login - set when sound plays" : "switch off");
	if (!mon_pref_get_int("SubOn", 0, 1, 0)) {
		if (gSubWasOn) {
			sub_keep(0, 0);
			gSubWasOn = 0;
		}
		return;
	}
	int trim;
	/* 2.8.5: codec verbs only after a CoreAudio change (that second and the two after it: AppleHDA programs its own
	   DAC a moment after the device reports running) and once every 30 s as a resync - no 1 Hz codec polling.
	   The trim slider writes the preference; the pane sends its own sub_keep while the Sound tab shows. */
	{
		static int burst, idle, trimWas = -99;
		int ch = aud_changed(0);                   /* r1529y: the subwoofer's own change count */
		trim = mon_pref_get_int("SubTrim", 0, 48, 24);   /* r1529y (A-APP-3): read once a pass */
		if (ch || trim != trimWas || !gSubWasOn)
			burst = 3;
		trimWas = trim;
		if (burst)
			burst--;
		else if (ch == 0 && ++idle < 30)
			return;
		idle = 0;
	}
	if (!sub_present() || !aud_out_running())
		return;
	if (sub_keep(1, trim - 24))
		subLog("set");
	gSubWasOn = 1;
}

/* 2.8.1 (on request): one log line whenever the sound
   setup changes - the default output and input with their port, sample rate and mute, playing or idle, the driver -
   and the output volume once it has settled (two equal readings, 5 % or more from the last logged one) */
/* audio7 (10.9 log: after a restart the default input was Line In, an empty jack with its pin off: recordings and
   dictation got silence). Line In as the default input with nothing in its jack (aud_in_jack 0) is moved to the
   internal microphone (a source of the same device, else a built-in device named Microphone), logged once. Runs from
   audLog, so at start-up, after a wake (vhWoke) and when the default input changes (the CoreAudio listeners): no
   timer of its own. A Line In that becomes the default again after the switch, outside the first 60 s after start-up
   and 30 s after a wake (when the system sets it), is the user's pick and is left; a plugged jack always is. */
static double gInSysUntil;                     /* until then a Line In default is the system's doing */
static int gInSwitched, gInUser, gInFailed;
static int isMic(const char *n) {               /* AppleHDA says "Internal microphone" on some versions */
	return strstr(n, "Microphone") || strstr(n, "microphone") || strstr(n, "Internal Mic") || strstr(n, "Internal mic");
}
static void inFix(const AudSide *in) {
	if (gFusBg)                                    /* fus1 */
		return;
	if (in->cur < 0 || in->cur >= in->ndev || !(strstr(in->devName[in->cur], "Line In") ||
			(in->curSrc >= 0 && strstr(in->srcName[in->curSrc], "Line In")))) {
		gInUser = 0;
		return;
	}
	if (gInUser || gInFailed)
		return;
	if (gInSwitched && CFAbsoluteTimeGetCurrent() >= gInSysUntil) {
		gInUser = 1;
		syslog(5, "AspireSMC: sound input: Line In picked again after the switch to the internal microphone: left as picked");
		return;
	}
	if (aud_in_jack() != 0)
		return;                                    /* plugged (live), or not known */
	int r = 1;
	for (int i = 0; i < in->nsrc && r == 1; i++)
		if (in->srcSettable && i != in->curSrc && isMic(in->srcName[i]))
			r = aud_set_source(1, in->src[i]) == 0 ? 0 : -1;
	for (int i = 0; i < in->ndev && r == 1; i++)
		if (i != in->cur && isMic(in->devName[i]) && (strstr(in->devName[i], "Built-in") || strstr(in->devName[i], "Internal")) &&
				!aud_is_bt(in->dev[i]))           /* the laptop's own, not a USB or Bluetooth one */
			r = aud_set_default(1, in->dev[i]) == 0 ? 0 : -1;
	if (r == 1)
		return;                                    /* no internal microphone listed (yet) */
	if (r == 0)
		gInSwitched = 1;
	else
		gInFailed = 1;                             /* tried once: no line at each change */
	syslog(5, "AspireSMC: sound input: Line In was the default input with nothing plugged in: moved to the internal microphone (%s)",
		r == 0 ? "ok" : "failed");
}
static void audLog(void) {
	static char last[420];
	static int lastVol = -1, prevVol = -2;
	AudState a;
	aud_read(&a);
	const AudSide *o = &a.out, *in = &a.in;
	if (o->cur < 0 && in->cur < 0)
		return;                                    /* no CoreAudio devices (10.4 / 10.5 build, or none yet) */
	inFix(in);                                     /* audio7 */
	char line[420];
	/* 2.9.8 (26 Nov logs: about 200 lines an hour): playing / idle is no longer part of what counts as a change - it
	   flipped every few seconds with each system sound. It is still in the line, as it was when the setup changed. */
	snprintf(line, sizeof(line), "output %s%s%s, %d Hz%s | input %s%s%s, %d Hz%s | %s",
		o->cur < 0 ? "none" : aud_is_bt(o->dev[o->cur]) ? "a Bluetooth device" : o->devName[o->cur], o->curSrc >= 0 ? " / " : "", o->curSrc >= 0 ? o->srcName[o->curSrc] : "",
		o->curRate, o->hasMute && o->mute ? ", muted" : "",
		in->cur < 0 ? "none" : aud_is_bt(in->dev[in->cur]) ? "a Bluetooth device" : in->devName[in->cur], in->curSrc >= 0 ? " / " : "", in->curSrc >= 0 ? in->srcName[in->curSrc] : "",
		in->curRate, in->hasMute && in->mute ? ", muted" : "",
		a.applehda ? "AppleHDA" : a.voodoohda ? "VoodooHDA" : "no HDA driver");
	int vol = o->hasVol ? o->vol : -1, settled = vol == prevVol;
	prevVol = vol;
	int dv = vol - lastVol;
	if (strcmp(line, last) || (settled && vol >= 0 && (lastVol < 0 || dv >= 5 || dv <= -5))) {
		snprintf(last, sizeof(last), "%s", line);
		lastVol = vol;
		syslog(5, "AspireSMC: audio: %s, %s, volume %d %%", line, aud_out_running() ? "playing" : "idle", vol);
	}
}

static void podsEvents(void);
static void idleWatch(void);                    /* 2.9.9, with the power events below */
static int gCapsOn, gScreensAsleep;           /* B2 (review 3): set by NSWorkspace's screens sleep / wake */
#ifdef __x86_64__                                 /* tcha1: Touch Assist, on laptops with a touchscreen (mon_touchhost.inc) */
static int tcLook(void);
static int tcBuild(void);                         /* tcha2 */
static void tcArm(void), tcTick(void), tcFus(int off), tcPower(int on), tcScreens(int on);
#else
#define tcLook() 0
#define tcBuild() 0
#define tcTick() (void)0
#define tcFus(off) (void)0
#define tcPower(on) (void)0
#define tcScreens(on) (void)0
#endif
static double gQuickFastUntil, gQuickReadAt;   /* B1 (review 3): osdPoll reads every tick until then; its last read */
static void radiosChanged(void);              /* B1: SMC5920G's radio message */
static void capsTick(CFRunLoopTimerRef t, void *info);
#include "mon_awake.inc"                       /* 10 Dec: Keep Awake */
extern void *CFNotificationCenterGetDistributedCenter(void);   /* perm7h */
extern void CFNotificationCenterAddObserver(void *center, const void *observer,
	void (*cb)(void *, void *, CFStringRef, const void *, const void *), CFStringRef name, const void *object, long behavior);
#include "mon_readings.inc"                    /* 10 Dec: menu bar readings */
#include "mon_readitems.inc"                   /* 10 Dec: one item and menu per reading */
/* perm7h: the shared Permissions window (../common/perm_win.h): the Permissions\xE2\x80\xA6 item, a check at launch and
   on wake (one window when a switch the app uses went from on to off), the moment-of-use check (pods_perm_cb), and the
   pane's / installer's requests for the app's own switches (it asks for itself: the switch is the app's). */
#define PW_HOST PW_MENU
#define PW_DARWIN() darwinMajor()
#define PW_THIS(l) mon_this(gNmKind, l)
#include "../common/perm_win.h"
static void aPerm(id self, SEL _c, id sender) { pw_open(0); }
static double gPermUseAt;
static void permUse(int what) {                /* a feature found its switch off when it was used */
	double now = CFAbsoluteTimeGetCurrent();
	if (now - gPermUseAt < 60.0)
		return;
	gPermUseAt = now;
	/* r1: what to do, in few words (the window's head line holds three lines with its own paragraph after this one) */
	pw_open(what == 1 ? "Turn on Accessibility below to use Play/Pause." :
		"Turn on Automation below to pause your music.");
}
/* touch1: Touch Assist (tcha1) needs its two switches only on macOS 26 with a touchscreen; the pane reads this too */
static void permTouch(void) { if (darwinMajor() >= 25) pw_prefSet("PermTouch", tcBuild()); }
static void permCheck(void) {                  /* launch and wake: no timer of its own */
	if (darwinMajor() < 18)
		return;
	pw_prefSet("PermPods", darwinMajor() <= 18 && ((gLapFam >= MON_FAM_5920G && gLapFam <= MON_FAM_ACER_MV) ||
		gTier == MON_TIER_VINTAGE));           /* as the tick: AirPods control runs here */
	permTouch();                                   /* touch1 */
	if (pw_missing(1))
		pw_open("A permission was turned off. Turn it back on below.");
}
static void permAsked(void *center, void *observer, CFStringRef name, const void *object, const void *info) {
	char n[96] = "";
	if (!name || !CFStringGetCString(name, n, sizeof(n), kCFStringEncodingUTF8))
		return;
	id pool = m0(m0(C("NSAutoreleasePool"), "alloc"), "init");
	for (int i = 0; i < PW_N; i++) {
		char w[96];
		snprintf(w, sizeof(w), "org.acer5920g.monitor.perm.ask.%s", kPw[i].key);
		if (kPw[i].owner == PW_MENU && pw_needed(i)) {
			if (!strcmp(n, w))
				pw_ask(i, 0);                      /* the system's prompt, for this app */
			pw_read(i);                            /* and the state, for the other window */
		}
	}
	m0(pool, "drain");
}
static void permWatch(void) {
	static int observer;
	static const char *const nm[4] = {"org.acer5920g.monitor.perm.ask.ax", "org.acer5920g.monitor.perm.ask.input", "org.acer5920g.monitor.perm.ask.itunes",
		"org.acer5920g.monitor.perm.check"};
	void *c = CFNotificationCenterGetDistributedCenter();
	for (int i = 0; c && i < 4 && darwinMajor() >= 18; i++) {
		CFStringRef n = CFStringCreateWithCString(0, nm[i], kCFStringEncodingUTF8);
		if (n) {
			CFNotificationCenterAddObserver(c, &observer, permAsked, n, 0, 4);
			CFRelease(n);
		}
	}
}
#include "mon_ddc.inc"                         /* ddc1: external monitors and TVs */
static volatile int gPrefsPosted;                 /* leoitems7d: the pane posted; refresh on the next tick */
static void tick(CFRunLoopTimerRef t, void *info) {
	id pool = m0(m0(C("NSAutoreleasePool"), "alloc"), "init");
	gTicks++;                                      /* 1.8: every 0.5 s */
	if (gTicks == 90)                              /* touch1: 45 s after the start, for a touchscreen that came up late */
		permTouch();
	osdPoll();
	ddcTick();                                     /* ddc1 */
	if (gCapsOn && !gScreensAsleep)
		capsTick(0, 0);                            /* 3.4.0; B2: not while the screens sleep */
	if (gTicks % 20 == 10)
		tcTick();                                  /* tcha1 */
	if (gTicks % 2 == 0) {
		if (gAcerLap && (gLapFam == MON_FAM_5920G || gIs8730) && !gFusBg)   /* fus1 */
			subTick();                             /* 3.3.5: the subwoofer pin 0x16 is the 5920 / 5920G's own */
		/* 2.8.5 (owner): AirPods control on 10.14 Mojave and older only; 3.3.5: on the Acer laptops and real Macs */
		if (darwinMajor() <= 18 && !gFusBg && ((gLapFam >= MON_FAM_5920G && gLapFam <= MON_FAM_ACER_MV) || gTier == MON_TIER_VINTAGE)) {   /* fus1: the radio is shared */
			pods_tick();
			podsEvents();                          /* 2.9.8, second round */
		}
		/* 2.8.1: playing / idle at once, the rest every 10 s. r1529y (A-APP-10): with CoreAudio listeners (10.6+) only
		   after a change and on the two passes after it, else once a minute; 10.4 / 10.5 (no listeners) as before */
		static int playWas = -1, recheck;
		int ch = aud_changed(1);
		if (ch > 0)
			recheck = 2;
		if (ch < 0) {
			int play = aud_out_running();
			if (play != playWas || gTicks % 20 == 6) {
				playWas = play;
				audLog();
			}
		} else if (ch > 0 || (recheck > 0 && recheck--) || gTicks % 120 == 6)
			audLog();
	}
	/* 2.8 (21 Nov log: a WindowServer wakeups report had AspireSMC at 9 % of the samples, most of it reading all of
	   SMC5920G's properties every 5 s with nothing shown): every 2 s while the menu is open, every 5 s while the
	   readings are in the menu bar, else every 30 s (the menu reads fresh when it opens) */
	static int postAt = -4;
	if (gTicks % (gOpen ? 4 : gShowReadings ? 10 : 60) == 0 || (gPrefsPosted && gTicks - postAt >= 4)) {
		if (gPrefsPosted) {                        /* leoitems7d: the pane's switch shows at once, at most every 2 s */
			gPrefsPosted = 0;
			postAt = gTicks;
		}
		refresh();
	}
	if (isOpen >= 0 && gTicks % 4 == 2)
		isLive();                                  /* istat8: an open reading menu, every 2 s (nothing while closed) */
	if (gTicks % 2 == 1)
		pbApply();                                 /* podsbar1: the AirPods item (a copy of the state, no I/O) */
	if (gTicks % 10 == 5)
		applyIcon(0);                              /* 2.8: the pane may have changed the icon */
	/* 3.2: by the clock, not the tick count: 10.9+ may nap this app and slow the tick a lot (27 Nov: no idle line in a
	   boot whose screen slept for 15 minutes) */
	static CFAbsoluteTime idleAt;
	CFAbsoluteTime nowT = CFAbsoluteTimeGetCurrent();
	if (nowT - idleAt >= 60.0 || nowT < idleAt) {
		idleAt = nowT;
		idleWatch();                               /* 2.9.9: once a minute */
	}
	awakeTick();                                   /* 10 Dec: Keep Awake end and guards */
	batteryGuard(0);                               /* 3.2: every 10 s at most */
	m0(pool, "drain");
}

/* ---- actions (types "v@:@") ---- */
static void aPodsMode(id self, SEL _c, id sender) { pods_send(PODS_CMD_MODE, (int)mGetLong(sender, "tag")); }
static void aPodsConn(id self, SEL _c, id sender) {        /* 2.9.8, second round */
	if (pods_connect() != 0)
		NSBeep();
}
static void aPodsDisc(id self, SEL _c, id sender) {
	if (pods_disconnect() != 0)
		NSBeep();
	podsLine();
}
static void aPodsCa(id self, SEL _c, id sender) {
	PodsState p;
	pods_get(&p);
	pods_send(PODS_CMD_CA, p.ca != 1);
}
static void aPodsEar(id self, SEL _c, id sender) { pods_earpause_set(!pods_earpause_get()); podsLine(); }
static void aPodsRoute(id self, SEL _c, id sender) { pods_earroute_set(!pods_earroute_get()); podsLine(); }
static void aFan(id self, SEL _c, id sender) {
	int l = (int)mGetLong(sender, "tag");
	if (mon_set_fan(l) != 0) {
		NSBeep();
		return;
	}
	gWantFan = l;
	gFanApplied = 1;
	mon_save_fan_pref(l);
	refresh();
}

/* continuous: every step of a drag; only whole-percent changes go to the display */
static void aBright(id self, SEL _c, id sender) {
	int v = (int)(mGetDouble(sender, "doubleValue") + 0.5);
	gBrightHold = CFAbsoluteTimeGetCurrent() + 3.0;
	if (v == gBrightSent)
		return;
	double t0 = CFAbsoluteTimeGetCurrent();
	int kr = mon_set_brightness(v);
	ddcFollow(v);                                  /* ddc1: the external screens at once */
	double ms = (CFAbsoluteTimeGetCurrent() - t0) * 1000.0;
	if (kr == 0)
		gBrightSent = v;
	/* 1.8: "the system freezes for a second when changing brightness" (10.7+): how long the set call itself takes */
	if (ms >= 40.0)
		syslog(5, "AspireSMC: brightness %d %% took %d ms (result 0x%x)", v, (int)ms, (unsigned)kr);
}

static void radio(int dev, id sender) {
	if (mon_set_radio(dev, (int)mGetLong(sender, "tag")) != 0)
		NSBeep();
	else
		gQuickFastUntil = CFAbsoluteTimeGetCurrent() + 6.0;   /* B1: the display follows the switch at once */
	refresh();
}
static void aWifi(id self, SEL _c, id sender) { radio(0, sender); }
static void aBt(id self, SEL _c, id sender) { radio(1, sender); }

static void aPin(id self, SEL _c, id sender) {
	int code = mon_led_gpio_code((int)mGetLong(sender, "tag"));
	if (mon_set_led_gpio(code) != 0) {
		NSBeep();
		return;
	}
	gWantPin = code;
	gPinApplied = 1;
	mon_pref_set_int("WlanLedGpio", code);
	refresh();
}

static void aLed(id self, SEL _c, id sender) {
	int m = (int)mGetLong(sender, "tag");
	if (mon_set_led(m) != 0) {
		NSBeep();
		return;
	}
	gWantLed = m;
	gLedApplied = 1;
	mon_pref_set_int("WlanLedMode", m);
	refresh();
}

/* All Lights Off (checked) / back on: WiFi light + keyboard lights, the old settings kept by mon_lights_off */
static void aLights(id self, SEL _c, id sender) {
	int off = mGetLong(sender, "state") == 0;
	if (mon_lights_off(off) != 0)
		NSBeep();
	gWantLed = mon_pref_get_int("WlanLedMode", MON_LED_AUTO, MON_LED_OFF, -1);
	gLedApplied = 1;
	gKbdOff = 0;                                   /* r1529y review: the user's choice now */
	refresh();
}

static void aPrefs(id self, SEL _c, id sender) {
	char p[512];
	const char *home = getenv("HOME");
	id ws = m0(C("NSWorkspace"), "sharedWorkspace");
	snprintf(p, sizeof(p), "/Library/PreferencePanes/AspireSMC.prefPane");      /* 1.9: renamed; the old name as fallback */
	if (access(p, 0) != 0)                         /* c7d: double-clicked and installed for one user */
		snprintf(p, sizeof(p), "%s/Library/PreferencePanes/AspireSMC.prefPane", home ? home : "");
	if (access(p, 0) != 0)
		snprintf(p, sizeof(p), "/Library/PreferencePanes/Acer5920G.prefPane");
	if (access(p, 0) != 0)
		snprintf(p, sizeof(p), "%s/Library/PreferencePanes/Acer5920G.prefPane", home ? home : "");
	if (access(p, 0) != 0 || !mB1(ws, "openFile:", ns(p)))
		NSBeep();
}
static void aReadingsPrefs(id self, SEL _c, id sender) {   /* 10 Dec: the pane opens its menu bar sheet */
	mon_pref_set_str("PaneOpen", "menubar");
	aPrefs(self, _c, sender);
}

/* XML-escape a path into the LaunchAgent plist */
static void xmlPath(const char *in, char *out, size_t n) {
	size_t w = 0;
	for (size_t i = 0; in[i] && w + 6 < n; i++) {
		const char *rep = in[i] == '&' ? "&amp;" : in[i] == '<' ? "&lt;" : in[i] == '>' ? "&gt;" : 0;
		if (rep)
			for (size_t k = 0; rep[k]; k++) out[w++] = rep[k];
		else
			out[w++] = in[i];
	}
	out[w] = 0;
}

static void refresh(void);
static void aAvail(id self, SEL _c, id sender) {   /* ui7i: Show Unavailable Items */
	int on = !mon_pref_get_int("MenuShowUnavailable", 0, 1, 0);
	mon_pref_set_int("MenuShowUnavailable", on);
	mLong(sender, "setState:", on);
	refresh();
}
static void aLogin(id self, SEL _c, id sender) {
	char p[512], dir[512], exe[1024], esc[1200];
	agentPath(p, sizeof(p));
	int t = darwinMajor() == 8, on = t ? login104(-1) : access(p, 0) == 0;
	if (on > 1) {
		loginSay("AspireSMC opens at login for every account", "It was set up for all accounts, so it can\xE2\x80\x99t "
			"be turned off for just this one.");
		refresh();                                 /* c7e: the click must not take the tick off */
		return;
	}
	if (on) {
		if ((t ? login104(0) & 1 : unlink(p)) != 0)
			NSBeep();
		refresh();
		return;
	}
	id ep = m0(m0(C("NSBundle"), "mainBundle"), "executablePath");
	if (!ep || !CFStringGetCString((CFStringRef)ep, exe, sizeof(exe), kCFStringEncodingUTF8)) {
		NSBeep();
		return;
	}
	if (!strncmp(exe, "/Volumes/", 9) || strstr(exe, "/AppTranslocation/")) {   /* c7d: gone after Eject */
		loginSay("Copy AspireSMC to Applications first", "This copy can\xE2\x80\x99t open at login from where it is. "
			"Drag it to Applications, open that copy and choose Open at Login there.");
		return;
	}
	if (t) {
		if (!(login104(1) & 1))
			NSBeep();
		refresh();
		return;
	}
	const char *home = getenv("HOME");
	snprintf(dir, sizeof(dir), "%s/Library/LaunchAgents", home ? home : "");
	mkdir(dir, 0755);
	xmlPath(exe, esc, sizeof(esc));
	FILE *f = fopen(p, "w");
	if (!f) {
		NSBeep();
		return;
	}
	fputs("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
		  "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
		  "<plist version=\"1.0\">\n<dict>\n\t<key>Label</key>\n\t<string>" APP_ID "</string>\n"
		  "\t<key>ProgramArguments</key>\n\t<array>\n\t\t<string>", f);
	fputs(esc, f);
	fputs("</string>\n\t</array>\n\t<key>RunAtLoad</key>\n\t<true/>\n\t<key>LimitLoadToSessionType</key>\n"
		  "\t<string>Aqua</string>\n</dict>\n</plist>\n", f);
	fclose(f);
	refresh();
}

static void aShowReadings(id self, SEL _c, id sender) {
	gShowReadings = !gShowReadings;
	CFStringRef k = CFStringCreateWithCString(0, "ShowReadings", kCFStringEncodingUTF8);
	CFStringRef a = CFStringCreateWithCString(0, APP_ID, kCFStringEncodingUTF8);
	if (k && a) {
		CFPreferencesSetAppValue(k, gShowReadings ? (CFTypeRef)kCFBooleanTrue : (CFTypeRef)kCFBooleanFalse, a);
		CFPreferencesAppSynchronize(a);
	}
	if (k) CFRelease(k);
	if (a) CFRelease(a);
	refresh();
}

/* 2.7: the Finder's own eject (unmount, then eject the card) */
static void aEjectSd(id self, SEL _c, id sender) {
	if (!gSdMnt[0])
		return;
	BOOL ok = ((BOOL (*)(id, SEL, id))objc_msgSend)(m0(C("NSWorkspace"), "sharedWorkspace"), S("unmountAndEjectDeviceAtPath:"), ns(gSdMnt));
	syslog(5, "AspireSMC: eject SD card %s: %s", gSdMnt, ok ? "done" : "failed");
	if (!ok)
		NSBeep();
	gSdMnt[0] = 0;
	refresh();
}

static void aQuit(id self, SEL _c, id sender) { ddcQuit(); awStop("quit"); m1(m0(C("NSApplication"), "sharedApplication"), "terminate:", (id)0); }

/* ---- 1.8: on-screen display ---- */
/* 2.6 (on request):
   - brightness (Fn + arrows) is shown by the system's own bezel: BezelServices' BSDoGraphicWithMeterAndTimeout
     (BezelUIServer, 10.5 - 10.12) or OSD.framework's OSDManager (10.10 and later) - the very picture F1 / F2 give on
     a Mac of that OS X version. Preference OsdNative = 0 goes back to our own panel.
   - our own panel (WiFi, Bluetooth, power source, battery low: the system has no picture for these) follows the
     system's look: 10.6 - 10.9 dark translucent 210 x 206 with white art and blocks; 10.10 - 10.15 light frosted
     200 x 200 with dark art; 11 and later dark frosted 200 x 200 with a thin bar. */
extern void *dlopen(const char *path, int mode);
extern void *dlsym(void *handle, const char *symbol);
static CGFloat osMenuPt(void) {
	static CGFloat v;
	if (v <= 0) {
		id f = ((id (*)(id, SEL, CGFloat))objc_msgSend)(C("NSFont"), S("menuFontOfSize:"), 0.0);   /* 10.0 */
		v = f ? ((CGFloat (*)(id, SEL))MSG_FP)(f, S("pointSize")) : 12.0;
		if (v < 12.0) v = 12.0;
		if (v > 14.0) v = 14.0;
	}
	return v;
}
static int th2Menu(void) {
	static int v = -1;
	if (v < 0)
		v = darwinMajor() >= 25;
	return v;
}
static int darwinMajor(void) {
	static int v;
	if (!v) {
		char b[32] = "";
		size_t n = sizeof(b) - 1;
		v = 10;
		(void)n;
		if (!mon_osrelease(b, sizeof(b))) {        /* shots7f D (tiger-sysctl): uname() on 10.4 */
			int x = 0;
			for (const char *p = b; *p >= '0' && *p <= '9'; p++)
				x = x * 10 + (*p - '0');
			if (x >= 8)
				v = x;
		}
	}
	return v;
}
/* level 0 - 16. Returns 1 when the system's bezel was asked to show it. */
static int osdNativeBright(int level) {
	static int tried, logged;
	static void *(*bs)(uint32_t, uint32_t, int, float, int);
	static id mgr;
	static const char *osdSel = "showImage:onDisplayID:priority:msecUntilFade:filledChiclets:totalChiclets:locked:";
	if (!mon_pref_get_int("OsdNative", 0, 1, 1) || level < 0)
		return 0;
	if (!tried) {
		tried = 1;
		void *h = dlopen("/System/Library/PrivateFrameworks/BezelServices.framework/Versions/A/BezelServices", 1);
		if (h)
			bs = (void *(*)(uint32_t, uint32_t, int, float, int))dlsym(h, "BSDoGraphicWithMeterAndTimeout");
		if (!bs && dlopen("/System/Library/PrivateFrameworks/OSD.framework/Versions/A/OSD", 1)) {
			mgr = ((BOOL (*)(id, SEL, SEL))objc_msgSend)(C("OSDManager"), S("respondsToSelector:"), S("sharedManager")) ?
				m0(C("OSDManager"), "sharedManager") : 0;   /* selfix7e: private API is asked first */
			if (mgr && !((BOOL (*)(id, SEL, SEL))objc_msgSend)(mgr, S("respondsToSelector:"), S(osdSel)))
				mgr = 0;
		}
	}
	if (!logged) {
		logged = 1;
		syslog(5, "AspireSMC: brightness display: %s", bs ? "the system's bezel (BezelServices)" : mgr ?
			"the system's bezel (OSD.framework)" : "our own panel (no system bezel interface found)");
	}
	uint32_t (*mainDisplay)(void) = (uint32_t (*)(void))dlsym((void *)-2, "CGMainDisplayID");
	uint32_t disp = mainDisplay ? mainDisplay() : 0;
	if (bs) {
		bs(disp, 0xFFFFFFF7u, 0, (float)level / 16.0f, 1);         /* BSGraphicBacklightMeter */
		return 1;
	}
	if (mgr) {
		((void (*)(id, SEL, long long, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, BOOL))objc_msgSend)(mgr, S(osdSel),   /* sel-ok: mgr was set to nil above unless it responds to osdSel */
			1LL, disp, 0x1F4u, 1000u, (uint32_t)level, 16u, 0);      /* OSDGraphicBacklight */
		return 1;
	}
	return 0;
}
#include "osd_hud.inc"

/* AspireSMC: the AirPods card a newer iPhone shows when they connect - the earbuds, their name, and a bar each for left,
   right and the case (a bolt while charging), drawn in the running system's look by osd_hud.inc */
static PodsState gCard;
static void cardBolt(CGFloat x, CGFloat y, CGFloat ink) {
	static const CGFloat pt[6][2] = {{5, 11}, {0, 4.6}, {3.6, 4.6}, {2.4, 0}, {8, 6.4}, {4.4, 6.4}};
	id p = hudPath();
	for (int i = 0; i < 6; i++)
		((void (*)(id, SEL, NSPoint))objc_msgSend)(p, hS(i ? "lineToPoint:" : "moveToPoint:"), hP(x + pt[i][0], y + pt[i][1]));
	h0(p, "closePath");
	h0(hWhite(ink, 0.95), "set");
	h0(p, "fill");
}
/* which AirPods: the model number (Apple's "Identify your AirPods" list), else the name */
static int cardFamily(const PodsState *p) {
	static const char *const pro[] = {"A2083", "A2084", "A2698", "A2699", "A2931", "A3047", "A3048", "A3049", "A3063",
		"A3064", "A3065", 0};
	static const char *const lng[] = {"A1523", "A1722", "A2031", "A2032", 0};
	static const char *const max[] = {"A2096", "A3184", "A3454", 0};
	for (int i = 0; pro[i]; i++) if (strstr(p->model, pro[i])) return HUD_PODS_PRO;
	for (int i = 0; lng[i]; i++) if (strstr(p->model, lng[i])) return HUD_PODS_LONG;
	for (int i = 0; max[i]; i++) if (strstr(p->model, max[i])) return HUD_PODS_MAX;
	if (p->model[0] == 'A')                        /* AirPods 3, 4 and 5 (A2564 ... A3533) */
		return HUD_PODS_MID;
	return strstr(p->name, "Max") ? HUD_PODS_MAX : strstr(p->name, "Pro") ? HUD_PODS_PRO : HUD_PODS_MID;
}
/* the card's measures per look: padding, picture, title and row type sizes, row step */
static void cardMetrics(int look, CGFloat *pad, CGFloat *art, CGFloat *tf, CGFloat *rf, CGFloat *step) {
	*pad = look == 3 ? 16 : 18;
	*art = look == 3 ? 60 : 72;
	*tf = look == 3 ? 13 : look == 1 ? 14 : 14;
	*rf = look == 3 ? 11 : 12;
	*step = look == 3 ? 17 : 19;
}
static void cardSize(void) {                       /* the card fits its words: never cut */
	static const char *const nm[3] = {"Left", "Right", "Case"};
	int look = hudLookFor(hudDarwin());
	CGFloat pad, art, tf, rf, step;
	cardMetrics(look, &pad, &art, &tf, &rf, &step);
	int keep = gOsdStyle;
	gOsdStyle = look;                              /* the fonts of this look, for measuring */
	int rows = 0;
	for (int k = 0; k < 3; k++) if (gCard.batt[k] >= 0) rows++;
	if (!rows) rows = 1;
	CGFloat lw = 0;
	for (int k = 0; k < 3; k++) { CGFloat t = hudTextW(nm[k], rf, 0); if (t > lw) lw = t; }
	{ CGFloat t = hudTextW("Battery", rf, 0); if (t > lw) lw = t; }
	CGFloat need = pad + art + 16 + hudTextW(gCard.name[0] ? gCard.name : "AirPods", tf, 2) + pad;
	CGFloat rowNeed = pad + art + 16 + lw + 10 + 120 + 8 + 14 + hudTextW("100%", rf, 0) + pad;
	if (rowNeed > need) need = rowNeed;
	gHudCardW = need > 420 ? 420 : need;
	CGFloat block = tf + 4 + 8 + rows * step;
	gHudCardH = pad * 2 + (block > art ? block : art);
	gOsdStyle = keep;
}
static void cardDraw(CGFloat ink, CGFloat w, CGFloat h) {
	static const char *const nm[3] = {"Left", "Right", "Case"};
	CGFloat pad, art, tf, rf, step;
	cardMetrics(gOsdStyle, &pad, &art, &tf, &rf, &step);
	CGFloat a = gOsdStyle == 0 || gOsdDark ? 0.94 : 0.84, sub = a * (gOsdStyle == 0 ? 0.85 : 0.72);
	int fam = cardFamily(&gCard), rows = 0, chg = 0;
	for (int k = 0; k < 3; k++) if (gCard.batt[k] >= 0) { rows++; chg |= gCard.chg[k]; }
	/* the picture: the pair (or the headphones), true to the model, a soft well behind it on the newer looks */
	CGFloat ax = pad, ay = (h - art) / 2.0;
	if (gOsdStyle >= 2)
		hudFill(hR(ax, ay, art, art), gOsdStyle == 3 ? art / 2 : 16, ink, gOsdDark ? 0.10 : 0.06);
	CGFloat in = gOsdStyle == 3 ? art * 0.15 : gOsdStyle == 2 ? art * 0.09 : 0;
	hudIcon(HUD_G_PODS + fam * 2, hR(ax + in, ay + in, art - 2 * in, art - 2 * in), ink, a);
	/* the words: the name, then one row per part that reported, all centred as a block beside the picture */
	CGFloat tx = ax + art + 16, block = tf + 4 + 8 + (rows ? rows : 1) * step;
	CGFloat top = (h + block) / 2.0;               /* the block's top edge */
	char t[64];
	snprintf(t, sizeof(t), "%s", gCard.name[0] ? gCard.name : "AirPods");
	hudText(t, tx, top - tf - 4, tf, gOsdStyle == 0 ? 3 : 2, ink, a);
	if (!rows) {
		hudText("Battery not reported yet", tx, top - tf - 12 - step + 3, rf, 0, ink, sub);
		return;
	}
	CGFloat lw = 0;
	for (int k = 0; k < 3; k++) { CGFloat q = hudTextW(fam == HUD_PODS_MAX ? "Battery" : nm[k], rf, 0); if (q > lw) lw = q; }
	CGFloat pw = hudTextW("100%", rf, 0), px = w - pad;      /* percentages right-aligned on the padding */
	CGFloat bx = tx + lw + 10, be = px - pw - 8 - (chg ? 14 : 0), bh = gOsdStyle == 1 ? 5 : 6;
	int row = 0;
	for (int k = 0; k < 3; k++) {
		if (gCard.batt[k] < 0)
			continue;
		CGFloat y = top - tf - 12 - ++row * step + 3;    /* the row's text origin */
		int pct = gCard.batt[k] > 100 ? 100 : gCard.batt[k];
		CGFloat mid = y + rf * 0.62;                       /* the text's middle, where the bar sits */
		hudText(fam == HUD_PODS_MAX ? "Battery" : nm[k], tx, y, rf, 0, ink, sub);
		CGFloat r = gOsdStyle == 1 ? 1.0 : bh / 2;
		hudFill(hR(bx, mid - bh / 2, be - bx, bh), r, ink, gOsdStyle == 0 ? 0.28 : gOsdDark ? 0.20 : 0.14);
		if (pct > 0) {
			CGFloat fw = (be - bx) * pct / 100.0;
			hudFill(hR(bx, mid - bh / 2, fw < bh ? bh : fw, bh), r, ink, pct <= 10 ? a * 0.55 : a);
		}
		if (gCard.chg[k])
			cardBolt(be + 5, mid - 5.5, ink);
		snprintf(t, sizeof(t), "%d%%", pct);
		hudText(t, px - hudTextW(t, rf, 0), y, rf, 0, ink, a);
	}
}
static void osdCard(const PodsState *p) {
	gCard = *p;
	gHudCardDraw = cardDraw;
	cardSize();
	osdPresentCard(4.0);
}

/* notices (Growl before Notification Center, and Notification Center): a picture of the notice's symbol on a tile in
   the running OS's display look, so a notice reads like the brightness and volume displays. Written once per look
   and light/dark into the app's Caches folder; nothing runs until a notice is sent. */
static const char *noticeImage(const char *kind) {
	static char path[600];
	int g = strstr(kind, "AirPod") ? HUD_G_PODS + HUD_PODS_PRO * 2 : strstr(kind, "Processor") ? MON_ICON_TEMP :
		strstr(kind, "battery low") ? HUD_G_BATT + 2 : MON_ICON_SYSTEM;
	int d = hudDarwin(), look = hudLookFor(d), dark = look ? hudIsDark(d) : 1;
	char home[400];
	id hm = ((id (*)(void))dlsym((void *)-2, "NSHomeDirectory"))();
	const char *hc = hm ? ((const char *(*)(id, SEL))objc_msgSend)(hm, hS("fileSystemRepresentation")) : 0;
	if (!hc || strlen(hc) > sizeof(home) - 1)
		return 0;
	snprintf(home, sizeof(home), "%s", hc);
	snprintf(path, sizeof(path), "%s/Library/Caches/AspireSMC-notice-%d-%d%c.tiff", home, g, look, dark ? 'd' : 'l');
	if (access(path, 0) == 0)
		return path;
	CGFloat side = 128, keepScale = gOsdScale, ink = dark ? 1.0 : 0.13;
	int keepStyle = gOsdStyle;
	gOsdStyle = look;
	gOsdScale = 2.0;
	NSSize sz = {side, side};
	id img = ((id (*)(id, SEL, NSSize))objc_msgSend)(h0(hC("NSImage"), "alloc"), hS("initWithSize:"), sz);
	if (img) {
		h0(img, "lockFocus");
		CGFloat rad = look == 3 ? 30 : look == 2 ? 28 : look == 1 ? 24 : 22;
		if (look == 0)
			hudFill(hR(0, 0, side, side), rad, 0.0, 0.62);
		else
			hudFill(hR(0, 0, side, side), rad, dark ? 0.16 : 0.96, 0.94);
		if (look == 3)
			hudStrokeRound(hR(0.5, 0.5, side - 1, side - 1), rad, dark ? 1.0 : 0.0, dark ? 0.18 : 0.10, 1.0);
		hudIcon(g, hR(24, 24, side - 48, side - 48), ink, look == 0 ? 1.0 : 0.88);
		h0(img, "unlockFocus");
		id tiff = h0(img, "TIFFRepresentation");
		BOOL ok = tiff && ((BOOL (*)(id, SEL, id, BOOL))objc_msgSend)(tiff, hS("writeToFile:atomically:"), hStr(path), (BOOL)1);
		h0(img, "release");
		hudReleaseImages();                            /* the 2x copies are not the display's: drop them */
		if (!ok)
			path[0] = 0;
	} else
		path[0] = 0;
	gOsdStyle = keepStyle;
	gOsdScale = keepScale;
	return path[0] ? path : 0;
}

/* shots7f D (growl): a notice with no Growl and no Notification Center (10.4 - 10.7) on the app's own display: the
   notice's symbol and title (and its text where the look has a second line); needs nothing from the OS */
static void noticeOsd(const char *kind, const char *title, const char *body) {
	int g = strstr(kind, "AirPod") ? MON_ICON_PODS : strstr(kind, "Processor") ? MON_ICON_TEMP :
		strstr(kind, "battery low") ? MON_ICON_BATTERY : strstr(kind, "Keep awake") ? HUD_G_CUP_OFF : MON_ICON_SYSTEM;
	osdShowNotice(g, title, body);
}

/* the AirPods' events: the card once a connection, the noise mode the AirPods or a key changed, a failed Connect */
static void podsEvents(void) {
	static const char *const mn[5] = {"", "Noise Control Off", "Noise Cancellation", "Transparency", "Adaptive"};
	int e = pods_event();
	if (!e)
		return;
	PodsState p;
	pods_get(&p);
	if (e & PODS_EV_CARD)
		osdCard(&p);
	else if ((e & PODS_EV_MODE) && p.mode >= 1 && p.mode <= 4)
		osdShow(MON_ICON_NC_OFF + p.mode - 1, -1, mn[p.mode]);   /* 25 Dec: the mode's own icon */
	if (e & PODS_EV_CONNFAIL)
		osdShow(MON_ICON_PODS, -1, "Couldn\xE2\x80\x99t Connect");
	podsLine();
}
/* 2.9.8, second round: the launch-key actions for the AirPods (MON_KA_PODS_*) */
static void podsKey(int link) {
	PodsState p;
	if (darwinMajor() > 18) {                      /* 10.15 and later control AirPods themselves */
		osdShow(MON_ICON_PODS, -1, "Use the Sound Menu");
		return;
	}
	pods_get(&p);
	if (!link) {
		if (p.link == 2)
			pods_send(PODS_CMD_NOISE_NEXT, 0);     /* the display comes when the AirPods report the new mode */
		else
			osdShow(MON_ICON_PODS, -1, "AirPods Not Connected");
	} else if ((p.link >= 1 && p.link <= 3) || p.link == 5) {   /* pods-handoff: 5 = sound only for now */
		pods_disconnect();
		osdShow(MON_ICON_PODS, -1, "Disconnected");
	} else if (p.link == 4) {
		osdShow(MON_ICON_PODS, -1, "Not Paired Here");   /* 3.3 */
	} else
		osdShow(MON_ICON_PODS, -1, pods_connect() == 0 ? "Connecting\xE2\x80\xA6" : "No AirPods Paired");
}

/* twice a second: follow brightness, radios, power source and battery */
static void osdPoll(void) {
	static int pr = MON_NA, pa = MON_NA, pc = MON_NA, first = 1;   /* brightness (b) is read but not shown (2.4) */
	static double last;
	double now = CFAbsoluteTimeGetCurrent();
	if (last > 0 && now - last > 6.0)                   /* the Mac slept: radios and power settle for a while */
		gQuietUntil = now + 45.0;
	last = now;
	/* B1 (review 3, 9 Dec): 5 registry reads twice a second all session were too many for four displays. Now every 2 s;
	   every tick only while a display is on screen and for 6 s after a radio is switched here; at once when SMC5920G
	   says its radios changed (radiosChanged: its interest message) and when OS X reports a power-source change
	   (psChanged: AppleSmartBattery's update, which covers the adapter) */
	if (!first && gOsdState == 0 && now >= gQuickFastUntil && now >= gQuickReadAt && now - gQuickReadAt < 1.9)
		return;
	gQuickReadAt = now;
	int b, r, a, c;
	mon_read_quick(&b, &r, &a, &c);
	mon_radio_watch(radiosChanged);                /* B1: once SMC5920G is found (no lookup of its own) */
	if (!first && now >= gQuietUntil) {
		/* 2.4 (on request): no display for brightness changes OS X makes (it shows its own); Fn + arrows: ecBright() */
		if (!na(r) && !na(pr) && ((r ^ pr) & 1))
			osdShow((r & 1) ? MON_ICON_WIFI : HUD_G_WIFI_OFF, -1, wifiText((r & 1) ? "Wi-Fi On" : "Wi-Fi Off"));
		else if (!na(r) && !na(pr) && ((r ^ pr) & 2))
			osdShow((r & 2) ? HUD_G_BT : HUD_G_BT_OFF, -1, (r & 2) ? "Bluetooth On" : "Bluetooth Off");
		else if (!na(a) && !na(pa) && a != pa)
			osdShow(a ? MON_ICON_PLUG : MON_ICON_BATTERY, -1, a ? "Power Adapter" : "On Battery");
		else if (a == 0 && !na(c) && !na(pc) && c <= 10 && pc > 10)
			osdShow(MON_ICON_BATTERY, (c * 16 + 50) / 100, "Battery Low");
	}
	first = 0;
	(void)b; pr = r; pa = a; pc = c;
}

/* 1.8: Web key -> the default handler of http, Mail key -> Mail */
static void launchBundle(const char *bid, const char *fallback) {
	id ws = m0(C("NSWorkspace"), "sharedWorkspace");
	const char *ids[2] = {bid, fallback};
	for (int i = 0; i < 2; i++) {
		if (!ids[i] || !ids[i][0])
			continue;
		BOOL ok = ((BOOL (*)(id, SEL, id, unsigned long, id, id *))objc_msgSend)(ws,
			S("launchAppWithBundleIdentifier:options:additionalEventParamDescriptor:launchIdentifier:"), ns(ids[i]),
			0x00010000 /* NSWorkspaceLaunchAsync */, (id)0, (id *)0);
		syslog(5, "AspireSMC: launch %s %s", ids[i], ok ? "ok" : "failed");
		if (ok)
			return;
	}
	NSBeep();
}
static void openBrowser(void) {
	char bid[128] = "";
	CFStringRef http = CFStringCreateWithCString(0, "http", kCFStringEncodingUTF8);
	CFStringRef h = http ? LSCopyDefaultHandlerForURLScheme(http) : 0;
	if (h) {
		CFStringGetCString(h, bid, sizeof(bid), kCFStringEncodingUTF8);
		CFRelease(h);
	}
	if (http) CFRelease(http);
	launchBundle(bid, "com.apple.Safari");
}

/* little-man key / Lock Screen menu item. 1.7 (19 Nov): the key did nothing on the owner's installs, with no way to tell
   whether F19 arrived or the lock failed: every step is logged (system.log, "Acer5920G Monitor"), the menu has a Lock
   Screen item (same code without the key), and 10.7+ locks through login.framework's SACLockScreenImmediate (the lock
   screen itself), CGSession -suspend (login window, session kept) being the 10.6 way and the fallback. */
extern void *dlopen(const char *, int);
extern void *dlsym(void *, const char *);
#define LOGN 5                                   /* LOG_NOTICE */
static void lockScreen(const char *why) {
	void *h = dlopen("/System/Library/PrivateFrameworks/login.framework/Versions/Current/login", 1);
	int (*sac)(void) = h ? (int (*)(void))dlsym(h, "SACLockScreenImmediate") : 0;
	if (sac) {
		int r = sac();
		syslog(LOGN, "AspireSMC: lock (%s) SACLockScreenImmediate = %d", why, r);
		if (r == 0)
			return;
	}
	if (access(CGSESSION, 1) != 0) {
		syslog(LOGN, "AspireSMC: lock (%s) no CGSession on this system", why);
		NSBeep();
		return;
	}
	id args = m1(C("NSArray"), "arrayWithObject:", ns("-suspend"));
	id t = m2(C("NSTask"), "launchedTaskWithLaunchPath:arguments:", ns(CGSESSION), args);
	syslog(LOGN, "AspireSMC: lock (%s) CGSession -suspend %s", why, t ? "started" : "failed");
	if (!t)
		NSBeep();
}
static void aLock(id self, SEL _c, id sender) { lockScreen("menu"); }

/* 2.4: Fn + Right / Left. The EC has already changed the backlight by one of its ten levels and typed e04e / e06f
   (key map: F17 / 0x68); OS X knows nothing of it, so this is the one brightness change that gets our display.
   The level shown = the EC level SMC5920G last published, moved one step (the next reading corrects it). */
static void ecBright(int dir) {
	int l = na(gR.ec_blvl) ? -1 : gR.ec_blvl + dir;
	if (l < 0 && !na(gR.ec_blvl)) l = 0;
	if (l > 9) l = 9;
	if (l >= 0)
		gR.ec_blvl = l;
	int lv = l < 0 ? -1 : ((l + 1) * 16 + 5) / 10;
	if (!mon_pref_get_int("ShowOSD", 0, 1, 1) || osdNativeBright(lv))
		return;
	osdShow(MON_ICON_SUN, lv, "");
}

/* 2.4: the little-person key (e012 -> F16): Launchpad on 10.7 and later, the Applications folder on 10.6 */
static void openApps(void) {
	id ws = m0(C("NSWorkspace"), "sharedWorkspace");
	BOOL ok = ((BOOL (*)(id, SEL, id, unsigned long, id, id *))objc_msgSend)(ws,
		S("launchAppWithBundleIdentifier:options:additionalEventParamDescriptor:launchIdentifier:"), ns("com.apple.launchpad.launcher"),
		0x00010000 /* NSWorkspaceLaunchAsync */, (id)0, (id *)0);
	if (!ok)
		ok = ((BOOL (*)(id, SEL, id))objc_msgSend)(ws, S("openFile:"), ns("/Applications"));
	syslog(5, "AspireSMC: arcade key: %s", ok ? "Launchpad / Applications opened" : "failed");
	if (!ok)
		NSBeep();
}

/* 26 Nov (owner: launch keys get an "Other..." choice and more fun actions) */
static const char *nsUtf8(id o) { return o ? ((const char *(*)(id, SEL))objc_msgSend)(o, S("UTF8String")) : 0; }
/* the app or file picked in the pane for key <id>: KeyApp<id> (path), KeyBid<id> (an app's bundle id, used when the app
   has moved since it was picked) */
static void openPicked(int key) {
	char k[16], path[1024], bid[256], nm[128] = "";
	snprintf(k, sizeof(k), "KeyApp%d", key);
	mon_pref_get_str(k, path, sizeof(path));
	snprintf(k, sizeof(k), "KeyBid%d", key);
	mon_pref_get_str(k, bid, sizeof(bid));
	id ws = m0(C("NSWorkspace"), "sharedWorkspace");
	if ((!path[0] || access(path, 0) != 0) && bid[0]) {
		const char *u = nsUtf8(m1(ws, "absolutePathForAppBundleWithIdentifier:", ns(bid)));
		if (u && u[0])
			snprintf(path, sizeof(path), "%s", u);
	}
	if (!path[0]) {
		osdShow(MON_ICON_KEY, -1, "Pick an App in AspireSMC");
		NSBeep();
		return;
	}
	const char *d = nsUtf8(m1(m0(C("NSFileManager"), "defaultManager"), "displayNameAtPath:", ns(path)));
	const char *slash = strrchr(path, '/');
	snprintf(nm, sizeof(nm), "%s", d && d[0] ? d : slash ? slash + 1 : path);
	if (access(path, 0) != 0 || !mB1(ws, "openFile:", ns(path))) {
		char t[160];
		snprintf(t, sizeof(t), "Can\xE2\x80\x99t Open %s", nm);
		osdShow(MON_ICON_KEY, -1, t);
		syslog(LOGN, "AspireSMC: launch key %d: cannot open %s", key, path);
		NSBeep();
		return;
	}
	osdShow(MON_ICON_KEY, -1, nm);
	syslog(LOGN, "AspireSMC: launch key %d: opened %s", key, path);
}
static int openFirst(const char *const *paths, int n) {
	id ws = m0(C("NSWorkspace"), "sharedWorkspace");
	for (int i = 0; i < n; i++)
		if (access(paths[i], 0) == 0 && mB1(ws, "openFile:", ns(paths[i])))
			return 0;
	return -1;
}
static void screenSaver(void) {
	static const char *const p[2] = {"/System/Library/CoreServices/ScreenSaverEngine.app",          /* 10.13 and later */
		"/System/Library/Frameworks/ScreenSaver.framework/Versions/A/Resources/ScreenSaverEngine.app"};
	if (openFirst(p, 2) != 0)
		launchBundle("com.apple.ScreenSaver.Engine", 0);
}
/* libSystem (the struct as Darwin lays it out), as in mon_pods.c */
/* struct app_tm, time, localtime_r: mon_istat9.inc (istat9) */
/* 10.14 and later: the Screenshot app's toolbar. Older: screencapture -i (drag a box, Space for a window), saved where
   the system saves screenshots (com.apple.screencapture location, else the Desktop) */
static void screenShot(void) {
	if (darwinMajor() >= 18) {
		launchBundle("com.apple.screenshot.launcher", 0);
		return;
	}
	char dir[700] = "", file[900];
	CFStringRef k = CFStringCreateWithCString(0, "location", kCFStringEncodingUTF8);
	CFStringRef app = CFStringCreateWithCString(0, "com.apple.screencapture", kCFStringEncodingUTF8);
	CFTypeRef v = (k && app) ? CFPreferencesCopyAppValue(k, app) : 0;
	if (v && CFGetTypeID(v) == CFStringGetTypeID())
		CFStringGetCString((CFStringRef)v, dir, sizeof(dir), kCFStringEncodingUTF8);
	if (v) CFRelease(v);
	if (k) CFRelease(k);
	if (app) CFRelease(app);
	if (dir[0] == '~') {                           /* 3.3.1: not snprintf(dir, ..., dir + 1): source and target overlapped */
		char rest[700];
		snprintf(rest, sizeof(rest), "%s", dir + 1);
		snprintf(dir, sizeof(dir), "%s%s", getenv("HOME") ? getenv("HOME") : "", rest);
	}
	if (!dir[0] || access(dir, 2) != 0)
		snprintf(dir, sizeof(dir), "%s/Desktop", getenv("HOME") ? getenv("HOME") : "/tmp");
	long now = time(0);
	struct app_tm t;
	if (!localtime_r(&now, &t))
		memset(&t, 0, sizeof(t));
	snprintf(file, sizeof(file), "%s/Screen Shot %04d-%02d-%02d at %02d.%02d.%02d.png", dir, t.tm_year + 1900, t.tm_mon + 1,
		t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec);
	id av[2] = {ns("-i"), ns(file)};
	id args = ((id (*)(id, SEL, id *, unsigned long))objc_msgSend)(C("NSArray"), S("arrayWithObjects:count:"), av, 2UL);
	id task = m2(C("NSTask"), "launchedTaskWithLaunchPath:arguments:", ns("/usr/sbin/screencapture"), args);
	syslog(LOGN, "AspireSMC: launch key screenshot %s", task ? "started" : "failed");
	if (!task)
		NSBeep();
}
/* the toggles: they change what the menu's own items change, so the menu and the saved settings agree */
static void radioKey(int dev) {
	int b, r, a, c;
	mon_read_quick(&b, &r, &a, &c);
	if (na(r) || mon_set_radio(dev, (r >> dev) & 1 ? MON_RADIO_OFF : MON_RADIO_ON) != 0) {
		osdShow(dev ? HUD_G_BT_OFF : HUD_G_WIFI_OFF, -1, wifiText(dev ? "No Bluetooth Switch" : "No Wi-Fi Switch"));
		NSBeep();
		return;
	}
	gQuickFastUntil = CFAbsoluteTimeGetCurrent() + 6.0;   /* B1 */
	/* osdPoll shows the change (WiFi and Bluetooth) */
}
static void lightsKey(void) {
	int canLed = !na(gR.led_mode), canKbd = !na(gR.kbd_leds);
	int allOff = (canLed || canKbd) && (!canLed || gR.led_mode == MON_LED_OFF) && (!canKbd || gR.kbd_leds == 0);
	if (mon_lights_off(!allOff) != 0) {
		osdShow(MON_ICON_LIGHT, -1, "No Lights to Switch");
		NSBeep();
		return;
	}
	gWantLed = mon_pref_get_int("WlanLedMode", MON_LED_AUTO, MON_LED_OFF, -1);
	gLedApplied = 1;
	gKbdOff = 0;                                   /* r1529y review: the user's choice now */
	osdShow(MON_ICON_LIGHT, -1, allOff ? "Lights On" : "Lights Off");
	refresh();
}
/* the fan at its top minimum level, or back to what it was (FanBoostPrev) */
static void fanBoostKey(void) {
	int cur = na(gR.fan_menu) ? mon_pref_get_int("FanFloorLevel", 0, 4, 0) : gR.fan_menu;
	int to = cur >= 4 ? mon_pref_get_int("FanBoostPrev", 0, 3, 0) : 4;
	if (!gR.have_smc || mon_set_fan(to) != 0) {
		osdShow(MON_ICON_FAN, -1, "No Fan Control");
		NSBeep();
		return;
	}
	if (to == 4)
		mon_pref_set_int("FanBoostPrev", cur);
	gWantFan = to;
	gFanApplied = 1;
	mon_save_fan_pref(to);
	char t[64];
	if (to == 4)
		snprintf(t, sizeof(t), "Fan Boost On");
	else if (to == 0)
		snprintf(t, sizeof(t), "Fan Boost Off");
	else
		snprintf(t, sizeof(t), "Fan Back to Level %d", to);
	osdShowSteps(MON_ICON_FAN, to, 4, t);
	refresh();
}
/* battery and the hottest core, at a glance */
static void statusKey(void) {
	char t[96] = "";
	int hot = imax2(gR.cpu_t[0], gR.cpu_t[1]);
	int pct = !na(gR.bat_cur) && !na(gR.bat_max) && gR.bat_max > 0 && gR.bat_present > 0 ? (gR.bat_cur * 100 + gR.bat_max / 2) / gR.bat_max : -1;
	if (pct > 100) pct = 100;
	if (pct >= 0 && !na(hot) && hot > 0)
		snprintf(t, sizeof(t), "Battery %d %% \xC2\xB7 Processor %d\xC2\xB0", pct, hot);   /* r1: Processor, as the menu says */
	else if (pct >= 0)
		snprintf(t, sizeof(t), "Battery %d %%", pct);
	else if (!na(hot) && hot > 0)
		snprintf(t, sizeof(t), "Processor %d\xC2\xB0", hot);
	else
		snprintf(t, sizeof(t), "All Good");
	osdShow(pct >= 0 ? MON_ICON_BATTERY : MON_ICON_TEMP, pct >= 0 ? (pct * 16 + 50) / 100 : -1, t);
}
/* the arcade key's own joke: a coin goes in, player 1 gets Chess */
static void playSound(const char *name) {
	id snd = m1(C("NSSound"), "soundNamed:", ns(name));
	if (snd)
		m0(snd, "play");
}
static void coinTick(CFRunLoopTimerRef t, void *info) {
	static const char *const egg[4] = {"HackBook Ready", "Lappy Is Ready", "This Thick Boi Is Ready", "HackBook Pro Ready"};
	unsigned r = (unsigned)(CFAbsoluteTimeGetCurrent() * 1000.0);
	id pool = m0(m0(C("NSAutoreleasePool"), "alloc"), "init");
	osdShow(MON_ICON_KEY, -1, r % 16 == 0 ? egg[(r / 16) % 4] : "Player 1 Ready");   /* 1 in 16: the rare names */
	playSound("Hero");
	launchBundle("com.apple.Chess", 0);
	m0(pool, "drain");
	CFRunLoopTimerInvalidate(t);
	CFRelease(t);
}
static void coinKey(void) {
	osdShow(MON_ICON_KEY, -1, "Insert Coin");
	playSound("Tink");
	CFRunLoopTimerRef t = CFRunLoopTimerCreate(0, CFAbsoluteTimeGetCurrent() + 1.1, 0, 0, 0, coinTick, 0);
	if (t)
		CFRunLoopAddTimer(CFRunLoopGetMain(), t, kCFRunLoopCommonModes);
}

/* 3.3.2: the key's display first, the pane a moment later. Opening the pane waits on Launch Services (about a second on
   10.11 in the 27 Nov logs), and done in the key's own handler that wait came before the display was drawn. */
static void paneTick(CFRunLoopTimerRef t, void *info) {
	id pool = m0(m0(C("NSAutoreleasePool"), "alloc"), "init");
	aPrefs(gTarget, 0, 0);
	m0(pool, "drain");
}
static void paneLater(void) {
	CFRunLoopTimerRef t = CFRunLoopTimerCreate(0, CFAbsoluteTimeGetCurrent() + 0.05, 0, 0, 0, paneTick, 0);
	if (!t) {
		aPrefs(gTarget, 0, 0);
		return;
	}
	CFRunLoopAddTimer(CFRunLoopGetMain(), t, kCFRunLoopCommonModes);
	CFRelease(t);                                  /* the run loop keeps a one-shot timer until it has fired */
}

/* what a launch key does (MON_KA_*): the Acer keys (hot keys below) and, 26 Nov, the laptops' own (LaptopSMC: ThinkVantage,
   the HP information key, the IdeaPad Novo button; preference KeyAct8). key = the KeyAct number (for OTHER's KeyApp<key>) */
static void keyRun(int a, int key) {
	switch (a) {
	case MON_KA_PANE: osdShow(MON_ICON_SYSTEM, -1, "AspireSMC"); paneLater(); break;
	case MON_KA_APPS: openApps(); break;
	case MON_KA_MISSION: launchBundle("com.apple.exposelauncher", 0); break;
	case MON_KA_WEB: osdShow(MON_ICON_GLOBE, -1, "Web"); openBrowser(); break;
	case MON_KA_MAIL: osdShow(MON_ICON_MAIL, -1, "Mail"); launchBundle("com.apple.mail", 0); break;
	case MON_KA_FINDER: launchBundle("com.apple.finder", 0); break;
	case MON_KA_MUSIC: launchBundle("com.apple.Music", "com.apple.iTunes"); break;
	case MON_KA_PLAY: pods_mediakey(); break;
	case MON_KA_LOCK: osdShow(MON_ICON_LOCK, -1, "Lock Screen"); lockScreen("launch key"); break;
	case MON_KA_PODS_NOISE: podsKey(0); break;     /* 2.9.8 */
	case MON_KA_PODS_LINK: podsKey(1); break;
	/* 26 Nov */
	case MON_KA_OTHER: openPicked(key); break;
	case MON_KA_SCREENSAVER: screenSaver(); break;
	case MON_KA_DISPLAY_SLEEP:
		if (mon_display_sleep() != 0)
			NSBeep();
		break;
	case MON_KA_SLEEP:
		osdShow(MON_ICON_POWER, -1, "Sleep");
		if (mon_system_sleep() != 0)
			NSBeep();
		break;
	case MON_KA_SHOT: screenShot(); break;
	case MON_KA_DASHBOARD:
		if (darwinMajor() >= 19)                   /* 10.15 has no Dashboard */
			osdShow(MON_ICON_DISPLAY, -1, "No Dashboard on This macOS");
		else
			launchBundle("com.apple.dashboardlauncher", 0);
		break;
	case MON_KA_CALC: launchBundle("com.apple.calculator", 0); break;
	case MON_KA_TERMINAL: launchBundle("com.apple.Terminal", 0); break;
	case MON_KA_ACTIVITY: launchBundle("com.apple.ActivityMonitor", 0); break;
	case MON_KA_WIFI: radioKey(0); break;
	case MON_KA_BT: radioKey(1); break;
	case MON_KA_LIGHTS: lightsKey(); break;
	case MON_KA_FAN_BOOST: fanBoostKey(); break;
	case MON_KA_STATUS: statusKey(); break;
	case MON_KA_COIN: coinKey(); break;
	default: break;                                /* MON_KA_NONE */
	}
}

static OSStatus hotKey(EventHandlerCallRef call, EventRef ev, void *info) {
	EventHotKeyID hk = {0, 0};
	if (GetEventParameter(ev, kEventParamDirectObject, typeEventHotKeyID, 0, sizeof(hk), 0, &hk) != 0)
		return -9874;                              /* eventNotHandledErr */
	id pool = m0(m0(C("NSAutoreleasePool"), "alloc"), "init");
	/* 2.9.6 (on request): KeyAct<id> from the pane's Settings sheet, else the key's own */
	static const int def[8] = {0, MON_KA_PANE, MON_KA_LOCK, MON_KA_WEB, MON_KA_MAIL, 0, 0, MON_KA_APPS};
	/* 3.3.3 (27 Nov 20:01 log: eight "Launchpad opened" in 5 s from one held key): a launch key held down repeats; it
	   acts once, again only after 0.6 s with no repeat */
	static CFAbsoluteTime lastAt[9];
	CFAbsoluteTime nowAt = CFAbsoluteTimeGetCurrent();
	int rep = hk.id < 9 && hk.id != 5 && hk.id != 6 && lastAt[hk.id] && nowAt - lastAt[hk.id] < 0.6;
	if (hk.id < 9)
		lastAt[hk.id] = nowAt;
	if (rep) {
		m0(pool, "drain");
		return 0;
	}
	if (hk.id == 5 || hk.id == 6) {
		ecBright(hk.id == 5 ? 1 : -1);
	} else if (hk.id == 8) {                       /* keys8730: only shown; what the firmware locks is not known */
		osdShow(MON_ICON_LOCK, -1, "Hold");        /* c7b P5: no On / Off, the state can't be read */
	} else if (hk.id >= 1 && hk.id <= 7 && def[hk.id]) {
		char k[16];
		snprintf(k, sizeof(k), "KeyAct%u", (unsigned)hk.id);
		int a = mon_pref_get_int(k, 0, MON_KA_COUNT - 1, 0);
		keyRun(a ? a : def[hk.id], (int)hk.id);
	}
	if (hk.id != 5 && hk.id != 6)                  /* 3.3.2: not the brightness keys, which repeat while held */
		syslog(LOGN, "AspireSMC: hot key %u", (unsigned)hk.id);
	m0(pool, "drain");
	return 0;
}

static void registerKeys(void) {
	static const EventTypeSpec spec = {kEventClassKeyboard, kEventHotKeyPressed};
	EventHotKeyRef ref;
	EventHotKeyID e = {0x41353947u /* 'A59G' */, 1}, p = {0x41353947u, 2}, w = {0x41353947u, 3}, ml = {0x41353947u, 4};
	if (InstallEventHandler(GetApplicationEventTarget(), hotKey, 1, &spec, 0, 0) != 0)
		return;
	OSStatus r18 = RegisterEventHotKey(kVK_F18, 0, e, GetApplicationEventTarget(), 0, &ref);
	OSStatus r19 = RegisterEventHotKey(kVK_F19, 0, p, GetApplicationEventTarget(), 0, &ref);
	OSStatus r20 = RegisterEventHotKey(kVK_F20, 0, w, GetApplicationEventTarget(), 0, &ref);
	OSStatus rml = RegisterEventHotKey(kVK_MAILKEY, 0, ml, GetApplicationEventTarget(), 0, &ref);
	{   /* 2.4: Fn + Right (F17), Fn + Left (0x68), little-person key (F16) */
		EventHotKeyID up = {0x41353947u, 5}, dn = {0x41353947u, 6}, ap = {0x41353947u, 7};
		OSStatus a = RegisterEventHotKey(0x40, 0, up, GetApplicationEventTarget(), 0, &ref);
		OSStatus b = RegisterEventHotKey(0x68, 0, dn, GetApplicationEventTarget(), 0, &ref);
		OSStatus c = RegisterEventHotKey(0x6A, 0, ap, GetApplicationEventTarget(), 0, &ref);
		syslog(LOGN, "AspireSMC: hot keys Fn+Right (F17) = %d, Fn+Left (0x68) = %d, arcade key (F16) = %d", (int)a, (int)b, (int)c);
	}
	if (gIs8730) {                                 /* keys8730 */
		EventHotKeyID ho = {0x41353947u, 8};
		OSStatus h = RegisterEventHotKey(0x6C, 0, ho, GetApplicationEventTarget(), 0, &ref);
		syslog(LOGN, "AspireSMC: hot key 0x6c (Hold, expected code) = %d", (int)h);
	}
	syslog(LOGN, "AspireSMC: hot keys registered, F18 (e key) = %d, F19 (little-man key) = %d, F20 (Web key) = %d, "
		"0x66 (Mail key) = %d", (int)r18, (int)r19, (int)r20, (int)rml);
}

/* bri7e: mon_bright_again() - a brightness driver loaded since the last look shows its slider at this menu open */
extern char *fgets(char *, int, FILE *);
/* lp7h (UI contract 6): the root patch notice. legacypatchd writes /Library/Application Support/LegacyPatch/last-auto.txt
   at start-up; a new "patched - restart" or "not ready" result shows one item at the top of the menu, which opens the
   pane's Patches tab (PaneOpen = "patches") and is then gone. Read when the menu opens: no timer, no root action. */
static id gLpNote, gLpNoteSep;
#include "../common/nvweb.h"
static id gNvItem;                                 /* nvweb: NVIDIA Web Driver... opens the pane's switch; looked at as the menu opens */
static void nvItemCheck(void) {
	if (gNvItem)                                   /* r1: the menu's shortcut to the driver switch, in Debug View only (the pane keeps the switch) */
		itemHide(gNvItem, !(nvRange(darwinMajor()) && gTier != MON_TIER_VINTAGE && nvPath() && nvHere(mon_nv_gain(), darwinMajor())) || !debugView());
}
static int gLpNoteHash;
static void lpNoteCheck(void) {
	nvItemCheck();                                 /* nvweb */
	char l[400], r[300] = "";
	int need = 0;                                  /* ui7l: LP:needs_patch=1 (contract 8.3) */
	unsigned h = 2166136261u;
	static int xps = -1;                           /* ui7m-c5 (XPS parity): the XPS 15 9550 needs no root patches */
	if (!gLpNote)
		return;
	if (xps < 0) {
		io_object_t x = IOServiceGetMatchingService(0, (CFDictionaryRef)IOServiceMatching("XPSSMC"));
		xps = x != 0;
		if (x)
			IOObjectRelease(x);
	}
	if (xps) {
		itemHide(gLpNote, 1);
		itemHide(gLpNoteSep, 1);
		return;
	}
	FILE *f = darwinMajor() >= 20 ? fopen("/Library/Application Support/LegacyPatch/last-auto.txt", "r") : 0;
	if (f) {
		while (fgets(l, sizeof(l), f)) {
			for (const char *p = l; *p; p++)
				h = (h ^ (unsigned char)*p) * 16777619u;
			if (!strncmp(l, "LP:result=", 10))
				snprintf(r, sizeof(r), "%s", l + 10);
			if (!strncmp(l, "LP:needs_patch=1", 16))
				need = 1;
		}
		fclose(f);
	}
	gLpNoteHash = (int)(h & 0x3fffffff);
	/* ui7l: contract 8.3; r1: plain words in title case, shown in every view (the person has to act). The click opens
	   the pane's Patches page, not a log */
	const char *t = need ? "Hardware Support Missing After Update\xE2\x80\xA6" :
		!strncmp(r, "patched", 7) ? "Hardware Support Installed: Restart to Finish" :
		!strncmp(r, "not ready", 9) || !strncmp(r, "refused", 7) || !strncmp(r, "failed", 6) || !strncmp(r, "error", 5) ?
		"Hardware Support Couldn\xE2\x80\x99t Be Installed\xE2\x80\xA6" : 0;
	int show = t && mon_pref_get_int("LpNoticeSeen", 0, 0x3fffffff, 0) != gLpNoteHash;
	if (t)
		m1(gLpNote, "setTitle:", ns(t));
	itemHide(gLpNote, !show);
	itemHide(gLpNoteSep, !show);
}
static void aNvWeb(id self, SEL _c, id sender) {   /* nvweb */
	mon_pref_set_str("PaneOpen", "webdriver");
	aPrefs(self, _c, sender);
}
static void aLpNotice(id self, SEL _c, id sender) {
	mon_pref_set_int("LpNoticeSeen", gLpNoteHash);
	mon_pref_set_str("PaneOpen", "patches");
	itemHide(gLpNote, 1);
	itemHide(gLpNoteSep, 1);
	aPrefs(self, _c, sender);
}
/* lp7h (UI contract 6): About, with the credits of what the root patches and Mavericks Forever are built on (an alert:
   native on every release, no attributed strings) */
static void aLpAbout(id self, SEL _c, id sender) {
	id a = m0(m0(C("NSAlert"), "alloc"), "init");
	if (!a)
		return;
	/* r1: the version (the bundle's own), one plain line, then each credit only on the releases its work can run on:
	   the root patches on macOS 11 and later, Mavericks Forever on 10.6 to 10.9 */
	char ver[16] = "", msg[48] = "AspireSMC", txt[520];
	CFTypeRef bv = (CFTypeRef)m1(m0(C("NSBundle"), "mainBundle"), "objectForInfoDictionaryKey:", ns("CFBundleShortVersionString"));
	if (bv && CFGetTypeID(bv) == CFStringGetTypeID() && CFStringGetCString((CFStringRef)bv, ver, sizeof(ver), kCFStringEncodingUTF8) && ver[0])
		snprintf(msg, sizeof(msg), "AspireSMC %s", ver);
	int dm = darwinMajor();
	snprintf(txt, sizeof(txt), "Readings and controls for %s in the menu bar.%s", mon_this(gNmKind, 1),
		dm >= 20 ? "\n\nSupport for newer macOS builds on OpenCore Legacy Patcher by Dortania (BSD-3-Clause), OCLP-Mod "
			"(laobamac and its authors), PatcherSupportPkg, Moraea (non-Metal graphics) and Acidanthera. Thank you." :
		dm >= 10 && dm <= 13 ? "\n\nMavericks Forever is by Wowfunhappy. Thank you." : "");
	m1(a, "setMessageText:", ns(msg));
	m1(a, "setInformativeText:", ns(txt));
	mBool(m0(C("NSApplication"), "sharedApplication"), "activateIgnoringOtherApps:", 1);
	m0(a, "runModal");
	m0(a, "release");
}
static void aMenuWillOpen(id self, SEL _c, id menu) { if (isMenuEvent(menu, _c)) return;   /* istat8 */
	if (_c == S("menuNeedsUpdate:") && darwinMajor() >= 9) { if (menu == gMenu && !gOpen) ddcMenuRows(); return; }   /* ui7m-b2: 10.5+ refreshes in menuWillOpen:; ddc1: its rows */
	gOpen = 1; lpNoteCheck(); mon_bright_again(); refresh(); ddcMenu(); }   /* ddc1 */
static void aMenuDidClose(id self, SEL _c, id menu) { isMenuClosed(menu); gOpen = 0; }   /* istat8 */

/* ---- 26 Nov: LaptopSMC - performance mode, battery care, keyboard light, Fn lock, USB charging, the hot keys ---- */
static void lapEvent(unsigned code, void *ctx);
static void lapLine(void) {
	if (!gLapItem)
		return;
	itemHide(gLapItem, !gL.loaded);
	if (!gL.loaded)
		return;
	mon_lsmc_watch(lapEvent, 0);                   /* once; again after the kext was reloaded */
	int idea = !strcmp(gL.kind, "IdeaPad");
	m1(gLapItem, "setTitle:", ns(gL.kind[0] ? gL.kind : "Laptop"));
	/* the saved performance mode (LapPerfMode, set from this menu or the pane), once per launch: DYTC and the HP thermal
	   profile start at the firmware's default after a cold start */
	if (gL.perf_ok && !gLapPerfApplied && !gFusBg) {   /* fus1 */
		int want = mon_pref_get_int("LapPerfMode", 0, 2, -1);
		if (want < 0 || want == gL.perf || mon_lsmc_set("perf-mode", want) == 0)
			gLapPerfApplied = 1;
		if (want >= 0)
			gL.perf = want;
	}
	/* hpx7g: the pane's "Full speed without a battery" (LapNoBatPolicy), once per launch: LaptopSMC starts at 0 */
	if (gL.cpu_ok && !gLapPolApplied && !gFusBg) {   /* fus1 */
		int want = mon_pref_get_int("LapNoBatPolicy", 0, 2, -1);
		if (want < 0 || want == gL.cpu_policy || mon_lsmc_set("cpu-nobattery-policy", want) == 0)
			gLapPolApplied = 1;
	}
	/* ui7m-b: the pane's fan mode (FanModeSaved 1 = the FanCurve curve, 2 = full speed) when "Restore my fan mode at
	   start-up" is ticked (FanModeRestore), once per launch: the firmware starts on its own curve after every restart */
	if (!gLapFanApplied && (gL.curve_ok || gL.max_ok) && !gL.safe && !gFusBg) {   /* fus1 */
		gLapFanApplied = 1;
		if (mon_pref_get_int("FanModeRestore", 0, 1, 0) == 1) {
			int want = mon_pref_get_int("FanModeSaved", 0, 2, 0), n = 0;
			char s[96];
			unsigned char c[16];
			if (want == 2 && gL.max_ok)
				mon_lsmc_set_bool("fan-max", 1);
			else if (want == 1 && gL.curve_ok && mon_pref_get_str("FanCurve", s, sizeof(s)) == 0 &&
				(n = mon_lsmc_curve_parse(s, c)) > 0 && mon_lsmc_set_curve(c, n) == 0)
				mon_lsmc_set_bool("fan-curve-on", 1);
			syslog(LOGN, "AspireSMC: fan mode %d set again at start-up", want);
		}
	}
	itemHide(gLapPerfHdr, !gL.perf_ok);
	for (int i = 0; i < 3; i++) {
		itemHide(gLapPerf[i], !gL.perf_ok);
		mLong(gLapPerf[i], "setState:", gL.perf == (int)mGetLong(gLapPerf[i], "tag"));
	}
	int chg = gL.thr_ok[0], known = 0;
	char t[96];
	for (int i = 0; i < 3; i++) {
		int stop = (int)mGetLong(gLapChg[i], "tag");
		int on = !na(gL.stop[0]) && (stop >= 100 ? gL.stop[0] >= 100 : gL.stop[0] == stop);
		known |= on;
		itemHide(gLapChg[i], !chg);
		mLong(gLapChg[i], "setState:", on);
	}
	/* r1: a limit that is none of the three choices, short enough not to widen the submenu: "(Now 75-80 %)" */
	if (known || na(gL.stop[0]))
		snprintf(t, sizeof(t), "Battery Charge Limit");
	else if (na(gL.start[0]) || gL.start[0] <= 0)
		snprintf(t, sizeof(t), "Battery Charge Limit (Now %d %%)", gL.stop[0]);
	else
		snprintf(t, sizeof(t), "Battery Charge Limit (Now %d\xE2\x80\x93%d %%)", gL.start[0], gL.stop[0]);
	m1(gLapChgHdr, "setTitle:", ns(t));
	/* r1: Run on Battery While Plugged In is a battery test: in Debug View only, and in every view while it is on, so it
	   can always be turned off. The header and the separators count it only while it shows. */
	int dis = gL.discharge_ok && (gDbgView || gL.discharge[0] == 1);
	itemHide(gLapChgHdr, !(chg || gL.inhibit_ok || dis || gL.cons_ok || gL.rapid_ok));
	itemHide(gLapInhibit, !gL.inhibit_ok);
	mLong(gLapInhibit, "setState:", gL.inhibit[0] == 1);
	itemHide(gLapDischarge, !dis);
	mLong(gLapDischarge, "setState:", gL.discharge[0] == 1);
	const int ok[4] = {gL.cons_ok, gL.rapid_ok, gL.fnlock_ok, gL.usb_ok}, on[4] = {gL.cons, gL.rapid, gL.fnlock, gL.usb};
	for (int i = 0; i < 4; i++) {
		itemHide(gLapIdea[i], !ok[i]);
		mLong(gLapIdea[i], "setState:", on[i] == 1);
	}
	int max = na(gL.kbd_max) ? 2 : gL.kbd_max;
	itemHide(gLapKbdHdr, !gL.kbd_ok);
	for (int i = 0; i < 3; i++) {
		itemHide(gLapKbd[i], !gL.kbd_ok || i > max);
		mLong(gLapKbd[i], "setState:", gL.kbd == i);
	}
	m1(gLapKbd[1], "setTitle:", ns(max <= 1 ? "On" : "Low"));
	setTip(gLapKbd[1], max <= 1 ? "Turns the keyboard light on." : "Turns the keyboard light on at its lower level.");
	int g1 = gL.perf_ok, g2 = chg || gL.inhibit_ok || dis || gL.cons_ok || gL.rapid_ok,
		g3 = gL.kbd_ok || gL.fnlock_ok || gL.usb_ok;
	itemHide(gLapSep[0], !(g1 && (g2 || g3)));
	itemHide(gLapSep[1], !(g2 && g3));
	itemHide(gLapSep[2], !(g1 || g2 || g3));
	(void)idea;
}

static void aLapPerf(id self, SEL _c, id sender) {
	int m = (int)mGetLong(sender, "tag");
	int r = mon_lsmc_set("perf-mode", m);
	syslog(LOGN, "AspireSMC: LaptopSMC performance mode %s: %s (%d)", mon_perf_label(m), r ? "failed" : "set", r);
	if (r) {
		NSBeep();
	} else {
		mon_pref_set_int("LapPerfMode", m);
		osdShow(MON_ICON_FAN, -1, mon_perf_label(m));
	}
	refresh();
}

static void aLapCharge(id self, SEL _c, id sender) {
	int stop = (int)mGetLong(sender, "tag"), start = stop >= 100 ? 0 : stop - 5, r = mon_lsmc_charge(&gL, stop);
	char t[64];
	mon_lsmc_charge_label(start, stop, t, sizeof(t));
	syslog(LOGN, "AspireSMC: LaptopSMC battery: %s: %s", t, r ? "failed" : "set");
	if (r)
		NSBeep();
	else
		osdShow(MON_ICON_BATTERY, -1, t);
	refresh();
}

static void aLapToggle(id self, SEL _c, id sender) {
	static const char *key[4] = {"conservation", "rapid-charge", "fn-lock", "usb-charging"};
	static const char *what[4] = {"Conservation mode", "Rapid charge", "Fn lock", "USB charging"};
	int t = (int)mGetLong(sender, "tag");
	if (t < 0)
		return;
	int cur = t == 0 ? gL.cons : t == 1 ? gL.rapid : t == 2 ? gL.fnlock : t == 3 ? gL.usb : t == 10 ? gL.inhibit[0] : gL.discharge[0];
	const char *k = t < 4 ? key[t] : t == 10 ? "inhibit-charge-1" : "force-discharge-1";
	const char *w = t < 4 ? what[t] : t == 10 ? "Charging paused" : "On battery while plugged in";
	int v = cur == 1 ? 0 : 1, r = mon_lsmc_set(k, v);
	char m[64];
	snprintf(m, sizeof(m), "%s: %s", w, v ? "On" : "Off");
	syslog(LOGN, "AspireSMC: LaptopSMC %s: %s", m, r ? "failed" : "set");
	if (r)
		NSBeep();
	else {
		/* r1: the caption as every other one reads, title case and no colon ("Fan Boost On"); the two charging
		   switches say what happens now */
		static const char *cap[4] = {"Conservation Mode", "Rapid Charge", "Fn Lock", "USB Charging"};
		if (t < 4)
			snprintf(m, sizeof(m), "%s %s", cap[t], v ? "On" : "Off");
		else
			snprintf(m, sizeof(m), "%s", t == 10 ? (v ? "Charging Paused" : "Charging Resumed") :
				v ? "Running on Battery" : "Back on the Adapter");
		osdShow(t == 2 ? MON_ICON_KEY : MON_ICON_BATTERY, -1, m);
	}
	refresh();
}

static void aLapKbd(id self, SEL _c, id sender) {
	int l = (int)mGetLong(sender, "tag"), r = mon_lsmc_set("kbd-light", l);
	syslog(LOGN, "AspireSMC: LaptopSMC keyboard light %d: %s", l, r ? "failed" : "set");
	if (r)
		NSBeep();
	else
		osdShowSteps(l == 0 ? HUD_G_KBD_OFF : HUD_G_KBD, gL.kbd_max > 0 ? l : -1, gL.kbd_max, l == 0 ? "Keyboard Light Off" : l == 1 && gL.kbd_max >= 2 ? "Keyboard Light Low" :
			l == 1 ? "Keyboard Light On" : "Keyboard Light High");
	refresh();
}

/* the mic-mute key (ThinkPad, IdeaPad, HP): the default input's mute (or, for an input without one, its volume to 0 and
   back), the key's light to match, the on-screen display */
static void micToggle(void) {
	static int volWas = -1;
	AudState a;
	int off, r = 0;
	aud_read(&a);
	if (a.in.hasMute) {
		off = !a.in.mute;
		r = aud_set_mute(1, off);
	} else if (a.in.hasVol && a.in.volSettable) {
		off = a.in.vol > 0;
		if (off)
			volWas = a.in.vol;
		r = aud_set_volume(1, off ? 0 : volWas > 0 ? volWas : 70);
	} else {
		syslog(LOGN, "AspireSMC: mic-mute key: the input has no mute or volume control");
		NSBeep();
		return;
	}
	if (r == 0 && gL.mic_ok)
		mon_lsmc_set("mic-led", off);
	syslog(LOGN, "AspireSMC: mic-mute key: microphone %s%s", off ? "off" : "on", r ? " (failed)" : "");
	if (r)
		NSBeep();
	else
		osdShow(off ? MON_ICON_MIC_OFF : MON_ICON_MIC, -1, off ? "Microphone Off" : "Microphone On");
}

/* 26 Nov (on request): the HP / Lenovo keys LaptopSMC reports.
   Not shown: what OS X shows itself (volume, mute, brightness), what has its own display (mic, launch key, power
   adapter) and events that are not keys (lid, dock, thermal). */
static void lapOsd(unsigned code) {
	/* r1: keyOnly = the display only names the key that was pressed (a key tester): in Debug View only. The ones that
	   name a function show in every view; the log line in lapEvent stays for all. */
	static const struct { const char *name, *text; int icon, keyOnly; } t[] = {
		{"Touchpad switch", "Touchpad", HUD_G_TOUCHPAD, 0}, {"Touchpad switch key", "Touchpad", HUD_G_TOUCHPAD, 0},
		{"Display switch key", "Display", MON_ICON_DISPLAY, 0}, {"Display power", "Display Off", MON_ICON_DISPLAY, 0},
		{"Camera key", "Camera", MON_ICON_DISPLAY, 0}, {"Camera switch", "Camera", MON_ICON_DISPLAY, 0},
		{"Radio switch", "Wireless", MON_ICON_RADIO, 0}, {"Wireless switch", "Wireless", MON_ICON_RADIO, 0},
		{"Airplane mode key", "Airplane Mode", MON_ICON_RADIO, 0}, {"Keyboard light", "Keyboard Light", HUD_G_KBD, 0},
		{"ThinkLight", "ThinkLight", MON_ICON_LIGHT, 0}, {"Rotate key", "Rotate", MON_ICON_DISPLAY, 0},
		{"Screen rotation", "Rotate", MON_ICON_DISPLAY, 0}, {"Help key", "Help", MON_ICON_SYSTEM, 0},
		{"Programmable key", "Programmable Key", MON_ICON_KEY, 1}, {"Fn+F16 key", "Fn + F16", MON_ICON_KEY, 1},
		{"Special button", "Special Button", MON_ICON_KEY, 1}, {"Fn+Space", "Fn + Space", MON_ICON_LIGHT, 1},
		{"Fn+Backspace", "Fn + Backspace", MON_ICON_KEY, 1}, {"Fn+Insert", "Fn + Insert", MON_ICON_KEY, 1},
		{"Fn+Delete", "Fn + Delete", MON_ICON_KEY, 1}, {"Bezel key", "Button", MON_ICON_KEY, 1}};
	char n[64], txt[32];
	mon_lsmc_event_name(gL.kind, code, n, sizeof(n));
	char *paren = strstr(n, " (0x");
	if (paren)
		*paren = 0;
	for (unsigned i = 0; i < sizeof(t) / sizeof(t[0]); i++)
		if (!strcmp(n, t[i].name)) {
			if (!t[i].keyOnly || debugView())
				osdShow(t[i].icon, -1, t[i].text);
			return;
		}
	if (n[0] == 'F' && n[1] == 'n' && n[2] == '+' && n[3] == 'F' && debugView()) {   /* ThinkPad Fn + F1 ... F12: what they do varies; r1: Debug View */
		snprintf(txt, sizeof(txt), "Fn + %s", n + 3);
		osdShow(MON_ICON_KEY, -1, txt);
	}
}

/* 26 Nov: Caps Lock on / off (macOS 14 and later show their own). NSEvent modifierFlags is the keyboard's state whichever
   app is in front (10.6+), so no key monitoring and no accessibility access. */
static void capsTick(CFRunLoopTimerRef t, void *info) {
	static int prev = -1;
	unsigned long f = (unsigned long)((long (*)(id, SEL))objc_msgSend)(C("NSEvent"), S("modifierFlags"));   /* sel-ok: runs only while gCapsOn, which capsWatch() sets after its respondsToSelector: test (10.6) */
	int on = (f & (1UL << 16)) != 0;               /* NSAlphaShiftKeyMask */
	if (prev >= 0 && on != prev) {
		/* 3.3.1: its own pool, as tick() has: a timer runs outside AppKit's per-event pool, and a menu bar app can go
		   hours without an event, so what the OSD autoreleased stayed until then */
		id pool = m0(m0(C("NSAutoreleasePool"), "alloc"), "init");
		osdShow(on ? HUD_G_CAPS_ON : HUD_G_CAPS_OFF, -1, on ? "Caps Lock On" : "Caps Lock Off");
		m0(pool, "drain");
	}
	prev = on;
}
static void capsWatch(void) {
	if (darwinMajor() >= 23 || !((BOOL (*)(id, SEL, SEL))objc_msgSend)(C("NSEvent"), S("respondsToSelector:"), S("modifierFlags")))
		return;
	gCapsOn = 1;                                   /* 3.4.0 (3 Dec): checked from the 0.5 s tick, no timer of its own (was 0.3 s) */
	/* B2 (review 3): not checked while the screens sleep (both notifications are 10.6+, as the check is) */
	id nc = m0(m0(C("NSWorkspace"), "sharedWorkspace"), "notificationCenter");
	static const char *const nm[2] = {"NSWorkspaceScreensDidSleepNotification", "NSWorkspaceScreensDidWakeNotification"};
	static const char *const sel[2] = {"screensSlept:", "screensWoke:"};
	for (int i = 0; i < 2; i++)
		((void (*)(id, SEL, id, SEL, id, id))objc_msgSend)(nc, S("addObserver:selector:name:object:"), gTarget, S(sel[i]),
			m0(ns(nm[i]), "retain"), (id)0);
}
static void ddcScreens(int lit);                 /* ddc1: mon_ddc.inc */
static void aScreensSlept(id self, SEL _c, id note) { gScreensAsleep = 1; ddcScreens(0); tcScreens(0); }
static void aScreensWoke(id self, SEL _c, id note) { gScreensAsleep = 0; ddcScreens(1); tcScreens(1); }

static void lapEvent(unsigned code, void *ctx) {
	id pool = m0(m0(C("NSAutoreleasePool"), "alloc"), "init");
	char n[64];
	mon_lsmc_event_name(gL.kind, code, n, sizeof(n));
	if (gFusBg) {                                  /* fus1: the user at the screen's copy answers the key */
		m0(pool, "drain");
		return;
	}
	switch (mon_lsmc_event_action(gL.kind, code)) {
	case MON_LEV_MICMUTE: micToggle(); break;
	case MON_LEV_LAUNCH: {
		int a = mon_pref_get_int("KeyAct8", 0, MON_KA_COUNT - 1, 0);   /* the pane's Settings sheet */
		keyRun(a ? a : MON_KA_PANE, 8);
		break;
	}
	default: lapOsd(code); break;                  /* 26 Nov: every other key gets its display */
	}
	syslog(LOGN, "AspireSMC: LaptopSMC event %s", n);
	if (gOpen)
		refresh();
	m0(pool, "drain");
}

static void aFusResign(id self, SEL _c, id note);   /* fus1 */
static void aFusBecome(id self, SEL _c, id note);
static void registerClass(void) {
	Class o = newClass((Class)C("NSView"), "AcerOSDView");
	if (o) {
		addMethod(o, S("drawRect:"), (IMP)osdDraw, "v@:" RECT_ENC);
		doneClass(o);
	}
	Class c = newClass((Class)C("NSObject"), "AcerMonitor");
	if (!c)
		return;
	static const struct { const char *sel; IMP imp; } m[] = {
		{"fan:", (IMP)aFan}, {"wifi:", (IMP)aWifi}, {"bt:", (IMP)aBt}, {"openPrefs:", (IMP)aPrefs}, {"availItems:", (IMP)aAvail}, {"toggleLogin:", (IMP)aLogin},
		{"quit:", (IMP)aQuit}, {"readingsPrefs:", (IMP)aReadingsPrefs}, {"lockScreen:", (IMP)aLock}, {"menuWillOpen:", (IMP)aMenuWillOpen}, {"menuDidClose:", (IMP)aMenuDidClose},
		{"showReadings:", (IMP)aShowReadings}, {"brightness:", (IMP)aBright}, {"ddcBright:", (IMP)aDdcBright}, {"ddcVol:", (IMP)aDdcVol}, {"ddcCon:", (IMP)aDdcCon}, {"ddcMute:", (IMP)aDdcMute}, {"ddcInput:", (IMP)aDdcInput},   /* ddc1 */ {"led:", (IMP)aLed}, {"pin:", (IMP)aPin},
		{"lights:", (IMP)aLights}, {"ejectSd:", (IMP)aEjectSd}, {"awake:", (IMP)aAwake}, {"awakeOpt:", (IMP)aAwakeOpt}, {"riApp:", (IMP)aRiApp}, {"riPane:", (IMP)aRiPane}, {"riHide:", (IMP)aRiHide}, {"riOptions:", (IMP)aRiOptions}, {"riCool:", (IMP)aRiCool}, {"riCoolMode:", (IMP)aRiCoolMode}, {"riNine:", (IMP)aRiNine},   /* ui7m */
		{"podsMode:", (IMP)aPodsMode}, {"podsCa:", (IMP)aPodsCa}, {"podsEar:", (IMP)aPodsEar}, {"podsRoute:", (IMP)aPodsRoute},
		{"podsConn:", (IMP)aPodsConn}, {"podsDisc:", (IMP)aPodsDisc},
		{"pbVol:", (IMP)aPbVol}, {"pbVolLv:", (IMP)aPbVolLv}, {"pbCa:", (IMP)aPbCa}, {"pbTake:", (IMP)aPbTake},
		{"pbSound:", (IMP)aPbSound}, {"pbPrefs:", (IMP)aPbPrefs},   /* podsbar1 */
		{"lapPerf:", (IMP)aLapPerf}, {"lapCharge:", (IMP)aLapCharge}, {"lapToggle:", (IMP)aLapToggle}, {"lapKbd:", (IMP)aLapKbd},
		{"screensSlept:", (IMP)aScreensSlept}, {"screensWoke:", (IMP)aScreensWoke}, {"fusResign:", (IMP)aFusResign}, {"fusBecome:", (IMP)aFusBecome},
		{"permissions:", (IMP)aPerm},              /* perm7h */
		{"nvWeb:", (IMP)aNvWeb}, {"lpNotice:", (IMP)aLpNotice}, {"lpAbout:", (IMP)aLpAbout},   /* lp7h */
		{"wfhBg:", (IMP)wfhBg}, {"wfhBgDone:", (IMP)wfhBgDone}, {"isBgWork:", (IMP)isBgWork}, {"isBgDone:", (IMP)isBgDone},   /* ui7m-c5 */
	};
	for (size_t i = 0; i < sizeof(m) / sizeof(m[0]); i++)
		addMethod(c, S(m[i].sel), m[i].imp, "v@:@");
	addMethod(c, S("menuNeedsUpdate:"), (IMP)aMenuWillOpen, "v@:@");   /* ui7m-b2: every arch (the reading menus fill here) */
	doneClass(c);
}

static void buildMenu(void) {
	gMenu = newMenu("AspireSMC");
	m1(gMenu, "setDelegate:", gTarget);
	gLpNote = addItem(gMenu, "Hardware Support", "lpNotice:", 0);   /* lp7h; lpNoteCheck sets the title it shows with */
	setTip(gLpNote, "Opens AspireSMC with the details. This notice then goes away.");
	gLpNoteSep = m0(C("NSMenuItem"), "separatorItem");
	m1(gMenu, "addItem:", gLpNoteSep);
	lpNoteCheck();

	addBrightRow(gMenu);
	gBrightSep = m0(C("NSMenuItem"), "separatorItem");   /* r1: kept, refresh() hides it with a slider that has nothing to show */
	m1(gMenu, "addItem:", gBrightSep);
	addHeader(gMenu, "Processor", MON_ICON_CPU);
	gHdrIt[0] = gLastViewItem;
	for (int i = R_CPU_TEMP; i <= R_CPU_VOLT; i++)
		addRow(gMenu, i);
	addHeader(gMenu, "Graphics", MON_ICON_GPU);
	gHdrIt[1] = gLastViewItem;
	addRow(gMenu, R_GPU_TEMP);
	addRow(gMenu, R_GPU_CLOCK);
	addHeader(gMenu, "Cooling", MON_ICON_FAN);
	gHdrIt[2] = gLastViewItem;
	addRow(gMenu, R_FAN);
	addRow(gMenu, R_FAN_EC);
	addHeader(gMenu, "Battery", MON_ICON_BATTERY);
	gHdrIt[3] = gLastViewItem;
	addRow(gMenu, R_BAT_HEALTH);
	addRow(gMenu, R_BAT_POWER);
	addHeader(gMenu, "System", MON_ICON_SYSTEM);
	gSysHdr = gLastViewItem;                       /* r1: refresh() hides it when no row under it shows */
	addRow(gMenu, R_SSD);
	addRow(gMenu, R_WAKE);
	gSdValue = addTextRow(gMenu, "SD card");           /* 2.7 */
	addSeparator(gMenu);

#ifdef __i386__
	if (!gClassic)                                     /* no hidden menu items on 10.4 (and no HP / Lenovo runs it) */
#endif
	{   /* 26 Nov: LaptopSMC's controls, shown when it is loaded; each item only where the firmware has it */
		gLapItem = addItem(gMenu, "Laptop", 0, 0);
		setTip(gLapItem, "Performance, battery charging and keyboard settings.");
		itemHide(gLapItem, 1);
		id lm = newMenu("Laptop");
		gLapPerfHdr = uiCtlMenuHeader(lm, "Performance Mode");   /* ctl7f: a section header on 14+ */
		static const int po[3] = {MON_PERF_PERFORMANCE, MON_PERF_BALANCED, MON_PERF_QUIET};
		static const char *pt[3] = {"Fastest. It may run warmer and louder.",
			"The usual mix of speed, heat and fan noise.",
			"Coolest and quietest. It may run a little slower."};
		for (int i = 0; i < 3; i++) {
			gLapPerf[i] = addItem(lm, mon_perf_label(po[i]), "lapPerf:", po[i]);
			mLong(gLapPerf[i], "setIndentationLevel:", 1);
			setTip(gLapPerf[i], pt[i]);
		}
		gLapSep[0] = m0(C("NSMenuItem"), "separatorItem");
		m1(lm, "addItem:", gLapSep[0]);
		gLapChgHdr = uiCtlMenuHeader(lm, "Battery Charge Limit");   /* ctl7f: a section header on 14+ */
		setTip(gLapChgHdr, "Stopping below full helps the battery last more years.");
		static const int stop[3] = {100, 80, 60};
		static const char *cl[3] = {"Charge to Full", "Stop at 80 % (Longer Battery Life)", "Stop at 60 % (Plugged In All Day)"};
		static const char *ct[3] = {"Charges the battery to 100 %. Best before a day away from power.",
			"Stops charging at 80 % so the battery wears out more slowly.",
			"Stops charging at 60 %, the gentlest setting when it is always plugged in."};
		for (int i = 0; i < 3; i++) {
			gLapChg[i] = addItem(lm, cl[i], "lapCharge:", stop[i]);
			mLong(gLapChg[i], "setIndentationLevel:", 1);
			setTip(gLapChg[i], ct[i]);
		}
		gLapIdea[0] = addItem(lm, "Conservation Mode (Stops Near 60 %)", "lapToggle:", 0);
		setTip(gLapIdea[0], "Keeps the charge near 60 % to protect a battery that stays plugged in.");
		gLapIdea[1] = addItem(lm, "Rapid Charge", "lapToggle:", 1);
		setTip(gLapIdea[1], "Charges the battery faster than usual.");
		gLapInhibit = addItem(lm, "Pause Charging", "lapToggle:", 10);
		setTip(gLapInhibit, "Stops charging for now, even when plugged in. Choose it again to resume.");
		gLapDischarge = addItem(lm, "Run on Battery While Plugged In", "lapToggle:", 11);
		setTip(gLapDischarge, "Uses the battery although the adapter is in, to drain or test it.");
		for (int i = 0; i < 2; i++)
			mLong(gLapIdea[i], "setIndentationLevel:", 1);
		mLong(gLapInhibit, "setIndentationLevel:", 1);
		mLong(gLapDischarge, "setIndentationLevel:", 1);
		gLapSep[1] = m0(C("NSMenuItem"), "separatorItem");
		m1(lm, "addItem:", gLapSep[1]);
		gLapKbdHdr = uiCtlMenuHeader(lm, "Keyboard Light");   /* ctl7f: a section header on 14+ */
		static const char *kl[3] = {"Off", "Low", "High"};
		static const char *kt[3] = {"Turns the keyboard light off.",
			"Turns the keyboard light on at its lower level.",
			"Turns the keyboard light to full."};
		for (int i = 0; i < 3; i++) {
			gLapKbd[i] = addItem(lm, kl[i], "lapKbd:", i);
			mLong(gLapKbd[i], "setIndentationLevel:", 1);
			setTip(gLapKbd[i], kt[i]);
		}
		gLapIdea[2] = addItem(lm, "Fn Lock", "lapToggle:", 2);
		setTip(gLapIdea[2], "Swaps what the top-row keys do with and without the Fn key.");
		gLapIdea[3] = addItem(lm, "USB Charging While Asleep", "lapToggle:", 3);
		setTip(gLapIdea[3], "Lets a USB port charge a phone while the laptop sleeps.");
		gLapSep[2] = m0(C("NSMenuItem"), "separatorItem");
		m1(lm, "addItem:", gLapSep[2]);
		char more[64];                             /* r1: the system's own word for the running release */
		snprintf(more, sizeof(more), "More in AspireSMC %s\xE2\x80\xA6", settingsWord());
		setTip(addItem(lm, more, "openPrefs:", 0), "Opens AspireSMC, which has the rest of these settings.");
		m1(gLapItem, "setSubmenu:", lm);
		m0(lm, "release");
	}
	gFanParent = addItem(gMenu, "Minimum Fan Speed", 0, 0);
	setTip(gFanParent, "Sets the slowest the fan may run. Higher is cooler but louder.");
	id fm = newMenu("Minimum Fan Speed");
	for (int l = 0; l <= 4; l++) {
		gFan[l] = addItem(fm, "-", "fan:", l);
		setTip(gFan[l], l ? "The fan never runs slower than this level." : "Lets the laptop choose the fan speed by itself.");
		if (l == 0)
			addSeparator(fm);
	}
	m1(gFanParent, "setSubmenu:", fm);
	m0(fm, "release");
	static const char *ract[2] = {"wifi:", "bt:"};
	for (int d = 0; d < 2; d++) {
		gRadioParent[d] = addItem(gMenu, d ? "Bluetooth" : wifiText("Wi-Fi"), 0, 0);
		setTip(gRadioParent[d], d ? "Switch Bluetooth on or off, or restart it." :
			wifiText("Switch Wi-Fi on or off, restart it, or set its front light."));
		id rm = newMenu(d ? "Bluetooth" : wifiText("Wi-Fi"));
		gRadio[d][MON_RADIO_ON] = addItem(rm, "Turn On", ract[d], MON_RADIO_ON);
		setTip(gRadio[d][MON_RADIO_ON], d ? "Switches Bluetooth back on." : wifiText("Switches Wi-Fi back on."));
		gRadio[d][MON_RADIO_OFF] = addItem(rm, "Turn Off", ract[d], MON_RADIO_OFF);
		setTip(gRadio[d][MON_RADIO_OFF], d ? "Switches Bluetooth off completely, which also saves a little battery." :
			wifiText("Switches Wi-Fi off completely, which also saves a little battery."));
		addSeparator(rm);
		gRadio[d][MON_RADIO_RESTART] = addItem(rm, d ? "Restart Bluetooth" : wifiText("Restart Wi-Fi"), ract[d], MON_RADIO_RESTART);   /* r1: plain words */
		setTip(gRadio[d][MON_RADIO_RESTART], "Turns it off and on again. Try this if it stops connecting.");
		if (d == 0) {                              /* the orange light on the front (SMC5920G 1.5.4) */
			addSeparator(rm);
			uiCtlMenuHeader(rm, "Front Light");     /* ctl7f: a section header on 14+ */
			for (int m = 0; m < 3; m++) {
				gLed[m] = addItem(rm, wifiText(mon_led_label(m)), "led:", m);
				mLong(gLed[m], "setIndentationLevel:", 1);
				setTip(gLed[m], wifiText(m == MON_LED_ON ? "Keeps the front light lit, even while Wi-Fi is off." :
					m == MON_LED_OFF ? "Keeps the front light dark." : "The front light is lit while Wi-Fi is on."));
			}
			/* which card GPIO drives the light: the SPROM's / b43's choice, or one picked by hand */
			gPinParent = addItem(rm, "Light Pin", 0, 0);
			mLong(gPinParent, "setIndentationLevel:", 1);
			id pm = newMenu("Light Pin");
			for (int i = 0; i < MON_LED_GPIO_ITEMS; i++) {
				gPin[i] = addItem(pm, "-", "pin:", i);
				setTip(gPin[i], i ? "Drives the front light from this pin of the Wi-Fi card." : "Uses the pin the Wi-Fi card itself names.");
				if (i == 0 || i == 4)
					addSeparator(pm);
			}
			m1(gPinParent, "setSubmenu:", pm);
			m0(pm, "release");
		}
		m1(gRadioParent[d], "setSubmenu:", rm);
		m0(rm, "release");
	}
	/* 1.4: every light software can switch (the WiFi light's modes stay under WiFi) */
	gLightsParent = addItem(gMenu, "Lights", 0, 0);
	setTip(gLightsParent, "Turn the laptop\xE2\x80\x99s switchable lights off or back on.");
	{
		id lm = newMenu("Lights");
		gLightsOff = addItem(lm, "All Lights Off", "lights:", 0);
		setTip(gLightsOff, "Turns off every light that can be switched. Power, charge, disk and Bluetooth lights stay.");
		addSeparator(lm);
		id hw = addItem(lm, "Other Lights Can\xE2\x80\x99t Be Switched", 0, 0);   /* r1: shorter, no list of hardware */
		mBool(hw, "setEnabled:", 0);
		m1(gLightsParent, "setSubmenu:", lm);
		m0(lm, "release");
	}
	gCtlSep = m0(C("NSMenuItem"), "separatorItem");
	m1(gMenu, "addItem:", gCtlSep);
	/* tiger-sethidden: the AirPods items on 10.4 too, plain items taken out and put back by itemHide */
	gPodsItem = addItem(gMenu, "AirPods", 0, 0);       /* 2.6: shown while the control link is up */
	setTip(gPodsItem, "Battery of the left and right AirPod and the case. + means charging.");
	itemHide(gPodsItem, 1);
	gPodsConn = addItem(gMenu, "Connect AirPods", "podsConn:", 0);   /* 2.9.8: while paired ones are not connected */
	setTip(gPodsConn, "Connects the AirPods that are paired here.");
	itemHide(gPodsConn, 1);
	gPodsSeen = addItem(gMenu, "", 0, 0);              /* 26 Nov: when they were last here, and their batteries then */
	setTip(gPodsSeen, "When the AirPods were last connected here, and their battery then.");
	mBool(gPodsSeen, "setEnabled:", 0);
	itemHide(gPodsSeen, 1);
	gPodsSeen2 = addItem(gMenu, "", 0, 0);             /* 3.3.5: the levels, on their own line */
	setTip(gPodsSeen2, "When the AirPods were last connected here, and their battery then.");
	mBool(gPodsSeen2, "setEnabled:", 0);
	mLong(gPodsSeen2, "setIndentationLevel:", 1);   /* shots7f M05 */
	itemHide(gPodsSeen2, 1);
	{                                              /* r1529v: Recent Connections, here while they are away */
		id hm = newMenu("Recent Connections");
		for (int i = 0; i < 5; i++) {
			gPodsHist[1][i] = addItem(hm, "", 0, 0);
			mBool(gPodsHist[1][i], "setEnabled:", 0);
			m1(gPodsHist[1][i], "setToolTip:", ns("When they connected, for how long, and the battery used."));
			itemHide(gPodsHist[1][i], 1);
		}
		gPodsHistItem[1] = addItem(gMenu, "Recent Connections", 0, 0);   /* shots7f M05: a menu of its own, not a child row */
		setTip(gPodsHistItem[1], "The last five times the AirPods were connected here.");
		itemHide(gPodsHistItem[1], 1);
		m1(gPodsHistItem[1], "setSubmenu:", hm);
		m0(hm, "release");
	}
	{
		id am = newMenu("AirPods");
		gPodsLeft = addItem(am, "", 0, 0);             /* 2.9.8, second round: "About 3 h 10 min left" */
		setTip(gPodsLeft, "Estimated listening time left on this charge.");
		mBool(gPodsLeft, "setEnabled:", 0);
		itemHide(gPodsLeft, 1);
		gPodsWorn = addItem(am, "", 0, 0);             /* "Worn today: 2 h 14 min" */
		setTip(gPodsWorn, "How long the AirPods have been in use today.");
		mBool(gPodsWorn, "setEnabled:", 0);
		itemHide(gPodsWorn, 1);
		{                                          /* r1529v: Recent Connections, here while they are connected */
			id hm = newMenu("Recent Connections");
			for (int i = 0; i < 5; i++) {
				gPodsHist[0][i] = addItem(hm, "", 0, 0);
				mBool(gPodsHist[0][i], "setEnabled:", 0);
				itemHide(gPodsHist[0][i], 1);
			}
			gPodsHistItem[0] = addItem(am, "Recent Connections", 0, 0);
			setTip(gPodsHistItem[0], "The last five times the AirPods were connected here.");
			itemHide(gPodsHistItem[0], 1);
			m1(gPodsHistItem[0], "setSubmenu:", hm);
			m0(hm, "release");
		}
		uiCtlMenuHeader(am, "Listening Mode");     /* ctl7f: a section header on 14+; r1: the AirPods item's own name for it */
		static const char *mn[5] = {"", "Off", "Noise Cancellation", "Transparency", "Adaptive"};
		static const char *mt[5] = {"",
			"No noise cancelling: you hear the room as it is.",
			"Blocks out the sound around you.",
			"Lets the sound around you in, so you can hear people and traffic.",
			"Adjusts how much outside sound gets in as your surroundings change."};
		static const int mo[4] = {1, 3, 4, 2};     /* r1: the order of the AirPods item's menu (mon_podsbar.inc) and of macOS */
		for (int k = 0; k < 4; k++) {
			int m = mo[k];
			gPodsMode[m] = addItem(am, mn[m], "podsMode:", m);
			mLong(gPodsMode[m], "setIndentationLevel:", 1);
			setTip(gPodsMode[m], mt[m]);
			{                                      /* r7b: the mode's own 16 pt icon (template on 10.5+) */
				id ic = (id)mon_icon_image(MON_ICON_NC_OFF + m - 1, 16.0, 0.0);
				if (ic) {
					m1(gPodsMode[m], "setImage:", ic);
					m0(ic, "release");
				}
			}
		}
		addSeparator(am);
		gPodsCa = addItem(am, "Conversation Awareness", "podsCa:", 0);
		setTip(gPodsCa, "Lowers what\xE2\x80\x99s playing and lets voices through when you start to speak.");
		addSeparator(am);
		gPodsEar = addItem(am, "Pause When an AirPod Is Taken Out", "podsEar:", 0);   /* shots7f M05: the pane's words */
		setTip(gPodsEar, "Pauses what\xE2\x80\x99s playing the moment one leaves your ear.");
		gPodsRoute = addItem(am, "Switch Sound to AirPods When Put In", "podsRoute:", 0);
		setTip(gPodsRoute, "Sends the sound to the AirPods as soon as they are in your ears.");
		addSeparator(am);
		setTip(addItem(am, "Disconnect", "podsDisc:", 0), "Lets the AirPods go, so your phone or another device can use them.");    /* 2.9.8, second round */
		char more[64];                             /* r1: Preferences before macOS 13, Settings from it */
		snprintf(more, sizeof(more), "More AirPods %s\xE2\x80\xA6", settingsWord());
		setTip(addItem(am, more, "openPrefs:", 0), "Opens AspireSMC for the rest of the AirPods settings.");
		m1(gPodsItem, "setSubmenu:", am);
		m0(am, "release");
	}
	gSdEject = addItem(gMenu, "Eject SD Card", "ejectSd:", 0);    /* 2.7: shown while a card's volume is mounted */
	setTip(gSdEject, "Makes the card safe to pull out.");
#ifdef __i386__
	if (gClassic)
		mBool(gSdEject, "setEnabled:", 0);
	else
#endif
	itemHide(gSdEject, 1);
	awBuildMenu(gMenu);                            /* 10 Dec: Keep Awake */
	/* r1: four groups, each between separators: what acts at once (Eject, Keep Awake, Lock Screen), what opens a window
	   (the pane, Permissions), the app's own options, then About and Quit. On 26 every item of the two iconed groups
	   has its symbol, so the titles of a group share one left edge (acer-tahoe1 gave only two of them one). */
	uiThMenuIcon(gSdEject, "eject");
	uiThMenuIcon(gAwItem, "cup.and.saucer");
	uiThMenuIcon(setTip(addItem(gMenu, "Lock Screen", "lockScreen:", 0), "Locks the screen now. Your apps stay open."), "lock");   /* acer-tahoe1: 26, key actions only */
	addSeparator(gMenu);
	/* 10 Dec: the system menus' own wording; r1: on macOS 11 and 12 Apple's own extras name the pane with no "Open" */
	uiThMenuIcon(setTip(addItem(gMenu, darwinMajor() >= 22 ? "AspireSMC Settings\xE2\x80\xA6" : darwinMajor() >= 20 ?
		"AspireSMC Preferences\xE2\x80\xA6" : "Open AspireSMC Preferences\xE2\x80\xA6", "openPrefs:", 0),
		darwinMajor() >= 22 ? "Opens AspireSMC in System Settings." : "Opens AspireSMC in System Preferences."), "gearshape");   /* acer-tahoe1 */
	if (nvRange(darwinMajor())) {                  /* nvweb */
		gNvItem = addItem(gMenu, "NVIDIA Web Driver\xE2\x80\xA6", "nvWeb:", 0);
		setTip(gNvItem, "Opens AspireSMC at the switch between Apple\xE2\x80\x99s and NVIDIA\xE2\x80\x99s graphics driver.");
		nvItemCheck();
	}
	if (pw_count())                                /* perm7h: 10.14 on (nothing to switch on before) */
		uiThMenuIcon(setTip(addItem(gMenu, "Permissions\xE2\x80\xA6", "permissions:", 0), "Shows the macOS permissions AspireSMC needs and whether each is on."), "hand.raised");
	addSeparator(gMenu);
	gShowItem = addItem(gMenu, "Show Readings in Menu Bar", "showReadings:", 0);
	setTip(gShowItem, "Shows or hides the live readings beside the menu bar icon.");
	setTip(addItem(gMenu, "Readings Options\xE2\x80\xA6", "readingsPrefs:", 0), "Opens AspireSMC to pick the readings the menu bar shows.");   /* 10 Dec: the pane at its menu bar sheet; r1: the reading menus' name for it */
	gLogin = addItem(gMenu, "Open at Login", "toggleLogin:", 0);
	setTip(gLogin, "Opens AspireSMC each time you log in, so its keys and readings are ready.");
	gAvailIt = addItem(gMenu, "Show Unavailable Items", "availItems:", 0);   /* ui7i; r1: Debug View, or while it is ticked (refresh) */
	setTip(gAvailIt, "Also shows greyed-out menus for features that can\xE2\x80\x99t work here.");
	mLong(gAvailIt, "setState:", mon_pref_get_int("MenuShowUnavailable", 0, 1, 0));
	addSeparator(gMenu);
	setTip(addItem(gMenu, "About AspireSMC", "lpAbout:", 0), "Shows the credits for the software AspireSMC builds on.");   /* lp7h: the credits */
	setTip(addItem(gMenu, "Quit AspireSMC", "quit:", 0), "Quits AspireSMC. Its special keys and on-screen displays stop until you open it again.");
}

/* ---- 2.8.2: system power events in the log ----
   21 Nov 03:18 log: the first lid close did not sleep. The kernel began a sleep twice and called it off ("idle revert":
   a client cancelled at the last call), the display woke each time; the second close slept at once. Every power event
   now goes to the log with what can call a sleep off: the time since the last key / trackpad event (IOHIDSystem
   HIDIdleTime), the lid, the sound. Each sleep is allowed at once (IOAllowPowerChange): this never delays one. */
typedef struct IONotificationPort *IONotificationPortRef;
typedef struct __CFRunLoopSource *CFRunLoopSourceRef;
extern uint32_t IORegisterForSystemPower(void *refcon, IONotificationPortRef *port,
	void (*cb)(void *, uint32_t, uint32_t, void *), io_object_t *notifier);
extern kern_return_t IOAllowPowerChange(uint32_t kernelPort, long notificationID);
extern CFRunLoopSourceRef IONotificationPortGetRunLoopSource(IONotificationPortRef port);
extern void CFRunLoopAddSource(CFRunLoopRef rl, CFRunLoopSourceRef source, CFStringRef mode);
static uint32_t gPwrRoot;
static CFAbsoluteTime gPwrSleepAt;
static long long hidIdleMs(void) {
	long long ns = -1;
	io_object_t s = IOServiceGetMatchingService(0, IOServiceMatching("IOHIDSystem"));
	CFStringRef k = CFStringCreateWithCString(0, "HIDIdleTime", kCFStringEncodingUTF8);
	CFTypeRef v = (s && k) ? IORegistryEntryCreateCFProperty(s, k, 0, 0) : 0;
	if (v && CFGetTypeID(v) == CFNumberGetTypeID())
		CFNumberGetValue((CFNumberRef)v, kCFNumberSInt64Type, &ns);
	if (v) CFRelease(v);
	if (k) CFRelease(k);
	if (s) IOObjectRelease(s);
	return ns < 0 ? -1 : ns / 1000000;
}
static const char *lidNow(void) {
	const char *r = "?";
	io_object_t s = IOServiceGetMatchingService(0, IOServiceMatching("IOPMrootDomain"));
	CFStringRef k = CFStringCreateWithCString(0, "AppleClamshellState", kCFStringEncodingUTF8);
	CFTypeRef v = (s && k) ? IORegistryEntryCreateCFProperty(s, k, 0, 0) : 0;
	if (v) r = v == (CFTypeRef)kCFBooleanTrue ? "closed" : "open";
	if (v) CFRelease(v);
	if (k) CFRelease(k);
	if (s) IOObjectRelease(s);
	return r;
}
static void pwrWhy(char *b, size_t n) {
	long long ms = hidIdleMs();
	if (ms < 0)
		snprintf(b, n, "lid %s, sound %s", lidNow(), aud_out_running() ? "playing" : "idle");
	else
		snprintf(b, n, "lid %s, last key / trackpad %lld.%lld s ago, sound %s", lidNow(), ms / 1000, (ms % 1000) / 100,
			aud_out_running() ? "playing" : "idle");
}
/* 2.9.9 (26 Nov, on request). Checked 26 Nov: nothing AspireSMC, the pane, the kexts or the daemons ship holds a sleep
   assertion or sends input by itself. What did keep this laptop awake were other programs (26 Nov pmset: "sleep
   prevented by iTunes, coreaudiod, apsd", "display sleep prevented by VacuumTube"). So when the machine is still awake
   2 minutes past its own sleep timer with no key or trackpad use, the log says who holds it (what pmset -g assertions
   lists), once per idle stretch and then every hour. Read only; every call is looked up at run time (10.4 has none). */
typedef const struct __CFArray *CFArrayRef;
static int sleepTimerMin(void) {                   /* the current power source's "Computer sleep", minutes; 0 never */
	static int cached = -2;
	static CFAbsoluteTime at;
	CFAbsoluteTime now = CFAbsoluteTimeGetCurrent();
	if (cached != -2 && now - at < 300)
		return cached;
	at = now;
	cached = -1;
	CFStringRef k = CFStringCreateWithCString(0, "System Sleep Timer", kCFStringEncodingUTF8);
	CFDictionaryRef (*act)(void) = (CFDictionaryRef (*)(void))dlsym((void *)-2, "IOPMCopyActivePMPreferences");
	CFDictionaryRef d = (act && k) ? act() : 0;
	if (d) {
		/* r1529u2: the active profile is keyed by power source ("AC Power", "Battery Power", on 10.4 / 10.5 also
		   "UPS Power"): the providing source's sub-dictionary, then AC Power, then the old top-level read */
		CFTypeRef (*snapF)(void) = (CFTypeRef (*)(void))dlsym((void *)-2, "IOPSCopyPowerSourcesInfo");
		CFStringRef (*provF)(CFTypeRef) = (CFStringRef (*)(CFTypeRef))dlsym((void *)-2, "IOPSGetProvidingPowerSourceType");
		CFTypeRef snap = snapF && provF ? snapF() : 0;
		CFStringRef prov = snap ? provF(snap) : 0;
		CFStringRef ac = CFStringCreateWithCString(0, "AC Power", kCFStringEncodingUTF8);
		CFStringRef src[2] = {prov && CFGetTypeID(prov) == CFStringGetTypeID() ? prov : 0, ac};
		CFTypeRef v = 0;
		for (int i = 0; i < 2 && !v; i++) {
			CFTypeRef sd = src[i] ? CFDictionaryGetValue(d, src[i]) : 0;
			if (sd && CFGetTypeID(sd) == CFDictionaryGetTypeID())
				v = CFDictionaryGetValue((CFDictionaryRef)sd, k);
		}
		if (!v)
			v = CFDictionaryGetValue(d, k);
		int m = -1;
		if (v && CFGetTypeID(v) == CFNumberGetTypeID() && CFNumberGetValue((CFNumberRef)v, kCFNumberSInt32Type, &m))
			cached = m;
		if (ac) CFRelease(ac);
		if (snap) CFRelease(snap);
		CFRelease(d);
	} else if (k) {                                /* no active profile call: the longer of the AC and battery timers */
		CFDictionaryRef (*all)(void) = (CFDictionaryRef (*)(void))dlsym((void *)-2, "IOPMCopyPMPreferences");
		CFDictionaryRef p = all ? all() : 0;
		static const char *const src[2] = {"AC Power", "Battery Power"};
		for (int i = 0; p && i < 2; i++) {
			CFStringRef sk = CFStringCreateWithCString(0, src[i], kCFStringEncodingUTF8);
			CFTypeRef sd = sk ? CFDictionaryGetValue(p, sk) : 0;
			CFTypeRef v = (sd && CFGetTypeID(sd) == CFDictionaryGetTypeID()) ? CFDictionaryGetValue((CFDictionaryRef)sd, k) : 0;
			int m = -1;
			if (v && CFGetTypeID(v) == CFNumberGetTypeID() && CFNumberGetValue((CFNumberRef)v, kCFNumberSInt32Type, &m) && m >= 0)
				cached = (m == 0 || cached == 0) ? 0 : m > cached ? m : cached;    /* never wins: no false alarm */
			if (sk) CFRelease(sk);
		}
		if (p) CFRelease(p);
	}
	if (k) CFRelease(k);
	return cached;
}
/* "coreaudiod (PreventUserIdleSystemSleep "com.apple.audio..."), iTunes (...)"; -1 = this system cannot list them */
static int sleepHolders(char *b, size_t n, int *ours) {
	void *rt = (void *)-2;
	int (*byPid)(CFDictionaryRef *) = (int (*)(CFDictionaryRef *))dlsym(rt, "IOPMCopyAssertionsByProcess");
	CFIndex (*dCount)(CFDictionaryRef) = (CFIndex (*)(CFDictionaryRef))dlsym(rt, "CFDictionaryGetCount");
	void (*dKV)(CFDictionaryRef, const void **, const void **) =
		(void (*)(CFDictionaryRef, const void **, const void **))dlsym(rt, "CFDictionaryGetKeysAndValues");
	CFIndex (*aCount)(CFArrayRef) = (CFIndex (*)(CFArrayRef))dlsym(rt, "CFArrayGetCount");
	const void *(*aAt)(CFArrayRef, CFIndex) = (const void *(*)(CFArrayRef, CFIndex))dlsym(rt, "CFArrayGetValueAtIndex");
	int (*pName)(int, void *, uint32_t) = (int (*)(int, void *, uint32_t))dlsym(rt, "proc_name");
	b[0] = 0;
	*ours = 0;
	CFDictionaryRef all = 0;
	if (!byPid || !dCount || !dKV || !aCount || !aAt || byPid(&all) != 0 || !all)
		return -1;
	enum { MAXP = 24 };
	const void *pk[MAXP], *pv[MAXP];
	CFIndex np = dCount(all);
	if (np > MAXP)
		np = MAXP;                                 /* GetKeysAndValues fills them all: only call it when they fit */
	size_t len = 0;
	int found = 0;
	if (dCount(all) <= MAXP) {
		dKV(all, pk, pv);
		CFStringRef kT = CFStringCreateWithCString(0, "AssertType", kCFStringEncodingUTF8);
		CFStringRef kN = CFStringCreateWithCString(0, "AssertName", kCFStringEncodingUTF8);
		CFStringRef kL = CFStringCreateWithCString(0, "AssertLevel", kCFStringEncodingUTF8);
		for (CFIndex i = 0; i < np && kT && kN && kL; i++) {
			int pid = -1;
			if (!pk[i] || CFGetTypeID(pk[i]) != CFNumberGetTypeID() || !CFNumberGetValue((CFNumberRef)pk[i], kCFNumberSInt32Type, &pid))
				continue;
			char proc[64] = "";
			if (!pName || pName(pid, proc, sizeof(proc)) <= 0)
				snprintf(proc, sizeof(proc), "pid %d", pid);
			CFArrayRef arr = (CFArrayRef)pv[i];
			for (CFIndex j = 0, na = arr ? aCount(arr) : 0; j < na && j < 8; j++) {
				CFDictionaryRef a = (CFDictionaryRef)aAt(arr, j);
				if (!a || CFGetTypeID(a) != CFDictionaryGetTypeID())
					continue;
				CFTypeRef lv = CFDictionaryGetValue(a, kL);
				int level = 255;
				if (lv && CFGetTypeID(lv) == CFNumberGetTypeID())
					CFNumberGetValue((CFNumberRef)lv, kCFNumberSInt32Type, &level);
				if (level == 0)
					continue;                      /* released: pmset does not count it either */
				char type[48] = "?", name[64] = "";
				CFTypeRef tv = CFDictionaryGetValue(a, kT), nv = CFDictionaryGetValue(a, kN);
				if (tv && CFGetTypeID(tv) == CFStringGetTypeID())
					CFStringGetCString((CFStringRef)tv, type, sizeof(type), kCFStringEncodingUTF8);
				if (nv && CFGetTypeID(nv) == CFStringGetTypeID())
					CFStringGetCString((CFStringRef)nv, name, sizeof(name), kCFStringEncodingUTF8);
				if (strstr(proc, "Acer5920G") || strstr(proc, "AspireSMC") || strstr(name, "AspireSMC"))
					*ours = 1;
				if (len + 8 < n) {
					int w = snprintf(b + len, n - len, "%s%s (%s%s%s%s)", found ? ", " : "", proc, type, name[0] ? " \"" : "",
						name, name[0] ? "\"" : "");
					len = w > 0 && (size_t)w < n - len ? len + (size_t)w : n - 1;
				}
				found++;
			}
		}
		if (kT) CFRelease(kT);
		if (kN) CFRelease(kN);
		if (kL) CFRelease(kL);
	} else
		snprintf(b, n, "%ld programs hold power assertions (too many to list here: pmset -g assertions)", (long)dCount(all));
	CFRelease(all);
	return found;
}
/* r1529u2: when IOPMCopyAssertionsByProcess fails or gives no dictionary (any OS; IOKit exports it from 10.4 on), the
   assertion types that are on, from IOPMCopyAssertionsStatus (IOKit has it from 10.4 on i386, 10.5 on x86_64;
   symfix7e: the name was misspelt without the s, which no IOKit exports, so this never ran):
   "holders unknown on this OS X (on: PreventUserIdleSystemSleep)"; more than MAXT types: the bare text */
static void assertTypes(char *b, size_t n) {
	int (*st)(CFDictionaryRef *) = (int (*)(CFDictionaryRef *))dlsym((void *)-2, "IOPMCopyAssertionsStatus");
	CFIndex (*dCount)(CFDictionaryRef) = (CFIndex (*)(CFDictionaryRef))dlsym((void *)-2, "CFDictionaryGetCount");
	void (*dKV)(CFDictionaryRef, const void **, const void **) =
		(void (*)(CFDictionaryRef, const void **, const void **))dlsym((void *)-2, "CFDictionaryGetKeysAndValues");
	CFDictionaryRef d = 0;
	size_t len = (size_t)snprintf(b, n, "holders unknown on this OS X");
	if (st && dCount && dKV && st(&d) == 0 && d) {
		enum { MAXT = 64 };
		const void *k[MAXT], *v[MAXT];
		CFIndex c = dCount(d);
		int on = 0;
		if (c <= MAXT) {
			dKV(d, k, v);
			for (CFIndex i = 0; i < c && len + 8 < n; i++) {
				int lv = 0;
				char t[64];
				if (!k[i] || CFGetTypeID(k[i]) != CFStringGetTypeID() || !v[i] || CFGetTypeID(v[i]) != CFNumberGetTypeID() ||
						!CFNumberGetValue((CFNumberRef)v[i], kCFNumberSInt32Type, &lv) || !lv ||
						!CFStringGetCString((CFStringRef)k[i], t, sizeof(t), kCFStringEncodingUTF8))
					continue;
				int w = snprintf(b + len, n - len, "%s%s", on++ ? ", " : " (on: ", t);
				len = w > 0 && (size_t)w < n - len ? len + (size_t)w : n - 1;
			}
		}
		if (c <= MAXT && len + 2 < n)
			snprintf(b + len, n - len, "%s", on ? ")" : " (no assertion type is on)");
		CFRelease(d);
	}
}
static void idleWatch(void) {
	static int reported;                           /* idle minutes at the last line, 0 = none in this idle stretch */
	long long ms = hidIdleMs();
	int timer = sleepTimerMin();
	if (ms < 0 || timer <= 0) {
		reported = 0;
		return;
	}
	int idle = (int)(ms / 60000);
	if (idle < timer) {
		reported = 0;
		return;
	}
	if (idle < timer + 2 || (reported && idle < reported + 60))
		return;
	reported = idle;
	char who[700];
	int ours = 0, r = sleepHolders(who, sizeof(who), &ours);
	if (r < 0)
		assertTypes(who, sizeof(who));             /* r1529u2: the holders could not be listed */
	syslog(LOGN, "AspireSMC: power: no key or trackpad use for %d min, past the %d min sleep timer, %s is still awake: %s%s",
		idle, timer, mon_this_log(gNmKind, 1), r < 0 ? who : r == 0 && !who[0] ?
		"no program holds a sleep assertion (a driver, an open ssh / Terminal session with ttyskeepawake, or the kernel)" : who,
		r > 0 ? (ours ? " - one of them is AspireSMC, please send this log" : " (none of them are ours)") : "");
}
/* fus1 (multi-user, APP-SPEC-FUS 17 Dec): with fast user switching every logged-in user runs a copy of this app. Only
   the copy in the session at the screen touches hardware; a copy whose session goes to the background lets go of Keep
   Awake (nothing in a background session may keep the laptop awake) and takes it back when its user returns. */
static void aFusResign(id self, SEL _c, id note) {
	gFusBg = 1;
	ddcFus(1);                                     /* ddc1 */
	tcFus(1);                                      /* tcha1 */
	gSubWasOn = 0;                                 /* the subwoofer gets this user's setting again on return */
	if (gAwOn) {                                   /* c6b: awStop puts the lid back itself (awSetLid(0) needs gAwLidOn) */
		double u = gAwUntil > 0 ? gAwUntil : 0;    /* the same end when the user returns, not a new full length */
		awStop("this user\xE2\x80\x99s session moved to the background");
		gFusAwUntil = u;                           /* after awStop, which clears it */
	}
	syslog(LOGN, "AspireSMC: session in the background: hardware left to the user at the screen");
}
#include "padfeel.inc"                          /* padfeel1 */
static void aFusBecome(id self, SEL _c, id note) {
	gFusBg = 0;
	ddcFus(0);                                     /* ddc1 */
	tcFus(0);                                      /* tcha1 */
	if (gAwLidOk < 0) {                            /* c6b: a background start never probed the lid; do it now */
		gAwLidOk = awLid(0) == 0 ? 1 : 0;
		gAwLidOn = 0;
		awMenu();
	}
	syslog(LOGN, "AspireSMC: session at the screen again: this user's driver settings again");
	mon_drv_reapply();                             /* the login / wake path: this user's own settings */
	padFeelOnce(gAcerLap && gLapFam == MON_FAM_5920G, darwinMajor());
	if (gFusVhdaPending) {                         /* the start-up sound treatment a background start left */
		gFusVhdaPending = 0;
		int r = mon_vhda_defaults();
		if (r != -1)
			syslog(LOGN, "AspireSMC: VoodooHDA defaults %s (%d)", r == 0 ? "applied" : "failed", r);
	}
	vh_restore();
	cam7ApplySaved(0);                             /* the whole CameraSaved, as at login */
	gFusCamDone = 1;
	double u = gFusAwUntil, now = CFAbsoluteTimeGetCurrent();
	gFusAwUntil = -1;
	if (u == 0)
		awStart(0);
	else if (u > now + 1.0) {                      /* still to run: ends when it would have */
		awStart((int)((u - now) / 60.0) + 1);
		if (gAwOn && gAwTimer) {
			gAwUntil = u;
			CFRunLoopTimerSetNextFireDate(gAwTimer, u);
			mon_pref_set_int("AwakeUntil", (int)u);
			awMenu();
		}
	}
	refresh();                                     /* the once-per-launch applies a background start left waiting */
}
static int fusOnConsole(void) {                    /* 1 at the screen (or unknown), 0 in the background */
	CFDictionaryRef (*cp)(void) = (CFDictionaryRef (*)(void))dlsym((void *)-2, "CGSessionCopyCurrentDictionary");
	CFDictionaryRef d = cp ? cp() : 0;
	CFStringRef k = CFStringCreateWithCString(0, "kCGSSessionOnConsoleKey", kCFStringEncodingUTF8);
	int on = 1;
	CFTypeRef v = (d && k) ? CFDictionaryGetValue(d, k) : 0;
	if (v && CFGetTypeID(v) == CFBooleanGetTypeID())
		on = CFBooleanGetValue((CFBooleanRef)v) ? 1 : 0;
	if (k) CFRelease(k);
	if (d) CFRelease(d);
	return on;
}
#ifdef __x86_64__
#include "mon_touchhost.inc"                     /* tcha1 */
#endif
static void drvWoke(CFRunLoopTimerRef t, void *info) { if (!gFusBg) mon_drv_reapply(); }   /* ui7m-b2: 10 s after a wake; fus1 */
static void vhWoke(CFRunLoopTimerRef t, void *info) {
	if (gFusBg)                                    /* fus1: the user at the screen sets them */
		return;
	vh_restore(); audLog(); cam7ApplySaved(1);
	CFRunLoopTimerRef dt = CFRunLoopTimerCreate(0, CFAbsoluteTimeGetCurrent() + 6.0, 0, 0, 0, drvWoke, 0);   /* one-shot */
	if (dt) {
		CFRunLoopAddTimer(CFRunLoopGetMain(), dt, kCFRunLoopCommonModes);
		CFRelease(dt);
	}
}   /* ui7m-b: camera values again (direct path) */   /* 3.3.9; audio7: the input check */
static void pwrCb(void *refcon, uint32_t service, uint32_t type, void *arg) {
	char why[200];
	/* 3.4.0 (3 Dec): the registry / assertion walk for the log comes after the answer, so it never delays a sleep */
	switch (type) {
	case 0xe0000270:                               /* kIOMessageCanSystemSleep: idle sleep only */
		IOAllowPowerChange(gPwrRoot, (long)arg);
		pwrWhy(why, sizeof(why));
		syslog(LOGN, "AspireSMC: power: idle sleep asked (%s; AirPods claim %s, no assertion)", why,
			pods_owning() ? "on" : "off");
		break;
	case 0xe0000280:                               /* kIOMessageSystemWillSleep */
		ddcPower(0);                               /* ddc1: no DDC traffic until power-on */
		gPwrSleepAt = CFAbsoluteTimeGetCurrent();
		pods_power(0);                             /* 3.3: the AirPods control channel is closed first */
		tcPower(0);                                /* tcha1: the touchscreen too */
		IOAllowPowerChange(gPwrRoot, (long)arg);
		pwrWhy(why, sizeof(why));
		syslog(LOGN, "AspireSMC: power: going to sleep (%s)", why);
		break;
	case 0xe0000290:                               /* kIOMessageSystemWillNotSleep */
		pwrWhy(why, sizeof(why));
		syslog(LOGN, "AspireSMC: power: idle sleep called off (%s)", why);
		break;
	case 0xe0000300: {                             /* kIOMessageSystemHasPoweredOn */
		ddcPower(1);                               /* ddc1: 6 s on, then the screens again */
		gScreensAsleep = 0;                        /* B2: never left off by a missed screens-wake notification */
		tcPower(1);                                /* tcha1: listens again 10 s from now */
		struct { long s; int us; int pad; } wt = {0, 0, 0};
		size_t wl = sizeof(wt);
		pwrWhy(why, sizeof(why));
		double since = gPwrSleepAt > 0 ? CFAbsoluteTimeGetCurrent() - gPwrSleepAt : -1;
		int slept = -1;                            /* kern.waketime after the "going to sleep": it slept */
		if (gPwrSleepAt > 0 && sysctlbyname("kern.waketime", &wt, &wl, 0, 0) == 0 && wt.s > 0)
			slept = (double)wt.s - 978307200.0 > gPwrSleepAt;
		syslog(LOGN, "AspireSMC: power: on %s%.1f s after \"going to sleep\" (%s)",
			slept == 0 ? "again WITHOUT SLEEPING (the sleep was called off), " : slept == 1 ? "after a sleep, " : "",
			since, why);
		gPwrSleepAt = 0;
		gInSysUntil = CFAbsoluteTimeGetCurrent() + 30.0;   /* audio7: a Line In default now is the wake's */
		batteryWoke();                             /* 3.2 */
		if (!gFusBg)                               /* fus1 */
			pods_power(1);                         /* 3.3 */
		permCheck();                               /* perm7h: a switch that went off while asleep */
		{   /* 3.3.9: the remembered VoodooHDA settings again, 4 s on (the codec is set up again at wake) */
			CFRunLoopTimerRef vt = CFRunLoopTimerCreate(0, CFAbsoluteTimeGetCurrent() + 4.0, 0, 0, 0, vhWoke, 0);
			if (vt) {
				CFRunLoopAddTimer(CFRunLoopGetMain(), vt, kCFRunLoopCommonModes);
				CFRelease(vt);
			}
		}
		break;
	}
	default:
		break;
	}
}
static void psChanged(void *ctx) {
	id pool = m0(m0(C("NSAutoreleasePool"), "alloc"), "init");
	batteryGuard(0);
	gQuickReadAt = 0;                              /* B1: read now, so the adapter display comes at once */
	osdPoll();
	m0(pool, "drain");
}   /* 3.2: OS X's power-source change (about once a minute) */
static void radiosChanged(void) {              /* B1: SMC5920G found the radios changed: read now */
	id pool = m0(m0(C("NSAutoreleasePool"), "alloc"), "init");
	gQuickReadAt = 0;
	osdPoll();
	m0(pool, "drain");
}
static void powerInit(void) {
	IONotificationPortRef port = 0;
	io_object_t notifier = 0;
	gPwrRoot = IORegisterForSystemPower(0, &port, pwrCb, &notifier);
	if (gPwrRoot && port)
		CFRunLoopAddSource(CFRunLoopGetMain(), IONotificationPortGetRunLoopSource(port), kCFRunLoopCommonModes);
	else
		syslog(LOGN, "AspireSMC: power: no system power notifications (IORegisterForSystemPower failed)");
	gBatGraceUntil = CFAbsoluteTimeGetCurrent() + 120.0;   /* 3.2: none in the first 2 minutes */
	CFRunLoopSourceRef (*ps)(void (*)(void *), void *) =
		(CFRunLoopSourceRef (*)(void (*)(void *), void *))dlsym((void *)-2, "IOPSNotificationCreateRunLoopSource");
	CFRunLoopSourceRef src = ps ? ps(psChanged, 0) : 0;
	if (src) {
		CFRunLoopAddSource(CFRunLoopGetMain(), src, kCFRunLoopCommonModes);
		CFRelease(src);
	}
}

/* 3.3.4 (28 Nov logs: 10.10.5 came up with "Built-in Digital Output" as the sound output, so the laptop's speakers were
   silent although they were there): once per system, 20 s after the app starts, a digital default output is moved to the
   built-in analogue one. Only once (pref OutFixDone): an output picked later in System Preferences stays as picked. */
static void outFixTick(CFRunLoopTimerRef t, void *info) {
	if (gFusBg)                                    /* fus1: device-wide sound state is the screen's user's */
		return;
	if (mon_pref_get_int("OutFixDone", 0, 1, 0))
		return;
	AudState a;
	memset(&a, 0, sizeof(a));
	aud_read(&a);
	if (a.out.ndev < 2 || a.out.cur < 0 || a.out.cur >= a.out.ndev)
		return;                                    /* not ready yet: try again at the next start */
	mon_pref_set_int("OutFixDone", 1);
	if (!strstr(a.out.devName[a.out.cur], "Digital"))
		return;
	for (int i = 0; i < a.out.ndev; i++) {
		const char *n = a.out.devName[i];
		if (i != a.out.cur && !strstr(n, "Digital") && !strstr(n, "HDMI") && !strstr(n, "DisplayPort") &&
			(strstr(n, "Built-in") || strstr(n, "Internal") || strstr(n, "Speaker"))) {
			int r = aud_set_default(0, a.out.dev[i]);
			syslog(LOGN, "AspireSMC: sound output was %s: moved to %s (%s)", a.out.devName[a.out.cur], n, r == 0 ? "ok" : "failed");
			return;
		}
	}
}
static void outFixLater(void) {
	CFRunLoopTimerRef t = CFRunLoopTimerCreate(0, CFAbsoluteTimeGetCurrent() + 20.0, 0, 0, 0, outFixTick, 0);
	if (!t)
		return;
	CFRunLoopAddTimer(CFRunLoopGetMain(), t, kCFRunLoopCommonModes);
	CFRelease(t);
}

extern void exit(int);
static void *singleCb(void *port, int msgid, CFDataRef data, void *info) { return 0; }   /* no messages: the name is the lock */
/* r1529y (A-APP-3 step 2): the pane posts "org.acer5920g.monitor.prefs" after each write to the shared preferences; this
   only marks them changed - the next read (the 0.5 s tick) synchronizes. Without posts (an older pane) mon_io.c still
   synchronizes every 10 s. */
extern void *CFNotificationCenterGetDistributedCenter(void);
extern void CFNotificationCenterAddObserver(void *center, const void *observer,
	void (*cb)(void *, void *, CFStringRef, const void *, const void *), CFStringRef name, const void *object, long behavior);
static void prefsPosted(void *center, void *observer, CFStringRef name, const void *object, const void *info) {
	mon_pref_dirty();
	gDdcPrefDirty = 1;                             /* ddc1: the pane wrote; ddcTick reads the DDC prefs */
	gPrefsPosted = 1;                              /* leoitems7d */
}
static void prefsWatch(void) {
	static int observer;
	void *c = CFNotificationCenterGetDistributedCenter();
	CFStringRef n = CFStringCreateWithCString(0, "org.acer5920g.monitor.prefs", kCFStringEncodingUTF8);
	if (c && n) {
		CFNotificationCenterAddObserver(c, &observer, prefsPosted, n, 0, 4 /* CFNotificationSuspensionBehaviorDeliverImmediately */);
		mon_pref_watch();
	}
	if (n) CFRelease(n);
}
/* 10.12+: App Translocation (see Install Acer EFI) */
static void untranslocate(const char *bp, char *out, size_t n) {
	snprintf(out, n, "%s", bp);
	if (!strstr(bp, "/AppTranslocation/"))
		return;
	void *sec = dlopen("/System/Library/Frameworks/Security.framework/Security", 1);
	CFTypeRef (*orig)(CFTypeRef, void *) = sec ? (CFTypeRef (*)(CFTypeRef, void *))dlsym(sec, "SecTranslocateCreateOriginalPathForURL") : 0;
	CFTypeRef (*mk)(void *, const unsigned char *, long, unsigned char) =
		(CFTypeRef (*)(void *, const unsigned char *, long, unsigned char))dlsym((void *)-2, "CFURLCreateFromFileSystemRepresentation");
	unsigned char (*get)(CFTypeRef, unsigned char, unsigned char *, long) =
		(unsigned char (*)(CFTypeRef, unsigned char, unsigned char *, long))dlsym((void *)-2, "CFURLGetFileSystemRepresentation");
	if (!orig || !mk || !get)
		return;
	CFTypeRef u = mk(0, (const unsigned char *)bp, (long)strlen(bp), 1);
	CFTypeRef o = u ? orig(u, 0) : 0;
	char b[1024];
	if (o && get(o, 1, (unsigned char *)b, sizeof(b)))
		snprintf(out, n, "%s", b);
	if (o) CFRelease(o);
	if (u) CFRelease(u);
}
/* device and inode, without an SDK's struct stat: 10.4 (and stat without $INODE64) has a 32-bit inode at 4, the rest 64 bits at 8 */
static int fileId(const char *p, uint32_t *dev, uint64_t *ino) {
	uint64_t b[64];
	int (*st)(const char *, void *) = (int (*)(const char *, void *))dlsym((void *)-2, "stat$INODE64");
	int wide = st != 0;
#if defined(__arm64__) || defined(__aarch64__)
	wide = 1;
#endif
	if (!st)
		st = (int (*)(const char *, void *))dlsym((void *)-2, "stat");
	if (!st || st(p, b) != 0)
		return 0;
	*dev = ((uint32_t *)b)[0];
	*ino = wide ? b[1] : ((uint32_t *)b)[1];
	return 1;
}
/* c7d: 1 when the installed copy is whole and another one than this
   (a link, or /Applications' own copy moved by App Translocation, is this one and just runs). No process is started. */
static int otherInstalled(const char *exe) {
	char me[1024], q[1400];
	uint32_t d1, d2;
	uint64_t i1, i2;
	if (access("/Applications/AspireSMC.app/Contents/MacOS/Acer5920GMonitor", 1) != 0 ||
		!fileId("/Applications/AspireSMC.app", &d1, &i1))
		return 0;
	snprintf(q, sizeof(q), "%s", exe);
	char *e = strstr(q, "/Contents/MacOS/");
	if (e) *e = 0;
	untranslocate(q, me, sizeof(me));
	return !fileId(me, &d2, &i2) || d1 != d2 || i1 != i2;
}
int main(int argc, char **argv) {
	if (argc > 1 && argv[1] && !strcmp(argv[1], "--codec-dump"))
		exit(sub_codec_dump());                    /* 2.6: for collect-boot-logs (audio.txt) */
	{   /* 2.8 (21 Nov log: the 64-bit app and the 32-bit 10.4 / 10.5 copy in the EFI folder ran side by side on 10.9.5,
	       every key handled twice): one AspireSMC per login - a named local message port exists only once in a
	       session, so a second copy (any build, any folder) quits at once */
		typedef struct { long version; void *info; void *retain, *release, *desc; } PortCtx;
		extern void *CFMessagePortCreateLocal(CFAllocatorRef, CFStringRef, void *(*)(void *, int, CFDataRef, void *), PortCtx *,
			unsigned char *);
		static void *gSingle;
		PortCtx ctx = {0, 0, 0, 0, 0};
		/* 3.3.4 (28 Nov logs: a copy outside Applications started next to the installed one four times on 10.9.5, and on
		   10.10.5 it was the installed one that lost the race and quit): a copy outside /Applications gives way at once
		   when an installed AspireSMC is there, before it can take the lock */
		if (argv[0] && argv[0][0] == '/' && strncmp(argv[0], "/Applications/", 14) != 0 &&
			otherInstalled(argv[0])) {
			/* one second from now, once this copy is gone; set -m: its own process group, or launchd ends it with this copy */
			FILE *f = popen("/bin/bash -c 'set -m; ( /bin/sleep 1; /usr/bin/open /Applications/AspireSMC.app ) "
				"> /dev/null 2>&1 < /dev/null &'", "r");   /* bash by name: sh can be dash, which has no set -m without a terminal */
			if (f)
				pclose(f);
			syslog(LOGN, "AspireSMC: this copy is not the one in Applications - it quits and leaves it to that one (%s)", argv[0]);
			exit(0);
		}
		CFStringRef pn = CFStringCreateWithCString(0, "org.acer5920g.monitor.single", kCFStringEncodingUTF8);
		gSingle = pn ? CFMessagePortCreateLocal(0, pn, singleCb, &ctx, 0) : 0;
		if (pn && !gSingle) {
			/* 2.8.1: which copy, and how it was started (-psn_ = by Launch Services: Finder, open, a login item; without
			   it launchd started it from a LaunchAgent) - the 21 Nov installs started a second copy every time */
			extern int getppid(void);
			extern void *dlsym(void *, const char *);
			/* 2.8.2 (21 Nov log: 10.9 passes no -psn_): launchd's job label says it - "org.acer5920g.monitor" is the
			   LaunchAgent, "<bundle id>.<number>" an app Launch Services opened (Finder, open, a login item) */
			int ls = argc > 1 && argv[1] && !strncmp(argv[1], "-psn_", 5);
			const char *job = getenv("XPC_SERVICE_NAME");
			char pn[64] = "";
			int (*pname)(int, void *, uint32_t) = (int (*)(int, void *, uint32_t))dlsym((void *)-2 /* RTLD_DEFAULT */, "proc_name");
			if (pname)
				pname(getppid(), pn, sizeof(pn));
			syslog(LOGN, "AspireSMC: another AspireSMC is already running in this session - this copy quits (%s, started by %s, "
				"job %s, parent pid %d %s)", argv[0] ? argv[0] : "?", ls ? "Launch Services" : "launchd or a shell",
				job && job[0] ? job : "-", getppid(), pn[0] ? pn : "?");
			exit(0);
		}
	}
	id pool = m0(m0(C("NSAutoreleasePool"), "alloc"), "init");
	id app = m0(C("NSApplication"), "sharedApplication");
	mon_notice_images(noticeImage);   /* osd-hud-1 */
	mon_notice_osd(noticeOsd);        /* shots7f D (growl) */
	prefsWatch();                                  /* r1529y (A-APP-3 step 2) */
	gFusBg = !fusOnConsole();                      /* fus1: before awakeInit (the lid state is the screen's user's) */
	awakeInit();                                   /* 10 Dec: the lid setting back to normal; Keep Awake off */
	registerClass();
#ifdef __i386__
	gClassic = !((BOOL (*)(id, SEL, SEL))objc_msgSend)(C("NSMenuItem"), S("instancesRespondToSelector:"), S("setView:"));   /* sel-os: 10.5 (setView:, setHidden: and isHidden came to NSMenuItem together) */
#endif
	gTarget = m0(m0(C("AcerMonitor"), "alloc"), "init");
	buildMenu();
	{   /* fus1: fast user switching (10.3+); the state at launch first, so the start-up applies below know it */
		id nc = m0(m0(C("NSWorkspace"), "sharedWorkspace"), "notificationCenter");
		static const char *fn[2] = {"NSWorkspaceSessionDidResignActiveNotification", "NSWorkspaceSessionDidBecomeActiveNotification"};
		static const char *fs[2] = {"fusResign:", "fusBecome:"};
		for (int i = 0; nc && i < 2; i++)
			((void (*)(id, SEL, id, SEL, id, id))objc_msgSend)(nc, S("addObserver:selector:name:object:"), gTarget,
				S(fs[i]), m0(ns(fn[i]), "retain"), (id)0);
		gFusBg = !fusOnConsole();
		if (gFusBg)
			syslog(LOGN, "AspireSMC: started in a background session: hardware left to the user at the screen");
	}
	ddcInit();                                     /* ddc1: after the fus1 observers and gFusBg (review L4) */
	powerInit();                                   /* 2.8.2: sleep / wake events in the log */
	if (tcLook())
		tcFus(gFusBg);                             /* tcha1: Touch Assist */
	outFixLater();                                 /* 3.3.4 */
	{   /* saved fan level */
		CFStringRef k = CFStringCreateWithCString(0, "FanFloorLevel", kCFStringEncodingUTF8);
		CFStringRef a = CFStringCreateWithCString(0, APP_ID, kCFStringEncodingUTF8);
		CFTypeRef v = (k && a) ? CFPreferencesCopyAppValue(k, a) : 0;
		int l = 0;
		if (v && CFGetTypeID(v) == CFNumberGetTypeID() && CFNumberGetValue((CFNumberRef)v, kCFNumberSInt32Type, &l) &&
			l >= 0 && l <= 4)
			gWantFan = l;
		if (v) CFRelease(v);
		CFStringRef sk = CFStringCreateWithCString(0, "ShowReadings", kCFStringEncodingUTF8);
		CFTypeRef sv = (sk && a) ? CFPreferencesCopyAppValue(sk, a) : 0;
		if (sv && CFGetTypeID(sv) == CFBooleanGetTypeID())
			gShowReadings = CFBooleanGetValue((CFBooleanRef)sv) ? 1 : 0;
		if (sv) CFRelease(sv);
		if (sk) CFRelease(sk);
		if (k) CFRelease(k);
		if (a) CFRelease(a);
		gWantLed = mon_pref_get_int("WlanLedMode", MON_LED_AUTO, MON_LED_OFF, -1);
		gWantPin = mon_pref_get_int("WlanLedGpio", 0, 0xFF, -1);
		int oldMask = mon_pref_get_int("KbdLedMask", 0, 0x7FFFFFFF, -1);   /* r1529y (A-APP-6) */
		gKbdReset = oldMask >= 0;
		/* r1529y review: a mask of 0 from an older build was All Lights Off (or both lights switched off): kept as that */
		if (oldMask == 0 && mon_pref_get_int("KbdLightsOff", 0, 1, 0) == 0)
			mon_pref_set_int("KbdLightsOff", 1);
		gKbdOff = mon_pref_get_int("KbdLightsOff", 0, 1, 0);
		if (gWantPin >= 0 && gWantPin != 0xFF && (gWantPin & ~0x83))
			gWantPin = -1;
	}
	{   /* 26 Nov: an HP, Lenovo or other PC, or a real Mac: no fan floor, radio or light controls of SMC5920G's */
		MonSysInfo si;
		mon_sysinfo(&si);
		/* 2.9.7: a PC no laptop list knows (no model id, no host bridge match) is not of that tree either */
		gAcerTree = si.tier != MON_TIER_VINTAGE && si.lap[0] && mon_lap_family(si.lap) <= MON_FAM_DELL;
		gLapFam = si.tier != MON_TIER_VINTAGE && si.lap[0] ? mon_lap_family(si.lap) : -1;
		gTier = si.tier;
		if (gLapFam < 0 && si.tier == MON_TIER_ASPIRE)
			gLapFam = MON_FAM_5920G;               /* SMC5920G answers: its own laptop even without a profile id */
		gAcerLap = si.tier != MON_TIER_VINTAGE && gLapFam >= MON_FAM_5920G && gLapFam <= MON_FAM_ACER_MV;
		gIs8730 = !strncmp(si.lap, "a8730g", 6);
		gAcerHere = gAcerLap && si.tier == MON_TIER_ASPIRE;
		if (gAcerLap)
			registerKeys();                        /* 3.3.5: the Acer launch keys on the Acer laptops only, never on a real
			                                          Mac, an HP or a Lenovo. 1529v: by model again, not "SMC5920G loaded"
			                                          (that took them away on 10.4, config-nosensors and a 32-bit 10.6) */
		else
			syslog(LOGN, "AspireSMC: %s (%s): no Acer launch keys%s", gAcerLap ? "Acer laptop without SMC5920G" :
				"not an Acer laptop", mon_tier_name(si.tier), gAcerLap ? "" : ", subwoofer or VoodooHDA defaults");
		capsWatch();                               /* 26 Nov */
		/* 3.0: the first line of every run says what it runs on; as an inside joke the machine gets one of its nicknames
		   now and then (1 in 6, mon_names.h) - in the log only */
		MonReadings r0;
		memset(&r0, 0, sizeof(r0));
		mon_read(&r0);
		gNmKind = si.tier == MON_TIER_VINTAGE ? MON_NM_MAC : si.lap[0] || r0.bat_present ? MON_NM_LAPTOP : MON_NM_HACK;
		char ver[16] = "?";                        /* r1529y (A-APP-5): the bundle's own version, not a fixed one */
		CFTypeRef bv = (CFTypeRef)m1(m0(C("NSBundle"), "mainBundle"), "objectForInfoDictionaryKey:",
			ns("CFBundleShortVersionString"));
		if (bv && CFGetTypeID(bv) == CFStringGetTypeID())
			CFStringGetCString((CFStringRef)bv, ver, sizeof(ver), kCFStringEncodingUTF8);
		syslog(LOGN, "AspireSMC %s: started on %s (%s%s%s, %s)", ver, mon_this_log(gNmKind, 1), si.model[0] ? si.model : "?",
			si.lap[0] ? ", profile " : "", si.lap, mon_tier_name(si.tier));
	}
	{   /* 1.8: VoodooHDA sound-treatment defaults, once per login, on the 5920 / 5920G only (preference VhdaDefaults = 0
	       leaves VoodooHDA alone) */
		MonSysInfo si;
		mon_sysinfo(&si);
		/* r1529v: an empty profile id counts as the 5920G in mon_lap_family, so a real Mac or an unknown PC ran this too;
		   gLapFam (-1 there) instead */
		gFusVhdaPending = gFusBg && gAcerLap && gLapFam <= MON_FAM_ACER_SR && mon_pref_get_int("VhdaDefaults", 0, 1, 1);   /* fus1 */
		if (gAcerLap && gLapFam <= MON_FAM_ACER_SR && !gFusBg && mon_pref_get_int("VhdaDefaults", 0, 1, 1)) {
			int r = mon_vhda_defaults();
			if (r != -1)                           /* 26 Nov: no line at each login when AppleHDA is the driver */
				syslog(LOGN, "AspireSMC: VoodooHDA defaults %s (%d)", r == 0 ? "applied" : "failed", r);
		}
	}
	{   /* 3.3.9 (3 Dec): the driver settings chosen in the pane (trackpad, keyboard, brightness fade ...) and its VoodooHDA
	       mixer / sound treatment, set again: the drivers forget them at a restart */
		int v = 0;
		if (!gFusBg) {                             /* fus1: aFusBecome sets them when this user comes to the screen */
			mon_drv_reapply();
			padFeelOnce(gAcerLap && gLapFam == MON_FAM_5920G, darwinMajor());
			v = vh_restore();
		}
		if (v > 0)
			syslog(LOGN, "AspireSMC: %d remembered VoodooHDA settings set again", v);
	}
	/* r1529y (WindowServer "UI updates forcibly disabled", 25 times): the status item is made after the start-up work
	   above (driver and sound settings, kext reads), so the menu bar is never held while that runs */
	gItem = mFloat(m0(C("NSStatusBar"), "systemStatusBar"), "statusItemWithLength:", -1.0);   /* variable length */
	m0(gItem, "retain");
	uiThStatusItem(gItem, "AspireSMC.main");        /* acer-tahoe1: keeps its place + Menu Bar settings row */
	if (((BOOL (*)(id, SEL, SEL))objc_msgSend)(gItem, S("respondsToSelector:"), S("setToolTip:")))
		setTip(gItem, "AspireSMC");
	if (!((BOOL (*)(id, SEL, SEL))objc_msgSend)(gItem, S("respondsToSelector:"), S("button")))   /* hilite7f */
		mBool(gItem, "setHighlightMode:", 1);
	applyIcon(1);                                  /* 2.8: the pane's Menu bar icon choice (MenuIcon) */
	m1(gItem, "setMenu:", gMenu);
	refresh();
	gInSysUntil = CFAbsoluteTimeGetCurrent() + 60.0;   /* audio7: a Line In default now is the start-up's */
	CFRunLoopTimerRef t = CFRunLoopTimerCreate(0, CFAbsoluteTimeGetCurrent() + 1.0, 0.5, 0, 0, tick, 0);
	/* 26 Nov (#17, battery): 10.9+ may move the 0.5 s tick by up to 0.1 s to line it up with other wake-ups (timer
	   coalescing), so the processor sleeps longer between them; looked up at run time, older systems skip it */
	void (*tol)(CFRunLoopTimerRef, double) = (void (*)(CFRunLoopTimerRef, double))dlsym((void *)-2, "CFRunLoopTimerSetTolerance");
	if (tol)
		tol(t, 0.1);
	CFRunLoopAddTimer(CFRunLoopGetMain(), t, kCFRunLoopCommonModes);
	pods_avrcp_cb = avrcpAgain;
	pods_perm_cb = permUse;                        /* perm7h */
	permWatch();
	permCheck();
	m0(pool, "drain");
	m0(app, "run");
	return 0;
}
