/*
 * Acer5920G.prefPane - System Preferences pane for the Acer Aspire 5920G (Mac OS X 10.6 and later, x86_64).
 * 2.7 (21 Nov): on request
 *   - State dots: every section header has the system's own status dot (NSStatusAvailable / PartiallyAvailable /
 *     Unavailable / None, the ones Network and Sharing show; 10.6 - 10.14 draw them in their own style) and a short
 *     word left of it (Normal, Hot, Charging, No card ...); the tool tip says it in a sentence. Before 10.6 the dots are
 *     drawn (mon_dot_image). Only changes are written, so the tips stay up.
 *   - Dark Mode (10.14 and later): text in AppKit's label colours, icons as template images tinted with the secondary
 *     label colour, cards and graphs recoloured, again whenever the appearance changes with the pane open. 10.6 -
 *     10.13 keep the exact 2.6 greys.
 *   - Storage tab: startup disk (name, kind, bus, space), SD card reader (Ricoh R5C822: driver, card, size, volume,
 *     Open / Eject) and the optical drive (drive, disc) - registry and mounted volumes only (mon_store.c).
 *   - System > Tools: "Last action" row (what the last button did, and when); System Report and Software Update open
 *     what this OS X has (System Profiler / System Information, Software Update app / App Store / Software Update
 *     pane); Install EFI opens the window installer when it is installed.
 *   - Graphs are no longer opaque and always draw (the ghost rows of the 2.2 screenshots can not come back); dark wells.
 *   - Sound: the VoodooHDA processing controls sit at the top of their card (the overflow mixer rows below them).
 * 2.0 (20 Nov): on request.
 *   - Sound tab (mon_audio.c): output and input device, port / source, volume, balance, mute, sample rate, play-through
 *     through CoreAudio (same for AppleHDA and VoodooHDA), and VoodooHDA's own mixer (every enabled OSS control of the
 *     chosen channel, noise reduction, stereo base, SSE, stereo enhance) through its user client when it is loaded.
 *   - View pop-up in the header: "Full view" (the tabs) / "Simple view" (one page as in 1.7: two columns of plain rows
 *     and the controls, no bars, graphs or tabs). Remembered (PaneSimple). Each view has its own set of controls
 *     (PaneUI); only the visible one is refreshed.
 * 2.1 (19 Nov, later): on request. Three views: Full (tabs, plain-language rows only), Simple, Debug (the tabs with everything:
 *   multiplier, voltages, EC bytes, light pin, boot arguments, EFI config, wake internals). Pref PaneView (0 / 1 / 2).
 *   Value fields end in an ellipsis instead of spilling over, with the whole text as their tool tip.
 * 2.2 (19 Nov, later still): Simple view follows the same split: plain rows only (no EC level, SSD link state, light
 *   pin, wake internals), plus a Sound section (volume, mute, subwoofer switch).
 * 2.3 (19 Nov, from the owner's screenshots of 2.2 on 10.9.5): graphs were blank in whichever view was built first
 *   (one view pointer per graph; now one per view, history shared); tool tips never appeared (every value's tip was
 *   set again every 2 s; now only when the text changes) and each row explains itself in its tip; the header no
 *   longer leaves a blank line where the EFI line is hidden; the VoodooHDA cards disappear when VoodooHDA is not
 *   loaded; Lid comes from the lid switch itself (SMC5920G lid-open), Last wake says something without the sleep
 *   trace; clipped help text in Lights; key list matches the new key map (brightness keys, Mission Control key).
 * 1.9 (19 Nov): renamed AspireSMC (bundle AspireSMC.prefPane; identifier, class and settings domain unchanged);
 *   sections drawn as cards, rows 21 high (on request).
 * 1.8 (19 Nov): on request
 *   The pane is 668 wide (the System Preferences window's own width) with a 96-point laptop icon and a live status
 *   line in the header, and five tabs of the same two-column sections (bold header with a line-art icon, hairline,
 *   grey label / right-aligned value):
 *     Overview         Processor (a load bar per core with clock and temperature, load history, turbo, multiplier,
 *                      voltage, throttling), Memory (bar, wired / active / inactive / free, swap), Graphics (load and
 *                      video memory bars, load history, temperature, clocks), Temperatures (every sensor + history)
 *     Power & Cooling  Cooling (fan bar, EC level, minimum speed), Battery (charge bar, state, health, capacity,
 *                      power, pack), Display (brightness), Power (source, lid, wakes, SSD link power)
 *     Network          one section per en* interface (link, address, live rates, totals), Wireless (radio switches),
 *                      what SMC5920G did to Bluetooth on the last wake
 *     Lights & Keys    the lights software can switch (the WiFi light) and the state of the ones the EC
 *                      firmware drives (power, charge; decoded from the EC RAM with the firmware's own table), the
 *                      launch keys and what they do, on-screen display on / off (menu bar app)
 *     System           hardware and software details, uptime, load, startup disk bar, EC facts, and the buttons
 *                      (System Report, Software Update, Install EFI, USB Installer, Collect Logs)
 *   Bars are NSLevelIndicators (the system's own capacity bars); the history graphs are a small NSView subclass.
 *   1529s (on request): the bars are an NSLevelIndicator
 *   subclass (Acer5920GBar: value, warning / critical and accessibility stay the system's) that draws the bar of the
 *   running (or previewed) OS X: Tiger gel capsule, Leopard gloss, Snow Leopard green, Lion inset matte, Mavericks light,
 *   Yosemite and later flat; the cards (Acer5920GCard) follow the same look; the AirPods tab is rebuilt to the approved
 *   mock-up with a drawn AirPods Pro 3 (Acer5920GPodArt).
 *   System statistics come from mon_stats.c (Mach host calls, getifaddrs, the accelerator's PerformanceStatistics),
 *   so those parts also work on the other laptops, where SMC5920G does not load.
 * 1.7 (15 Nov 03:30): every laptop of LAPTOPS/models.txt by name and icon.
 *
 * Everything else goes through SMC5920G.kext (EFI), VoodooPS2Keyboard, AppleSmartBattery (10.5: AppleACPIBatteryDevice)
 * and the panel's AppleBacklightDisplay or the IODisplay ACPIBacklight.kext drives; refreshes every 2 s while shown.
 *
 * Written in plain C against the Objective-C runtime API (objc_allocateClassPair at load time) so it builds without
 * an Apple SDK: no Objective-C metadata in the image, which also keeps it loadable in 10.6's garbage-collected 64-bit
 * System Preferences (images without ObjC metadata are not GC-checked). Every object kept in a static is CFRetain'ed
 * (a root under GC, +1 without), strings are CFRelease'd right after use (nothing autoreleased: GC-safe).
 */
#include "mon_sys.h"
#include "../common/flavour7j.h"         /* ui7j: release or debug copy (-DACER_DEBUG=1, flavour/build_debug.sh) */
#include "mon_model.h"
#include "mon_io.h"
#include "mon_draw.h"
#include "mon_stats.h"
#include "mon_audio.h"
#include "mon_pods.h"
#include "mon_store.h"
#include "mon_names.h"
static const char *idN(const char *s);           /* ui7l: "AspireSMC" in a sentence -> this machine's driver family name */
#include "mon_lap_icons.h"                /* 10 Dec: LAPICONS, each laptop's header icon */                   /* 3.0: "This Laptop" / "This Hackintosh" / "This Mac" (+ rare nicknames) */
static const char *thisName(int lower);
/* 2.7: the clock time of "Last action" (libSystem) */
typedef long time_t;
struct tm { int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year, tm_wday, tm_yday, tm_isdst; long tm_gmtoff; char *tm_zone; };
extern time_t time(time_t *t);
extern struct tm *localtime_r(const time_t *t, struct tm *out);
extern int sscanf(const char *s, const char *fmt, ...);

/* ---- Objective-C runtime (libobjc.A.dylib) ---- */
typedef struct objc_object *id;
typedef struct objc_selector *SEL;
typedef struct objc_class *Class;
typedef id (*IMP)(id, SEL, ...);
typedef signed char BOOL;
#ifdef __LP64__
typedef double CGFloat;
#else
typedef float CGFloat;                           /* 2.8: the 32-bit build (10.4 / 10.5 System Preferences) */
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
#ifdef __i386__
/* 2.8: 10.4 has no objc_allocateClassPair & co. (weak: NULL there), and on i386 a double comes back in the x87 stack:
   objc_msgSend_fpret (also right for a nil receiver) */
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
#else
#define MSG_FP objc_msgSend
#define RECT_ENC "{CGRect={CGPoint=dd}{CGSize=dd}}"
#define newClass(s, n) objc_allocateClassPair(s, n, 0)
#define addMethod(c, s, i, t) class_addMethod(c, s, i, t)
#define doneClass(c) objc_registerClassPair(c)
#endif

static SEL S(const char *n) { return sel_registerName(n); }
static id C(const char *n) { return objc_getClass(n); }
static id m0(id o, const char *s) { return ((id (*)(id, SEL))objc_msgSend)(o, S(s)); }
/* missed-1: an on/off setting on 10.15+ is an NSSwitch plus its own label (check()); these helpers forward what the
   pane sends to a check box (title, font, tool tip, enabled, hidden, tag) so every caller stays as it was */
#define PSW_MAX 1024   /* ui7j: room for the Input sheets and several previews */                             /* lp7h: the Patches tab and its sheets */
static struct { id sw, label; long tag; } gPsw[PSW_MAX];
static int gPswN;
static int pswFind(id o) {
	if (!gPswN || !o)
		return -1;
	for (int i = 0; i < gPswN; i++)
		if (gPsw[i].sw == o)
			return i;
	return -1;
}
static int pswM1(id o, const char *s, id a);       /* 1: handled (not sent to the switch) */
static void pswBool(id o, const char *s, BOOL b);
static id m1(id o, const char *s, id a) {
	if (gPswN && s[0] == 's' && pswM1(o, s, a))
		return 0;
	return ((id (*)(id, SEL, id))objc_msgSend)(o, S(s), a);
}
static id m2(id o, const char *s, id a, id b) { return ((id (*)(id, SEL, id, id))objc_msgSend)(o, S(s), a, b); }
static id mRect(id o, const char *s, NSRect r) { return ((id (*)(id, SEL, NSRect))objc_msgSend)(o, S(s), r); }
/* shots7f P24: an editable row's label is in the text colour and dims with its control (setEnabled:) */
#define ROWL_MAX 256
static struct { id ctl, lbl; int keep; } gRowL[ROWL_MAX];
static int gRowLN, gRowLAt, gRowLKeep;            /* a ring: a preview rebuilds the views, the newest rows win */
static void rowLblBool(id o, const char *s, BOOL b);
/* ui7i (pane_ui7i.inc): unavailable controls are hidden unless "Show unavailable options" is on */
static int gUi7iOn;
static BOOL ui7iBool(id o, const char *s, BOOL b);
static void ui7iRowLbl(id ctl, id lbl);
static void ui7iTrack(id ctl, id lbl);
static void ui7iValRow(int v, const char *b);
static void ui7iRefreshEnd(void);
static void mBool(id o, const char *s, BOOL b) {
	if (gUi7iOn)
		b = ui7iBool(o, s, b);
	((void (*)(id, SEL, BOOL))objc_msgSend)(o, S(s), b);
	if (gPswN) pswBool(o, s, b);
	if (gRowLN) rowLblBool(o, s, b);
}
static void mLong(id o, const char *s, long v) {
	int i;
	if (gPswN && !strcmp(s, "setTag:") && (i = pswFind(o)) >= 0)
		gPsw[i].tag = v;                           /* NSSwitch has no cell to keep a tag in on every macOS */
	((void (*)(id, SEL, long))objc_msgSend)(o, S(s), v);
}
static long mGetLong(id o, const char *s) {
	int i;
	if (gPswN && !strcmp(s, "tag") && (i = pswFind(o)) >= 0)
		return gPsw[i].tag;
	return ((long (*)(id, SEL))objc_msgSend)(o, S(s));
}
static id mIdx(id o, const char *s, long v) { return ((id (*)(id, SEL, long))objc_msgSend)(o, S(s), v); }
static void mSel(id o, const char *s, SEL v) { ((void (*)(id, SEL, SEL))objc_msgSend)(o, S(s), v); }
static double mGetDouble(id o, const char *s) { return ((double (*)(id, SEL))MSG_FP)(o, S(s)); }
static void mDouble(id o, const char *s, double v) { ((void (*)(id, SEL, double))objc_msgSend)(o, S(s), v); }
static double mGetDouble(id o, const char *s);
static id mFloat(id o, const char *s, CGFloat v) {
	if ((!strcmp(s, "systemFontOfSize:") || !strcmp(s, "boldSystemFontOfSize:")) && o == C("NSFont")) {   /* ui7i: the OS's own sizes */
		if (v == 13.0) v = (CGFloat)mGetDouble(o, "systemFontSize");
		else if (v == 11.0) v = (CGFloat)mGetDouble(o, "smallSystemFontSize");
		else if (v == 10.0) v = (CGFloat)mGetDouble(o, "labelFontSize");
		if (v <= 0) v = 11.0;
	}
	return ((id (*)(id, SEL, CGFloat))objc_msgSend)(o, S(s), v);
}
static id white(CGFloat w, CGFloat a) { return ((id (*)(id, SEL, CGFloat, CGFloat))objc_msgSend)(C("NSColor"), S("colorWithCalibratedWhite:alpha:"), w, a); }
static int responds(id o, const char *sel) {
	return o && ((BOOL (*)(id, SEL, SEL))objc_msgSend)(o, S("respondsToSelector:"), S(sel));
}
/* 2.7: Dark Mode exists from 10.14 (NSColor controlAccentColor is new in 10.14). There every text grey is one of
   AppKit's label colours (up to 0.35 the label colour, up to 0.6 the secondary one, lighter the tertiary one), so text
   follows Light / Dark by itself; 10.6 - 10.13 keep the fixed greys of 2.6 exactly. */
static int gModern = -1;
static int modern(void) {
	if (gModern < 0)
		gModern = responds(C("NSColor"), "controlAccentColor") && responds(C("NSColor"), "secondaryLabelColor");   /* sel-os: 10.14 */
	return gModern;
}
static int isDark(id view) {                       /* the view's own appearance (10.14: NSAppearanceNameDarkAqua) */
	if (!modern())
		return 0;
	id ap = responds(view, "effectiveAppearance") ? m0(view, "effectiveAppearance") : 0;
	id nm = ap ? m0(ap, "name") : 0;
	const char *u = nm ? ((const char *(*)(id, SEL))objc_msgSend)(nm, S("UTF8String")) : 0;
	return u && strstr(u, "Dark") != 0;
}
static NSRect R(CGFloat x, CGFloat y, CGFloat w, CGFloat h) { NSRect r = {{x, y}, {w, h}}; return r; }

#define DASH "\xE2\x80\x94"
#define MID  " \xC2\xB7 "
#define DEG  "\xC2\xB0"
/* ---- UI round 7: the role-based helpers of tools/common/ui_native.h (uiFont, uiTextColor, uiSecondaryColor, uiFit).
   Until that shared header is in the tree they live here with the same names, so it can replace them as is. Text is
   in AppKit's own colours on every OS X (10.14+ Dark Mode included); the graphs, bars and cards draw their own and read
   the view's effectiveAppearance (isDark). */
#if defined(__arm64__) || defined(__aarch64__)
/* arm64-7f ("Apple Silicon/AspireSMC.prefPane"): arm64 has no objc_msgSend_stret - an NSRect (four doubles) comes back in
   d0-d3 through plain objc_msgSend, so every objc_msgSend_stret of this file is bound to _objc_msgSend there */
extern void objc_msgSend_stret(void) __asm("_objc_msgSend");
#endif
extern void objc_msgSend_stret(void);            /* methods that return an NSRect (frame) */
#ifndef UI_NATIVE_H
enum { UI_REGULAR, UI_SMALL, UI_MINI, UI_LABEL, UI_BOLD_SMALL, UI_BOLD };
static id uiFont(int role) {                       /* regular 13, small 11, mini 9, label 10, bold small 11, bold 13 */
	id F = C("NSFont");
	CGFloat sz = role == UI_REGULAR || role == UI_BOLD ? (CGFloat)mGetDouble(F, "systemFontSize") :
		role == UI_LABEL ? (CGFloat)mGetDouble(F, "labelFontSize") :
		role == UI_MINI ? (CGFloat)((double (*)(id, SEL, long))MSG_FP)(F, S("systemFontSizeForControlSize:"), 2L) :
		(CGFloat)mGetDouble(F, "smallSystemFontSize");
	if (sz <= 0)
		sz = role == UI_REGULAR || role == UI_BOLD ? 13 : role == UI_LABEL ? 10 : role == UI_MINI ? 9 : 11;
	return mFloat(F, role == UI_BOLD_SMALL || role == UI_BOLD ? "boldSystemFontOfSize:" : role == UI_LABEL ? "labelFontOfSize:" :
		"systemFontOfSize:", sz);
}
static id uiTextColor(void) { return m0(C("NSColor"), "controlTextColor"); }
static id rowLbl(id ctl, id lbl) {                 /* shots7f P24: returns ctl */
	if (ctl && lbl) {
		ui7iRowLbl(ctl, lbl);
		gRowL[gRowLAt].ctl = ctl;
		gRowL[gRowLAt].lbl = lbl;
		gRowL[gRowLAt].keep = gRowLKeep;           /* shots7f E: the settings sheet's rows outlive a rebuild */
		gRowLAt = (gRowLAt + 1) % ROWL_MAX;
		if (gRowLN < ROWL_MAX)
			gRowLN++;
	}
	return ctl;
}
static void rowLblBool(id o, const char *s, BOOL b) {
	if (!o || strcmp(s, "setEnabled:"))
		return;
	for (int i = 0; i < gRowLN; i++)
		if (gRowL[i].ctl == o)
			((void (*)(id, SEL, id))objc_msgSend)(gRowL[i].lbl, S("setTextColor:"),
				b ? uiTextColor() : m0(C("NSColor"), "disabledControlTextColor"));
}
static id uiSecondaryColor(void) {                 /* secondaryLabelColor from 10.10, disabledControlTextColor before */
	id c = C("NSColor");
	return m0(c, responds(c, "secondaryLabelColor") ? "secondaryLabelColor" : "disabledControlTextColor");
}
static NSRect uiFrame(id v) { return ((NSRect (*)(id, SEL))objc_msgSend_stret)(v, S("frame")); }
static CGFloat uiFit(id ctl) {                     /* sizeToFit; origin and height kept; the fitted width (place the next from it) */
	NSRect r = uiFrame(ctl);
	m0(ctl, "sizeToFit");
	CGFloat w = uiFrame(ctl).size.width;
	w = (CGFloat)(int)(w + 0.99);
	r.size.width = w;
	mRect(ctl, "setFrame:", r);
	return w;
}
#else
static NSRect uiFrame(id v) { return ((NSRect (*)(id, SEL))objc_msgSend_stret)(v, S("frame")); }
#endif
/* ctl7f: the shared ui_native.h (renamed where the pane has its own) and ui_controls.h */
#define uiFont ui_nFont
#define uiTextColor ui_nTextColor
#define uiSecondaryColor ui_nSecondaryColor
#define uiFit ui_nFit
#define UI_REGULAR UI_N_REGULAR
#define UI_SMALL UI_N_SMALL
#define UI_MINI UI_N_MINI
#define UI_LABEL UI_N_LABEL
#include "../common/ui_native.h"
#include "ui_controls.h"
#include "../common/ui_tahoe.h"                 /* acer-tahoe2: Tahoe geometry, all runtime-gated */
#define UI_AVAIL_GET() mon_pref_get_int("PaneShowUnavailable", 0, 1, 0)
#define UI_AVAIL_SET(v) mon_pref_set_int("PaneShowUnavailable", (v))
#include "../common/ui_anim.h"                 /* ui7i: transitions, unavailable options, rows that close up */
/* perm7h: the shared Permissions window (Tools > Permissions..., and by itself once per opening when a needed switch is
   off) */
static int liveDarwin(void);
#define PW_HOST PW_PANE
#define PW_DARWIN() liveDarwin()
#define PW_THIS(l) thisName(l)
#include "../common/perm_win.h"
#include "../common/nvweb.h"                   /* nvweb: the NVIDIA Web Driver switch */
static void permWin(id self, SEL _cmd, id sender) { pw_open(0); }
#undef uiFont
#undef uiTextColor
#undef uiSecondaryColor
#undef uiFit
#undef UI_REGULAR
#undef UI_SMALL
#undef UI_MINI
#undef UI_LABEL
/* sized to its text but never narrower than laid out (columns keep their edges); keep: 1 the right edge stays,
   2 the centre stays, 0 the left edge */
static CGFloat fitAtLeast(id c, int keep) {
	NSRect r = uiFrame(c);
	CGFloat w = uiFit(c);
	if (w < r.size.width)
		w = r.size.width;
	if (keep == 1)
		r.origin.x += r.size.width - w;
	else if (keep == 2)
		r.origin.x += (r.size.width - w) / 2;
	r.size.width = w;
	mRect(c, "setFrame:", r);
	return w;
}
static void setStr(id o, const char *sel, const char *s);
/* a reading that is wider than its field drops its last details (" (note)", " · part", ", part") instead of being cut
   mid-word with an ellipsis; the whole text is in the field's tool tip */
static void fitText(id f, const char *text) {
	char b[480];
	snprintf(b, sizeof(b), "%s", text ? text : "");
	setStr(f, "setStringValue:", b);
	CGFloat w = f ? uiFrame(f).size.width : 0;
	for (int k = 0; k < 12 && w > 0 && b[0]; k++) {
		NSSize cs = ((NSSize (*)(id, SEL))objc_msgSend)(m0(f, "cell"), S("cellSize"));
		if (cs.width <= w)
			break;
		size_t n = strlen(b);
		char *cut = 0, *q;
		if (b[n - 1] == ')')                       /* a trailing " (note)" goes first */
			for (q = b; (q = strstr(q, " (")) != 0; q++)
				cut = q;
		if (!cut) {                                /* else the last " · part" or ", part", whichever is last */
			for (q = b; (q = strstr(q, MID)) != 0; q++)
				cut = q;
			for (q = b; (q = strstr(q, ", ")) != 0; q++)
				if (!cut || q > cut) cut = q;
		}
		if (!cut || cut == b)
			break;
		*cut = 0;
		setStr(f, "setStringValue:", b);
	}
}

/* layout (points). The main view and every tab's content view are flipped: y runs down from the top. */
#define PANE_W 668
#define PANE_H 607                              /* missed-1: 612 -> 607, fits 1366x768 with an 80 pt Dock */
#define HEAD_H 116                              /* icon 96, name, hardware / OS / EFI / status lines */
#define TAB_X  12
#define TAB_W  (PANE_W - 2 * TAB_X)
#define TAB_H  (PANE_H - HEAD_H - 33)            /* missed-1: tabs as tall as before (strip under them 38 -> 33) */
#define CONT_W 620                              /* what the columns need inside a tab */
#define CONT_H (TAB_H - 48)
#define COL_W  276                              /* 1.9: cards (rounded panels) around every section */
#define COL_L  20
#define COL_R  (COL_L + COL_W + 28)
#define ROW    21
#define CARD_PAD 8
#define LAB_W  122
#define EFI_INSTALLER "/Library/Application Support/Acer5920G/EFI-Installer/install-efi.command"
#define USB_MAKER "/Library/Application Support/Acer5920G/EFI-Installer/make-installer-usb.command"
#define USB_APP "/Library/Application Support/Acer5920G/EFI-Installer/USB Installer Maker.app"
#define EFI_APP "/Library/Application Support/Acer5920G/EFI-Installer/Install Acer EFI.app"     /* 2.7: the window installer */
#define LOGS_APP "/Library/Application Support/Acer5920G/EFI-Installer/Collect Logs.app"   /* 9 Dec 2026: the window log collector */
#define LOGS_PREFS "org.acer5920g.collectlogs"     /* its preferences: Kind (0 - 5, kLogKind's order) */

/* value fields */
enum { V_CORE0, V_CORE1, V_TURBO, V_MULT, V_VOLT, V_THROT, V_PLIMIT, V_CPUT, V_MEMUSED, V_MEM1, V_MEM2, V_SWAP,
	V_GPULOAD, V_VRAM, V_GPUT, V_GPUCLK, V_T_CORES, V_T_PROX, V_T_GPU, V_T_MISC,
	V_FAN, V_FANEC, V_FANWIN, V_BATCHG, V_BATSTATE, V_BATHEALTH, V_BATCAP, V_BATPOW, V_BATTEMP, V_BATPACK,
	V_PSRC, V_LID, V_WAKE, V_WAKES, V_SSD, V_BLVL,
	V_L_POWER, V_L_CHARGE, V_L_DISK, V_L_BT,
	V_S_MODEL, V_S_CPU, V_S_SIG, V_S_MICRO, V_S_BUS, V_S_MEM, V_S_GPU, V_S_OS, V_S_KERNEL, V_S_BOOTARGS, V_S_OC, V_S_CFG, V_S_SMC,
	V_S_UP, V_S_LOAD, V_S_DISK, V_S_ECT, V_S_ECFLAGS, V_S_ECMISC, V_S_GATES, V_ST_SPACE,
	V_F_TIER, V_F_VENDOR, V_F_VER, V_F_DATE, V_F_MODEL, V_F_OC, V_F_CFG, V_F_SMC, V_F_ARGS,
	V_F_OEM, V_F_PROD, V_F_BOARD, V_F_PROFILE, V_GUARD, V_S_BOARD, V_S_CORES, V_MEMCOMP, V_LANC, V_COUNT };   /* 1529y: V_S_CORES */   /* 2.9.6: the PC's own names */   /* 2.9: BIOS & Firmware */
enum { B_CORE0, B_CORE1, B_MEM, B_GPU, B_VRAM, B_FAN, B_BAT, B_DISK, B_STDISK, B_COUNT };
enum { G_CPU, G_GPU, G_TEMP, G_NET0, G_NET1, G_FAN, G_BAT, G_CORES, G_CLK, G_EC, G_INPUT, G_COUNT };   /* graphs7b */
#define G_SAMPLES 73                            /* 4 points each across a column: about two and a half minutes */
#define NET_SLOTS 2
enum { N_STATUS, N_IP, N_MAC, N_RX, N_TX, N_TOTAL, N_ROWS };
/* 2.7: the state dots, one per section header (a view has the ones its sections have) */
enum { D_CPU, D_MEM, D_GPU, D_TEMP, D_FAN, D_BAT, D_DISP, D_PWR, D_NET0, D_NET1, D_RADIO, D_BTW, D_OUT, D_IN, D_VH,
	D_LIGHTS, D_HWLIGHTS, D_KEYS, D_OSD, D_HW, D_SOFT, D_ACT, D_ECS, D_TOOLS, D_BOOT, D_SD, D_ODD, D_SND, D_TB, D_COUNT };
enum { DOT_NONE, DOT_GREEN, DOT_AMBER, DOT_RED };
/* 26 Nov (on request): what a section header says beside its title in Debug view */
enum { SD_CPU, SD_MEM, SD_GPU, SD_BAT, SD_OUT, SD_HW, SD_FW, SD_COUNT };
/* 2.7: Storage tab rows */
enum { ST_BOOT_DISK, ST_BOOT_KIND, ST_BOOT_VOL, ST_BOOT_FREE, ST_SD_READER, ST_SD_CARD, ST_SD_VOL, ST_SD_DRIVER, ST_SD_DEV,
	ST_ODD_DRIVE, ST_ODD_DISC, ST_TB_NAME, ST_TB_STATE, ST_TB_DEV, ST_TB_DRV, ST_TB_IDS, ST_BOOT_DEV, ST_ROWS };   /* shots7f: ST_BOOT_DEV */

#define VH_PITCH (gU->vhPitch > 0 ? gU->vhPitch : 22)   /* UI round 7 */
#define VH_ROWS 11                              /* VoodooHDA mixer sliders shown (6 left, 5 right) */
/* every control / value field a view has; one set per view (0 full, 1 simple), gU = the visible one */
typedef struct {
	id brightPart[3], brightWhy;                  /* bri7e: small sun, slider, large sun; the line shown in their place */
	id value[V_COUNT], bar[B_COUNT], popup, radioState[2], toggle[2], restart[2], bright, ledPopup, pinPopup, ledStatus,
		btWake, netTitle[NET_SLOTS], netV[NET_SLOTS][N_ROWS], netBox[NET_SLOTS], osd;
	id aDev[2], aSrc[2], aVol[2], aVolTxt[2], aBal, aMute[2], aRate[2], aThru, aDriver,
		vhChan, vhName[VH_ROWS], vhSl[VH_ROWS], vhTxt[VH_ROWS], vhNoise, vhNoiseTxt, vhBase, vhBaseTxt, vhVec, vhSt, vhNote,
		vhFixed[5], subOn, subTrim, subTxt, vhBox, vhCardR, vhCardL;   /* vhCardR: the right card, sized to its rows (review 2) */
	id pStrHead, pStrLo, pStrHi;                  /* adaptive7b: the Adaptive Audio row's title and end labels */
	id pName, pModel, pLink, pStr, pStrTxt, pCA, pPause, pRoute, pOne, pAdapt, pTone, pToneTxt, pQual, pLow, pFullVol, pChgLim;
	id pModeB[4];                                  /* podslook7b: Noise Control, the four mode buttons (kSegMode order) */
	id sndPage;                                    /* UI round 7: Sound's Output & Input page (beside the AirPods pages) */
	int sysL;                                      /* UI round 7: System's Lights page / segment */
	id podsSeg, podsPage, pConn, pNotices, pRename, pRenameBtn, pStem, pPress, pHold, pSwipeLen, pEarDet, pSleep;   /* 2.9.8 */
	id pLinkBtn, pVolLim, pCard, pKeepMic, pStemAct[3];   /* 2.9.8, second round */
	id pWake;                                      /* 3.3 */
	id pBud, pHand;                                /* 1529y: PodsBudOut */
	id pBar[3], pBarName[3], pAutoP;
	id pModeSeg, pCyc[4], pVol, pVolTxt;   /* pods7j: Tahoe's Listening Mode, cycle, volume */
	int pSegMode[4], pSegN, pAdShown;              /* pods7j: segment -> PodsState mode; the Adaptive row is shown */   /* 1529s: the rebuilt AirPods tab */
	id pMicP;                                       /* 1529u: the microphone pop-up (was the pMicR radios) */
	id dot[D_COUNT], dotWord[D_COUNT];          /* 2.7 */
	id st[ST_ROWS], stBar, sdOpen, sdEject, lastCmd[2];
	id iconPop;                                    /* 2.8: the menu bar icon */
	id coolPop;                                    /* 2.9.3: cool mode (SMC5920G 1.5.19) */
	id sysSeg, sysPage[4], oddBox;                 /* oddBox: the optical drive card, hidden without a drive */
	id sdBox, sdNote, tbBox, tbTitle, tbDevL;      /* ports7b: the reader and Thunderbolt cards, shown where they are */
	CGFloat tbY[2], tbH; int tbAt, sdNoteK;       /* ports7b: tbBox's top without / with the optical drive card */
	id sysSeg_unused;                         /* 2.9.6: System tab pages (Hardware & Software, Firmware & BIOS, Lights) */
	id powSeg, powPage[3];   /* ui7m-b: [2] the ThinkSMC / EnvySMC fan and posture page */                         /* UI round 7: Power & Cooling's pages (with LaptopSMC) */
	id lapPerf, lapChg, lapKbd, lapChk[6], lapV[8];   /* 26 Nov: the laptop tab (LaptopSMC) */
	id lapPol, lapTab, hxAuto, hxSl, hxV[21], hxCare, hxCareT; char hxSn[10][28]; int hxAny;   /* hpx7g: LaptopSMC 1.2.0 (hxV: HX_*) */
	id side[SD_COUNT];                             /* 26 Nov: Debug view header side text */
	CGFloat sideEnd[SD_COUNT];                     /* UI round 7: where a side text may run to (the status word's right edge) */
	id lightView[12]; int nLightView;              /* 1529y: Simple view's Lights section, hidden when no light can be switched */
	id lightLbl[1], lightNone, lightCard;          /* 26 Nov: Lights row (1529y: the WiFi light only), the "none" note, its card */
	CGFloat lightX, lightY0, lightTop, vhTopR, vhEndR, vhEndL;   /* shots7f P18: vhEndL, the left card's first mixer row */
	CGFloat vhPitch;                               /* UI round 7: the mixer's row pitch (0 = 22) */
	int lightSig;
} PaneUI;
static PaneUI gUIs[3], *gU = &gUIs[0];         /* 0 full, 1 simple, 2 debug */
#define DBG (gU == &gUIs[2])
#define gValue gU->value
#define gBar gU->bar
#define gPopup gU->popup
#define gRadioState gU->radioState
#define gToggle gU->toggle
#define gRestart gU->restart
#define gBright gU->bright
#define gLedPopup gU->ledPopup
#define gPinPopup gU->pinPopup
#define gLedStatus gU->ledStatus
#define gBtWake gU->btWake
#define gNetTitle gU->netTitle
#define gNetV gU->netV
#define gNetBox gU->netBox
#define gOsd gU->osd
#define gIconPop gU->iconPop
static id gNote, gTimer, gSelf, gHwLine, gOsLine, gEfiLine, gStatLine, gNameLine, gMain, gCont[3], gModePopup;
static int gMode;
#define NTABS 7                                 /* 2.9.6: Lights and Firmware are pages of System */
static char gLiveName[40] = "This Laptop";       /* shots7f P14: thisName(0) of the machine itself (Preview's first item) */
static id gLayoutPopup, gLayoutLabel, gShield;   /* 2.9 Preview Layout (Debug view); 26 Nov: Preview */
static int gPreview;                             /* 26 Nov: the previewed machine (kPvMach), 0 = this one */
static int gCoolTip;
static id gGV[3][G_COUNT];                       /* a graph view per view; the samples (gG) are shared */
static uint32_t gValHash[3][V_COUNT];            /* text each value field shows now: set (and its tool tip) only on change */
static id gNameL[3][V_COUNT];                    /* the row's name label, for its tool tip */
static CGFloat gHdrX;
static AudState gA;
static double gPodsHold;                         /* an AirPods control is the user's until then (the answer takes a moment) */
static int gStrWant = -1;                         /* adaptive7b: the Adaptive level just sent, shown until they report it */
static double gStrWantAt;
static VhState gVh;
static int gVhCh, gVhMap[VH_ROWS];
static double gAudHold;                          /* a sound slider is the user's until then */
static char gSig[7][420];                        /* what each sound pop-up lists now (rebuilt only when it changes) */
/* graphs7b: samples are ints; full[s] 0 = a 0-100 value, > 0 = the value at the top, < 0 = scaled to the highest sample
   shown (at least -full). 11 graphs x 2 x 73 ints = 6.4 KB. */
static struct { id view; CGFloat w, h; int n; int v[2][G_SAMPLES]; int style[2]; CGFloat rgb[2][3]; int full[2]; } gG[G_COUNT];
/* graphs7b: Keyboard & Trackpad > Try It: what was done on its trackpad drawing (its own events only) */
static int gInEv, gInKeyN, gInBtn, gInScrX, gInScrY, gInNat = -1, gInHasPt;
static NSPoint gInPt;
static MonReadings gR;
static MonSysInfo gSys;
/* lapname9 (on request): the one laptop of
   a profile that several share ("Acer Aspire 8730 / 8730G / 8730ZG"). The number: the firmware's own product name, or
   the only one there is. The letters: the firmware's; it often leaves them out, so else what they stand for: G its own graphics
   chip, Z a Pentium or Celeron. The shared name stays when the number can't be told. */
static const char *lapExact(void) {
	static char out[96];
	const char *all = mon_lap_name(gSys.lap), *p, *q;
	char num[8][5], t[12], let[4] = "";
	int nn = 0, k, pick = -1, acer = mon_lap_is_acer(gSys.lap);
	if (!strstr(all, " / "))
		return all;
	size_t pre = 0;
	while (all[pre] && (all[pre] < '0' || all[pre] > '9'))
		pre++;
	for (p = all + pre; *p; p++) {                 /* the different numbers in it */
		for (k = 0; k < 4 && p[k] >= '0' && p[k] <= '9'; k++) ;
		if (k < 4)
			continue;
		for (k = 0; k < nn && strncmp(num[k], p, 4); k++) ;
		if (k == nn && nn < 8) {
			memcpy(num[nn], p, 4);
			num[nn++][4] = 0;
		}
		p += 3;
	}
	for (k = 0; k < nn && pick < 0; k++)
		if ((q = strstr(gSys.oem_product, num[k])) && (q == gSys.oem_product || q[-1] < '0' || q[-1] > '9') && (q[4] < '0' || q[4] > '9')) {
			pick = k;
			for (int i = 0; acer && i < 2 && (q[4 + i] == 'G' || q[4 + i] == 'Z'); i++) {
				let[i] = q[4 + i];
				let[i + 1] = 0;
			}
		}
	if (pick < 0 && nn == 1)
		pick = 0;
	if (pick < 0)
		return all;
	if (acer && !let[0]) {
		const char *g = gSys.gpu;
		if (!g[0])
			return all;                            /* the graphics chip isn't known (yet) */
		int own = strstr(g, "GeForce") || strstr(g, "Quadro") || strstr(g, "NVIDIA") || strstr(g, "Radeon") || strstr(g, "FireGL") || strstr(g, "ATI ");
		int z = strstr(gSys.cpu, "Pentium") || strstr(gSys.cpu, "Celeron");
		snprintf(let, sizeof(let), "%s%s", z ? "Z" : "", own ? "G" : "");
		snprintf(t, sizeof(t), "%s%s", num[pick], let);
		if (z && !strchr(all, '(') && !(strstr(all, t) && strstr(all, t)[strlen(t)] != 'G'))
			snprintf(let, sizeof(let), "%s", own ? "G" : "");      /* no such model: a processor changed later */
	}
	snprintf(out, sizeof(out), "%.*s%s%s", (int)pre, all, num[pick], let);
	return out;
}
static MonStats gX;
static int gBrightSent = -1;
static double gBrightHold;                       /* the slider is the user's until then (dragging, ACPIBacklight's fade) */

/* ---- 26 Nov: Preview (Debug view) ----
   Owner: "I want everything to have dummy data not related to the actual running machine so I can get a real gauge of
   the prefpane without actually taking it to every single laptop EVERY update ... include specific maker, model,
   config, OS, scenario etc etc to the debug preview and make it more of a button with a modal at the bottom of the
   drop down". A preview swaps in a made-up machine: its identity (gSys), readings, statistics, storage, laptop driver,
   sound, AirPods, header icon and its own set of tabs; every view is built again for it. It stays on through Full,
   Simple and Debug view and every tab until "This Laptop" is picked again in Debug view. Read-only: the shield lies
   over the controls, but lets the page switches (segmented controls) through.
   The XPS 15 9550 and the Latitude E6230 run their own panes (XPSSMC, LegacySMC): their previews have those panes'
   tabs and header picture; the pages this pane shares with them are drawn by this pane, the others (SD Card,
   Thunderbolt, Keyboard & BIOS, Wireless & SD) from fixed sample rows that follow those panes' layout. */
enum { PVK_OVERVIEW, PVK_POWER, PVK_SOUND, PVK_PODS, PVK_NET, PVK_STORAGE, PVK_SYSTEM, PVK_LAPTOP, PVK_MOCK };
typedef struct { const char *label; int kind; } PvTab;
typedef struct {
	const char *menu, *name, *drv, *lap, *model, *cpu, *gpu, *cpusig, *oemV, *oemP, *oemB, *fwV, *fwVer, *fwDate, *kind;
	const char *icon, *iconExt, *smcText, *sdName, *disk, *oddName, *batMaker, *batName, *mac, *what, *tbName;
	int tier, os, threads, memGB, vramMB, l2KB, fsb, mhz, bus, tjmax, battery, batDesign, fanMax, dgpu, odd, sd, ssd, eth,
		diskGB, tabPt, l3KB;                       /* shots7f P49: l3KB */
	PvTab tab[8];
} PvMachine;
enum { PVOS_104, PVOS_105, PVOS_106, PVOS_107, PVOS_108, PVOS_109, PVOS_1010, PVOS_1011, PVOS_1012, PVOS_1013, PVOS_1014,
	PVOS_1015, PVOS_11, PVOS_12, PVOS_13, PVOS_14, PVOS_15, PVOS_26, PVOS_COUNT };
static const struct { const char *name, *ver, *build, *kernel; int darwin; } kPvOs[PVOS_COUNT] = {
	{"Mac OS X 10.4.11 Tiger", "10.4.11", "8S2167", "Darwin 8.11.1 i386", 8},
	{"Mac OS X 10.5.8 Leopard", "10.5.8", "9L31a", "Darwin 9.8.0 i386", 9},
	{"Mac OS X 10.6.8 Snow Leopard", "10.6.8", "10K549", "Darwin 10.8.0 x86_64", 10},
	{"Mac OS X 10.7.5 Lion", "10.7.5", "11G63", "Darwin 11.4.2 x86_64", 11},
	{"OS X 10.8.5 Mountain Lion", "10.8.5", "12F45", "Darwin 12.5.0 x86_64", 12},
	{"OS X 10.9.5 Mavericks", "10.9.5", "13F34", "Darwin 13.4.0 x86_64", 13},
	{"OS X 10.10.5 Yosemite", "10.10.5", "14F27", "Darwin 14.5.0 x86_64", 14},
	{"OS X 10.11.6 El Capitan", "10.11.6", "15G31", "Darwin 15.6.0 x86_64", 15},
	{"macOS 10.12.6 Sierra", "10.12.6", "16G29", "Darwin 16.7.0 x86_64", 16},
	{"macOS 10.13.6 High Sierra", "10.13.6", "17G65", "Darwin 17.7.0 x86_64", 17},
	{"macOS 10.14.6 Mojave", "10.14.6", "18G84", "Darwin 18.7.0 x86_64", 18},
	{"macOS 10.15.7 Catalina", "10.15.7", "19H2", "Darwin 19.6.0 x86_64", 19},
	{"macOS 11.7 Big Sur", "11.7.11", "20G1443", "Darwin 20.6.0 x86_64", 20},   /* ui7j: the E6230's own sw_vers */
	{"macOS 12.7 Monterey", "12.7.6", "21H1320", "Darwin 21.6.0 x86_64", 21},
	{"macOS 13.7 Ventura", "13.7", "22H123", "Darwin 22.6.0 x86_64", 22},
	{"macOS 14.7 Sonoma", "14.7", "23H124", "Darwin 23.6.0 x86_64", 23},
	{"macOS 15.1 Sequoia", "15.1", "24B83", "Darwin 24.1.0 x86_64", 24},
	{"macOS 26.1 Tahoe", "26.1", "25B78", "Darwin 25.1.0 x86_64", 25},
};
/* EFI config: drv 0 = the laptop's own driver is not loaded (config-nosensors) */
static const struct { const char *name, *cfg, *args; int drv, cool; } kPvCfg[] = {
	{"Main config", "main", "", 1, 0},
	{"Debug (verbose start)", "config-debug", "-v debug=0x100", 1, 0},
	{"Cool mode", "config-cool", "smc5920g-cool=88", 1, 88},
	{"No sensors (driver off)", "config-nosensors", "", 0, 0},
	{"Safe boot", "main", "-x", 1, 0},
	/* 1529v: the "Media keys test" config no longer ships (no test configs) */
};
#define PV_NCFG ((int)(sizeof(kPvCfg) / sizeof(kPvCfg[0])))
enum { SC_NORMAL, SC_BUSY, SC_IDLE, SC_BATTERY, SC_LOWBAT, SC_CHARGING, SC_RADIOS, SC_LIGHTS, SC_COUNT };
static const char *const kPvScen[SC_COUNT] = {"Normal use, on the adapter", "Busy and hot (slowing itself)", "Idle and cool",
	"On battery", "Low battery (8 %)", "Charging", "Radios off", "Lights off"};
#define PVM_STD {{0, 0}}                       /* this pane's own tabs (and the laptop tab with LaptopSMC) */
static const PvMachine kPvMach[] = {
	{.menu = "This Laptop"},
	{.menu = "Acer Aspire 5920G", .name = "Acer Aspire 5920G", .drv = "AspireSMC", .lap = "a5920g", .model = "MacBookPro4,1",
		.cpu = "Core 2 Duo T9300", .gpu = "GeForce 8600M GT", .cpusig = "family 6 model 23 stepping 6, microcode 0x60f",
		.oemV = "Acer, inc.", .oemP = "Aspire 5920G", .oemB = "Chapala", .fwV = "Phoenix Technologies LTD", .fwVer = "v1.3813",
		.fwDate = "06/18/2008", .sdName = "Ricoh R5C822", .disk = "OWC Mercury Electra 6G SSD", .oddName = "HL-DT-ST BD-RE GGW-H20N",
		.batMaker = "SANYO", .batName = "AS07B41", .mac = "00:1e:68", .tier = MON_TIER_ASPIRE, .os = PVOS_106, .threads = 2,
		.memGB = 4, .vramMB = 256, .l2KB = 6144, .fsb = 800, .mhz = 2500, .bus = 200, .tjmax = 105, .battery = 1,
		.batDesign = 4800, .fanMax = 4500, .dgpu = 1, .odd = 1, .sd = 1, .ssd = 1, .eth = 1, .diskGB = 240, .tab = PVM_STD,
		.what = "AspireSMC with SMC5920G: every temperature, the fan and its floor, both radios, the lights, the key map."},
	{.menu = "Acer Aspire 5930G", .name = "Acer Aspire 5930 / 5930G", .drv = "LegacySMC", .lap = "a5930g", .model = "MacBookPro5,1",
		.cpu = "Core 2 Duo P8400", .gpu = "GeForce 9600M GT", .cpusig = "family 6 model 23 stepping 6, microcode 0x60f",
		.oemV = "Acer", .oemP = "Aspire 5930", .oemB = "Wistron JAL90", .fwV = "Phoenix Technologies LTD", .fwVer = "v1.3304",
		.fwDate = "09/23/2008", .sdName = "Ricoh R5C833", .disk = "Samsung SSD 850 EVO 250GB", .oddName = "TSSTcorp DVD+-RW TS-L633A",
		.batMaker = "SANYO", .batName = "AS07B31", .mac = "00:23:5a", .tier = MON_TIER_LEGACY, .os = PVOS_1011, .threads = 2,
		.memGB = 4, .vramMB = 512, .l2KB = 3072, .fsb = 1066, .mhz = 2260, .bus = 266, .tjmax = 105, .battery = 1,
		.batDesign = 4400, .dgpu = 1, .odd = 1, .sd = 1, .ssd = 1, .eth = 1, .diskGB = 250, .tab = PVM_STD,
		.what = "An Acer this pane knows but SMC5920G does not: VirtualSMC sensors and the battery, no fan or radio controls."},
	{.menu = "Dell Inspiron 1525", .name = "Dell Inspiron 1525 / 1526", .drv = "LegacySMC", .lap = "i1525", .model = "MacBook4,1",
		.cpu = "Core 2 Duo T5800", .gpu = "GMA X3100", .cpusig = "family 6 model 15 stepping 13, microcode 0xa4",
		.oemV = "Dell Inc.", .oemP = "Inspiron 1525", .oemB = "0U990C", .fwV = "Dell Inc.", .fwVer = "A17", .fwDate = "04/30/2009",
		.sdName = "Ricoh R5C833", .disk = "Crucial MX500 500GB", .oddName = "TSSTcorp DVD+-RW TS-L632D", .batMaker = "SONY",
		.batName = "DELL GW2408", .mac = "00:21:70", .tier = MON_TIER_LEGACY, .os = PVOS_107, .threads = 2, .memGB = 4,
		.vramMB = 144, .l2KB = 2048, .fsb = 800, .mhz = 2000, .bus = 200, .tjmax = 100, .battery = 1, .batDesign = 4800,
		.odd = 1, .sd = 1, .ssd = 1, .eth = 1, .diskGB = 500, .tab = PVM_STD,
		.what = "Dell Inspiron 1525: VirtualSMC sensors, the battery and the sound card; no laptop driver controls."},
	{.menu = "HP EliteBook 840 G3", .name = "HP EliteBook 840 G3", .drv = "EnvySMC", .lap = "hp-elitebook-840-g3",
		.model = "MacBookPro13,1", .cpu = "Core i5-6300U", .gpu = "HD Graphics 520", .cpusig = "family 6 model 78 stepping 3, microcode 0xf0",
		.oemV = "HP", .oemP = "HP EliteBook 840 G3", .oemB = "8079", .fwV = "HP", .fwVer = "N75 Ver. 01.60", .fwDate = "09/04/2023",
		.kind = "HP", .sdName = "Realtek RTS522A", .disk = "SAMSUNG MZ7LN256HCHP", .batMaker = "Hewlett-Packard",
		.batName = "Primary", .mac = "9c:b6:d0", .tier = MON_TIER_LAPTOP, .os = PVOS_13, .threads = 4, .memGB = 16,
		.vramMB = 1536, .l2KB = 512, .l3KB = 3072, .mhz = 2400, .bus = 100, .tjmax = 100, .battery = 1, .batDesign = 3900, .fanMax = 5200,
		.sd = 1, .ssd = 1, .eth = 1, .diskGB = 256, .tab = PVM_STD,
		.what = "EnvySMC: the HP thermal profile, mic mute and the HP information key; VirtualSMC sensors."},
	{.menu = "Lenovo ThinkPad T440p", .name = "Lenovo ThinkPad T440p", .drv = "ThinkSMC", .lap = "lenovo-thinkpad-t440p",
		.model = "MacBookPro11,1", .cpu = "Core i7-4710MQ", .gpu = "HD Graphics 4600", .cpusig = "family 6 model 60 stepping 3, microcode 0x28",
		.oemV = "LENOVO", .oemP = "20AWS0KL00", .oemB = "20AWS0KL00", .fwV = "LENOVO", .fwVer = "GLETA3WW (2.57 )",
		.fwDate = "02/20/2023", .kind = "ThinkPad", .sdName = "Realtek RTS5227", .disk = "Samsung SSD 860 EVO 500GB",
		.oddName = "HL-DT-ST DVDRAM GUB0N", .batMaker = "SANYO", .batName = "45N1145", .mac = "28:d2:44", .tier = MON_TIER_LAPTOP,
		.os = PVOS_1015, .threads = 8, .memGB = 16, .vramMB = 1536, .l2KB = 1024, .l3KB = 6144, .mhz = 2500, .bus = 100, .tjmax = 100,
		.battery = 1, .batDesign = 5600, .fanMax = 4800, .odd = 1, .sd = 1, .ssd = 1, .eth = 1, .diskGB = 500, .tab = PVM_STD,
		.what = "ThinkSMC: performance mode, charge limits, keyboard light, mic mute and the ThinkVantage key."},
	{.menu = "Lenovo IdeaPad 330", .name = "Lenovo IdeaPad 330-15ICH", .drv = "IdeaSMC", .lap = "lenovo-ideapad-330-15ich",
		.model = "MacBookPro15,2", .cpu = "Core i5-8300H", .gpu = "UHD Graphics 630", .cpusig = "family 6 model 158 stepping 10, microcode 0xf4",
		.oemV = "LENOVO", .oemP = "81FK", .oemB = "LNVNB161216", .fwV = "LENOVO", .fwVer = "8TCN54WW", .fwDate = "06/10/2021",
		.kind = "IdeaPad", .sdName = "Realtek RTS5229", .disk = "WDC PC SN520 SDAPNUW-256G", .batMaker = "SMP", .batName = "L17M2PF1",
		.mac = "8c:16:45", .tier = MON_TIER_LAPTOP, .os = PVOS_1015, .threads = 8, .memGB = 8, .vramMB = 1536, .l2KB = 1024, .l3KB = 8192,
		.mhz = 2300, .bus = 100, .tjmax = 100, .battery = 1, .batDesign = 3900, .fanMax = 4400, .sd = 1, .ssd = 1, .eth = 1,
		.diskGB = 256, .tab = PVM_STD,
		.what = "IdeaSMC: performance mode, battery conservation, rapid charge, Fn lock and the Novo button."},
	{.menu = "Dell XPS 15 9550", .name = "Dell XPS 15 9550", .drv = "XPSSMC", .lap = "dell-xps-15-9550", .model = "MacBookPro13,3",
		.cpu = "Core i7-6700HQ", .gpu = "GeForce GTX 960M + HD Graphics 530", .cpusig = "family 6 model 94 stepping 3, microcode 0xf0",
		.oemV = "Dell Inc.", .oemP = "XPS 15 9550", .oemB = "0N7TVV", .fwV = "Dell Inc.", .fwVer = "1.18.0", .fwDate = "05/13/2022",
		.icon = "Preview-XPS9550", .iconExt = "png", .smcText = "XPSSMC 1.4.8", .sdName = "Realtek RTS525A", .disk = "Samsung SSD 970 EVO Plus 1TB",
		.batMaker = "SMP", .batName = "DELL 5D91C", .mac = "9c:b6:d0", .tier = MON_TIER_LEGACY, .os = PVOS_15, .threads = 8,
		.memGB = 16, .vramMB = 1536, .l2KB = 1024, .l3KB = 6144, .mhz = 2600, .bus = 100, .tjmax = 100, .battery = 1, .batDesign = 7420,
		.fanMax = 5900, .dgpu = 1, .sd = 1, .ssd = 1, .diskGB = 1000, .tabPt = 12, .tbName = "Intel Alpine Ridge (DSL6340)",
		.tab = {{"Overview", PVK_OVERVIEW}, {"Power & Cooling", PVK_POWER}, {"Sound", PVK_SOUND}, {"SD Card", PVK_MOCK + 0},
			{"Thunderbolt", PVK_MOCK + 1}, {"Keyboard & BIOS", PVK_MOCK + 2}, {"System", PVK_SYSTEM}},
		.what = "The XPS 15 9550 has its own settings pane (XPSSMC). This preview copies its tabs and picture."},   /* shots7f P49 */
	{.menu = "Dell Latitude E6230", .name = "Dell Latitude E6230", .drv = "LegacySMC", .lap = "dell-latitude-e6230",
		.model = "MacBookPro11,1", .cpu = "Core i5-3340M", .gpu = "HD Graphics 4000", .cpusig = "family 6 model 58 stepping 9, microcode 0x21",
		.oemV = "Dell Inc.", .oemP = "Latitude E6230", .oemB = "0YW6YM", .fwV = "Dell Inc.", .fwVer = "A19", .fwDate = "12/22/2019",
		.icon = "Preview-E6230", .iconExt = "icns", .smcText = "LegacySMC 1.1", .sdName = "O2 Micro OZ600", .disk = "Crucial MX500 250GB",
		.batMaker = "SMP", .batName = "DELL KJ321", .mac = "90:b1:1c", .tier = MON_TIER_LEGACY, .os = PVOS_11, .threads = 4,
		.memGB = 8, .vramMB = 1024, .l2KB = 512, .l3KB = 3072, .mhz = 2700, .bus = 100, .tjmax = 105, .battery = 1, .batDesign = 5800,
		.fanMax = 4900,                            /* ui7j: HD Graphics 4000's own share, not the XPS's 1536 */ .sd = 1, .ssd = 1, .eth = 1, .diskGB = 250, .tabPt = 12,
		.tab = {{"Overview", PVK_OVERVIEW}, {"Power & Cooling", PVK_POWER}, {"Wireless & SD", PVK_MOCK + 3}, {"Sound", PVK_SOUND},
			{"Keyboard & BIOS", PVK_MOCK + 4}, {"System", PVK_SYSTEM}},
		.what = "The E6230 has its own settings pane (LegacySMC). This preview copies its tabs and picture."},   /* shots7f P49 */
	{.menu = "Generic PC (desktop)", .name = "PC", .drv = "LegacySMC", .lap = "", .model = "iMac19,1", .cpu = "Core i5-9600K",
		.gpu = "Radeon RX 580", .cpusig = "family 6 model 158 stepping 13, microcode 0xf8", .oemV = "Gigabyte Technology Co., Ltd.",
		.oemP = "Z390 AORUS PRO", .oemB = "Z390 AORUS PRO-CF", .fwV = "American Megatrends Inc.", .fwVer = "F12", .fwDate = "11/05/2021",
		.sdName = "", .disk = "Samsung SSD 970 EVO 500GB", .mac = "18:c0:4d", .tier = MON_TIER_LEGACY, .os = PVOS_14, .threads = 6,
		.memGB = 32, .vramMB = 8192, .l2KB = 1536, .l3KB = 9216, .mhz = 3700, .bus = 100, .tjmax = 100, .fanMax = 1400, .dgpu = 1, .ssd = 1,
		.eth = 1, .diskGB = 500, .tab = PVM_STD,
		.what = "A desktop with no laptop driver: VirtualSMC readings only, no battery; fan and radio controls greyed."},
	{.menu = "Real Mac (MacBook Pro 2008)", .name = "MacBook Pro (15-inch, Early 2008)", .drv = "MacintoshSMC", .lap = "",
		.model = "MacBookPro4,1", .cpu = "Core 2 Duo T9500", .gpu = "GeForce 8600M GT", .cpusig = "family 6 model 23 stepping 6, microcode 0x60f",
		.oemV = "Apple Inc.", .oemP = "MacBookPro4,1", .oemB = "Mac-F42C89C8", .fwV = "Apple Inc.", .fwVer = "MBP41.88Z.00C1.B03.0802271651",
		.fwDate = "02/27/2008", .disk = "APPLE SSD SM256C", .oddName = "MATSHITA DVD-R UJ-857E", .batMaker = "SMP",
		.batName = "bq20z451", .mac = "00:1f:5b", .tier = MON_TIER_VINTAGE, .os = PVOS_1011, .threads = 2, .memGB = 4,
		.vramMB = 512, .l2KB = 6144, .fsb = 800, .mhz = 2600, .bus = 200, .tjmax = 105, .battery = 1, .batDesign = 5400,
		.fanMax = 6000, .dgpu = 1, .odd = 1, .ssd = 1, .eth = 1, .diskGB = 256, .tab = PVM_STD,
		.what = "A real Mac: Apple\xE2\x80\x99s own SMC, sensors, fans and battery; nothing from the PC laptop drivers."},
	/* as7g: Apple silicon Macs (fanless Airs, a MacBook Pro with fans, desktops without a battery) */
	{.menu = "Real Mac (MacBook Air M1)", .name = "MacBook Air (M1, 2020)", .drv = "Apple SMC", .lap = "",
		.model = "MacBookAir10,1", .cpu = "Apple M1", .gpu = "Apple M1 (7-core GPU)", .cpusig = "", .oemV = "Apple Inc.",
		.oemP = "MacBookAir10,1", .oemB = "J313", .fwV = "Apple Inc.", .fwVer = "iBoot-13822.41.1", .fwDate = "",
		.disk = "APPLE SSD AP0256Q", .batMaker = "", .batName = "", .mac = "a4:fc:14", .tier = MON_TIER_VINTAGE,
		.os = PVOS_26, .threads = 8, .memGB = 8, .l2KB = 12288, .mhz = 3200, .battery = 1, .batDesign = 4382, .ssd = 1,
		.diskGB = 256, .tab = PVM_STD,
		.what = "A fanless MacBook Air on Apple silicon: no Cooling card, temperatures from its own sensors."},
	{.menu = "Real Mac (MacBook Air M2)", .name = "MacBook Air (M2, 2022)", .drv = "Apple SMC", .lap = "",
		.model = "Mac14,2", .cpu = "Apple M2", .gpu = "Apple M2 (8-core GPU)", .cpusig = "", .oemV = "Apple Inc.",
		.oemP = "Mac14,2", .oemB = "J413", .fwV = "Apple Inc.", .fwVer = "iBoot-13822.41.1", .fwDate = "",
		.disk = "APPLE SSD AP0256Z", .batMaker = "", .batName = "", .mac = "f0:2f:4b", .tier = MON_TIER_VINTAGE,
		.os = PVOS_26, .threads = 8, .memGB = 8, .l2KB = 16384, .mhz = 3490, .battery = 1, .batDesign = 4495, .ssd = 1,
		.diskGB = 256, .tab = PVM_STD,
		.what = "A fanless MacBook Air on Apple silicon: no Cooling card, temperatures from its own sensors."},
	{.menu = "Real Mac (MacBook Pro 14 M3)", .name = "MacBook Pro (14-inch, M3, Nov 2023)", .drv = "Apple SMC", .lap = "",
		.model = "Mac15,3", .cpu = "Apple M3", .gpu = "Apple M3 (10-core GPU)", .cpusig = "", .oemV = "Apple Inc.",
		.oemP = "Mac15,3", .oemB = "J504", .fwV = "Apple Inc.", .fwVer = "iBoot-13822.41.1", .fwDate = "",
		.disk = "APPLE SSD AP0512Z", .batMaker = "", .batName = "", .mac = "bc:d0:74", .tier = MON_TIER_VINTAGE,
		.os = PVOS_26, .threads = 8, .memGB = 16, .l2KB = 16384, .mhz = 4050, .battery = 1, .batDesign = 6075,
		.fanMax = 5800, .ssd = 1, .diskGB = 512, .tab = PVM_STD,
		.what = "A MacBook Pro on Apple silicon: its fan, battery and built-in screen."},
	{.menu = "Real Mac (Mac mini M2)", .name = "Mac mini (2023)", .drv = "Apple SMC", .lap = "",
		.model = "Mac14,3", .cpu = "Apple M2", .gpu = "Apple M2 (10-core GPU)", .cpusig = "", .oemV = "Apple Inc.",
		.oemP = "Mac14,3", .oemB = "J473", .fwV = "Apple Inc.", .fwVer = "iBoot-13822.41.1", .fwDate = "",
		.disk = "APPLE SSD AP0256Z", .mac = "f4:d4:88", .tier = MON_TIER_VINTAGE, .os = PVOS_26, .threads = 8,
		.memGB = 8, .l2KB = 16384, .mhz = 3490, .fanMax = 4900, .ssd = 1, .eth = 1, .diskGB = 256, .tab = PVM_STD,
		.what = "A Mac mini: a fan, no battery and no built-in screen, so no Battery or Display card."},
	{.menu = "Real Mac (iMac 24 M3)", .name = "iMac (24-inch, 2023)", .drv = "Apple SMC", .lap = "",
		.model = "Mac15,5", .cpu = "Apple M3", .gpu = "Apple M3 (10-core GPU)", .cpusig = "", .oemV = "Apple Inc.",
		.oemP = "Mac15,5", .oemB = "J434", .fwV = "Apple Inc.", .fwVer = "iBoot-13822.41.1", .fwDate = "",
		.disk = "APPLE SSD AP0256Z", .mac = "5c:e9:1e", .tier = MON_TIER_VINTAGE, .os = PVOS_26, .threads = 8,
		.memGB = 8, .l2KB = 16384, .mhz = 4050, .fanMax = 3500, .ssd = 1, .eth = 1, .diskGB = 256, .tab = PVM_STD,
		.what = "An iMac: fans and a built-in screen with its brightness, no battery."},
	{.menu = "Real Mac (Mac Studio M2 Max)", .name = "Mac Studio (2023)", .drv = "Apple SMC", .lap = "",
		.model = "Mac14,13", .cpu = "Apple M2 Max", .gpu = "Apple M2 Max (30-core GPU)", .cpusig = "", .oemV = "Apple Inc.",
		.oemP = "Mac14,13", .oemB = "J475c", .fwV = "Apple Inc.", .fwVer = "iBoot-13822.41.1", .fwDate = "",
		.disk = "APPLE SSD AP0512Z", .mac = "a8:8f:d9", .tier = MON_TIER_VINTAGE, .os = PVOS_26, .threads = 12,
		.memGB = 32, .l2KB = 36864, .mhz = 3490, .fanMax = 2500, .ssd = 1, .eth = 1, .diskGB = 512, .tab = PVM_STD,
		.what = "A Mac Studio: fans, no battery and no built-in screen."},
};
#define PV_N ((int)(sizeof(kPvMach) / sizeof(kPvMach[0])))
#define PV_CUSTOM 1000                          /* the menu's "Custom Preview..." item */
static struct { int os, cfg, scen; double t0; } gPv;   /* the preview's OS, config and scenario (gPreview = machine) */
static MonSysInfo gSysLive;                      /* this machine's identity while a preview shows */
static int gTipWas[3] = {-1, -1, -1};           /* refresh(): the greyed controls' tips, set on a change only */
static const PvMachine *pvM(void) { return gPreview > 0 && gPreview < PV_N ? &kPvMach[gPreview] : 0; }

static const char *plain(const char *name);
static void cat2(char *b, const char *t, size_t n) { size_t l = strlen(b); if (l + 1 < n) snprintf(b + l, n - l, "%s", t); }   /* 26 Nov */
static void boardText(char *b, size_t n);
/* one-shot CFString for a setter (no autorelease: GC-safe) */
/* review 2: the system's name as the running (or previewed) version calls itself - "Mac OS X" to 10.7, "OS X" 10.8 -
   10.11, "macOS" from 10.12 - and osText(), which every text the pane shows passes through (setStr), uses it for
   "OS X" / "Mac OS X". A version reference ("OS X 10.8 and later") and "Mac OS X / macOS" stay as written. */
static const char *osWord(void) {
	int maj = 10, min = 4;
	if (sscanf(gSys.os_ver, "%d.%d", &maj, &min) < 1)
		return "OS X";
	return maj > 10 || min >= 12 ? "macOS" : min >= 8 ? "OS X" : "Mac OS X";
}
/* UI round 1: one spelling everywhere (Apple's), in one place */
static int paneDarwin(void);
static int liveDarwin(void);
/* shots7f P06: 11+ push buttons have no bezel inset (Aqua's 6 pt), so frames that touch draw joined buttons. Button k
   of a two-a-row grid over a column at x, w wide: 10.4 - 10.15 as before (touching frames, bezels in line with the
   card), 11+ an 8 pt gap and the outer bezels on the column's edges. */
static int flatBtns(void) { return liveDarwin() >= 20; }
static NSRect gridR(CGFloat x, CGFloat w, int k, CGFloat y, CGFloat h) {
	if (!flatBtns())
		return R(x - 4 + (k % 2) * ((w + 8) / 2), y, (w + 8) / 2, h);
	CGFloat bw = (w - 8) / 2;
	return R(x + (k % 2) * (bw + 8), y, bw, h);
}
static const char *wifiWord(void) {
	return mon_wifi_word(paneDarwin());   /* airport7d: AirPort on 10.4 - 10.6 */
}
static const char *osText(const char *t, char *b, size_t n) {
	const char *w = osWord();
	size_t o = 0;
	if (!strstr(t, "OS X") || !gSys.os_ver[0] || (!strcmp(w, "OS X") && !strstr(t, "Mac OS X")))
		return t;                                  /* r1: 10.8 - 10.11 turn a written "Mac OS X" into "OS X" */
	for (const char *p = t; *p && o + 10 < n;) {
		int mac = !strncmp(p, "Mac OS X", 8), osx = !strncmp(p, "OS X", 4);
		const char *e = p + (mac ? 8 : 4);
		if ((mac || osx) && strncmp(e, " 1", 2) && strncmp(e, " /", 2) && (p == t || !(p[-1] == '/' || p[-1] == '_'))) {
			o += (size_t)snprintf(b + o, n - o, "%s", w);
			p = e;
		} else
			b[o++] = *p++;
	}
	b[o < n ? o : n - 1] = 0;
	return b;
}
static void setStr(id o, const char *sel, const char *utf8) {
	char ob[1024], wb[1024];
	if (utf8 && strlen(utf8) < 900)
		utf8 = osText(mon_wifi_text(utf8, wb, sizeof(wb), paneDarwin()), ob, sizeof(ob));   /* airport7d */
	CFStringRef s = CFStringCreateWithCString(0, utf8, kCFStringEncodingUTF8);
	if (!s)
		return;
	m1(o, sel, (id)s);
	CFRelease(s);
}

static id keep(id o) { CFRetain(o); return o; }      /* static reference: GC root / +1 */
static int na(int v) { return v == MON_NA; }

/* a view whose y axis runs down (class Acer5920GFlip, registered with the pane class) */
static id flipView(NSRect r) { return mRect(m0(C("Acer5920GFlip"), "alloc"), "initWithFrame:", r); }

static id label(id view, NSRect r, const char *text, CGFloat size, int bold, id color, long align) {
	id f = mRect(m0(C("NSTextField"), "alloc"), "initWithFrame:", r);
	mBool(f, "setBezeled:", 0);
	mBool(f, "setDrawsBackground:", 0);
	mBool(f, "setEditable:", 0);
	mBool(f, "setSelectable:", 0);
	m1(f, "setFont:", mFloat(C("NSFont"), bold ? "boldSystemFontOfSize:" : "systemFontOfSize:", size));
	m1(f, "setTextColor:", color);
	mLong(f, "setAlignment:", align);              /* 0 left, 1 right */
	mLong(m0(f, "cell"), "setLineBreakMode:", 4);  /* NSLineBreakByTruncatingTail: never spills into the next column */
	mLong(m0(f, "cell"), "setLineBreakMode:", 4);  /* NSLineBreakByTruncatingTail */
	setStr(f, "setStringValue:", text);
	if (text && text[0])
		fitAtLeast(f, align == 1 ? 1 : align == 2 ? 2 : 0);   /* UI round 7 */
	m1(view, "addSubview:", f);
	m0(f, "release");                              /* the view holds it (no-op under GC) */
	return f;
}

/* small grey text that may wrap over several lines */
static id wrapped(id view, NSRect r, const char *text) {
	id f = label(view, r, text, 10.0, 0, uiSecondaryColor(), 0);
	mLong(m0(f, "cell"), "setLineBreakMode:", 0);  /* NSLineBreakByWordWrapping */
	mBool(m0(f, "cell"), "setWraps:", 1);
	mRect(f, "setFrame:", r);                      /* UI round 7: wrapped text keeps its box (label() fits one line) */
	return f;
}
static CGFloat wrapFit(id f) {                     /* shots7f P34: a wrapped() note as tall as its text; returns the height */
	NSRect r = uiFrame(f);
	NSSize cs = ((NSSize (*)(id, SEL, NSRect))objc_msgSend)(m0(f, "cell"), S("cellSizeForBounds:"), R(0, 0, r.size.width, 2000));
	if (cs.height > 0 && cs.height < 2000) {
		r.size.height = (CGFloat)(int)(cs.height + 0.99);
		mRect(f, "setFrame:", r);
	}
	return r.size.height;
}

/* 3.2.2 (owner's 10.9 crops, 27 Nov): the page switches clipped their right end cap - the segments filled the frame and
   Aqua draws the caps and dividers outside the segment widths. Segments SEG_IN narrower, a frame 16 px wider than they
   are, and the left edge placed so the drawn control (segments + about 8 px of caps) stays centred. */
#define SEG_IN 4
#define SUB_Y 12                                   /* ui7j (as the XPS pane): the page switch 12 pt under the tab bar (r1: was 10), */
#define SUB_TOP 42                                 /* the pages 42 pt down (r1: not 44, Input > Keyboard's page is exactly this tall), */
#define SUB_SW (110 + SEG_IN)                      /* 110 pt segments */
static id subPage(NSRect fr, void (*b)(id), const char *adv, const char *advTip);   /* pane_sub7j.inc */
static void ui7iAddCv(int m, id cv);
/* acer-tahoe2: native sliders that set something (brightness, speeds) get Tahoe's neutral fill, as Control Center's;
   the pane's own level drawing (Acer5920GLevelCell, bars) keeps its colours */
static void th2Sliders(id v) {
	if (!v)
		return;
	if (ui_isKind(v, "NSSlider") && m0(m0(v, "cell"), "class") != C("Acer5920GLevelCell"))
		uiThProminence(v, 1);                      /* NSTintProminenceNone */
	id subs = m0(v, "subviews");
	long n = subs ? mGetLong(subs, "count") : 0;
	for (long i = 0; i < n; i++)
		th2Sliders(((id (*)(id, SEL, unsigned long))objc_msgSend)(subs, S("objectAtIndex:"), (unsigned long)i));
}
/* acer-tahoe2: the tab view keeps the pane's one size family (Regular tabs, Small controls): no Large tabs next to
   small controls on 26. Here only the slider pass over every page. */
/* acer-os15: on 11+ a page switch (small NSSegmentedControl) laid out in a 24 pt slot takes its measured height,
   centred in the slot, instead of being stretched to 24 */
static void os15SegFit(id seg) {
	if (!seg || liveDarwin() < 20 || !ui_isKind(seg, "NSSegmentedControl"))
		return;
	NSRect f = ((NSRect (*)(id, SEL))objc_msgSend_stret)(seg, S("frame"));
	NSSize cs = ((NSSize (*)(id, SEL))objc_msgSend)(m0(seg, "cell"), S("cellSize"));   /* sel-ok: NSCell 10.0 */
	if (f.size.height != 24 || cs.height < 12 || cs.height >= 24)
		return;
	CGFloat h = (CGFloat)(int)(cs.height + 0.5);
	f.origin.y += (CGFloat)(int)((f.size.height - h) / 2);
	f.size.height = h;
	mRect(seg, "setFrame:", f);
}
static void os15Segs(id v) {
	if (!v)
		return;
	os15SegFit(v);
	id subs = m0(v, "subviews");
	long n = subs ? mGetLong(subs, "count") : 0;
	for (long i = 0; i < n; i++)
		os15Segs(((id (*)(id, SEL, unsigned long))objc_msgSend)(subs, S("objectAtIndex:"), (unsigned long)i));
}
static void th2Tabs(id tabs) {
	if (liveDarwin() < 20 || !tabs)            /* acer-os15: 11+ for the page switches, 26 for the sliders */
		return;
	id items = m0(tabs, "tabViewItems");       /* sel-ok: NSTabView 10.0 */
	long n = items ? mGetLong(items, "count") : 0;
	for (long i = 0; i < n; i++) {
		id pg = m0(((id (*)(id, SEL, unsigned long))objc_msgSend)(items, S("objectAtIndex:"), (unsigned long)i), "view");
		if (liveDarwin() >= 25)
			th2Sliders(pg);
		os15Segs(pg);
	}
}
static id gOsdChk[3];                              /* ui7j: Input > Keyboard's on-screen keys switch, per view */
static CGFloat segW(CGFloat sw, int n) { return n * (sw - SEG_IN) + 16; }
static CGFloat segX(CGFloat sw, int n) { return (CONT_W - n * (sw - SEG_IN) - 8) / 2; }

static id button(id view, NSRect r, const char *title, const char *action, long tag) {
	id b = mRect(m0(C("NSButton"), "alloc"), "initWithFrame:", r);
	mLong(b, "setBezelStyle:", 1);                 /* NSRoundedBezelStyle */
	mLong(m0(b, "cell"), "setControlSize:", 1);    /* NSSmallControlSize */
	m1(b, "setFont:", mFloat(C("NSFont"), "systemFontOfSize:", 11.0));
	setStr(b, "setTitle:", title);
	m1(b, "setTarget:", gSelf);
	mSel(b, "setAction:", S(action));
	mLong(b, "setTag:", tag);
	m1(view, "addSubview:", b);
	fitAtLeast(b, 0);                              /* UI round 7 */
	ui7iTrack(b, 0);
	m0(b, "release");
	return b;
}
/* acer-esc1: Escape does what Done/Close does (an invisible twin button holds the second key equivalent) */
static void escTwin(id view, id b) {
	if (!view || !b)
		return;
	id t = mRect(m0(C("NSButton"), "alloc"), "initWithFrame:", R(0, 0, 0, 0));
	mBool(t, "setTransparent:", 1);
	mBool(t, "setRefusesFirstResponder:", 1);
	m1(t, "setTarget:", m0(b, "target"));
	((void (*)(id, SEL, SEL))objc_msgSend)(t, S("setAction:"), ((SEL (*)(id, SEL))objc_msgSend)(b, S("action")));
	setStr(t, "setKeyEquivalent:", "\x1b");
	m1(view, "addSubview:", t);
	m0(t, "release");
}

/* 2.7: a section icon (mon_draw.c line art). 10.14+: a template image tinted with the secondary label colour, so it is
   dark grey in Light and light grey in Dark; before 10.14 the drawn grey image as it is. */
static void picture(id view, NSRect r, id img, long scaling);
static void pictureTint(id view, NSRect r, id img) {
	if (!modern()) {
		picture(view, r, img, 0);
		return;
	}
	if (img)
		mBool(img, "setTemplate:", 1);
	id iv = mRect(m0(C("NSImageView"), "alloc"), "initWithFrame:", r);
	m1(iv, "setImage:", img);
	if (img)
		m0(img, "release");
	mLong(iv, "setImageScaling:", 0);
	if (responds(iv, "setContentTintColor:"))
		m1(iv, "setContentTintColor:", uiSecondaryColor());
	m1(view, "addSubview:", iv);
	m0(iv, "release");
}

/* image view of img (+1, released here: the view keeps it) */
static void picture(id view, NSRect r, id img, long scaling) {
	id iv = mRect(m0(C("NSImageView"), "alloc"), "initWithFrame:", r);
	m1(iv, "setImage:", img);
	if (img)
		m0(img, "release");
	mLong(iv, "setImageScaling:", scaling);          /* 0 proportionally down, 3 proportionally up or down */
	m1(view, "addSubview:", iv);
	m0(iv, "release");
}

/* small pop-up (11 pt) at r, kept */
static id popup(id view, NSRect r, const char **items, int n, const char *action, long tag) {
	id p = keep(((id (*)(id, SEL, NSRect, BOOL))objc_msgSend)(m0(C("NSPopUpButton"), "alloc"), S("initWithFrame:pullsDown:"), r, 0));
	mLong(m0(p, "cell"), "setControlSize:", 1);
	m1(p, "setFont:", mFloat(C("NSFont"), "systemFontOfSize:", 11.0));
	for (int i = 0; i < n; i++)
		setStr(p, "addItemWithTitle:", items[i]);
	mLong(p, "setTag:", tag);
	m1(p, "setTarget:", gSelf);
	mSel(p, "setAction:", S(action));
	if (n > 0)
		fitAtLeast(p, 1);                          /* UI round 7 */
	m1(view, "addSubview:", p);
	ui7iTrack(p, 0);
	m0(p, "release");
	return p;
}

/* label + pop-up row; returns the pop-up (kept) */
static const char *rowName(const char *name);     /* below: the label with its colon up to macOS 12 */
static id uiRowLabelColor(void);
static id popupRow(id view, CGFloat x, CGFloat y, const char *name, const char **items, int n, const char *action, long tag) {
	id l = keep(label(view, R(x - 2, y + 4, 104, 17), rowName(plain(name)), 12.0, 0, uiRowLabelColor(), 0));   /* shots7f P24 */
	CGFloat px = x - 2 + uiFit(l) + 6;             /* UI round 7: the text's width (label() keeps at least 104) */
	if (px < x + 104)
		px = x + 104;
	return rowLbl(popup(view, R(px, y, x + COL_W + 2 - px, 24), items, n, action, tag), l);
}
/* 26 Nov (on request): Full and Simple view name the rows in
   plain words; Debug view keeps the technical names. */
static const char *plain(const char *name) {
	static const char *const map[][2] = {
		{"FSB", "Bus speed"}, {"FSB" MID "cache", "Cache"}, {"Load average", "How busy"},
		{"Turbo (IDA)", "Turbo boost"}, {"Hottest" MID "Tj max", "Hottest" MID "limit"}, {"Processor (EC)", "Processor (laptop sensor)"}, {"EC level", "Built-in level"},
		{"EC backlight level", "Backlight level"}, {"Core voltage", "Processor voltage"}, {"Multiplier", "Speed step"},
		{"Swap used", "Moved to disk"}, {"Wired" MID "active", "System" MID "in use"}, {"Inactive" MID "free", "Reusable" MID "free"},
		{"Graphics" MID "EC", "Graphics chip"},
		{"Boot arguments", "Startup options"}, {"EFI config", "Startup setup"}, {"Clocks", "Speed"}, {"Pack", "Battery pack"},
		{"Link", "Connection"}, {"Level range", "Brightness steps"}, {"Laptop driver", "Laptop support"},
		{"Mic-mute key", "Microphone key"}, {"Heat guard", "Overheat guard"}, {"SSD power saving", "Disk power saving"},
		{0, 0}};
	if (DBG)
		return name;
	for (int i = 0; map[i][0]; i++)
		if (!strcmp(map[i][0], name))
			return map[i][1];
	return name;
}
/* 26 Nov: the same, keeping the label (rows that move or hide: Lights) */
static id popupRowL(id view, CGFloat x, CGFloat y, const char *name, const char **items, int n, const char *action, long tag, id *lbl) {
	*lbl = keep(label(view, R(x - 2, y + 4, 104, 17), rowName(plain(name)), 12.0, 0, uiRowLabelColor(), 0));   /* shots7f P24 */
	CGFloat px = x - 2 + uiFit(*lbl) + 6;          /* UI round 7: the text's width (label() keeps at least 104) */
	if (px < x + 104)
		px = x + 104;
	return rowLbl(popup(view, R(px, y, x + COL_W + 2 - px, 24), items, n, action, tag), *lbl);
}

/* section header (14-point icon: mon_draw.c or the pane's own paneIcon, 1529u2 + bold title) + hairline; returns the y of the first row */
/* 1.9 (19 Nov, on request): every section is a title line
   above a rounded, lightly filled card that holds its rows; taller rows (21), wider gutters. A card is closed by the
   next section in the same column (callers pass the previous end + 10) or by endCard() at the end of a column. */
static id gCardView;
static CGFloat gCardX, gCardTop, gHdrY;
static int gCardOpen;
static id greyA(CGFloat w, CGFloat a) { return white(w, a); }
/* 2.7: a card is white at 50 % with a dark hairline (as in 2.6); in Dark Mode a faint light fill and a light hairline
   (as the system's own grouped boxes). Every card is kept, and the flipped views' viewDidChangeEffectiveAppearance
   (10.14) colours them again when the appearance changes while the pane is open. */
static id gCards[400];
static int gCardN;
static void cardColours(id b) { mBool(b, "setNeedsDisplay:", 1); }   /* 1529s: Acer5920GCard draws its own look; shots7f: also
                                                                       the cards' viewDidMoveToWindow */
static CGFloat gCardW = COL_W;                   /* 1529s: a card's width (full-width cards set it after section()) */
static int osEra(void);
static int osLook(void);   /* 1529s */
enum { LK_TIGER, LK_LEO, LK_SL, LK_LION, LK_MAV, LK_FLAT, LK_NEW };
static id gMainV;
static void headerIcon(void);
static void flipAppearance(id self, SEL _cmd) {    /* 10.14: Light <-> Dark with the pane open */
	if (self != gMainV)
		return;
	headerIcon();                                  /* 10 Dec: the night screen picture in Dark Mode */
	for (int i = 0; i < gCardN; i++)
		cardColours(gCards[i]);
	for (int m = 0; m < 3; m++)                    /* 1529s: the bars draw their own look too */
		for (int b = 0; b < B_COUNT; b++)
			if (gUIs[m].bar[b])
				mBool(gUIs[m].bar[b], "setNeedsDisplay:", 1);
	for (int m = 0; m < 3; m++)
		for (int i = 0; i < 3; i++)
			if (gUIs[m].pBar[i])
				mBool(gUIs[m].pBar[i], "setNeedsDisplay:", 1);
}
static void endCard(id view, CGFloat y) {
	if (!gCardOpen)
		return;
	gCardOpen = 0;
	/* 1529s: a drawn card in the running OS X's look (10.4 too, which has no custom NSBox) */
	id b = mRect(m0(C("Acer5920GCard"), "alloc"), "initWithFrame:", R(gCardX - CARD_PAD, gCardTop, gCardW + 2 * CARD_PAD, y - gCardTop + 5));
	gCardW = COL_W;
	((void (*)(id, SEL, id, long, id))objc_msgSend)(gCardView, S("addSubview:positioned:relativeTo:"), b, -1L, (id)0);   /* below the rows */
	cardColours(b);                                /* after addSubview: its appearance is the pane's */
	if (gCardN < (int)(sizeof(gCards) / sizeof(gCards[0])))
		gCards[gCardN++] = keep(b);
	m0(b, "release");
	(void)view;
}
static id paneIcon(int kind, CGFloat size, CGFloat w);   /* 1529u2: the section icons */

/* acer-sym1: a symbol per section (11+). Two names each: the second for releases whose symbol set lacks the first. */
static const struct { const char *t, *a, *b; } kSym1Title[] = {
	{"Battery", "battery.100", 0}, {"Battery care", "battery.100.bolt", "bolt.circle"},
	{"Processor", "cpu", 0}, {"Load per core", "chart.bar.xaxis", "chart.bar"}, {"Memory", "memorychip", 0},
	{"Graphics", "cube", 0}, {"Graphics driver", "cube", 0}, {"Graphics Acceleration", "cube.transparent", "cube"}, {"Temperatures", "thermometer", 0},
	{"Cooling", "fan", "wind"}, {"Fans", "fan", "wind"}, {"Fan Control", "dial.medium", "speedometer"},
	{"Performance", "speedometer", 0}, {"Processor clock", "metronome", "timer"}, {"Readings", "gauge", "speedometer"},
	{"Requirements", "checklist", "list.bullet"}, {"Optical drive", "opticaldisc", "opticaldiscdrive"},
	{"Startup disk", "internaldrive", 0}, {"Built-in Display", "laptopcomputer", "display"}, {"Display", "display", 0},
	{"More Displays", "display.2", "display"}, {"On-screen display", "rectangle.inset.filled", "rectangle"},
	{"Screens", "rectangle.on.rectangle", "display"}, {"Lights", "lightbulb", 0}, {"Status lights", "light.max", "lightbulb"},
	{"Cards Picked at Install", "rectangle.stack", 0}, {"About Cards", "info.circle", 0}, {"Thunderbolt", "bolt", 0},
	{"USB Devices", "cable.connector", "powerplug"}, {"USB Tools", "externaldrive", 0}, {"SD card reader", "sdcard", 0},
	{"Power and sleep", "moon.zzz", "power"}, {"Keep Awake", "cup.and.saucer", "sun.max"},
	{"Session history", "clock.arrow.circlepath", "clock"}, {"Wireless", "antenna.radiowaves.left.and.right", 0},
	{"Bluetooth after sleep", "dot.radiowaves.left.and.right", 0}, {"Pairing", "link.circle", "link"},
	{"Notices", "bell", 0}, {"BIOS setup", "gearshape.2", "gearshape"}, {"Startup", "power.circle", "power"},
	{"Keys at startup", "option", "keyboard"}, {"Embedded controller", "memorychip.fill", "memorychip"},
	{"EC sensors", "sensor", "thermometer"}, {"VT-d", "lock.shield", "lock"}, {"Boot chain", "link", 0},
	{"Mavericks Forever", "infinity", 0}, {"Software", "shippingbox", "app"}, {"Activity", "waveform.path.ecg", 0},
	{"Camera", "camera", 0}, {"Picture", "photo", 0}, {"More Picture", "camera.filters", "photo"},
	{"Keyboard", "keyboard", 0}, {"Change what a key does", "command", 0}, {"Launch keys", "square.grid.2x2", 0},
	{"On-screen keys", "keyboard.chevron.compact.down", "keyboard"}, {"Hardware", "laptopcomputer", 0},
	{"Posture", "laptopcomputer.and.arrow.down", "laptopcomputer"}, {"In the menu bar", "menubar.rectangle", 0},
	{"Menu bar", "menubar.rectangle", 0}, {"Listening Mode", "ear", 0}, {"Playback", "music.note", 0},
	{"Stem presses", "hand.tap", 0}, {"Controls & Gestures", "hand.tap", 0}, {"Name", "character.cursor.ibeam", "textformat"},
	{"About", "info.circle", 0}, {"Appearance", "paintbrush", 0}, {"Options", "slider.horizontal.3", 0},
	{"Audio & Routing", "arrow.triangle.branch", "speaker.wave.2"}, {"Sound", "speaker.wave.2", 0},
	{"Volume", "speaker.wave.3", 0}, {"Pointer speed", "cursorarrow.motionlines", "cursorarrow"},
	{"Scroll direction", "arrow.up.arrow.down", 0}, {"Speed", "hare", 0}, {"Three-finger swipes", "hand.draw", 0},
	{"Trackpad", "rectangle.and.hand.point.up.left", "hand.point.up.left"}, {"Trackpad Gestures", "hand.draw", 0},
	{"Trackpad Options", "slider.horizontal.below.rectangle", "slider.horizontal.3"}, {"Try it here", "hand.point.up.left", 0},
	{"Actions", "bolt.circle", 0}, {"Already handled elsewhere", "checkmark.circle", 0},
	{"Driver", "puzzlepiece.extension", "puzzlepiece"}, {"Tools", "wrench.and.screwdriver", 0}, {0, 0, 0}};
static const struct { const char *k, *a, *b; } kSym1Word[] = {   /* titles made at run time (device and network names) */
	{"Wi-Fi", "wifi", 0}, {"WiFi", "wifi", 0}, {"Ethernet", "network", 0}, {"Bluetooth", "dot.radiowaves.left.and.right", 0},
	{"Headphone", "headphones", 0}, {"Headset", "playpause", 0}, {"Microphone", "mic", 0}, {"Input", "mic", 0},
	{"Output", "speaker.wave.2", 0}, {"Speaker", "speaker.wave.2", 0}, {"Trackpad", "hand.point.up.left", 0},
	{"Touchpad", "hand.point.up.left", 0}, {"Keyboard", "keyboard", 0}, {"Mouse", "computermouse", 0},
	{"Display", "display", 0}, {"Battery", "battery.100", 0}, {"Light", "lightbulb", 0}, {0, 0, 0}};
static id sym1Named(const char *n, CGFloat pt) {   /* +1, or 0 when this release's symbol set has no such name */
	id cls = C("NSImage");
	if (!n || !cls || !responds(cls, "imageWithSystemSymbolName:accessibilityDescription:"))
		return 0;
	CFStringRef ns = CFStringCreateWithCString(0, n, kCFStringEncodingUTF8);
	id img = ns ? ((id (*)(id, SEL, id, id))objc_msgSend)(cls, S("imageWithSystemSymbolName:accessibilityDescription:"), (id)ns, 0) : 0;
	if (ns)
		CFRelease(ns);
	if (!img)
		return 0;
	id cfgC = C("NSImageSymbolConfiguration");
	if (cfgC) {
		id cfg = ((id (*)(id, SEL, CGFloat, CGFloat))objc_msgSend)(cfgC, S("configurationWithPointSize:weight:"), pt, 0.0);   /* sel-ok: 11.0, only after imageWithSystemSymbolName: answered */
		id sized = cfg ? m1(img, "imageWithSymbolConfiguration:", cfg) : 0;   /* sel-ok: 11.0, as above */
		if (sized)
			img = sized;
	}
	return m0(img, "retain");
}
static id sym1Image(const char *title, CGFloat pt) {   /* +1 or 0 (then the drawn icon) */
	if (liveDarwin() < 20 || paneDarwin() < 20 || !title)
		return 0;
	id img = 0;
	for (int i = 0; kSym1Title[i].t && !img; i++)
		if (!strcmp(kSym1Title[i].t, title) && !(img = sym1Named(kSym1Title[i].a, pt)))
			img = sym1Named(kSym1Title[i].b, pt);
	for (int i = 0; kSym1Word[i].k && !img; i++)
		if (strstr(title, kSym1Word[i].k) && !(img = sym1Named(kSym1Word[i].a, pt)))
			img = sym1Named(kSym1Word[i].b, pt);
	return img;
}
static CGFloat sectionT(id view, CGFloat x, CGFloat y, const char *title, int icon, id *titleOut) {
	if (gCardOpen && gCardView == view && gCardX == x) {
		endCard(view, y - 10);
		y += 7;                                    /* 1529u2: 12 points between a card and the next heading (was 9) */
	}
	gCardOpen = 0;
	gHdrY = y;                                     /* 2.7: for the state dot (dotAt) */
	id sym = sym1Image(title, 13.0);               /* acer-sym1: 11+ symbol for this section, 13 pt bold heading */
	if (sym)
		pictureTint(view, R(x - 1, y, 17, 17), sym);
	else
		pictureTint(view, R(x - 1, y + 1, 14, 14), paneIcon(icon, 14.0, 0.34));   /* 1529u2 */
	id t = sym ? label(view, R(x + 21, y - 1, COL_W - 23, 18), title, 13.0, 1, uiTextColor(), 0)
	           : label(view, R(x + 18, y, COL_W - 20, 16), title, 11.5, 1, uiTextColor(), 0);   /* 1529s */
	if (titleOut)
		*titleOut = keep(t);
	if (DBG) {                                     /* 26 Nov: Debug view side text, right after the title */
		static const struct { const char *t; int k; } sk[] = {{"Processor", SD_CPU}, {"Memory", SD_MEM}, {"Graphics", SD_GPU},
			{"Battery", SD_BAT}, {"Output", SD_OUT}, {0, 0}};   /* shots7f P53: no This Laptop / Hardware side text */
		for (int i = 0; sk[i].t; i++)
			if (!strcmp(sk[i].t, title) || (sk[i].k == SD_FW && !strcmp(title, thisName(0)))) {
				NSSize cs = ((NSSize (*)(id, SEL))objc_msgSend)(m0(t, "cell"), S("cellSize"));
				CGFloat sx = x + (sym ? 21 : 18) + cs.width + 6, sw = x + COL_W - 18 - sx;   /* UI round 7: sideRefresh narrows it */
				gU->sideEnd[sk[i].k] = sx + sw;
				if (sw > 40)
					gU->side[sk[i].k] = keep(label(view, R(sx, y + 1, sw, 15), "", 10.5, 0,
						modern() ? m0(C("NSColor"), "tertiaryLabelColor") : uiSecondaryColor(), 0));
				break;
			}
	}
	gCardView = view;
	gCardX = x;
	gCardTop = y + 20;
	gCardOpen = 1;
	return y + 27;
}
static CGFloat section(id view, CGFloat x, CGFloat y, const char *title, int icon) { return sectionT(view, x, y, title, icon, 0); }
/* 3.0 (owner: never "this Mac" / "This computer" for a hackintosh): what the pane calls the machine it shows - a real Mac
   is "This Mac", a laptop (its own driver, a laptop profile or a battery) "This Laptop", anything else "This
   Hackintosh"; very rarely (once a session, mon_names.h) a nickname. In a preview it is the previewed machine's. */
static int nmKind(void) {
	if (gSys.tier == MON_TIER_VINTAGE)
		return MON_NM_MAC;
	if (gSys.tier == MON_TIER_ASPIRE || gSys.tier == MON_TIER_LAPTOP || gR.bat_present)
		return MON_NM_LAPTOP;
	return MON_NM_HACK;
}
static const char *thisName(int lower) { return mon_this(nmKind(), lower); }

/* ovh1 (UI-STANDARD.md 3.3, 4.2, 5): a row in the running system's dialect. Up to macOS 12 a label that introduces a
   value or a control ends in a colon and the value is the text colour; from 13 (System Settings) the label has no
   colon and the value beside it is the secondary colour. A row's label is the text colour on every release, never the
   secondary one (UI-LESSONS 12, X15). The look follows the running system, never a previewed one. */
static int ovhSettingsEra(void) { return liveDarwin() >= 22; }
static id uiRowLabelColor(void) { return uiTextColor(); }
static id uiRowValueColor(void) { return ovhSettingsEra() ? uiSecondaryColor() : uiTextColor(); }
static const char *rowName(const char *name) {
	static char ring[8][112];
	static int at;
	size_t n = name ? strlen(name) : 0;
	if (!n || n > 108 || ovhSettingsEra() || name[n - 1] == ':' || name[n - 1] == '?' ||
	    (n >= 3 && !strcmp(name + n - 3, "\xE2\x80\xA6")))
		return name ? name : "";
	char *b = ring[at++ & 7];
	snprintf(b, sizeof(ring[0]), "%s:", name);
	return b;
}
/* label left, value right; returns the next y */
static CGFloat rowAt(id view, CGFloat x, CGFloat y, const char *name, id *out, CGFloat labW) {
	id nl = label(view, R(x - 2, y, labW, 17), rowName(plain(name)), 12.0, 0, uiRowLabelColor(), 0);
	if (out >= gU->value && out < gU->value + V_COUNT)
		gNameL[gU - gUIs][out - gU->value] = keep(nl);
	CGFloat vx = x - 2 + uiFit(nl) + 8;            /* UI round 7: the name's own width */
	if (vx > x + labW)
		vx = x + labW;
	*out = keep(label(view, R(vx, y, x + COL_W + 2 - vx, 17), DASH, 12.0, 0, uiRowValueColor(), 1));
	return y + ROW;
}
static CGFloat row(id view, CGFloat x, CGFloat y, const char *name, int v) { return rowAt(view, x, y, name, &gValue[v], LAB_W); }
static void val(int v, char *b, size_t n);
static int uses5920(void);
static void btWakeText(char *out, size_t n) {      /* shots7f P33: SMC5920G's bt-wake report in words (Debug: as it is) */
	const char *w = gR.bt_wake;
	if (!w[0]) snprintf(out, n, "%s", gR.have_smc || !uses5920() ? "" : "Needs SMC5920G.");
	else if (DBG) snprintf(out, n, "%s", w);
	else if (strstr(w, "no wake yet")) snprintf(out, n, "No wake since start.");
	else if (!strncmp(w, "off", 3)) snprintf(out, n, "Off: Bluetooth is not watched after a wake.");
	else if (strstr(w, "was off before")) snprintf(out, n, "Bluetooth was off before the last sleep and was left off.");
	else if (strstr(w, "switched on")) snprintf(out, n, "After the last wake Bluetooth was off; it was switched back on.");
	else if (strstr(w, "giving up")) snprintf(out, n, "Bluetooth did not come back after the last wake, even after three restarts.");
	else if (strstr(w, "power-cycling")) snprintf(out, n, "Bluetooth is being restarted after the last wake\xE2\x80\xA6");
	else if (strstr(w, "present")) snprintf(out, n, strstr(w, "after the power-cycle") ? "Bluetooth came back after the last wake "
		"(after a restart)." : "Bluetooth came back after the last wake.");
	else snprintf(out, n, "%s", w);
}
static int hasVal(int v) {                         /* shots7f P10: a reading this machine has (not "" or the dash) */
	char b[220];
	val(v, b, sizeof(b));
	return b[0] && strcmp(b, DASH);
}

static int ui7iIsCard(id v);
static NSRect boundsOf(id v);
/* acer-tahoe4: a Liquid Glass well for a data view on macOS 26 (glass design, live, not a preview); returns where to add
   the view (the glass's content view, the view's frame moved to 0,0) or 0 to add it as before */
static int th4Can(void) {
	return liveDarwin() >= 25 && paneDarwin() >= 25 && C("NSGlassEffectView") && uiThDesign();
}
static id th4Well(id parent, NSRect *fr, CGFloat radius) {
	if (!th4Can())
		return 0;
	id in = uiThGlass(parent, *fr, radius, 0, 0);
	if (!in || !ui_isKind(m0(in, "superview"), "NSGlassEffectView"))   /* ctl-ok: compares a live view, after th4Can() */
		return 0;
	fr->origin.x = fr->origin.y = 0;
	return in;
}
static int th4On(id v) {                           /* drawn on a glass well: skip the flat well / track fill */
	id g = m0(m0(v, "superview"), "superview");
	return g && ui_isKind(g, "NSGlassEffectView");   /* ctl-ok: compares a live view: NO where the class is missing */
}
/* label, capacity bar, value: "Core 1  [=====    ]  23 % · 2.41 GHz · 69°"; warn / crit colour the bar */
static CGFloat barRow(id view, CGFloat x, CGFloat y, const char *name, int b, int v, CGFloat labW, CGFloat barW, double warn, double crit) {
	label(view, R(x - 2, y + 1, labW, 17), rowName(plain(name)), 12.0, 0, uiRowLabelColor(), 0);
	/* 1529s: Acer5920GBar draws the running OS X's bar in its frame (border included: the old gauge frame's place) */
	id li = keep(mRect(m0(C("Acer5920GBar"), "alloc"), "initWithFrame:", R(x + labW - 1, y + 1, barW + 2, 16)));
	mLong(m0(li, "cell"), "setLevelIndicatorStyle:", 1);   /* NSContinuousCapacityLevelIndicatorStyle */
	{                                              /* ui7j (as XPS pv4): as tall as the OS's bar cell, centred on the row */
		NSSize cs = ui_cellSize(li);
		CGFloat bh = cs.height >= 12 && cs.height <= 20 ? cs.height : 16;
		ui_setFrame(li, R(x + labW - 1, y + 1 + (int)((17 - bh) / 2), barW + 2, bh));
	}
	mDouble(li, "setMinValue:", 0.0);
	mDouble(li, "setMaxValue:", 100.0);
	mDouble(li, "setWarningValue:", warn);
	mDouble(li, "setCriticalValue:", crit);
	mBool(li, "setEnabled:", 1);
	mBool(m0(li, "cell"), "setEditable:", 0);
	{   /* acer-tahoe4: the gauge on a glass capsule */
		NSRect lf = ((NSRect (*)(id, SEL))objc_msgSend_stret)(li, S("frame"));
		id in = th4Well(view, &lf, lf.size.height / 2);
		if (in)
			ui_setFrame(li, lf);
		m1(in ? in : view, "addSubview:", li);
	}
	m0(li, "release");
	gBar[b] = li;
	gValue[v] = keep(label(view, R(x + labW + barW + 4, y + 1, COL_W - labW - barW - 2, 17), DASH, 12.0, 0, uiTextColor(), 1));
	return y + 22;
}

static void setBar(int b, int pct) { mDouble(gBar[b], "setDoubleValue:", na(pct) || pct < 0 ? 0.0 : pct > 100 ? 100.0 : (double)pct); }

/* ---- history graphs (class Acer5920GGraph: an NSView that draws gG[i]) ---- */
static CGFloat graph(id view, CGFloat x, CGFloat y, CGFloat h, int g, int style0, int style1) {
	static const CGFloat green[3] = {0.33, 0.70, 0.24}, orange[3] = {0.93, 0.55, 0.16};   /* 1529u2: was blue */
	id v = keep(mRect(m0(C("Acer5920GGraph"), "alloc"), "initWithFrame:", R(x, y + 2, COL_W, h)));
	gGV[gU - gUIs][g] = v;
	if (!gG[g].view)
		gG[g].n = 0;
	gG[g].view = v; gG[g].w = COL_W; gG[g].h = h;
	gG[g].style[0] = style0; gG[g].style[1] = style1;
	gG[g].full[0] = gG[g].full[1] = 0;             /* graphs7b */
	for (int k = 0; k < 3; k++) {
		gG[g].rgb[0][k] = style1 ? orange[k] : green[k];
		gG[g].rgb[1][k] = green[k];
	}
	{   /* acer-tahoe4: the graph on a glass well, concentric with its card */
		NSRect gf = R(x, y + 2, COL_W, h);
		CGFloat gr = 6;
		if (ui7iIsCard(view)) {
			NSRect cb = boundsOf(view);
			CGFloat g = x, t2;
			if ((t2 = y + 2) < g) g = t2;
			if ((t2 = cb.size.width - x - COL_W) < g) g = t2;
			gr = (CGFloat)uiThConcentric(uiOsCardRadius(25), g, 6);
		}
		id in = th4Well(view, &gf, gr);
		if (in)
			ui_setFrame(v, gf);
		m1(in ? in : view, "addSubview:", v);
	}
	m0(v, "release");
	return y + h + 8;
}

static void graphPush(int g, int a, int b) {
	if (!gG[g].view)
		return;
	if (gG[g].n == G_SAMPLES) {
		for (int s = 0; s < 2; s++)
			for (int i = 1; i < G_SAMPLES; i++)
				gG[g].v[s][i - 1] = gG[g].v[s][i];
		gG[g].n--;
	}
	gG[g].v[0][gG[g].n] = na(a) || a < 0 ? -1 : a > 100 && !gG[g].full[0] ? 100 : a;   /* graphs7b: raw when scaled */
	gG[g].v[1][gG[g].n] = na(b) || b < 0 ? -1 : b > 100 && !gG[g].full[1] ? 100 : b;
	gG[g].n++;
	for (int m = 0; m < 3; m++)
		if (gGV[m][g])
			mBool(gGV[m][g], "setNeedsDisplay:", 1);
}

/* graphs7b: a graph of other values than 0-100: series 0 blue, series 1 orange (eraColour keeps each OS X's shade) */
static CGFloat graphS(id view, CGFloat x, CGFloat y, CGFloat h, int g, int style0, int style1, int full0, int full1) {
	static const CGFloat blue[3] = {0.20, 0.46, 0.86}, orange[3] = {0.93, 0.55, 0.16};
	CGFloat r = graph(view, x, y, h, g, style0, style1);
	for (int k = 0; k < 3; k++) {
		gG[g].rgb[0][k] = blue[k];
		gG[g].rgb[1][k] = orange[k];
	}
	gG[g].full[0] = full0;
	gG[g].full[1] = full1;
	return r;
}
/* the top of a scaled series: the next 1 / 1.5 / 2 / 2.5 / 3 / 4 / 5 / 6 / 8 step at or over the peak */
static int graphTop(int g, int s) {
	int f = gG[g].full[s];
	if (f >= 0)
		return f > 0 ? f : 100;
	long long pk = -f;
	for (int t = 0; t < 2; t++)                    /* two scaled series share one scale (in / out, core 1 / 2) */
		if (t == s || gG[g].full[t] < 0)
			for (int i = 0; i < gG[g].n; i++)
				if (gG[g].v[t][i] > pk)
					pk = gG[g].v[t][i];
	static const int st[9] = {10, 15, 20, 25, 30, 40, 50, 60, 80};
	for (long long m = 1; m < 400000000LL; m *= 10)
		for (int i = 0; i < 9; i++)
			if (st[i] * m >= pk * 10)
				return (int)(st[i] * m / 10 > 0 ? st[i] * m / 10 : 1);
	return 2000000000;
}
/* how tall a captioned graph at y0 may be and still end (caption and card) above the page's bottom: want, less where
   the page is full (a 5920G's Debug view has more rows), 0 = no room */
static NSRect boundsOf(id v);
static CGFloat graphRoom(id v, CGFloat y0, CGFloat want) {
	CGFloat r = boundsOf(v).size.height - y0 - 25;
	return r >= want ? want : r >= 18 ? (CGFloat)(int)r : 0;
}
static int graphVal(int g, int s, int i, int top) {        /* a sample on the 0-100 scale the drawing uses, -1 = none */
	int v = gG[g].v[s][i];
	if (v < 0 || !gG[g].full[s])
		return v;
	long long p = top > 0 ? (long long)v * 100 / top : 0;
	return p > 100 ? 100 : (int)p;
}

static void fillR(NSRect r) { ((void (*)(id, SEL, NSRect))objc_msgSend)(C("NSBezierPath"), S("fillRect:"), r); }

/* 26 Nov (on request): the look follows the running (or previewed) OS X:
     0  10.4 - 10.5   Aqua: square well with a soft top-down shade, glossy bars
     1  10.6 - 10.9   Aqua: the same, corners rounded 3
     2  10.10 - 10.15 flat (Yosemite): rounded 4, flat bars, the area under a line lightly filled, system green / orange
     3  11 and later  Big Sur: rounded 6, green / orange (1529u2: no accent blue), rounded bar tops
   Every graph and gauge gets a one-point border at low contrast (darker on Aqua, as its own controls have). */
static int osEra(void) {
	int ma = 0, mi = 0;
	const char *p = gSys.os_ver;
	while (*p >= '0' && *p <= '9') ma = ma * 10 + (*p++ - '0');
	if (*p == '.') { p++; while (*p >= '0' && *p <= '9') mi = mi * 10 + (*p++ - '0'); }
	if (ma >= 11) return 3;
	if (ma == 10 && mi >= 10) return 2;
	if (ma == 10 && mi >= 6) return 1;
	return ma == 10 ? 0 : 1;
}
static id roundPath(NSRect r, CGFloat rad) {
	if (rad > 0 && responds(C("NSBezierPath"), "bezierPathWithRoundedRect:xRadius:yRadius:"))
		return ((id (*)(id, SEL, NSRect, CGFloat, CGFloat))objc_msgSend)(C("NSBezierPath"), S("bezierPathWithRoundedRect:xRadius:yRadius:"), r, rad, rad);
	return ((id (*)(id, SEL, NSRect))objc_msgSend)(C("NSBezierPath"), S("bezierPathWithRect:"), r);
}
static id rgbA(const CGFloat *c, CGFloat a) {
	return ((id (*)(id, SEL, CGFloat, CGFloat, CGFloat, CGFloat))objc_msgSend)(C("NSColor"), S("colorWithCalibratedRed:green:blue:alpha:"), c[0], c[1], c[2], a);
}
static void gradRect(NSRect r, id top, id bottom) {        /* a vertical shade; flat where NSGradient is missing (10.4) */
	id gc = C("NSGradient");
	if (!gc) { m0(bottom, "set"); fillR(r); return; }
	id g = ((id (*)(id, SEL, id, id))objc_msgSend)(m0(gc, "alloc"), S("initWithStartingColor:endingColor:"), bottom, top);
	((void (*)(id, SEL, NSRect, CGFloat))objc_msgSend)(g, S("drawInRect:angle:"), r, 90.0);
	m0(g, "release");
}
static const CGFloat kRad[4] = {0, 3, 4, 6};
static id rrPath(NSRect r, CGFloat rad);
/* acer-tahoe3: Tahoe's well and track fill: the dynamic quaternary system fill (14+), so Light, Dark and Increase
   Contrast come from the system; older systems never get here */
static id th3Fill(int dk) {
	id c = responds(C("NSColor"), "quaternarySystemFillColor") ? m0(C("NSColor"), "quaternarySystemFillColor") : 0;   /* sel-ok: 14 */
	return c ? c : white(dk ? 1.0 : 0.0, dk ? 0.08 : 0.05);
}
/* acer-tahoe3: a thin rim of light along the top of a capsule fill, as the light catches the edge of Tahoe's glass
   controls; skipped with Reduce Transparency or Increase Contrast */
static void th3Rim(NSRect r, CGFloat rad, int dk, int flip) {
	if (r.size.width < 2 * rad || uiThA11y(UI_TH_REDUCE_TRANSPARENCY) || uiThA11y(UI_TH_INCREASE_CONTRAST))
		return;
	id p = rrPath(R(r.origin.x + 0.75, r.origin.y + 0.75, r.size.width - 1.5, r.size.height - 1.5), rad - 0.75);
	m0(C("NSGraphicsContext"), "saveGraphicsState");
	((void (*)(id, SEL, NSRect))objc_msgSend)(C("NSBezierPath"), S("clipRect:"),
		R(r.origin.x, flip ? r.origin.y : r.origin.y + r.size.height / 2, r.size.width, r.size.height / 2));   /* the top half */
	((void (*)(id, SEL, CGFloat))objc_msgSend)(p, S("setLineWidth:"), 1.0);
	m0(white(1.0, dk ? 0.22 : 0.42), "set");
	m0(p, "stroke");
	m0(C("NSGraphicsContext"), "restoreGraphicsState");
}
static void eraColour(int era, int orange, CGFloat *c) {     /* the series colour each era uses */
	/* 1529u2 (on request): no blue for a level or a line anywhere. The first series is the bars'
	   own green (Aqua #54B33D before 10.10, the flat system green #34C759 after), the second stays orange; the
	   accent colour (blue on 11+ for most people) is no longer used for a metric. */
	static const CGFloat aqua[2][3] = {{0.20, 0.46, 0.86}, {0.96, 0.56, 0.10}}, flat[2][3] = {{0.00, 0.478, 1.00}, {1.00, 0.58, 0.00}};   /* UI round 7 (owner): blue again in the graphs */
	const CGFloat *k = era <= 1 ? aqua[orange] : flat[orange];
	c[0] = k[0]; c[1] = k[1]; c[2] = k[2];
}
/* 1529u: a history bar's colour by level (0 fine, 1 warning, 2 critical): the bars' own green / orange / red, the
   Aqua shades before 10.10, the flat system colours after */
static void levelColour(int era, int lv, CGFloat *c) {
	static const CGFloat aqua[3][3] = {{0.20, 0.46, 0.86}, {0.94, 0.50, 0.08}, {0.85, 0.17, 0.17}},   /* UI round 7: graph columns blue */
		flat[3][3] = {{0.00, 0.478, 1.00}, {1.00, 0.58, 0.00}, {1.00, 0.23, 0.19}};
	const CGFloat *k = era <= 1 ? aqua[lv] : flat[lv];
	c[0] = k[0]; c[1] = k[1]; c[2] = k[2];
}
/* ---- 1529s (owner, 3 Dec 07:24-07:32): one look per OS X for the bars, the cards and the AirPods drawing ----
   The bars of the approved bars.html, by the running (or previewed) OS X:
     Tiger      Aqua gel capsule, green (orange / red past the warning / critical value)
     Leopard    glossy rounded bar, green, a white line under it
   1529u (on request): the Tiger and
   Leopard bars were Aqua blue in their normal range (the approved bars.html). Every OS X now fills a metric bar green
   while it is fine, orange past its warning value and red past its critical one; only the hue changed, each OS X keeps
   its gel / gloss / matte / flat texture. The load history bars under them follow the same three colours.
     Snow Leop. the AirPods bars: white track, green gradient (orange / red)
     Lion, ML   inset matte track, green
     Mavericks  light track, hairline, green
     10.10 on   flat: no border, grey track, flat green #4cd964 / orange #ff9500 / red #ff3b30
   podsbars7b (on request): the AirPods' battery bars (Acer5920GBar with tag 1)
   are 15-point capsules drawn as the Adaptive Audio capsule (podsBarDraw); every performance and metric bar keeps the
   full 14-point height on every OS X. Colours (device RGB) are the mock-ups' exact values. Before
   10.5 (no NSGradient) the vertical shades are drawn in one-point bands, so Tiger keeps its gel. */
extern void objc_msgSend_stret(void);            /* methods that return an NSRect (bounds) */
static NSRect boundsOf(id v) { return ((NSRect (*)(id, SEL))objc_msgSend_stret)(v, S("bounds")); }
static int osLook(void) {                          /* shots7f P05: the running OS X's look (a preview changes gSys.os_ver) */
	int d = liveDarwin();                          /* 8 = 10.4 ... 13 = 10.9, 14 = 10.10, 20 = 11 */
	return d >= 20 ? LK_NEW : d >= 14 ? LK_FLAT : d == 13 ? LK_MAV : d >= 11 ? LK_LION : d == 10 ? LK_SL : d == 9 ? LK_LEO : LK_TIGER;
}
static id hx(unsigned c, CGFloat a) {
	return ((id (*)(id, SEL, CGFloat, CGFloat, CGFloat, CGFloat))objc_msgSend)(C("NSColor"), S("colorWithDeviceRed:green:blue:alpha:"),
		((c >> 16) & 255) / 255.0, ((c >> 8) & 255) / 255.0, (c & 255) / 255.0, a);
}
static void pathFill(id p, id col) { m0(col, "set"); m0(p, "fill"); }
static void pathStroke(id p, id col, CGFloat w) {
	((void (*)(id, SEL, CGFloat))objc_msgSend)(p, S("setLineWidth:"), w);
	m0(col, "set");
	m0(p, "stroke");
}
static NSPoint P(CGFloat x, CGFloat y) { NSPoint p = {x, y}; return p; }
/* a rounded rectangle from arcs (10.4 has no bezierPathWithRoundedRect:xRadius:yRadius:); the radius is cut to fit */
static id rrPath(NSRect r, CGFloat rad) {
	CGFloat x0 = r.origin.x, y0 = r.origin.y, x1 = x0 + r.size.width, y1 = y0 + r.size.height;
	CGFloat m = (r.size.width < r.size.height ? r.size.width : r.size.height) / 2;
	if (rad > m) rad = m;
	if (rad <= 0.01 || r.size.width <= 0 || r.size.height <= 0)
		return ((id (*)(id, SEL, NSRect))objc_msgSend)(C("NSBezierPath"), S("bezierPathWithRect:"), r);
	id p = m0(C("NSBezierPath"), "bezierPath");
	void (*arc)(id, SEL, NSPoint, NSPoint, CGFloat) = (void (*)(id, SEL, NSPoint, NSPoint, CGFloat))objc_msgSend;
	SEL a = S("appendBezierPathWithArcFromPoint:toPoint:radius:");
	((void (*)(id, SEL, NSPoint))objc_msgSend)(p, S("moveToPoint:"), P(x0 + rad, y0));
	arc(p, a, P(x1, y0), P(x1, y1), rad);
	arc(p, a, P(x1, y1), P(x0, y1), rad);
	arc(p, a, P(x0, y1), P(x0, y0), rad);
	arc(p, a, P(x0, y0), P(x1, y0), rad);
	m0(p, "closePath");
	return p;
}
static id ovalPath(NSRect r) { return ((id (*)(id, SEL, NSRect))objc_msgSend)(C("NSBezierPath"), S("bezierPathWithOvalInRect:"), r); }
/* ---- 1529u2 (on request): section icons of the pane's own, one per kind of
   section, in the line-art style of mon_draw.c (unit square, y up, the same grey and weight), drawn with NSBezierPath
   into an NSImage at run time, so every OS X from 10.4 has them (no system artwork, no resources). Kinds below
   MON_ICON_COUNT are the shared ones (mon_icon_image). */
enum { PI_SPEAKER = MON_ICON_COUNT + 1, PI_SLIDERS, PI_NOISE, PI_PLAY, PI_NOTE, PI_BELL, PI_LINK, PI_CLOCK, PI_BT, PI_LED,
	PI_LAPTOP, PI_DOC, PI_PULSE, PI_WRENCH, PI_GAUGE, PI_KEYBOARD, PI_KEYCAP, PI_TRACKPAD, PI_BUG,
	PI_ROM, PI_BIOS, PI_BOARD, PI_MENUBAR, PI_LAYERS, PI_EQ };   /* review 2: one glyph per section */
static CGFloat gIU;                                /* the icon's size in points */
static NSPoint IP(CGFloat x, CGFloat y) { NSPoint p = {x * gIU, y * gIU}; return p; }
static NSRect IR(CGFloat x0, CGFloat y0, CGFloat x1, CGFloat y1) { return R(x0 * gIU, y0 * gIU, (x1 - x0) * gIU, (y1 - y0) * gIU); }
static id icPath(CGFloat lw) {
	id p = m0(C("NSBezierPath"), "bezierPath");
	((void (*)(id, SEL, CGFloat))objc_msgSend)(p, S("setLineWidth:"), lw);
	mLong(p, "setLineCapStyle:", 1);               /* round */
	mLong(p, "setLineJoinStyle:", 1);
	return p;
}
static void icMv(id p, CGFloat x, CGFloat y) { ((void (*)(id, SEL, NSPoint))objc_msgSend)(p, S("moveToPoint:"), IP(x, y)); }
static void icLn(id p, CGFloat x, CGFloat y) { ((void (*)(id, SEL, NSPoint))objc_msgSend)(p, S("lineToPoint:"), IP(x, y)); }
static void icArc(id p, CGFloat cx, CGFloat cy, CGFloat r, CGFloat a0, CGFloat a1, int cw) {
	((void (*)(id, SEL, NSPoint, CGFloat, CGFloat, CGFloat, BOOL))objc_msgSend)(p,
		S("appendBezierPathWithArcWithCenter:radius:startAngle:endAngle:clockwise:"), IP(cx, cy), r * gIU, a0, a1, (BOOL)cw);
}
static void icRR(id p, CGFloat x0, CGFloat y0, CGFloat x1, CGFloat y1, CGFloat rad) { m1(p, "appendBezierPath:", rrPath(IR(x0, y0, x1, y1), rad * gIU)); }
static void icOval(id p, CGFloat x0, CGFloat y0, CGFloat x1, CGFloat y1) {
	((void (*)(id, SEL, NSRect))objc_msgSend)(p, S("appendBezierPathWithOvalInRect:"), IR(x0, y0, x1, y1));
}
static void paneIconDraw(int kind, CGFloat lw) {
	id p = icPath(lw), f = icPath(lw);            /* p is stroked, f filled */
	switch (kind) {
		case PI_SPEAKER:                           /* a loudspeaker and two waves */
			icMv(f, 0.08, 0.38); icLn(f, 0.26, 0.38); icLn(f, 0.48, 0.18); icLn(f, 0.48, 0.82); icLn(f, 0.26, 0.62); icLn(f, 0.08, 0.62); m0(f, "closePath");
			icArc(p, 0.50, 0.50, 0.18, -45, 45, 0); icMv(p, 0.50 + 0.32 * 0.7071, 0.50 - 0.32 * 0.7071); icArc(p, 0.50, 0.50, 0.32, -45, 45, 0);
			break;
		case PI_SLIDERS:                           /* three mixer faders */
			for (int i = 0; i < 3; i++) {
				CGFloat x = 0.20 + i * 0.30, k = i == 1 ? 0.30 : i ? 0.62 : 0.48;
				icMv(p, x, 0.08); icLn(p, x, 0.92);
				icRR(f, x - 0.11, k - 0.07, x + 0.11, k + 0.07, 0.03);
			}
			break;
		case PI_NOISE:                             /* a head in profile with waves in front of it */
			icOval(f, 0.06, 0.34, 0.38, 0.66);
			for (int i = 0; i < 3; i++) { CGFloat r = 0.22 + i * 0.15; icMv(p, 0.22 + r * 0.8660, 0.50 - r * 0.5); icArc(p, 0.22, 0.50, r, -30, 30, 0); }
			break;
		case PI_PLAY:                              /* play / pause */
			icMv(f, 0.08, 0.18); icLn(f, 0.48, 0.50); icLn(f, 0.08, 0.82); m0(f, "closePath");
			icRR(f, 0.60, 0.18, 0.72, 0.82, 0.02); icRR(f, 0.82, 0.18, 0.94, 0.82, 0.02);
			break;
		case PI_NOTE:                              /* a pair of quavers */
			icOval(f, 0.10, 0.10, 0.36, 0.30); icOval(f, 0.60, 0.20, 0.86, 0.40);
			icMv(p, 0.34, 0.20); icLn(p, 0.34, 0.84); icLn(p, 0.84, 0.94); icLn(p, 0.84, 0.30);
			icMv(p, 0.34, 0.70); icLn(p, 0.84, 0.80);
			break;
		case PI_BELL:
			icMv(p, 0.16, 0.26); icLn(p, 0.84, 0.26); icMv(p, 0.22, 0.26); icLn(p, 0.26, 0.58);
			icArc(p, 0.50, 0.58, 0.24, 180, 0, 1); icLn(p, 0.78, 0.26);
			icOval(f, 0.41, 0.06, 0.59, 0.20); icMv(p, 0.50, 0.82); icLn(p, 0.50, 0.90);
			break;
		case PI_LINK:                              /* two chain links */
			icRR(p, 0.06, 0.30, 0.56, 0.62, 0.16); icRR(p, 0.44, 0.38, 0.94, 0.70, 0.16);
			break;
		case PI_CLOCK:
			icOval(p, 0.08, 0.08, 0.92, 0.92); icMv(p, 0.50, 0.50); icLn(p, 0.50, 0.78); icMv(p, 0.50, 0.50); icLn(p, 0.70, 0.40);
			break;
		case PI_BT:                                /* the Bluetooth rune */
			icMv(p, 0.26, 0.30); icLn(p, 0.72, 0.70); icLn(p, 0.50, 0.90); icLn(p, 0.50, 0.10); icLn(p, 0.72, 0.30); icLn(p, 0.26, 0.70);
			break;
		case PI_LED:                               /* review 2: an LED (dome, rim, two legs), not a sun */
			icMv(p, 0.30, 0.40); icLn(p, 0.30, 0.66); icArc(p, 0.50, 0.66, 0.20, 180, 0, 1); icLn(p, 0.70, 0.40);
			icRR(f, 0.22, 0.34, 0.78, 0.42, 0.02);
			icMv(p, 0.40, 0.34); icLn(p, 0.40, 0.06); icMv(p, 0.60, 0.34); icLn(p, 0.60, 0.14);
			icMv(p, 0.84, 0.80); icLn(p, 0.94, 0.88); icMv(p, 0.86, 0.62); icLn(p, 0.97, 0.62);
			break;
		case PI_ROM:                               /* review 2: firmware, a chip with a notch and legs on two sides */
			icRR(p, 0.26, 0.08, 0.74, 0.92, 0.04);
			icMv(p, 0.42, 0.92); icArc(p, 0.50, 0.92, 0.08, 180, 360, 0);
			for (int i = 0; i < 4; i++) { CGFloat y = 0.20 + i * 0.20; icMv(p, 0.08, y); icLn(p, 0.26, y); icMv(p, 0.74, y); icLn(p, 0.92, y); }
			icRR(f, 0.36, 0.30, 0.64, 0.42, 0.02);
			break;
		case PI_BIOS:                              /* review 2: BIOS setup, a screen with a menu and its highlighted row */
			icRR(p, 0.06, 0.12, 0.94, 0.88, 0.06);
			icRR(f, 0.16, 0.62, 0.84, 0.74, 0.02);
			icMv(p, 0.18, 0.46); icLn(p, 0.70, 0.46); icMv(p, 0.18, 0.28); icLn(p, 0.56, 0.28);
			break;
		case PI_BOARD:                             /* review 2: the embedded controller, a small board with a chip and traces */
			icRR(p, 0.06, 0.06, 0.94, 0.94, 0.10);
			icRR(f, 0.36, 0.36, 0.64, 0.64, 0.03);
			icMv(p, 0.50, 0.64); icLn(p, 0.50, 0.82); icMv(p, 0.64, 0.50); icLn(p, 0.82, 0.50);
			icMv(p, 0.36, 0.50); icLn(p, 0.20, 0.50); icLn(p, 0.20, 0.24);
			icOval(f, 0.76, 0.76, 0.88, 0.88); icOval(f, 0.14, 0.16, 0.26, 0.28);
			break;
		case PI_MENUBAR:                           /* review 2: the menu bar icon, a screen's menu bar with a menu open */
			icRR(p, 0.04, 0.10, 0.96, 0.90, 0.06);
			icRR(f, 0.04, 0.72, 0.96, 0.90, 0.06);
			icRR(p, 0.56, 0.34, 0.86, 0.72, 0.02);
			icMv(p, 0.62, 0.60); icLn(p, 0.80, 0.60); icMv(p, 0.62, 0.47); icLn(p, 0.76, 0.47);
			break;
		case PI_LAYERS:                            /* review 2: the boot chain, stages stacked on each other */
			for (int i = 0; i < 3; i++) {
				CGFloat c = 0.30 + i * 0.20;
				icMv(p, 0.08, c); icLn(p, 0.50, c + 0.14); icLn(p, 0.92, c); icLn(p, 0.50, c - 0.14); m0(p, "closePath");
			}
			break;
		case PI_EQ:                                /* review 2: sound effects, equaliser bars */
			for (int i = 0; i < 5; i++) {
				static const CGFloat h[5] = {0.40, 0.72, 0.56, 0.86, 0.48};
				icRR(f, 0.06 + i * 0.185, 0.08, 0.20 + i * 0.185, 0.08 + h[i], 0.02);
			}
			break;
		case PI_LAPTOP:                            /* an open laptop */
			icRR(p, 0.16, 0.34, 0.84, 0.84, 0.05);
			icMv(p, 0.04, 0.20); icLn(p, 0.96, 0.20); icLn(p, 0.88, 0.30); icLn(p, 0.12, 0.30); m0(p, "closePath");
			break;
		case PI_DOC:                               /* a window: the software */
			icRR(p, 0.08, 0.14, 0.92, 0.86, 0.08); icMv(p, 0.08, 0.68); icLn(p, 0.92, 0.68);
			icOval(f, 0.16, 0.73, 0.24, 0.81); icOval(f, 0.28, 0.73, 0.36, 0.81);
			break;
		case PI_PULSE:                             /* activity: a pulse line */
			icMv(p, 0.04, 0.48); icLn(p, 0.28, 0.48); icLn(p, 0.38, 0.80); icLn(p, 0.54, 0.18); icLn(p, 0.64, 0.48); icLn(p, 0.96, 0.48);
			break;
		case PI_WRENCH:                            /* an open-ended spanner */
			/* 1529v (on request): the outline of a real spanner, a rounded handle and a flat-jawed head */
			{
				static const CGFloat sp[][2] = {{0.100, 0.199}, {0.085, 0.177}, {0.080, 0.150}, {0.085, 0.123}, {0.100, 0.100}, {0.123, 0.085}, {0.150, 0.080}, {0.177, 0.085}, {0.199, 0.100}, {0.594, 0.495}, {0.723, 0.499}, {0.857, 0.574}, {0.920, 0.696}, {0.864, 0.752}, {0.732, 0.620}, {0.620, 0.732}, {0.752, 0.864}, {0.696, 0.920}, {0.574, 0.857}, {0.499, 0.723}, {0.495, 0.594}};
				icMv(p, sp[0][0], sp[0][1]);
				for (int i = 1; i < (int)(sizeof(sp) / sizeof(sp[0])); i++) icLn(p, sp[i][0], sp[i][1]);
				m0(p, "closePath");
			}
			break;
		case PI_GAUGE:                             /* a speedometer */
			icArc(p, 0.50, 0.36, 0.42, 200, -20, 1); icMv(p, 0.50, 0.36); icLn(p, 0.74, 0.62); icOval(f, 0.43, 0.29, 0.57, 0.43);
			break;
		case PI_KEYBOARD:                          /* a keyboard: rows of keys and the space bar */
			icRR(p, 0.04, 0.22, 0.96, 0.78, 0.08);
			for (int r = 0; r < 2; r++)
				for (int c = 0; c < 4; c++)
					icRR(f, 0.14 + c * 0.20, 0.54 + r * -0.14 + 0.04, 0.24 + c * 0.20, 0.62 + r * -0.14 + 0.04, 0.01);
			icRR(f, 0.26, 0.30, 0.74, 0.37, 0.01);
			break;
		case PI_KEYCAP:                            /* one key with a star: a launch key */
			icRR(p, 0.10, 0.10, 0.90, 0.90, 0.16);
			for (int i = 0; i < 5; i++) {
				static const CGFloat st[10][2] = {{0.50, 0.76}, {0.57, 0.59}, {0.75, 0.58}, {0.61, 0.46}, {0.66, 0.28}, {0.50, 0.38},
					{0.34, 0.28}, {0.39, 0.46}, {0.25, 0.58}, {0.43, 0.59}};
				if (!i) icMv(f, st[0][0], st[0][1]);
				icLn(f, st[2 * i + 1][0], st[2 * i + 1][1]); icLn(f, st[(2 * i + 2) % 10][0], st[(2 * i + 2) % 10][1]);
			}
			m0(f, "closePath");
			break;
		case PI_TRACKPAD:                          /* a touchpad with its two buttons */
			icRR(p, 0.14, 0.08, 0.86, 0.92, 0.10); icMv(p, 0.14, 0.32); icLn(p, 0.86, 0.32); icMv(p, 0.50, 0.08); icLn(p, 0.50, 0.32);
			break;
		case PI_BUG:                               /* Debug: a beetle */
			icOval(p, 0.30, 0.14, 0.70, 0.70); icOval(f, 0.38, 0.66, 0.62, 0.86); icMv(p, 0.50, 0.66); icLn(p, 0.50, 0.14);
			for (int i = 0; i < 3; i++) { CGFloat y = 0.28 + i * 0.16; icMv(p, 0.30, y); icLn(p, 0.10, y - 0.06 + i * 0.06); icMv(p, 0.70, y); icLn(p, 0.90, y - 0.06 + i * 0.06); }
			break;
		default: break;
	}
	m0(p, "stroke");
	m0(f, "fill");
}
static id paneIcon(int kind, CGFloat size, CGFloat w) {   /* +1 */
	if (kind < (int)MON_ICON_COUNT)
		return (id)mon_icon_image(kind, size, w);
	id img = ((id (*)(id, SEL, NSSize))objc_msgSend)(m0(C("NSImage"), "alloc"), S("initWithSize:"), (NSSize){size, size});
	if (!img)
		return 0;
	gIU = size;
	MonHi hi;
	mon_hi_begin(&hi, img);
	do {
		m0(white(w, 1.0), "set");
		paneIconDraw(kind, size >= 32.0 ? size / 13.0 : size >= 14.0 ? 1.15 : 1.0);
	} while (mon_hi_next(&hi));
	return img;
}
typedef struct { unsigned c; CGFloat a, at; } GStop;
static id gradMake(const GStop *s, int n, CGFloat alpha) {     /* +1, 0 before 10.5 */
	id gc = C("NSGradient"), cols[8];
	CGFloat loc[8];
	if (!gc || n < 2 || n > 8)
		return 0;
	for (int i = 0; i < n; i++) {
		cols[i] = hx(s[i].c, s[i].a * alpha);
		loc[i] = s[i].at;
	}
	id arr = ((id (*)(id, SEL, id *, unsigned long))objc_msgSend)(C("NSArray"), S("arrayWithObjects:count:"), cols, (unsigned long)n);
	return ((id (*)(id, SEL, id, const CGFloat *, id))objc_msgSend)(m0(gc, "alloc"), S("initWithColors:atLocations:colorSpace:"),
		arr, loc, m0(C("NSColorSpace"), "deviceRGBColorSpace"));
}
static void stopAt(const GStop *s, int n, CGFloat t, CGFloat alpha, CGFloat *o) {   /* the colour at t (0 - 1) */
	int i = 0;
	while (i < n - 2 && t > s[i + 1].at)
		i++;
	CGFloat span = s[i + 1].at - s[i].at, f = span > 0 ? (t - s[i].at) / span : 0;
	if (f < 0) f = 0;
	if (f > 1) f = 1;
	for (int k = 0; k < 3; k++) {
		CGFloat a = ((s[i].c >> (16 - 8 * k)) & 255) / 255.0, b = ((s[i + 1].c >> (16 - 8 * k)) & 255) / 255.0;
		o[k] = a + (b - a) * f;
	}
	o[3] = (s[i].a + (s[i + 1].a - s[i].a) * f) * alpha;
}
/* path filled with a linear shade from a to b (user space). Without NSGradient (10.4): a vertical shade in one-point
   bands, any other one as its middle colour. */
static void gradLine(id path, const GStop *s, int n, CGFloat alpha, NSPoint a, NSPoint b) {
	id g = gradMake(s, n, alpha);
	m0(C("NSGraphicsContext"), "saveGraphicsState");
	m0(path, "addClip");
	if (g) {
		((void (*)(id, SEL, NSPoint, NSPoint, unsigned long))objc_msgSend)(g, S("drawFromPoint:toPoint:options:"), a, b, 3UL);
		m0(g, "release");
	} else if (a.x == b.x && a.y != b.y) {
		CGFloat lo = a.y < b.y ? a.y : b.y, hi = a.y < b.y ? b.y : a.y, c[4];
		NSRect pb = ((NSRect (*)(id, SEL))objc_msgSend_stret)(path, S("bounds"));
		for (CGFloat y = pb.origin.y; y < pb.origin.y + pb.size.height; y += 1.0) {
			CGFloat t = (y + 0.5 - lo) / (hi - lo);
			stopAt(s, n, a.y < b.y ? t : 1 - t, alpha, c);
			m0(((id (*)(id, SEL, CGFloat, CGFloat, CGFloat, CGFloat))objc_msgSend)(C("NSColor"),
				S("colorWithDeviceRed:green:blue:alpha:"), c[0], c[1], c[2], c[3]), "set");
			fillR(R(pb.origin.x, y, pb.size.width, 1.0));
		}
	} else {
		CGFloat c[4];
		stopAt(s, n, 0.5, alpha, c);
		m0(((id (*)(id, SEL, CGFloat, CGFloat, CGFloat, CGFloat))objc_msgSend)(C("NSColor"),
			S("colorWithDeviceRed:green:blue:alpha:"), c[0], c[1], c[2], c[3]), "set");
		m0(path, "fill");
	}
	m0(C("NSGraphicsContext"), "restoreGraphicsState");
}
/* SVG paint servers in the path's bounding box units (gradientUnits objectBoundingBox): linear (x1 y1 x2 y2) or radial
   (cx cy r, focus at the centre). 10.4: the middle colour. */
static void gradBox(id path, const GStop *s, int n, CGFloat alpha, int radial, CGFloat x1, CGFloat y1, CGFloat x2, CGFloat y2) {
	id g = gradMake(s, n, alpha);
	if (!g) {
		CGFloat c[4];
		stopAt(s, n, radial ? 0.4 : 0.5, alpha, c);
		m0(((id (*)(id, SEL, CGFloat, CGFloat, CGFloat, CGFloat))objc_msgSend)(C("NSColor"),
			S("colorWithDeviceRed:green:blue:alpha:"), c[0], c[1], c[2], c[3]), "set");
		m0(path, "fill");
		return;
	}
	NSRect bb = ((NSRect (*)(id, SEL))objc_msgSend_stret)(path, S("bounds"));
	m0(C("NSGraphicsContext"), "saveGraphicsState");
	m0(path, "addClip");
	id t = m0(C("NSAffineTransform"), "transform");
	((void (*)(id, SEL, CGFloat, CGFloat))objc_msgSend)(t, S("translateXBy:yBy:"), bb.origin.x, bb.origin.y);
	((void (*)(id, SEL, CGFloat, CGFloat))objc_msgSend)(t, S("scaleXBy:yBy:"), bb.size.width > 0 ? bb.size.width : 1, bb.size.height > 0 ? bb.size.height : 1);
	m0(t, "concat");
	if (radial)
		((void (*)(id, SEL, NSPoint, CGFloat, NSPoint, CGFloat, unsigned long))objc_msgSend)(g,
			S("drawFromCenter:radius:toCenter:radius:options:"), P(x1, y1), 0.0, P(x1, y1), x2, 3UL);
	else
		((void (*)(id, SEL, NSPoint, NSPoint, unsigned long))objc_msgSend)(g, S("drawFromPoint:toPoint:options:"), P(x1, y1), P(x2, y2), 3UL);
	m0(C("NSGraphicsContext"), "restoreGraphicsState");
	m0(g, "release");
}

/* -- the bars (class Acer5920GBar, an NSLevelIndicator: tag 1 = an AirPods mini bar) -- */
static const GStop kBarTiger[3][4] = {
	{{0xd2f5c4, 1, 0}, {0x8edb74, 1, .45}, {0x3fae2a, 1, .5}, {0x76d05c, 1, 1}},   /* 1529u: green gel (was blue) */
	{{0xffe0b8, 1, 0}, {0xffb05a, 1, .45}, {0xf07b00, 1, .5}, {0xffa94a, 1, 1}},
	{{0xffc7c7, 1, 0}, {0xff6b6b, 1, .45}, {0xd81c1c, 1, .5}, {0xff5a5a, 1, 1}}};
static const GStop kBarLeo[3][4] = {
	{{0xb6e8a4, 1, 0}, {0x72c95c, 1, .5}, {0x4fb33a, 1, .51}, {0x74cc5e, 1, 1}},   /* 1529u: green gloss (was blue) */
	{{0xffd39a, 1, 0}, {0xf9a23f, 1, .5}, {0xe8860f, 1, .51}, {0xf5a446, 1, 1}},
	{{0xffb0b0, 1, 0}, {0xee5050, 1, .5}, {0xd22d2d, 1, .51}, {0xea5555, 1, 1}}};
static const unsigned kBar2[3][3][2] = {         /* Snow Leopard, Lion / Mountain Lion, Mavericks: top, bottom */
	{{0x8fe07a, 0x3fae2a}, {0xffb36b, 0xf07f15}, {0xff8f8f, 0xd92b2b}},
	{{0x9fe08f, 0x58bd44}, {0xffc27f, 0xf28b22}, {0xff9a9a, 0xdf3a3a}},
	{{0x7fd86c, 0x5cc84a}, {0xffb15c, 0xf7962f}, {0xff7b7b, 0xf04848}}};
static const unsigned kBarFlat[3] = {0x4cd964, 0xff9500, 0xff3b30};
static void vshade(id path, unsigned top, unsigned bottom, CGFloat y0, CGFloat y1) {
	GStop s[2] = {{top, 1, 0}, {bottom, 1, 1}};
	gradLine(path, s, 2, 1.0, P(0, y0), P(0, y1));
}
static void podsBarDraw(id self, NSRect bd, int lk, int dk, double f, int lv);
static void barDraw(id self, SEL _cmd, NSRect dirty) {
	NSRect bd = boundsOf(self);
	CGFloat W = bd.size.width, H = bd.size.height;
	int mini = (int)(mGetLong(self, "tag") & 1), lk = osLook(), dk = isDark(self);   /* tag 1: podsBarDraw */
	double v = mGetDouble(self, "doubleValue"), lo = mGetDouble(self, "minValue"), hi = mGetDouble(self, "maxValue");
	double wv = mGetDouble(self, "warningValue"), cv = mGetDouble(self, "criticalValue");
	double f = hi > lo ? (v - lo) / (hi - lo) : 0;
	if (f < 0) f = 0;
	if (f > 1) f = 1;
	int lv = 0;                                    /* as NSLevelIndicator: critical above warning = high is bad */
	if (cv > wv)
		lv = v >= cv ? 2 : v >= wv ? 1 : 0;
	else if (cv < wv)
		lv = v <= cv ? 2 : v <= wv ? 1 : 0;
	if (mini) {                                    /* podsbars7b: the AirPods battery capsule */
		podsBarDraw(self, bd, lk, dk, f, lv);
		return;
	}
	CGFloat th = 14, ty = (CGFloat)(int)((H - th) / 2);
	NSRect tr = R(0.5, ty + 0.5, W - 1, th - 1), in = R(1, ty + 1, W - 2, th - 2);
	NSRect fr = R(1, ty + 1, (W - 2) * f, th - 2);
	switch (lk) {
	case LK_TIGER: {
		CGFloat rad = th / 2;
		GStop bg[3] = {{0xcfcfcf, 1, 0}, {0xffffff, 1, .6}, {0xe6e6e6, 1, 1}};
		gradLine(rrPath(in, rad - 1), bg, 3, 1.0, P(0, in.origin.y), P(0, in.origin.y + in.size.height));
		if (fr.size.width >= 2 * (rad - 1))      /* shots7f P56: no sliver near 0 % */
			gradLine(rrPath(fr, rad - 1), kBarTiger[lv], 4, 1.0, P(0, fr.origin.y), P(0, fr.origin.y + fr.size.height));
		pathStroke(rrPath(tr, rad - 0.5), hx(0x6d6d6d, 1), 1.0);
		break;
	}
	case LK_LEO: {
		pathStroke(rrPath(R(0.5, ty + 1.5, W - 1, th - 1), 4), hx(0xffffff, 0.7), 1.0);   /* the white line under it */
		id ip = rrPath(in, 3);
		vshade(ip, 0xbdbdbd, 0xf4f4f4, in.origin.y, in.origin.y + in.size.height);
		if (fr.size.width >= 6) {                  /* shots7f P56 */
			m0(C("NSGraphicsContext"), "saveGraphicsState");
			m0(ip, "addClip");
			gradLine(((id (*)(id, SEL, NSRect))objc_msgSend)(C("NSBezierPath"), S("bezierPathWithRect:"), fr), kBarLeo[lv], 4, 1.0,
				P(0, fr.origin.y), P(0, fr.origin.y + fr.size.height));
			m0(C("NSGraphicsContext"), "restoreGraphicsState");
		}
		pathStroke(rrPath(tr, 3.5), hx(0x7a7a7a, 1), 1.0);
		break;
	}
	case LK_SL: case LK_LION: case LK_MAV: {
		int k = lk == LK_SL ? 0 : lk == LK_LION ? 1 : 2;
		static const unsigned border[3] = {0x8a8a8a, 0x9b9b9b, 0xb2b2b2};
		static const CGFloat rad[3] = {3, 4, 4};
		id ip = rrPath(in, rad[k] - 1);
		if (k == 1) {
			vshade(ip, 0xdcdcdc, 0xf7f7f7, in.origin.y, in.origin.y + in.size.height);
			m0(C("NSGraphicsContext"), "saveGraphicsState");   /* the inset shadow: 1 px down, 2 px soft */
			m0(ip, "addClip");
			m0(hx(0x000000, 0.20), "set");
			fillR(R(in.origin.x, in.origin.y, in.size.width, 1));
			m0(hx(0x000000, 0.08), "set");
			fillR(R(in.origin.x, in.origin.y + 1, in.size.width, 1));
			m0(C("NSGraphicsContext"), "restoreGraphicsState");
		} else
			pathFill(ip, hx(k == 0 ? 0xffffff : 0xf9f9f9, 1));
		if (fr.size.width >= 2 * (rad[k] - 1)) {   /* shots7f P56 */
			m0(C("NSGraphicsContext"), "saveGraphicsState");
			m0(ip, "addClip");
			vshade(k == 0 ? ((id (*)(id, SEL, NSRect))objc_msgSend)(C("NSBezierPath"), S("bezierPathWithRect:"), fr) : rrPath(fr, rad[k] - 1),
				kBar2[k][lv][0], kBar2[k][lv][1], fr.origin.y, fr.origin.y + fr.size.height);
			m0(C("NSGraphicsContext"), "restoreGraphicsState");
		}
		pathStroke(rrPath(tr, rad[k] - 0.5), hx(border[k], 1), 1.0);
		break;
	}
	default: {                                     /* 10.10 and later: flat, no border */
		NSRect t = R(0, ty, W, th), fl = R(0, ty, W * f, th);
		int th4 = th4On(self);                     /* acer-tahoe4: the glass is the track */
		CGFloat rad = lk == LK_NEW ? th / 2 : 4;   /* acer-tahoe2; acer-osgeo1: a capsule from 11 (Big Sur's level indicators) */
		int th3 = paneDarwin() >= 25;              /* acer-tahoe3 */
		if (!th4) pathFill(rrPath(t, rad), th3 ? th3Fill(dk) : modern() ? m0(C("NSColor"), "separatorColor") :   /* pvxps1: dynamic, resolved when drawn (modern() = 10.14, as separatorColor) */
			dk ? hx(0xffffff, 0.16) : hx(0xdcdcdc, 1));
		if (fl.size.width >= 2 * rad) {          /* shots7f P56 */
			pathFill(rrPath(fl, rad), hx(kBarFlat[lv], 1));
			if (th3)
				th3Rim(fl, rad, dk, ((BOOL (*)(id, SEL))objc_msgSend)(self, S("isFlipped")) != 0);
		}
		break;
	}
	}
}
static void barNudge(id self, SEL _cmd, id cell) { mBool(self, "setNeedsDisplay:", 1); }   /* updateCell: and the like */
/* -- podslook7b (on request): the Adaptive Audio level, class
   Acer5920GLevelCell, an NSSliderCell (value, keyboard, accessibility, target and action stay the system's). Control
   Center's volume look: a 22-point capsule filled from the left to the knob's far side, a small inset knob, a dot at
   the middle stop. The fill is the pane's bar green for the running OS X (the battery bars' gel / gloss / flat green:
   the pane keeps levels green and never uses the accent colour for one); the track a quiet grey, a faint white in
   Dark Mode. The bar, knob and knob thickness are this geometry, so AppKit's tracking matches the drawing. Dimmed when
   disabled. Bezier paths only (sharp at any scale). */
#define LV_H 22.0
static BOOL lvOn(id self) { return ((BOOL (*)(id, SEL))objc_msgSend)(self, S("isEnabled")); }
static NSRect lvTrack(id self) {
	id cv = m0(self, "controlView");
	NSRect b = cv ? boundsOf(cv) : R(0, 0, 0, 0);
	return R(b.origin.x + 1, b.origin.y + (CGFloat)(int)((b.size.height - LV_H) / 2), b.size.width - 2, LV_H);
}
static NSRect lvKnob(id self, SEL _cmd, BOOL flipped) {
	NSRect t = lvTrack(self);
	double lo = mGetDouble(self, "minValue"), hi = mGetDouble(self, "maxValue"), v = mGetDouble(self, "doubleValue");
	double f = hi > lo ? (v - lo) / (hi - lo) : 0;
	if (f < 0) f = 0;
	if (f > 1) f = 1;
	return R(t.origin.x + (CGFloat)((t.size.width - LV_H) * f), t.origin.y, LV_H, LV_H);
}
static NSRect lvBar(id self, SEL _cmd, BOOL flipped) { return lvTrack(self); }
static CGFloat lvThick(id self, SEL _cmd) { return LV_H; }
static void lvDrawBar(id self, SEL _cmd, NSRect r, BOOL flipped) {
	id cv = m0(self, "controlView");
	NSRect t = lvTrack(self), k = lvKnob(self, _cmd, flipped);
	int lk = osLook(), dk = cv ? isDark(cv) : 0, on = lvOn(self) != 0;
	CGFloat a = on ? 1.0 : 0.45, rad = LV_H / 2;
	NSPoint top = P(0, flipped ? t.origin.y : t.origin.y + t.size.height), bot = P(0, flipped ? t.origin.y + t.size.height : t.origin.y);
	id tp = rrPath(t, rad);
	int aqua = lk < LK_FLAT && !dk;
	if (aqua) {                                    /* Tiger to Mavericks: an inset grey channel */
		GStop s[2] = {{0xc6c6c6, 1, 0}, {0xe6e6e6, 1, 1}};
		gradLine(tp, s, 2, on ? 1.0 : 0.6, top, bot);
	} else
		pathFill(tp, dk ? hx(0xffffff, on ? 0.16 : 0.10) : hx(0x000000, on ? 0.10 : 0.06));
	NSRect fr = R(t.origin.x, t.origin.y, k.origin.x + k.size.width - t.origin.x, t.size.height);
	id fp = rrPath(fr, rad);
	/* podsneutral7b (on request): Control Center's neutral fill, not a level colour */
	if (dk)
		pathFill(fp, hx(0xf2f2f2, 0.92 * a));
	else if (aqua) {
		GStop s[2] = {{0xffffff, 1, 0}, {0xf1f1f1, 1, 1}};
		gradLine(fp, s, 2, a, top, bot);
	} else
		pathFill(fp, hx(0xffffff, a));
	if (!dk)                                       /* the fill's edge, so white reads on the light card */
		pathStroke(rrPath(R(fr.origin.x + 0.5, fr.origin.y + 0.5, fr.size.width - 1, fr.size.height - 1), rad - 0.5), hx(0x000000, 0.18 * a), 1.0);
	{   /* the middle stop (Apple's 0 / 50 / 100): a dot, light on the green, grey on the track */
		CGFloat mx = t.origin.x + LV_H / 2 + (t.size.width - LV_H) / 2, my = t.origin.y + LV_H / 2;
		int lit = mx < fr.origin.x + fr.size.width - LV_H;
		pathFill(ovalPath(R(mx - 1.5, my - 1.5, 3, 3)), lit ? hx(0x000000, (dk ? 0.35 : 0.22) * a) : dk ? hx(0xffffff, 0.30 * a) : hx(0x000000, 0.22 * a));
	}
	if (aqua)                                      /* the channel's hairline over both */
		pathStroke(rrPath(R(t.origin.x + 0.5, t.origin.y + 0.5, t.size.width - 1, t.size.height - 1), rad - 0.5), hx(0x000000, 0.25 * a), 1.0);
}
static void lvDrawKnob(id self, SEL _cmd, NSRect k) {
	id cv = m0(self, "controlView");
	int dk = cv ? isDark(cv) : 0, on = lvOn(self) != 0;
	NSRect c = R(k.origin.x + 2.5, k.origin.y + 2.5, k.size.width - 5, k.size.height - 5);
	pathFill(ovalPath(c), hx(dk ? 0xf2f2f2 : 0xffffff, on ? 1.0 : 0.75));
	pathStroke(ovalPath(c), hx(0x000000, on ? 0.28 : 0.14), 1.0);   /* podsneutral7b: the knob shows on the light fill */
}
/* -- podsbars7b (on request): an AirPods battery bar (Acer5920GBar tag 1)
   as the Adaptive Audio capsule: PB_H points tall, fully rounded; the inset grey channel with a hairline up to
   Mavericks, 10 % black on 10.10+, 16 % white in Dark Mode; filled from the left in the OS X's bar green, orange under
   20 %, red under 10 % (lv, as before). The fill is clipped to the channel, so a low value keeps the capsule's end. */
#define PB_H 15.0
static void podsBarDraw(id self, NSRect bd, int lk, int dk, double f, int lv) {
	NSRect t = R(bd.origin.x, bd.origin.y + (CGFloat)(int)((bd.size.height - PB_H) / 2), bd.size.width, PB_H);
	CGFloat rad = PB_H / 2, fw = (CGFloat)(t.size.width * f);
	int flip = ((BOOL (*)(id, SEL))objc_msgSend)(self, S("isFlipped")) != 0;
	NSPoint top = P(0, flip ? t.origin.y : t.origin.y + t.size.height), bot = P(0, flip ? t.origin.y + t.size.height : t.origin.y);
	id tp = rrPath(t, rad);
	int aqua = lk < LK_FLAT && !dk;
	if (aqua) {
		GStop s[2] = {{0xc6c6c6, 1, 0}, {0xe6e6e6, 1, 1}};
		gradLine(tp, s, 2, 1.0, top, bot);
	} else
		pathFill(tp, dk ? hx(0xffffff, 0.16) : hx(0x000000, 0.10));
	if (fw > 0.5) {
		NSRect fr = R(t.origin.x, t.origin.y, fw, t.size.height);
		id fp = rrPath(fr, fw / 2 < rad ? fw / 2 : rad);
		m0(C("NSGraphicsContext"), "saveGraphicsState");
		m0(tp, "addClip");
		switch (lk) {
		case LK_TIGER: gradLine(fp, kBarTiger[lv], 4, 1.0, top, bot); break;
		case LK_LEO:   gradLine(fp, kBarLeo[lv], 4, 1.0, top, bot); break;
		case LK_SL: case LK_LION: case LK_MAV: {
			int i = lk == LK_SL ? 0 : lk == LK_LION ? 1 : 2;
			GStop s[2] = {{kBar2[i][lv][0], 1, 0}, {kBar2[i][lv][1], 1, 1}};
			gradLine(fp, s, 2, 1.0, top, bot);
			break;
		}
		default: pathFill(fp, hx(kBarFlat[lv], 1.0)); break;
		}
		m0(C("NSGraphicsContext"), "restoreGraphicsState");
	}
	if (aqua)
		pathStroke(rrPath(R(t.origin.x + 0.5, t.origin.y + 0.5, t.size.width - 1, t.size.height - 1), rad - 0.5), hx(0x000000, 0.25), 1.0);
}
static BOOL no(id self, SEL _cmd) { return 0; }

/* -- the cards (class Acer5920GCard; Acer5920GCardHi = the AirPods header, shaded on the Aqua looks) -- */
static int ui7iIsCard(id v);
/* acer-tahoe2: a view's corner radius on Tahoe, concentric with the card it sits in (dflt outside a card) */
static CGFloat th2Nested(id v, CGFloat dflt) {
	id sv = m0(v, "superview");
	for (int up = 0; up < 3 && sv && !ui7iIsCard(sv); up++) {   /* acer-tahoe4: through a glass well to its card */
		v = sv;
		sv = m0(sv, "superview");
	}
	if (!sv || !ui7iIsCard(sv))
		return dflt;
	NSRect f = ((NSRect (*)(id, SEL))objc_msgSend_stret)(v, S("frame")), b = boundsOf(sv);
	CGFloat g = f.origin.x, t;
	if ((t = f.origin.y) < g) g = t;
	if ((t = b.size.width - f.origin.x - f.size.width) < g) g = t;
	if ((t = b.size.height - f.origin.y - f.size.height) < g) g = t;
	return (CGFloat)uiThConcentric(uiOsCardRadius(paneDarwin()), g, 4);   /* acer-osgeo1: the shown release's card */
}
static void cardDraw(id self, SEL _cmd, NSRect dirty) {
	NSRect bd = boundsOf(self);
	CGFloat W = bd.size.width, H = bd.size.height;
	int lk = osLook(), hiCard = m0(self, "class") == C("Acer5920GCardHi");
	NSRect o = R(0.5, 0.5, W - 1, H - 1);
	int th2 = paneDarwin() >= 25, th2Line = !th2 || uiThA11y(UI_TH_INCREASE_CONTRAST);   /* acer-tahoe2: System Settings' grouped sections */
	if (isDark(self)) {                            /* 10.14+: as 2.7 (a faint light fill and hairline) */
		id p = rrPath(o, paneDarwin() >= 20 ? uiOsCardRadius(paneDarwin()) : 6);   /* acer-osgeo1 */
		pathFill(p, greyA(1.0, hiCard ? 0.08 : 0.055));
		if (th2Line)
			pathStroke(p, greyA(1.0, 0.10), 1.0);
		return;
	}
	static const CGFloat rad[7] = {3, 5, 6, 5, 5, 6, 8};
	static const CGFloat fillA[7] = {0.040, 0.045, 0.45, 0.030, 0.38, 0.50, 0.50};   /* black for Tiger, Leopard, Lion */
	static const CGFloat edgeA[7] = {0.24, 0.17, 0.20, 0.15, 0.12, 0.13, 0.11};
	id p = rrPath(o, paneDarwin() >= 20 ? uiOsCardRadius(paneDarwin()) : rad[lk]);   /* acer-osgeo1: 8 on 11-12, 10 on 13-15, 12 on 26 */
	if (hiCard && lk <= LK_MAV)                     /* the mock-up's header: #fafafa to #ececec */
		vshade(p, 0xfafafa, 0xececec, 0, H);
	else if (hiCard)
		pathFill(p, hx(0xf6f6f6, 0.92));
	else
		pathFill(p, (lk == LK_TIGER || lk == LK_LEO || lk == LK_LION) ? greyA(0.0, fillA[lk]) : greyA(1.0, fillA[lk]));
	if (lk == LK_SL || lk == LK_LION || lk == LK_TIGER) {   /* the inset line under the top edge */
		m0(C("NSGraphicsContext"), "saveGraphicsState");
		m0(p, "addClip");
		m0(greyA(0.0, lk == LK_LION ? 0.07 : 0.05), "set");
		fillR(R(1, 1, W - 2, 1));
		m0(C("NSGraphicsContext"), "restoreGraphicsState");
	}
	if (lk == LK_TIGER) {                          /* Aqua: a light line along the bottom edge */
		m0(greyA(1.0, 0.6), "set");
		fillR(R(rad[lk], H - 1, W - 2 * rad[lk], 1));
	}
	if (th2Line)
		pathStroke(p, greyA(0.0, edgeA[lk]), 1.0);
}

/* -- the AirPods Pro 3 (pods/final.svg, approved 3 Dec 07:32), drawn from its own path data: class Acer5920GPodArt,
      flipped, 176 x 112 points = the SVG's viewBox. NSGradient from 10.5, plain fills on 10.4. -- */
static int pnum(const char **s, CGFloat *out) {
	const char *p = *s;
	while (*p == ' ' || *p == ',')
		p++;
	int neg = 0;
	if (*p == '-') { neg = 1; p++; } else if (*p == '+') p++;
	if (!((*p >= '0' && *p <= '9') || *p == '.'))
		return 0;
	CGFloat v = 0, f = 0.1;
	while (*p >= '0' && *p <= '9') v = v * 10 + (*p++ - '0');
	if (*p == '.') { p++; while (*p >= '0' && *p <= '9') { v += (*p++ - '0') * f; f *= 0.1; } }
	*out = neg ? -v : v;
	*s = p;
	return 1;
}
static id svgPath(const char *d) {                /* absolute M L H V C Q Z (all final.svg uses) */
	id p = m0(C("NSBezierPath"), "bezierPath");
	CGFloat cx = 0, cy = 0, a[6];
	char cmd = 0;
	void (*pt)(id, SEL, NSPoint) = (void (*)(id, SEL, NSPoint))objc_msgSend;
	void (*cu)(id, SEL, NSPoint, NSPoint, NSPoint) = (void (*)(id, SEL, NSPoint, NSPoint, NSPoint))objc_msgSend;
	while (*d) {
		while (*d == ' ' || *d == ',')
			d++;
		if (!*d)
			break;
		if ((*d >= 'A' && *d <= 'Z'))
			cmd = *d++;
		int n = cmd == 'C' ? 6 : cmd == 'Q' ? 4 : (cmd == 'H' || cmd == 'V') ? 1 : cmd == 'Z' ? 0 : 2;
		int ok = 1;
		for (int i = 0; i < n && ok; i++)
			ok = pnum(&d, &a[i]);
		if (!ok)
			break;
		switch (cmd) {
		case 'M': pt(p, S("moveToPoint:"), P(a[0], a[1])); cx = a[0]; cy = a[1]; cmd = 'L'; break;
		case 'L': pt(p, S("lineToPoint:"), P(a[0], a[1])); cx = a[0]; cy = a[1]; break;
		case 'H': pt(p, S("lineToPoint:"), P(a[0], cy)); cx = a[0]; break;
		case 'V': pt(p, S("lineToPoint:"), P(cx, a[0])); cy = a[0]; break;
		case 'C': cu(p, S("curveToPoint:controlPoint1:controlPoint2:"), P(a[4], a[5]), P(a[0], a[1]), P(a[2], a[3])); cx = a[4]; cy = a[5]; break;
		case 'Q':                                  /* quadratic as the cubic it equals */
			cu(p, S("curveToPoint:controlPoint1:controlPoint2:"), P(a[2], a[3]),
				P(cx + 2.0 / 3 * (a[0] - cx), cy + 2.0 / 3 * (a[1] - cy)), P(a[2] + 2.0 / 3 * (a[0] - a[2]), a[3] + 2.0 / 3 * (a[1] - a[3])));
			cx = a[2]; cy = a[3];
			break;
		case 'Z': m0(p, "closePath"); break;
		default: return p;
		}
	}
	return p;
}
static void xf(CGFloat tx, CGFloat ty, CGFloat sx, CGFloat sy, CGFloat deg) {   /* SVG translate scale rotate, concatenated */
	id t = m0(C("NSAffineTransform"), "transform");
	((void (*)(id, SEL, CGFloat, CGFloat))objc_msgSend)(t, S("translateXBy:yBy:"), tx, ty);
	((void (*)(id, SEL, CGFloat, CGFloat))objc_msgSend)(t, S("scaleXBy:yBy:"), sx, sy);
	if (deg != 0)
		((void (*)(id, SEL, CGFloat))objc_msgSend)(t, S("rotateByDegrees:"), deg);
	m0(t, "concat");
}
static void roundCaps(id p) { mLong(p, "setLineCapStyle:", 1); return; }   /* NSRoundLineCapStyle */
#define POD_BODY "M-2-11.5C5.5-11.8 11.5-7.5 11.5-1.5C11.5 4 8 7.6 3.6 8.6C.8 9.3-.4 11.5-.8 14.5L-1.7 27.2L-9.3 27.2L-10.5 12.5" \
	"C-10.7 10.6-11.4 9.4-12.3 8.2C-14.7 5-15.2 0-14.2-4.2C-12.8-9-8-11.3-2-11.5Z"
static const GStop kGBw[3] = {{0xffffff, 1, 0}, {0xf6f6f6, 1, .55}, {0xdadada, 1, 1}};
static const GStop kGHl[2] = {{0xffffff, 1, 0}, {0xffffff, 0, 1}};
static const GStop kGTip[3] = {{0xfafafa, 1, 0}, {0xe8e9ea, 1, .6}, {0xc8cacd, 1, 1}};
static const GStop kGCap[3] = {{0x9a9da1, 1, 0}, {0xd8dadc, 1, .5}, {0x8e9195, 1, 1}};
static const GStop kGCs[3] = {{0xffffff, 1, 0}, {0xf4f4f4, 1, .6}, {0xd9d9d9, 1, 1}};
static const GStop kGCsx[4] = {{0x000000, .07, 0}, {0x000000, 0, .2}, {0x000000, 0, .8}, {0x000000, .08, 1}};
static const GStop kGSh[2] = {{0x000000, .2, 0}, {0x000000, 0, 1}};
static void podBud(void) {
	id tip = svgPath("M8.8-6.8C12.4-7.1 14.6-3.9 14.5 0C14.4 3.9 12.2 6.7 8.4 6.5Z");
	gradBox(tip, kGTip, 3, 1.0, 1, .3, .35, .85, 0);
	pathStroke(tip, hx(0xb0b2b5, 1), .5);
	id tl = svgPath("M13.8-2.2Q14.4 0 13.7 2.4");
	roundCaps(tl);
	pathStroke(tl, hx(0xbfc1c4, 1), .6);
	id body = svgPath(POD_BODY);
	gradBox(body, kGBw, 3, 1.0, 0, 0, 0, 1, 1);
	pathStroke(body, hx(0xa9a9a9, 1), .55);
	m0(C("NSGraphicsContext"), "saveGraphicsState");
	m0(body, "addClip");                           /* clip-path bc */
	gradBox(ovalPath(R(-12, -10, 16, 12)), kGHl, 2, 0.9, 1, .5, .5, .5, 0);   /* the ellipse at -4 -4, 8 x 6, opacity .9 */
	pathStroke(svgPath("M10.2-6Q12.2-1 9.8 5.5"), hx(0x000000, .06), 2.2);
	gradBox(svgPath("M-12 26L0 26L0 29L-12 29Z"), kGCap, 3, 1.0, 0, 0, 0, 1, 0);
	m0(C("NSGraphicsContext"), "restoreGraphicsState");
	pathStroke(svgPath("M-1.85 25.2L-9.15 25.2"), hx(0x9a9a9a, 1), .3);
	id hl = svgPath("M-9.5-6.2Q-4.5-10.2 2-9.6");
	roundCaps(hl);
	pathStroke(hl, hx(0xffffff, 1), 1.5);
	m0(C("NSGraphicsContext"), "saveGraphicsState");
	xf(-8.6, -4.4, 1, 1, -38);                      /* ellipse rotate(-38 -8.6 -4.4) */
	pathFill(ovalPath(R(-2, -.85, 4, 1.7)), hx(0x4a4a4c, 1));
	m0(C("NSGraphicsContext"), "restoreGraphicsState");
	pathFill(ovalPath(R(5.2 - .6, 3.6 - .6, 1.2, 1.2)), hx(0x6a6a6c, 1));
	id sl = svgPath("M-8.3 13L-7.8 23.5");
	roundCaps(sl);
	pathStroke(sl, hx(0xffffff, .9), 1.0);
}
static void podArtDraw(id self, SEL _cmd, NSRect dirty) {
	m0(C("NSGraphicsContext"), "saveGraphicsState");
	xf(-16, -24, .8, .8, 0);                        /* c18: drawn for 176 x 112, shown at 116 x 76 */
	gradBox(ovalPath(R(31 - 7.5, 92.2 - 1.7, 15, 3.4)), kGSh, 2, 1.0, 1, .5, .5, .5, 0);   /* the shadows */
	gradBox(ovalPath(R(78 - 7.5, 92.2 - 1.7, 15, 3.4)), kGSh, 2, 1.0, 1, .5, .5, .5, 0);
	gradBox(ovalPath(R(130 - 32, 93.8 - 3.2, 64, 6.4)), kGSh, 2, 1.0, 1, .5, .5, .5, 0);
	m0(C("NSGraphicsContext"), "saveGraphicsState");
	xf(36, 66, .9, .9, 6);
	podBud();
	m0(C("NSGraphicsContext"), "restoreGraphicsState");
	m0(C("NSGraphicsContext"), "saveGraphicsState");
	xf(73, 66, -.9, .9, 6);
	podBud();
	m0(C("NSGraphicsContext"), "restoreGraphicsState");
	id cs = rrPath(R(100, 47, 60, 45), 16);
	gradBox(cs, kGCs, 3, 1.0, 0, 0, 0, 0, 1);
	pathStroke(cs, hx(0xa8a8a8, 1), .6);
	gradBox(rrPath(R(100, 47, 60, 45), 16), kGCsx, 4, 1.0, 0, 0, 0, 1, 0);
	pathStroke(svgPath("M100.4 58.2H159.6"), hx(0xb5b5b5, 1), .6);
	pathStroke(svgPath("M100.8 58.8H159.2"), hx(0xffffff, 1), .5);
	id lid = svgPath("M113 49.4H147");
	roundCaps(lid);
	pathStroke(lid, hx(0xffffff, 1), 1.4);
	pathFill(ovalPath(R(130 - 1.1, 73 - 1.1, 2.2, 2.2)), hx(0x5ac46a, 1));
	m0(C("NSGraphicsContext"), "restoreGraphicsState");
}
/* newest sample at the right edge; 25 / 50 / 75 % rules; style 1 = bars, 2 = line. 2.7: the view is not opaque (a view
   that claims to be opaque and draws nothing shows whatever was on screen before), so a graph with nothing to draw
   shows its card. */
static void graphDraw(id self, SEL _cmd, NSRect dirty) {
	int g = -1;
	for (int i = 0; i < G_COUNT; i++)
		for (int m = 0; m < 3; m++)
			if (gGV[m][i] == self)
				g = i;
	if (g < 0)
		return;
	CGFloat w = gG[g].w, h = gG[g].h;
	int dk = isDark(self), era = osEra();                       /* 2.7: a dark well in Dark Mode */
	CGFloat rad = paneDarwin() >= 20 ? th2Nested(self, kRad[era]) : kRad[era];   /* acer-tahoe2; acer-osgeo1: concentric from 11 */
	int th3 = paneDarwin() >= 25;                  /* acer-tahoe3 */
	id well = roundPath(R(0.5, 0.5, w - 1, h - 1), rad);
	m0(C("NSGraphicsContext"), "saveGraphicsState");
	m0(well, "addClip");
	if (th3 && th4On(self))
		;                                          /* acer-tahoe4: the glass is the well */
	else if (th3)
		{ m0(th3Fill(dk), "set"); fillR(R(0, 0, w, h)); }   /* acer-tahoe3: the system's quaternary fill */
	else if (dk)
		{ m0(greyA(1.0, era == 3 ? 0.06 : 0.07), "set"); fillR(R(0, 0, w, h)); }
	else if (era <= 1)
		gradRect(R(0, 0, w, h), white(1.0, 1.0), white(0.955, 1.0));   /* Aqua: lit from the top */
	else
		{ m0(white(1.0, era == 3 ? 0.80 : 1.0), "set"); fillR(R(0, 0, w, h)); }
	m0(dk ? greyA(1.0, 0.09) : era >= 2 ? greyA(0.0, 0.06) : white(0.90, 1.0), "set");
	for (int k = 1; k < 4; k++)
		fillR(R(1, (CGFloat)(int)(h * k / 4.0), w - 2, 1));
	/* review 2: two lines (the temperatures): no fill under them (orange over green made olive), the first drawn solid
	   and the second dashed on top, so both show when they run together */
	int two = gG[g].style[0] == 2 && gG[g].style[1] == 2;
	int top[2] = {graphTop(g, 0), graphTop(g, 1)};     /* graphs7b */
	for (int k = 0; k < 2; k++) {
		int s = two ? k : 1 - k;
		if (!gG[g].style[s])
			continue;
		CGFloat c[3];
		eraColour(era, gG[g].rgb[s][0] > 0.8, c);             /* orange series stay orange */
		if (gG[g].style[s] == 1) {
			for (int i = 0; i < gG[g].n; i++) {
				int v = graphVal(g, s, i, top[s]);
				if (v < 0)
					continue;
				levelColour(era, v >= 90 ? 2 : v >= 70 ? 1 : 0, c);   /* 1529u: the load bars' 70 / 90 meaning, not blue */
				CGFloat bh = (h - 2) * v / 100.0;
				NSRect br = R(w - 1 - (gG[g].n - i) * 4.0, 1, 3, bh < 1 ? 1 : bh);
				if (era <= 1) {
					CGFloat hi[3] = {c[0] + (1 - c[0]) * 0.45, c[1] + (1 - c[1]) * 0.45, c[2] + (1 - c[2]) * 0.45};
					gradRect(br, rgbA(hi, 1.0), rgbA(c, 1.0));
				} else {
					m0(rgbA(c, 1.0), "set");
					if (era == 3 && bh >= 3)
						m0(roundPath(br, 1.5), "fill");
					else
						fillR(br);
				}
			}
		} else {
			id p = m0(C("NSBezierPath"), "bezierPath");
			int started = 0;
			NSPoint first = {0, 0}, last = {0, 0};
			((void (*)(id, SEL, CGFloat))objc_msgSend)(p, S("setLineWidth:"), era == 3 ? 2.0 : 1.5);
			if (era >= 2)
				mLong(p, "setLineJoinStyle:", 1);              /* NSRoundLineJoinStyle */
			for (int i = 0; i < gG[g].n; i++) {
				int v = graphVal(g, s, i, top[s]);
				if (v < 0)
					continue;
				NSPoint pt = {w - 1 - (gG[g].n - i) * 4.0 + 2.0, 1 + (h - 3) * v / 100.0};
				((void (*)(id, SEL, NSPoint))objc_msgSend)(p, S(started ? "lineToPoint:" : "moveToPoint:"), pt);
				if (!started)
					first = pt;
				last = pt;
				started = 1;
			}
			if (started) {
				if (era >= 2 && !two) {                        /* flat eras: the area under the line, lightly */
					id a = m0(p, "copy");
					((void (*)(id, SEL, NSPoint))objc_msgSend)(a, S("lineToPoint:"), (NSPoint){last.x, 0});
					((void (*)(id, SEL, NSPoint))objc_msgSend)(a, S("lineToPoint:"), (NSPoint){first.x, 0});
					m0(a, "closePath");
					id G = th3 ? C("NSGradient") : 0;   /* acer-tahoe3: Swift Charts' area: strong at the line, gone at the base */
					id gr = G ? ((id (*)(id, SEL, id, id))objc_msgSend)(m0(G, "alloc"), S("initWithStartingColor:endingColor:"),
						rgbA(c, 0.02), rgbA(c, dk ? 0.38 : 0.30)) : 0;
					if (gr) {
						((void (*)(id, SEL, id, CGFloat))objc_msgSend)(gr, S("drawInBezierPath:angle:"), a, 90.0);   /* sel-ok: NSGradient 10.5, th3 is 26 */
						m0(gr, "release");
					} else {
						m0(rgbA(c, dk ? 0.22 : 0.14), "set");
						m0(a, "fill");
					}
					m0(a, "release");
				}
				m0(rgbA(c, 1.0), "set");
				if (two && s == 1) {
					static const CGFloat dash[2] = {3.0, 2.0};
					((void (*)(id, SEL, const CGFloat *, long, CGFloat))objc_msgSend)(p, S("setLineDash:count:phase:"), dash, 2L, 0.0);
				}
				if (th3)
					mLong(p, "setLineCapStyle:", 1);   /* acer-tahoe3: NSRoundLineCapStyle */
				m0(p, "stroke");
				if (th3 && !(two && s == 1)) {         /* acer-tahoe3: the newest sample, a dot ringed in the card's colour */
					pathFill(ovalPath(R(last.x - 3.5, last.y - 3.5, 7, 7)), dk ? hx(0x2a2a2a, 1) : hx(0xffffff, 1));
					pathFill(ovalPath(R(last.x - 2.25, last.y - 2.25, 4.5, 4.5)), rgbA(c, 1.0));
				}
			}
		}
	}
	m0(C("NSGraphicsContext"), "restoreGraphicsState");
	/* the subtle border */
	m0(dk ? greyA(1.0, 0.14) : greyA(0.0, era <= 1 ? 0.24 : 0.12), "set");
	m0(well, "stroke");
}

static BOOL yes(id self, SEL _cmd) { return 1; }

/* 2.7: the last thing a button did, for System > Tools ("Last action") - the bottom line shows it too, but that
   line is shared by every tab and changes; this one stays until the next command */
static char gLastCmd[2][200];                     /* shots7f (lesson 15): [0] System > Tools, [1] Storage: each page its own */
static int gCmdPage;                               /* the page whose button is running (1 while a Storage button runs) */
static void lastCmdShow(id f, int i) {
	setStr(f, "setStringValue:", gLastCmd[i][0] ? gLastCmd[i] : "None yet");
	setStr(f, "setToolTip:", gLastCmd[i][0] ? gLastCmd[i] : "What the last button on this page did, and when.");
}
static void lastCmd(const char *what) {
	time_t now = time(0);
	struct tm tmv;
	char hm[16] = "";
	if (localtime_r(&now, &tmv))
		snprintf(hm, sizeof(hm), "%02d:%02d", tmv.tm_hour, tmv.tm_min);
	int pg = gCmdPage == 1;
	snprintf(gLastCmd[pg], sizeof(gLastCmd[pg]), "%s%s%s", hm, hm[0] ? " " : "", what);
	for (int m = 0; m < 3; m++)
		if (gUIs[m].lastCmd[pg])
			lastCmdShow(gUIs[m].lastCmd[pg], pg);
}
/* shots7f P04: an action note shows its whole text as the tool tip and clears again after about 8 s (on the 2 s refresh,
   no timer of its own) or when another tab or view is chosen; the footer line comes back */
static double gNoteT;
static void note(const char *t) {
	setStr(gNote, "setStringValue:", t);
	setStr(gNote, "setToolTip:", t);
	gNoteT = t && t[0] ? CFAbsoluteTimeGetCurrent() : 0;
}
static void footerLine(void);
static void pvNote(void);
static void noteClear(int now) {
	if (!gNoteT || (!now && CFAbsoluteTimeGetCurrent() - gNoteT < 20))   /* ui7i: 20 s, as the XPS pane */
		return;
	if (gPreview)
		pvNote();
	else
		footerLine();
	gNoteT = 0;
}
static void sheetSync(void);
static void done(const char *t) { note(t); lastCmd(t); }     /* a button's result: the bottom line and Last command */

/* ---- 2.7: state dots. The system's own status images (NSStatusAvailable / PartiallyAvailable / Unavailable / None,
   as Network and Sharing show them), so each OS X draws them its own way; before 10.6 there are none and
   mon_draw.c's drawn dot stands in. Top right of a section header, a short word left of it; the tool tip says it in a
   sentence. Set only when something changed (a tip set again every 2 s never shows). ---- */
static uint32_t gDotHash[3][D_COUNT];
static id dotImage(int state) {
	static id cache[4];
	static const char *const nm[4] = {"NSStatusNone", "NSStatusAvailable", "NSStatusPartiallyAvailable", "NSStatusUnavailable"};
	if (state < DOT_NONE || state > DOT_RED)
		state = DOT_NONE;
	if (!cache[state] && state == DOT_NONE)          /* ui7i B5: one grey (NSStatusNone is an outline that goes white in Dark) */
		cache[state] = keep((id)mon_dot_image(state, 12.0));
	if (!cache[state]) {
		CFStringRef n = CFStringCreateWithCString(0, nm[state], kCFStringEncodingUTF8);
		id im = n ? m1(C("NSImage"), "imageNamed:", (id)n) : 0;
		if (n) CFRelease(n);
		cache[state] = im ? keep(im) : keep((id)mon_dot_image(state, 12.0));
	}
	return cache[state];
}
static void dotAt(id view, CGFloat x, int k) {     /* after section(): on its header line */
	CGFloat y = gHdrY;
	gU->dotWord[k] = keep(label(view, R(x + COL_W - 172, y + 1, 154, 15), "", 11.0, 0, uiSecondaryColor(), 1));
	/* 1529v (ui): a 16 pt frame, same centre as the old 14 pt one. The system's NSStatus images were shrunk into 14 pt
	   (resampled, soft) wherever the OS draws them larger than 14; now they draw at the OS's own size up to 16 pt. */
	id iv = mRect(m0(C("NSImageView"), "alloc"), "initWithFrame:", R(x + COL_W - 15, y, 16, 16));
	mLong(iv, "setImageScaling:", 0);              /* proportionally down: the image's own size up to 16 pt */
	m1(view, "addSubview:", iv);
	gU->dot[k] = keep(iv);
	m0(iv, "release");
}
static void hide(id o, int h);
/* ovh1 (UI-STANDARD.md 3.4): the right of a card heading speaks only when it has news. A state that needs attention
   shows the system's caution or stop dot and its words. Otherwise there is no dot, and the words stay only where they
   tell a connection's or a slot's state that the card does not show elsewhere; a word that repeats a value of the card
   ("Brightness 80 %", "Charged", "Automatic") or only says that all is well ("Normal", "Ready") is dropped. No green
   dot anywhere: green is for battery and level bars (owner rule, X24). */
static int ovhDotSpeaks(int k, int state, const char *w) {
	static const char *const never[] = {"Normal", "Ready", "Working", "Active", "On", "Off", "Live", "Read", "Loaded",
		"Automatic", "Charged", "Charging", "On power adapter", "On battery", "Both off", 0};
	if (state == DOT_AMBER || state == DOT_RED)
		return 1;
	if (!w || !w[0])
		return 0;
	for (int i = 0; never[i]; i++)
		if (!strcmp(w, never[i]))
			return 0;
	if (state == DOT_GREEN)
		return k == D_NET0 || k == D_NET1 || k == D_SD || k == D_ODD || k == D_TB;
	return 1;                                      /* DOT_NONE: says what is missing, off or unplugged */
}
static void dotSet(int k, int state, const char *word, const char *tip) {
	char b[700];
	int attn = state == DOT_AMBER || state == DOT_RED;
	if (!ovhDotSpeaks(k, state, word))
		word = "";
	if (k < 0 || k >= D_COUNT || !gU->dot[k])
		return;
	snprintf(b, sizeof(b), "%d|%s|%s", state, word, tip);
	uint32_t h = 2166136261u;
	for (const char *q = b; *q; q++)
		h = (h ^ (uint8_t)*q) * 16777619u;
	int mi = (int)(gU - gUIs);
	if (h == gDotHash[mi][k])
		return;
	gDotHash[mi][k] = h;
	m1(gU->dot[k], "setImage:", dotImage(state));
	hide(gU->dot[k], !attn);                       /* ovh1: a dot only for attention (was ui7i B5: never absent) */
	{                                              /* ovh1: without a dot the words end on the card's trailing edge */
		NSRect df = uiFrame(gU->dot[k]), wf = uiFrame(gU->dotWord[k]);
		wf.origin.x = (attn ? df.origin.x - 3 : df.origin.x + 17) - wf.size.width;
		mRect(gU->dotWord[k], "setFrame:", wf);
	}
	setStr(gU->dotWord[k], "setStringValue:", word);
	setStr(gU->dot[k], "setToolTip:", tip);
	setStr(gU->dotWord[k], "setToolTip:", tip);
}

/* Brightness  [small sun] ----o---- [large sun]; returns the next y */
static CGFloat brightRow(id view, CGFloat x, CGFloat y) {
	label(view, R(x - 2, y + 4, 76, 17), rowName("Brightness"), 12.0, 0, uiRowLabelColor(), 0);
	long part0 = mGetLong(m0(view, "subviews"), "count");   /* bri7e: the next three subviews are the control */
	pictureTint(view, R(x + 80, y + 5, 13, 13), (id)mon_sun_image(13.0, 0.42));
	gBright = keep(mRect(m0(C("NSSlider"), "alloc"), "initWithFrame:", R(x + 98, y + 1, COL_W - 98 - 26, 21)));
	mDouble(gBright, "setMinValue:", 0.0);
	mDouble(gBright, "setMaxValue:", 100.0);
	mBool(gBright, "setContinuous:", 1);
	m1(gBright, "setTarget:", gSelf);
	mSel(gBright, "setAction:", S("brightness:"));
	mBool(gBright, "setEnabled:", 0);
	{   /* VoiceOver: "Brightness, slider" */
		CFStringRef d = CFStringCreateWithCString(0, "Brightness", kCFStringEncodingUTF8);
		CFStringRef a = CFStringCreateWithCString(0, "AXDescription", kCFStringEncodingUTF8);
		if (d && a)
			m2(m0(gBright, "cell"), "accessibilitySetOverrideValue:forAttribute:", (id)d, (id)a);
		if (d) CFRelease(d);
		if (a) CFRelease(a);
	}
	setStr(gBright, "setToolTip:", "Sets the brightness of the built-in screen.");
	m1(view, "addSubview:", gBright);
	m0(gBright, "release");
	pictureTint(view, R(x + COL_W - 21, y + 1, 21, 21), (id)mon_sun_image(21.0, 0.42));
	{   /* bri7e: 10.4 / 10.5 without a brightness: the reason where the slider would be (refresh shows one or the other) */
		id sv = m0(view, "subviews");
		long n = mGetLong(sv, "count");
		for (long i = 0; i < 3; i++)
			gU->brightPart[i] = part0 + i < n ? keep(mIdx(sv, "objectAtIndex:", part0 + i)) : 0;
		gU->brightWhy = keep(label(view, R(x + 78, y + 4, COL_W - 76, 17), DBG ? "The brightness driver isn\xE2\x80\x99t loaded" :
			paneDarwin() == 9 ? "Needs the Extras step" : "Needs the latest EFI", 12.0, 0, uiSecondaryColor(), 1));   /* r1: the driver's state in Debug View only */
		setStr(gU->brightWhy, "setToolTip:", "Fn with the left and right arrow keys still changes the brightness.");
		mBool(gU->brightWhy, "setHidden:", 1);
	}
	return y + 28;
}

/* ---- text of the value fields ---- */
static const char *deg(int v, char *b, size_t n) {
	if (na(v)) snprintf(b, n, DASH); else snprintf(b, n, "%d" DEG, v);
	return b;
}
static void ghz(int mhz, char *b, size_t n) {
	if (na(mhz)) { snprintf(b, n, DASH); return; }
	int h = (mhz + 5) / 10;
	snprintf(b, n, "%d.%02d GHz", h / 100, h % 100);
}

/* the two lights the EC firmware drives, read back from the EC RAM dump with the firmware's own rules (LED engine at
   0xB928: state from EC 0x40 / 0x41 and the battery status bytes 0x71-0x73 / second bay 0xA1-0xA3, blink patterns
   from its tables at 0xDDE2 / 0xDDFA) */
static void powerLight(char *b, size_t n) {
	if (!gR.ec_ok) { snprintf(b, n, DBG ? "On" MID "EC" : "On"); return; }   /* pass 3: no "EC" in Full view */
	const unsigned char *e = gR.ec;
	int st = 0;
	if (!(e[0x43] & 0x10)) { snprintf(b, n, "%s", DBG ? "Frozen (EC light engine off)" : "Not changing"); return; }
	if (!(e[0x40] & 0x02)) st = 3;
	if (e[0x40] & 0x08) st = 2;
	if (e[0x40] & 0x04) st = 1;
	if (e[0x41] & 0x20) st = 4;
	snprintf(b, n, "%s", st == 0 ? "On" MID "running" : st == 1 ? "Slow blink" MID "sleep" : st == 4 ? "Blinking" MID "hibernate" : "Off");
}
static void chargeLight(char *b, size_t n) {
	if (!gR.ec_ok) {
		if (!gR.bat_present) snprintf(b, n, DASH);
		else snprintf(b, n, "%s", gR.bat_charging == 1 ? "On" MID "charging" : gR.bat_ac == 1 ? "On" MID "charged" : "Off" MID "on battery");
		return;
	}
	const unsigned char *e = gR.ec;
	int st = ((e[0x72] | e[0xA2]) & 0x20) ? 1 : 5;
	if ((e[0x71] | e[0xA1]) & 0x0A) st = 0;
	if ((e[0x71] | e[0xA1]) & 0x20) st = 4;
	if ((e[0x73] | e[0xA3]) & 0x20) st = 3;
	if ((e[0x71] | e[0xA1]) & 0x04) st = 2;
	snprintf(b, n, "%s", st == 0 ? "On" MID "charged" : st == 1 ? "On" MID "charging" : st == 2 ? "Slow blink" MID "battery low" :
			 st == 3 ? "Alternating" MID "battery fault" : st == 4 ? "Fast blink" MID "battery critical" : "Off" MID "on battery");
}

static int uses5920(void);                         /* 1529y (dotsRefresh's helpers) */
static int smcRows(void);
static int gpuTempHere(void);
/* 1529y: what the pack holds now against new, in %; MON_NA when either is not reported (some packs say 0) or the result
   cannot be right */
static int batHealth(void) {
	if (!gR.bat_present || na(gR.bat_design) || na(gR.bat_max) || gR.bat_design <= 0 || gR.bat_max <= 0)
		return MON_NA;
	int h = (int)(((long long)gR.bat_max * 100 + gR.bat_design / 2) / gR.bat_design);
	return h >= 1 && h <= 150 ? h : MON_NA;
}
/* 1529y: more than two processor threads (a Core i): the two rows are all of them on average and the busiest one, not
   threads 1 and 2 (which are the same core with Hyper-Threading) */
static int manyCpu(void) { return gX.ncpu > 2; }
static int cpuAll(int busiest) {
	int sum = 0, cnt = 0, mx = MON_NA;
	for (int k = 0; k < gX.ncpu && k < MON_MAXCPU; k++)
		if (!na(gX.cpu_pct[k]) && gX.cpu_pct[k] >= 0 && gX.cpu_pct[k] <= 100) {   /* shots7f P43: no 370 % sample */
			sum += gX.cpu_pct[k];
			cnt++;
			if (na(mx) || gX.cpu_pct[k] > mx)
				mx = gX.cpu_pct[k];
		}
	return !cnt ? MON_NA : busiest ? mx : sum / cnt;
}
static void coreText(int c, char *b, size_t n) {
	char p[16], g[24], t[16];
	if (manyCpu()) {
		int pct = cpuAll(c), tc = c ? MON_NA : !na(gR.cpu_t[0]) && !na(gR.cpu_t[1]) && gR.cpu_t[1] > gR.cpu_t[0] ? gR.cpu_t[1] :
			na(gR.cpu_t[0]) ? gR.cpu_t[1] : gR.cpu_t[0];
		if (na(pct)) snprintf(b, n, DASH);
		else if (na(tc) || gU == &gUIs[1]) snprintf(b, n, "%d %%", pct);   /* r1: Simple view: how busy, no more */
		else snprintf(b, n, "%d %%" MID "%s", pct, deg(tc, t, sizeof(t)));
		return;
	}
	int pct = c < gX.ncpu ? gX.cpu_pct[c] : MON_NA;
	if (na(pct) && !na(gR.cpu_busy_pm[c]))
		pct = (gR.cpu_busy_pm[c] + 5) / 10;
	if (na(pct)) snprintf(p, sizeof(p), DASH); else snprintf(p, sizeof(p), "%d %%", pct);
	ghz(gR.cpu_mhz[c], g, sizeof(g));
	if (gU == &gUIs[1] || (na(gR.cpu_mhz[c]) && na(gR.cpu_t[c]))) snprintf(b, n, "%s", p);
	else snprintf(b, n, "%s" MID "%s" MID "%s", p, g, deg(gR.cpu_t[c], t, sizeof(t)));
}

/* shots7f P37: a file system's plain name ("msdos" -> "FAT") */
static const char *fsName(const char *fs) {
	static const char *const m[][2] = {{"msdos", "FAT"}, {"exfat", "ExFAT"}, {"hfs", "Mac OS Extended"}, {"apfs", "APFS"},
		{"ntfs", "NTFS"}, {"udf", "UDF"}, {"cd9660", "CD"}, {0, 0}};
	if (!fs)
		return "";
	for (int i = 0; m[i][0]; i++)
		if (!strcmp(fs, m[i][0]))
			return m[i][1];
	return fs;
}
/* shots7f P36: a maker as people write it: "Acer, inc." -> "Acer", "Hewlett-Packard" stays; Debug keeps the raw text */
/* pvxps1: "SMP" "DELL 5D91C" -> "Dell 5D91C (Simplo)": the pack's brand first, the cell maker's code spelt out */
static void tidyMaker(const char *raw, char *b, size_t n);
static int ciPre(const char *a, const char *b, int whole) {   /* b is upper case; whole: a must end there too */
	for (; *b; a++, b++)
		if ((*a >= 'a' && *a <= 'z' ? *a - 32 : *a) != *b)
			return 0;
	return !whole || !*a;
}
static void batPack(char *b, size_t n) {
	static const char *const cells[][2] = {{"SMP", "Simplo"}, {"SANYO", "Sanyo"}, {"SONY", "Sony"}, {"LGC", "LG Chem"},
		{"SWD", "Sunwoda"}, {"SDI", "Samsung SDI"}, {"SAMSUNG SDI", "Samsung SDI"}, {"PANASONIC", "Panasonic"}, {"ATL", "ATL"},
		{"COSMX", "Cosmx"}, {"DYNAPACK", "Dynapack"}, {"CELXPERT", "Celxpert"}, {"BYD", "BYD"}, {0, 0}};
	static const char *const brand[][2] = {{"DELL ", "Dell"}, {"HP ", "HP"}, {"LENOVO ", "Lenovo"}, {"ACER ", "Acer"},
		{"ASUS ", "ASUS"}, {"TOSHIBA ", "Toshiba"}, {"APPLE ", "Apple"}, {0, 0}};
	const char *mk = gR.bat_maker, *nm = gR.bat_name, *cm = 0, *bn = 0;
	char m[64];
	if (DBG || !gR.bat_present) {
		snprintf(b, n, "%s%s%s", mk, mk[0] && nm[0] ? " " : "", nm);
		return;
	}
	for (int k = 0; cells[k][0]; k++)
		if (ciPre(mk, cells[k][0], 1)) cm = cells[k][1];
	for (int k = 0; brand[k][0]; k++)
		if (ciPre(nm, brand[k][0], 0)) { bn = brand[k][1]; nm += strlen(brand[k][0]); }
	tidyMaker(mk, m, sizeof(m));
	if (bn)
		snprintf(b, n, "%s %s%s%s%s", bn, nm, mk[0] ? " (" : "", mk[0] ? (cm ? cm : m) : "", mk[0] ? ")" : "");
	else
		snprintf(b, n, "%s%s%s", cm ? cm : m, (cm || m[0]) && nm[0] ? " " : "", nm);
}
static void tidyMaker(const char *raw, char *b, size_t n) {
	snprintf(b, n, "%s", raw);
	if (DBG || !b[0])
		return;
	static const char *const tail[] = {", inc.", ", Inc.", ", INC.", " inc.", " Inc.", " INC.", " Inc", ", Ltd.", " Ltd.",
		" Co., Ltd.", " Corporation", " Corp.", 0};
	for (int k = 0; tail[k]; k++) {
		size_t l = strlen(b), t = strlen(tail[k]);
		if (l > t && !strcmp(b + l - t, tail[k]))
			b[l - t] = 0;
	}
	int allUp = 1;                                 /* "ACER" -> "Acer"; "HP", "LENOVO" -> "Lenovo" (3+ letters only) */
	for (const char *q = b; *q; q++)
		if (*q >= 'a' && *q <= 'z') allUp = 0;
	if (allUp && strlen(b) > 3)
		for (char *q = b + 1; *q; q++)
			if (*q >= 'A' && *q <= 'Z' && q[-1] != ' ' && q[-1] != '-') *q = (char)(*q + 32);
	if (b[0] >= 'a' && b[0] <= 'z')
		b[0] = (char)(b[0] - 32);
}
static void val(int v, char *b, size_t n) {
	char a[64], c[64], d[64];
	snprintf(b, n, DASH);
	switch (v) {
		case V_CORE0: coreText(0, b, n); break;
		case V_CORE1: coreText(1, b, n); break;
		case V_TURBO: {
			int ida = na(gR.ida_s[0]) && na(gR.ida_s[1]) ? MON_NA : (na(gR.ida_s[0]) ? 0 : gR.ida_s[0]) + (na(gR.ida_s[1]) ? 0 : gR.ida_s[1]);
			int nom = na(gR.cpu_nominal_khz) ? MON_NA : gR.cpu_nominal_khz / 1000;
			int now = !na(nom) && ((!na(gR.cpu_mhz[0]) && gR.cpu_mhz[0] > nom + 40) || (!na(gR.cpu_mhz[1]) && gR.cpu_mhz[1] > nom + 40));
			if (na(ida) && na(nom)) break;
			if (na(ida)) snprintf(b, n, "%s", now ? "In use" : "Not now");   /* shots7f P52 */
			else if (ida < 60) snprintf(b, n, "%s" MID "%d s so far", now ? "In use" : "Not now", ida);
			else snprintf(b, n, "%s" MID "%d min %d s so far", now ? "In use" : "Not now", ida / 60, ida % 60);
			break;
		}
		case V_MULT: {
			int r = na(gR.cpu_ratio[0]) ? gR.cpu_ratio[1] : gR.cpu_ratio[0];
			if (na(r) || r <= 0) break;
			snprintf(a, sizeof(a), "\xC3\x97 %d.%d", r / 10, r % 10);
			{   /* 2.9.4 (26 Nov 00:06 shot: "x 6.0 - 417 MHz"): the bus is the TSC clock / the TOP non-turbo multiplier
			       (platform-id-max-ratio-x10, 12.5 on the T9300), not / the multiplier of the moment */
				int clk = !na(gR.cpu_tsc_khz) && gR.cpu_tsc_khz > 0 ? gR.cpu_tsc_khz : gR.cpu_nominal_khz;
				int mx = !na(gR.max_ratio_x10) && gR.max_ratio_x10 >= 40 ? gR.max_ratio_x10 : MON_NA;
				if (!na(clk) && clk > 0 && !na(mx))
					snprintf(b, n, "%s" MID "%d MHz", a, (int)(((long long)clk * 10 / mx + 500) / 1000));   /* shots7f P32 */
				else snprintf(b, n, "%s", a);
			}
			break;
		}
		case V_VOLT:
			if (!na(gR.vid)) { int cv = (7125 + 125 * gR.vid + 50) / 100; snprintf(b, n, "%d.%02d V", cv / 100, cv % 100); }
			break;
		case V_THROT: {
			if (na(gR.tcc_s) && na(gR.prochot_s) && na(gR.throttle_s)) break;
			int t = (na(gR.tcc_s) ? 0 : gR.tcc_s), p = (na(gR.prochot_s) ? 0 : gR.prochot_s);
			int s = na(gR.throttle_s) ? 0 : gR.throttle_s;       /* 2.9.8: SMC5920G 1.5.23 P-state limit seconds */
			if (!t && !p && !s) snprintf(b, n, "Never");
			else if (!t && !p) snprintf(b, n, "%d min %02d s, to cool down", s / 60, s % 60);
			else snprintf(b, n, "%d s slowed" MID "%d s thermal" MID "%d s PROCHOT", s, t, p);
			break;
		}
		case V_PLIMIT: {                           /* 2.9.8: the plugin's real limit (SMC5920G 1.5.23), not what was sent */
			int cap = mon_speed_cap(&gR, 0);           /* 26 Nov: with the clock modulation counted in (1.5.26) */
			if (!na(cap) && cap > 0) snprintf(b, n, "%d.%d GHz max" MID "%s", (cap + 50) / 1000, ((cap + 50) / 100) % 10,
				!na(gR.guard_stage) && gR.guard_stage > 0 ? (DBG ? "clock modulation" : "cooling down hard") : "cooling down");
			else if (!na(cap)) snprintf(b, n, "None (full speed)");
			else if (!na(gR.plimit)) snprintf(b, n, gR.plimit ? (DBG ? "P-state %d (hot)" : "Slowed to step %d (hot)") : "None", gR.plimit);
			break;
		}
		case V_GUARD: {                                /* 2.9.4: "watching: 66 C now, peak 81 C; ..." -> "66° now · peak 81°" */
			int now = -1, pk = -1;
			const char *q = strstr(gR.guard, ": "), *f = strstr(gR.guard, "fan to level ");
			if (q && sscanf(q + 2, "%d C now, peak %d C", &now, &pk) == 2)
				snprintf(b, n, "%d" DEG " now" MID "peak %d" DEG, now, pk);
			else if (f && sscanf(f, "fan to level %d from %d C", &now, &pk) == 2)   /* shots7f P32: the raw text is the tip */
				snprintf(b, n, "On" MID "fan level %d from %d" DEG, now, pk);
			else snprintf(b, n, "%s", gR.guard[0] ? gR.guard : DBG ? "Not available (needs SMC5920G 1.5.18)" : "Not available (needs a newer laptop driver)");
			break;
		}
		case V_CPUT: {
			int t = na(gR.cpu_t[0]) ? gR.cpu_t[1] : na(gR.cpu_t[1]) ? gR.cpu_t[0] : gR.cpu_t[0] > gR.cpu_t[1] ? gR.cpu_t[0] : gR.cpu_t[1];
			if (na(t)) break;                      /* shots7f P10: no limit alone */
			if (na(gR.tjmax)) deg(t, b, n);
			else if (gU == &gUIs[1])               /* shots7f P39: Simple View, "41° (limit 105°)" */
				snprintf(b, n, "%s (limit %s)", deg(t, a, sizeof(a)), deg(gR.tjmax, c, sizeof(c)));
			else snprintf(b, n, "%s" MID "%s", deg(t, a, sizeof(a)), deg(gR.tjmax, c, sizeof(c)));
			break;
		}
		case V_MEMUSED:
			if (gX.mem_total > 0) {
				mon_bytes(gX.mem_used, a, sizeof(a));
				mon_bytes(gX.mem_total, c, sizeof(c));
				snprintf(b, n, "%s of %s", a, c);
			}
			break;
		case V_MEM1:
			if (gX.mem_total > 0) { mon_bytes(gX.mem_wired, a, sizeof(a)); mon_bytes(gX.mem_active, c, sizeof(c)); snprintf(b, n, "%s" MID "%s", a, c); }
			break;
		case V_MEM2:
			if (gX.mem_total > 0) { mon_bytes(gX.mem_inactive, a, sizeof(a)); mon_bytes(gX.mem_free, c, sizeof(c)); snprintf(b, n, "%s" MID "%s", a, c); }
			break;
		case V_MEMCOMP:                            /* shots7f P01 */
			if (gX.mem_total > 0) mon_bytes(gX.mem_compressed, b, n);
			break;
		case V_SWAP:
			if (gX.mem_total > 0) {
				if (gX.swap_total <= 0) snprintf(b, n, "None");
				else { mon_bytes(gX.swap_used, a, sizeof(a)); mon_bytes(gX.swap_total, c, sizeof(c)); snprintf(b, n, "%s of %s", a, c); }
			}
			break;
		case V_GPULOAD:
			if (!na(gX.gpu_pct)) snprintf(b, n, "%d %%", gX.gpu_pct);
			break;
		case V_VRAM:
			if (gX.vram_used >= 0) {
				snprintf(b, n, "%lld of %lld MB", (gX.vram_used + (1 << 19)) >> 20, (gX.vram_used + gX.vram_free + (1 << 19)) >> 20);
			} else if (gSys.vram_mb) snprintf(b, n, "%d MB", gSys.vram_mb);
			break;
		case V_GPUT:
			if (na(gR.gpu_t) && na(gR.ec_gpu_t)) break;
			if (na(gR.ec_gpu_t)) deg(gR.gpu_t, b, n);
			else if (na(gR.gpu_t)) deg(gR.ec_gpu_t, b, n);
			else if (!DBG && gR.ec_gpu_t - gR.gpu_t < 3 && gR.gpu_t - gR.ec_gpu_t < 3) deg(gR.gpu_t, b, n);   /* shots7f P39 */
			else snprintf(b, n, DBG ? "%s" MID "EC %s" : "%s" MID "laptop sensor %s", deg(gR.gpu_t, a, sizeof(a)), deg(gR.ec_gpu_t, c, sizeof(c)));
			break;
		case V_GPUCLK:                         /* review 2: Full and Simple view show the core clock alone */
			if (DBG) mon_row_value(&gR, R_GPU_CLOCK, b, n);
			else if (!na(gR.gpu_core)) snprintf(b, n, "%d MHz", gR.gpu_core);
			break;
		case V_T_CORES:
			if (na(gR.cpu_t[0]) && na(gR.cpu_t[1])) break;
			if (na(gR.cpu_t[1]) || na(gR.cpu_t[0])) { deg(na(gR.cpu_t[0]) ? gR.cpu_t[1] : gR.cpu_t[0], b, n); break; }   /* 1529y: one sensor */
			snprintf(b, n, "%s" MID "%s", deg(gR.cpu_t[0], a, sizeof(a)), deg(gR.cpu_t[1], c, sizeof(c)));
			break;
		case V_T_PROX: deg(gR.ec_t, b, n); break;
		case V_T_GPU:
			if (na(gR.gpu_t) && na(gR.ec_gpu_t)) break;
			if (!DBG) { deg(na(gR.gpu_t) ? gR.ec_gpu_t : gR.gpu_t, b, n); break; }   /* review 2: one reading in Full view */
			snprintf(b, n, "%s" MID "%s", deg(gR.gpu_t, a, sizeof(a)), deg(gR.ec_gpu_t, c, sizeof(c)));
			break;
		case V_T_MISC: {
			int bt = (!gR.bat_present || na(gR.bat_temp_c100)) ? MON_NA : (gR.bat_temp_c100 + 50) / 100;
			if (na(gR.mch_t) && na(bt)) break;
			if (!smcRows() || na(gR.mch_t)) { deg(bt, b, n); break; }   /* 1529y: no chipset sensor without SMC5920G */
			snprintf(b, n, "%s" MID "%s", deg(gR.mch_t, a, sizeof(a)), deg(bt, c, sizeof(c)));
			break;
		}
		case V_FAN: if (!na(gR.fan_rpm)) snprintf(b, n, "%d rpm", gR.fan_rpm); break;
		case V_FANEC: mon_row_value(&gR, R_FAN_EC, b, n); break;
		case V_FANWIN: {
			int l = na(gR.fan_held) ? 0 : gR.fan_held;
			if (l >= 1 && l <= 4 && !na(gR.lvl_rpm[l - 1][0]) && gR.lvl_rpm[l - 1][0] > 0)
				snprintf(b, n, "%d\xE2\x80\x93%d rpm", (gR.lvl_rpm[l - 1][0] + 50) / 100 * 100, (gR.lvl_rpm[l - 1][1] + 50) / 100 * 100);
			else if (!na(gR.fan_held)) snprintf(b, n, "Off");
			break;
		}
		case V_BATCHG:
			if (!gR.bat_present) snprintf(b, n, "Not installed");
			else if (!na(gR.bat_cur) && !na(gR.bat_max) && gR.bat_max > 0) snprintf(b, n, "%d %%", (gR.bat_cur * 100 + gR.bat_max / 2) / gR.bat_max);
			break;
		case V_BATSTATE: {
			if (!gR.bat_present) break;
			int t = gR.bat_time;
			if (!na(t) && (t <= 0 || t >= 6000)) t = MON_NA;
			if (!na(t)) snprintf(a, sizeof(a), MID "%d:%02d", t / 60, t % 60); else a[0] = 0;
			if (gR.bat_full == 1) snprintf(b, n, "Charged");
			else if (gR.bat_charging == 1) snprintf(b, n, "Charging%s%s", a, a[0] ? " to full" : "");
			else if (gR.bat_ac == 1) snprintf(b, n, "Not charging");
			else snprintf(b, n, "On battery%s%s", a, a[0] ? " left" : "");
			break;
		}
		case V_BATHEALTH:                      /* 1529y: a dash, not "0 %", when the pack reports no capacity */
			if (gR.bat_present) {
				int h = batHealth(), cy = !na(gR.bat_cycles) && gR.bat_cycles > 0 ? gR.bat_cycles : MON_NA;
				if (!na(h) && !na(cy)) snprintf(b, n, "%d %%" MID "%d cycles", h, cy);
				else if (!na(h)) snprintf(b, n, "%d %%%s", h, gR.bat_cycles == 0 ? MID "cycles not reported" : "");   /* review 5 */
				else if (!na(cy)) snprintf(b, n, "%d cycles", cy);   /* ui7i B6 */
			}
			break;
		case V_BATCAP:
			if (gR.bat_present && !na(gR.bat_cur) && !na(gR.bat_max) && !(gR.bat_max <= 100 && na(gR.bat_design))) {   /* ui7i B6 */
				if (!DBG && gR.bat_cur >= gR.bat_max) snprintf(b, n, "%d mAh, full", gR.bat_max);   /* ui7j: not "6381 of 6381" */
				else if (na(gR.bat_design) || !DBG) snprintf(b, n, "%d of %d mAh", gR.bat_cur, gR.bat_max);   /* review 2: Health has the wear */
				else snprintf(b, n, "%d of %d mAh" MID "%d when new", gR.bat_cur, gR.bat_max, gR.bat_design);
			}
			break;
		case V_BATPOW: {
			if (!gR.bat_present || na(gR.bat_mv)) break;
			MonReadings t = gR;
			t.bat_temp_c100 = MON_NA;
			mon_row_value(&t, R_BAT_POWER, c, sizeof(c));       /* "— · +8.7 W" */
			const char *w = strstr(c, MID);
			if (w && strcmp(w + strlen(MID), DASH))
				snprintf(b, n, "%d.%02d V" MID "%s", gR.bat_mv / 1000, (gR.bat_mv % 1000) / 10, w + strlen(MID));
			else                                   /* r1: no power figure: the voltage alone, no dash */
				snprintf(b, n, "%d.%02d V", gR.bat_mv / 1000, (gR.bat_mv % 1000) / 10);
			break;
		}
		case V_BATTEMP: if (gR.bat_present && !na(gR.bat_temp_c100)) snprintf(b, n, "%d" DEG, (gR.bat_temp_c100 + 50) / 100); break;
		case V_BATPACK:
			if (gR.bat_present && (gR.bat_maker[0] || gR.bat_name[0]))
				batPack(b, n);                      /* pvxps1 */
			break;
		case V_PSRC:
			if (gR.bat_ac == 1) snprintf(b, n, "Power adapter");
			else if (gR.bat_ac == 0) snprintf(b, n, "Battery");
			else if (gR.ec_ok) snprintf(b, n, "%s", (gR.ec[0x40] & 1) ? "Power adapter" : "Battery");
			break;
		case V_LID:
			if (!na(gR.lid)) snprintf(b, n, "%s", gR.lid ? "Open" : "Closed");   /* shots7f P52: the cable has its own row */
			else if (gR.ec_ok) snprintf(b, n, "%s", (gR.ec[0x4C] & 0x40) ? "Open" : "Closed");
			break;
		case V_LANC:                               /* shots7f P52 */
			if (gR.ec_ok) snprintf(b, n, "%s", (gR.ec[0x4C] & 0x20) ? "Plugged in" : "Not plugged in");
			break;
		case V_WAKE:
			mon_row_value(&gR, R_WAKE, b, n);
			if (gR.have_smc && (!b[0] || !strcmp(b, DASH))) {
				if (na(gR.wakes) || gR.wakes == 0) snprintf(b, n, "No sleep since start");
				else snprintf(b, n, "Woke normally (%d since start)", gR.wakes);
			}
			break;
		case V_WAKES: if (gR.have_smc) snprintf(b, n, "%d", na(gR.wakes) ? 0 : gR.wakes); break;
		case V_SSD: mon_row_value(&gR, R_SSD, b, n); break;
		case V_BLVL:
			if (gR.ec_ok) snprintf(b, n, "%d of 9", gR.ec[0x51]);
			else if (!na(gR.ec_blvl)) snprintf(b, n, "%d of 9", gR.ec_blvl);   /* 2.9.4: SMC5920G ec-backlight */
			break;
		case V_L_POWER: powerLight(b, n); break;
		case V_L_CHARGE: chargeLight(b, n); break;
		case V_L_DISK: snprintf(b, n, "Disk activity"); break;
		case V_L_BT: snprintf(b, n, "%s", na(gR.bt) ? "With the Bluetooth radio" : gR.bt ? "On" MID "radio on" : "Off" MID "radio off"); break;
		case V_S_MODEL: snprintf(b, n, "%s", gSys.model[0] ? gSys.model : DASH); break;
		case V_S_CPU: if (gSys.cpu[0]) snprintf(b, n, "%s", gSys.cpu); break;   /* 1529y: cores and threads on their own row */
		case V_S_CORES: {                          /* 3.3.5 / 1529y: hw.physicalcpu and hw.logicalcpu ("4 cores · 8 threads") */
			int c = gSys.ncore > 0 ? gSys.ncore : gSys.ncpu, t = gSys.ncpu;
			if (c <= 0) break;
			if (t > c) snprintf(b, n, "%d" MID "%d threads", c, t);   /* shots7f P42: "Processor cores: 2" */
			else snprintf(b, n, "%d", c);
			break;
		}
		case V_S_SIG: if (gSys.cpusig[0]) snprintf(b, n, "%s", gSys.cpusig); break;
		case V_S_MICRO: if (gSys.microcode) snprintf(b, n, "0x%x", gSys.microcode); break;
		case V_S_BUS: {
			/* 1529y: no bus below 533 MT/s (on a processor without a front-side bus hw.busfrequency is a 100 MHz base, 400
			   "MT/s"), no 0 MB cache (under 1 MB in KB), nothing that is not reported */
			char l2[24] = "", l3[24] = "", fsb[48] = "";
			int kb = gSys.l3_kb ? gSys.l3_kb : gSys.l2_kb;
			if (gSys.l2_kb > 0) snprintf(l2, sizeof(l2), gSys.l2_kb >= 1024 && !gSys.l3_kb ? "%d MB L2" : gSys.l3_kb ?
				"%d KB L2 per core" : "%d KB L2", gSys.l2_kb >= 1024 && !gSys.l3_kb ? gSys.l2_kb >> 10 : gSys.l2_kb);
			if (gSys.l3_kb > 0) snprintf(l3, sizeof(l3), gSys.l3_kb >= 1024 ? "%d MB L3" : "%d KB L3",
				gSys.l3_kb >= 1024 ? gSys.l3_kb >> 10 : gSys.l3_kb);
			if (!gSys.l3_kb && gSys.fsb_mhz >= 533) {   /* E02: from the CPU model; Debug adds the sysctl figure */
				if (gSys.fsb_raw > 0 && gSys.fsb_raw != gSys.fsb_mhz)
					snprintf(fsb, sizeof(fsb), "%d MT/s" MID "%d MHz (reported)", gSys.fsb_mhz, gSys.fsb_raw);
				else
					snprintf(fsb, sizeof(fsb), "%d MT/s (reported)", gSys.fsb_mhz);
			}
			if (!DBG) {                            /* review 2: Full view names the cache only, in plain megabytes */
				if (kb >= 1024) snprintf(b, n, "%d MB", kb >> 10);
				else if (kb > 0) snprintf(b, n, "%d KB", kb);
			} else if (fsb[0] || l2[0] || l3[0])
				snprintf(b, n, "%s%s%s%s%s", fsb, fsb[0] && (l2[0] || l3[0]) ? MID : "", l2, l2[0] && l3[0] ? MID : "", l3);
			break;
		}
		case V_S_MEM: if (gSys.mem_bytes > 0) mon_bytes(gSys.mem_bytes, b, n); break;
		case V_S_GPU:                          /* 1529y: a long name (two chips) without the memory, which then is cut */
			if (gSys.gpu[0] && gSys.vram_mb && (DBG || strlen(gSys.gpu) <= 24)) snprintf(b, n, "%s" MID "%d MB", gSys.gpu, gSys.vram_mb);
			else if (gSys.gpu[0]) snprintf(b, n, "%s", gSys.gpu);
			break;
		case V_S_OS:
			mon_os_line(&gSys, a, sizeof(a));
			{ char *m = strstr(a, MID); if (m) *m = 0; }
			snprintf(b, n, "%s", a);
			break;
		case V_S_KERNEL: if (gSys.kernel[0]) snprintf(b, n, "%s", gSys.kernel); break;
		case V_S_BOOTARGS: snprintf(b, n, "%s", gSys.bootargs[0] ? gSys.bootargs : "None"); break;
		case V_S_OC:
			mon_efi_line(&gSys, a, sizeof(a));
			{ char *m = strstr(a, MID); if (m) *m = 0; }
			snprintf(b, n, "%s", a);
			break;
		case V_S_CFG: snprintf(b, n, "%s", gSys.cfg[0] ? gSys.cfg : DASH); break;
		/* 2.9: BIOS & Firmware tab */
		case V_F_TIER:                             /* shots7f P35: "AspireSMC (made for this laptop)" */
			if (pvM() && pvM()->smcText) {         /* ui7j: a preview of a laptop with its own driver (XPSSMC, LegacySMC) */
				const char *st = pvM()->smcText;
				int k = 0;
				while (st[k] && st[k] != ' ')
					k++;
				snprintf(b, n, "%.*s (made for this laptop)", k, st);
				break;
			}
			snprintf(b, n, "%s (%s)", mon_tier_name(gSys.tier), gSys.tier == MON_TIER_ASPIRE ? "made for this laptop" :
					 gSys.tier == MON_TIER_LAPTOP ? "the maker\xE2\x80\x99s controls" : gSys.tier == MON_TIER_LEGACY ? "sensors only" : "Apple\xE2\x80\x99s own SMC");
			break;
		case V_F_VENDOR: if (gSys.fw_vendor[0]) tidyMaker(gSys.fw_vendor, b, n); break;   /* shots7f P36 */
		case V_F_VER: snprintf(b, n, "%s", gSys.fw_ver[0] ? gSys.fw_ver : DASH); break;
		case V_F_DATE: {                           /* shots7f P36: "06/18/2008" (DMI, US order) -> "18 Jun 2008" */
			static const char *mon[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
			int mm = 0, dd = 0, yy = 0;
			if (!gSys.fw_date[0]) break;
			if (!DBG && sscanf(gSys.fw_date, "%d/%d/%d", &mm, &dd, &yy) == 3 && mm >= 1 && mm <= 12 && dd >= 1 && dd <= 31) {
				if (yy < 100) yy += yy < 70 ? 2000 : 1900;
				snprintf(b, n, "%d %s %d", dd, mon[mm - 1], yy);
			} else
				snprintf(b, n, "%s", gSys.fw_date);
			break;
		}
		case V_F_MODEL: snprintf(b, n, "%s", gSys.model[0] ? gSys.model : DASH); break;
		case V_F_OEM: if (gSys.oem_vendor[0]) tidyMaker(gSys.oem_vendor, b, n); else if (gSys.tier == MON_TIER_VINTAGE) snprintf(b, n, "Apple"); break;
		case V_F_PROD: snprintf(b, n, "%s", gSys.oem_product[0] ? gSys.oem_product : gSys.tier == MON_TIER_VINTAGE ? gSys.model : DASH); break;
		case V_F_BOARD: case V_S_BOARD: boardText(b, n); if (!b[0]) snprintf(b, n, DASH); break;
		case V_F_PROFILE: snprintf(b, n, "%s", gSys.tier == MON_TIER_VINTAGE ? "Real Mac (no profile)" : lapExact()); break;
		case V_F_OC:
			mon_efi_line(&gSys, a, sizeof(a));
			{ char *m = strstr(a, MID); if (m) *m = 0; }
			snprintf(b, n, "%s", a);
			break;
		case V_F_CFG: snprintf(b, n, "%s", gSys.cfg[0] ? gSys.cfg : DASH); break;
		case V_F_SMC:
			if (pvM() && pvM()->smcText) {         /* pvxps1: its own driver, not "Not loaded" */
				snprintf(b, n, "%s", pvM()->smcText);
				break;
			}
			if (!gSys.smc[0] && !gSys.smc_loaded && gSys.lsmc[0])   /* 26 Nov */
				snprintf(b, n, "LaptopSMC %s" MID "%s", gSys.lsmc, gSys.lsmc_kind);
			else                                   /* shots7f P35: the driver's own name */
				snprintf(b, n, "%s%s%s", gSys.smc[0] || gSys.smc_loaded ? mon_smc_name(&gSys) : "", gSys.smc[0] || gSys.smc_loaded ? " " : "", gSys.smc[0] ? gSys.smc : gSys.smc_loaded ? "before 1.5.4" : "Not loaded");
			break;
		case V_F_ARGS: snprintf(b, n, "%s", gSys.bootargs[0] ? gSys.bootargs : "None"); break;
		case V_S_SMC: snprintf(b, n, "%s", pvM() && pvM()->smcText ? pvM()->smcText :   /* pvxps1 */
			gSys.smc[0] ? gSys.smc : gSys.smc_loaded ? "before 1.5.4" : "Not loaded"); break;
		case V_S_UP: mon_duration(gX.uptime_s, b, n); break;
		case V_S_LOAD:
			if (!DBG) {                            /* review 2: Full view says how busy in a word and a percentage. 7b: */
				int pc = cpuAll(0);                /* the processor use (all cores on average), not load average / cores */
				if (!na(pc))
					snprintf(b, n, "%s" MID "%d %%", pc < 15 ? "Quiet" : pc < 40 ? "Light" : pc < 75 ? "Busy" : "Very busy",
						pc > 100 ? 100 : pc < 0 ? 0 : pc);
			} else if (!na(gX.load100[0]))
				snprintf(b, n, "%d.%02d" MID "%d.%02d" MID "%d.%02d", gX.load100[0] / 100, gX.load100[0] % 100,
						 gX.load100[1] / 100, gX.load100[1] % 100, gX.load100[2] / 100, gX.load100[2] % 100);
			break;
		case V_S_DISK:
			if (gX.disk_total > 0) { mon_store_size(gX.disk_free, a, sizeof(a)); snprintf(b, n, "%s free", a); }   /* shots7f P16: as Storage */
			break;
		case V_ST_SPACE:                               /* 2.7: Storage tab, decimal like the Finder */
			if (gX.disk_total > 0) {
				mon_store_size(gX.disk_free, a, sizeof(a));
				mon_store_size(gX.disk_total, c, sizeof(c));
				snprintf(b, n, "%s free of %s", a, c);
			}
			break;
		case V_S_ECT:
			if (gR.ec_ok) snprintf(b, n, "%d" DEG MID "%d" DEG MID "%d" DEG, gR.ec[0x58], gR.ec[0x59], gR.ec[0x54]);
			else snprintf(b, n, "Read once a minute; none yet.");   /* shots7f P42: one line until the first snapshot */
			break;
		case V_S_ECFLAGS:
			if (gR.ec_ok) snprintf(b, n, "40:%02x  43:%02x  4C:%02x  60:%02x", gR.ec[0x40], gR.ec[0x43], gR.ec[0x4C], gR.ec[0x60]);
			else {                                     /* 2.9.4: the radio-gates text carries EC 0x60 */
				const char *g = strstr(gR.gates, "0x60 = ");
				if (g && g[7] && g[8]) snprintf(b, n, "60:%c%c", g[7], g[8]);
			}
			break;
		case V_S_ECMISC:
			if (gR.ec_ok) snprintf(b, n, "Level %d" MID "%d %%", gR.ec[0x51], gR.ec[0x77]);
			break;
		case V_S_GATES:
			if (gR.gates[0]) {
				int w = strstr(gR.gates, "WiFi button on") != 0, t = strstr(gR.gates, "BT button on") != 0;
				if (w && t) snprintf(b, n, "Both buttons work");   /* 2.9.4: the long form did not fit the row; shots7f P33 */
				else snprintf(b, n, "Wi-Fi %s" MID "Bluetooth %s", w ? "works" : "ignored", t ? "works" : "ignored");
			}
			break;
		default: break;
	}
	(void)d;
}

static void footerLine(void);
static char gOsFull[220];
static void osLineShow(void) {                     /* UI round 7: "OS X 10.9.5"; Debug view adds the build and the driver */
	char t[220];
	if (!gOsLine)
		return;
	snprintf(t, sizeof(t), "%s", gOsFull);
	if (gMode != 2) {
		char *c = strstr(t, " ("), *m = strstr(t, MID);
		if (m && (!c || m < c))
			c = m;
		if (c)
			*c = 0;
	}
	fitText(gOsLine, t);
	setStr(gOsLine, "setToolTip:", gMode == 2 ? gOsFull : gPreview ? "The system this preview shows." :
		"The system that is running now.");        /* r1: the build and the driver's version in Debug View only */
}
static void osLineSet(const char *s) { snprintf(gOsFull, sizeof(gOsFull), "%s", s); osLineShow(); }
static void hwLine(char *out, size_t n) {          /* r1: the Mac model identifier in Debug View only */
	mon_hw_line(&gSys, out, n);
	size_t l = strlen(out), m = strlen(gSys.model), d = strlen(MID);
	if (gMode != 2 && m && l > m + d && !strcmp(out + l - m, gSys.model) && !strncmp(out + l - m - d, MID, d))
		out[l - m - d] = 0;
}
static void headerLines(void) {
	char line[220];
	const PvMachine *pm = pvM();
	if (pm) {                                      /* 26 Nov: the previewed machine, from its made-up gSys */
		if (gMode == 2)                            /* UI round 7: the driver's name in Debug view only */
			snprintf(line, sizeof(line), "%s" MID "%s" MID "Preview", pm->name, pm->drv);   /* shots7f P14 */
		else
			snprintf(line, sizeof(line), "%s" MID "Preview", pm->name);
		fitText(gNameLine, line);
		hwLine(line, sizeof(line));
		fitText(gHwLine, line);
		setStr(gHwLine, "setToolTip:", line);
		mon_os_line(&gSys, line, sizeof(line));
		char *mid = pm->smcText ? strstr(line, MID) : 0;
		if (mid)
			snprintf(mid, sizeof(line) - (size_t)(mid - line), MID "%s", pm->smcText);
		osLineSet(line);
		mon_efi_line(&gSys, line, sizeof(line));
		fitText(gEfiLine, line);
		setStr(gEfiLine, "setToolTip:", line);
		return;
	}
	snprintf(line, sizeof(line), "%s", gSys.tier == MON_TIER_VINTAGE ? (gSys.mac_name[0] ? gSys.mac_name : gSys.model[0] ? gSys.model : "Mac") :
			 gSys.tier == MON_TIER_LEGACY && !gSys.lap[0] ? "PC" : lapExact());
	if (gMode == 2 && gSys.tier != MON_TIER_VINTAGE)   /* UI round 7: the driver's name in Debug view only (shots7f P02: none on a Mac) */
		snprintf(line + strlen(line), sizeof(line) - strlen(line), MID "%s", mon_tier_name(gSys.tier));
	fitText(gNameLine, line);
	hwLine(line, sizeof(line));
	fitText(gHwLine, line);
	setStr(gHwLine, "setToolTip:", line);
	mon_os_line(&gSys, line, sizeof(line));
	osLineSet(line);
	mon_efi_line(&gSys, line, sizeof(line));
	fitText(gEfiLine, line);
	setStr(gEfiLine, "setToolTip:", line);
	footerLine();                                  /* 1529y: the tier may have changed (a preview, a driver loaded) */
}

/* what a row means, for its tool tip */
static const char *valHelp(int v) {
	switch (v) {
		case V_CORE0: case V_CORE1:
			if (manyCpu())                         /* 1529y */
				return v == V_CORE0 ? (gU == &gUIs[1] ? "How busy the whole processor is, on average." :
					"How busy the processor is, all its cores and threads on average, and its temperature.") :
					"How busy the busiest processor thread is.";
			return gU == &gUIs[1] ? "How busy this processor core is." : "How busy this processor core is, the speed it is running at and its temperature.";
		case V_TURBO: return DBG ? "Turbo (Intel Dynamic Acceleration): one core runs above its normal top speed while the other rests." :
			"Turbo: one core runs above its normal top speed while the other rests.";
		case V_MULT: return "Clock multiplier and bus speed; multiplier x bus = the core\xE2\x80\x99s clock.";
		case V_VOLT: return "Voltage the processor is asking for at its current speed.";
		case V_THROT: return "Whether the processor has slowed itself because it got too hot since start.";
		case V_GUARD: if (gR.guard[0]) {
				static char gt[512];
				/* r1: a long report carries the steps itself ("fan to level 4 from 80 C, limited from 88 C ..."): never over 140 */
				snprintf(gt, sizeof(gt), strlen(gR.guard) > 48 ? "The driver\xE2\x80\x99s heat guard: %.110s." :
					"The driver\xE2\x80\x99s heat guard: %s. Fan to top from 80" DEG ", speed limited from 88" DEG
					", half pace at 95" DEG ".", gR.guard);
				return gt;
			}
			return "The driver\xE2\x80\x99s heat guard: fan to top from 80" DEG ", speed limited from 88" DEG ", half pace at 95" DEG ".";
		case V_PLIMIT: {
			static char pt[260];
			int tg = na(gR.plimit_target) ? 88 : gR.plimit_target;
			snprintf(pt, sizeof(pt), "The top speed the processor may use now; lowered step by step %s %d" DEG " to cool it. "
				"None = full speed.", !na(gR.up_core) && !na(gR.up_sensor) ? "from" : "above", tg);   /* "from": SMC5920G 1.5.26 */
			return pt;
		}
		case V_CPUT: return "Hottest core now, and the temperature at which the processor starts to slow itself.";
		case V_MEMUSED: return "Memory in use out of the memory installed.";
		case V_MEM1: return DBG ? "Memory the system itself holds, and memory your open applications use." :
			"Memory the system itself needs, and memory your open apps are using.";
		case V_MEM2: return DBG ? "Inactive: recently used, kept in case it is needed again. Free: not used at all." :
			"Memory kept in case it is needed again, and memory not used at all.";
		case V_MEMCOMP: return "Memory the system has squeezed to make room, instead of moving it to the disk.";
		case V_SWAP: return "How much has been moved from memory to the disk because memory ran short.";
		case V_GPULOAD: return "How busy the graphics chip is.";
		case V_VRAM: return "Video memory in use out of what the graphics chip has.";
		case V_GPUT: return "Temperature of the graphics chip.";
		case V_GPUCLK: return DBG ? "Speed of the graphics chip: core, shader and memory clocks. They rise under load and drop on battery." :
			"How fast the graphics chip is running. It rises under load and drops on battery.";
		case V_T_CORES: return "Temperature of each processor core.";
		case V_T_PROX: return "Processor temperature as the laptop\xE2\x80\x99s own controller measures it (it sets the fan from this).";
		case V_T_GPU: return DBG ? "Graphics chip temperature: its own sensor, and the controller\xE2\x80\x99s reading." :
			"Temperature of the graphics chip.";
		case V_T_MISC: return smcRows() && !na(gR.mch_t) ? "Chipset and battery temperatures." :
			"Temperature of the battery.";        /* the same test as the row's name */
		case V_FAN: return "How fast the fan is spinning. It is set from the temperatures.";
		case V_FANEC: return "The fan level (0 - 4) the controller has chosen and the temperature it chose it from.";
		case V_FANWIN: return "The speed range of the current fan level.";
		case V_BATCHG: return "How full the battery is.";
		case V_BATSTATE: return "Charging, running on battery or full, with the time left when OS X has an estimate.";
		case V_BATHEALTH: return "How much the battery still holds compared with new, and its charge cycles.";
		case V_BATCAP: return DBG ? "Charge now, charge when full, and the design capacity." : "Charge now and charge when full.";
		case V_BATPOW: return "Battery voltage and the power flowing out of it (negative) or into it.";
		case V_BATTEMP: return "Battery temperature.";
		case V_BATPACK: return "Who made the battery pack.";
		case V_PSRC: return "Whether the laptop is running from the power adapter or the battery.";
		case V_LID: return "The lid switch. Closing the lid puts the laptop to sleep; press a key or the power button to wake it.";
		case V_WAKE: return "How the last wake from sleep went.";
		case V_WAKES: return "Times the laptop has woken from sleep since it was started.";
		case V_SSD: return "Whether the drive\xE2\x80\x99s link is allowed to save power while idle.";
		case V_BLVL: return "Backlight level (0 - 9) as the laptop\xE2\x80\x99s controller has it.";
		case V_L_POWER: case V_L_CHARGE: case V_L_DISK: case V_L_BT: return "This light is driven by the laptop itself; shown as it is now.";
		case V_S_UP: return "How long this system has run since its last start or restart.";
		case V_S_LOAD: {                           /* 1529y: as many threads as this processor has */
			static char lt[200];
			int t = gSys.ncpu > 0 ? gSys.ncpu : 2;
			if (!DBG)                              /* 7b */
				return "How much of the processor is in use right now, all cores on average.";
			snprintf(lt, sizeof(lt), "Average number of programs wanting the processor over the last 1, 5 and 15 minutes. Above %d "
				"means every %s is busy.", t, gSys.ncore > 0 && t > gSys.ncore ? "thread" : "core");
			return lt;
		}
		case V_S_CORES: return DBG ? "Processor cores, and the threads they run at once (two per core with Hyper-Threading)." :
			"How many processor cores there are, and how many tasks they run at once.";
		case V_S_DISK: return "Space used and free on the startup disk.";
		case V_ST_SPACE: return "Space used and free on the startup volume (in the Finder\xE2\x80\x99s units: 1 GB = 1000 MB).";
		case V_S_BOOTARGS: return "Options the system was started with (from the EFI config).";
		case V_S_CFG:
			if (strstr(gSys.cfg, "installer"))             /* 2.9.4 (26 Nov 00:05 boot) */
				return "This start used the INSTALLER config (for a USB stick): it has no AppleALC, ACPIBacklight or Ethernet driver on "
					"10.7 - 10.9, so the built-in speakers, brightness and Ethernet are missing. Install EFI with 'the installed system'.";
			return "Which EFI config file this start used.";
		case V_S_OC: return "The boot loader and its build.";
		/* r1: the driver, loader and config names in Debug View only; Full View says it in plain words */
		case V_F_TIER: return DBG ? "Which of this package\xE2\x80\x99s drivers serves this machine." : "The support software that fits this kind of machine.";
		case V_F_VENDOR: case V_F_VER: case V_F_DATE: return DBG ? "What the firmware (BIOS) says about itself; with OpenCore this is the description it passes on." :
			v == V_F_VENDOR ? "Who made the firmware, as it reports itself." : v == V_F_VER ? "The firmware\xE2\x80\x99s version, as it reports itself." :
			"The firmware\xE2\x80\x99s date, as it reports itself.";
		case V_F_MODEL: {
			static char t[100];
			if (DBG)
				return "The Mac model the system takes this laptop for.";
			snprintf(t, sizeof(t), "The Mac model the system takes %s for.", thisName(1));
			return t;
		}
		case V_F_OEM: case V_F_PROD: case V_F_BOARD: case V_S_BOARD: {
			static char t[220];
			if (!DBG && v == V_F_OEM)
				return "The maker\xE2\x80\x99s name, as the machine itself reports it.";
			if (!DBG && v == V_F_PROD)
				return "The model name, as the machine itself reports it.";
			if (DBG)
				snprintf(t, sizeof(t), "%s\xE2\x80\x99s own names, from its %s (SMBIOS)%s. Blank: the boot loader did not pass them.",
					thisName(0), nmKind() == MON_NM_MAC ? "firmware" : "BIOS", nmKind() == MON_NM_MAC ? "" : ", as OpenCore passes them on");
			else
				snprintf(t, sizeof(t), "%s\xE2\x80\x99s own names, as its %s reports them.", thisName(0),
					nmKind() == MON_NM_MAC ? "firmware" : "BIOS");
			return t;
		}
		case V_F_PROFILE: return DBG ? "Which laptop model the installed EFI is set up for." :
			"The laptop model Install EFI was set up for.";
		/* r1: the rows that had no text of their own */
		case V_S_MODEL: return "The Mac model the system sees.";
		case V_S_CPU: return "The processor that is installed.";
		case V_S_BUS: return DBG && !gSys.l3_kb && gSys.fsb_mhz >= 533 ? "Bus speed, and the processor\xE2\x80\x99s own fast memory (cache)." :
			"The processor\xE2\x80\x99s own fast memory.";   /* Debug View's "FSB · cache" row shows the bus too */
		case V_S_MEM: return "How much memory is installed.";
		case V_S_GPU: return "The graphics chip and its video memory.";
		case V_S_OS: return "The version of the system that is running.";
		case V_F_OC: return "The software that starts the system.";
		case V_F_SMC: return "The version of the laptop support software.";
		case V_S_SIG: return "The processor\xE2\x80\x99s family, model and stepping.";
		case V_S_MICRO: return "The processor\xE2\x80\x99s microcode version.";
		case V_S_KERNEL: return "The Darwin kernel version.";
		case V_S_ECT: return "The controller\xE2\x80\x99s own temperature readings.";
		case V_S_ECFLAGS: return "Raw status bytes from the controller\xE2\x80\x99s memory.";
		case V_S_ECMISC: return "The controller\xE2\x80\x99s backlight level and battery charge.";
		case V_F_CFG: return "The config file this start used.";
		case V_F_ARGS: return "The options the system was started with.";
		case V_LANC: return "Whether an Ethernet cable is plugged in.";
		case V_S_GATES: return "Whether the wireless and Bluetooth buttons on the front are being watched.";
		default: return "";
	}
}

/* ---- 2.7: what the dots say ---- */
static MonStore gSt;
static int hottestCpu(void) {
	int a = gR.cpu_t[0], b = gR.cpu_t[1];
	return na(a) ? b : na(b) ? a : a > b ? a : b;
}
static int gpuTemp(void) { return !na(gR.gpu_t) ? gR.gpu_t : gR.ec_gpu_t; }
/* ---- 26 Nov: Preview (see the top of the file). The made-up machine's data, its extra tabs, the shield, the sheet ---- */
/* fixed sample pages for the tabs this pane does not have (XPSSMC and LegacySMC panes' layout) */
typedef struct { int col; const char *title; int icon, dot; const char *word, *rows[8][2], *btn[4], *text; } PvCard;
static const PvCard kPvMock[5][7] = {
	{   /* XPS 15 9550: SD Card */
		{0, "SD card reader", MON_ICON_SDCARD, DOT_GREEN, "Card in", {{"Reader", "Realtek RTS525A" MID "ready"},
			{"Card", "SanDisk Extreme 64 GB" MID "read and write"}, {"~Card speed", "UHS-I SDR104" MID "about 90 MB/s"},
			{"Disk", "disk1" MID "EOS_DIGITAL (ExFAT)"}}},
		{0, "Last check (start, sleep, wake)", PI_CLOCK, 0, 0, {{0}}, {0},
			"The reader came back after the last wake."},
		{1, "Tools", PI_WRENCH, 0, 0, {{"Last action", DASH}}, {"Power Saving Off", "Reset Reader"}},
	},
	{   /* XPS 15 9550: Thunderbolt */
		{0, "Thunderbolt and USB-C port", MON_ICON_PLUG, DOT_GREEN, "Working", {{"Thunderbolt", "Alpine Ridge" MID "ready"},
			{"USB-C devices", "Nothing plugged in"}, {"~Port chip", "Asleep, wakes when you plug in"}, {"Port power", "Automatic"}}},
		{1, "Tools", PI_WRENCH, 0, 0, {{"Last action", DASH}}, {"Refresh", "Force Power On", "Force Power Off", "Reset Port"}},
	},
	{   /* XPS 15 9550: Keyboard & BIOS */
		{0, "Keyboard", PI_KEYBOARD, 0, 0, {{"Backlight", "Bright"}, {"Light off (battery)", "1 minute"},
			{"Light off (adapter)", "Never"}, {"Function keys", "Media keys first"}, {"Fn Lock", "On"}}},
		{0, "Power", MON_ICON_POWER, 0, 0, {{"USB PowerShare", "Off"}, {"Wake on USB", "Off"}, {"Lid switch", "On"},
			{"Battery charging", "Adaptive"}}},
		{0, "Boot", PI_LAYERS, 0, 0, {{"Fastboot", "Minimal"}, {"Extend POST time", "0 s"}}},
		{1, "Performance", PI_GAUGE, 0, 0, {{"SpeedStep", "Automatic"}, {"C-states", "On"}, {"Turbo Boost", "On"},
			{"Hyper-Threading", "On"}, {"VT for Direct I/O", "On"}}},
		{1, "Devices", MON_ICON_PLUG, 0, 0, {{"Wireless LAN", "On"}, {"Bluetooth", "On"}, {"Camera", "On"},
			{"SD card reader", "On"}}},
		{1, "Thunderbolt", MON_ICON_PLUG, 0, 0, {{"Thunderbolt", "On"}, {"Security level", "User authorization"}},
			{"Read Again"}},
	},
	{   /* Latitude E6230: Wireless & SD */
		{0, "Wireless switch", MON_ICON_RADIO, DOT_GREEN, "On", {{"Switch", "On"}, {"It turns off", "Wi-Fi and Bluetooth"},
			{"Wi-Fi radio", "On"}, {"Bluetooth radio", "On"}, {"Wi-Fi card", "Broadcom BCM4352"}, {"~BIOS report", "Radios on"},
			{"~WMI events", "3"}}, {"Turn Radios Back On"}},
		{1, "SD card reader", MON_ICON_SDCARD, DOT_GREEN, "Card in", {{"Reader", "O2 Micro OZ600" MID "ready"},
			{"Card", "16 GB" MID "read and write"}, {"Disk", "disk2" MID "NIKON"}, {"~Driver", "VoodooSDHC"},
			{"~Connection", "PCI Express"}, {"Eject menu", "In the menu bar"}}},
		{1, "Tools", PI_WRENCH, 0, 0, {{"Last action", DASH}}, {"Read Again"}},
	},
	{   /* Latitude E6230: Keyboard & BIOS */
		{0, "Keyboard", PI_KEYBOARD, 0, 0, {{"Backlight", "Dim"}, {"Light off (battery)", "10 seconds"},
			{"Light off (adapter)", "1 minute"}, {"Fn Lock", "Off"}}},
		{0, "Wireless", MON_ICON_RADIO, 0, 0, {{"Wireless switch", "Wi-Fi and Bluetooth"}, {"Wi-Fi", "On"}, {"Bluetooth", "On"}}},
		{1, "Performance", PI_GAUGE, 0, 0, {{"SpeedStep", "On"}, {"C-states", "On"}, {"Turbo Boost", "On"},
			{"Hyper-Threading", "On"}}},
		{1, "Power", MON_ICON_POWER, 0, 0, {{"Wake on LAN", "Off"}, {"USB PowerShare", "On"}, {"Battery charge", "Adaptive"}},
			{"Read Again"}},
	},
};
static void tabMock(id v, int n) {
	if (n < 0 || n >= (int)(sizeof(kPvMock) / sizeof(kPvMock[0])))
		return;
	for (int col = 0; col < 2; col++) {
		CGFloat x = col ? COL_R : COL_L, y = 6;
		int first = 1;
		for (int i = 0; i < 7; i++) {
			const PvCard *c = &kPvMock[n][i];
			if (!c->title || c->col != col)
				continue;
			y = section(v, x, first ? 6 : y + 10, c->title, c->icon);
			first = 0;
			if (c->word) {                             /* a state dot as dotAt() draws it, fixed */
				setStr(label(v, R(x + COL_W - 172, gHdrY + 1, 154, 15), c->word, 11.0, 0, uiSecondaryColor(), 1), "setToolTip:",
					"Sample status for this preview.");
				id iv = mRect(m0(C("NSImageView"), "alloc"), "initWithFrame:", R(x + COL_W - 15, gHdrY, 16, 16));   /* 1529v (ui): as dotAt() */
				mLong(iv, "setImageScaling:", 0);
				m1(iv, "setImage:", dotImage(c->dot));
				setStr(iv, "setToolTip:", "Sample status for this preview.");
				m1(v, "addSubview:", iv);
				m0(iv, "release");
			}
			for (int r = 0; r < 8 && c->rows[r][0]; r++) {
				id f = 0;
				const char *rn = c->rows[r][0];
				if (rn[0] == '~' && !DBG)              /* shots7f P49: "~": a Debug view row */
					continue;
				y = rowAt(v, x, y, rn[0] == '~' ? rn + 1 : rn, &f, 122);
				setStr(f, "setStringValue:", c->rows[r][1]);
				{                                      /* r1: the row's name (rowAt's label before the value) and its value */
					id sv = m0(v, "subviews");
					long cn = mGetLong(sv, "count");
					if (cn >= 2)
						setStr(mIdx(sv, "objectAtIndex:", cn - 2), "setToolTip:", "Sample reading for this preview.");
					setStr(f, "setToolTip:", "Sample reading for this preview.");
				}
			}
			int nb = 0;
			while (nb < 4 && c->btn[nb])
				nb++;
			if (nb == 1 && !strcmp(c->btn[0], "Turn Radios Back On") && gPv.scen != SC_RADIOS)
				nb = 0;                                /* shots7f P49: only while the made-up radios are off */
			for (int b = 0; b < nb; b++) {             /* shots7f P06 */
				id bt = button(v, gridR(x, COL_W, b, y + 4 + (b / 2) * 28, 26), c->btn[b], "refresh:", 0);
				setStr(bt, "setToolTip:", "Sample button: it does nothing in a preview.");
				if (nb == 1) {                         /* shots7f P49: a lone button as wide as its title */
					NSRect br = uiFrame(bt);
					br.size.width = uiFit(bt);
					mRect(bt, "setFrame:", br);
				}
			}
			if (nb)
				y += 4 + ((nb + 1) / 2) * 28 + 4;
			if (c->text) {
				y += wrapFit(wrapped(v, R(x - 2, y + 2, COL_W + 4, 44), c->text)) + 2;   /* r1: as tall as its text */
			}
		}
		if (!first)
			endCard(v, y);
	}
}

/* the made-up readings: a slow wave and a little noise so the graphs and bars move as they do live */
static unsigned gPvSeed;
static int pvRand(int n) { gPvSeed = gPvSeed * 1103515245u + 12345u; return n > 0 ? (int)((gPvSeed >> 16) % (unsigned)n) : 0; }
static int pvTick(void) { return (int)(CFAbsoluteTimeGetCurrent() / 2.0); }
static int pvWave(int period, int amp) {
	int t = pvTick() % period, h = period / 2;
	return (t < h ? t : period - t) * amp / (h ? h : 1);
}
static int pvSecs(void) { double s = CFAbsoluteTimeGetCurrent() - gPv.t0; return s > 0 ? (int)s : 0; }
#define PVSET(f, v) snprintf((f), sizeof(f), "%s", (v) ? (v) : "")

static void pvSys(MonSysInfo *s) {
	const PvMachine *m = pvM();
	if (!m)
		return;
	memset(s, 0, sizeof(*s));
	PVSET(s->os_ver, kPvOs[gPv.os].ver);
	PVSET(s->os_build, kPvOs[gPv.os].build);
	PVSET(s->kernel, kPvOs[gPv.os].kernel);
	PVSET(s->model, m->model);
	PVSET(s->lap, m->lap);
	PVSET(s->cpu, m->cpu);
	PVSET(s->gpu, m->gpu);
	PVSET(s->cpusig, m->cpusig);
	{   /* 26 Nov: the memory a laptop of that processor generation carries (Debug view side text) */
		const char *mm = strstr(m->cpusig ? m->cpusig : "", "model ");
		int mo = 0;
		for (const char *q = mm ? mm + 6 : ""; *q >= '0' && *q <= '9'; q++)
			mo = mo * 10 + (*q - '0');
		static const struct { int lo, hi; const char *t, *sp; } mg[] = {{14, 15, "DDR2", "667 MHz"}, {22, 23, "DDR2", "800 MHz"},
			{37, 46, "DDR3", "1333 MHz"}, {58, 58, "DDR3", "1600 MHz"}, {60, 70, "DDR3L", "1600 MHz"}, {78, 94, "DDR4", "2133 MHz"},
			{142, 158, "DDR4", "2400 MHz"}, {0, 0, 0, 0}};
		for (int i = 0; mg[i].t; i++)
			if (mo >= mg[i].lo && mo <= mg[i].hi) { PVSET(s->mem_type, mg[i].t); PVSET(s->mem_speed, mg[i].sp); break; }
	}
	PVSET(s->fw_vendor, m->fwV);
	PVSET(s->fw_ver, m->fwVer);
	PVSET(s->fw_date, m->fwDate);
	PVSET(s->oem_vendor, m->oemV);
	PVSET(s->oem_product, m->oemP);
	PVSET(s->oem_board, m->oemB);
	int drv = kPvCfg[gPv.cfg].drv;
	s->tier = m->tier;
	if (m->tier == MON_TIER_VINTAGE)               /* shots7f P02: a real Mac's own name */
		PVSET(s->mac_name, m->name);
	if (m->tier != MON_TIER_VINTAGE) {
		PVSET(s->oc, "1.0.8 RELEASE");
		PVSET(s->cfg, kPvCfg[gPv.cfg].cfg);
		snprintf(s->bootargs, sizeof(s->bootargs), "keepsyms=1%s%s", kPvCfg[gPv.cfg].args[0] ? " " : "", kPvCfg[gPv.cfg].args);
	}
	if (m->tier == MON_TIER_ASPIRE) {
		if (drv) {
			PVSET(s->smc, "1.5.23");
			s->smc_loaded = 1;
		} else
			s->tier = MON_TIER_LEGACY;                 /* no SMC5920G: the LegacySMC identity, as live */
	} else if (m->tier == MON_TIER_LAPTOP) {
		if (drv) {
			PVSET(s->lsmc, "1.0.0");
			PVSET(s->lsmc_kind, m->kind);
		} else
			s->tier = MON_TIER_LEGACY;
	}
	s->vram_mb = m->vramMB;
	s->ncpu = m->threads;
	s->ncore = m->threads == 6 ? 6 : m->threads > 2 ? m->threads / 2 : m->threads;   /* 1529y: the previews' Core i (the
	                                                   desktop's six-core i5 has no Hyper-Threading) */
	s->l2_kb = m->l2KB;
	s->l3_kb = m->l3KB;                            /* shots7f P49 */
	{   /* shots7f P49: "family 6 model 58 stepping 9, microcode 0x21" -> the live form, the microcode in its own row */
		int fa = 0, mo = 0, st = 0;
		unsigned mc = 0;
		if (m->cpusig && sscanf(m->cpusig, "family %d model %d stepping %d, microcode 0x%x", &fa, &mo, &st, &mc) == 4) {
			snprintf(s->cpusig, sizeof(s->cpusig), "Family %d" MID "model %d" MID "stepping %d", fa, mo, st);
			s->microcode = (int)mc;
		}
	}
	s->fsb_mhz = m->fsb;
	s->fsb_raw = m->bus;                         /* E02 */
	s->mem_bytes = (long long)m->memGB << 30;
}

static void pvReadings(MonReadings *r) {
	const PvMachine *m = pvM();
	mon_clear(r);
	if (!m)
		return;
	int sc = gPv.scen, el = pvSecs();
	gPvSeed = (unsigned)pvTick() * 2654435761u + 7u;
	int aspire = gSys.tier == MON_TIER_ASPIRE, busy = sc == SC_BUSY, idle = sc == SC_IDLE;
	int onBat = sc == SC_BATTERY || sc == SC_LOWBAT, chg = sc == SC_CHARGING;
	int base = idle ? 45 : busy ? (aspire ? 97 : 93) : 57;
	r->have_smc = aspire;
	for (int k = 0; k < 2; k++) {
		int load = busy ? 90 + pvRand(10) : idle ? 1 + pvRand(4) : 10 + pvWave(30, 34) + pvRand(9);
		int mhz = busy ? (aspire ? 2000 : m->mhz * 85 / 100) : load > 35 ? m->mhz : m->mhz * 48 / 100;
		r->cpu_t[k] = base + pvWave(18, 5) + pvRand(3) - 2 * k;
		r->cpu_mhz[k] = mhz + pvRand(15);
		r->cpu_busy_pm[k] = load * 10;
		r->cpu_ratio[k] = m->bus ? mhz * 10 / m->bus : MON_NA;
		r->cpu_mhz_max[k] = m->mhz + (m->bus == 100 ? 800 : 0);   /* Turbo Boost on the newer ones */
	}
	r->tjmax = m->tjmax;
	r->cpu_nominal_khz = r->cpu_tsc_khz = m->mhz * 1000;
	r->max_ratio_x10 = m->bus ? m->mhz * 10 / m->bus : MON_NA;
	if (m->dgpu) {
		r->gpu_t = base - 3 + pvRand(3);
		r->gpu_core = busy ? 475 : 169;
		r->gpu_shader = busy ? 950 : 338;
		r->gpu_mem = busy ? 702 : 100;
	}
	if (m->fanMax)
		r->fan_rpm = idle ? (m->battery ? 0 : 640) : busy ? m->fanMax - pvRand(120) : m->fanMax * 55 / 100 + pvWave(24, 300);
	if (aspire) {
		static const int lv[4][2] = {{1800, 2300}, {2400, 2900}, {3000, 3500}, {3800, 4500}};
		memcpy(r->lvl_rpm, lv, sizeof(lv));
		r->mch_t = base - 4;
		r->ec_t = base - 7;
		r->ec_gpu_t = r->gpu_t - 1;
		r->fan_auto = 1;
		r->fan_held = 0;
		r->fan_menu = 0;
		r->cool = kPvCfg[gPv.cfg].cool;
		r->wlan = r->bt = sc == SC_RADIOS ? 0 : 1;
		r->wake_stage = 7;
		r->wakes = 2;
		r->lid = 1;
		r->ec_blvl = onBat ? 5 : 7;
		r->ec_ok = 1;                              /* shots7f P42: the preview's EC snapshot */
		r->ec[0x58] = (unsigned char)(base - 7); r->ec[0x59] = (unsigned char)(base - 9); r->ec[0x54] = (unsigned char)(base - 12);
		r->ec[0x40] = onBat ? 0x00 : 0x01; r->ec[0x43] = 0x10; r->ec[0x4C] = 0x60; r->ec[0x60] = 0x03;
		r->ec[0x51] = (unsigned char)r->ec_blvl; r->ec[0x77] = (unsigned char)(onBat ? 64 : 100);
		r->led_mode = sc == SC_LIGHTS ? MON_LED_OFF : MON_LED_AUTO;
		r->led_user = 0xFF;
		r->led_gpio = 1;
		PVSET(r->led, sc == SC_LIGHTS ? "off (all lights off)" : sc == SC_RADIOS ? "off (radio off)" : "on (radio on)");
		r->kbd_leds = sc == SC_LIGHTS ? 0 : MON_KBD_ALL;
		PVSET(r->guard, "on: fan to level 4 from 80 C, limited from 88 C, half pace from 95 C");
		r->plimit = r->plimit_now = busy ? 2 : 0;
		r->plimit_mhz = busy ? 2000 : m->mhz;
		r->plimit_target = r->cool ? r->cool : 88;
		r->throttle_s = busy ? 140 + el : 0;
		r->throttle_ev = busy ? 3 : 0;
		PVSET(r->throttle, busy ? "slowed to 2.00 GHz at 89 C" : "full speed");
		r->speed_cap = busy ? 2000 : 0;            /* 26 Nov: SMC5920G 1.5.26 */
		r->speed_full = m->mhz;
		r->guard_stage = 0;
		r->guard_t = busy ? 90 : 62;
		r->up_core = r->cool ? r->cool - 7 : 81;   /* shown +1: full speed again at 82 C */
		r->up_sensor = (r->cool ? r->cool + 8 : 95) - 6;
		PVSET(r->bt_wake, "Bluetooth answered after the last wake (0.8 s); nothing restarted.");
		PVSET(r->gates, sc == SC_RADIOS ? "WiFi button on, BT button on, both radios off" : "WiFi button on, BT button on");
		PVSET(r->sata, "host LPM off");
	}
	if (!m->battery && m->tier == MON_TIER_VINTAGE && !strncmp(m->name, "iMac", 4))
		r->bright = 70;                            /* as7g: the iMac's built-in screen */
	if (m->battery) {
		r->bright = onBat ? 55 : 80;
		r->bat_present = 1;
		r->bat_design = m->batDesign;
		r->bat_max = m->batDesign * 86 / 100;
		r->bat_cycles = 214;
		int pct = sc == SC_LOWBAT ? 8 : sc == SC_BATTERY ? 71 - (el / 60) % 20 : chg ? 46 + (el / 30) % 50 : 100;
		r->bat_cur = r->bat_max * pct / 100;
		r->bat_ac = !onBat;
		r->bat_charging = chg;
		r->bat_full = !onBat && !chg;
		r->bat_ma = chg ? 2100 : onBat ? -(busy ? 3200 : 1400) : 0;
		r->bat_mv = 11100 + pct * 12;
		r->bat_temp_c100 = chg ? 3350 : 3020;
		r->bat_time = onBat ? r->bat_cur * 60 / (busy ? 3200 : 1400) : chg ? 95 : MON_NA;
		PVSET(r->bat_maker, m->batMaker);
		PVSET(r->bat_name, m->batName);
	} else
		r->bat_present = 0;
}

static void pvStats(MonStats *x) {
	const PvMachine *m = pvM();
	memset(x, 0, sizeof(*x));
	if (!m)
		return;
	int sc = gPv.scen, el = pvSecs(), sum = 0;
	gPvSeed = (unsigned)pvTick() * 40503u + 11u;
	x->ncpu = m->threads < MON_MAXCPU ? m->threads : MON_MAXCPU;
	for (int k = 0; k < x->ncpu; k++) {
		x->cpu_pct[k] = sc == SC_BUSY ? 88 + pvRand(12) : sc == SC_IDLE ? pvRand(4) : 8 + pvWave(30, 30) + pvRand(12);
		sum += x->cpu_pct[k];
	}
	long long gb = 1LL << 30;
	x->mem_total = (long long)m->memGB * gb;
	x->mem_wired = x->mem_total * 18 / 100;
	x->mem_active = x->mem_total * (sc == SC_BUSY ? 58 : sc == SC_IDLE ? 20 : 33 + pvWave(40, 4)) / 100;
	x->mem_inactive = x->mem_total * 16 / 100;
	x->mem_compressed = paneDarwin() >= 13 ? x->mem_total * 6 / 100 : 0;
	x->mem_free = x->mem_total - x->mem_wired - x->mem_active - x->mem_inactive - x->mem_compressed;
	x->mem_used = x->mem_wired + x->mem_active + x->mem_compressed;
	x->swap_total = gb;
	x->swap_used = sc == SC_BUSY ? gb / 2 : 0;
	x->disk_total = (long long)m->diskGB * 1000000000LL;
	x->disk_free = x->disk_total * 38 / 100;
	for (int i = 0; i < 3; i++)
		x->load100[i] = x->ncpu ? sum / x->ncpu * x->ncpu / (i + 1) : 0;
	x->uptime_s = 3 * 3600 + 41 * 60 + el;
	x->gpu_pct = sc == SC_BUSY ? 74 + pvRand(10) : sc == SC_IDLE ? 1 : 9 + pvRand(6);
	x->gpu_mem_pct = 22;
	x->vram_used = (long long)m->vramMB * (1 << 20) * (sc == SC_BUSY ? 70 : 24) / 100;
	x->vram_free = (long long)m->vramMB * (1 << 20) - x->vram_used;
	int radios = sc != SC_RADIOS, n = 0;
	if (m->eth) {                                  /* Ethernet en0, the cable in on the desktop only */
		MonNet *e = &x->net[n++];
		snprintf(e->name, sizeof(e->name), "en0");
		e->wifi = 0;
		e->link = m->battery ? 0 : 1;
		e->mbit = e->link ? 1000 : 0;
		snprintf(e->ip, sizeof(e->ip), "%s", e->link ? "192.168.1.20" : "");
		snprintf(e->mac, sizeof(e->mac), "%s:4a:7f:20", m->mac ? m->mac : "00:00:00");
		e->rx_rate = e->link ? 48000 + pvRand(9000) : 0;
		e->tx_rate = e->link ? 6000 + pvRand(2000) : 0;
		e->rx = e->link ? 812000000ULL + (unsigned long long)el * 48000 : 0;
		e->tx = e->link ? 96000000ULL + (unsigned long long)el * 6000 : 0;
	}
	if (m->battery) {                              /* WiFi */
		MonNet *w = &x->net[n++];
		snprintf(w->name, sizeof(w->name), "en%d", m->eth ? 1 : 0);
		w->wifi = 1;
		w->link = radios ? 1 : 0;
		w->mbit = radios ? 300 : 0;
		snprintf(w->ip, sizeof(w->ip), "%s", radios ? "192.168.1.23" : "");
		snprintf(w->mac, sizeof(w->mac), "%s:4a:7f:21", m->mac ? m->mac : "00:00:00");
		w->rx_rate = radios ? 140000 + pvRand(60000) : 0;
		w->tx_rate = radios ? 12000 + pvRand(5000) : 0;
		w->rx = radios ? 1420000000ULL + (unsigned long long)el * 140000 : 0;
		w->tx = radios ? 210000000ULL + (unsigned long long)el * 12000 : 0;
	}
	x->nnet = n;
}

/* ports7b: "525A" -> 0x525A (the preview reader's device id from its name) */
static uint32_t pvHex(const char *p) {
	uint32_t x = 0;
	for (; (*p >= '0' && *p <= '9') || (*p >= 'A' && *p <= 'F'); p++)
		x = x << 4 | (uint32_t)(*p <= '9' ? *p - '0' : *p - 'A' + 10);
	return x;
}
static void pvStore(MonStore *s) {
	const PvMachine *m = pvM();
	memset(s, 0, sizeof(*s));
	if (!m)
		return;
	int d = kPvOs[gPv.os].darwin;
	s->sd_found = m->sd;
	if (m->sd) {
		/* ports7b: the reader as the live code names it: a Ricoh's SD function is 1180:0822; a Realtek reader has a
		   driver (RealtekCardReader) from 10.11 only */
		const char *sn = m->sdName && m->sdName[0] ? m->sdName : "Ricoh R5C822";
		int rt = !strncmp(sn, "Realtek RTS", 11);
		PVSET(s->sd_name, sn);
		s->sd_vid = rt ? 0x10EC : !strncmp(sn, "Ricoh", 5) ? 0x1180 : !strncmp(sn, "O2 Micro", 8) ? 0x1217 : 0;
		s->sd_did = rt ? pvHex(sn + 11) : s->sd_vid == 0x1180 ? 0x0822 : s->sd_vid == 0x1217 ? 0x8221 : 0;
		PVSET(s->sd_driver, rt ? (d >= 15 ? "RealtekPCIeCardReaderController" : "") : d >= 10 ? "AppleSDXC" : "IOSDHCIBlockDevice");
		s->sd_card = 1;
		s->sd_bytes = 15931539456LL;
		s->sd_writable = 1;
		PVSET(s->sd_bsd, "disk2");
		PVSET(s->sd_mnt, "/Volumes/NIKON");
		PVSET(s->sd_fs, "msdos");
		s->sd_mounts = 1;
	} else
		s->sd_card = MON_NA;
	PVSET(s->boot_bsd, "disk0");
	PVSET(s->boot_name, m->disk);
	PVSET(s->boot_bus, m->diskGB >= 1000 || strstr(m->disk ? m->disk : "", "970") || strstr(m->disk ? m->disk : "", "SN520") ? "PCI-Express" : "SATA");
	s->boot_ssd = d >= 11 ? m->ssd : MON_NA;        /* the Medium Type: 10.7 and later, as live */
	PVSET(s->boot_fs, d >= 17 && m->ssd ? "apfs" : "hfs");
	s->boot_disk_bytes = (long long)m->diskGB * 1000000000LL;
	s->odd_found = m->odd;
	PVSET(s->odd_name, m->oddName);
	s->odd_disc = m->odd ? 0 : MON_NA;
	if (s->sd_found && !s->sd_driver[0]) {         /* ports7b: no driver, no card to show */
		s->sd_card = MON_NA;
		s->sd_bytes = 0;
		s->sd_bsd[0] = s->sd_mnt[0] = s->sd_fs[0] = 0;
		s->sd_mounts = 0;
	}
	s->tb_awake = s->tb_devices = MON_NA;
	if (m->tbName) {                               /* ports7b: Apple's Thunderbolt 3 driver from 10.12 */
		s->tb_found = 1;
		PVSET(s->tb_name, m->tbName);
		PVSET(s->tb_ids, "8086:1575 8086:1576 8086:15B5");
		if (d >= 16) {
			PVSET(s->tb_driver, "IOThunderboltController");
			s->tb_awake = 1;
			s->tb_devices = 1;
		}
	}
}

static void pvLap(MonLaptop *l) {
	const PvMachine *m = pvM();
	memset(l, 0, sizeof(*l));
	l->perf = l->kbd = l->kbd_max = l->fan_rpm = l->cons = l->rapid = l->fnlock = l->usb = l->hotkeys = MON_NA;
	l->events = l->last_event = MON_NA;
	l->inhibit_ok = l->discharge_ok = 0;
	for (int i = 0; i < 2; i++)
		l->start[i] = l->stop[i] = l->inhibit[i] = l->discharge[i] = MON_NA;
	if (!m || !gSys.lsmc[0])
		return;
	int sc = gPv.scen, think = !strcmp(m->kind, "ThinkPad"), idea = !strcmp(m->kind, "IdeaPad");
	l->loaded = 1;
	PVSET(l->kind, m->kind);
	PVSET(l->ver, "1.0.0");
	l->events = 12 + pvSecs() / 20;
	l->last_event = think ? 0x1018 : 0x101B;
	l->perf_ok = 1;
	l->perf = sc == SC_BUSY ? MON_PERF_PERFORMANCE : sc == SC_BATTERY || sc == SC_LOWBAT ? MON_PERF_QUIET : MON_PERF_BALANCED;
	l->mic_ok = l->mute_ok = 1;
	l->fan_ok = 1;
	l->fan_rpm = sc == SC_IDLE ? 0 : sc == SC_BUSY ? m->fanMax : m->fanMax * 55 / 100;
	if (!strcmp(l->kind, "HP")) {                  /* hpcare1 */
		static const char *const cv[3] = {"Let HP manage my battery charging", "Maximize my battery health", "Maximize my battery duration"};
		static const struct { const char *n; char k; int v; } sv[4] = {{"CPU Temperature", 't', 48}, {"Battery Temperature", 't', 31},
			{"CPU Fan Speed", 'f', 2600}, {"Battery Voltage", 'v', 11850}};
		l->care_ok = 1, l->care_n = 3, l->sen_n = 4;
		PVSET(l->care_name, "Battery Health Manager");
		PVSET(l->care, cv[0]);
		if (sc == SC_BUSY)
			PVSET(l->care_pend, cv[1]);
		for (int i = 0; i < 3; i++)
			PVSET(l->care_val[i], cv[i]);
		for (int i = 0; i < 4; i++) {
			PVSET(l->sen[i].name, sv[i].n);
			l->sen[i].kind = sv[i].k, l->sen[i].v = sv[i].v;
		}
	}
	if (think) {
		l->thr_ok[0] = 1;
		l->start[0] = 75;
		l->stop[0] = 80;
		l->inhibit_ok = l->discharge_ok = 1;
		l->inhibit[0] = l->discharge[0] = 0;
		l->kbd_ok = 1;
		l->kbd_max = 2;
		l->kbd = sc == SC_LIGHTS ? 0 : 1;
		l->hotkeys = 0x00FF;
		{   /* ui7m-b: ThinkSMC 1.0.1's fan curve (and the posture on a Yoga) */
			static const unsigned char pc[10] = {45, 1, 55, 2, 65, 3, 75, 5, 82, 0x40};
			memcpy(l->curve, pc, sizeof(pc));
			l->curve_ok = 1, l->curve_n = 5, l->curve_on = sc != SC_IDLE;
			l->curve_temp = sc == SC_BUSY ? 78 : sc == SC_IDLE ? 41 : 52;
			l->fan_n = 1, l->fan_rpm2 = MON_NA;
			l->posture_ok = m->name && strstr(m->name, "Yoga") != 0;
			l->posture = l->posture_ok ? (sc == SC_BATTERY ? 3 : 1) : MON_NA;
			l->tab_ok = l->posture_ok, l->tab_off = 1;
		}
	} else if (idea) {
		l->cons_ok = l->rapid_ok = l->fnlock_ok = l->usb_ok = 1;
		l->cons = 1;
		l->rapid = sc == SC_CHARGING;
		l->fnlock = 1;
		l->usb = 0;
		l->kbd_ok = 1;
		l->kbd_max = 1;
		l->kbd = sc == SC_LIGHTS ? 0 : 1;
	}
}

static void pvAudio(AudState *a) {
	const PvMachine *m = pvM();
	memset(a, 0, sizeof(*a));
	if (!m)
		return;
	a->applehda = kPvOs[gPv.os].darwin >= 12 || m->tier != MON_TIER_ASPIRE;
	a->voodoohda = !a->applehda;
	for (int side = 0; side < 2; side++) {
		AudSide *s = side ? &a->in : &a->out;
		s->ndev = 1;
		s->cur = 0;
		s->dev[0] = 40 + side;
		snprintf(s->devName[0], sizeof(s->devName[0]), "%s", side ? (m->battery ? "Built-in Microphone" : "Built-in Line Input") :
			(m->battery ? "Built-in Output" : "Built-in Line Output"));
		s->nsrc = 2;
		s->curSrc = 0;
		s->srcSettable = 1;
		s->src[0] = 1;
		s->src[1] = 2;
		snprintf(s->srcName[0], sizeof(s->srcName[0]), "%s", side ? (m->battery ? "Internal Microphone" : "Line In") :
			(m->battery ? "Internal Speakers" : "Line Out"));
		snprintf(s->srcName[1], sizeof(s->srcName[1]), "%s", side ? "Microphone Port" : "Headphones");
		s->hasVol = s->volSettable = 1;
		s->vol = side ? 70 : 62;
		s->hasDb = 1;
		s->db = side ? 12.0 : -14.0;
		s->hasBal = !side;
		s->hasMute = 1;
		s->mute = 0;
		s->nrate = side ? 2 : 3;
		s->rate[0] = 44100;
		s->rate[1] = 48000;
		s->rate[2] = 96000;
		s->curRate = 44100;
		s->rateSettable = 1;
		s->hasThru = side;
		s->channels = 2;
	}
}
static void pvVh(VhState *v) {
	memset(v, 0, sizeof(*v));
	if (!pvM() || !gA.voodoohda)
		return;
	static const struct { const char *n; int val; } mx[] = {{"vol", 80}, {"pcm", 75}, {"speaker", 100}, {"line", 0},
		{"mic", 50}, {"rec", 40}, {"igain", 30}, {"monitor", 0}};
	v->present = 1;
	v->nch = 1;
	snprintf(v->chName[0], sizeof(v->chName[0]), "ALC888 analog out");
	for (int i = 0; i < (int)(sizeof(mx) / sizeof(mx[0])); i++) {
		v->mix[0][i].id = i;
		v->mix[0][i].value = mx[i].val;
		v->mix[0][i].enabled = 1;
		snprintf(v->mix[0][i].name, sizeof(v->mix[0][i].name), "%s", mx[i].n);
	}
	v->vectorize[0] = v->stereo[0] = 1;
}
static void pvPods(PodsState *p) {
	memset(p, 0, sizeof(*p));
	p->link = gPv.scen == SC_RADIOS ? 0 : 2;
	snprintf(p->name, sizeof(p->name), "AirPods Pro");
	snprintf(p->model, sizeof(p->model), "AirPods Pro 2");
	snprintf(p->fw, sizeof(p->fw), "7A305");
	p->batt[0] = 80; p->batt[1] = 76; p->batt[2] = 52;
	p->chg[2] = 1;
	p->ear[0] = p->ear[1] = 0;
	p->mode = 4;                                   /* adaptive7b: the preview shows Adaptive */
	p->ca = 1;
	p->strength = 50;
	p->allowOff = 2; p->oneBud = 1; p->volSwipe = 1; p->adaptVol = 1;
	p->tone = 60;
	p->cycle = 0xE;
	p->mic = 0; p->earDet = 1; p->press = 0; p->hold = 0; p->swipeLen = 1; p->sleepDet = 1; p->chgLim = 1;
	p->paired = 1;
	p->leftMin = 310;
	p->wornToday = 5400 + pvSecs();
	p->stamp = (int)CFAbsoluteTimeGetCurrent();
}
/* the reads the pane makes: the preview's, else this machine's.
   1529y: the app writes PodsState only when it changes, so its age says nothing; pods_load asks the app's message port.
   When that lookup is refused (a sandboxed host) or the app has written no state yet, the app is still running when
   appRunning() finds it: the state it left is then the current one (none yet: not connected). */
static int appRunning(void);
static int podsLoad(PodsState *p) {
	if (gPreview) {
		pvPods(p);
		return 1;
	}
	if (pods_load(p))
		return 1;
	if (!appRunning())
		return 0;
	if (!p->stamp) {
		p->link = 0;
		p->stamp = (int)CFAbsoluteTimeGetCurrent();
	}
	return 1;
}
/* 1529r: mon_pods.c's pods_cmd took (int)(CFAbsoluteTime * 10): about 8e9 in 2026, past INT_MAX, so the conversion gave
   the same value every time (0x80000000 on x86, 0 after the mask) and the app never saw a new command. The sequence is
   cut in 64 bits first; the app compares it only for change, so it must be built the same way there. */
static void podsWrite(int cmd, int value) {
	char b[48];
	snprintf(b, sizeof(b), "%d %d %d", (int)((long long)(CFAbsoluteTimeGetCurrent() * 10.0) & 0x3FFFFFFF), cmd, value);
	mon_pref_set_str("PodsCmd", b);
}
/* 1529s: PodsCmd holds one command and the app reads it once a second (pods_tick), so a second setting changed within
   that second overwrote the first, which was never sent. Commands now leave at least 1.5 s apart; the ones waiting are
   kept in order, one per command (a newer value of the same setting replaces the waiting one). */
#define PODS_GAP 1.5
static struct { int cmd, v; } gPq[24];
static int gPqN;
static double gPqAt;
static void podsFlushLater(void) {
	((void (*)(id, SEL, SEL, id, double))objc_msgSend)(gSelf, S("performSelector:withObject:afterDelay:"), S("podsFlush:"), (id)0,
		PODS_GAP + 0.05);
}
static void podsFlush(id self, SEL _cmd, id arg) {
	if (!gPqN)
		return;
	double now = CFAbsoluteTimeGetCurrent();
	if (now - gPqAt < PODS_GAP && now >= gPqAt) {   /* review: a clock set back must not hold the queue (and its timer) */
		podsFlushLater();
		return;
	}
	podsWrite(gPq[0].cmd, gPq[0].v);
	gPqAt = now;
	gPqN--;
	for (int i = 0; i < gPqN; i++)
		gPq[i] = gPq[i + 1];
	if (gPqN)
		podsFlushLater();
}
static void panePodsCmd(int cmd, int value) {
	double now = CFAbsoluteTimeGetCurrent();
	if (gPreview)
		return;
	if (!gPqN && (now - gPqAt >= PODS_GAP || now < gPqAt)) {
		podsWrite(cmd, value);
		gPqAt = now;
		return;
	}
	for (int i = 0; i < gPqN; i++)
		if (gPq[i].cmd == cmd && cmd != PODS_CMD_RENAME) {
			gPq[i].v = value;
			return;
		}
	if (gPqN == (int)(sizeof(gPq) / sizeof(gPq[0])))
		return;
	gPq[gPqN].cmd = cmd;
	gPq[gPqN++].v = value;
	if (gPqN == 1)
		podsFlushLater();
}
static void panePodsRename(const char *name) {
	mon_pref_set_str("PodsRename", name);
	panePodsCmd(PODS_CMD_RENAME, 0);
}
#define pods_cmd panePodsCmd
#define pods_rename panePodsRename
/* 1529r: a setting changed while the AirPods are not talking to the app: say so instead of "sent to the AirPods".
   With the app's PodsCmdAck (newer app) the app keeps the command until they connect; without it the command is dropped. */
static const char *podsSentNote(const char *sent) {
	PodsState p;
	char ack[48];
	if (gPreview)
		return sent;
	if (!podsLoad(&p))   /* review: no app running, nothing keeps the command (a new app start does not replay it) */
		return idN("Open the AspireSMC menu bar app first, then change the setting again.");
	if (p.link == 2)
		return sent;
	return mon_pref_get_str("PodsCmdAck", ack, sizeof(ack)) == 0
		? "AirPods not connected. This setting will apply when they connect."
		: "AirPods not connected. Connect them, then set this again.";
}
static void lsmcRead(MonLaptop *l) {
	if (gPreview)
		pvLap(l);
	else
		mon_lsmc_read(l);
}
static const char *sdReaderName(void) {
	const PvMachine *m = pvM();
	if (gSt.sd_name[0])                            /* ports7b: the reader this laptop has */
		return gSt.sd_name;
	return m && m->sdName && m->sdName[0] ? m->sdName : "Ricoh R5C822";
}
/* ports7b: the 5920G's reader (the Ricoh's SD function, 1180:0822) keeps its own words; where none is found, the 5920G's */
static int sdRicoh(void) {
	return gSt.sd_found ? gSt.sd_vid == 0x1180 && gSt.sd_did == 0x0822 : uses5920();
}

/* the menu bar app (the keys, the on-screen display, AirPods).
   1529y: asked directly - its one-per-login message port "org.acer5920g.monitor.single" (main() in mon_app.c, every
   build since 2.8, 10.4 and later), else Launch Services (10.6+), else a state it wrote in the last 16 s (an app from
   before the port, which still wrote its heartbeat). Never PodsState's age alone: the app writes it only on a change. */
extern void *CFMessagePortCreateRemote(CFAllocatorRef, CFStringRef);
static int appRunning(void) {
	if (gPreview)
		return 1;
	CFStringRef pn = CFStringCreateWithCString(0, "org.acer5920g.monitor.single", kCFStringEncodingUTF8);
	void *port = pn ? CFMessagePortCreateRemote(0, pn) : 0;
	if (pn) CFRelease(pn);
	if (port) {
		CFRelease(port);
		return 1;
	}
	id cls = C("NSRunningApplication");                /* 10.6 and later */
	if (cls && responds(cls, "runningApplicationsWithBundleIdentifier:")) {
		CFStringRef b = CFStringCreateWithCString(0, "org.acer5920g.monitor", kCFStringEncodingUTF8);
		id arr = b ? m1(cls, "runningApplicationsWithBundleIdentifier:", (id)b) : 0;
		if (b) CFRelease(b);
		if (arr && mGetLong(arr, "count") > 0)
			return 1;
	}
	PodsState p;
	return pods_load(&p);                              /* its port test again, then the old 16 s heartbeat */
}
/* the display name the Finder shows for a mounted volume ("Macintosh HD"), else the mount point's last component */
static void volName(const char *mnt, char *out, size_t n) {
	out[0] = 0;
	if (!mnt[0])
		return;
	CFStringRef p = CFStringCreateWithCString(0, mnt, kCFStringEncodingUTF8);
	id nm = p ? m1(m0(C("NSFileManager"), "defaultManager"), "displayNameAtPath:", (id)p) : 0;
	if (p) CFRelease(p);
	const char *u = nm ? ((const char *(*)(id, SEL))objc_msgSend)(nm, S("UTF8String")) : 0;
	snprintf(out, n, "%s", u && u[0] ? u : !strcmp(mnt, "/") ? "Startup disk" : mon_store_name(mnt));
}
static int tempState(int t, int amber, int red) { return na(t) ? DOT_NONE : t >= red ? DOT_RED : t >= amber ? DOT_AMBER : DOT_GREEN; }
static const char *tempWord(int st) { return st == DOT_RED ? "Very hot" : st == DOT_AMBER ? "Hot" : st == DOT_GREEN ? "Normal" : ""; }

/* 2.9.7: the Acer / Dell laptops of SMC5920G's tree (as the menu bar app's gAcerTree): what SMC5920G alone gives is
   explained as such there; elsewhere (a PC, a real Mac) a missing reading is the machine's own SMC having none */
/* 2 Dec (1529o): which controls and readings this machine has (mon_caps; the previewed machine's in a preview) */
static int cap(unsigned bit) { return (mon_caps(&gSys) & bit) != 0; }
/* the 8730G: cool mode, but no fan command (its controller runs the fan) */
static int coolOnly(void) { return !cap(MON_CAP_FAN) && !strncmp(gSys.lap, "a8730g", 6) && (gSys.smc_loaded || gSys.smc[0]); }
static const char *idN(const char *s) {
	static char buf[6][400];
	static int k;
	const char *n = mon_tier_name(gSys.tier), *f = strstr(s, "AspireSMC");
	if (!f || !strcmp(n, "AspireSMC"))
		return s;
	char *b = buf[k = (k + 1) % 6];
	snprintf(b, sizeof(buf[0]), "%.*s%s%s", (int)(f - s), s, n, f + 9);
	return b;
}
/* UI round 7: what the button above the tabs opens (it was "Settings...", inside a settings pane): the menu bar app's
   icon and on-screen display, and on a hackintosh the launch keys */
static const char *sheetName(void) { return "Settings"; }   /* ui7k (the owner, 1530i notes): was "Menu Bar & Keys" / "Menu Bar App" */
/* UI round 7: System's page is saved by a fixed id (0 Hardware & Software, 1 Storage, 2 Firmware & BIOS, 3 Lights) under
   its own key, the same in a preview without Storage; 3.4.5's "PaneSysPage" (0 Hardware & Software, 1 Firmware & BIOS,
   2 Lights) is read where the new key is not set yet */
static int sysPageId(void) {
	int L = mon_pref_get_int("PaneSysPage2", 0, 3, -1);
	if (L < 0) {
		int o = mon_pref_get_int("PaneSysPage", 0, 2, 0);
		L = o ? o + 1 : 0;
	}
	return L;
}
static id gSheetBtn;
static void hdrFit(void);
static int has5920Sub(void) { return cap(MON_CAP_SUB); }     /* 3.3.5 */
static int acerTree(void) { return gSys.tier != MON_TIER_VINTAGE && gSys.lap[0] && mon_lap_family(gSys.lap) <= MON_FAM_DELL; }
/* 3.3.6 (owner 2 Dec): on the Inspirons / Vostros / Latitudes the temperatures and the fan speed come from VirtualSMC's
   SMCDellSensors (Dell SMM), not SMC5920G, and the fan stays under the BIOS's own control */
static int dellTree(void) { return acerTree() && mon_lap_family(gSys.lap) == MON_FAM_DELL; }
/* 1529y: the laptops SMC5920G is made for (the 5920 / 5920G EC), with mon_caps' rule for a machine without a profile
   id (SMC5920G answering = its own laptop; anything else a PC) - never a ThinkPad, an HP, a Dell or a real Mac */
static int uses5920(void) {
	if (gSys.tier == MON_TIER_VINTAGE)
		return 0;
	int fam = gSys.lap[0] ? mon_lap_family(gSys.lap) : gSys.tier == MON_TIER_ASPIRE ? MON_FAM_5920G : MON_FAM_PC;
	return fam <= MON_FAM_ACER_SR;
}
/* 1529y (A-APP-7): rows made of SMC5920G's readings (turbo, graphics clocks, chipset sensor, wake monitor) only where it
   is loaded or is the laptop's driver; the graphics temperature also where this machine's SMC reports one (read once
   when the views are built) */
static int smcRows(void) { return gSys.smc_loaded || gSys.smc[0] || uses5920(); }
static int gpuTempHere(void) {
	MonReadings r;
	if (gPreview)
		pvReadings(&r);
	else
		mon_read(&r);
	return !na(r.gpu_t) || !na(r.ec_gpu_t);
}

/* as7g: what a real Mac lacks (live: its SMC and readings; preview: the previewed Mac), so its card is left out */
static int macNoFan(void) {
	const PvMachine *m = pvM();
	if (m)
		return m->tier == MON_TIER_VINTAGE && !m->fanMax;
	return gSys.tier == MON_TIER_VINTAGE && mon_fan_count() == 0;   /* MON_NA (no FNum key) keeps the card */
}
/* r1: a desktop PC (no laptop driver, no laptop profile, no battery) has no Battery or Display card either. A laptop of a
   known model with its battery out stays a laptop. In a preview gSys and gR are the previewed machine's. */
static int deskPC(void) { return nmKind() == MON_NM_HACK && !gSys.lap[0]; }
static int macNoBattery(void) {
	const PvMachine *m = pvM();
	if (m)
		return (m->tier == MON_TIER_VINTAGE || deskPC()) && !m->battery;
	return (gSys.tier == MON_TIER_VINTAGE || deskPC()) && !gR.bat_present;
}
static int macNoDisplay(void) {                    /* a desktop Mac or PC with no brightness it can set (no built-in screen) */
	const PvMachine *m = pvM();
	if (m)
		return (m->tier == MON_TIER_VINTAGE || deskPC()) && !m->battery && strncmp(m->name, "iMac", 4) != 0;
	return (gSys.tier == MON_TIER_VINTAGE || deskPC()) && !gR.bat_present && na(gR.bright);
}
static int macNoTemps(void) {                      /* shots P03: no temperature at all yet: no card, no empty graph */
	MonReadings r;
	if (gSys.tier != MON_TIER_VINTAGE)
		return 0;
	if (gPreview)
		pvReadings(&r);
	else
		mon_read(&r);
	return na(r.cpu_t[0]) && na(r.cpu_t[1]) && na(r.gpu_t);
}
static void dotsRefresh(void) {
	char tip[420], w[80];
	int tj = !na(gR.tjmax) && gR.tjmax > 60 ? gR.tjmax : 105;
	int ct = hottestCpu(), gt = gpuTemp();
	int cs = tempState(ct, 85, tj - 5), gs = tempState(gt, 90, 100);
	/* processor */
	if (na(ct))
		/* r1: the drivers' names in Debug View only; elsewhere the one thing to do (a newer system, Install EFI) */
		dotSet(D_CPU, DOT_NONE, gR.have_smc || nmKind() == MON_NM_MAC /* as7g */ ? "" : "No sensors", gR.have_smc ? "" : dellTree() || uses5920() ?   /* 1529y */
			(dellTree() ? (DBG ? "The processor\xE2\x80\x99s temperature needs SMCDellSensors (OS X 10.8 and later)." : paneDarwin() < 12 ?
			"On this laptop the processor\xE2\x80\x99s temperature needs OS X 10.8 or later." : "No processor temperature is reported here.") :
			DBG ? "The processor\xE2\x80\x99s temperature needs SMC5920G." :
			"No processor temperature: laptop support isn\xE2\x80\x99t loaded. Install EFI\xE2\x80\xA6 adds it.") :
			nmKind() == MON_NM_MAC ? "This Mac reports no processor temperature." : "No processor temperature is reported here.");
	else if (cs == DOT_RED) {
		snprintf(tip, sizeof(tip), "The processor is at %d" DEG ", close to its %d" DEG " limit. "
			"Check that the fan runs and the vents are clear.", ct, tj);
		dotSet(D_CPU, DOT_RED, "Very hot", tip);
	} else if (cs == DOT_AMBER) {
		snprintf(tip, sizeof(tip), "The processor is at %d" DEG ": fine for a while under heavy work; it should drop below "
			"80" DEG " soon after the work stops.", ct);
		dotSet(D_CPU, DOT_AMBER, "Hot", tip);
	} else if (mon_speed_cap(&gR, 0) > 0 || (na(mon_speed_cap(&gR, 0)) && !na(gR.plimit) && gR.plimit > 0)) {
		int cap = mon_speed_cap(&gR, 0), tg = na(gR.plimit_target) ? 88 : gR.plimit_target;
		int sens = !na(gR.guard_t) ? gR.guard_t : gR.ec_t;   /* shots7f P54: the menu bar app's test, one reason named */
		int bySens = !na(sens) && (na(ct) || (!na(gR.up_sensor) && sens > gR.up_sensor &&
			(na(gR.up_core) || ct <= gR.up_core + 3)) || (sens >= ct + 8 && (na(gR.up_sensor) || sens > gR.up_sensor)));
		if (cap > 0 && bySens)
			snprintf(tip, sizeof(tip), "The area beside the processor is at %d" DEG ", so the processor is held at %d.%d GHz "
				"until that is below %d" DEG ".", sens, (cap + 50) / 1000, ((cap + 50) / 100) % 10,
				!na(gR.up_sensor) ? gR.up_sensor + 1 : sens - 6);
		else if (cap > 0 && !na(gR.up_core))       /* 26 Nov: SMC5920G 1.5.26 */
			snprintf(tip, sizeof(tip), "The processor is at %d" DEG ", so it is held at %d.%d GHz to cool it. It speeds up again by "
				"itself below %d" DEG ".", ct, (cap + 50) / 1000, ((cap + 50) / 100) % 10, gR.up_core + 1);
		else if (cap > 0)
			snprintf(tip, sizeof(tip), "The processor is held at %d.%d GHz for now to cool down (%d" DEG "). It speeds up again by "
				"itself below %d" DEG ".", (cap + 50) / 1000, ((cap + 50) / 100) % 10, ct, tg - 6);
		else if (DBG)
			snprintf(tip, sizeof(tip), "The processor\xE2\x80\x99s top speed is capped for now (P-state %d), because it ran hot.", gR.plimit);
		else
			snprintf(tip, sizeof(tip), "The processor\xE2\x80\x99s top speed is limited for now because it ran hot.");
		dotSet(D_CPU, DOT_AMBER, "Slowed down", tip);
	} else {
		snprintf(tip, sizeof(tip), "Temperature (%d" DEG ") and speed are normal.", ct);
		dotSet(D_CPU, DOT_GREEN, "Normal", tip);
	}
	/* memory */
	if (gX.mem_total <= 0)
		dotSet(D_MEM, DOT_NONE, "", "");
	else {
		int pct = (int)(gX.mem_used * 100 / gX.mem_total);
		if (pct >= 92 && gX.swap_used > (256LL << 20))
			dotSet(D_MEM, DOT_AMBER, "Low memory", "Memory is almost full, which slows everything down. Quit apps you "
				"aren\xE2\x80\x99t using.");
		else {
			snprintf(tip, sizeof(tip), "%d %% of the memory is in use; there is room to spare.", pct);
			dotSet(D_MEM, DOT_GREEN, "Normal", tip);
		}
	}
	/* graphics */
	if (na(gt))
		dotSet(D_GPU, DOT_NONE, "", na(gX.gpu_pct) ? "" : DBG && dellTree() ? "The graphics chip\xE2\x80\x99s temperature needs SMCDellSensors." :
			DBG && uses5920() ? "The graphics chip\xE2\x80\x99s temperature needs SMC5920G." : uses5920() && !gR.have_smc ?
			"No graphics temperature: laptop support isn\xE2\x80\x99t loaded. Install EFI\xE2\x80\xA6 adds it." :
			"No graphics temperature is reported here.");
	else {
		snprintf(tip, sizeof(tip), gs == DOT_RED ? "The graphics chip is at %d" DEG ", above 90" DEG
			": check the fan and the vents, and give it a rest." : gs == DOT_AMBER ? "The graphics chip is at %d" DEG ": warm, "
			"fine for a while under load." : "The graphics chip is at %d" DEG ": normal.", gt);
		dotSet(D_GPU, gs, tempWord(gs), tip);
	}
	/* temperatures: the worse of the two */
	{
		int ws = cs > gs ? cs : gs;
		char a[16], c[16];
		snprintf(tip, sizeof(tip), "Processor %s, graphics %s.", deg(ct, a, sizeof(a)), deg(gt, c, sizeof(c)));
		dotSet(D_TEMP, ws, tempWord(ws), ws == DOT_NONE ? "" : tip);
	}
	/* cooling */
	if (na(gR.fan_rpm))       /* 2.9.7: Apple's SMC (F0Ac) or LaptopSMC give the speed on the other machines */
		dotSet(D_FAN, DOT_NONE, gR.have_smc || nmKind() == MON_NM_MAC /* as7g */ ? "" : "No readings", gR.have_smc ? "" : dellTree() || uses5920() ?   /* 1529y */
			(dellTree() ? (DBG ? "The fan\xE2\x80\x99s speed needs SMCDellSensors (OS X 10.8 and later); the BIOS runs the fan." : paneDarwin() < 12 ?
			"The fan\xE2\x80\x99s speed needs OS X 10.8 or later; the laptop still runs the fan by itself." : "No fan speed is reported here.") :
			DBG ? "The fan\xE2\x80\x99s speed and control need SMC5920G." :
			"The fan can\xE2\x80\x99t be read or set: laptop support isn\xE2\x80\x99t loaded. Install EFI\xE2\x80\xA6 adds it.") :
			nmKind() == MON_NM_MAC ? (mon_fan_count() == 0 /* realmac7f2 */ ? "This Mac has no fan." :
			"This Mac reports no fan speed.") :
			"No fan speed is reported here.");
	else if (gR.fan_rpm == 0 && !na(ct) && ct >= 70) {
		snprintf(tip, sizeof(tip), "The processor is at %d" DEG " but the fan reads 0 rpm. If it stays like this, shut down and "
			"check the fan.", ct);
		dotSet(D_FAN, DOT_RED, "Fan stopped", tip);
	} else {
		if (!na(gR.fan_menu) && gR.fan_menu > 0) snprintf(w, sizeof(w), "Minimum level %d", gR.fan_menu);
		else snprintf(w, sizeof(w), "Automatic");
		snprintf(tip, sizeof(tip), "The fan runs at %d rpm. %s sets it from the temperatures%s.", gR.fan_rpm,
			gSys.tier == MON_TIER_VINTAGE ? "The Mac\xE2\x80\x99s SMC" : dellTree() ? "The Dell BIOS" : "The laptop\xE2\x80\x99s own controller",
			!na(gR.fan_menu) && gR.fan_menu > 0 ? ", never below the minimum chosen here" : "");
		dotSet(D_FAN, DOT_GREEN, w, tip);
	}
	/* battery */
	if (!gR.bat_present)
		dotSet(D_BAT, DOT_NONE, "Not installed", "No battery was found.");
	else {
		int pct = !na(gR.bat_cur) && !na(gR.bat_max) && gR.bat_max > 0 ? (gR.bat_cur * 100 + gR.bat_max / 2) / gR.bat_max : MON_NA;
		int health = batHealth();                  /* 1529y: never "Worn" from a capacity of 0 */
		int onBat = gR.bat_ac == 0;
		if (!na(pct) && pct <= 10 && onBat) {
			snprintf(tip, sizeof(tip), "The battery is at %d %%: plug in the power adapter soon.", pct);
			dotSet(D_BAT, DOT_RED, "Very low", tip);
		} else if (!na(pct) && pct <= 20 && onBat) {
			snprintf(tip, sizeof(tip), "The battery is at %d %%.", pct);
			dotSet(D_BAT, DOT_AMBER, "Low", tip);
		} else if (!na(health) && health < 50) {
			snprintf(tip, sizeof(tip), "The battery holds %d %% of what it held when it was new: it still works, but it runs "
				"down much sooner. A new pack brings the full time back.", health);
			dotSet(D_BAT, DOT_AMBER, "Worn", tip);
		} else {
			const char *ww = gR.bat_full == 1 ? "Charged" : gR.bat_charging == 1 ? "Charging" : gR.bat_ac == 1 ? "On power adapter" : "On battery";
			if (na(pct)) snprintf(tip, sizeof(tip), "%s.", ww);
			else snprintf(tip, sizeof(tip), "%s, %d %%%s.", ww, pct, na(health) ? "" : "; the battery is in good shape");
			dotSet(D_BAT, DOT_GREEN, ww, tip);
		}
	}
	/* display */
	if (na(gR.bright) && gSys.tier == MON_TIER_VINTAGE) {   /* shots7f P09: a real Mac has no ACPIBacklight */
		char bt[200];                              /* shots7f E: System Preferences before Ventura */
		snprintf(bt, sizeof(bt), "This display\xE2\x80\x99s brightness can\xE2\x80\x99t be read here. The brightness "
			"keys and %s still set it.", paneDarwin() >= 22 ? "System Settings" : "System Preferences");
		dotSet(D_DISP, DOT_NONE, "No brightness control", bt);
	}
	else if (na(gR.bright) && paneDarwin() < 10 && !strstr(gSys.cfg, "installer"))   /* bri7e: 10.4 / 10.5 */
		dotSet(D_DISP, DOT_AMBER, "No brightness control", paneDarwin() == 9 ?   /* leobri */
			"The slider can\xE2\x80\x99t set the brightness yet. Fn with the arrow keys still works; running Extras again from Install Acer EFI fixes the slider." :
			"The slider can\xE2\x80\x99t set the brightness yet. Fn with the arrow keys still works; Install EFI\xE2\x80\xA6 fixes the slider.");
	else if (na(gR.bright)) {                      /* r1: the driver's name in Debug View only */
		char bt[120];
		snprintf(bt, sizeof(bt), "The screen\xE2\x80\x99s brightness can\xE2\x80\x99t be read or set on %s.", thisName(1));
		dotSet(D_DISP, DOT_AMBER, "No brightness control", strstr(gSys.cfg, "installer") ?
			(DBG ? "This start used the installer\xE2\x80\x99s EFI config, which does not load ACPIBacklight here. Install EFI\xE2\x80\xA6 "
			"for the installed system fixes it." : "No brightness after a start from the installer\xE2\x80\x99s setup. Install EFI\xE2\x80\xA6 "
			"for the installed system fixes it.") :
			DBG ? "The panel\xE2\x80\x99s brightness can\xE2\x80\x99t be read or set: no backlight control here (ACPIBacklight and the "
			"display driver provide it)." : bt);
	} else {
		char bw[24];                               /* shots7f P50: the level, not "Working" */
		snprintf(bw, sizeof(bw), "Brightness %d %%", gR.bright);
		snprintf(tip, sizeof(tip), "The slider and the %s keys set the same level.", gSys.tier == MON_TIER_VINTAGE ? "brightness" : "Fn");
		dotSet(D_DISP, DOT_GREEN, bw, tip);
	}
	/* power and sleep */
	if (!gR.have_smc || na(gR.wake_stage))
		dotSet(D_PWR, gR.bat_ac == 1 || gR.bat_ac == 0 ? DOT_GREEN : DOT_NONE,   /* shots7f P07: green with a known source */
			gR.bat_ac == 1 ? "On power adapter" : gR.bat_ac == 0 ? "On battery" : "",
			gR.bat_ac == 1 ? "Running on the power adapter." : gR.bat_ac == 0 ? "Running on battery." : "");
	else if (gR.wake_stage >= 1 && gR.wake_stage <= 4) {
		char t[48];
		mon_row_value(&gR, R_WAKE, t, sizeof(t));
		snprintf(tip, sizeof(tip), "The last wake from sleep did not finish (%s). Collect Logs (System tab) right after it happens "
			"again records what stopped.", t);
		dotSet(D_PWR, DOT_AMBER, "Last wake failed", tip);
	} else {
		int wk = na(gR.wakes) ? 0 : gR.wakes;
		if (wk) snprintf(tip, sizeof(tip), "Sleep and wake work: %d wake%s since start.", wk, wk == 1 ? "" : "s");
		else snprintf(tip, sizeof(tip), "No sleep since start.");
		dotSet(D_PWR, DOT_GREEN, gR.bat_ac == 1 ? "On power adapter" : gR.bat_ac == 0 ? "On battery" : "Normal", tip);
	}
	/* wireless radios */
	if (na(gR.wlan) && na(gR.bt))
		dotSet(D_RADIO, DOT_NONE, gR.have_smc || !uses5920() ? "" : "No control", gR.have_smc || !uses5920() ? "" :
			DBG ? "Switching the radios needs SMC5920G." : "Wi-Fi and Bluetooth can\xE2\x80\x99t be switched: laptop support "
			"isn\xE2\x80\x99t loaded. Install EFI\xE2\x80\xA6 adds it.");   /* 1529y: elsewhere the radios are OS X's own */
	else {
		const char *ww = gR.wlan == 1 && gR.bt == 1 ? "Wi-Fi and Bluetooth on" : gR.wlan == 1 ? "Wi-Fi on" : gR.bt == 1 ?
			"Bluetooth on" : "Both off";
		snprintf(tip, sizeof(tip), "Wi-Fi %s, Bluetooth %s. The wireless button on the front switches Wi-Fi too.",
			gR.wlan == 1 ? "on" : gR.wlan == 0 ? "off" : "unknown", gR.bt == 1 ? "on" : gR.bt == 0 ? "off" : "unknown");
		dotSet(D_RADIO, gR.wlan == 1 || gR.bt == 1 ? DOT_GREEN : DOT_NONE, ww, tip);
	}
	/* sound (gA as audioRefresh last read it) */
	if (gU->dot[D_OUT] || gU->dot[D_IN] || gU->dot[D_SND]) {
		for (int side = 0; side < 2; side++) {
			AudSide *a = side ? &gA.in : &gA.out;
			const char *dn = a->ndev > 0 && a->cur >= 0 && a->cur < a->ndev ? a->devName[a->cur] : "";
			int st;
			const char *ww;
			char vw[24];                               /* shots7f P50: the level, not "Working" */
			if (a->hasVol && a->vol >= 0) snprintf(vw, sizeof(vw), "%s %d %%", side ? "Input volume" : "Volume", a->vol);
			else snprintf(vw, sizeof(vw), "%s", side ? "Input on" : "Sound on");
			if (a->ndev <= 0) { st = side ? DOT_NONE : DOT_RED; ww = side ? "No input" : "No sound device"; }
			else if (a->hasMute && a->mute) { st = DOT_AMBER; ww = "Muted"; }
			else if (!side && a->hasVol && a->vol == 0) { st = DOT_AMBER; ww = "Volume off"; }
			else { st = DOT_GREEN; ww = vw; }
			if (a->ndev <= 0)
				snprintf(tip, sizeof(tip), "%s", side ? "No sound input device." : DBG ? "OS X has no sound output device: the sound driver "
					"(VoodooHDA or AppleHDA with AppleALC) is not loaded." : "No sound output device was found, so there is no sound.");
			else
				snprintf(tip, sizeof(tip), "%s: %s.", dn, ww);
			dotSet(side ? D_IN : D_OUT, st, ww, tip);
			if (!side)
				dotSet(D_SND, st, ww, tip);
		}
		dotSet(D_VH, gVh.present ? DOT_GREEN : DOT_NONE, gVh.present ? (DBG ? "Loaded" : "Working") : "",
			gVh.present ? (DBG ? "VoodooHDA is the sound driver." : "These extra sound controls are working.") : "");
	}
	/* lights */
	{
		/* 1529y (A-APP-6): the WiFi light only; the Caps Lock / Num Lock switches are gone (owner's Lights rule) */
		int canLed = !na(gR.led_mode);
		if (canLed) {                              /* shots7f P50: what the light does, not "Ready" */
			char lw[48];
			snprintf(lw, sizeof(lw), "%s light %s%s", wifiWord(), gR.led_mode == MON_LED_ON ? "on" : gR.led_mode == MON_LED_OFF ? "off" :
				"follows ", gR.led_mode == MON_LED_ON || gR.led_mode == MON_LED_OFF ? "" : wifiWord());
			dotSet(D_LIGHTS, DOT_GREEN, lw, "The Wi-Fi light can be switched.");
		} else
			dotSet(D_LIGHTS, DOT_NONE, "Not available", gR.have_smc ? (DBG ? "The Wi-Fi light needs SMC5920G 1.5.4 or later." :
				"The Wi-Fi light can\xE2\x80\x99t be switched yet. Install EFI\xE2\x80\xA6 adds that.") :
				uses5920() ? (DBG ? "The Wi-Fi light needs SMC5920G." :
				"The light can\xE2\x80\x99t be switched: laptop support isn\xE2\x80\x99t loaded. Install EFI\xE2\x80\xA6 adds it.") : "");
		dotSet(D_HWLIGHTS, gR.ec_ok ? DOT_GREEN : DOT_NONE, gR.ec_ok ? "Live" : "Not read",   /* shots7f P07 */
			gR.ec_ok ? "Read from the laptop\xE2\x80\x99s controller every 10 seconds." : "");
	}
	/* launch keys and the on-screen display: the menu bar app */
	if (gU->dot[D_KEYS] || gU->dot[D_OSD]) {
		int run = appRunning(), osd = mon_pref_get_int("ShowOSD", 0, 1, 1);
		dotSet(D_KEYS, run ? DOT_GREEN : DOT_AMBER, run ? "Active" : "Menu bar app not running", run ?
			idN("The AspireSMC menu bar app is running: the keys work.") :
			idN("These keys work through the AspireSMC menu bar app. Open it (from Applications) and choose Start at Login in its menu."));
		dotSet(D_OSD, !osd ? DOT_NONE : run ? DOT_GREEN : DOT_AMBER, !osd ? "Off" : run ? "On" : "Menu bar app not running",
			!osd ? "The on-screen display is off." : run ? "The menu bar app shows the events on screen." :
			idN("The on-screen display is drawn by the AspireSMC menu bar app, which is not running."));
	}
	/* software */
	{
		if (gR.have_smc) {
			snprintf(tip, sizeof(tip), "%s %s is loaded%s.", mon_smc_name(&gSys), gSys.smc, uses5920() ? ": sensors, fan, radios and lights work" : "");
			char sl[40];
			snprintf(sl, sizeof(sl), "%s loaded", mon_smc_name(&gSys));
			dotSet(D_SOFT, DOT_GREEN, DBG ? sl : "Laptop support on", DBG ? tip : uses5920() ?
				"Laptop support is on: sensors, fan, wireless switches and lights work." : "Laptop support is on.");
		} else if (uses5920())                     /* 1529y: never on a machine that does not use it */
			dotSet(D_SOFT, DOT_AMBER, DBG ? "SMC5920G not loaded" : "Laptop support missing", DBG ? "SMC5920G.kext is not loaded: no sensors, fan or radio control. It is "
				"in every EFI config except config-nosensors." : "Laptop support isn\xE2\x80\x99t loaded: no sensors, fan or wireless "
				"switches. Install EFI\xE2\x80\xA6 brings it back.");
		else if (gSys.tier == MON_TIER_LAPTOP && gSys.lsmc[0]) {
			snprintf(tip, sizeof(tip), "LaptopSMC %s is loaded: %s.", gSys.lsmc, gSys.lsmc_kind[0] ? "this laptop\xE2\x80\x99s own controls" :
				"the vendor controls");
			dotSet(D_SOFT, DOT_GREEN, DBG ? "LaptopSMC loaded" : "Laptop support on", DBG ? tip :
				"Laptop support is on: this laptop\xE2\x80\x99s own controls work.");
		} else
			dotSet(D_SOFT, DOT_NONE, "", "");
		dotSet(D_ECS, gR.ec_ok ? DOT_GREEN : DOT_NONE, gR.ec_ok ? "Read" : "Not read", gR.ec_ok ?   /* shots7f P07 */ "SMC5920G\xE2\x80\x99s last EC RAM snapshot." : "");
	}
	/* startup disk: Activity (System) and Startup disk (Storage) */
	if (gX.disk_total > 0) {
		int used = (int)((gX.disk_total - gX.disk_free) * 100 / gX.disk_total);
		char a[24];
		mon_store_size(gX.disk_free, a, sizeof(a));
		int st = used >= 97 ? DOT_RED : used >= 90 ? DOT_AMBER : DOT_GREEN;
		const char *ww = st == DOT_RED ? "Almost full" : st == DOT_AMBER ? "Filling up" : "Normal";
		snprintf(tip, sizeof(tip), st == DOT_GREEN ? "%s free on the startup disk." : "Only %s free on the startup disk: OS X needs "
			"room for memory, sleep and updates. Empty the Trash or move files elsewhere.", a);
		dotSet(D_ACT, st, ww, tip);
		dotSet(D_BOOT, st, ww, tip);
	} else {
		dotSet(D_ACT, DOT_NONE, "", "");
		dotSet(D_BOOT, DOT_NONE, "", "");
	}
	/* SD card reader and optical drive (gSt: storeRefresh) */
	if (gU->dot[D_SD]) {
		const MonStore *t = &gSt;
		char nm[80];
		volName(t->sd_mnt, nm, sizeof(nm));
		if (!t->sd_found)
			dotSet(D_SD, DOT_NONE, "Not found", sdRicoh() ? (DBG ? "The Ricoh SD card reader is not on the PCI bus (switched off in the BIOS, or "
				"another laptop)." : "The SD card reader wasn\xE2\x80\x99t found. It may be switched off in the BIOS.") : "No SD card reader found.");
		else if (!t->sd_driver[0] && sdRicoh())    /* r1: "No driver" and the drivers' names in Debug View only */
			dotSet(D_SD, DOT_AMBER, DBG ? "No driver" : "Not working", DBG ? "No driver is loaded for the card reader: VoodooSDHC-5920G "
				"(10.6 - 10.11), IOSDHCIBlockDevice (10.5); config-no-sdhc leaves it out." : "The card reader isn\xE2\x80\x99t set up on "
				"this system, so cards aren\xE2\x80\x99t seen. Install EFI\xE2\x80\xA6 adds it on OS X 10.5 to 10.11.");
		else if (!t->sd_driver[0])                 /* ports7b */
			dotSet(D_SD, DOT_AMBER, DBG ? "No driver" : "Not working", t->sd_vid == 0x10EC && !t->sd_usb ? (DBG ? "No driver is loaded "
				"for the card reader. Realtek readers need RealtekCardReader, Sinetek-rtsx or Realtek\xE2\x80\x99s RtsPer in the EFI." :
				"The card reader isn\xE2\x80\x99t set up on this system, so cards in it aren\xE2\x80\x99t seen.") :
				"The card reader is there but no driver is loaded for it, so cards in it are not seen.");
		else if (t->sd_card != 1)
			dotSet(D_SD, DOT_NONE, "No card", sdRicoh() ? "The reader is ready. Insert an SD or SDHC card, label up." :
				"The reader is ready. Insert an SD card, label up.");
		else if (!t->sd_mounts)
			dotSet(D_SD, DOT_AMBER, "Not mounted", "The card can\xE2\x80\x99t be opened: it may be blank or in a format this system "
				"can\xE2\x80\x99t read. Disk Utility\xE2\x80\xA6 shows it.");
		else {
			snprintf(tip, sizeof(tip), "\xE2\x80\x9C%s\xE2\x80\x9D is mounted%s. Eject it before taking the card out.", nm,
				t->sd_writable == 0 ? " read-only (the card\xE2\x80\x99s lock switch is on)" : "");
			dotSet(D_SD, DOT_GREEN, t->sd_writable == 0 ? "Card in (locked)" : "Card in", tip);
		}
	}
	if (gU->dot[D_TB]) {                               /* ports7b: Thunderbolt / USB-C */
		const MonStore *t = &gSt;
		if (t->tb_found && t->tb_awake == 0)
			dotSet(D_TB, DOT_NONE, DBG ? "Asleep" : "Ready", "The Thunderbolt controller is powered down to save energy. It wakes up when "
				"something is plugged into the port.");
		else if (t->tb_found && !t->tb_driver[0])
			dotSet(D_TB, DOT_AMBER, DBG ? "No driver" : "Not working", "The Thunderbolt controller is there but no driver is loaded for it: the port "
				"may still work for USB-C devices and displays.");
		else if (t->tb_found)
			dotSet(D_TB, DOT_GREEN, DBG ? "Awake" : "Ready", DBG ? "The Thunderbolt controller is on and its driver is loaded." :
				"Thunderbolt is on and working.");
		else if (t->tc_ports)
			dotSet(D_TB, DOT_GREEN, "Ready", DBG ? "The USB-C ports\xE2\x80\x99 controller is loaded." : "The USB-C ports are ready.");
		else
			dotSet(D_TB, DOT_NONE, "", "");
	}
	if (gU->dot[D_ODD]) {
		const MonStore *t = &gSt;
		if (!t->odd_found)
			dotSet(D_ODD, DOT_NONE, "Not found", "No optical drive found.");
		else if (t->odd_disc == 1)
			dotSet(D_ODD, DOT_GREEN, "Disc in", "A disc is in the drive.");
		else
			dotSet(D_ODD, DOT_GREEN, "Ready", "The drive is ready; no disc in it.");
	}
}

/* ---- 2.7: Storage tab ---- */
static uint32_t gStHash[3][ST_ROWS];
static void stSet(int k, const char *text, const char *tipText) {
	char b[700];
	if (!gU->st[k])
		return;
	snprintf(b, sizeof(b), "%s|%s", text, tipText ? tipText : "");
	uint32_t h = 2166136261u;
	for (const char *q = b; *q; q++)
		h = (h ^ (uint8_t)*q) * 16777619u;
	int mi = (int)(gU - gUIs);
	if (h == gStHash[mi][k])
		return;
	gStHash[mi][k] = h;
	fitText(gU->st[k], text);                      /* UI round 7 */
	setStr(gU->st[k], "setToolTip:", tipText && tipText[0] ? tipText : text);
}
static void storeRefresh(void) {
	char t[300], nm[96], a[24], tp[420];
	/* r1: a row's help tag says in plain words what the row is, then the reading (as refresh() does for its rows) */
#define ST_HELP(k, v, h) (snprintf(tp, sizeof(tp), "%s\n\nNow: %s", (h), (v)), stSet((k), (v), tp))
	if (!gU->dot[D_SD] && !gU->st[ST_SD_READER])
		return;
	if (gPreview)                                  /* 26 Nov */
		pvStore(&gSt);
	else
		mon_store_read(&gSt);
	const MonStore *s = &gSt;
	if (gPreview)
		snprintf(nm, sizeof(nm), "Macintosh HD");
	else
		volName("/", nm, sizeof(nm));
	ST_HELP(ST_BOOT_VOL, nm, "The name of the disk the system started from.");
	ST_HELP(ST_BOOT_DISK, s->boot_name[0] ? s->boot_name : DASH, "The drive the startup disk is on.");
	{   /* shots7f P37: plain words; the device, its size and file system in Debug's own row */
		const char *bus = s->boot_bus;
		if (!DBG && (strstr(bus, "Fabric") || strstr(bus, "PCI")))
			bus = "Built-in";
		snprintf(t, sizeof(t), "%s%s%s", s->boot_ssd == 1 ? "Solid state" : s->boot_ssd == 0 ? "Hard disk" : "Hard disk or SSD",
			bus[0] ? MID : "", bus);
		if (DBG)
			stSet(ST_BOOT_KIND, t, na(s->boot_ssd) ? "Solid state or hard disk: OS X 10.7 and later report which." :
				s->boot_bus[0] ? s->boot_bus : 0);
		else
			ST_HELP(ST_BOOT_KIND, t, "Whether the startup drive is solid state or a hard disk, and how it is connected.");
		if (s->boot_bsd[0]) {
			mon_store_size(s->boot_disk_bytes, a, sizeof(a));
			snprintf(t, sizeof(t), "%s" MID "%s" MID "%s", s->boot_bsd, a, fsName(s->boot_fs));
		} else
			snprintf(t, sizeof(t), DASH);
		stSet(ST_BOOT_DEV, t, 0);
	}
	/* SD */
	if (!s->sd_found) snprintf(t, sizeof(t), "Not found");
	else if (!DBG) snprintf(t, sizeof(t), "%s", s->sd_driver[0] ? "Ready" : "Not working");   /* r1: the chip's name is Debug View's */
	else if (!s->sd_driver[0]) snprintf(t, sizeof(t), "%s" MID "no driver", sdReaderName());
	else snprintf(t, sizeof(t), "%s" MID "ready", sdReaderName());
	if (!DBG)                                      /* r1: the chip and its bus are Debug View's */
		ST_HELP(ST_SD_READER, t, "The built-in SD card reader.");
	else if (sdRicoh())
		stSet(ST_SD_READER, t, s->sd_found ? "Ricoh R5C822 SD host controller (PCI 1180:0822), part of the card bus chip with the "
			"FireWire port." : 0);
	else {                                         /* ports7b: any other reader */
		snprintf(nm, sizeof(nm), "%s card reader, %s.", sdReaderName(), s->sd_usb ? "connected over USB inside the laptop" :
			"on the PCI bus");
		stSet(ST_SD_READER, t, s->sd_found ? nm : 0);
	}
	mon_store_sd_text(s, t, sizeof(t));
	ST_HELP(ST_SD_CARD, t, "The card in the reader, if any.");
	volName(s->sd_mnt, nm, sizeof(nm));
	if (s->sd_card != 1) snprintf(t, sizeof(t), DASH);
	else if (!s->sd_mounts) snprintf(t, sizeof(t), "Not mounted");
	else snprintf(t, sizeof(t), "%s%s%s%s", nm, s->sd_fs[0] ? " (" : "", fsName(s->sd_fs), s->sd_fs[0] ? ")" : "");   /* shots7f P37 */
	if (DBG)
		stSet(ST_SD_VOL, t, s->sd_mnt[0] ? s->sd_mnt : 0);
	else
		ST_HELP(ST_SD_VOL, t, "The card\xE2\x80\x99s name as the Finder shows it.");
	if (sdRicoh() || !s->sd_vid)
		stSet(ST_SD_DRIVER, s->sd_driver[0] ? s->sd_driver : "none loaded", 0);
	else {                                         /* ports7b: Debug: the reader's ids with its driver */
		snprintf(t, sizeof(t), "%s" MID "%s %04X:%04X", s->sd_driver[0] ? s->sd_driver : "none loaded", s->sd_usb ? "USB" : "PCI",
			(unsigned)s->sd_vid, (unsigned)s->sd_did);
		stSet(ST_SD_DRIVER, t, 0);
	}
	if (s->sd_bsd[0]) snprintf(t, sizeof(t), "/dev/%s", s->sd_bsd); else snprintf(t, sizeof(t), DASH);
	stSet(ST_SD_DEV, t, 0);
	{
		int card = s->sd_card == 1, mounted = card && s->sd_mounts > 0;
		mBool(gU->sdOpen, "setEnabled:", card);
		setStr(gU->sdOpen, "setTitle:", card && !mounted ? "Disk Utility\xE2\x80\xA6" : "Open");
		mBool(gU->sdEject, "setEnabled:", mounted);
	}
	/* ports7b: the reader's card only where the laptop has a reader (the 5920G's always); its note by the reader */
	mBool(gU->sdBox, "setHidden:", !s->sd_found && !sdRicoh());
	if (gU->sdNote && gU->sdNoteK != 1 + sdRicoh()) {
		gU->sdNoteK = 1 + sdRicoh();
		setStr(gU->sdNote, "setStringValue:", sdRicoh() ? "SD and SDHC cards only. Eject a card before taking it out." :
			"SD, SDHC and SDXC cards. Eject a card before taking it out.");
	}
	/* ports7b: Thunderbolt / USB-C, only where the laptop has the controller; under the optical drive's card when it shows */
	mBool(gU->tbBox, "setHidden:", !s->tb_found && !s->tc_ports);
	if (gU->tbBox && (s->tb_found || s->tc_ports)) {
		int at = s->odd_found ? 1 : 0, right = !s->sd_found && !sdRicoh();   /* shots7f P37: the empty right column */
		if (gU->tbAt != at + 1 + 10 * right) {
			gU->tbAt = at + 1 + 10 * right;
			mRect(gU->tbBox, "setFrame:", right ? R(COL_R - COL_L, 6, COL_R - 14, gU->tbH) : R(0, gU->tbY[at], COL_R - 14, gU->tbH));
		}
		if (gU->tbTitle && gU->sdNoteK >= 0) {
			const char *ti = s->tb_found ? "Thunderbolt" : "USB-C";
			char cur[24] = "";
			CFStringRef cs = (CFStringRef)m0(gU->tbTitle, "stringValue");
			if (!cs || !CFStringGetCString(cs, cur, sizeof(cur), kCFStringEncodingUTF8) || strcmp(cur, ti))
				setStr(gU->tbTitle, "setStringValue:", ti);
		}
		if (s->tb_found) {
			snprintf(t, sizeof(t), "%s", s->tb_name);
			if (!DBG) {                            /* Full view: the chip's family; its part number in Debug */
				char *q = strstr(t, " (");
				if (q && strncmp(q, " (in the", 8))
					*q = 0;
			}
			if (DBG)
				stSet(ST_TB_NAME, t, s->tb_name);
			else
				ST_HELP(ST_TB_NAME, t, "The built-in Thunderbolt chip.");
			ST_HELP(ST_TB_STATE, s->tb_awake == 1 ? "Awake" : s->tb_awake == 0 ? "Asleep (wakes when something is plugged in)" :
				!s->tb_driver[0] ? "No driver loaded" : DASH, "Whether the Thunderbolt port is awake or resting.");
			if (na(s->tb_devices)) snprintf(t, sizeof(t), DASH);
			else if (!s->tb_devices) snprintf(t, sizeof(t), "None plugged in");
			else snprintf(t, sizeof(t), "%d device%s plugged in", s->tb_devices, s->tb_devices == 1 ? "" : "s");
			if (DBG)
				stSet(ST_TB_DEV, t, na(s->tb_devices) ? (s->tb_awake == 0 ? "Counted while the controller is awake." :
					"Counted by Apple\xE2\x80\x99s Thunderbolt driver, which is not loaded.") : 0);
			else
				ST_HELP(ST_TB_DEV, t, "How many Thunderbolt devices are plugged in.");
			setStr(gU->tbDevL, "setStringValue:", "Devices");   /* sel-ok: tbDevL is the NSTextField label rowAt() made */
		} else {
			ST_HELP(ST_TB_NAME, "USB-C port controller", "The USB-C ports and whether they are ready.");
			snprintf(t, sizeof(t), "%d port%s", s->tc_ports, s->tc_ports == 1 ? "" : "s");
			ST_HELP(ST_TB_STATE, "Ready", "The USB-C ports and whether they are ready.");
			ST_HELP(ST_TB_DEV, t, "The USB-C ports and whether they are ready.");
			setStr(gU->tbDevL, "setStringValue:", "Ports");   /* sel-ok: tbDevL is the NSTextField label rowAt() made (shots7f P37) */
		}
		stSet(ST_TB_DRV, s->tb_driver[0] ? s->tb_driver : s->tb_found ? "none loaded" : "AppleHPM", 0);
		stSet(ST_TB_IDS, s->tb_ids[0] ? s->tb_ids : DASH, 0);
	}
	/* optical */
	mBool(gU->oddBox, "setHidden:", !s->odd_found);
	ST_HELP(ST_ODD_DRIVE, s->odd_found ? (s->odd_name[0] ? s->odd_name : "Optical drive") : "Not found", "The built-in disc drive.");
	volName(s->odd_mnt, nm, sizeof(nm));
	ST_HELP(ST_ODD_DISC, !s->odd_found ? DASH : s->odd_disc != 1 ? "No disc" : s->odd_mnt[0] ? nm : "Disc in (not mounted)",
		"The disc in the drive, if any.");
#undef ST_HELP
}

static void audioRefresh(void);
static id gVhDoc[3];                               /* r2: the mixer's page inside its scroll view, and the room it has */
static CGFloat gVhRoom[3];
static void podsRefresh(void);
static void airRefresh(void);                     /* c20: pane_air.inc */
static void lapRefresh(void);
/* 26 Nov (on request): the main board's maker and name from the firmware's SMBIOS;
   OpenCore passes it as NVRAM oem-board-*. The 5920G's own (LaptopDump): Acer, Inc. "Chapala". */
static void boardText(char *b, size_t n) {
	if (gSys.oem_board[0])
		snprintf(b, n, "%s", gSys.oem_board);
	else if (gSys.tier == MON_TIER_ASPIRE)
		snprintf(b, n, "Acer Chapala");
	else
		b[0] = 0;
}
static const char *driverText(void) {
	return gA.applehda && gA.voodoohda ? "AppleHDA + VoodooHDA" : gA.applehda ? "AppleHDA (Apple, native)" :
		gA.voodoohda ? "VoodooHDA" : gA.out.ndev ? "another sound driver" : "no sound driver loaded";
}
/* 26 Nov: Debug view header side text (set only when it changes) */
static uint32_t gSideHash[3][SD_COUNT];
static void sideRefresh(void) {
	char b[SD_COUNT][120], t[48];
	memset(b, 0, sizeof(b));
	/* shots7f P53: what the rows under each heading do not say already: "6 MB L2 · 800 MHz bus", "256 MB",
	   "DDR2 667 MHz"; no This Laptop / Hardware side text (they repeated the model) */
	if (gSys.l2_kb >= 1024 && !gSys.l3_kb) { snprintf(t, sizeof(t), MID "%d MB L2", gSys.l2_kb / 1024); cat2(b[SD_CPU], t, sizeof(b[0])); }
	if (gSys.l3_kb >= 1024) { snprintf(t, sizeof(t), MID "%d MB L3", gSys.l3_kb / 1024); cat2(b[SD_CPU], t, sizeof(b[0])); }   /* 1529y */
	if (gSys.fsb_mhz >= 533 && !gSys.l3_kb) { snprintf(t, sizeof(t), MID "%d MT/s bus", gSys.fsb_mhz);   /* E02 */ cat2(b[SD_CPU], t, sizeof(b[0])); }
	if (gSys.mem_type[0]) cat2(b[SD_MEM], gSys.mem_type, sizeof(b[0]));
	if (gSys.mem_speed[0]) { cat2(b[SD_MEM], b[SD_MEM][0] ? " " : "", sizeof(b[0])); cat2(b[SD_MEM], gSys.mem_speed, sizeof(b[0])); }
	if (gSys.vram_mb > 0) snprintf(b[SD_GPU], sizeof(b[0]), "%d MB", gSys.vram_mb);
	batPack(b[SD_BAT], sizeof(b[0]));               /* pvxps1 */
	snprintf(b[SD_OUT], sizeof(b[0]), "%s", driverText());
	for (int k = 0; k < SD_COUNT; k++)             /* the leading " · " of the processor's parts */
		if (!strncmp(b[k], MID, strlen(MID))) {
			snprintf(t, sizeof(t), "%s", b[k] + strlen(MID));
			snprintf(b[k], sizeof(b[0]), "%s", t);
		}
	int mi = (int)(gU - gUIs);
	for (int k = 0; k < SD_COUNT; k++) {
		if (!gU->side[k])
			continue;
		uint32_t h = 2166136261u;
		for (const char *q = b[k]; *q; q++)
			h = (h ^ (uint8_t)*q) * 16777619u;
		if (h == gSideHash[mi][k])
			continue;
		gSideHash[mi][k] = h;
		{   /* UI round 7: up to the section's status word (at least the room "Normal" takes) */
			static const int sdDot[SD_COUNT] = {D_CPU, D_MEM, D_GPU, D_BAT, D_OUT, D_HW, -1};
			id dw = sdDot[k] >= 0 ? gU->dotWord[sdDot[k]] : 0;
			NSRect f = uiFrame(gU->side[k]);
			CGFloat ww = 0;
			if (dw) {
				ww = ((NSSize (*)(id, SEL))objc_msgSend)(m0(dw, "cell"), S("cellSize")).width;
				ww = (ww < 56 ? 56 : ww) + 8;
			}
			f.size.width = gU->sideEnd[k] - ww - f.origin.x;
			mRect(gU->side[k], "setFrame:", f);
		}
		fitText(gU->side[k], b[k]);                    /* UI round 7 */
		setStr(gU->side[k], "setToolTip:", b[k]);
	}
}
static void lightsLayout(int canLed);
static void lightsShow(int canLed);

/* 1529y (A-APP-9 step 1): no work while System Preferences' window cannot be seen - hidden, minimised, closed, or (10.9+)
   fully covered. The 2 s timer stops there; paneWake (Unhide / Deminiaturize / occlusion / key window notices) starts it
   again once the window shows. A control's own refresh (timer 0) still runs. */
static int gTimerWanted, gAsleep, gDispOff, gSysOff, gSessOff;   /* c7: gSessOff: another user is at the screen */
static void cam9Stop(void);                       /* c9: pane_cam9.inc */
static void cam9Watch(void);
static int paneSeen(void) {
	if (gDispOff || gSysOff || gSessOff)                       /* UI round 7: the display or the machine sleeps */
		return 0;
	id w = gMain ? m0(gMain, "window") : 0;
	if (!w)
		return 1;
	if (!((BOOL (*)(id, SEL))objc_msgSend)(w, S("isVisible")))
		return 0;
	if (((BOOL (*)(id, SEL))objc_msgSend)(w, S("isMiniaturized")))
		return 0;
	if (responds(w, "occlusionState") && !(mGetLong(w, "occlusionState") & 2))   /* NSWindowOcclusionStateVisible */
		return 0;
	return 1;
}
static void timerStart(id self) {
	if (gTimer)
		return;
	id t = ((id (*)(id, SEL, double, id, SEL, id, BOOL))objc_msgSend)(C("NSTimer"),
		S("scheduledTimerWithTimeInterval:target:selector:userInfo:repeats:"), 2.0, self, S("refresh:"), (id)0, 1);
	if (t)
		gTimer = keep(t);
}
static void timerStop(void) {
	if (gTimer) {
		m0(gTimer, "invalidate");
		CFRelease(gTimer);
		gTimer = 0;
	}
}
static void hxRefresh(void);                      /* hpx7g */
static void lpRefresh(void);                      /* lp7h: the Patches tab (pane_lp.inc) */
static void lpTabSeen(id tabs, id item);
static void dev7mRefresh(void);                    /* ui7m: pane_dev7m.inc */
static void gckShow(void);                         /* gpuclk1 */
static void refresh(id self, SEL _cmd, id timer) {
	if (timer && !paneSeen()) {
		cam9Stop();
		timerStop();
		gAsleep = 1;
		return;
	}
	noteClear(0);                                  /* shots7f P04 */
	cam9Watch();
	podsRefresh();
	airRefresh();                                  /* c20 */
	lapRefresh();                                  /* 26 Nov */
	gckShow();
	hxRefresh();                                   /* hpx7g */
	lpRefresh();                                   /* lp7h: a running root action's output, nothing else */
	char b[220], a[64], c[64];
	if (gPreview) {                                /* 26 Nov: the previewed machine's made-up readings */
		pvReadings(&gR);
		pvStats(&gX);
	} else {
		mon_read(&gR);
		mon_stats(&gX);
	}
	for (int i = 0; i < V_COUNT; i++) {
		if (!gValue[i])
			continue;
		val(i, b, sizeof(b));
		ui7iValRow(i, b);
		uint32_t hh = 2166136261u;
		for (const char *q = b; *q; q++)
			hh = (hh ^ (uint8_t)*q) * 16777619u;
		int mi = (int)(gU - gUIs);
		if (hh == gValHash[mi][i] && hh != 2166136261u)
			continue;                                  /* unchanged: leave the field and its tool tip alone */
		gValHash[mi][i] = hh;
		fitText(gValue[i], b);                         /* UI round 7 */
		{
			char tip[420];
			const char *hp = valHelp(i);
			if (hp[0])
				snprintf(tip, sizeof(tip), "%s\n\nNow: %s", hp, b);
			else
				snprintf(tip, sizeof(tip), "%s", b);
			setStr(gValue[i], "setToolTip:", tip);
			if (gNameL[mi][i] && hp[0])
				setStr(gNameL[mi][i], "setToolTip:", hp);
		}
	}
	/* bars and graphs */
	int core[2], cnt;
	for (int k = 0; k < 2; k++) {
		core[k] = manyCpu() ? cpuAll(k) : k < gX.ncpu ? gX.cpu_pct[k] : MON_NA;   /* 1529y: average and busiest */
		if (na(core[k]) && !na(gR.cpu_busy_pm[k]))
			core[k] = (gR.cpu_busy_pm[k] + 5) / 10;
		setBar(B_CORE0 + k, core[k]);
	}
	cnt = !na(cpuAll(0));                          /* shots7f P43: the header and How busy from the same figure */
	int cpuAvg = cnt ? cpuAll(0) : (!na(core[0]) && !na(core[1])) ? (core[0] + core[1]) / 2 : MON_NA;
	graphPush(G_CPU, cpuAvg, MON_NA);
	graphPush(G_CORES, core[0], core[1]);           /* graphs7b: Debug view's per-core graph (average / busiest on more) */
	graphPush(G_CLK, gR.cpu_mhz[0], gR.cpu_mhz[1]);
	graphPush(G_EC, gR.ec_t, gR.mch_t);
	graphPush(G_FAN, gR.fan_rpm, MON_NA);
	{
		int mw = MON_NA;
		if (!na(gR.bat_mv) && !na(gR.bat_ma)) {
			long long p = (long long)gR.bat_mv * gR.bat_ma / 1000;
			mw = (int)(p < 0 ? -p : p);
		}
		graphPush(G_BAT, gR.bat_present && !na(gR.bat_cur) && !na(gR.bat_max) && gR.bat_max > 0 ? gR.bat_cur * 100 / gR.bat_max : MON_NA, mw);
	}
	graphPush(G_INPUT, gInEv, gInKeyN);             /* what was done on Try It since the last refresh */
	gInEv = gInKeyN = 0;
	int memPct = gX.mem_total > 0 ? (int)(gX.mem_used * 100 / gX.mem_total) : MON_NA;
	setBar(B_MEM, memPct);
	setBar(B_GPU, gX.gpu_pct);
	graphPush(G_GPU, gX.gpu_pct, MON_NA);
	setBar(B_VRAM, gX.vram_used >= 0 && gX.vram_used + gX.vram_free > 0 ? (int)(gX.vram_used * 100 / (gX.vram_used + gX.vram_free)) : MON_NA);
	{
		int ct = na(gR.cpu_t[0]) ? gR.cpu_t[1] : na(gR.cpu_t[1]) ? gR.cpu_t[0] : gR.cpu_t[0] > gR.cpu_t[1] ? gR.cpu_t[0] : gR.cpu_t[1];
		graphPush(G_TEMP, ct, gR.gpu_t);               /* degrees C on the 0-100 scale */
	}
	{
		int max = (!na(gR.lvl_rpm[3][1]) && gR.lvl_rpm[3][1] > 0) ? gR.lvl_rpm[3][1] : 4500;
		setBar(B_FAN, na(gR.fan_rpm) ? MON_NA : gR.fan_rpm * 100 / max);
	}
	setBar(B_BAT, gR.bat_present && !na(gR.bat_cur) && !na(gR.bat_max) && gR.bat_max > 0 ? gR.bat_cur * 100 / gR.bat_max : MON_NA);
	setBar(B_DISK, gX.disk_total > 0 ? (int)((gX.disk_total - gX.disk_free) * 100 / gX.disk_total) : MON_NA);
	setBar(B_STDISK, gX.disk_total > 0 ? (int)((gX.disk_total - gX.disk_free) * 100 / gX.disk_total) : MON_NA);
	/* header status line */
	mon_duration(gX.uptime_s, a, sizeof(a));
	mon_bytes(gX.mem_used, c, sizeof(c));
	if (na(cpuAvg)) snprintf(b, sizeof(b), "Up %s" MID "%s memory in use", a, c);
	else snprintf(b, sizeof(b), "Up %s" MID "processor %d %%" MID "%s memory in use", a, cpuAvg, c);
	fitText(gStatLine, b);                         /* UI round 7 */
	/* network */
	for (int s = 0; s < NET_SLOTS; s++) {
		int have = s < gX.nnet;
		mBool(gNetBox[s], "setHidden:", !have && (s || gX.nnet));
		if (!s && !gX.nnet) {                      /* tig2 */
			setStr(gNetTitle[0], "setStringValue:", "Ethernet");
			for (int r = 0; r < N_ROWS; r++)
				setStr(gNetV[0][r], "setStringValue:", r == N_STATUS ? "No network card found" : DASH);
		}
		if (!have)
			continue;
		MonNet *nw = &gX.net[s];
		if (DBG)                                   /* r1: the interface's own name (en0) is Debug View's */
			snprintf(b, sizeof(b), "%s (%s)", nw->wifi ? wifiWord() : "Ethernet", nw->name);
		else
			snprintf(b, sizeof(b), "%s", nw->wifi ? wifiWord() : "Ethernet");
		setStr(gNetTitle[s], "setStringValue:", b);
		{   /* shots7f P08: the card's icon from the same test as its title (the section icon: the box's first image view) */
			static id icFor[3][NET_SLOTS];
			static int icWas[3][NET_SLOTS];
			int u = (int)(gU - gUIs);
			id subs = m0(gNetBox[s], "subviews");
			if (icFor[u][s] != gNetBox[s] || icWas[u][s] != nw->wifi + 1) {
				icFor[u][s] = gNetBox[s];
				icWas[u][s] = nw->wifi + 1;
				id iv = 0;
				for (long q = 0, nq = subs ? mGetLong(subs, "count") : 0; q < nq && !iv; q++) {
					id sv = mIdx(subs, "objectAtIndex:", q);
					if (((BOOL (*)(id, SEL, id))objc_msgSend)(sv, S("isKindOfClass:"), (id)C("NSImageView")))
						iv = sv;
				}
				id img = paneIcon(nw->wifi ? MON_ICON_WIFI : MON_ICON_NET, 14.0, 0.34);
				if (img && modern())
					mBool(img, "setTemplate:", 1);
				if (iv && responds(iv, "setImage:"))
					m1(iv, "setImage:", img);
				if (img)
					m0(img, "release");
			}
		}
		{   /* 2.7 */
			char tip[160];
			int selfIp = !strncmp(nw->ip, "169.254.", 8);   /* shots7f P40: a self-assigned address is not a connection */
			if (nw->link == 1 && selfIp)
				dotSet(D_NET0 + s, DOT_AMBER, "No internet", DBG ? "The address was made up by the computer itself (169.254.x.x): "
					"the network\xE2\x80\x99s router (DHCP) did not answer." :
					"No address came from the network, so there\xE2\x80\x99s no internet. Check the router.");
			else if (nw->link == 1 && nw->ip[0]) {
				snprintf(tip, sizeof(tip), "Connected, address %s.", nw->ip);
				dotSet(D_NET0 + s, DOT_GREEN, "Connected", tip);
			} else if (nw->link == 1)
				dotSet(D_NET0 + s, DOT_AMBER, "No address", DBG ? "The link is up but there is no IP address yet: the network\xE2\x80\x99s router "
					"(DHCP) has not answered." : "Connected, but the network hasn\xE2\x80\x99t given an address yet.");
			else if (nw->link == 0)
				dotSet(D_NET0 + s, DOT_NONE, nw->wifi ? (gR.wlan == 0 ? "Wi-Fi is off" : "Not connected") : "Cable unplugged",
					nw->wifi ? (gR.wlan == 0 ? "The Wi-Fi radio is off (Wireless, below)." : "Not joined to a network.") :
					"No network cable is plugged in.");
			else
				dotSet(D_NET0 + s, nw->ip[0] ? DOT_GREEN : DOT_NONE, nw->ip[0] ? "Connected" : "",
					nw->ip[0] ? "This connection has an address." : "");
		}
		if (nw->link == 1 && !strncmp(nw->ip, "169.254.", 8)) snprintf(b, sizeof(b), "Connected" MID "self-assigned address");
		else if (nw->link == 1 && nw->mbit > 0) snprintf(b, sizeof(b), "Connected" MID "%d Mbit/s", nw->mbit);
		else if (nw->link == 1) snprintf(b, sizeof(b), "Connected");
		else if (nw->link == 0) snprintf(b, sizeof(b), "%s", nw->wifi ? (gR.wlan == 0 ? "Wi-Fi is off" : "Not connected") : "Cable unplugged");
		else snprintf(b, sizeof(b), "%s", nw->ip[0] ? "Connected" : DASH);
		setStr(gNetV[s][N_STATUS], "setStringValue:", b);
		setStr(gNetV[s][N_IP], "setStringValue:", nw->ip[0] ? nw->ip : DASH);
		{   /* 1529u2: a card that has not reported its address (all zeros, or nothing) shows a dash */
			int z = 1;
			for (const char *q = nw->mac; *q; q++)
				if (*q != '0' && *q != ':' && *q != '-')
					z = 0;
			setStr(gNetV[s][N_MAC], "setStringValue:", z ? DASH : nw->mac);
		}
		mon_rate(nw->rx_rate, b, sizeof(b));
		setStr(gNetV[s][N_RX], "setStringValue:", b);
		mon_rate(nw->tx_rate, b, sizeof(b));
		setStr(gNetV[s][N_TX], "setStringValue:", b);
		graphPush(G_NET0 + s, nw->rx_rate, nw->tx_rate);   /* graphs7b */
		mon_bytes((long long)nw->rx, a, sizeof(a));
		mon_bytes((long long)nw->tx, c, sizeof(c));
		snprintf(b, sizeof(b), "%s" MID "%s", a, c);
		setStr(gNetV[s][N_TOTAL], "setStringValue:", b);
	}
	{
		char bw[160];                              /* shots7f P33: the driver's report in words, its own text as the tip */
		btWakeText(bw, sizeof(bw));
		setStr(gBtWake, "setStringValue:", bw);
		setStr(gBtWake, "setToolTip:", gR.bt_wake);
	}
	/* controls */
	int canFan = !na(gR.lvl_rpm[0][0]) && !na(gR.fan_menu);
	for (int l = 0; l <= 4; l++) {
		mon_fan_label(&gR, l, b, sizeof(b));
		setStr(mIdx(gPopup, "itemAtIndex:", l), "setTitle:", b);
	}
	mBool(gPopup, "setEnabled:", canFan);
	/* 2.9.2: a greyed control says why (LegacySMC / MacintoshSMC have no laptop driver) */
	/* set on a change only: a tip set again every 2 s never shows (gTipWas: reset when the views are built again) */
	int tipNow = (canFan ? 1 : 0) | (gR.have_smc ? 2 : 0), tipSet = gMode >= 0 && gMode < 3 && gTipWas[gMode] != tipNow;
	if (tipSet) {
		char ft[120];                              /* r1: plain words; the driver's name and version are Debug View's */
		gTipWas[gMode] = tipNow;
		snprintf(ft, sizeof(ft), "The fan\xE2\x80\x99s lowest speed can\xE2\x80\x99t be set on %s.", thisName(1));
		setStr(gPopup, "setToolTip:", canFan ? "The slowest the fan may run. It still speeds up by itself when the laptop gets hot." :
			gR.have_smc ? (DBG ? "The fan\xE2\x80\x99s lowest speed can\xE2\x80\x99t be set on this laptop." : ft) :
			DBG ? "Fan control needs this laptop\xE2\x80\x99s own driver (SMC5920G)." :
			"Laptop support isn\xE2\x80\x99t loaded. Install EFI\xE2\x80\xA6 adds it.");
	}
	if (canFan && gR.fan_menu >= 0 && gR.fan_menu <= 4)
		mLong(gPopup, "selectItemAtIndex:", gR.fan_menu);
	if (gU->coolPop) {                             /* 2.9.3 */
		int canCool = !na(gR.cool);
		mBool(gU->coolPop, "setEnabled:", canCool);
		if (canCool)
			mLong(gU->coolPop, "selectItemAtIndex:", gR.cool <= 0 ? 0 : (gR.cool >= 87 ? 1 : gR.cool >= 83 ? 2 : gR.cool >= 78 ? 3 : 4) - coolOnly());   /* 1529y: + 85 */
		if (tipSet || gCoolTip != canCool + 1) {
			gCoolTip = canCool + 1;
			setStr(gU->coolPop, "setToolTip:", canCool && coolOnly() ? "Keeps the laptop cooler by slowing the processor from the chosen "
				"temperature." : canCool ? "Keeps the laptop cooler: the processor slows down from the chosen temperature and the fan "
				"speeds up sooner." :
				gR.have_smc ? (DBG ? "Needs SMC5920G 1.5.19 or later (install the current EFI)." :
				"Needs the current EFI. Use Install EFI\xE2\x80\xA6 on the System tab.") :
				DBG ? "Needs this laptop\xE2\x80\x99s own driver (SMC5920G)." :
				"Laptop support isn\xE2\x80\x99t loaded. Install EFI\xE2\x80\xA6 (System tab) adds it.");
		}
	}
	int st[2] = {gR.wlan, gR.bt};
	for (int d = 0; d < 2; d++) {
		if (gToggle[d])                            /* shots7f P19: the switch shows the state (radio() reads it) */
			mLong(gToggle[d], "setState:", st[d] == 1);
		mBool(gToggle[d], "setEnabled:", gR.have_smc && !na(st[d]));
		mBool(gRestart[d], "setEnabled:", gR.have_smc);
		if (tipSet) {
			setStr(gToggle[d], "setToolTip:", gR.have_smc ? "Turns this wireless radio on or off." :
				DBG ? "Switching this radio needs this laptop\xE2\x80\x99s own driver (SMC5920G)." :
				"Laptop support isn\xE2\x80\x99t loaded. Install EFI\xE2\x80\xA6 adds it.");
			setStr(gRestart[d], "setToolTip:", gR.have_smc ? "Turns it off and on again, for when it stops answering." :
				DBG ? "Restarting this radio needs this laptop\xE2\x80\x99s own driver (SMC5920G)." :
				"Laptop support isn\xE2\x80\x99t loaded. Install EFI\xE2\x80\xA6 adds it.");
		}
	}
	int canLed = !na(gR.led_mode);
	mBool(gLedPopup, "setEnabled:", canLed);
	if (canLed && gR.led_mode >= MON_LED_AUTO && gR.led_mode <= MON_LED_OFF)
		mLong(gLedPopup, "selectItemAtIndex:", gR.led_mode);
	if (DBG)                                       /* the driver's own state text */
		setStr(gLedPopup, "setToolTip:", gR.led[0] ? gR.led : canLed ? "" : "Needs SMC5920G 1.5.4 (EFI of 14 Nov 20:00 or later).");
	else {                                         /* r1: what the pop-up does, set on a change only (a tip set again every 2 s never shows) */
		static id ledFor[3];
		static int ledWas[3];
		int u = (int)(gU - gUIs);
		if (tipSet || ledFor[u] != gLedPopup || ledWas[u] != canLed + 1) {   /* tipSet: the views were built again */
			ledFor[u] = gLedPopup;
			ledWas[u] = canLed + 1;
			setStr(gLedPopup, "setToolTip:", canLed ? "Chooses whether the Wi-Fi light follows Wi-Fi, stays on or stays off." :
				"Not available on this laptop, or not right now.");
		}
	}
	int canPin = !na(gR.led_user);
	mBool(gPinPopup, "setEnabled:", canPin);
	for (int i = 0; i < MON_LED_GPIO_ITEMS; i++) {
		mon_led_gpio_label(i, gR.led_gpio, b, sizeof(b));
		setStr(mIdx(gPinPopup, "itemAtIndex:", i), "setTitle:", b);
	}
	if (canPin)
		mLong(gPinPopup, "selectItemAtIndex:", mon_led_gpio_index(gR.led_user));
	{                                              /* shots7f P34: "On (Wi-Fi on)" */
		char ls[80];
		const char *rw = strstr(gR.led, "(radio ");
		if (rw)
			snprintf(ls, sizeof(ls), "%.*s(%s %s", (int)(rw - gR.led), gR.led, wifiWord(), rw + 7);
		else
			snprintf(ls, sizeof(ls), "%s", gR.led[0] ? gR.led : canPin ? DASH : "Light pin needs SMC5920G 1.5.5.");
		if (ls[0] >= 'a' && ls[0] <= 'z')
			ls[0] = (char)(ls[0] - 'a' + 'A');
		setStr(gLedStatus, "setStringValue:", ls);
	}
	setStr(gLedStatus, "setToolTip:", gR.led);
	lightsLayout(canLed);                              /* 26 Nov; 1529y: the WiFi light only */
	lightsShow(canLed);                                /* 1529y (A-APP-6): no Lights where none can be switched */
	sideRefresh();
	{   /* bri7e: 10.4 / 10.5 without a brightness say why in the slider's place; with one the slider is back at once */
		int why = na(gR.bright) && paneDarwin() < 10 && gSys.tier != MON_TIER_VINTAGE;   /* shots7f P09: never on a Mac */
		for (int i = 0; i < 3; i++)
			if (gU->brightPart[i]) mBool(gU->brightPart[i], "setHidden:", why);
		if (gU->brightWhy) mBool(gU->brightWhy, "setHidden:", !why);
	}
	mBool(gBright, "setEnabled:", !na(gR.bright));
	if (!na(gR.bright) && CFAbsoluteTimeGetCurrent() >= gBrightHold) {
		mDouble(gBright, "setDoubleValue:", (double)gR.bright);
		gBrightSent = gR.bright;
	}
	dev7mRefresh();                                    /* ui7m: Displays' brightness, the Displays / USB lists (3 s, only while shown) */
	sheetSync();                                       /* 2.9.6: the Settings sheet's controls */
	audioRefresh();
	storeRefresh();                                    /* 2.7 */
	dotsRefresh();
	ui7iRefreshEnd();                              /* ui7i */
	/* 1529y: only on the laptops SMC5920G is for (a 5920 / 5920G); every other machine keeps its footer */
	if (!gR.have_smc && uses5920() && !(pvM() && pvM()->smcText)) {   /* 26 Nov: not for a preview of a machine with its own pane */
		static double shownAt;
		double now = CFAbsoluteTimeGetCurrent();
		if (now - shownAt > 60 || now < shownAt) { /* once a minute: a button's result stays readable */
			shownAt = now;
			note(DBG ? "SMC5920G.kext is not loaded (it is in every EFI config except config-nosensors)." :
				"Laptop support isn\xE2\x80\x99t loaded. Use Install EFI\xE2\x80\xA6, then restart.");
		}
	}
}

/* ---- Sound tab ---- */
static id slider(id view, NSRect r, double lo, double hi, const char *action, long tag, int small) {
	id sl = keep(mRect(m0(C("NSSlider"), "alloc"), "initWithFrame:", r));
	if (small)
		mLong(m0(sl, "cell"), "setControlSize:", 1);
	mDouble(sl, "setMinValue:", lo);
	mDouble(sl, "setMaxValue:", hi);
	mBool(sl, "setContinuous:", 1);
	m1(sl, "setTarget:", gSelf);
	mSel(sl, "setAction:", S(action));
	mLong(sl, "setTag:", tag);
	mBool(sl, "setEnabled:", 0);
	m1(view, "addSubview:", sl);
	m0(sl, "release");
	return sl;
}
static NSSize pswSize(id o, const char *sel) {
	return ((NSSize (*)(id, SEL))objc_msgSend)(o, S(sel));
}
/* row: the whole space the setting had as a check box. The switch sits at its right end, centred; the label runs from
   its left edge to 8 pt short of the switch. shots7f P17: the row never grows past its frame and the switch stays Small
   (a mini switch past the card's edge was the old fallback): words that do not fit wrap to a second line, and the
   label's tool tip then says them whole. */
static void pswLayout(int i, NSRect row) {
	id sw = gPsw[i].sw, lb = gPsw[i].label;
	NSSize ss = pswSize(sw, "intrinsicContentSize"), ls = pswSize(m0(lb, "cell"), "cellSize");
	if (ss.width < 16 || ss.width > 80) ss.width = 32;
	if (ss.height < 10 || ss.height > 40) ss.height = 18;
	CGFloat in7 = liveDarwin() >= 25 ? 4 : 0;       /* ui7i B1: the 26+ switch's glass reaches past its frame */
	mRect(sw, "setFrame:", R(row.origin.x + row.size.width - ss.width - in7, row.origin.y + (row.size.height - ss.height) / 2,
		ss.width, ss.height));
	CGFloat room = row.size.width - ss.width - 8 - in7;
	int wrap = ls.width + 2 > room;
	id cell = m0(lb, "cell");
	mLong(cell, "setLineBreakMode:", wrap ? 0 : 4);   /* NSLineBreakByWordWrapping / ByTruncatingTail */
	mBool(cell, "setWraps:", wrap);
	if (wrap) {
		CGFloat h = ls.height * 2 - 2;
		mRect(lb, "setFrame:", R(row.origin.x, row.origin.y + (row.size.height - h) / 2, room, h));
		m1(lb, "setToolTip:", m0(lb, "stringValue"));
	} else
		mRect(lb, "setFrame:", R(row.origin.x, row.origin.y + (row.size.height - ls.height) / 2, ls.width + 2, ls.height));
}
/* r1 (pane-new#2): a switch row that shares its line (Mute 70 pt, Subwoofer 110, Volume swipe 128) wrapped its words once
   the switch grew (54 pt on macOS 26; "Mute" from 10.15 on). Such a row may take the points it lacks, never past maxX
   (what stands beside it must still fit): the switch moves right and the words stay on one line. Returns the points
   taken, for the caller to move the neighbour by; 0 for a check box (10.14 and older) and for a row that fits. Every
   other row keeps shots7f P17's rule. */
static CGFloat pswGrow(id o, NSRect row, CGFloat maxX) {
	int i = pswFind(o);
	if (i < 0)
		return 0;
	id sw = gPsw[i].sw, lb = gPsw[i].label, cell = m0(lb, "cell");
	mBool(cell, "setWraps:", 0);                   /* the words on one line, to measure them */
	NSSize ss = pswSize(sw, "intrinsicContentSize"), ls = pswSize(cell, "cellSize");
	if (ss.width < 16 || ss.width > 80) ss.width = 32;
	CGFloat grow = (CGFloat)(int)(ls.width + 2 + 8 + ss.width + (liveDarwin() >= 25 ? 4 : 0) - row.size.width + 0.99);
	if (grow < 1 || row.origin.x + row.size.width + grow > maxX)
		grow = 0;
	row.size.width += grow;
	pswLayout(i, row);
	if (grow > 0)
		m1(lb, "setToolTip:", (id)0);              /* pswLayout gave the wrapped words to the label as its tool tip */
	return grow;
}
static NSRect pswRow(int i) {                      /* the row a pair stands in now */
	NSRect a = uiFrame(gPsw[i].label), b = uiFrame(gPsw[i].sw), r;
	r.origin.x = a.origin.x;
	r.origin.y = (a.origin.y + a.size.height / 2) - 9;
	r.size.width = b.origin.x + b.size.width - a.origin.x;
	r.size.height = 18;
	return r;
}
static int pswM1(id o, const char *s, id a) {
	int i = pswFind(o);
	if (i < 0)
		return 0;
	if (!strcmp(s, "setTitle:")) {
		NSRect r = pswRow(i);
		((void (*)(id, SEL, id))objc_msgSend)(gPsw[i].label, S("setStringValue:"), a);
		if (responds(o, "setAccessibilityLabel:"))
			((void (*)(id, SEL, id))objc_msgSend)(o, S("setAccessibilityLabel:"), a);
		pswLayout(i, r);
		return 1;
	}
	if (!strcmp(s, "setFont:")) {
		((void (*)(id, SEL, id))objc_msgSend)(gPsw[i].label, S("setFont:"), a);
		return 1;
	}
	if (!strcmp(s, "setToolTip:"))
		((void (*)(id, SEL, id))objc_msgSend)(gPsw[i].label, S("setToolTip:"), a);
	return 0;
}
static void pswBool(id o, const char *s, BOOL b) {
	int i = pswFind(o);
	if (i < 0)
		return;
	if (!strcmp(s, "setHidden:"))
		((void (*)(id, SEL, BOOL))objc_msgSend)(gPsw[i].label, S("setHidden:"), b);
	else if (!strcmp(s, "setEnabled:"))
		((void (*)(id, SEL, id))objc_msgSend)(gPsw[i].label, S("setTextColor:"),
			b ? uiTextColor() : m0(C("NSColor"), "disabledControlTextColor"));
}
/* the class, not an image name (check_ui.py flags a whole "NS...Switch" literal as a stand-in image) */
#define SWITCH_CLASS "NS" "Switch"
static int pswUse(void) {
	static int u = -1;
	if (u < 0) {
		const char *e = getenv("UI_TOGGLE_CHECKBOX");
		u = C(SWITCH_CLASS) != 0 && !(e && *e == '1');   /* macOS 10.15+ */
	}
	return u;
}
static id check(id view, NSRect r, const char *title, const char *action, long tag) {
	if (title && title[0] && pswUse() && gPswN < PSW_MAX) {   /* missed-1: the native switch */
		id lb = mRect(m0(C("NSTextField"), "alloc"), "initWithFrame:", r);
		mBool(lb, "setBezeled:", 0);
		mBool(lb, "setBordered:", 0);
		mBool(lb, "setDrawsBackground:", 0);
		mBool(lb, "setEditable:", 0);
		mBool(lb, "setSelectable:", 0);
		m1(lb, "setFont:", uiFont(UI_SMALL));        /* ui7i: the OS's small size */
		m1(lb, "setTextColor:", uiTextColor());
		mLong(m0(lb, "cell"), "setLineBreakMode:", 4);   /* NSLineBreakByTruncatingTail */
		setStr(lb, "setStringValue:", title);
		id sw = keep(mRect(m0(C(SWITCH_CLASS), "alloc"), "initWithFrame:", r));   /* cls-ok: only reached when pswUse() found the class */
		mLong(sw, "setControlSize:", 1);           /* NSControlSizeSmall, as the check boxes and System Settings lists */
		setStr(sw, "setAccessibilityLabel:", title);
		m1(sw, "setTarget:", gSelf);
		mSel(sw, "setAction:", S(action));
		int i = gPswN++;
		gPsw[i].sw = sw;
		gPsw[i].label = keep(lb);
		gPsw[i].tag = tag;
		mLong(sw, "setTag:", tag);
		pswLayout(i, r);
		m1(view, "addSubview:", lb);
		m1(view, "addSubview:", sw);
		ui7iTrack(sw, lb);
		uiReflowToggle(sw);
		uiReflowToggle(lb);
		m0(lb, "release");
		m0(sw, "release");
		return sw;
	}
	id b = keep(mRect(m0(C("NSButton"), "alloc"), "initWithFrame:", r));
	mLong(b, "setButtonType:", 3);                 /* NSSwitchButton */
	mLong(m0(b, "cell"), "setControlSize:", 1);
	m1(b, "setFont:", mFloat(C("NSFont"), "systemFontOfSize:", 11.0));
	setStr(b, "setTitle:", title);
	m1(b, "setTarget:", gSelf);
	mSel(b, "setAction:", S(action));
	mLong(b, "setTag:", tag);
	m1(view, "addSubview:", b);
	uiFit(b);                                      /* UI round 7: the click area is the box and its words */
	ui7iTrack(b, 0);
	uiReflowToggle(b);
	m0(b, "release");
	return b;
}
/* pop-up p shows names[0..n) with sel chosen; the items are replaced only when the list changed. NSPopUpButton keeps
   titles unique (adding an existing title moves it), so a repeated name gets its position appended. */
static void fillPopup(id p, int slot, const char *names, size_t stride, int n, int sel) {
	char sig[420], t[80];
	size_t o = 0;
	if (!p)
		return;
	sig[0] = 0;
	for (int i = 0; i < n && o + 70 < sizeof(sig); i++)
		o += (size_t)snprintf(sig + o, sizeof(sig) - o, "%s\n", names + (size_t)i * stride);
	if (strcmp(sig, gSig[slot]) || mGetLong(p, "numberOfItems") != (n ? n : 1)) {
		snprintf(gSig[slot], sizeof(gSig[slot]), "%s", sig);
		m0(p, "removeAllItems");   /* sel-ok: p is an NSPopUpButton (10.0); only NSMenu removeAllItems is 10.6 */
		for (int i = 0; i < n; i++) {
			const char *nm = names + (size_t)i * stride;
			int dup = 0;
			for (int k = 0; k < i; k++)
				dup |= !strcmp(nm, names + (size_t)k * stride);
			if (dup)
				snprintf(t, sizeof(t), "%.60s (%d)", nm, i + 1);
			else
				snprintf(t, sizeof(t), "%.70s", nm);
			setStr(p, "addItemWithTitle:", t);
		}
		if (!n)
			setStr(p, "addItemWithTitle:", DASH);
	}
	if (n && sel >= 0 && sel < n)
		mLong(p, "selectItemAtIndex:", sel);
}
static void hide(id o, int h) { if (o) mBool(o, "setHidden:", h ? 1 : 0); }   /* sel-ok: views and controls only: NSView setHidden: is 10.3 (NSMenuItem has it from 10.5, none comes here) */
static void origin(id o, CGFloat x, CGFloat y) { if (o) ((void (*)(id, SEL, NSPoint))objc_msgSend)(o, S("setFrameOrigin:"), (NSPoint){x, y}); }
/* 26 Nov (on request): Full
   and Simple view show only the lights this laptop can switch, closed up, and the card fits them. 1529y (A-APP-6): the
   Caps Lock / Num Lock rows and "All of the above" are gone; the WiFi light is the one switch. Debug view keeps its row
   (greyed when it cannot). */
static void lightsLayout(int canLed) {
	if (DBG || !gU->lightCard || !gU->lightLbl[0])
		return;
	int sig = 1 | canLed << 1;
	if (sig == gU->lightSig)
		return;
	gU->lightSig = sig;
	CGFloat x = gU->lightX, y = gU->lightY0;
	hide(gU->lightLbl[0], !canLed);
	hide(gLedPopup, !canLed);
	if (canLed) {
		origin(gU->lightLbl[0], x - 2, y + 4);
		origin(gLedPopup, x + 104, y);
		y += 28;
	}
	hide(gU->lightNone, canLed);
	if (!canLed)
		y += 34;
	((void (*)(id, SEL, NSSize))objc_msgSend)(gU->lightCard, S("setFrameSize:"), (NSSize){COL_W + 2 * CARD_PAD, y - gU->lightTop + 5});
	mBool(m0(gU->lightCard, "superview"), "setNeedsDisplay:", 1);
}

static id gSubEnd[3][2];                          /* r1 (pane-new#6): the subwoofer level's "Quieter" and "Louder", per view */
static void audioRefresh(void) {
	char t[200];
	if ((!gU->aDev[0] && !gU->aVol[0]) || CFAbsoluteTimeGetCurrent() < gAudHold)
		return;
	if (gPreview)                                  /* 26 Nov */
		pvAudio(&gA);
	else
		aud_read(&gA);
	if (gU->vhChan) {
		if (gPreview)
			pvVh(&gVh);
		else
			vh_read(&gVh);
	}
	for (int side = 0; side < 2; side++) {
		AudSide *a = side ? &gA.in : &gA.out;
		fillPopup(gU->aDev[side], side, a->devName[0], sizeof(a->devName[0]), a->ndev, a->cur);
		mBool(gU->aDev[side], "setEnabled:", a->ndev > 0);
		fillPopup(gU->aSrc[side], 2 + side, a->srcName[0], sizeof(a->srcName[0]), a->nsrc, a->curSrc);
		mBool(gU->aSrc[side], "setEnabled:", a->srcSettable);
		mDouble(gU->aVol[side], "setDoubleValue:", a->hasVol ? (double)a->vol : 0.0);
		mBool(gU->aVol[side], "setEnabled:", a->hasVol && a->volSettable);
		if (!a->hasVol)
			snprintf(t, sizeof(t), DASH);
		else if (a->hasDb && DBG)                  /* shots7f P13: Debug only, with a real minus sign */
			snprintf(t, sizeof(t), "%d %%" MID "%s%.0f dB", a->vol, a->db < -0.5 ? "\xE2\x88\x92" : "", a->db < -0.5 ? -a->db : a->db < 0 ? 0.0 : a->db);
		else
			snprintf(t, sizeof(t), "%d %%", a->vol);
		setStr(gU->aVolTxt[side], "setStringValue:", t);
		mLong(gU->aMute[side], "setState:", a->mute);
		mBool(gU->aMute[side], "setEnabled:", a->hasMute);
		{
			char rn[AUD_MAXRATE][24];
			int sel = -1;
			for (int i = 0; i < a->nrate; i++) {
				snprintf(rn[i], sizeof(rn[i]), a->rate[i] % 1000 ? "%.1f kHz" : "%.0f kHz", a->rate[i] / 1000.0);
				if (a->rate[i] == a->curRate)
					sel = i;
			}
			if (!a->nrate && a->curRate) {
				snprintf(rn[0], sizeof(rn[0]), a->curRate % 1000 ? "%.1f kHz" : "%.0f kHz", a->curRate / 1000.0);
				fillPopup(gU->aRate[side], 4 + side, rn[0], sizeof(rn[0]), 1, 0);
			} else
				fillPopup(gU->aRate[side], 4 + side, rn[0], sizeof(rn[0]), a->nrate, sel);
			if (gU->aRate[side])                       /* r1: the sample rate is Debug View's */
				mBool(gU->aRate[side], "setEnabled:", a->rateSettable);
		}
	}
	mDouble(gU->aBal, "setDoubleValue:", gA.out.hasBal ? (double)gA.out.bal : 0.0);
	mBool(gU->aBal, "setEnabled:", gA.out.hasBal);
	mLong(gU->aThru, "setState:", gA.in.thru);
	mBool(gU->aThru, "setEnabled:", gA.in.hasThru);
	if (gU->aDriver)
		setStr(gU->aDriver, "setStringValue:", driverText());
	/* subwoofer (AppleHDA through AppleALC's verb client); with VoodooHDA it already follows the speakers */
	{
		int has = gA.applehda && sub_present(), subOn = mon_pref_get_int("SubOn", 0, 1, 0);
		int trim = mon_pref_get_int("SubTrim", 0, 48, 24) - 24;
		mBool(gU->subOn, "setEnabled:", has);
		mBool(gU->subTrim, "setEnabled:", has && subOn);
		if (gU->subTrim)                           /* r1 (pane-new#6): no level row while the subwoofer cannot be driven */
			for (int e = 0; e < 2; e++)
				mBool(gSubEnd[gU - gUIs][e], "setEnabled:", has);
		mLong(gU->subOn, "setState:", gA.voodoohda && !gA.applehda ? 1 : has && subOn);
		mDouble(gU->subTrim, "setDoubleValue:", (double)trim);
		const char *od = gA.out.ndev > 0 && gA.out.cur >= 0 && gA.out.cur < gA.out.ndev ? gA.out.devName[gA.out.cur] : "";
		int spk = !od[0] || strstr(od, "Internal") || strstr(od, "Built-in") || strstr(od, "Speaker");   /* shots7f P22 */
		if (gA.voodoohda && !gA.applehda)
			snprintf(t, sizeof(t), "Plays with the speakers");
		else if (!has)
			snprintf(t, sizeof(t), "Not available");
		else if (!subOn)
			snprintf(t, sizeof(t), "Off");
		else if (!spk)
			snprintf(t, sizeof(t), "Laptop speakers only");   /* r1: fits beside the switch of macOS 26 */
		else {
			int run = aud_out_running(), act;
			if (run)
				sub_keep(1, trim);
			act = sub_active();
			if (!run)
				snprintf(t, sizeof(t), "Ready");            /* 2.9.8: on, plays with the next sound */
			else if (act == 1)
				snprintf(t, sizeof(t), trim && DBG ? "Playing %+d" : "Playing", trim);   /* r1: the trim in chip steps: Debug View */
			else if (DBG)
				snprintf(t, sizeof(t), act < 0 ? "Chip not read" : "Not taken");
			else
				snprintf(t, sizeof(t), act < 0 ? "Can\xE2\x80\x99t check" : "Not playing");
		}
		setStr(gU->subTxt, "setStringValue:", t);
		if (DBG && has) {
			char d[200];
			sub_describe(d, sizeof(d));
			setStr(gU->subOn, "setToolTip:", d);
		}
		{   /* r1: plain words outside Debug View, and set on a change only (a tip set again every 2 s never shows) */
			static id stFor[3];
			static int stWas[3];
			int u = (int)(gU - gUIs), k = gA.voodoohda && !gA.applehda ? 1 : !has ? 2 : 3;
			if (stFor[u] != gU->subTxt || stWas[u] != k) {
				stFor[u] = gU->subTxt;
				stWas[u] = k;
				if (DBG)
					setStr(gU->subTxt, "setToolTip:", k == 1 ? "VoodooHDA plays the subwoofer together with the speakers; no separate level." :
						k == 2 ? "Needs Apple\xE2\x80\x99s sound driver with AppleALC\xE2\x80\x99s verb access (alc-verbs, in the EFI from 19 Nov) on 10.7 - 10.11." :
						"What the subwoofer is doing. A number is its level against the main speakers.");
				else
					setStr(gU->subTxt, "setToolTip:", k == 1 ? "The subwoofer plays together with the speakers here; it has no level of its own." :
						k == 2 ? "The subwoofer can\xE2\x80\x99t be switched with this sound setup." : "What the subwoofer is doing right now.");
			}
		}
	}
	if (!gU->vhChan)                               /* Simple view: volume, mute and the subwoofer switch only */
		return;
	/* VoodooHDA's own mixer */
	int vhHas = gVh.present && gVh.nch > 0, on = vhHas && DBG;   /* r1: the driver's own mixer and effects are Debug View's */
	if (gVhCh >= gVh.nch)
		gVhCh = 0;
	int vhNoteOn = (vhHas && !DBG) || (!on && DBG && cap(MON_CAP_HACK) && uses5920() && paneDarwin() >= 10 && paneDarwin() <= 11);   /* ui7j: 5920G family only */   /* shots7f P21: 10.6 / 10.7, Debug */
	hide(gU->vhNote, !vhNoteOn);
	hide(gU->vhBox, !on);
	hide(gU->vhChan, !on);
	hide(gU->vhNoise, !on); hide(gU->vhNoiseTxt, !on); hide(gU->vhBase, !on); hide(gU->vhBaseTxt, !on);
	hide(gU->vhVec, !on); hide(gU->vhSt, !on);
	for (int i = 0; i < 5; i++)
		hide(gU->vhFixed[i], !on);
	if (vhNoteOn)
		setStr(gU->vhNote, "setStringValue:", !DBG ? "The sound mixer and effects are in Debug View." : gA.applehda ?
			"Apple\xE2\x80\x99s sound driver is in use; VoodooHDA\xE2\x80\x99s mixer shows here when VoodooHDA is the driver." :
			gSys.tier == MON_TIER_VINTAGE ? "" /* realmac7f: a real Mac never has VoodooHDA */ :
			"No VoodooHDA: its extra mixer has nothing to show.");
	int rows = 0;
	if (on) {
		char cn[VH_MAXCH][44];
		for (int i = 0; i < gVh.nch; i++)
			snprintf(cn[i], sizeof(cn[i]), "%d: %.36s", i + 1, gVh.chName[i][0] ? gVh.chName[i] : "Channel");
		fillPopup(gU->vhChan, 6, cn[0], sizeof(cn[0]), gVh.nch, gVhCh);
		for (int k = 0; k < VH_MIX && rows < VH_ROWS; k++) {
			int idx = k == 0 ? VH_MIX - 1 : k - 1;       /* master (last entry) first */
			if (!gVh.mix[gVhCh][idx].enabled)
				continue;
			gVhMap[rows] = idx;
			const char *nm = gVh.mix[gVhCh][idx].name;
			const char *tt = nm[0] ? vh_mixer_title(nm) : gVh.mix[gVhCh][idx].id == 0 ? "Master" : "Control";
			if (!DBG && !strncmp(tt, "PCM", 3))         /* review 2: plain word in Full view */
				tt = tt[3] ? "Programs 2" : "Programs";
			setStr(gU->vhName[rows], "setStringValue:", tt);
			mDouble(gU->vhSl[rows], "setDoubleValue:", (double)gVh.mix[gVhCh][idx].value);
			mBool(gU->vhSl[rows], "setEnabled:", 1);
			snprintf(t, sizeof(t), "%d", gVh.mix[gVhCh][idx].value);
			setStr(gU->vhTxt[rows], "setStringValue:", t);
			rows++;
		}
		mDouble(gU->vhNoise, "setDoubleValue:", (double)gVh.noise[gVhCh]);
		mBool(gU->vhNoise, "setEnabled:", 1);
		snprintf(t, sizeof(t), "%d", gVh.noise[gVhCh]);
		setStr(gU->vhNoiseTxt, "setStringValue:", t);
		mDouble(gU->vhBase, "setDoubleValue:", (double)gVh.base[gVhCh]);
		mBool(gU->vhBase, "setEnabled:", 1);
		snprintf(t, sizeof(t), "%d", gVh.base[gVhCh]);
		setStr(gU->vhBaseTxt, "setStringValue:", t);
		mLong(gU->vhVec, "setState:", gVh.vectorize[gVhCh]);
		mLong(gU->vhSt, "setState:", gVh.stereo[gVhCh]);
	}
	for (int i = 0; i < VH_ROWS; i++) {
		hide(gU->vhName[i], i >= rows);
		hide(gU->vhSl[i], i >= rows);
		hide(gU->vhTxt[i], i >= rows);
	}
	if (gU->vhCardR && gU->vhCardL) {              /* review 2: the right card holds only the overflow rows shown; shots7f P18:
		                                              the left one only its rows shown, and both end at the taller one */
		CGFloat hr = gU->vhEndR + (rows > 6 ? rows - 6 : 0) * VH_PITCH - 2 - gU->vhTopR + 5;
		CGFloat hl = gU->vhEndL + (rows < 6 ? rows : 6) * VH_PITCH - 2 - gU->vhTopR + 5;
		CGFloat h = hr > hl ? hr : hl;
		((void (*)(id, SEL, NSSize))objc_msgSend)(gU->vhCardR, S("setFrameSize:"), (NSSize){COL_W + 2 * CARD_PAD, h});
		((void (*)(id, SEL, NSSize))objc_msgSend)(gU->vhCardL, S("setFrameSize:"), (NSSize){COL_W + 2 * CARD_PAD, h});
		CGFloat need = gU->vhTopR + h + 6, room = gVhRoom[gU - gUIs];   /* r2: the scroll view's page is as tall as its rows */
		((void (*)(id, SEL, NSSize))objc_msgSend)(gVhDoc[gU - gUIs], S("setFrameSize:"), (NSSize){CONT_W - 12, need > room ? need : room});
	}
}

static void vhBuild(id page, CGFloat top);         /* r1 (pane-old#3): the mixer's two cards, on the page and at the top given */
static void tabSoundPage(id v) {
	static const char *one[1] = {DASH};
	static const char *title[2] = {"Output", "Input"};
	static const char *srcName[2] = {"Port", "Source"};
	static const char *volName[2] = {"Volume", "Gain"};
	CGFloat yEnd = 0;
	if (gPreview)                                  /* shots7f P22: Port / Source only where the device has a choice */
		pvAudio(&gA);
	else
		aud_read(&gA);
	for (int side = 0; side < 2; side++) {
		CGFloat x = side ? COL_R : COL_L;
		CGFloat y = section(v, x, 6, title[side], side ? MON_ICON_MIC : PI_SPEAKER);
		dotAt(v, x, side ? D_IN : D_OUT);
		gU->aDev[side] = popupRow(v, x, y, "Device", one, 1, "audDev:", side);
		setStr(gU->aDev[side], "setToolTip:", side ? "Chooses which device records sound." : "Chooses which device plays the sound.");
		y += 28;                                   /* 1529u2: pop-ups 28 apart */
		gU->aSrc[side] = 0;
		if ((side ? gA.in.nsrc : gA.out.nsrc) > 1) {
			gU->aSrc[side] = popupRow(v, x, y, srcName[side], one, 1, "audSrc:", side);
			setStr(gU->aSrc[side], "setToolTip:", side ? "Chooses what this device records from, such as the built-in microphone." :
				"Chooses where this device plays, such as the speakers or the headphones.");
			y += 28;
		}
		{   /* r1 (pane-new#15, #16): the name in the text colour, dimmed with its slider (rowLbl), "Volume" for the input's
			   gain outside Debug View; the track starts where Balance's does */
			id vl = keep(label(v, R(x - 2, y + 4, 60, 17), rowName(side && !DBG ? "Volume" : volName[side]), 12.0, 0, uiTextColor(), 0));
			gU->aVol[side] = rowLbl(slider(v, R(x + 72, y + 1, COL_W - 72 - 86, 21), 0.0, 100.0, "audVol:", side, 0), vl);
		}
		setStr(gU->aVol[side], "setToolTip:", side ? "Sets how sensitive the microphone or input is." : "Sets how loud this device plays.");
		gU->aVolTxt[side] = keep(label(v, R(x + COL_W - 86, y + 4, 88, 17), DASH, 11.0, 0, uiTextColor(), 1));
		y += 26;
		if (side == 0) {
			id bl = keep(label(v, R(x - 2, y + 4, 60, 17), rowName("Balance"), 12.0, 0, uiTextColor(), 0));   /* r1 (pane-new#15) */
			label(v, R(x + 58, y + 5, 12, 14), "L", 10.0, 0, uiSecondaryColor(), 0);
			gU->aBal = rowLbl(slider(v, R(x + 72, y + 1, COL_W - 72 - 44, 21), -100.0, 100.0, "audBal:", 0, 0), bl);   /* shots7f P22: room for Louder */
			mLong(gU->aBal, "setNumberOfTickMarks:", 3);
			uiCtlNeutral(gU->aBal, 0.0);              /* ctl7f: 26 fills from the middle; a plain slider below */
			label(v, R(x + COL_W - 40, y + 5, 42, 14), "R", 10.0, 0, uiSecondaryColor(), 0);
			setStr(gU->aBal, "setToolTip:", "Moves the sound toward the left or the right speaker.");
		} else {
			gU->aThru = check(v, R(x - 2, y + 3, COL_W, 18), "Play input through output", "audThru:", 0);
			setStr(gU->aThru, "setToolTip:", "Lets you hear the microphone or line input through the speakers.");
		}
		y += 26;
		if (side == 0) {                           /* shots7f P22: the switch row 110 wide, the level under it as Balance's */
			NSRect sr = R(x - 2, y + 3, 110, 18);
			gU->subOn = check(v, sr, "Subwoofer", "subPick:", 0);
			CGFloat sg = pswGrow(gU->subOn, sr, x + 140);   /* r1 (pane-new#2): the state text starts after the switch */
			gU->subTxt = keep(label(v, R(x + 112 + sg, y + 4, COL_W - 110 - sg, 17), DASH, 11.0, 0, uiTextColor(), 1));
			if (has5920Sub()) {
				static const char *lvTip = "Makes the subwoofer quieter or louder than the main speakers.";
				int u = (int)(gU - gUIs);
				/* r1 (pane-old#6, pane-new#6): while the subwoofer cannot be driven the switch stays, dimmed, with its
				   state beside it, and the level's row goes with the unavailable rows (its two words are tracked,
				   the slider as the first one's partner; audioRefresh says when) */
				uiAvailForget(gU->subOn);
				y += 26;
				gSubEnd[u][0] = keep(label(v, R(x + 18, y + 5, 52, 14), "Quieter", 10.0, 0, uiSecondaryColor(), 1));
				gU->subTrim = slider(v, R(x + 72, y + 1, COL_W - 72 - 44, 21), -24.0, 24.0, "subPick:", 1, 0);
				mLong(gU->subTrim, "setNumberOfTickMarks:", 3);
				mBool(gU->subTrim, "setContinuous:", 0);   /* one change when the mouse lets go */
				uiCtlNeutral(gU->subTrim, 0.0);       /* ctl7f: 26 fills from 0 dB */
				gSubEnd[u][1] = keep(label(v, R(x + COL_W - 40, y + 5, 42, 14), "Louder", 10.0, 0, uiSecondaryColor(), 0));
				setStr(gU->subTrim, "setToolTip:", lvTip);
				setStr(gSubEnd[u][0], "setToolTip:", lvTip);
				setStr(gSubEnd[u][1], "setToolTip:", lvTip);
				ui7iTrack(gSubEnd[u][0], gU->subTrim);
				ui7iTrack(gSubEnd[u][1], 0);
			} else {                               /* 3.3.5: the subwoofer is the 5920 / 5920G's own (HP, Inspiron, Mac logs) */
				gU->subTrim = 0;
				mBool(gU->subOn, "setHidden:", 1);   /* sel-ok: a check box or switch from check(): NSView setHidden: is 10.3 */
				mBool(gU->subTxt, "setHidden:", 1);
			}
			setStr(gU->subOn, "setToolTip:", "Turns on the bass speaker under the laptop.");
		} else if (DBG)                                /* 26 Nov: the sound driver is the Output header's side text in Debug view */
			label(v, R(x - 2, y + 4, COL_W, 17), "Source and gain apply to the device chosen above.", 10.0, 0, uiSecondaryColor(), 0);
		if (side ? DBG : has5920Sub())             /* r1 (pane-old#6, pane-new#20): no empty row where neither the level nor the note is */
			y += 26;
		if (DBG) {                                 /* r1: the sample rate ("Format") is Debug View's, beside Mute as it was */
			NSRect mr = R(x - 2, y + 3, 70, 18);
			gU->aMute[side] = check(v, mr, "Mute", "audMute:", side);
			CGFloat mg = pswGrow(gU->aMute[side], mr, x + 110);   /* r1 (pane-new#2) */
			label(v, R(x + 76 + mg, y + 4, 60, 17), "Format", 12.0, 0, uiSecondaryColor(), 1);
			gU->aRate[side] = popup(v, R(x + 140 + mg, y, COL_W - 138 - mg, 24), one, 1, "audRate:", side);
			setStr(gU->aRate[side], "setToolTip:", "The sound quality this device runs at. Change it only if an app asks for another rate.");
		} else {                                   /* r1 (pane-new#16): elsewhere Mute has the row, its switch at the end as the others */
			gU->aMute[side] = check(v, R(x - 2, y + 3, COL_W, 18), "Mute", "audMute:", side);
			gU->aRate[side] = 0;
		}
		setStr(gU->aMute[side], "setToolTip:", side ? "Silences the microphone or input without changing its level." :
			"Silences the sound without changing the volume.");
		y += 28;
		endCard(v, y);
		if (y > yEnd)                              /* shots7f P22: under the taller card */
			yEnd = y;
	}
	/* VoodooHDA's mixer: channel + 6 sliders left; 5 more and the processing controls right. Both cards live in their
	   own container (2.3), hidden whole when VoodooHDA is not loaded; a one-line note takes their place. */
	gU->vhNote = keep(wrapped(v, R(COL_L - 2, yEnd + 12, CONT_W - 2 * COL_L, 30), ""));
	vhBuild(v, yEnd + 11);                         /* review 2: heading 12 points under the cards */
}
static void vhBuild(id page, CGFloat top) {
	static const char *one[1] = {DASH};
	CGFloat pageH = boundsOf(page).size.height;    /* shots7f P18: the page (34 pt shorter than the tab under the page switch) */
	if (pageH < 100)
		pageH = CONT_H;
	/* r2: the page has room for five or six rows and a channel can have eleven: what does not fit scrolls */
	id box = flipView(R(0, 0, CONT_W - 12, pageH - top));
	id sv = keep(mRect(m0(C("NSScrollView"), "alloc"), "initWithFrame:", R(0, top, CONT_W, pageH - top)));
	mBool(sv, "setHasVerticalScroller:", 1);
	mBool(sv, "setAutohidesScrollers:", 1);        /* sel-ok: NSScrollView 10.3 */
	mBool(sv, "setDrawsBackground:", 0);
	mLong(sv, "setBorderType:", 0);
	m1(sv, "setDocumentView:", box);
	m1(page, "addSubview:", sv);
	m0(box, "release");
	m0(sv, "release");
	gU->vhBox = sv;
	gVhDoc[gU - gUIs] = box;
	gVhRoom[gU - gUIs] = pageH - top;
	/* review 2: one label width (104) for every row of both cards, rows 22 apart, the pop-up row 28; Full view names
	   the cards and controls in plain words. The right card is sized to the mixer rows it shows (vhRefresh). */
	CGFloat y = section(box, COL_L, 6, DBG ? "VoodooHDA mixer" : "Sound mixer", PI_SLIDERS);
	dotAt(box, COL_L, D_VH);
	gU->vhFixed[2] = keep(label(box, R(COL_L - 2, y + 4, 104, 17), "Channel", 12.0, 0, uiSecondaryColor(), 0));
	gU->vhChan = popup(box, R(COL_L + 104, y, COL_W - 102, 24), one, 1, "vhChan:", 0);
	setStr(gU->vhChan, "setToolTip:", "Chooses which sound channel the sliders below adjust.");
	y += 28;
	{                                              /* shots7f P18: six rows and the card's end fit the page */
		CGFloat room = pageH - top - y - 6, p = room / 6;
		if (p < VH_PITCH)
			gU->vhPitch = p < 18 ? 18 : (CGFloat)(int)p;
	}
	CGFloat yR = section(box, COL_R, 6, DBG ? "VoodooHDA sound processing" : "Sound effects", PI_EQ);
	gU->vhFixed[0] = keep(label(box, R(COL_R - 2, yR + 2, 104, 16), "Noise reduction", 11.0, 0, uiSecondaryColor(), 0));
	gU->vhNoise = slider(box, R(COL_R + 104, yR, COL_W - 104 - 32, 17), 0.0, 15.0, "vhMath:", 0, 1);
	setStr(gU->vhNoise, "setToolTip:", "How strongly background hiss is removed on this channel.");
	gU->vhNoiseTxt = keep(label(box, R(COL_R + COL_W - 30, yR + 2, 32, 16), "", 11.0, 0, uiTextColor(), 1));
	yR += 22;
	gU->vhFixed[1] = keep(label(box, R(COL_R - 2, yR + 2, 104, 16), DBG ? "Stereo base" : "Stereo width", 11.0, 0, uiSecondaryColor(), 0));
	gU->vhBase = slider(box, R(COL_R + 104, yR, COL_W - 104 - 32, 17), 0.0, 15.0, "vhMath:", 1, 1);
	setStr(gU->vhBase, "setToolTip:", "How far apart the left and right sound seem.");
	gU->vhBaseTxt = keep(label(box, R(COL_R + COL_W - 30, yR + 2, 32, 16), "", 11.0, 0, uiTextColor(), 1));
	yR += 22;
	gU->vhVec = check(box, R(COL_R - 2, yR, 134, 18), DBG ? "SSE2 mixing" : "Faster mixing", "vhMath:", 2);   /* shots7f P17 */
	gU->vhSt = check(box, R(COL_R + 140, yR, COL_W - 138, 18), DBG ? "Stereo enhance" : "Wider stereo", "vhMath:", 3);
	setStr(gU->vhVec, "setToolTip:", "Mixes sound with less work for the processor.");
	setStr(gU->vhSt, "setToolTip:", "Spreads the sound so the speakers seem further apart.");
	yR += 24;
	if (DBG) {                                     /* voodoo1 */
		setStr(button(box, R(COL_R - 6, yR, 170, 26), "Copy Sound Report", "vhCopy:", 0), "setToolTip:",
			"Copies what VoodooHDA noted when it started: codec, pins, paths and volume controls.");
		yR += 28;
	}
	/* 2.7: the processing controls at the top of the right card, the mixer's overflow rows (7 - 11) below them, so a
	   channel with six controls or fewer leaves no empty space above the controls */
	for (int i = 0; i < VH_ROWS; i++) {
		CGFloat x = i < 6 ? COL_L : COL_R;
		CGFloat ry = i < 6 ? y + i * VH_PITCH : yR + (i - 6) * VH_PITCH;
		gU->vhName[i] = keep(label(box, R(x - 2, ry + 2, 104, 16), "", 11.0, 0, uiSecondaryColor(), 0));
		gU->vhSl[i] = slider(box, R(x + 104, ry, COL_W - 104 - 32, 17), 0.0, 100.0, "vhSlide:", i, 1);
		setStr(gU->vhSl[i], "setToolTip:", "Sets how loud this part of the sound is on this channel.");
		gU->vhTxt[i] = keep(label(box, R(x + COL_W - 30, ry + 2, 32, 16), "", 11.0, 0, uiTextColor(), 1));
	}
	gCardView = box; gCardX = COL_L; gCardTop = 6 + 20; gCardOpen = 1;   /* close the left card (section() opened the right) */
	endCard(box, y + 6 * VH_PITCH);
	gU->vhCardL = gCards[gCardN - 1];
	gU->vhEndL = y;
	gU->vhTopR = 6 + 20;
	gU->vhEndR = yR;
	gCardView = box; gCardX = COL_R; gCardTop = gU->vhTopR; gCardOpen = 1;
	endCard(box, yR + 5 * VH_PITCH);
	gU->vhCardR = gCards[gCardN - 1];
	mBool(gU->vhBox, "setHidden:", 1);             /* sel-ok: an NSView, setHidden: is 10.3 */
}

static void vhCopy(id self, SEL _cmd, id sender) {   /* voodoo1, Debug view */
	(void)self; (void)_cmd; (void)sender;
	static char t[131072];
	if (gPreview || !vh_report(t, sizeof(t))) {
		note("VoodooHDA kept no report from its start.");
		return;
	}
	CFStringRef s = CFStringCreateWithCString(0, t, kCFStringEncodingUTF8);
	CFStringRef ty = CFStringCreateWithCString(0, "NSStringPboardType", kCFStringEncodingUTF8);
	id pb = m0(C("NSPasteboard"), "generalPasteboard");
	if (s && ty && pb) {
		m2(pb, "declareTypes:owner:", m1(C("NSArray"), "arrayWithObject:", (id)ty), 0);
		m2(pb, "setString:forType:", (id)s, (id)ty);
		note("Sound report copied.");
	}
	if (s) CFRelease(s);
	if (ty) CFRelease(ty);
}
static void audHold(void) { gAudHold = CFAbsoluteTimeGetCurrent() + 1.5; }
static void audDone(id self, int r, const char *what) {
	char b[120];
	if (r && DBG)
		snprintf(b, sizeof(b), "%s: the sound driver refused (%d).", what, r);
	else if (r)                                    /* r1: the driver's error number is Debug View's */
		snprintf(b, sizeof(b), "The sound setting couldn\xE2\x80\x99t be changed.");
	else
		snprintf(b, sizeof(b), "%s.", what);
	note(b);
}
static void audDev(id self, SEL _cmd, id sender) {
	int side = (int)mGetLong(sender, "tag"), i = (int)mGetLong(sender, "indexOfSelectedItem");
	AudSide *a = side ? &gA.in : &gA.out;
	if (i < 0 || i >= a->ndev)
		return;
	audDone(self, aud_set_default(side, a->dev[i]), side ? "Input device changed" : "Output device changed");
	gAudHold = 0;
	audioRefresh();
}
static void audSrc(id self, SEL _cmd, id sender) {
	int side = (int)mGetLong(sender, "tag"), i = (int)mGetLong(sender, "indexOfSelectedItem");
	AudSide *a = side ? &gA.in : &gA.out;
	if (i < 0 || i >= a->nsrc)
		return;
	audDone(self, aud_set_source(side, a->src[i]), side ? "Input source changed" : "Output port changed");
	gAudHold = 0;
	audioRefresh();
}
static void audVol(id self, SEL _cmd, id sender) {
	int side = (int)mGetLong(sender, "tag"), p = (int)(mGetDouble(sender, "doubleValue") + 0.5);
	char t[24];
	aud_set_volume(side, p);
	snprintf(t, sizeof(t), "%d %%", p);
	setStr(gU->aVolTxt[side], "setStringValue:", t);
	audHold();
}
static void audBal(id self, SEL _cmd, id sender) {
	double d = mGetDouble(sender, "doubleValue");
	int b = (int)(d < 0 ? d - 0.5 : d + 0.5);
	if (b > -6 && b < 6)
		b = 0;                                     /* a little detent at the centre */
	aud_set_balance(0, b);
	audHold();
}
static void audMute(id self, SEL _cmd, id sender) {
	int side = (int)mGetLong(sender, "tag");
	aud_set_mute(side, mGetLong(sender, "state") != 0);
}
static void audRate(id self, SEL _cmd, id sender) {
	int side = (int)mGetLong(sender, "tag"), i = (int)mGetLong(sender, "indexOfSelectedItem");
	AudSide *a = side ? &gA.in : &gA.out;
	if (i < 0 || i >= a->nrate)
		return;
	audDone(self, aud_set_rate(side, a->rate[i]), "Sample rate changed");
	gAudHold = 0;
	audioRefresh();
}
static void audThru(id self, SEL _cmd, id sender) {
	audDone(self, aud_set_thru(mGetLong(sender, "state") != 0), "Play-through changed");
}
static void subPick(id self, SEL _cmd, id sender) {
	int on = mGetLong(gU->subOn, "state") != 0;
	int trim = mon_pref_get_int("SubTrim", 0, 48, 24) - 24;
	if (gU->subTrim) {                             /* Simple view has the switch only */
		double d = mGetDouble(gU->subTrim, "doubleValue");
		trim = (int)(d < 0 ? d - 0.5 : d + 0.5);
		if (trim > -2 && trim < 2)
			trim = 0;
	}
	mon_pref_set_int("SubOn", on);
	mon_pref_set_int("SubTrim", trim + 24);
	if (!on)
		sub_keep(0, 0);
	else if (aud_out_running())
		sub_keep(1, trim);
	note(on ? "Subwoofer on. Play some sound to hear it." : "Subwoofer off.");
	gAudHold = 0;
	audioRefresh();
}
static void vhChan(id self, SEL _cmd, id sender) {
	gVhCh = (int)mGetLong(sender, "indexOfSelectedItem");
	if (gVhCh < 0)
		gVhCh = 0;
	gAudHold = 0;
	audioRefresh();
}
static void vhSlide(id self, SEL _cmd, id sender) {
	int row = (int)mGetLong(sender, "tag"), val = (int)(mGetDouble(sender, "doubleValue") + 0.5);
	char t[16];
	if (row < 0 || row >= VH_ROWS || !gVh.present || gVhCh >= gVh.nch)
		return;
	vh_save_mixer(gVhCh, gVh.mix[gVhCh][gVhMap[row]].id, val);   /* 3.3.9: remembered, set again at login */
	snprintf(t, sizeof(t), "%d", val);
	setStr(gU->vhTxt[row], "setStringValue:", t);
	audHold();
}
static void vhMath(id self, SEL _cmd, id sender) {
	char t[16];
	if (!gVh.present || gVhCh >= gVh.nch)
		return;
	int noise = (int)(mGetDouble(gU->vhNoise, "doubleValue") + 0.5), base = (int)(mGetDouble(gU->vhBase, "doubleValue") + 0.5);
	vh_save_math(gVhCh, mGetLong(gU->vhVec, "state") != 0, mGetLong(gU->vhSt, "state") != 0, noise, base);
	snprintf(t, sizeof(t), "%d", noise);
	setStr(gU->vhNoiseTxt, "setStringValue:", t);
	snprintf(t, sizeof(t), "%d", base);
	setStr(gU->vhBaseTxt, "setStringValue:", t);
	audHold();
}

static void resultAct(int kr, const char *what, const char *act) {   /* shots7f P41: act names what did not work */
	char b[220];
	if (kr == 0)
		snprintf(b, sizeof(b), "%s", what);
	else if ((uint32_t)kr == 0xE00002D8u)
		snprintf(b, sizeof(b), "%s: sleep or wake in progress \xE2\x80\x94 try again in a few seconds.", act);
	else if ((uint32_t)kr == 0xE00002E2u)          /* r1: driver, config and error names are Debug View's; the cause stays in plain words */
		snprintf(b, sizeof(b), DBG ? "Fan control is off in SMC5920G (FanControl = 0 or -smc5920g-nofanctl)." :
			"Fan control is switched off in this laptop\xE2\x80\x99s startup setup.");
	else if ((uint32_t)kr == 0xE00002C7u && DBG)
		snprintf(b, sizeof(b), "%s: this needs a newer laptop driver (%s). Install EFI brings it.", act, gSys.lsmc[0] ? "LaptopSMC" : mon_smc_name(&gSys));
	else if ((uint32_t)kr == 0xE00002C7u)
		snprintf(b, sizeof(b), "%s needs newer laptop support. Install EFI\xE2\x80\xA6 brings it.", act);
	else if ((uint32_t)kr == 0xE00002C2u)
		snprintf(b, sizeof(b), "%s: that setting wasn\xE2\x80\x99t accepted.", act);
	else if (DBG)
		snprintf(b, sizeof(b), "%s: that didn\xE2\x80\x99t work (error 0x%x).", act, (unsigned)kr);
	else
		snprintf(b, sizeof(b), "%s: that didn\xE2\x80\x99t work. Try again.", act);
	if (what[0] || kr)
		done(b);
}
static void result(int kr, const char *what) { resultAct(kr, what, "That setting"); }

static void fanPick(id self, SEL _cmd, id sender) {
	int l = (int)mGetLong(sender, "indexOfSelectedItem");
	int kr = mon_set_fan(l);
	if (kr == 0)
		mon_save_fan_pref(l);
	resultAct(kr, l ? "Minimum fan speed set. The fan still speeds up when the laptop gets hot."
				 : "The fan\xE2\x80\x99s speed is automatic again.", "The fan setting");
	refresh(self, 0, 0);
}

static void coolPick(id self, SEL _cmd, id sender) {
	int only = coolOnly();
	static const int c[5] = {0, 88, 85, 80, 75};       /* 1529y: CoolModeC 85 */
	int i = (int)mGetLong(sender, "indexOfSelectedItem") + only;   /* the 8730G has no Off */
	int v = c[i < 0 || i > 4 ? 0 : i];
	if (only && i == 1)                           /* its driver starts at 88 by itself and lets go at 82: 0 = that, a set 88 lets go at 85 */
		v = 0;
	int kr = mon_set_cool(v);
	if (kr == 0)
		mon_pref_set_int("CoolModeC", v);
	if (DBG)                                       /* r1: which program keeps the setting is Debug View's */
		resultAct(kr, only ? "Cool mode set: the processor is slowed down from that temperature. The menu bar app keeps it over restarts." :
			v ? "Cool mode on: the processor is slowed and the fan raised earlier. The menu bar app keeps it over restarts."
					 : "Cool mode off: the shipped temperatures again.", "Cool mode");
	else
		resultAct(kr, only ? "Cool mode set: the processor slows down from that temperature." :
			v ? "Cool mode on: the processor slows down and the fan speeds up earlier." : "Cool mode off.", "Cool mode");
	refresh(self, 0, 0);
}

static void ddcPaneFollow(int pct);               /* ddc1: pane_ddc.inc */
static void ddcPaneClose(void);
static void ddcPaneWatch(id self);
/* continuous: every step of a drag; only whole-percent changes go to the display */
static void brightness(id self, SEL _cmd, id sender) {
	int v = (int)(mGetDouble(sender, "doubleValue") + 0.5);
	gBrightHold = CFAbsoluteTimeGetCurrent() + 3.0;
	if (v == gBrightSent)
		return;
	int kr = mon_set_brightness(v);
	ddcPaneFollow(v);                              /* ddc1: the external screens follow */
	if (kr == 0)
		gBrightSent = v;
	else
		resultAct(kr, "", "The brightness");
}

static void pinPick(id self, SEL _cmd, id sender) {
	int code = mon_led_gpio_code((int)mGetLong(sender, "indexOfSelectedItem"));
	int kr = mon_set_led_gpio(code);
	if (kr == 0)
		mon_pref_set_int("WlanLedGpio", code);        /* the menu bar app re-applies it at login */
	resultAct(kr, code == 0xFF ? "The light pin is chosen automatically again (card SPROM, else GPIO 1)." :
			   "Light pin set. If the light does not change within 2 s, try the next pin (or inverted).", "The light pin");
	refresh(self, 0, 0);
}

static void ledPick(id self, SEL _cmd, id sender) {
	int m = (int)mGetLong(sender, "indexOfSelectedItem");
	int kr = mon_set_led(m);
	if (kr == 0)
		mon_pref_set_int("WlanLedMode", m);           /* the menu bar app re-applies it at login */
	resultAct(kr, m == MON_LED_AUTO ? "The front Wi-Fi light now follows the Wi-Fi radio." :
			   m == MON_LED_ON ? "The front Wi-Fi light stays on while the Wi-Fi card is powered." :
			   "The front Wi-Fi light stays off.", "The Wi-Fi light");
	refresh(self, 0, 0);
}

/* 2.8 (on request): MenuIcon for the menu bar app, which looks at it every 5 s.
   3.3.7 (on request): items 0 - 11 always,
   then "Other e's..." which, picked, swaps itself for the 18 other e's of the previews (styles 12 - 29: A - H and J, plain
   then circled) and opens the list again. The list stays long while one of them is chosen. Item index = MenuIcon. */
#define ICON_BASE 12
#define ICON_ALL 30
static const char *const gIconName[ICON_ALL] = {"Automatic", "e (Acer key)", "e, lit blue", "D in a ring",
	"e, system font", "Maker\xE2\x80\x99s letter in a ring", "Cog", "Spanner", "Three dots", "Chevron", "x86 chip (OSx86)",
	"e in a circle", "e A (Bodoni)", "e A in a circle", "e B (EB Garamond)", "e B in a circle", "e C (Cormorant)",
	"e C in a circle", "e D (Crimson)", "e D in a circle", "e E (Spectral)", "e E in a circle", "e F (Newsreader)",
	"e F in a circle", "e G (Petrona)", "e G in a circle", "e H (Playfair)", "e H in a circle", "e J (Gentium)",
	"e J in a circle"};
static int gIconMore;
static id gSIcon;                                  /* the Lights & Keys sheet's icon pop-up */
static int gIconVis[ICON_ALL], gIconN;             /* shots7f P45: item index -> MenuIcon */
/* shots7f P45: the short list has this maker's own marks only (Acer's e's, Dell's D, another maker's letter; none on
   a real Mac) and the plain shapes; Other... lists them all */
static int iconShort(int st) {
	const MonSysInfo *si = gPreview ? &gSysLive : &gSys;
	int acer = si->tier != MON_TIER_VINTAGE && (si->lap[0] ? mon_lap_is_acer(si->lap) : si->tier == MON_TIER_ASPIRE);
	int dell = si->tier != MON_TIER_VINTAGE && si->lap[0] && mon_lap_family(si->lap) == MON_FAM_DELL;
	int other = si->tier != MON_TIER_VINTAGE && !acer && !dell;
	if (st == 0 || (st >= 6 && st <= 10))
		return 1;
	if (st == 1 || st == 2 || st == 4 || st == 11)
		return acer;
	return st == 3 ? dell : st == 5 ? other : 0;
}
static void iconItems(int more) {
	if (!gSIcon)
		return;
	gIconMore = more;
	gIconN = 0;
	m0(gSIcon, "removeAllItems");
	for (int i = 0; i < ICON_ALL; i++) {
		if (!more && !iconShort(i))
			continue;
		setStr(gSIcon, "addItemWithTitle:", gIconName[i]);
		if (mGetLong(gSIcon, "numberOfItems") != gIconN + 1)   /* a repeated title: the menu keeps both */
			return;
		gIconVis[gIconN++] = i;
	}
	if (!more)
		setStr(gSIcon, "addItemWithTitle:", "Other\xE2\x80\xA6");
}
static void iconShow(void) {
	int st = mon_pref_get_int("MenuIcon", 0, ICON_ALL - 1, 0);
	if (!iconShort(st) && !gIconMore)
		iconItems(1);
	for (int k = 0; k < gIconN; k++)
		if (gIconVis[k] == st)
			mLong(gSIcon, "selectItemAtIndex:", k);
}
static void iconPick(id self, SEL _cmd, id sender) {
	int k = (int)mGetLong(sender, "indexOfSelectedItem");
	if (!gIconMore && k == gIconN) {               /* Other...: the long list, opened again */
		iconItems(1);
		iconShow();
		m1(sender, "performClick:", sender);
		return;
	}
	if (k < 0 || k >= gIconN)
		return;
	int i = gIconVis[k];
	mon_pref_set_int("MenuIcon", i);
	static const char *what[ICON_BASE] = {"Automatic: follows this machine.",   /* shots7f P45: one line each */
		"The Acer key\xE2\x80\x99s e.", "The Acer key\xE2\x80\x99s e, lit blue.", "The D in a ring.", "The e in the system font.",
		"The maker\xE2\x80\x99s first letter in a ring.", "A cog.", "A spanner.", "Three dots.", "A chevron.", "An x86 chip.",
		"The Acer e in a circle."};
	char t[240], w[80];
	if (i >= ICON_BASE)
		snprintf(w, sizeof(w), "The Acer e, cut %c, %s.", "ABCDEFGHJ"[(i - ICON_BASE) / 2], (i - ICON_BASE) % 2 ? "in a circle" : "plain");
	snprintf(t, sizeof(t), "Menu bar icon: %s The menu bar app changes it within 5 seconds.", i >= ICON_BASE ? w : what[i]);
	note(DBG ? t : "Menu bar icon changed.");      /* r1: which icon and the app's timing are Debug View's */
}

static void osdToggle(id self, SEL _cmd, id sender) {
	int on = mGetLong(sender, "state") != 0;
	mon_pref_set_int("ShowOSD", on);
	for (int k = 0; k < 3; k++)                    /* ui7j: Input > Keyboard and the Menu Bar sheet show the same */
		if (gOsdChk[k] && gOsdChk[k] != sender)
			mLong(gOsdChk[k], "setState:", on);
	note(on ? "Brightness, wireless, power and launch-key changes now show on screen."
			: "On-screen display off (the keys themselves still work).");
}

/* open a file / app (CFStrings released at once: GC-safe) */
static int openWith(const char *path, const char *app) {
	CFStringRef p = CFStringCreateWithCString(0, path, kCFStringEncodingUTF8);
	CFStringRef a = app ? CFStringCreateWithCString(0, app, kCFStringEncodingUTF8) : 0;
	id ws = m0(C("NSWorkspace"), "sharedWorkspace");
	BOOL ok = 0;
	if (p && (!app || a))
		ok = app ? ((BOOL (*)(id, SEL, id, id))objc_msgSend)(ws, S("openFile:withApplication:"), (id)p, (id)a)
				 : ((BOOL (*)(id, SEL, id))objc_msgSend)(ws, S("launchApplication:"), (id)p);
	if (p) CFRelease(p);
	if (a) CFRelease(a);
	return ok;
}

/* 2.7 (from the XPS pane 2.8.4): System Information and Software Update have moved around between releases; both go
   by what this Mac's OS X has. An app is found by its bundle id (Launch Services, 10.6+), else by its path, and opened
   as a file URL (NSWorkspace openURL:, every release); 10.5 and earlier: launchApplication:. */
static int openUrlStr(const char *u) {
	CFStringRef s = CFStringCreateWithCString(0, u, kCFStringEncodingUTF8);
	id url = s ? m1(C("NSURL"), "URLWithString:", (id)s) : 0;
	BOOL ok = url ? ((BOOL (*)(id, SEL, id))objc_msgSend)(m0(C("NSWorkspace"), "sharedWorkspace"), S("openURL:"), url) : 0;
	if (s) CFRelease(s);
	return ok;
}
static int openAppPath(const char *path) {           /* a .app (or a .prefPane) as a file URL */
	if (access(path, 0) != 0)
		return 0;
	CFStringRef s = CFStringCreateWithCString(0, path, kCFStringEncodingUTF8);
	id url = s ? m1(C("NSURL"), "fileURLWithPath:", (id)s) : 0;
	BOOL ok = url ? ((BOOL (*)(id, SEL, id))objc_msgSend)(m0(C("NSWorkspace"), "sharedWorkspace"), S("openURL:"), url) : 0;
	if (s) CFRelease(s);
	return ok;
}
static int openAppId(const char *bid) {               /* 10.6+: where Launch Services knows the app to be */
	id ws = m0(C("NSWorkspace"), "sharedWorkspace");
	if (!responds(ws, "URLForApplicationWithBundleIdentifier:"))
		return 0;
	CFStringRef s = CFStringCreateWithCString(0, bid, kCFStringEncodingUTF8);
	id url = s ? m1(ws, "URLForApplicationWithBundleIdentifier:", (id)s) : 0;
	BOOL ok = url ? ((BOOL (*)(id, SEL, id))objc_msgSend)(ws, S("openURL:"), url) : 0;
	if (s) CFRelease(s);
	return ok;
}
static void osVer(int *maj, int *min) {               /* "10.6.8" -> 10, 6 */
	*maj = *min = 0;
	sscanf(gSys.os_ver, "%d.%d", maj, min);
}

/* xpsopen7f: the XPS 15 9550 keeps its own pane (XPSSMC): fans, Thunderbolt, SD card, display fixes, BIOS keys */
static char gXpsPane[1100];                         /* ~/Library first (install-xps-extras puts it there), then /Library */
static int xpsFind(void) {
	const char *h = getenv("HOME");
	if (h && h[0]) {
		snprintf(gXpsPane, sizeof(gXpsPane), "%s/Library/PreferencePanes/XPSSMC.prefPane", h);
		if (access(gXpsPane, 0) == 0)
			return 1;
	}
	snprintf(gXpsPane, sizeof(gXpsPane), "/Library/PreferencePanes/XPSSMC.prefPane");
	return access(gXpsPane, 0) == 0;
}
static int xpsHere(void) {
	static int k = -1;
	if (pvM())
		return 0;
	if (k < 0) {
		io_object_t x = IOServiceGetMatchingService(0, (CFDictionaryRef)IOServiceMatching("XPSSMC"));
		k = x && xpsFind();
		if (x)
			IOObjectRelease(x);
	}
	return k;
}
static void xpsOpen(id self, SEL _cmd, id sender) { (void)self; (void)_cmd; (void)sender; if (xpsFind()) openAppPath(gXpsPane); }
static CGFloat xpsRow(id v, CGFloat x, CGFloat y) {
	if (!xpsHere())
		return y;
	id b = button(v, R(x - 8, y + 2, COL_W + 16, 24), "XPS Fans, Thunderbolt & More\xE2\x80\xA6", "xpsOpen:", 0);
	setStr(b, "setToolTip:", DBG ? "Opens this laptop\xE2\x80\x99s own settings pane (XPSSMC): fan modes, Thunderbolt and USB-C, the SD card "
		"reader, display fixes and the keyboard." : "Opens this laptop\xE2\x80\x99s own settings: fans, Thunderbolt, the SD card reader, "
		"display fixes and the keyboard.");
	return y + 28;
}

static void sysInfo(id self, SEL _cmd, id sender) {
	/* the full report, as About This Mac > More Info (10.4 - 10.6) / System Report (10.7+) opens it; the bundle id
	   com.apple.SystemProfiler is System Profiler (to 10.6) and System Information (10.7 on) */
	static const char *paths[] = {"/System/Applications/Utilities/System Information.app",     /* 10.15 and later */
	                              "/Applications/Utilities/System Information.app",            /* 10.7 - 10.14 */
	                              "/Applications/Utilities/System Profiler.app"};              /* 10.6 and earlier */
	int ok = openAppId("com.apple.SystemProfiler");
	for (int i = 0; !ok && i < 3; i++)
		ok = openAppPath(paths[i]);
	if (!ok)
		ok = openWith("/Applications/Utilities/System Profiler.app", 0);
	done(ok ? "System Report opened." : "System Report could not be opened.");
}

static int optClick(void);
static int termRun(const char *sh);
static const char *termWhy(const char *plain);
static int safePath(const char *p);
/* simple7d (owner, 10 Dec): Option-click on Software Update runs the Extras' old-macOS updater in Terminal, as Collect
   Logs' Terminal mode runs its collectors (one bash line through termRun; the script asks for the password itself) */
#define UPDATE_OLD "/Library/Application Support/Acer5920G/EFI-Installer/Extras/update-old-macos.command"
/* swupdate7e (owner, 10 Dec): the window app comes first; Terminal is the fall-back (and the app's own Run in Terminal) */
#define UPDATE_APP_DIR "/Library/Application Support/Acer5920G/EFI-Installer/"
static int openWindowApp(const char *app, const char *exe, int maj, int min);
static const char *appPath(const char *support, const char *name);
static id gSwuSelf;                                   /* the pane, for its bundled copy */
static int swUpdateApp(void) {                        /* swufix7f: the way Collect Logs is opened */
	int maj, min;
	char p[1200];
	osVer(&maj, &min);
	if (openWindowApp(appPath(UPDATE_APP_DIR "Legacy Software Update.app", "Legacy Software Update.app"),
			"LegacySoftwareUpdate", maj, min))
		return 1;
	id rp = gSwuSelf ? m0(m0(gSwuSelf, "bundle"), "resourcePath") : 0;
	if (!rp || !CFStringGetCString((CFStringRef)rp, p, sizeof(p) - 40, kCFStringEncodingUTF8))
		return 0;
	snprintf(p + strlen(p), sizeof(p) - strlen(p), "/Legacy Software Update.app");
	return openWindowApp(p, "LegacySoftwareUpdate", maj, min);
}
static void swUpdateTerm(void) {
	char m[240];
	if (swUpdateApp()) {
		done("The updater for older macOS opened in its own window.");
		return;
	}
	if (access(UPDATE_OLD, 0) != 0) {
		snprintf(m, sizeof(m), "The updater for older macOS is not on %s yet (install the Extras from the new EFI download).",
			thisName(1));
		done(m);
		return;
	}
	if (!safePath(UPDATE_OLD) || !termRun("clear; exec /bin/bash \"" UPDATE_OLD "\"")) {
		done(termWhy("Terminal could not be opened for the updater."));
		return;
	}
	done("The updater for older macOS runs in Terminal. It asks for your password and what to install.");
}
/* simple7d: a plain click opens what this release updates itself with (real Macs and hackintoshes alike):
   10.4 - 10.7  /System/Library/CoreServices/Software Update.app (Apple menu > Software Update...; its own pane is the
                fallback). 10.6 and 10.7 still have it there; the App Store took updates over in 10.8.
   10.8 - 10.13 the App Store's Updates page, macappstore://showUpdatesPage (else App Store.app).
   10.14 - 12   System Preferences > Software Update, x-apple.systempreferences:com.apple.preferences.softwareupdate
                (else SoftwareUpdate.prefPane as a file).
   13 and later System Settings > General > Software Update, x-apple.systempreferences:
                com.apple.Software-Update-Settings.extension (else the older id, else the .prefPane).
   Sources: newapps/SIMPLE7D-NOTES.md. */
static void swUpdate(id self, SEL _cmd, id sender) {
	int maj, min, ok = 0;
	const char *where = "Software Update";
	gSwuSelf = self;
	if (optClick()) {
		swUpdateTerm();
		return;
	}
	osVer(&maj, &min);
	if (maj >= 13) {                                  /* 13 and later: System Settings > General > Software Update */
		ok = openUrlStr("x-apple.systempreferences:com.apple.Software-Update-Settings.extension") ||
		     openUrlStr("x-apple.systempreferences:com.apple.preferences.softwareupdate") ||
		     openAppPath("/System/Library/PreferencePanes/SoftwareUpdate.prefPane");
		where = "System Settings > General > Software Update";
	} else if (maj >= 11 || (maj == 10 && min >= 14)) {   /* 10.14 - 12: System Preferences > Software Update */
		ok = openUrlStr("x-apple.systempreferences:com.apple.preferences.softwareupdate") ||
		     openAppPath("/System/Library/PreferencePanes/SoftwareUpdate.prefPane");
		where = "System Preferences > Software Update";
	} else if (maj == 10 && min >= 8) {               /* 10.8 - 10.13: the App Store's Updates tab */
		ok = openUrlStr("macappstore://showUpdatesPage") || openAppPath("/Applications/App Store.app");
		where = "App Store > Updates";
	} else {                                          /* 10.4 - 10.7: the Software Update app */
		ok = openAppPath("/System/Library/CoreServices/Software Update.app") ||
		     openWith("/System/Library/CoreServices/Software Update.app", 0) ||
		     openAppPath("/System/Library/PreferencePanes/SoftwareUpdate.prefPane");
	}
	char b[200];
	if (!ok)
		snprintf(b, sizeof(b), "%s could not be opened.", where);
	else if (maj == 10 && min <= 7)                   /* Apple no longer serves updates to these */
		snprintf(b, sizeof(b), "%s opened. Apple no longer offers updates for this version, so it may find nothing.", where);
	else
		snprintf(b, sizeof(b), "%s opened.", where);
	done(b);
}

/* 2.9.2 (owner: the apps also run from /Applications): the copy install-all-extras made, else /Applications, else the
   user's Applications folder */
static const char *appPath(const char *support, const char *name) {
	static char b[2][1100];
	static int k;
	char *o = b[k++ & 1];
	const char *home = getenv("HOME");
	if (access(support, 0) == 0)
		return support;
	snprintf(o, 1100, "/Applications/%s", name);
	if (access(o, 0) == 0)
		return o;
	snprintf(o, 1100, "%s/Applications/%s", home ? home : "", name);
	return access(o, 0) == 0 ? o : support;
}

/* 3.2.1 (27 Nov, on request): Install Acer EFI.app and USB Installer Maker.app are universal (x86_64 + arm64). On
   10.11 Launch Services handed launchd an architecture list without x86_64 ("spawn_via_launchd() failed, errno=86",
   "Program specified by service does not contain one of the requested architectures"), so launchApplication: failed and
   the pane fell back to the Terminal script. 10.9 opens the same apps. On 10.6+ (Intel) the pane now asks for the Intel
   part by name (launchApplicationAtURL:options:configuration:error: with NSWorkspaceLaunchConfigurationArchitecture =
   x86_64), then tries the old call, then starts the app's executable itself (the kernel picks the x86_64 part; the app
   still gets its window and Dock icon). Only when all three fail does the Terminal script open.
   3.3.1: the real cause was found on 27 Nov (round 1529e): our own fat-file writer (l32/mkfat.py) listed the x86_64 part
   with a masked CPU subtype (3 instead of 0x80000003), and the kernel from 10.11 on refuses a fat file whose table and
   part disagree (EBADARCH, errno 86) - arm64 had nothing to do with it. The apps are fixed; the three steps stay as a
   safety net for copies made before the fix. */
extern void *dlsym(void *handle, const char *symbol);
extern int system(const char *command);
extern char *strchr(const char *s, int c);
static int launchIntel(const char *app) {
	id *key = (id *)dlsym((void *)-2, "NSWorkspaceLaunchConfigurationArchitecture");    /* RTLD_DEFAULT; AppKit 10.6+ */
	if (!key || !*key)
		return 0;
	CFStringRef s = CFStringCreateWithCString(0, app, kCFStringEncodingUTF8);
	id url = s ? m1(C("NSURL"), "fileURLWithPath:", (id)s) : 0;
	id num = ((id (*)(id, SEL, int))objc_msgSend)(C("NSNumber"), S("numberWithInt:"), 0x01000007);    /* CPU_TYPE_X86_64 */
	id cfg = num ? m2(C("NSDictionary"), "dictionaryWithObject:forKey:", num, *key) : 0;
	id err = 0, r = 0;
	if (url && cfg)
		r = ((id (*)(id, SEL, id, unsigned long, id, id *))objc_msgSend)(m0(C("NSWorkspace"), "sharedWorkspace"),
			S("launchApplicationAtURL:options:configuration:error:"), url, 0UL, cfg, &err);   /* sel-ok: reached only when dlsym found NSWorkspaceLaunchConfigurationArchitecture, the 10.6 AppKit constant this 10.6 method takes */
	if (s) CFRelease(s);
	return r != 0;
}
static int startDirect(const char *app, const char *exe, int arch32) {   /* 0 = it was not running 1 s after the start */
	char cmd[1400];
	if (strchr(app, '\'') || strlen(app) > 1100)
		return 0;
	/* 3.2.3: on 10.5 the kernel starts a fat app's x86_64 part on a 64-bit CPU, and that part needs 10.6: arch -i386 */
	snprintf(cmd, sizeof(cmd), "%s'%s/Contents/MacOS/%s' </dev/null >/dev/null 2>&1 & p=$!; sleep 1; kill -0 $p 2>/dev/null",
		arch32 ? "/usr/bin/arch -i386 " : "", app, exe);
	return system(cmd) == 0;
}
/* 3.2.3 (27 Nov, on request): the window apps are Intel (i386 for 10.4 / 10.5 + x86_64 for 10.6 - 26) and their arm64 copies sit in
   "Apple Silicon/" next to them. On Apple silicon (this pane then runs under Rosetta) the arm64 copy opens when it is
   there. */
static int appleSilicon(void) {
	int v = 0;
	size_t n = sizeof(v);
	return sysctlbyname("hw.optional.arm64", &v, &n, 0, 0) == 0 && v == 1;
}
static const char *siliconCopy(const char *app) {
	static char b[1200];
	const char *s = strrchr(app, '/');
	if (!s || strlen(app) > 1100)
		return 0;
	snprintf(b, sizeof(b), "%.*s/Apple Silicon%s", (int)(s - app), app, s);
	return access(b, 0) == 0 ? b : 0;
}
static int gStartedDirect;
static int openWindowApp(const char *app, const char *exe, int maj, int min) {
	gStartedDirect = 0;
	if (access(app, 0) != 0)
		return 0;
	if (maj > 10) {                                   /* 11+: the arm64 copy on Apple silicon, else the Intel app */
		const char *a = appleSilicon() ? siliconCopy(app) : 0;
		if (a && (openAppPath(a) || openWith(a, 0)))
			return 1;
		return openAppPath(app) || openWith(app, 0);
	}
	if (min >= 6) {                                   /* 10.6 - 10.15: ask for the x86_64 part by name */
		if (launchIntel(app) || openWith(app, 0))
			return 1;
	} else if (openAppPath(app) || openWith(app, 0))  /* 10.4 / 10.5: Launch Services picks i386 (Info.plist) */
		return 1;
	if (startDirect(app, exe, maj == 10 && min == 5)) {
		gStartedDirect = 1;
		return 1;
	}
	return 0;
}
/* alt7e: the Option-click on Install EFI, for Install Acer EFI: OpenOtherSetup = now (CFAbsoluteTime, s) in its settings
   (org.acer5920g.installer), read when it becomes active and honoured for 2 minutes; 0 = a plain click (clears it).
   A setting works whichever way the app is opened (Launch Services, the Intel part by name, or started directly). */
static void ieAskOther(int on) {
	CFStringRef k = CFStringCreateWithCString(0, "OpenOtherSetup", kCFStringEncodingUTF8);
	CFStringRef app = CFStringCreateWithCString(0, "org.acer5920g.installer", kCFStringEncodingUTF8);
	long long v = on ? (long long)CFAbsoluteTimeGetCurrent() : 0;
	CFNumberRef n = CFNumberCreate(0, kCFNumberSInt64Type, &v);
	if (k && app && n) {
		CFPreferencesSetAppValue(k, n, app);
		CFPreferencesAppSynchronize(app);
	}
	if (n) CFRelease(n);
	if (k) CFRelease(k);
	if (app) CFRelease(app);
}
/* ui7m-c2: Extra Apps & Tools... (OpenExtraApps, read by Install Acer EFI as OpenOtherSetup is) */
static void xaAsk(int on) {
	CFStringRef k = CFStringCreateWithCString(0, "OpenExtraApps", kCFStringEncodingUTF8);
	CFStringRef app = CFStringCreateWithCString(0, "org.acer5920g.installer", kCFStringEncodingUTF8);
	long long v = on ? (long long)CFAbsoluteTimeGetCurrent() : 0;
	CFNumberRef n = CFNumberCreate(0, kCFNumberSInt64Type, &v);
	if (k && app && n) {
		CFPreferencesSetAppValue(k, n, app);
		CFPreferencesAppSynchronize(app);
	}
	if (n) CFRelease(n);
	if (k) CFRelease(k);
	if (app) CFRelease(app);
}
/* c24: root patches: Set Up… (OpenPatches, the same way) */
static void lpAskInst(int on) {
	CFStringRef k = CFStringCreateWithCString(0, "OpenPatches", kCFStringEncodingUTF8);
	CFStringRef app = CFStringCreateWithCString(0, "org.acer5920g.installer", kCFStringEncodingUTF8);
	long long v = on ? (long long)CFAbsoluteTimeGetCurrent() : 0;
	CFNumberRef n = CFNumberCreate(0, kCFNumberSInt64Type, &v);
	if (k && app && n) {
		CFPreferencesSetAppValue(k, n, app);
		CFPreferencesAppSynchronize(app);
	}
	if (n) CFRelease(n);
	if (k) CFRelease(k);
	if (app) CFRelease(app);
}
static int fxWanted(void);                     /* c19: pane_fix.inc */
static int lpGoWanted(void);                   /* c24: pane_lp.inc */
static id gLpGoBtn;
static void xApps(id self, SEL _cmd, id sender) {
	int maj = 0, min = 0;
	osVer(&maj, &min);
	ieAskOther(0);
	xaAsk(1);
	if (openWindowApp(appPath(EFI_APP, "Install Acer EFI.app"), "InstallAcerEFI", maj, min)) {
		done("Install Acer EFI opened at Extra Apps & Tools\xE2\x80\xA6");
		return;
	}
	xaAsk(0);
	char m[240];
	snprintf(m, sizeof(m), "Install Acer EFI is not on %s yet: open it from the EFI download, then click Extra Apps & Tools\xE2\x80\xA6",
		thisName(1));
	done(m);
}
static void installEfi(id self, SEL _cmd, id sender) {
	/* 2.7: the window installer (Install Acer EFI.app) when install-all-extras put it there, else the Terminal one;
	   3.2.3: on every release (2.8 - 3.2.2: 10.6+ only, 10.4 / 10.5 always got the Terminal installer) */
	int maj = 0, min = 0;
	osVer(&maj, &min);
	const char *ea = appPath(EFI_APP, "Install Acer EFI.app");
	int opt = optClick();                          /* alt7e: Option-click: straight to Other Setup\xE2\x80\xA6 */
	ieAskOther(opt);
	if (openWindowApp(ea, "InstallAcerEFI", maj, min)) {
		done(gStartedDirect && DBG ? "Install Acer EFI opened (started directly: Launch Services on this OS X could not pick the Intel "
			"part of the app). Nothing is written before you confirm." : opt ? "Install Acer EFI opened at Other Setup\xE2\x80\xA6 (nothing is "
			"written before you confirm)." : "Install Acer EFI opened (nothing is written before you confirm).");
		return;
	}
	if (opt)                                       /* alt7e: the Terminal installer has no Other Setup list */
		ieAskOther(0);
	if (access(EFI_INSTALLER, 0) != 0) {
		char m[220];
		snprintf(m, sizeof(m), "Install Acer EFI isn\xE2\x80\x99t on %s yet. Open it from the EFI download.", thisName(1));
		done(m);
		return;
	}
	if (!openWith(EFI_INSTALLER, "Terminal"))
		done("Terminal could not be opened.");
	else
		done("The EFI installer runs in Terminal. Nothing is written before you confirm.");
}

static void usbMaker(id self, SEL _cmd, id sender) {
	/* 1.8: the window app when install-all-extras put it there, else the Terminal script (3.2.3: every release) */
	int maj = 0, min = 0;
	osVer(&maj, &min);
	const char *ua = appPath(USB_APP, "USB Installer Maker.app");
	if (openWindowApp(ua, "USBInstallerMaker", maj, min)) {
		done(gStartedDirect && DBG ? "USB Installer Maker opened (started directly: Launch Services on this OS X could not pick the "
			"Intel part of the app)." : "USB Installer Maker opened.");
		return;
	}
	if (access(USB_MAKER, 0) != 0) {
		char m[220];
		snprintf(m, sizeof(m), "USB Installer Maker isn\xE2\x80\x99t on %s yet. Open Install Acer EFI from the EFI download to add it.",
			thisName(1));
		done(m);
		return;
	}
	if (!openWith(USB_MAKER, "Terminal"))
		done("Terminal could not be opened.");
	else
		done("USB Installer Maker runs in Terminal. Nothing is erased before you confirm.");
}

/* ---- 7b (on request): Option-click runs a text menu in Terminal. The script goes to Terminal as one "/bin/bash -c '...'" line
   (do script; nothing written to disk), so it holds no single quote; the AppleScript string escapes \ and ". */
static int optClick(void) {                        /* the click's event, or (10.6+) the keyboard's state now */
	id e = m0(m0(C("NSApplication"), "sharedApplication"), "currentEvent"), E = C("NSEvent");
	return (e && (mGetLong(e, "modifierFlags") & (1L << 19)) != 0) ||   /* NSAlternateKeyMask */
		(responds(E, "modifierFlags") && (mGetLong(E, "modifierFlags") & (1L << 19)) != 0);
}
static void optReset(void);
/* as7g: a Privacy & Security page. macOS 27 (Darwin 26): System Settings' own extension URL (on 27.3 the old link only
   reaches the top of Privacy & Security); 10.14 - 26: the com.apple.preference.security form, which 13 - 26 still open */
static int privacyOpen(const char *anchor) {
	char u[160];
	if (liveDarwin() >= 26) {
		snprintf(u, sizeof(u), "x-apple.systempreferences:com.apple.settings.PrivacySecurity.extension?%s", anchor);
		if (openUrlStr(u))
			return 1;
	}
	snprintf(u, sizeof(u), "x-apple.systempreferences:com.apple.preference.security?%s", anchor);
	return openUrlStr(u);
}
static int gTermDenied;
static int termRun(const char *sh) {
	static char src[12000];
	size_t o = (size_t)snprintf(src, sizeof(src), "tell application \"Terminal\"\nactivate\ndo script \"/bin/bash -c '");
	for (const char *p = sh; *p; p++) {
		if (*p == '\'' || o + 64 >= sizeof(src))
			return 0;
		if (*p == '"' || *p == '\\')
			src[o++] = '\\';
		src[o++] = *p;
	}
	snprintf(src + o, sizeof(src) - o, "'\"\nend tell");
	CFStringRef s = CFStringCreateWithCString(0, src, kCFStringEncodingUTF8);
	if (!s)
		return 0;
	id as = m1(m0(C("NSAppleScript"), "alloc"), "initWithSource:", (id)s);
	CFRelease(s);
	id err = 0;
	id r = as ? ((id (*)(id, SEL, id *))objc_msgSend)(as, S("executeAndReturnError:"), &err) : 0;
	if (as)
		m0(as, "release");
	if (r)                                         /* Terminal is in front: Option is let go there, unseen here */
		optReset();
	gTermDenied = 0;                               /* perm7f: Automation consent refused or not given (10.14+) */
	if (!r && err && liveDarwin() >= 18) {
		CFStringRef k = CFStringCreateWithCString(0, "NSAppleScriptErrorNumber", kCFStringEncodingUTF8);
		id n = k ? m1(err, "objectForKey:", (id)k) : 0;
		if (k) CFRelease(k);
		long e = n ? mGetLong(n, "longValue") : 0;
		if (e == -1743 || e == -1744) {
			gTermDenied = 1;
			privacyOpen("Privacy_Automation");     /* as7g: the right link on macOS 27 too */
		}
	}
	return r != 0;
}
static const char *termWhy(const char *plain) {   /* perm7f */
	return gTermDenied ? (liveDarwin() >= 22 ? "Allow Terminal under System Settings > Privacy & Security > Automation, then try again." :
		"Allow Terminal under System Preferences > Security & Privacy > Automation, then try again.") : plain;
}
static int safePath(const char *p) {               /* fits inside "..." in the bash line */
	for (; *p; p++)
		if (*p == '\'' || *p == '"' || *p == '$' || *p == '`' || *p == '\\' || *p == '\n' || *p == '!')
			return 0;
	return 1;
}

/* 26 Nov (#11, on request, All at the top and the default): LogKind picks which collector the
   Collect Logs button runs. The installed copy first (install-all-extras keeps it current), then the one inside the
   pane; a kind whose script is not on this laptop yet falls back to All. */
/* 3.3.2 (on request): Media keys test, a guided run in Terminal
   that has each touch key and each scroll-button direction pressed in turn; the trackpad logs every touch of it. */
/* 3.3.8 (on request): Trackpad test,
   a guided run that records the trackpad's settings and what System Preferences sent it, before and after the sliders
   are moved, plus a minute of touches */
static const char *kLogKind[6] = {"All logs", "Boot logs", "Performance", "Wi-Fi & Bluetooth", "Media keys test",
	"Trackpad test"};
static const char *kLogScript[6] = {"collect-all-logs", "collect-boot-logs", "collect-perf", "collect-radio-diag",
	"collect-mediakeys-test", "collect-trackpad-test"};
static const char *kLogSays[6] = {"performance report (5 to 10 minutes), then the boot logs",
	"the boot logs (kernel, OpenCore, kexts)", "the performance report (5 to 10 minutes)",
	"the Wi-Fi and Bluetooth state (radios, switches, pairing)",
	"a guided test of the lit media keys and the scroll button (about a minute; it says what to touch)",
	"a guided trackpad test (about two minutes; it says which settings to change and what to do)"};

#define LOG_INST "/Library/Application Support/Acer5920G/EFI-Installer/"
static int logInst(int k, char *p, size_t pn) {   /* the installed collector; c7d: All Logs only with the two it runs */
	snprintf(p, pn, LOG_INST "%s.command", kLogScript[k]);
	return access(p, 0) == 0 && (k || (access(LOG_INST "collect-perf.command", 0) == 0 &&
		access(LOG_INST "collect-boot-logs.command", 0) == 0));
}
static int collectorPath(id self, int k, char *p, size_t pn) {   /* 7b: the installed copy, else the pane's */
	if (logInst(k, p, pn))
		return 1;
	CFStringRef n = CFStringCreateWithCString(0, kLogScript[k], kCFStringEncodingUTF8);
	CFStringRef t = CFStringCreateWithCString(0, "command", kCFStringEncodingUTF8);
	id path = (n && t) ? m2(m0(self, "bundle"), "pathForResource:ofType:", (id)n, (id)t) : 0;
	if (n) CFRelease(n);
	if (t) CFRelease(t);
	return path && CFStringGetCString((CFStringRef)path, p, (CFIndex)pn, kCFStringEncodingUTF8);
}
static int runCollector(id self, int k) {
	char p[1024];
	if (logInst(k, p, sizeof(p)) && openWith(p, "Terminal"))
		return 1;
	CFStringRef n = CFStringCreateWithCString(0, kLogScript[k], kCFStringEncodingUTF8);
	CFStringRef t = CFStringCreateWithCString(0, "command", kCFStringEncodingUTF8);
	id path = (n && t) ? m2(m0(self, "bundle"), "pathForResource:ofType:", (id)n, (id)t) : 0;
	if (n) CFRelease(n);
	if (t) CFRelease(t);
	return path && CFStringGetCString((CFStringRef)path, p, sizeof(p), kCFStringEncodingUTF8) && openWith(p, "Terminal");
}

static void logKindPick(id self, SEL _cmd, id sender) {
	int i = (int)mGetLong(sender, "indexOfSelectedItem");   /* sel-ok: logKindPick: is registered but no control is wired to it; a future one must be a pop-up */
	if (i < 0 || i > 5)
		return;
	mon_pref_set_int("LogKind", i);
	char t[200];
	snprintf(t, sizeof(t), "Collect Logs gathers %s.", kLogSays[i]);
	note(t);
}

/* 9 Dec 2026 (on request): Collect Logs.app. The kind goes into the app's preferences first (it reads them when it opens, and again when
   it comes to the front if it was open already); then the installed app, opened as the two installer apps are; then a
   copy inside this pane's Resources (when a build bundles one); then the collector in Terminal, as before. */
static int logsKind(void) {                        /* 7b: the kind the app last had (it keeps its own choice) */
	int k = 0;
	CFStringRef key = CFStringCreateWithCString(0, "Kind", kCFStringEncodingUTF8);
	CFStringRef dom = CFStringCreateWithCString(0, LOGS_PREFS, kCFStringEncodingUTF8);
	if (key && dom)
		CFPreferencesAppSynchronize(dom);
	CFTypeRef v = key && dom ? CFPreferencesCopyAppValue(key, dom) : 0;
	if (v && CFGetTypeID(v) == CFNumberGetTypeID())
		CFNumberGetValue((CFNumberRef)v, kCFNumberSInt32Type, &k);
	if (v) CFRelease(v);
	if (key) CFRelease(key);
	if (dom) CFRelease(dom);
	return k >= 0 && k <= 5 ? k : 0;
}
static int logsApp(id self, int maj, int min) {
	if (openWindowApp(appPath(LOGS_APP, "Collect Logs.app"), "CollectLogs", maj, min))   /* + /Applications, ~/Applications */
		return 1;
	char p[1200];
	id rp = m0(m0(self, "bundle"), "resourcePath");
	if (!rp || !CFStringGetCString((CFStringRef)rp, p, sizeof(p) - 20, kCFStringEncodingUTF8))
		return 0;
	snprintf(p + strlen(p), sizeof(p) - strlen(p), "/Collect Logs.app");
	return openWindowApp(p, "CollectLogs", maj, min);
}

/* 7b: Option-click: the kinds as a numbered menu in Terminal, then the chosen collector, as the user (as before) */
static const char *resIn(void) { return liveDarwin() < 9 ? "Shared" : "Downloads"; }   /* 10.4 has no Downloads folder */
static void collectTerm(id self) {
	static char sh[8000];
	char p[1024];
	size_t o = (size_t)snprintf(sh, sizeof(sh), "clear; echo \"Collect Logs: what to gather (results go to %s).\"; "
		"PS3=\"Number (Ctrl-C quits): \"; f=; select k in", resIn());
	int n = 0;
	char cs[6][1100];
	for (int k = 0; k < 6; k++)
		if (collectorPath(self, k, p, sizeof(p)) && safePath(p)) {
			snprintf(cs[n], sizeof(cs[n]), "%s", p);
			n++;
			char wb[64];                           /* airport7d: Terminal runs on the live system */
			o += (size_t)snprintf(sh + o, sizeof(sh) - o, " \"%s\"", mon_wifi_text(kLogKind[k], wb, sizeof(wb), liveDarwin()));
		}
	if (!n) {
		done("The log collector could not be started.");
		return;
	}
	o += (size_t)snprintf(sh + o, sizeof(sh) - o, "; do case $REPLY in");
	for (int i = 0; i < n; i++)
		o += (size_t)snprintf(sh + o, sizeof(sh) - o, " %d) f=\"%s\";;", i + 1, cs[i]);
	o += (size_t)snprintf(sh + o, sizeof(sh) - o, " *) continue;; esac; break; done; [ -n \"$f\" ] && exec /bin/bash \"$f\"");
	if (o >= sizeof(sh) || !termRun(sh)) {
		done(termWhy("Terminal could not be opened for Collect Logs."));
		return;
	}
	done(liveDarwin() < 9 ? "Collect Logs in Terminal: type the number of what to gather. Results go to Shared." :
		"Collect Logs in Terminal: type the number of what to gather. Results go to Downloads.");
}
static int logsUp(void) {                          /* ui7m-b: a CollectLogs process within about 3 s of the open */
	return system("for i in 1 2 3 4; do /bin/ps -axco command 2>/dev/null | /usr/bin/grep -qx CollectLogs && exit 0; "
		"[ $i = 4 ] || sleep 1; done; exit 1") == 0;
}
static void collectLogs(id self, SEL _cmd, id sender) {
	int k = 0, blocked = 0;
	char m[240];
	if (optClick()) {
		collectTerm(self);
		return;
	}
	{
		int maj = 0, min = 0;
		osVer(&maj, &min);
		if (logsKind() == 4)                       /* 3.3.3: the trackpad logs the next touches (tp30 and later) for the */
			mon_set_tp_log(200);                   /* guided media-key test (7b: the kind the app has picked) */
		if (logsApp(self, maj, min) && !(blocked = !logsUp())) {
			snprintf(m, sizeof(m), gStartedDirect && DBG ? "Collect Logs opened (started directly: Launch Services on this OS X "
				"could not pick the Intel part of the app). Choose what to gather and click Collect in its window." :
				"Collect Logs opened. Choose what to gather and click Collect in its window.");
			done(m);
			return;
		}
	}
	if (runCollector(self, k)) {
		if (blocked && !DBG)                       /* r1: why macOS may have blocked it is Debug View's */
			snprintf(m, sizeof(m), "Collect Logs could not open, so Terminal is collecting instead. Results go to %s.", resIn());
		else
			snprintf(m, sizeof(m), blocked ? "Collect Logs did not start (macOS may have blocked it: not signed yet, or still marked as "
				"downloaded), so Terminal collects: %s. Results go to %s." : "Collecting in Terminal: %s. Results go to "
				"%s.", kLogSays[k], resIn());
	} else if (k && runCollector(self, 0))
		snprintf(m, sizeof(m), "%s is not on %s yet (install the Extras from the new EFI download), so Terminal collects everything. "
			"Results go to %s.", kLogKind[k], thisName(1), resIn());
	else
		snprintf(m, sizeof(m), "The log collector could not be started.");
	done(m);
}

/* ---- 3.4.5 (on request): System > Tools > Mount EFI,
   with a pop-up beside it (like Collect Logs' kind pop-up) that lists the EFI partitions, the startup disk's first and
   picked. One script (kEfiSh, below) does the disk work with the tools every release has, 10.4 - 26: "diskutil list" text
   output (GPT EFI partitions, type C12A7328-..., which diskutil names "EFI"; and the installer's MBR rule, FAT32: OpenDuet's
   EFI on an MBR disk), the startup disk from "mount" (an APFS container or a CoreStorage volume traced to its physical
   disk), "diskutil mount" as root (current macOS lets only root mount an EFI partition), else mount_msdos with the user's
   uid / gid. The list runs as the user (no password); mounting runs through "do shell script ... with administrator
   privileges", as the installer does, never Terminal. The button reads Unmount EFI while the picked partition is mounted,
   by this pane or anything else: looked up (one getfsstat) when the pane, the System tab or another pick is shown, and at
   every click. No timer, no thread, nothing left running. */
static const char kEfiSh[] =
	"PATH=/usr/sbin:/usr/bin:/bin:/sbin; export PATH\n"
	"mp() { mount | sed -n \"s|^/dev/$1 on \\(.*\\) (.*|\\1|p\" | head -1; }\n"
	"ok() { case $1 in disk[0-9]*s[0-9]*) case $1 in *[!a-z0-9]*) return 1;; esac; return 0;; esac; return 1; }\n"
	"efi() { diskutil list 2>/dev/null | awk -v p=\"$1\" '$1 ~ /^[0-9][0-9]*:$/ && ($2 == \"EFI\" || $2 ~ /FAT_32/) && (p == \"\" || $NF == p) && NF >= 5 {\n"
	" v = \"\"; for (i = 3; i <= NF - 3; i++) v = v (v == \"\" ? \"\" : \" \") $i\n"
	" print $NF \"\\t\" $2 \"\\t\" $(NF-2) \" \" $(NF-1) \"\\t\" v }'; }\n"
	"case $1 in\n"
	"list)\n"
	" b=`mount | sed -n 's|^/dev/\\(disk[0-9]*\\)[^ ]* on / (.*|\\1|p' | head -1`\n"
	" s=`diskutil info \"$b\" 2>/dev/null | sed -n 's|^ *APFS Physical Store: *\\(disk[0-9]*\\).*|\\1|p' | head -1`\n"
	" [ -n \"$s\" ] || s=`diskutil list \"$b\" 2>/dev/null | sed -n -e 's|^ *Physical Stores* \\(disk[0-9]*\\).*|\\1|p' -e 's|^ *Logical Volume on \\(disk[0-9]*\\).*|\\1|p' | head -1`\n"
	" [ -n \"$s\" ] && b=$s\n"
	" t=`printf '\\t'`; lw=; dn=\n"
	" efi \"\" | while IFS=\"$t\" read id ty sz vn; do\n"
	"  ok \"$id\" || continue\n"
	"  w=${id%s*}; st=0; [ \"$w\" = \"$b\" ] && st=1\n"
	"  if [ \"$w\" != \"$lw\" ]; then\n"
	"   lw=$w\n"
	"   dn=`diskutil info \"$w\" 2>/dev/null | sed -n -e 's|^ *Device / Media Name: *||p' -e 's|^ *Media Name: *||p' | head -1 | sed -e 's| *$||' -e 's| Media$||'`\n"
	"  fi\n"
	"  printf '%s\\t%s\\t%s\\t%s\\t%s\\t%s\\t%s\\n' \"$id\" \"$ty\" \"$sz\" \"$st\" \"$dn\" \"$vn\" \"`mp $id`\"\n"
	" done ;;\n"
	"mount)\n"
	" ok \"$2\" || exit 2\n"
	" for n in \"$3\" \"$4\"; do case $n in \"\"|*[!0-9]*) exit 2;; esac; done\n"
	" [ -n \"`efi $2`\" ] || exit 3\n"
	" m=`mp $2`\n"
	" if [ -z \"$m\" ]; then diskutil mount \"$2\" >/dev/null 2>&1; m=`mp $2`; fi\n"
	" if [ -z \"$m\" ]; then\n"
	"  d=/Volumes/EFI; i=1\n"
	"  while [ -e \"$d\" ]; do d=/Volumes/EFI-$i; i=`expr $i + 1`; done\n"
	"  if mkdir \"$d\"; then\n"
	"   if [ -x /sbin/mount_msdos ]; then /sbin/mount_msdos -u \"$3\" -g \"$4\" -m 755 \"/dev/$2\" \"$d\"; else mount -t msdos \"/dev/$2\" \"$d\"; fi >/dev/null 2>&1 ||\n"
	"    rmdir \"$d\"\n"
	"  fi\n"
	"  m=`mp $2`\n"
	" fi\n"
	" [ -n \"$m\" ] || exit 1\n"
	" echo \"$m\" ;;\n"
	"unmount)\n"
	" ok \"$2\" || exit 2\n"
	" [ -n \"`efi $2`\" ] || exit 3\n"
	" m=`mp $2`; [ -n \"$m\" ] || exit 0\n"
	" diskutil unmount \"$2\" >/dev/null 2>&1 || umount \"$m\" >/dev/null 2>&1 || exit 1\n"
	" case $m in /Volumes/EFI|/Volumes/EFI-[0-9]*) [ -d \"$m\" ] && rmdir \"$m\" 2>/dev/null;; esac\n"
	" [ -z \"`mp $2`\" ] ;;\n"
	"esac\n";
#define EFI_MAX 8
typedef struct { char id[16], type[24], size[24], disk[96], vol[64], mnt[300]; int boot; } EfiPart;
static EfiPart gEfi[EFI_MAX];
static int gEfiN, gEfiListed, gEfiSel, gEfiUp;    /* listed while this pane is open; the picked one; it is mounted */
static id gEfiBtn[3], gEfiPop[3];                 /* per view: 0 Full, 1 Simple, 2 Debug */
extern FILE *popen(const char *cmd, const char *mode);
extern int pclose(FILE *f);
extern char *fgets(char *s, int n, FILE *f);
extern unsigned int getuid(void);
extern unsigned int getgid(void);

static int gOptDown;                              /* 7b: Option is held (10.6+: flagsChanged monitor) */
static const char *efiTitle(void) { return gOptDown ? "Mount EFI\xE2\x80\xA6" : gEfiUp ? "Unmount EFI" : "Mount EFI"; }
/* simple7d (on request): Collect Logs and Software Update read as a plain click does
   (open the app / the system's updater); while Option is held they gain "...", as Mount EFI does, for the Terminal menu */
static id gLogBtn[3], gSwuBtn[3];                 /* per view: 0 Full, 1 Simple, 2 Debug */
/* alt7e: Install EFI too: Option-click opens Install Acer EFI at its Other Setup\xE2\x80\xA6 list (the title gains "\xE2\x80\xA6"
   while Option is held, as Collect Logs and Software Update) */
static id gIeBtn[3];
/* shots7f P15: each opens a window, so "\xE2\x80\xA6" always; Option changes only what the click does */
static const char *ieTitle(void) { return "Install EFI\xE2\x80\xA6"; }
static const char *logTitle(void) { return "Collect Logs\xE2\x80\xA6"; }
static const char *swuTitle(void) { return "Software Update\xE2\x80\xA6"; }
static void efiTip(id b) {
	setStr(b, "setToolTip:", gEfiUp ? "Closes the EFI partition again. Hold Option to choose in Terminal." :
		"Opens the startup disk\xE2\x80\x99s EFI partition in the Finder. Hold Option to choose in Terminal.");
}
static void efiTitles(void);
/* 7b: an NSEvent local monitor (10.6+) for flagsChanged; its handler is a global block made by hand (Clang's block
   layout: isa _NSConcreteGlobalBlock, BLOCK_IS_GLOBAL), as this file is plain C without -fblocks */
struct OptBlock { void *isa; int flags, reserved; void *invoke; const void *desc; };
static const struct { unsigned long reserved, size; } kOptDesc = {0, sizeof(struct OptBlock)};
static struct OptBlock gOptBlk;
static id gOptMon;
static id optEvent(void *blk, id ev) {
	int o = ev && (mGetLong(ev, "modifierFlags") & (1L << 19)) != 0;
	if (o != gOptDown) {
		gOptDown = o;
		efiTitles();
	}
	return ev;
}
static void optWatch(int on) {
	id E = C("NSEvent");
	if (on && !gOptMon && !gPreview && responds(E, "addLocalMonitorForEventsMatchingMask:handler:")) {   /* simple7d: real Macs too */
		void *isa = dlsym((void *)-2, "_NSConcreteGlobalBlock");
		if (!isa)
			return;
		gOptBlk.isa = isa;
		gOptBlk.flags = 1 << 28;                   /* BLOCK_IS_GLOBAL */
		gOptBlk.invoke = (void *)optEvent;
		gOptBlk.desc = &kOptDesc;
		gOptMon = ((id (*)(id, SEL, unsigned long long, void *))objc_msgSend)(E,
			S("addLocalMonitorForEventsMatchingMask:handler:"), 1ULL << 12 /* NSFlagsChangedMask */, &gOptBlk);
	} else if (!on && gOptMon) {
		m1(E, "removeMonitor:", gOptMon);   /* sel-ok: gOptMon is only set by addLocalMonitorForEventsMatchingMask:handler: (tested above); removeMonitor: came with it in 10.6 */
		gOptMon = 0;
	}
	if (!on && gOptDown) {
		gOptDown = 0;
		efiTitles();
	}
}
/* 7b: Option-click: every EFI / FAT32 partition as a numbered menu in Terminal; mount (opened in the Finder) or unmount */
static const char kEfiTerm[] =
	"clear; echo \"EFI partitions (the password is asked for):\"; IFS=$(printf \"\\nx\"); IFS=${IFS%x}; "
	"L=($(diskutil list | grep -E \"^ +[0-9]+: +(EFI|[A-Za-z_]*FAT_32) \" | sed -e \"s/^ *[0-9]*: *//\" -e \"s/   */  /g\")); "
	"[ ${#L[@]} -gt 0 ] || { echo \"No EFI partition found.\"; exit; }; "
	"mp() { mount | sed -n \"s|^/dev/$1 on \\(.*\\) (.*|\\1|p\" | head -1; }; "
	"M=(); for x in \"${L[@]}\"; do m=$(mp ${x##* }); M[${#M[@]}]=\"$x${m:+  (mounted at $m)}\"; done; "
	"PS3=\"Number to mount or unmount (Ctrl-C quits): \"; select x in \"${M[@]}\"; do [ -n \"$x\" ] && break; done; "
	"[ -n \"$x\" ] || exit; d=${L[REPLY-1]##* }; case $d in disk[0-9]*s[0-9]*) ;; *) exit 1;; esac; "
	"if [ -n \"$(mp $d)\" ]; then sudo diskutil unmount $d; else "
	"sudo diskutil mount $d || { sudo mkdir -p /Volumes/EFI && sudo mount -t msdos /dev/$d /Volumes/EFI; }; "
	"m=$(mp $d); [ -n \"$m\" ] && open \"$m\"; fi";
static int efiIdOk(const char *s) {                 /* disk<n>s<n>, nothing else */
	if (strncmp(s, "disk", 4) || s[4] < '0' || s[4] > '9')
		return 0;
	s += 4;
	while (*s >= '0' && *s <= '9')
		s++;
	if (*s++ != 's' || *s < '0' || *s > '9')
		return 0;
	while (*s >= '0' && *s <= '9')
		s++;
	return *s == 0;
}
/* "/bin/sh -c '<kEfiSh>' efi <args>" (0: no room); args are only a checked id and numbers */
static int efiCmd(char *out, size_t n, const char *args) {
	size_t o = (size_t)snprintf(out, n, "/bin/sh -c '");
	for (const char *p = kEfiSh; *p; p++) {
		if (o + 8 >= n)
			return 0;
		if (*p == '\'') {
			memcpy(out + o, "'\\''", 4);
			o += 4;
		} else
			out[o++] = *p;
	}
	return (size_t)snprintf(out + o, n - o, "' efi %s", args) < n - o;
}
static int efiRank(const EfiPart *e) { return (e->boot ? 0 : 2) + (strcmp(e->type, "EFI") ? 1 : 0); }
/* the EFI partitions, the startup disk's first; -1 when the list could not be read */
static const char *gEfiFeed;                       /* ui7m-c: the background read's output, parsed on the main thread */
static char *efiGets(char *line, int n, FILE *f) {
	if (!gEfiFeed)
		return fgets(line, n, f);
	if (!*gEfiFeed)
		return 0;
	int k = 0;
	while (*gEfiFeed && k < n - 1) {
		char c = *gEfiFeed++;
		line[k++] = c;
		if (c == '\n')
			break;
	}
	line[k] = 0;
	return line;
}
static int efiParse(FILE *f);
static int efiList(void) {                          /* ui7m-c5: the read here (clicks), the parse in efiParse */
	static char cmd[8192];
	FILE *f = 0;
	if (!gEfiFeed) {
		if (!efiCmd(cmd, sizeof(cmd), "list"))
			return -1;
		f = popen(cmd, "r");
		if (!f)
			return -1;
	}
	return efiParse(f);
}
static int efiParse(FILE *f) {                      /* f, or gEfiFeed (the background read's output) when f is 0 */
	char line[1024];
	gEfiN = 0;
	while (efiGets(line, sizeof(line), f)) {
		char *fld[7] = {0}, *p = line;
		int k = 0;
		for (char *q = line; *q; q++)
			if (*q == '\n' || *q == '\r')
				*q = 0;
		fld[k++] = p;
		for (; *p && k < 7; p++)
			if (*p == '\t') {
				*p = 0;
				fld[k++] = p + 1;
			}
		if (k < 7 || gEfiN >= EFI_MAX || !efiIdOk(fld[0]) || (strcmp(fld[1], "EFI") && !strstr(fld[1], "FAT_32")))
			continue;
		EfiPart *e = &gEfi[gEfiN++];
		snprintf(e->id, sizeof(e->id), "%s", fld[0]);
		snprintf(e->type, sizeof(e->type), "%s", fld[1]);
		snprintf(e->size, sizeof(e->size), "%s", fld[2]);
		e->boot = fld[3][0] == '1';
		snprintf(e->disk, sizeof(e->disk), "%s", fld[4]);
		snprintf(e->vol, sizeof(e->vol), "%s", fld[5]);
		snprintf(e->mnt, sizeof(e->mnt), "%s", fld[6]);
	}
	if (f)
		pclose(f);
	for (int i = 1; i < gEfiN; i++)                 /* stable: the startup disk's EFI, its FAT32, other EFIs, other FAT32 */
		for (int j = i; j > 0 && efiRank(&gEfi[j]) < efiRank(&gEfi[j - 1]); j--) {
			EfiPart t = gEfi[j];
			gEfi[j] = gEfi[j - 1];
			gEfi[j - 1] = t;
		}
	gEfiListed = 1;
	gEfiSel = 0;
	return gEfiN;
}
/* the pop-up's items fit its width (Collect Logs' kind pop-up's): "Startup disk", "Startup disk, FAT32", "WDC WD2500BE...",
   "FAT32, SanDisk...", a 2 / 3 after one already listed; the tooltip names the picked one in full (efiLabel) */
static void efiBase(int i, char *b, size_t n) {
	const EfiPart *e = &gEfi[i];
	int efi = !strcmp(e->type, "EFI");
	size_t l = strlen(e->disk), max = efi ? 12 : 7;
	if (e->boot)
		snprintf(b, n, efi ? "Startup disk" : "Startup disk, FAT32");
	else if (!l)
		snprintf(b, n, efi ? "Other disk" : "FAT32, other disk");
	else {
		if (l > max + 1) {                         /* cut at a whole character, an ellipsis after */
			l = max;
			while (l && ((unsigned char)e->disk[l] & 0xC0) == 0x80)
				l--;
		}
		snprintf(b, n, "%s%.*s%s", efi ? "" : "FAT32, ", (int)l, e->disk, l < strlen(e->disk) ? "\xE2\x80\xA6" : "");
	}
}
static void efiItem(int i, char *b, size_t n) {
	char o[80];
	int k = 1;
	efiBase(i, b, n);
	for (int j = 0; j < i; j++) {
		efiBase(j, o, sizeof(o));
		k += !strcmp(o, b);
	}
	if (k > 1) {
		size_t l = strlen(b);
		snprintf(b + l, n - l, " %d", k);
	}
}
/* for the note line: "EFI partition of the startup disk (disk0s1)", "FAT32 partition on Kingston DT (disk2s1)" */
static void efiLabel(const EfiPart *e, char *b, size_t n) {
	int efi = !strcmp(e->type, "EFI");
	if (e->boot)
		snprintf(b, n, "%s partition %s the startup disk (%s)", efi ? "EFI" : "FAT32", efi ? "of" : "on", e->id);
	else
		snprintf(b, n, "%s partition on %.60s (%s)", efi ? "EFI" : "FAT32", e->disk[0] ? e->disk : "another disk", e->id);
}
static void efiFill(id p) {                         /* the pop-up from gEfi, the pick selected */
	char t[300];
	m0(p, "removeAllItems");   /* sel-ok: p is an NSPopUpButton (10.0); only NSMenu removeAllItems is 10.6 */
	if (!gEfiListed)
		setStr(p, "addItemWithTitle:", "Startup disk");   /* until the list is read: where a click starts */
	else if (!gEfiN)
		setStr(p, "addItemWithTitle:", "None found");
	for (int i = 0; gEfiListed && i < gEfiN; i++) {
		efiItem(i, t, sizeof(t));
		setStr(p, "addItemWithTitle:", t);
	}
	mBool(p, "setEnabled:", !gEfiListed || gEfiN > 0);
	mLong(p, "selectItemAtIndex:", gEfiListed && gEfiSel < gEfiN ? gEfiSel : 0);	if (gEfiListed && gEfiSel < gEfiN) {
		char lab[200];
		efiLabel(&gEfi[gEfiSel], lab, sizeof(lab));
		snprintf(t, sizeof(t), "Mount EFI works on the %s%s%s.", lab, gEfi[gEfiSel].size[0] ? ", " : "", gEfi[gEfiSel].size);
		setStr(p, "setToolTip:", t);
	} else
		setStr(p, "setToolTip:", "Which EFI partition Mount EFI works on. The startup disk\xE2\x80\x99s is first.");
}
static id efiKeep(id b) {                           /* the Mount EFI button of the view being built */
	gEfiBtn[gU - gUIs] = keep(b);
	efiTip(b);
	return b;
}
static void efiSync(void) {                        /* the buttons say what a click does to the picked partition */
	char m[300];
	if (gEfiListed && gEfiSel < gEfiN)
		gEfiUp = mon_store_mnt_of(gEfi[gEfiSel].id, m, sizeof(m));
	else
		gEfiUp = 0;
	for (int i = 0; i < 3; i++)
		if (gEfiBtn[i]) {
			setStr(gEfiBtn[i], "setTitle:", efiTitle());
			efiTip(gEfiBtn[i]);
		}
}
static void efiTitles(void) {                     /* simple7d: and Collect Logs, Software Update */
	for (int i = 0; i < 3; i++) {
		if (gEfiBtn[i])
			setStr(gEfiBtn[i], "setTitle:", efiTitle());
		if (gLogBtn[i])
			setStr(gLogBtn[i], "setTitle:", logTitle());
		if (gSwuBtn[i])
			setStr(gSwuBtn[i], "setTitle:", swuTitle());
		if (gIeBtn[i])                             /* alt7e */
			setStr(gIeBtn[i], "setTitle:", ieTitle());
	}
}
static void optReset(void) {
	if (gOptDown) {
		gOptDown = 0;
		efiTitles();
	}
}
static void efiFillAll(void) {
	for (int i = 0; i < 3; i++)
		if (gEfiPop[i])
			efiFill(gEfiPop[i]);
}
/* the pane, the System tab (its Hardware & Software page) or the view was shown: read the list once while the pane is
   open (only where the button can be seen), then only look the picked partition up */
static char gEfiBgBuf[65536];
static int gEfiBgBusy, gEfiBgOk;
static void efiBgThread(id self, SEL _cmd, id arg) {   /* ui7m-c: diskutil off the main thread */
	id pool = m0(m0(C("NSAutoreleasePool"), "alloc"), "init");
	static char cmd[8192];
	size_t o = 0;
	gEfiBgOk = 0;
	gEfiBgBuf[0] = 0;
	if (efiCmd(cmd, sizeof(cmd), "list")) {
		FILE *f = popen(cmd, "r");
		if (f) {
			char l[1024];
			while (fgets(l, sizeof(l), f)) {
				size_t n = strlen(l);
				if (o + n + 1 < sizeof(gEfiBgBuf)) {
					memcpy(gEfiBgBuf + o, l, n);
					o += n;
				}
			}
			gEfiBgBuf[o] = 0;
			gEfiBgOk = 1;
			pclose(f);
		}
	}
	((void (*)(id, SEL, SEL, id, BOOL))objc_msgSend)(gSelf, S("performSelectorOnMainThread:withObject:waitUntilDone:"),
		S("efiBgDone:"), (id)0, 0);
	m0(pool, "release");
}
static void efiSync(void);
static void efiBgDone(id self, SEL _cmd, id arg) {   /* main thread */
	gEfiBgBusy = 0;
	if (gEfiBgOk && !gEfiListed) {
		gEfiFeed = gEfiBgBuf;
		if (efiParse(0) >= 0)
			efiFillAll();
		gEfiFeed = 0;
	}
	efiSync();
}
static void efiShow(void) {
	if (!cap(MON_CAP_HACK) || gPreview)
		return;
	if (!gEfiListed) {
		int seen = gMode == 1;
		if (!seen && gCont[gMode] && sysPageId() == 0) {
			id it = m0(gCont[gMode], "selectedTabViewItem");
			id lb = it ? m0(it, "label") : 0;
			char b[32] = "";
			if (lb)
				CFStringGetCString((CFStringRef)lb, b, sizeof(b), kCFStringEncodingUTF8);
			seen = !strcmp(b, "System");
		}
		if (seen && !gEfiBgBusy) {                 /* ui7m-c: read on a background thread; efiBgDone fills the pop-ups */
			gEfiBgBusy = 1;
			((void (*)(id, SEL, SEL, id, id))objc_msgSend)(C("NSThread"), S("detachNewThreadSelector:toTarget:withObject:"),
				S("efiBgThread:"), gSelf, (id)0);
		}
	}
	efiSync();
}
/* bri7e: mon_bright_again() - a tab change looks for the brightness again (the next 2 s refresh shows the slider) */
static void wfhShow(void);                        /* wfh7 */
static void efiTab(id self, SEL _cmd, id tabs, id item) { cam9Watch(); mon_bright_again(); efiShow(); noteClear(1); wfhShow(); lpTabSeen(tabs, item); flipAppearance(gMainV, 0); }   /* shots7f: the new tab's cards and bars in the current appearance (lesson 13) */   /* NSTabView delegate: tabView:didSelectTabViewItem: */
static void efiPick(id self, SEL _cmd, id sender) {
	long i = mGetLong(sender, "indexOfSelectedItem");   /* sel-ok: efiPick: is registered but no control is wired to it; a future one must be a pop-up */
	if (!gEfiListed || i < 0 || i >= gEfiN)
		return;
	gEfiSel = (int)i;
	efiFillAll();
	efiSync();
}
static int efiOpen(const char *mnt) {
	CFStringRef p = CFStringCreateWithCString(0, mnt, kCFStringEncodingUTF8);
	BOOL ok = p ? ((BOOL (*)(id, SEL, id))objc_msgSend)(m0(C("NSWorkspace"), "sharedWorkspace"), S("openFile:"), (id)p) : 0;
	if (p) CFRelease(p);
	return ok;
}
#include "pane_rootterm.inc"                    /* rootterm2: Terminal asks when the system refuses its password box */
/* cmd as root through the password dialog: 0 done (its output in out), -128 no password given, -1 failed */
static int efiRoot(const char *cmd, char *out, size_t n) {
	char d[80], p[120];
	out[0] = 0;
	if (!rtDir(d, sizeof(d)))
		return -1;
	if (!rtPrep(d, cmd)) {                         /* never a command cut short */
		c5RmTmp(d);
		return -1;
	}
	CFStringRef s = CFStringCreateWithCString(0, gRtSrc, kCFStringEncodingUTF8);
	if (!s) {
		c5RmTmp(d);
		return -1;
	}
	id as = m1(m0(C("NSAppleScript"), "alloc"), "initWithSource:", (id)s);
	CFRelease(s);
	id err = 0;
	id r = as ? ((id (*)(id, SEL, id *))objc_msgSend)(as, S("executeAndReturnError:"), &err) : 0;
	id rs = r ? m0(r, "stringValue") : 0;
	if (rs)
		CFStringGetCString((CFStringRef)rs, out, (CFIndex)n, kCFStringEncodingUTF8);
	long e = -1;
	if (!r && err) {
		CFStringRef k = CFStringCreateWithCString(0, "NSAppleScriptErrorNumber", kCFStringEncodingUTF8);
		id num = k ? m1(err, "objectForKey:", (id)k) : 0;
		if (k) CFRelease(k);
		e = num ? mGetLong(num, "longValue") : -1;
	}
	if (as)
		m0(as, "release");
	int ret = r ? 0 : e == -128 ? -128 : -1;
	if (ret == -1 && !rtHas(d, "ran") && (ret = rtAsk(d)) == 0) {
		snprintf(p, sizeof(p), "%s/ro", d);
		FILE *f = fopen(p, "r");
		size_t k = 0;
		while (f && k + 1 < n && fgets(out + k, (int)(n - k), f))
			k = strlen(out);
		if (f)
			fclose(f);
		for (size_t c = 0; c < k; c++)
			if (out[c] == '\n')
				out[c] = '\r';                    /* as "do shell script" gives it */
		while (k && out[k - 1] == '\r')
			k--;
		out[k] = 0;
	}
	if (ret != -128 || !rtHas(d, "g") || rtHas(d, "rc"))             /* cancelled here: Terminal's window still reads g, and clears up itself */
		c5RmTmp(d);
	mBool(m0(C("NSApplication"), "sharedApplication"), "activateIgnoringOtherApps:", 1);   /* back from the password dialog */
	return ret;
}
static void efiUnmount(const EfiPart *e, const char *lab) {
	static char cmd[8192];
	char a[48], m[400], mnt[300], out[300];
	snprintf(a, sizeof(a), "unmount %s", e->id);
	if (!efiCmd(cmd, sizeof(cmd), a)) {
		done("The EFI partition could not be unmounted.");
		return;
	}
	FILE *f = popen(cmd, "r");                     /* as the user first: usually no password */
	if (f) {
		while (fgets(out, sizeof(out), f))
			;
		pclose(f);
	}
	if (mon_store_mnt_of(e->id, mnt, sizeof(mnt)) && efiRoot(cmd, out, sizeof(out)) == -128) {
		note("Unmount EFI cancelled: no password was given.");
		return;
	}
	efiSync();
	snprintf(m, sizeof(m), gEfiUp ? "The %s could not be unmounted: is a file on it still open?" : "The %s is unmounted.", lab);
	done(m);
}
static void mountEfi(id self, SEL _cmd, id sender) {
	static char cmd[8192];
	char a[64], m[600], mnt[300], out[300], lab[200], was[16] = "", wasDisk[96] = "";
	int up = gEfiUp;                               /* what the button said when it was clicked */
	if (optClick()) {                              /* 7b: any EFI partition, chosen in Terminal */
		done(termRun(kEfiTerm) ? "Mount EFI in Terminal: type the number of the EFI partition to mount or unmount." :
			termWhy("Terminal could not be opened for Mount EFI."));
		return;
	}
	if (gEfiListed && gEfiSel < gEfiN) {
		snprintf(was, sizeof(was), "%s", gEfi[gEfiSel].id);
		snprintf(wasDisk, sizeof(wasDisk), "%s", gEfi[gEfiSel].disk);
	}
	int n = efiList();                             /* fresh: disk numbers change when disks come and go */
	if (n < 0) {
		efiSync();
		done("The list of partitions could not be read.");
		return;
	}
	for (int i = 0; was[0] && i < n; i++)
		if (!strcmp(gEfi[i].id, was) && !strcmp(gEfi[i].disk, wasDisk))
			gEfiSel = i;
	efiFillAll();
	if (!n) {
		efiSync();
		snprintf(m, sizeof(m), "No EFI partition found on %s.", thisName(1));
		done(m);
		return;
	}
	if (was[0] && (strcmp(gEfi[gEfiSel].id, was) || strcmp(gEfi[gEfiSel].disk, wasDisk))) {
		efiSync();
		note("The disks changed since the list was read: click Mount EFI again.");
		return;
	}
	EfiPart *e = &gEfi[gEfiSel];
	efiLabel(e, lab, sizeof(lab));
	int mounted = mon_store_mnt_of(e->id, mnt, sizeof(mnt));
	if (mounted && up) {
		efiUnmount(e, lab);
		return;
	}
	if (mounted || up) {                           /* mounted or unmounted elsewhere since the button was drawn */
		efiSync();
		if (mounted)
			snprintf(m, sizeof(m), efiOpen(mnt) ? "The %s was mounted already (%s): opened in the Finder." :
				"The %s is mounted at %s, but the Finder could not open it.", lab, mnt);
		else
			snprintf(m, sizeof(m), "The %s was unmounted already.", lab);
		done(m);
		return;
	}
	snprintf(a, sizeof(a), "mount %s %u %u", e->id, getuid(), getgid());
	int r = efiCmd(cmd, sizeof(cmd), a) ? efiRoot(cmd, out, sizeof(out)) : -1;
	efiSync();
	if (r == -128) {
		note("Mount EFI cancelled: no password was given.");
		return;
	}
	if (r || !mon_store_mnt_of(e->id, mnt, sizeof(mnt))) {
		snprintf(m, sizeof(m), "The %s could not be mounted.", lab);
		done(m);
		return;
	}
	snprintf(m, sizeof(m), efiOpen(mnt) ? "The %s is mounted at %s and open in the Finder. Unmount EFI puts it away again." :
		"The %s is mounted at %s (the Finder could not open it). Unmount EFI puts it away again.", lab, mnt);
	done(m);
}

/* 2.7: Storage > SD card reader: Open (the volume in the Finder; Disk Utility when nothing on the card is mounted) and
   Eject (NSWorkspace unmountAndEjectDeviceAtPath:, the Finder's own eject) */
static void sdOpen(id self, SEL _cmd, id sender) {
	MonStore s;
	char b[300], nm[96];
	mon_store_read(&s);
	if (s.sd_card != 1) {
		done("No card in the SD card reader.");
		return;
	}
	if (s.sd_mounts > 0) {
		volName(s.sd_mnt, nm, sizeof(nm));
		CFStringRef p = CFStringCreateWithCString(0, s.sd_mnt, kCFStringEncodingUTF8);
		BOOL ok = p ? ((BOOL (*)(id, SEL, id))objc_msgSend)(m0(C("NSWorkspace"), "sharedWorkspace"), S("openFile:"), (id)p) : 0;
		if (p) CFRelease(p);
		snprintf(b, sizeof(b), ok ? "\xE2\x80\x9C%s\xE2\x80\x9D opened in the Finder." : "\xE2\x80\x9C%s\xE2\x80\x9D could not be opened.", nm);
		done(b);
		return;
	}
	int ok = openAppId("com.apple.DiskUtility") || openAppPath("/System/Applications/Utilities/Disk Utility.app") ||
		openAppPath("/Applications/Utilities/Disk Utility.app");
	done(ok ? "Disk Utility opened: the card is in the list on the left (it has no volume OS X can mount)." :
		"Disk Utility could not be opened.");
}
static void sdEject(id self, SEL _cmd, id sender) {
	MonStore s;
	char b[300], nm[96];
	mon_store_read(&s);
	if (s.sd_card != 1 || !s.sd_mounts || !s.sd_mnt[0]) {
		done("Nothing on the SD card is mounted.");
		return;
	}
	volName(s.sd_mnt, nm, sizeof(nm));
	CFStringRef p = CFStringCreateWithCString(0, s.sd_mnt, kCFStringEncodingUTF8);
	BOOL ok = p ? ((BOOL (*)(id, SEL, id))objc_msgSend)(m0(C("NSWorkspace"), "sharedWorkspace"),
		S("unmountAndEjectDeviceAtPath:"), (id)p) : 0;
	if (p) CFRelease(p);
	snprintf(b, sizeof(b), ok ? "\xE2\x80\x9C%s\xE2\x80\x9D ejected: the card can be taken out." :
		"\xE2\x80\x9C%s\xE2\x80\x9D could not be ejected: a file on it may still be open.", nm);
	done(b);
	refresh(self, 0, 0);
}
static void sdOpenP(id self, SEL _cmd, id sender) { gCmdPage = 1; sdOpen(self, _cmd, sender); gCmdPage = 0; }   /* shots7f */
static void sdEjectP(id self, SEL _cmd, id sender) { gCmdPage = 1; sdEject(self, _cmd, sender); gCmdPage = 0; }

/* ---- 2.6: AirPods (the menu bar app holds the control link; see mon_pods.h) ----
   c18 (on request; plan: build/sound-tab-plan): one page with what is
   used daily, without a scroll bar, and one sheet (Options...) with the rest. The same on every OS X that shows it. */
static void advSheet(id *s, id v, const char *title);   /* pane_sub7j.inc */
static void inAdvDone(id self, SEL _cmd, id sender);
#define SHARE_SCRIPT "share-bluetooth-pairing"
#define SHARE_MD5 "4d7080a38cbdd58f46debd74712531ea"   /* devslots7e: the Mac's patched share-bluetooth-pairing.command */
static void podsSegFill(PaneUI *u, int adapt);   /* pods7j */       /* segment -> PodsState mode: Off, Transparency, Adaptive, Noise Cancellation */
static id podsMini(id view, NSRect r) {           /* an AirPods bar (podsBarDraw): orange under 20 %, red under 10 % */
	id b = keep(mRect(m0(C("Acer5920GBar"), "alloc"), "initWithFrame:", r));
	mLong(b, "setTag:", 1);
	mLong(m0(b, "cell"), "setLevelIndicatorStyle:", 1);
	mDouble(b, "setMinValue:", 0.0);
	mDouble(b, "setMaxValue:", 100.0);
	mDouble(b, "setWarningValue:", 20.0);
	mDouble(b, "setCriticalValue:", 10.0);
	mBool(b, "setEnabled:", 1);
	mBool(m0(b, "cell"), "setEditable:", 0);
	m1(view, "addSubview:", b);
	m0(b, "release");
	return b;
}
static void addCard(id view, const char *cls, NSRect r) {   /* a card outside section() (the AirPods header) */
	id b = mRect(m0(C(cls), "alloc"), "initWithFrame:", r);
	((void (*)(id, SEL, id, long, id))objc_msgSend)(view, S("addSubview:positioned:relativeTo:"), b, -1L, (id)0);
	if (gCardN < (int)(sizeof(gCards) / sizeof(gCards[0])))
		gCards[gCardN++] = keep(b);
	m0(b, "release");
}
#define PODS_W (CONT_W - 2 * COL_L)                /* a full-width card's inside */
#define PODS_HGAP 17                               /* endCard adds 5: 12 points of space above the next heading */
/* c18: the AirPods page: a header, Listening Mode (with the volume), Listening and Connection */
static void podsPageBuild(id v) {
	static const char *bn[3] = {"Left", "Right", "Case"};
	const int fb = flatBtns();
	/* the header */
	addCard(v, "Acer5920GCardHi", R(COL_L - CARD_PAD, 4, PODS_W + 2 * CARD_PAD, 96));
	id art = mRect(m0(C("Acer5920GPodArt"), "alloc"), "initWithFrame:", R(COL_L, 14, 116, 76));
	m1(v, "addSubview:", art);
	m0(art, "release");
	const CGFloat tx = COL_L + 132, cw = (COL_L + PODS_W - tx) / 3, bx = COL_L + PODS_W + 2 - 112 + (fb ? 0 : 6),
		ox = bx - 92 - (fb ? 8 : 0);
	gU->pName = keep(label(v, R(tx, 9, ox - 6 - tx, 20), "AirPods", 15.0, 1, uiTextColor(), 0));
	gU->pLink = keep(label(v, R(tx, 29, ox - 6 - tx, 16), "", 11.0, 0, uiSecondaryColor(), 0));
	gU->pModel = keep(label(v, R(tx, 47, COL_L + PODS_W - tx, 15), "", 10.5, 0, uiSecondaryColor(), 0));
	id op = button(v, R(ox, 9, 92, 26), "Options\xE2\x80\xA6", "podsOpt:", 0);
	setStr(op, "setToolTip:", "Opens the other AirPods settings: presses, sound, notices and pairing.");
	gU->pLinkBtn = keep(button(v, R(bx, 9, 112, 26), "Connect", "podsLink:", 0));
	setStr(gU->pLinkBtn, "setToolTip:", "Connects the AirPods paired here, or lets them go so a phone can take them.");
	for (int i = 0; i < 3; i++) {
		CGFloat cx = tx + i * cw;
		gU->pBarName[i] = keep(label(v, R(cx, 56, cw - 4, 15), bn[i], 11.0, 0, uiTextColor(), 0));
		gU->pBar[i] = podsMini(v, R(cx + 2, 73, cw - 20, 17));
	}
	setStr(gU->pBar[0], "setToolTip:", "The left AirPod\xE2\x80\x99s battery.");
	setStr(gU->pBar[1], "setToolTip:", "The right AirPod\xE2\x80\x99s battery.");
	setStr(gU->pBar[2], "setToolTip:", "The charging case\xE2\x80\x99s battery (it reports while an AirPod is in it).");

	/* pods7j (owner, 16 Dec: the AirPods tab as macOS Tahoe's own AirPods settings, AIRPODS-MENU-SPEC v2 "Pane"):
	   Listening Mode is one native NSSegmentedControl as Tahoe's (Off always: the app allows it when it is picked; Adaptive
	   only where the AirPods have it; podsSegFill), the Adaptive level under it only while Adaptive is picked (Tahoe
	   grows it inside the control, which is SwiftUI only; here the row fades in and the cards below slide), then the
	   volume. */
	CGFloat y = section(v, COL_L, 4 + 96 + 12, "Listening Mode", PI_NOISE);
	gCardW = PODS_W;
	{
		id seg = keep(mRect(m0(C("NSSegmentedControl"), "alloc"), "initWithFrame:", R(COL_L, y, PODS_W + 8, 24)));
		mLong(m0(seg, "cell"), "setControlSize:", 1);   /* NSSmallControlSize: one control size in the pane */
		m1(seg, "setFont:", uiFont(UI_SMALL));
		m1(seg, "setTarget:", gSelf);
		mSel(seg, "setAction:", S("podsModeSeg:"));
		setStr(seg, "setToolTip:", "Sets how much of the sound around you the AirPods let in.");
		m1(v, "addSubview:", seg);
		m0(seg, "release");
		gU->pModeSeg = seg;
		gU->pSegN = 0;
		podsSegFill(gU, 1);                         /* all four until the AirPods say which they have */
		ui7iTrack(seg, 0);
		mBool(seg, "setEnabled:", 0);
	}
	y += 32;
	/* the Adaptive level (adaptive7b, podslook7b: the native NSSlider, tag 3, sent when the mouse lets go) */
	gU->pStrHead = keep(label(v, R(COL_L - 2, y + 2, 100, 17), "Adaptive Audio", 12.0, 0, uiTextColor(), 0));
	{
		NSRect sr = R(COL_L + 100, y, PODS_W - 102, LV_H);
		id sl = keep(mRect(m0(C("NSSlider"), "alloc"), "initWithFrame:", sr));
		mLong(m0(sl, "cell"), "setControlSize:", 1);
		mDouble(sl, "setMinValue:", 0.0);
		mDouble(sl, "setMaxValue:", 100.0);
		mBool(sl, "setContinuous:", 0);
		m1(sl, "setTarget:", gSelf);
		mSel(sl, "setAction:", S("podsPick:"));
		mLong(sl, "setTag:", 3);
		mBool(sl, "setEnabled:", 0);
		m1(v, "addSubview:", sl);
		m0(sl, "release");
		gU->pStr = sl;
		gU->pStrLo = keep(label(v, R(sr.origin.x - 2, y + LV_H + 1, 66, 13), "Less Noise", 10.0, 0, uiSecondaryColor(), 0));
		gU->pStrHi = keep(label(v, R(sr.origin.x + sr.size.width - 64, y + LV_H + 1, 66, 13), "More Noise", 10.0, 0, uiSecondaryColor(), 1));
		gU->pStrTxt = keep(label(v, R(sr.origin.x + 66, y + LV_H + 1, sr.size.width - 132, 13), "How much of the sound around you Adaptive lets in",
			10.0, 0, uiSecondaryColor(), 2));
	}
	setStr(gU->pStr, "setToolTip:", DBG ? "Toward Less Noise, Adaptive cancels more of the sound around you; toward More Noise, "
		"it lets more in. AirPods control 0x2E." : "Toward Less Noise, Adaptive cancels more of the sound around you; "
		"toward More Noise, it lets more in.");
	{
		id row[5] = {gU->pStrHead, gU->pStrTxt, gU->pStr, gU->pStrLo, gU->pStrHi};
		for (int i = 0; i < 5; i++)
			hide(row[i], 1);                       /* shown by podsAdaptRow while Adaptive is picked */
		gU->pAdShown = 0;
	}
	y += LV_H + 16;
	label(v, R(COL_L - 2, y + 3, 100, 17), "Volume", 12.0, 0, uiTextColor(), 0);
	gU->pVol = slider(v, R(COL_L + 100, y + 3, PODS_W - 102 - 44, 17), 0.0, 100.0, "podsVol:", 0, 1);
	setStr(gU->pVol, "setToolTip:", "Sets the volume of the AirPods while they are the sound output.");
	/* r1 (pane-new#30): not tracked for the unavailable pass: the slider stays, dimmed, while the AirPods are not the output */
	gU->pVolTxt = keep(label(v, R(COL_L + PODS_W - 42, y + 3, 44, 16), "", 11.0, 0, uiTextColor(), 1));
	y += 24;
	endCard(v, y);

	const CGFloat y0 = y + PODS_HGAP;
	y = section(v, COL_L, y0, "Listening", MON_ICON_PODS);
	gU->pCA = check(v, R(COL_L - 2, y, COL_W, 18), "Conversation Awareness", "podsPick:", 2);
	setStr(gU->pCA, "setToolTip:", "Turns the sound down and lets voices in when you start speaking.");
	y += 24;
	gU->pEarDet = check(v, R(COL_L - 2, y, COL_W, 18), "Automatic Ear Detection", "podsPick:", 35);
	setStr(gU->pEarDet, "setToolTip:", "Plays through the AirPods only while they are in your ears.");
	y += 24;
	gU->pPause = check(v, R(COL_L - 2, y, COL_W, 18), "Pause when I take them out", "podsPick:", 21);
	setStr(gU->pPause, "setToolTip:", "Pauses what plays when an AirPod comes out or they disconnect.");
	y += 24;
	endCard(v, y);
	y = section(v, COL_R, y0, "Connection", PI_LINK);
	{
		static const char *au[2] = {"Automatically", "When Last Connected"};
		gU->pAutoP = popupRow(v, COL_R, y, "Connect", au, 2, "podsPick:", 56);
		setStr(gU->pAutoP, "setToolTip:", "Automatically: connects them whenever none are connected, even from a phone. When Last Connected: only if they were last used here.");
	}
	y += 28;
	gU->pRoute = check(v, R(COL_R - 2, y, COL_W, 18), "Switch sound to the AirPods", "podsPick:", 25);
	setStr(gU->pRoute, "setToolTip:", "Moves the sound to the AirPods when you put one in, and when they come back.");
	y += 24;
	gU->pHand = check(v, R(COL_R - 2, y, COL_W, 18), "Hand off to my other Apple devices", "podsPick:", 47);
	setStr(gU->pHand, "setToolTip:", "Lets the AirPods move to your iPhone, iPad or Mac when it plays, and back when sound starts here.");
	y += 24;
	endCard(v, y);
}
/* shots7f P29: a model number with its name (Apple HT209580), "A3064" -> "AirPods Pro 3 (A3064)" */
static void podsModelName(const char *m, char *out, size_t n) {
	static const struct { const char *nr, *name; } kN[] = {
		{"A1523", "AirPods"}, {"A1722", "AirPods"}, {"A2031", "AirPods (2nd generation)"}, {"A2032", "AirPods (2nd generation)"},
		{"A2564", "AirPods (3rd generation)"}, {"A2565", "AirPods (3rd generation)"}, {"A2083", "AirPods Pro"}, {"A2084", "AirPods Pro"},
		{"A2931", "AirPods Pro 2"}, {"A2699", "AirPods Pro 2"}, {"A2698", "AirPods Pro 2"}, {"A3047", "AirPods Pro 2"},
		{"A3048", "AirPods Pro 2"}, {"A3049", "AirPods Pro 2"}, {"A3063", "AirPods Pro 3"}, {"A3064", "AirPods Pro 3"},
		{"A3065", "AirPods Pro 3"}, {"A3053", "AirPods 4"}, {"A3050", "AirPods 4"}, {"A3054", "AirPods 4"},
		{"A3055", "AirPods 4"}, {"A3056", "AirPods 4"}, {"A3057", "AirPods 4"}, {"A2096", "AirPods Max"}, {"A3184", "AirPods Max"},
		{0, 0}};
	for (int i = 0; kN[i].nr; i++)
		if (strstr(m, kN[i].nr)) {
			snprintf(out, n, "%s (%s)", kN[i].name, m);
			return;
		}
	snprintf(out, n, "%s", m);
}
/* c18: the Options sheet's content: Press Controls and Volume on the left; Sound, Notices and Pairing on the right */
static id gPodV[3], gPodS[3];                      /* the sheet's content and its window, per view */
static void podsSheetBuild(void) {
	static const char *spd[3] = {"Default", "Slower", "Slowest"};
	static const char *hld[3] = {"Default", "Shorter", "Shortest"};
	static const char *swl[4] = {"Off", "Default", "Longer Pause", "Longest Pause"};
	static const char *mn[3] = {"Automatically Switch", "Always Left", "Always Right"};   /* pods7j: Tahoe's words */
	static const char *lim[7] = {"None", "50 %", "60 %", "70 %", "75 %", "80 %", "90 %"};
	const int m = (int)(gU - gUIs), fb = flatBtns();
	id v = flipView(R(0, 0, CONT_W, 560));         /* its height is set at the end */
	uiCtlCompact(v);

	/* Press and Hold to Cycle Between as Tahoe's check boxes (AAP 0x1A bits: 0 Off, 1 Noise Cancellation, 2 Transparency,
	   3 Adaptive); at least two stay ticked (podsPick 61 - 64). */
	CGFloat y = section(v, COL_L, 14, "Press Controls", MON_ICON_PODS);
	label(v, R(COL_L - 2, y + 1, COL_W + 4, 16), "Press and hold to cycle between:", 11.0, 0, uiTextColor(), 0);
	y += 20;
	{
		static const char *cn[4] = {"Noise Cancellation", "Transparency", "Adaptive", "Off"};
		for (int i = 0; i < 4; i++) {
			CGFloat cx = COL_L - 2 + (i & 1) * (COL_W / 2 + 2);
			gU->pCyc[i] = check(v, R(cx, y + (i >> 1) * 24, COL_W / 2 - 2, 18), cn[i], "podsPick:", 61 + i);
			setStr(gU->pCyc[i], "setToolTip:", "A press and hold on a stem steps through the modes ticked here.");
		}
	}
	y += 48;
	gU->pPress = popupRow(v, COL_L, y, "Press speed", spd, 3, "podsPick:", 31);
	setStr(gU->pPress, "setToolTip:", "How quickly two or three presses must follow each other.");
	y += 28;
	gU->pHold = popupRow(v, COL_L, y, "Hold duration", hld, 3, "podsPick:", 32);
	setStr(gU->pHold, "setToolTip:", "How long a press and hold takes.");
	y += 28;
	gU->pStem = check(v, R(COL_L - 2, y, COL_W, 18), "Let AspireSMC handle stem presses", "podsPick:", 30);
	setStr(gU->pStem, "setToolTip:", "The menu bar app acts on a press of the stem, as chosen below. Press and hold still "
		"changes the listening mode.");
	y += 24;
	{
		static const char *pn[3] = {"One press", "Two presses", "Three presses"};
		const char *acts[PODS_ACT_COUNT];
		for (int i = 0; i < PODS_ACT_COUNT; i++)
			acts[i] = pods_act_name(i);
		for (int i = 0; i < 3; i++) {
			gU->pStemAct[i] = popupRow(v, COL_L, y, pn[i], acts, PODS_ACT_COUNT, "podsPick:", 37 + i);
			setStr(gU->pStemAct[i], "setToolTip:", "What this number of presses on the stem does.");
			y += 28;
		}
	}
	gU->pOne = check(v, R(COL_L - 2, y, COL_W, 18), "Noise cancellation with one AirPod", "podsPick:", 5);
	setStr(gU->pOne, "setToolTip:", "Keeps Noise Cancellation on when only one AirPod is in your ear.");
	y += 24;
	endCard(v, y);
	y = section(v, COL_L, y + PODS_HGAP, "Volume", PI_SPEAKER);
	gU->pAdapt = check(v, R(COL_L - 2, y, COL_W, 18), "Personalized Volume", "podsPick:", 7);
	setStr(gU->pAdapt, "setToolTip:", "Adjusts the volume to the sound around you and how you listen.");
	y += 24;
	gU->pSwipeLen = popupRow(v, COL_L, y, "Volume swipe", swl, 4, "podsPick:", 33);
	setStr(gU->pSwipeLen, "setToolTip:", "Lets a swipe along the stem change the volume, with this pause between steps.");
	y += 28;
	id toneL = keep(label(v, R(COL_L - 2, y + 4, 104, 17), rowName("Tone volume"), 12.0, 0, uiRowLabelColor(), 0));
	gU->pTone = rowLbl(slider(v, R(COL_L + 104, y + 4, COL_W - 104 - 34, 17), 15.0, 100.0, "podsPick:", 8, 1), toneL);
	mBool(gU->pTone, "setContinuous:", 0);
	setStr(gU->pTone, "setToolTip:", "How loud the AirPods\xE2\x80\x99 own tones are.");
	gU->pToneTxt = keep(label(v, R(COL_L + COL_W - 32, y + 5, 34, 16), "", 11.0, 0, uiTextColor(), 1));
	y += 28;
	gU->pVolLim = popupRow(v, COL_L, y, "Volume limit", lim, 7, "podsPick:", 29);
	setStr(gU->pVolLim, "setToolTip:", "Keeps the volume below this while the AirPods play.");
	y += 28;
	if (pods_fullvol_can()) {                      /* pods20: 10.5 - 10.9; later systems do it themselves */
		char ft[200];
		gU->pFullVol = check(v, R(COL_L - 2, y, COL_W, 18), "Play at full volume", "podsPick:", 57);
		snprintf(ft, sizeof(ft), "Turns the AirPods\xE2\x80\x99 own volume all the way up, so %s\xE2\x80\x99s slider reaches full volume. "
			"A swipe on the stem moves the slider.", thisName(1));
		setStr(gU->pFullVol, "setToolTip:", ft);
		y += 24;
	} else
		gU->pFullVol = 0;
	endCard(v, y);
	CGFloat yl = y;

	y = section(v, COL_R, 14, "Sound", PI_NOTE);
	gU->pMicP = popupRow(v, COL_R, y, "Microphone", mn, 3, "podsPick:", 34);
	setStr(gU->pMicP, "setToolTip:", "Picks which AirPod\xE2\x80\x99s microphone is used.");
	y += 28;
	if (nmKind() != MON_NM_HACK) {                 /* review 2: only where there is a built-in microphone (a laptop, a Mac) */
		char km[96];
		snprintf(km, sizeof(km), "Keep using %s\xE2\x80\x99s microphone", thisName(1));
		gU->pKeepMic = check(v, R(COL_R - 2, y, COL_W, 18), km, "podsPick:", 42);   /* 3.3.2 */
		setStr(gU->pKeepMic, "setToolTip:", "Keeps the built-in microphone as the input, so the AirPods keep their full sound quality, unless you pick the AirPods microphone yourself.");
		y += 24;
	} else
		gU->pKeepMic = 0;
	gU->pSleep = check(v, R(COL_R - 2, y, COL_W, 18), "Pause when I fall asleep", "podsPick:", 36);
	setStr(gU->pSleep, "setToolTip:", "Pauses what is playing when the AirPods notice you fell asleep.");
	y += 24;
	if (paneDarwin() <= 15) {                      /* pods21: 10.12 and later use AAC with AirPods by themselves */
		gU->pQual = check(v, R(COL_R - 2, y, COL_W, 18), "Higher sound quality", "podsPick:", 20);
		setStr(gU->pQual, "setToolTip:", paneDarwin() >= 13 ?
			"Uses AAC, the better Bluetooth sound format. Asks for your password. Takes effect when they next connect." :
			"Raises the Bluetooth sound quality. Takes effect when they next connect.");
		y += 24;
	} else
		gU->pQual = 0;
	endCard(v, y);
	y = section(v, COL_R, y + PODS_HGAP, "Notices", PI_BELL);
	gU->pCard = check(v, R(COL_R - 2, y, COL_W, 18), "Battery card when they connect", "podsPick:", 28);
	setStr(gU->pCard, "setToolTip:", "Shows the battery levels on screen for four seconds. Needs the on-screen display switched on.");
	y += 24;
	gU->pConn = check(v, R(COL_R - 2, y, COL_W, 18), "Notice when they connect or go", "podsPick:", 26);
	setStr(gU->pConn, "setToolTip:", "A notice with the battery levels when the AirPods connect, and one when they go.");
	y += 24;
	gU->pLow = check(v, R(COL_R - 2, y, COL_W, 18), "Low battery", "podsPick:", 24);
	setStr(gU->pLow, "setToolTip:", "A notice at 20 % and 10 %, when the case is down to 10 %, and when charging is done.");
	y += 24;
	gU->pBud = check(v, R(COL_R - 2, y, COL_W, 18), "AirPod left out of the case", "podsPick:", 44);   /* 1529y */
	setStr(gU->pBud, "setToolTip:", "A notice when one AirPod has been out of its case and your ear for 3 minutes.");
	y += 24;
	gU->pNotices = keep(wrapped(v, R(COL_R - 2, y, COL_W + 4, 28), ""));
	y += 30;
	endCard(v, y);
	y = section(v, COL_R, y + PODS_HGAP, "Pairing and Battery", MON_ICON_RADIO);
	gU->pChgLim = check(v, R(COL_R - 2, y, COL_W, 18), "Optimized Charge Limit", "podsPick:", 58);   /* pods20 */
	setStr(gU->pChgLim, "setToolTip:", "Lets the AirPods stop charging early to keep their batteries healthy. Switch it off to charge to 100 %.");
	y += 24;
	gU->pWake = check(v, R(COL_R - 2, y, COL_W, 18), "Reconnect after sleep", "podsPick:", 41);
	setStr(gU->pWake, "setToolTip:", "Connects the AirPods again after a short sleep or a Bluetooth restart.");
	y += 24;
	{
		label(v, R(COL_R - 2, y + 5, 44, 17), rowName("Name"), 12.0, 0, uiRowLabelColor(), 0);
		id tf = keep(mRect(m0(C("NSTextField"), "alloc"), "initWithFrame:", R(COL_R + 44, y + 2, COL_W - 44 - 96, 22)));
		m1(tf, "setFont:", uiFont(UI_SMALL));
		mLong(m0(tf, "cell"), "setControlSize:", 1);
		mBool(tf, "setEditable:", 1);
		mBool(tf, "setSelectable:", 1);
		setStr(tf, "setToolTip:", DBG ? "The name the AirPods give themselves, on every device (up to 31 bytes)." :
			"The AirPods\xE2\x80\x99 name, as every device shows it.");
		setStr(m0(tf, "cell"), "setPlaceholderString:", "AirPods name");   /* 1529u2: never an empty box */
		m1(v, "addSubview:", tf);
		m0(tf, "release");
		gU->pRename = tf;
		gU->pRenameBtn = keep(button(v, R(COL_R + COL_W - 88, y, 90, 26), "Rename", "podsRename:", 0));
		setStr(gU->pRenameBtn, "setToolTip:", "Gives the AirPods the name typed here.");
	}
	y += 30;
	id sh = button(v, R(fb ? COL_R - 2 : COL_R - 8, y, 128, 26), "Share Pairing\xE2\x80\xA6", "podsShare:", 0);
	setStr(sh, "setToolTip:", "Copies this pairing to the other systems installed here, so you pair only once.");
	id bt = button(v, R(COL_R + COL_W - 108 + (fb ? 2 : 8), y, 108, 26), "Bluetooth\xE2\x80\xA6", "podsBt:", 0);
	setStr(bt, "setToolTip:", "Opens Bluetooth preferences, to pair the AirPods here.");
	y += 30;
	/* shots7f P57: Apple's own notice (10.14 and older, where this page is) */
	y += wrapFit(wrapped(v, R(COL_R - 2, y + 2, COL_W + 4, 28), "If a message says these need a newer version, close it.")) + 4;
	endCard(v, y);
	const CGFloat H = (y > yl ? y : yl) + 5 + 58;
	mRect(v, "setFrame:", R(0, 0, CONT_W, H));
	id d = button(v, R(CONT_W - 20 - 96, H - 46, 96, 28), "Done", "inAdvDone:", 0);   /* no Return key: Return belongs to the name */
	setStr(d, "setToolTip:", "Closes this sheet.");
	escTwin(v, d);
	gPodV[m] = keep(v);
	gPodS[m] = 0;                                  /* views built anew (after a preview): a new sheet too */
	ui7iAddCv(m, v);
	m0(v, "release");
}
static void podsOpt(id self, SEL _cmd, id sender) {
	int m = gMode == 2 ? 2 : 0;
	advSheet(&gPodS[m], gPodV[m], "AirPods Options");
}
/* pods7j: Listening Mode's segments, Tahoe's order: Off, Transparency, Adaptive (only
   where the AirPods have it), Noise Cancellation. Rebuilt only when that set changes. */
static void podsSegFill(PaneUI *u, int adapt) {
	static const char *nm[5] = {"", "Off", "Noise Cancellation", "Transparency", "Adaptive"};
	static const char *tip[5] = {"", "Lets the sound around you in as it is.", "Blocks the sound around you.",
		"Lets the sound around you in.", "Blends Transparency and Noise Cancellation as the sound around you changes."};
	int md[4], n = 0;
	if (!u->pModeSeg)
		return;
	md[n++] = 1;
	md[n++] = 3;
	if (adapt) md[n++] = 4;
	md[n++] = 2;
	int same = n == u->pSegN;
	for (int i = 0; same && i < n; i++)
		same = md[i] == u->pSegMode[i];
	if (same)
		return;
	CGFloat sw = (PODS_W - 8) / n;
	mLong(u->pModeSeg, "setSegmentCount:", n);
	for (int i = 0; i < n; i++) {
		CFStringRef t = CFStringCreateWithCString(0, nm[md[i]], kCFStringEncodingUTF8);
		((void (*)(id, SEL, id, long))objc_msgSend)(u->pModeSeg, S("setLabel:forSegment:"), (id)t, (long)i);
		((void (*)(id, SEL, CGFloat, long))objc_msgSend)(u->pModeSeg, S("setWidth:forSegment:"), sw, (long)i);
		if (t) CFRelease(t);
		id ic = (id)mon_icon_image(MON_ICON_NC_OFF + md[i] - 1, 14.0, 0.25);   /* Tahoe's mode icons (templates 10.5+) */
		if (ic) {
			((void (*)(id, SEL, id, long))objc_msgSend)(u->pModeSeg, S("setImage:forSegment:"), ic, (long)i);
			m0(ic, "release");
		}
		CFStringRef tp = CFStringCreateWithCString(0, tip[md[i]], kCFStringEncodingUTF8);
		((void (*)(id, SEL, id, long))objc_msgSend)(m0(u->pModeSeg, "cell"), S("setToolTip:forSegment:"), (id)tp, (long)i);
		if (tp) CFRelease(tp);
		u->pSegMode[i] = md[i];
	}
	u->pSegN = n;
}
static void podsSegPick(PaneUI *u, int mode) {   /* the segment of this mode selected, none when not known */
	for (int i = 0; i < u->pSegN; i++)
		((void (*)(id, SEL, BOOL, long))objc_msgSend)(u->pModeSeg, S("setSelected:forSegment:"), (BOOL)(u->pSegMode[i] == mode), (long)i);
}
static int ui7iIsCard(id v);
/* the Adaptive level row: under Listening Mode while Adaptive is picked; the cards below slide (ui_anim) */
static void podsAdaptRow(PaneUI *u, int show) {
	id row[5] = {u->pStrHead, u->pStrTxt, u->pStr, u->pStrLo, u->pStrHi};
	if (!u->pStr || (show != 0) == u->pAdShown)
		return;
	u->pAdShown = show != 0;
	int anim = paneSeen() && u->podsPage && !((BOOL (*)(id, SEL))objc_msgSend)(u->podsPage, S("isHidden"));   /* sel-ok: podsPage is a view (NSView isHidden 10.3) */
	for (int i = 0; i < 5; i++)
		hide(row[i], !show);
	if (u->podsPage)
		uiReflow(u->podsPage, ui7iIsCard, anim);
}
static int podsIsOutput(const PodsState *p) {   /* the default output is these AirPods (CoreAudio's device name) */
	const AudSide *a = &gA.out;
	char nm[64];
	if (a->cur < 0 || a->cur >= a->ndev)
		return 0;
	const char *d = a->devName[a->cur];
	pods_plain_name(p->name, nm, sizeof(nm));
	return (nm[0] && strstr(d, nm)) || strstr(d, "AirPods") || strstr(d, "Beats");
}
static void podsModeSeg(id self, SEL _cmd, id sender) {
	int k = (int)mGetLong(sender, "selectedSegment");
	if (gPreview)                                  /* a preview's controls change nothing */
		return;
	for (int m = 0; m < 3; m++) {
		PaneUI *u = &gUIs[m];
		if (u->pModeSeg != sender || k < 0 || k >= u->pSegN)
			continue;
		int v = u->pSegMode[k];
		PodsState p;
		pods_cmd(PODS_CMD_MODE, v);
		note(podsSentNote("Listening mode sent to the AirPods."));
		gPodsHold = CFAbsoluteTimeGetCurrent() + 3.0;
		if (podsLoad(&p))
			podsAdaptRow(u, v == 4 && pods_adaptive(&p) == 3);
		return;
	}
}
static void podsVol(id self, SEL _cmd, id sender) {
	int p = (int)(mGetDouble(sender, "doubleValue") + 0.5);
	char t[24];
	if (gPreview)
		return;
	aud_set_volume(0, p);
	snprintf(t, sizeof(t), "%d %%", p);
	for (int m = 0; m < 3; m++)
		if (gUIs[m].pVol == sender)
			setStr(gUIs[m].pVolTxt, "setStringValue:", t);
	audHold();
}
static void showMode(int m);
static void sndShow(PaneUI *u, int k);
/* pods7j (16 Dec): the AirPods menu bar item's "<name> Settings…" writes PaneOpen = "airpods" and opens
   the pane, as "menubar" / "patches": the AirPods page in front once, then "" (a value, not a removal). Simple View has
   no AirPods, so it goes to Full View, which has them. No timer: on pane open, next to paneOpenCheck. */
static void coolOpenCheck(void) {               /* ui7l: the Fan menu's Cooling Settings… */
	char s[32];
	if (mon_pref_get_str("PaneOpen", s, sizeof(s)) != 0 || strcmp(s, "cooling"))
		return;
	mon_pref_set_str("PaneOpen", "");
	if (!gCont[gMode])
		return;
	id items = m0(gCont[gMode], "tabViewItems");   /* sel-ok: gCont[] tab views: -tabViewItems 10.0 */
	long n = items ? mGetLong(items, "count") : 0;
	for (long i = 0; i < n; i++) {
		id it = mIdx(items, "objectAtIndex:", i);
		id l = it ? m0(it, "label") : 0;
		const char *c = l ? ((const char *(*)(id, SEL))objc_msgSend)(l, S("UTF8String")) : 0;
		if (c && strstr(c, "Cooling")) {
			m1(gCont[gMode], "selectTabViewItem:", it);   /* sel-ok: NSTabView -selectTabViewItem: 10.0 */
			return;
		}
	}
}
static void podsOpenCheck(id self) {
	char s[32];
	if (mon_pref_get_str("PaneOpen", s, sizeof(s)) != 0 || strcmp(s, "airpods"))
		return;
	mon_pref_set_str("PaneOpen", "");
	if (gMode == 1) {
		mon_pref_set_int("PaneView", 0);
		showMode(0);
		if (gModePopup)
			mLong(gModePopup, "selectItemAtIndex:", 0);
	}
	if (gMode == 1 || !gCont[gMode])
		return;
	PaneUI *u = &gUIs[gMode];
	if (!u->podsSeg || !u->podsPage)               /* c20: the switch can be there for AirPlay alone */
		return;
	id cv = m0(u->podsSeg, "superview");
	id items = m0(gCont[gMode], "tabViewItems");   /* sel-ok: gCont[0] / gCont[2] are NSTabView: -tabViewItems 10.0 */
	long n = items ? mGetLong(items, "count") : 0, i;
	for (i = 0; i < n; i++) {
		id it = mIdx(items, "objectAtIndex:", i);
		if (it && m0(it, "view") == cv) {
			m1(gCont[gMode], "selectTabViewItem:", it);   /* sel-ok: NSTabView -selectTabViewItem: 10.0 */
			break;
		}
	}
	if (i == n)
		return;                                    /* no AirPods tab here (10.15 and later, no AirPods support) */
	mLong(u->podsSeg, "setSelectedSegment:", 1);
	sndShow(u, 1);
	mon_pref_set_int("PaneSoundPage", 1);
}
static void podsRefresh(void) {
	static const char *earT[3] = {"in the ear", "out", "in the case"};
	static double noticeAt;
	PodsState p;
	char t[240], a[80];
	if (!gU->pName || CFAbsoluteTimeGetCurrent() < gPodsHold)
		return;
	int fresh = podsLoad(&p), up = fresh && p.link == 2;
	/* the header */
	if (fresh && p.link > 0 && p.name[0])
		pods_plain_name(p.name, t, sizeof(t));
	else if (!pods_last_name(t, sizeof(t)) || !t[0])
		snprintf(t, sizeof(t), "AirPods");
	setStr(gU->pName, "setStringValue:", t);
	if (up && p.away)                              /* pods-handoff: another Apple device has the sound */
		snprintf(t, sizeof(t), "Connected; the sound is on %s%s", p.otherKind ? "your " : "", pods_kind_name(p.otherKind));
	else if (up && p.signal == 1)
		snprintf(t, sizeof(t), "Connected to %s, weak signal", thisName(0));
	else if (up)
		snprintf(t, sizeof(t), "Connected to %s", thisName(0));
	else if (!fresh && p.link >= 1)
		snprintf(t, sizeof(t), "The menu bar app is not running");
	else if (p.link == 1)
		snprintf(t, sizeof(t), "Connecting\xE2\x80\xA6");
	else if (p.link == 3)
		snprintf(t, sizeof(t), DBG ? "Refused (0x%x), retrying" : "Not answering, trying again", p.err);
	else if (p.link == 4)
		snprintf(t, sizeof(t), "Connected, not paired here");   /* 3.3 */
	else if (p.link == 5)
		snprintf(t, sizeof(t), "Connected, sound only for now");   /* pods-handoff */
	else if (p.link == -1)
		snprintf(t, sizeof(t), "No Bluetooth support on this system");
	else
		snprintf(t, sizeof(t), fresh && p.paired == 0 ? "Not paired with %s" : "%s", fresh && p.paired == 0 ? thisName(0) : fresh || p.stamp ? "Not connected" : idN("Start the AspireSMC menu bar app"));   /* 1529y: never while it runs */
	setStr(gU->pLink, "setStringValue:", t);
	t[0] = 0;
	if (up && p.model[0]) {                        /* shots7f P29: "AirPods Pro 3 (A3064)" */
		char mn[64];
		podsModelName(p.model, mn, sizeof(mn));
		snprintf(t, sizeof(t), DBG && p.fw[0] ? "%s, firmware %s" : "%s", mn, p.fw);   /* r1: the build in Debug view (About has Version) */
	}
	if (up && p.ear[0] >= 0 && p.ear[1] >= 0 && p.ear[0] <= 2 && p.ear[1] <= 2) {
		if (p.ear[0] == p.ear[1])
			snprintf(a, sizeof(a), "both %s", earT[p.ear[0]]);
		else
			snprintf(a, sizeof(a), "one %s, one %s", earT[p.ear[0]], earT[p.ear[1]]);
		if (t[0])
			cat2(t, MID, sizeof(t));
		cat2(t, a, sizeof(t));
	}
	if (!t[0] && !(fresh && p.link > 0) && !pods_seen_text(t, sizeof(t)))   /* 26 Nov: "Last connected at 17:05: ..." */
		t[0] = 0;
	/* c18: the model, the AirPods' own software and where they are, in the name's help tag (set on a change only: a tip set
	   again every 2 s never shows); the line under the state is for "Last connected ..." */
	if (up && p.fw[0] && !DBG)
		snprintf(t + strlen(t), sizeof(t) - strlen(t), "%sversion %s", t[0] ? ", " : "", p.fw);
	{
		static char was[3][240];
		char *w = was[(gU - gUIs) % 3];
		if (strcmp(w, t)) {
			snprintf(w, sizeof(was[0]), "%s", t);
			setStr(gU->pName, "setToolTip:", up ? t : "");
		}
	}
	setStr(gU->pModel, "setStringValue:", up ? "" : t);
	for (int i = 0; i < 3; i++) {
		int ok = up && p.batt[i] >= 0;
		static const char *bn[3] = {"Left", "Right", "Case"};
		if (ok)
			snprintf(t, sizeof(t), p.chg[i] ? "%s %d %%, charging" : "%s %d %%", bn[i], p.batt[i]);
		else
			snprintf(t, sizeof(t), "%s", bn[i]);
		setStr(gU->pBarName[i], "setStringValue:", t);
		mDouble(gU->pBar[i], "setDoubleValue:", ok ? (double)(p.batt[i] > 100 ? 100 : p.batt[i]) : 0.0);
		/* 1529u2: nothing connected, no empty bars: Left / Right / Case show only while the AirPods are here */
		hide(gU->pBarName[i], !ok); hide(gU->pBar[i], !ok);
	}
	{   /* Connect / Disconnect */
		int on = fresh && ((p.link >= 1 && p.link <= 3) || p.link == 5), can = fresh && (on || (p.link == 0 && p.paired > 0));   /* 3.3: not 4 */
		setStr(gU->pLinkBtn, "setTitle:", on && p.away ? "Use Them Here" : on ? "Disconnect" : "Connect");
		mBool(gU->pLinkBtn, "setEnabled:", can);
	}
	/* Noise Control */
	{   /* pods7j: Listening Mode (segments for what these AirPods have) and Press and Hold to Cycle Between */
		int ad = pods_adaptive(&p);
		if (up)
			podsSegFill(gU, ad != 0);
		mBool(gU->pModeSeg, "setEnabled:", up);
		podsSegPick(gU, up ? p.mode : 0);
		static const int bit[4] = {1 << 1, 1 << 2, 1 << 3, 1 << 0};   /* Noise Cancellation, Transparency, Adaptive, Off */
		for (int i = 0; i < 4; i++) {
			int has = i == 2 ? ad != 0 : 1;
			mBool(gU->pCyc[i], "setEnabled:", up && p.cycle && has);
			mLong(gU->pCyc[i], "setState:", up && (p.cycle & bit[i]) != 0);
		}
	}
	{   /* adaptive7b: the Adaptive Audio row only where the AirPods have the level; usable in Adaptive. The slider's left
	       end is Less Noise, so it shows 100 - level (the AirPods' 100 lets the least in). */
		int ad = pods_adaptive(&p), lv = ad == 3, cur = p.strength >= 0 ? p.strength : 50;   /* 50: Apple's middle */
		id row[5] = {gU->pStrHead, gU->pStrTxt, gU->pStr, gU->pStrLo, gU->pStrHi};
		if (gStrWant >= 0 && (p.strength == gStrWant || CFAbsoluteTimeGetCurrent() - gStrWantAt > 4.0))
			gStrWant = -1;
		if (gStrWant >= 0)
			cur = gStrWant;                        /* just sent: the AirPods' answer takes a moment */
		(void)row;
		podsAdaptRow(gU, up && lv && p.mode == 4);   /* pods7j: as Tahoe, only while Adaptive is picked */
		mBool(gU->pStr, "setEnabled:", up && lv && p.mode == 4);
		if (lv)
			mDouble(gU->pStr, "setDoubleValue:", 100.0 - cur);
		if (DBG)
			snprintf(t, sizeof(t), "Level %d of 100%s%s", cur, p.strength >= 0 ? "" : " (not reported yet)",
				p.mode == 4 ? "" : "; used in Adaptive");
		else
			snprintf(t, sizeof(t), "%s", p.mode == 4 ? "How much of the sound around you Adaptive lets in" :
				"Used when Noise Control is set to Adaptive");
		setStr(gU->pStrTxt, "setStringValue:", t);
	}
	{   /* 1 on, 2 off, 0 not reported: a setting is offered once the AirPods have reported it */
		id box[4] = {gU->pCA, gU->pOne, gU->pAdapt, gU->pEarDet};
		int val[4] = {p.ca, p.oneBud, p.adaptVol, p.earDet};
		for (int i = 0; i < 4; i++) {
			mBool(box[i], "setEnabled:", up && val[i] > 0);
			mLong(box[i], "setState:", up && val[i] == 1);
		}
	}
	mBool(gU->pSleep, "setEnabled:", up && p.sleepDet > 0);
	mLong(gU->pSleep, "setState:", up && p.sleepDet == 1);
	mBool(gU->pChgLim, "setEnabled:", up && p.chgLim > 0);
	mLong(gU->pChgLim, "setState:", up && p.chgLim == 1);
	mBool(gU->pTone, "setEnabled:", up && p.tone >= 0);
	if (up && p.tone >= 0) {
		mDouble(gU->pTone, "setDoubleValue:", (double)p.tone);
		snprintf(t, sizeof(t), "%d", p.tone);
	} else
		t[0] = 0;
	setStr(gU->pToneTxt, "setStringValue:", t);
	{   /* the microphone: 0 automatic, 1 always right, 2 always left; 1529u: the pop-up lists Automatic, Left, Right */
		static const int rv[3] = {0, 2, 1};
		int ok = up && p.mic >= 0 && p.mic <= 2;
		mBool(gU->pMicP, "setEnabled:", ok);
		if (ok)
			mLong(gU->pMicP, "selectItemAtIndex:", rv[p.mic]);
	}
	/* Buttons: the stem presses are the app's */
	mLong(gU->pStem, "setState:", pods_stem_get());
	for (int i = 0; i < 3; i++) {                  /* 2.9.8, second round */
		mBool(gU->pStemAct[i], "setEnabled:", pods_stem_get());
		mLong(gU->pStemAct[i], "selectItemAtIndex:", pods_stemact_get(i + 1));
	}
	{
		static const int lim[7] = {0, 50, 60, 70, 75, 80, 90};
		int l = pods_vollimit_get(), k = 0;
		for (int i = 1; i < 7; i++)
			if (l && l >= lim[i]) k = i;
		mLong(gU->pVolLim, "selectItemAtIndex:", k);
	}
	{
		id pop[3] = {gU->pPress, gU->pHold, gU->pSwipeLen};   /* c18: the swipe's Off, or its pause (1 - 3; 1 when not reported) */
		int pv[3] = {p.press, p.hold, p.volSwipe < 1 ? -1 : p.volSwipe != 1 ? 0 : p.swipeLen >= 1 ? p.swipeLen : 1};
		for (int i = 0; i < 3; i++) {
			int ok = up && pv[i] >= 0 && pv[i] <= (i == 2 ? 3 : 2);
			mBool(pop[i], "setEnabled:", ok);
			if (ok)
				mLong(pop[i], "selectItemAtIndex:", pv[i]);
		}
	}
	{   /* pods7j: Volume (the default output's, while it is these AirPods) */
		int vo = up && gA.out.hasVol && gA.out.volSettable && podsIsOutput(&p);
		mBool(gU->pVol, "setEnabled:", vo);
		if (vo) {
			mDouble(gU->pVol, "setDoubleValue:", (double)gA.out.vol);
			snprintf(t, sizeof(t), "%d %%", gA.out.vol);
		} else
			t[0] = 0;
		setStr(gU->pVolTxt, "setStringValue:", t);
	}
	mBool(gU->pRename, "setEnabled:", up);
	mBool(gU->pRenameBtn, "setEnabled:", up);
	setStr(m0(gU->pRename, "cell"), "setPlaceholderString:", up && p.name[0] ? p.name : "AirPods name");   /* 1529u2 */
	/* the app's own settings (shared preferences: they work whether the AirPods are connected or not) */
	mLong(gU->pWake, "setState:", pods_wakeconnect_get());   /* 3.3 */
	mLong(gU->pHand, "setState:", pods_handoff_get());
	mLong(gU->pBud, "setState:", pods_budout_get());
	mLong(gU->pKeepMic, "setState:", pods_keepmic_get());   /* 3.3.2 */
	mLong(gU->pCard, "setState:", pods_card_get());
	if (gU->pQual)
		mLong(gU->pQual, "setState:", pods_quality_get());
	if (gU->pFullVol)
		mLong(gU->pFullVol, "setState:", pods_fullvol_get());
	mLong(gU->pPause, "setState:", pods_earpause_get());
	mLong(gU->pRoute, "setState:", pods_earroute_get());
	mLong(gU->pAutoP, "selectItemAtIndex:", pods_auto_get() == 0);
	mLong(gU->pLow, "setState:", pods_lowalert_get());
	mLong(gU->pConn, "setState:", pods_connnote_get());
	if (CFAbsoluteTimeGetCurrent() >= noticeAt) {    /* where a notice goes: Growl may be started or quit at any time */
		noticeAt = CFAbsoluteTimeGetCurrent() + 10.0;
		pods_notices(paneDarwin(), t, sizeof(t));
		for (int m = 0; m < 3; m++)
			if (gUIs[m].pNotices)
				setStr(gUIs[m].pNotices, "setStringValue:", t);
	}
}

static void podsPick(id self, SEL _cmd, id sender) {
	long tag = mGetLong(sender, "tag");
	int on = 0, v = 0;
	if (gPreview)                                  /* a preview's controls change nothing */
		return;
	if (tag == 3 || tag == 8)
		v = (int)(mGetDouble(sender, "doubleValue") + 0.5);
	else if ((tag >= 31 && tag <= 34) || tag == 29 || (tag >= 37 && tag <= 39) || tag == 56)
		v = (int)mGetLong(sender, "indexOfSelectedItem");   /* sel-ok: the tag test: 29, 31 - 34, 37 - 39 and 56 are pop-ups */
	else
		on = mGetLong(sender, "state") != 0;   /* sel-ok: the tag test: the sliders (3, 8) and the pop-ups are read above; what is left are check boxes (NSButton state) */
	switch (tag) {
	case 56: pods_auto_set(v == 0); note(v == 0 ? "The menu bar app connects the AirPods by itself when they are in range." :
		"The AirPods come back by themselves only when this laptop was the last thing they were connected to."); break;
	case 2: pods_cmd(PODS_CMD_CA, on); note(podsSentNote(on ? "Conversation Awareness on." : "Conversation Awareness off.")); break;
	case 3:                                        /* adaptive7b: the slider's left end (0) is Less Noise = level 100 */
		if (v <= 4 || v >= 96 || (v >= 46 && v <= 54)) {   /* podslook7b: a release near Apple's 0 / 50 / 100 settles there */
			v = v <= 4 ? 0 : v >= 96 ? 100 : 50;
			mDouble(sender, "setDoubleValue:", (double)v);
		}
		gStrWant = 100 - v;
		gStrWantAt = CFAbsoluteTimeGetCurrent();
		pods_cmd(PODS_CMD_STRENGTH, 100 - v);
		note(podsSentNote("Adaptive Audio sent to the AirPods."));
		break;
	case 57: pods_fullvol_set(on); note(on ? "The AirPods play at full volume when the slider is at the top." :
		"The AirPods keep the volume they were last set to."); break;   /* pods20 */
	case 58: pods_cmd(PODS_CMD_CHARGELIM, on); note(podsSentNote(on ? "Optimized Charge Limit on." : "Optimized Charge Limit off.")); break;
	case 5: pods_cmd(PODS_CMD_ONE_BUD, on); note(podsSentNote("Sent to the AirPods.")); break;
	case 7: pods_cmd(PODS_CMD_ADAPT_VOL, on); note(podsSentNote("Sent to the AirPods.")); break;
	case 8: pods_cmd(PODS_CMD_TONE, v); note(podsSentNote("Tone volume sent to the AirPods.")); break;
	case 20: {
		const char *ask = pods_quality_cmd(on);    /* pods21: ends in &, so the pane never waits for the password */
		pods_quality_set(on);
		if (ask)
			system(ask);
		note(paneDarwin() >= 13 ? "Enter your password. It takes effect when the AirPods next connect." :
			on ? "Higher Bluetooth sound quality: takes effect when the headphones next connect."
			: "Bluetooth sound quality back to Apple\xE2\x80\x99s default (next connection).");
		break;
	}
	case 21: pods_earpause_set(on); pods_discpause_set(on); note(on ? "What plays pauses when an AirPod is taken out or they disconnect." :
		"Taking an AirPod out no longer pauses."); break;
	case 25: pods_earroute_set(on); pods_backout_set(on); note(on ? "The sound moves to the AirPods when one goes in or they come back." :
		"The sound stays where it is when an AirPod goes in."); break;
	case 24: pods_lowalert_set(on); note(on ? "A notice when the AirPods' battery is low." : "No notice when the AirPods' battery is low."); break;
	case 26: pods_connnote_set(on); note(on ? "A notice with the battery levels each time the AirPods connect and go." :
		"No notice when the AirPods connect or go."); break;
	case 41: pods_wakeconnect_set(on); note(on ? "AirPods connected at sleep are connected again when the laptop wakes." :
		"The AirPods are not connected again after a sleep or a Bluetooth restart."); break;   /* 3.3 */
	case 47: {
		char nb[120];
		snprintf(nb, sizeof(nb), "%s keeps the AirPods until they are disconnected.", thisName(0));
		pods_handoff_set(on);
		note(on ? "The AirPods are shared with your other Apple devices." : nb);
		break;
	}
	case 44: pods_budout_set(on); note(on ? "A notice when one AirPod is left out of the case." :
		"No notice when one AirPod is left out of the case."); break;   /* 1529y */
	case 42: pods_keepmic_set(on); note(on ? "The sound input stays on the laptop\xE2\x80\x99s microphone while the AirPods are connected." :
		"The AirPods' microphone is used when OS X picks it."); break;   /* 3.3.2 */
	/* 2.9.8, second round */
	case 28: pods_card_set(on); note(on ? "The battery card shows on screen when the AirPods connect." :
		"No battery card when the AirPods connect."); break;
	case 29: {
		static const int lim[7] = {0, 50, 60, 70, 75, 80, 90};
		int l = lim[v >= 0 && v < 7 ? v : 0];
		char t[120];
		pods_vollimit_set(l);
		if (l)
			snprintf(t, sizeof(t), "Volume limit: %d %% while the AirPods play.", l);
		else
			snprintf(t, sizeof(t), "No volume limit for the AirPods.");
		note(t);
		break;
	}
	case 37: case 38: case 39: {
		char t[120];
		pods_stemact_set((int)tag - 36, v);
		snprintf(t, sizeof(t), "%s: %s.", tag == 37 ? "One press" : tag == 38 ? "Two presses" : "Three presses", pods_act_name(v));
		note(t);
		break;
	}
	/* 2.9.8: Buttons & microphone */
	case 30: pods_stem_set(on); pods_cmd(PODS_CMD_STEM, on); note(on ? "Stem presses go to the menu bar app (what each does "
		"is below)." : "Stem presses are left to OS X again."); break;
	case 31: pods_cmd(PODS_CMD_PRESS, v); note(podsSentNote("Press speed sent to the AirPods.")); break;
	case 32: pods_cmd(PODS_CMD_HOLD, v); note(podsSentNote("Press-and-hold duration sent to the AirPods.")); break;
	case 33: {                                     /* c18: Off, or the pause between steps (the app switches the swipe on with it) */
		PodsState p;
		int l = podsLoad(&p) && p.swipeLen >= 1;   /* no pause on this model: only on and off */
		if (v == 0 || !l) pods_cmd(PODS_CMD_VOL_SWIPE, v != 0);
		else pods_cmd(PODS_CMD_SWIPE_LEN, v);
		note(podsSentNote(v ? "Volume swipe sent to the AirPods." : "Volume swipe off."));
		break;
	}
	case 34: {                                     /* 1529u: the pop-up lists Automatic, Always Left, Always Right = mic 0, 2, 1 */
		static const int mv[3] = {0, 2, 1};
		v = mv[v < 0 || v > 2 ? 0 : v];
		pods_cmd(PODS_CMD_MIC, v);
		note(podsSentNote(v == 0 ? "Microphone: automatic." : v == 1 ? "Microphone: always the right AirPod." :
			"Microphone: always the left AirPod."));
		break;
	}
	case 35: pods_cmd(PODS_CMD_EAR_DET, on); note(podsSentNote(on ? "Automatic ear detection on." : "Automatic ear detection off.")); break;
	case 61: case 62: case 63: case 64: {          /* pods7j: Press and Hold to Cycle Between */
		static const int bit[4] = {1 << 1, 1 << 2, 1 << 3, 1 << 0};
		int mask = 0, n = 0;
		for (int m = 0; m < 3; m++)
			for (int i = 0; i < 4; i++)
				if (gUIs[m].pCyc[i] == sender)
					for (int j = 0; j < 4; j++)
						if (gUIs[m].pCyc[j] && mGetLong(gUIs[m].pCyc[j], "state")) {   /* sel-ok: pCyc[] are check() check boxes / NSSwitch */
							mask |= bit[j];
							n++;
						}
		if (n < 2) {
			mLong(sender, "setState:", 1);   /* sel-ok: tags 61 - 64 are the pCyc[] check boxes / NSSwitch (check()) */
			note("Press and hold needs at least two modes to cycle between.");
			return;
		}
		pods_cmd(PODS_CMD_CYCLE, mask);
		note(podsSentNote("Press-and-hold modes sent to the AirPods."));
		break;
	}
	case 36: pods_cmd(PODS_CMD_SLEEP, on); note(podsSentNote(on ? "The AirPods pause media when you fall asleep." :
		"Sleep detection off.")); break;
	default: return;
	}
	gPodsHold = CFAbsoluteTimeGetCurrent() + (tag < 20 || (tag >= 31 && tag <= 36) ||
		(tag >= 61 && tag <= 64) || tag == 58 ? 3.0 : 0.0);   /* pods7j: 61 - 64 */
}
/* 2.9.8: Share Pairing (the script in the pane's Resources) */
static int shScript(char *p, size_t n) {
	CFStringRef nm = CFStringCreateWithCString(0, SHARE_SCRIPT, kCFStringEncodingUTF8);
	CFStringRef t = CFStringCreateWithCString(0, "command", kCFStringEncodingUTF8);
	id path = (nm && t) ? m2(m0(gSelf, "bundle"), "pathForResource:ofType:", (id)nm, (id)t) : 0;
	if (nm) CFRelease(nm);
	if (t) CFRelease(t);
	return path && CFStringGetCString((CFStringRef)path, p, (CFIndex)n, kCFStringEncodingUTF8);
}
/* 7d: Option-click (and 2.9.8 - 7c's plain click): in Terminal, where it asks for the password itself */
static void podsShareTerm(void) {
	char p[1024];
	if (!shScript(p, sizeof(p)) || !openWith(p, "Terminal"))
		done(DBG ? "Share Pairing could not be started (" SHARE_SCRIPT ".command is missing from the pane)." :
			idN("Share Pairing could not be started. Install AspireSMC again."));   /* r1: the file's name in Debug view */
	else
		done("Share Pairing runs in Terminal: it lists the AirPods each system on this laptop knows, then asks what to copy.");
}

/* ---- 7d (on request): the Share Pairing sheet. The script's window mode (EFI5920G_GUI=1, its header has the contract) runs as
   root once per sheet: "session" lists, waits for the answer, then copies, so the password is asked for once.
     main thread                          background NSThread (shareThread:)        root (osascript's do shell script)
     shareStart: folder, FIFOs o and a,   popen: /bin/sh holds o open, starts       script session > o: @@ lines,
     the AppleScript file, the thread     osascript in the background, reads o,     then waits on a for the answer
     shareLine: each line from o  <------ one line at a time, until "@@OSA <rc>"
     Share / Cancel: printf ... 1<>a  ------------------------------------------>   copy (or nothing), @@ lines on o
   o and a are opened read-write where they must not block (a FIFO opened so never waits for the other side), so no
   end can hang the pane: the thread ends with osascript, the root side after its answer or 30 minutes. */
#define SH_SYS 12
#define SH_DEV 24
typedef struct { char root[256], name[200]; } ShSys;
typedef struct { char addr[18], name[128], fp[SH_SYS][8]; } ShDev;
static ShSys gShSys[SH_SYS];
static ShDev gShDev[SH_DEV];
static int gShSysN, gShDevN;
static int gShDevAt[SH_DEV], gShFromAt[SH_SYS], gShToAt[SH_SYS + 1];   /* pop-up item -> device / system (-1: all) */
static id gShSheet, gShPop[3], gShBar, gShStatus, gShCancel, gShGo;
static int gShShown;                              /* the sheet is on the window */
enum { SH_IDLE, SH_READING, SH_READY, SH_COPYING, SH_DONE };
static int gShState, gShBusy, gShCancelled, gShRestart, gShFailed, gShSteps;
static char gShDir[64], gShCmd[3000], gShFail[300], gShBad[900];
static const char *gShOk[SH_SYS], *gShSame[SH_SYS];   /* names (gShSys) of the systems copied to / already the same */
static int gShOkN, gShSameN;
extern int getpid(void);
extern int atoi(const char *s);

static int shAddrOk(const char *a) {               /* aa-bb-cc-dd-ee-ff, lower-case hex: as the script prints it */
	if (strlen(a) != 17)
		return 0;
	for (int i = 0; i < 17; i++)
		if (i % 3 == 2 ? a[i] != '-' : !((a[i] >= '0' && a[i] <= '9') || (a[i] >= 'a' && a[i] <= 'f')))
			return 0;
	return 1;
}
static int shPods(const ShDev *d) {               /* AirPods and Beats first in the Device pop-up, as in Terminal */
	for (const char *p = d->name; *p; p++) {
		char b[8];
		int k;
		for (k = 0; k < 7 && p[k]; k++)
			b[k] = (char)(p[k] >= 'A' && p[k] <= 'Z' ? p[k] + 32 : p[k]);
		b[k] = 0;
		if (!strncmp(b, "airpods", 7) || !strncmp(b, "beats", 5))
			return 1;
	}
	return 0;
}
static int shQuote(char *o, size_t n, const char *v) {   /* v in single quotes for /bin/sh; 0 when it does not fit */
	size_t k = 0;
	if (n < 3)
		return 0;
	o[k++] = '\'';
	for (; *v; v++) {
		if (k + 6 >= n)
			return 0;
		if (*v == '\'') {
			memcpy(o + k, "'\\''", 4);
			k += 4;
		} else
			o[k++] = *v;
	}
	o[k++] = '\'';
	o[k] = 0;
	return 1;
}
/* "do shell script "<cmd>" with administrator privileges" in ASCII only: Tiger's osascript reads a script file as
   MacRoman, so a command with bytes over 0x7F runs as  eval "$(printf '<those bytes as \ooo>')"  (patch_async's
   rootSource, the same steps) */
static int shSource(const char *cmd, char *src, size_t n) {
	size_t o = 0;
	int hi = 0;
	for (const unsigned char *p = (const unsigned char *)cmd; *p; p++)
		hi |= *p >= 0x80;
#define SH_PUT(c) do { if (o + 40 >= n) return 0; src[o++] = (c); } while (0)
#define SH_AS(c) do { char c_ = (c); if (c_ == '"' || c_ == '\\') SH_PUT('\\'); SH_PUT(c_); } while (0)
	for (const char *p = "do shell script \""; *p; p++)
		SH_PUT(*p);
	if (hi)
		for (const char *p = "eval \"$(printf '"; *p; p++)
			SH_AS(*p);
	for (const unsigned char *p = (const unsigned char *)cmd; *p; p++) {
		if (!hi)
			SH_AS(*p);
		else if (*p >= 0x80) {
			SH_AS('\\');
			SH_AS('0' + (*p >> 6));
			SH_AS('0' + ((*p >> 3) & 7));
			SH_AS('0' + (*p & 7));
		} else if (*p == '\\' || *p == '%') {
			SH_AS(*p);
			SH_AS(*p);
		} else if (*p == '\'') {
			for (const char *q = "'\\''"; *q; q++)
				SH_AS(*q);
		} else
			SH_AS(*p);
	}
	if (hi)
		for (const char *p = "')\""; *p; p++)
			SH_AS(*p);
	for (const char *p = "\" with administrator privileges"; *p; p++)
		SH_PUT(*p);
	src[o] = 0;
#undef SH_AS
#undef SH_PUT
	return 1;
}
/* ui7m-c5: a run's private /tmp folder goes (the FIFOs o and a, the script, its err): unlink + rmdir, no process */
extern int rmdir(const char *path);
static void c5RmTmp(const char *d) {
	static const char *n[] = {"o", "a", "err", "s.applescript", "s.command", "ro", "rc", "cmd.sh", "run.command", 0};
	static const char *dn[] = {"ran", "up", "g", 0};   /* rootterm2's marks are folders */
	char p[300];
	if (!d || strncmp(d, "/tmp/", 5) || strstr(d, ".."))
		return;
	for (int i = 0; n[i]; i++) {
		snprintf(p, sizeof(p), "%s/%s", d, n[i]);
		unlink(p);
	}
	for (int i = 0; dn[i]; i++) {
		snprintf(p, sizeof(p), "%s/%s", d, dn[i]);
		rmdir(p);
	}
	rmdir(d);
}
/* the answer to the root side, on the FIFO a (opened read-write: never waits, even if nobody reads any more) */
static void shSend(const char *dev, const char *from, const char *to) {   /* ui7m-c5: written here, no printf process */
	char c[1400], p[120];
	int n = -1;
	if (!gShDir[0])
		return;
	if (dev && from && to && !strchr(dev, '\n') && !strchr(from, '\n') && !strchr(to, '\n'))
		n = snprintf(c, sizeof(c), "copy\n%s\n%s\n%s\n", dev, from, to);   /* one value a line (the script's reads) */
	if (n < 0 || n >= (int)sizeof(c))
		snprintf(c, sizeof(c), "cancel\n");
	snprintf(p, sizeof(p), "%s/a", gShDir);
	FILE *f = fopen(p, "r+");                      /* read-write, as the shell's 1<>: a FIFO opened so never waits */
	if (f) {
		fputs(c, f);
		fclose(f);
	}
}
static void shBarSet(int show, int busy, double v) {
	if (!gShBar)
		return;
	mBool(gShBar, "setHidden:", !show);
	mBool(gShBar, "setIndeterminate:", busy);
	if (show && busy)
		m1(gShBar, "startAnimation:", (id)0);
	else
		m1(gShBar, "stopAnimation:", (id)0);   /* no animation while nothing is being done */
	if (!busy)
		mDouble(gShBar, "setDoubleValue:", v);
}
static void shStatus(const char *t) {
	setStr(gShStatus, "setStringValue:", t);
	setStr(gShStatus, "setToolTip:", t);
}
static void shButtons(void) {                     /* Cancel and Share (Done at the end), equal widths, right-aligned */
	const CGFloat W = 460, H = 326;
	setStr(gShGo, "setTitle:", gShState == SH_DONE ? "Done" : "Share");
	setStr(gShGo, "setToolTip:", gShState == SH_DONE ? "Closes this sheet." : "Copies the pairing to the systems picked above.");
	mBool(gShCancel, "setHidden:", gShState == SH_DONE);
	mBool(gShCancel, "setEnabled:", gShState == SH_READING || gShState == SH_READY);
	NSRect a = uiFrame(gShCancel), b = uiFrame(gShGo);
	a.size.width = b.size.width = 96;
	mRect(gShCancel, "setFrame:", a);
	mRect(gShGo, "setFrame:", b);
	CGFloat w = uiFit(gShCancel), w2 = uiFit(gShGo);
	if (w2 > w)
		w = w2;
	if (w < 96)
		w = 96;
	mRect(gShGo, "setFrame:", R(W - 18 - w, H - 40, w, 28));              /* as Custom Preview's: 4 pt between frames */
	mRect(gShCancel, "setFrame:", R(W - 22 - 2 * w, H - 40, w, 28));
}
static void shJoin(char *b, size_t n, const char **nm, int k) {   /* "A", "A and B", "A, B and C" */
	size_t l = 0;
	b[0] = 0;
	for (int i = 0; i < k && l < n; i++)
		l += (size_t)snprintf(b + l, n - l, "%s%s", i == 0 ? "" : i == k - 1 ? " and " : ", ", nm[i]);
}
static int shDevSel(void) {
	long i = gShPop[0] ? mGetLong(gShPop[0], "indexOfSelectedItem") : -1;
	return i >= 0 && i < gShDevN ? gShDevAt[i] : -1;
}
static int shFromSel(void) {
	long i = gShPop[1] ? mGetLong(gShPop[1], "indexOfSelectedItem") : -1;
	return i >= 0 && i < SH_SYS ? gShFromAt[i] : -1;
}
static int shToSel(void) {                         /* -1: all the others, -2: nothing */
	long i = gShPop[2] ? mGetLong(gShPop[2], "indexOfSelectedItem") : -1;
	return i >= 0 && i <= SH_SYS ? gShToAt[i] : -2;
}
/* one pop-up item, always exactly one (review 7d-v): the item's index is what maps back to the device or system, so
   NSPopUpButton's addItemWithTitle: will not do. It drops an item whose title is already there (a volume named "this
   system", or two long names cut alike) and setStr skips a title that is not UTF-8 (a name cut inside a letter), and
   either would shift every later item: Share would then copy to a system that was not picked. NSMenu keeps both. */
static void shAdd(id pop, const char *t) {
	char b[300];
	size_t n;
	snprintf(b, sizeof(b), "%s", t && t[0] ? t : "?");
	n = strlen(b);
	if (n) {                                       /* a letter cut short at the end (snprintf into name[]): drop it */
		size_t i = n;
		while (i > 0 && ((unsigned char)b[i - 1] & 0xC0) == 0x80)
			i--;
		if (i > 0 && (unsigned char)b[i - 1] >= 0xC0) {
			unsigned char c = (unsigned char)b[i - 1];
			size_t want = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : 2;
			if (n - (i - 1) < want)
				b[i - 1] = 0;
		}
	}
	CFStringRef s = CFStringCreateWithCString(0, b, kCFStringEncodingUTF8);
	if (!s)
		s = CFStringCreateWithCString(0, b, 0);    /* kCFStringEncodingMacRoman: never refused */
	CFStringRef e = CFStringCreateWithCString(0, "", kCFStringEncodingUTF8);
	id menu = m0(pop, "menu");
	if (s && e && menu)
		((id (*)(id, SEL, id, SEL, id))objc_msgSend)(menu, S("addItemWithTitle:action:keyEquivalent:"), (id)s, (SEL)0, (id)e);
	if (s)
		CFRelease(s);
	if (e)
		CFRelease(e);
}
static void shFillTo(void) {
	int d = shDevSel(), f = shFromSel(), n = 0;
	m0(gShPop[2], "removeAllItems");
	if (d >= 0 && f >= 0) {
		if (gShSysN > 2) {
			shAdd(gShPop[2], "All other systems");
			gShToAt[n++] = -1;
		}
		for (int s = 0; s < gShSysN; s++)
			if (s != f && gShSys[s].name[0]) {
				shAdd(gShPop[2], gShSys[s].name);
				gShToAt[n++] = s;
			}
	}
	if (n)
		mLong(gShPop[2], "selectItemAtIndex:", 0);
	mBool(gShPop[2], "setEnabled:", gShState == SH_READY && n > 0);
}
static void shFillFrom(void) {
	int d = shDevSel(), n = 0, pick = 0;
	m0(gShPop[1], "removeAllItems");
	for (int s = 0; d >= 0 && s < gShSysN; s++)
		if (gShDev[d].fp[s][0] && gShSys[s].name[0]) {
			if (!strcmp(gShSys[s].root, "/"))
				pick = n;                          /* this system first, when it has the device */
			shAdd(gShPop[1], gShSys[s].name);
			gShFromAt[n++] = s;
		}
	if (n)
		mLong(gShPop[1], "selectItemAtIndex:", pick);
	mBool(gShPop[1], "setEnabled:", gShState == SH_READY && n > 0);
	shFillTo();
}
static void shSync(void) {                         /* what Share will do, and whether there is anything to do */
	char b[700] = "";
	int d = shDevSel(), f = shFromSel(), t = shToSel(), k = 0, here = 0;
	if (gShState != SH_READY)
		return;
	if (!gShDevN)
		snprintf(b, sizeof(b), "No paired Bluetooth devices were found on the systems of this laptop.");
	else if (gShSysN < 2)
		snprintf(b, sizeof(b), "Only this system was found. A system on a disk that is not mounted is not listed: mount it "
			"in Disk Utility, then try again.");
	else if (d >= 0 && f >= 0 && t != -2) {
		char who[600];
		const char *nm[SH_SYS];
		for (int s = 0; s < gShSysN; s++)
			if (s != f && (t == -1 || t == s) && strcmp(gShDev[d].fp[s], gShDev[d].fp[f])) {
				nm[k++] = gShSys[s].name;
				here |= !strcmp(gShSys[s].root, "/");
			}
		shJoin(who, sizeof(who), nm, k);
		if (!k)
			snprintf(b, sizeof(b), t == -1 ? "Every other system already has this pairing." :
				"That system already has this pairing.");
		else
			snprintf(b, sizeof(b), "Copies the pairing to %s.%s", who, here ? " Restart afterwards to use it in this system." : "");
	}
	shStatus(b);
	mBool(gShGo, "setEnabled:", k > 0);
}
static void shFill(void) {                         /* the list is in: the pop-ups */
	int n = 0, pick = -1;
	m0(gShPop[0], "removeAllItems");
	for (int pass = 0; pass < 2; pass++)
		for (int i = 0; i < gShDevN; i++)
			if (shPods(&gShDev[i]) == !pass) {
				char t[200];
				int dup = 0;
				for (int j = 0; j < gShDevN; j++)
					dup |= j != i && !strcmp(gShDev[j].name, gShDev[i].name);
				if (!gShDev[i].name[0])
					snprintf(t, sizeof(t), "Unnamed device (%s)", gShDev[i].addr);
				else if (dup)                          /* pop-up titles must differ */
					snprintf(t, sizeof(t), "%s (%s)", gShDev[i].name, gShDev[i].addr);
				else
					snprintf(t, sizeof(t), "%s", gShDev[i].name);
				shAdd(gShPop[0], t);
				gShDevAt[n] = i;
				for (int s = 0; pick < 0 && s < gShSysN; s++)   /* the first one some system lacks or holds differently */
					if (gShDev[i].fp[s][0] == 0 || strcmp(gShDev[i].fp[s], gShDev[i].fp[0]))
						pick = n;
				n++;
			}
	if (n)
		mLong(gShPop[0], "selectItemAtIndex:", pick < 0 ? 0 : pick);
	mBool(gShPop[0], "setEnabled:", n > 0);
	shFillFrom();
	shSync();
}
static void shSetState(int st) {
	gShState = st;
	if (st != SH_READY)
		for (int i = 0; i < 3; i++)
			mBool(gShPop[i], "setEnabled:", 0);
	shBarSet(st == SH_READING || st == SH_COPYING, st == SH_READING, 0);
	mBool(gShGo, "setEnabled:", st == SH_DONE);    /* when ready, shSync says whether there is anything to share */
	shButtons();
}
static void shSheetClose(void) {
	if (!gShSheet || !gShShown)
		return;
	gShShown = 0;
	shBarSet(0, 0, 0);
	m1(m0(C("NSApplication"), "sharedApplication"), "endSheet:", gShSheet);
	m1(gShSheet, "orderOut:", (id)0);
}
static void shSheetBuild(void) {
	const CGFloat W = 460, H = 326;
	static const char *lab[3] = {"Device:", "Copy from:", "Copy to:"};
	static const char *act[3] = {"shareDev:", "shareFrom:", "shareTo:"};
	static const char *tip[3] = {"Picks the headphones, mouse or keyboard whose pairing is copied.",
		"Picks the system where it works now: the one it was paired with last.",
		"Picks the systems that get the pairing."};
	if (gShSheet)
		return;
	id v = flipView(R(0, 0, W, H));
	uiCtlCompact(v);                               /* r1 (pane-new#3): 26: as compact as the pane's own */
	label(v, R(20, 16, W - 40, 18), "Share Pairing", 13.0, 1, uiTextColor(), 0);
	wrapped(v, R(20, 38, W - 40, 40), "Copy a pairing that works to the other systems here, so you pair only once.");
	for (int k = 0; k < 3; k++) {
		label(v, R(20, 90 + k * 32, 92, 17), lab[k], 12.0, 0, uiSecondaryColor(), 1);
		gShPop[k] = popup(v, R(118, 86 + k * 32, W - 138, 24), 0, 0, act[k], 0);
		setStr(gShPop[k], "setToolTip:", tip[k]);
	}
	gShBar = keep(mRect(m0(C("NSProgressIndicator"), "alloc"), "initWithFrame:", R(20, 186, W - 40, 20)));
	mLong(gShBar, "setStyle:", 0);                 /* NSProgressIndicatorBarStyle */
	mDouble(gShBar, "setMinValue:", 0.0);
	mDouble(gShBar, "setMaxValue:", 100.0);
	m1(v, "addSubview:", gShBar);
	gShStatus = keep(label(v, R(20, 210, W - 40, 56), "", 11.0, 0, uiTextColor(), 0));
	mLong(m0(gShStatus, "cell"), "setLineBreakMode:", 0);   /* NSLineBreakByWordWrapping: up to four lines */
	mBool(m0(gShStatus, "cell"), "setWraps:", 1);
	mRect(gShStatus, "setFrame:", R(20, 210, W - 40, 56));
	gShCancel = keep(button(v, R(W - 214, H - 40, 96, 28), "Cancel", "shareCancel:", 0));
	setStr(gShCancel, "setKeyEquivalent:", "\x1b");
	setStr(gShCancel, "setToolTip:", "Closes this sheet and copies nothing.");
	gShGo = keep(button(v, R(W - 114, H - 40, 96, 28), "Share", "shareGo:", 0));
	setStr(gShGo, "setKeyEquivalent:", "\r");
	gShSheet = ((id (*)(id, SEL, NSRect, unsigned long, unsigned long, BOOL))objc_msgSend)(m0(C("NSPanel"), "alloc"),
		S("initWithContentRect:styleMask:backing:defer:"), R(0, 0, W, H), 1UL, 2UL, 1);
	mBool(gShSheet, "setReleasedWhenClosed:", 0);
	setStr(gShSheet, "setTitle:", "Share Pairing");
	m1(gShSheet, "setContentView:", v);
	m0(v, "release");
}
static void shSheetOpen(void) {
	id win = gMain ? m0(gMain, "window") : 0;
	gShShown = 1;
	if (win)
		((void (*)(id, SEL, id, id, id, SEL, void *))objc_msgSend)(m0(C("NSApplication"), "sharedApplication"),
			S("beginSheet:modalForWindow:modalDelegate:didEndSelector:contextInfo:"), gShSheet, win, (id)0, (SEL)0, (void *)0);
	else {
		m0(gShSheet, "center");
		m1(gShSheet, "makeKeyAndOrderFront:", (id)0);
	}
}
static void shReset(void) {
	memset(gShSys, 0, sizeof(gShSys));
	memset(gShDev, 0, sizeof(gShDev));
	gShSysN = gShDevN = gShCancelled = gShRestart = gShFailed = gShSteps = 0;
	gShFail[0] = gShBad[0] = 0;
	gShOkN = gShSameN = 0;
}
static void shResult(void) {                       /* the end of a copy: what happened, in the sheet and the bottom line */
	char b[1600], ok[700], same[700];
	size_t l = 0;
	b[0] = 0;
	shJoin(ok, sizeof(ok), gShOk, gShOkN);
	shJoin(same, sizeof(same), gShSame, gShSameN);
	if (gShOkN)
		l += (size_t)snprintf(b + l, sizeof(b) - l, "Copied to %s.%s", ok,
			gShBad[0] ? "" : gShRestart ? " Restart to use it in this system; elsewhere it connects without pairing again." :
			" It connects there without pairing again.");
	else if (gShSameN && !gShBad[0])
		l += (size_t)snprintf(b + l, sizeof(b) - l, "Nothing to change: %s already had this pairing.", same);
	if (gShBad[0] && l < sizeof(b))
		l += (size_t)snprintf(b + l, sizeof(b) - l, "%s%s%s", l ? " " : "", gShBad,
			gShRestart && gShOkN ? " Restart to use it in this system." : "");
	if (!b[0])
		snprintf(b, sizeof(b), "%s", gShFail[0] ? gShFail : "Share Pairing stopped before it finished; the details are in the log.");
	shSetState(SH_DONE);
	shStatus(b);
	mBool(gShGo, "setEnabled:", 1);
	done(b);
}
/* one line from the script (or "@@OSA <rc>" when osascript is done): main thread */
static void shEnd(int rc);
static void shLine(char *l) {
	char *f[6] = {0};
	int k = 0;
	f[k++] = l;
	for (char *p = l; *p && k < 6; p++)
		if (*p == '\t') {
			*p = 0;
			f[k++] = p + 1;
		}
	if (!strcmp(f[0], "@@SYSTEM") && k >= 5) {
		int n = atoi(f[1]);
		if (n >= 1 && n <= SH_SYS && f[2][0] == '/') {
			snprintf(gShSys[n - 1].root, sizeof(gShSys[0].root), "%s", f[2]);
			snprintf(gShSys[n - 1].name, sizeof(gShSys[0].name), "%s", f[4]);
			if (n > gShSysN)
				gShSysN = n;
		}
	} else if (!strcmp(f[0], "@@DEVICE") && k >= 3) {
		if (gShDevN < SH_DEV && shAddrOk(f[1])) {
			snprintf(gShDev[gShDevN].addr, sizeof(gShDev[0].addr), "%s", f[1]);
			snprintf(gShDev[gShDevN].name, sizeof(gShDev[0].name), "%s", f[2]);
			gShDevN++;
		}
	} else if (!strcmp(f[0], "@@KEY") && k >= 4) {
		int n = atoi(f[2]);
		for (int i = 0; i < gShDevN; i++)
			if (!strcmp(gShDev[i].addr, f[1]) && n >= 1 && n <= SH_SYS)
				snprintf(gShDev[i].fp[n - 1], sizeof(gShDev[0].fp[0]), "%s", f[3][0] ? f[3] : "?");
	} else if (!strcmp(f[0], "@@DONE list")) {
		if (gShCancelled || !gShShown) {           /* Cancel was clicked while it read: the answer is no */
			shSend(0, 0, 0);
			return;
		}
		shSetState(SH_READY);
		shFill();
	} else if (!strncmp(f[0], "@@STEP ", 7) && gShState == SH_COPYING) {
		int a = 0, b = 0;
		if (sscanf(f[0] + 7, "%d/%d", &a, &b) == 2 && a >= 1 && b >= a) {
			char *w = strchr(f[0] + 7, ' ');
			gShSteps = b;
			shBarSet(1, 0, 100.0 * (a - 1) / b);
			if (w)
				shStatus(w + 1);                       /* "Copying to OS X 10.9.5 (Mavericks)" */
		}
	} else if (!strcmp(f[0], "@@RESULT") && k >= 5 && gShState == SH_COPYING) {
		int s = -1;
		for (int i = 0; i < gShSysN; i++)
			if (!strcmp(gShSys[i].root, f[2]))
				s = i;
		if (s >= 0 && !strcmp(f[1], "copied") && gShOkN < SH_SYS)
			gShOk[gShOkN++] = gShSys[s].name;
		else if (s >= 0 && !strcmp(f[1], "same") && gShSameN < SH_SYS)
			gShSame[gShSameN++] = gShSys[s].name;
		else {
			size_t l = strlen(gShBad);
			snprintf(gShBad + l, sizeof(gShBad) - l, "%sNot copied to %s: %s", l ? " " : "", f[3],
				f[4][0] ? f[4] : "something went wrong there.");
			gShFailed++;
		}
		if (gShSteps > 0)
			shBarSet(1, 0, 100.0 * (gShOkN + gShSameN + gShFailed) / gShSteps);
	} else if (!strcmp(f[0], "@@RESTART"))
		gShRestart = 1;
	else if (!strncmp(f[0], "@@DONE ", 7) && gShState == SH_COPYING)
		shResult();
	else if (!strncmp(f[0], "@@FAIL ", 7)) {
		snprintf(gShFail, sizeof(gShFail), "%s", f[0] + 7);
		if (gShState == SH_COPYING)
			shResult();
	} else if (!strncmp(f[0], "@@OSA ", 6))
		shEnd(atoi(f[0] + 6));
}
static void shEnd(int rc) {                        /* osascript is done (the root side too): the folder goes */
	char e[400] = "", c[120];
	int nopw = 0;
	snprintf(c, sizeof(c), "%s/err", gShDir);
	FILE *f = gShDir[0] ? fopen(c, "r") : 0;
	if (f) {
		while (fgets(e, sizeof(e), f))
			nopw |= strstr(e, "(-128)") != 0;          /* User canceled */
		fclose(f);
	}
	if (gShDir[0])
		c5RmTmp(gShDir);                           /* ui7m-c5: no rm process on the main thread */
	gShDir[0] = 0;
	gShBusy = 0;
	if (!gShShown)
		return;
	if (gShState == SH_READING) {
		if (nopw) {
			shSheetClose();
			note("Share Pairing cancelled: no password was given.");
			return;
		}
		shSetState(SH_DONE);
		snprintf(e, sizeof(e), "%s", gShFail[0] ? gShFail : "The pairings could not be read.");
		shStatus(e);
		done(e);
	} else if (gShState == SH_READY) {             /* it gave up waiting (30 minutes) */
		shSetState(SH_DONE);
		shStatus("This waited too long, so nothing was changed. Click Done, then Share Pairing again.");
	} else if (gShState == SH_COPYING)
		shResult();
}
static void shareLineM(id self, SEL _cmd, id str) {
	char b[2048];
	if (str && CFStringGetCString((CFStringRef)str, b, sizeof(b), kCFStringEncodingUTF8))
		shLine(b);
}
static void shPost(const char *l) {                /* background thread -> main thread, one line, waiting for it */
	CFStringRef s = CFStringCreateWithCString(0, l, kCFStringEncodingUTF8);
	if (!s)
		s = CFStringCreateWithCString(0, l, 0);    /* kCFStringEncodingMacRoman: never refused */
	if (!s)
		return;
	((void (*)(id, SEL, SEL, id, BOOL))objc_msgSend)(gSelf, S("performSelectorOnMainThread:withObject:waitUntilDone:"),
		S("shareLine:"), (id)s, 1);
	CFRelease(s);
}
static void shareThread(id self, SEL _cmd, id arg) {
	id pool = m0(m0(C("NSAutoreleasePool"), "alloc"), "init");
	char line[2048];
	int end = 0;
	FILE *f = popen(gShCmd, "r");
	if (f) {
		while (!end && fgets(line, sizeof(line), f)) {
			size_t n = strlen(line);
			while (n && (line[n - 1] == '\n' || line[n - 1] == '\r'))
				line[--n] = 0;
			if (!strncmp(line, "@@", 2))
				shPost(line);
			end = !strncmp(line, "@@OSA ", 6);
		}
		pclose(f);
	}
	if (!end)
		shPost("@@OSA -1");
	m0(pool, "release");
}
static void shareStart(void) {
	char sp[1024], cmd[3200], q[1100], hq[600], p[96];
	const char *home = getenv("HOME");
	if (gShBusy) {
		note(gShShown ? "Share Pairing is open." : "Share Pairing is still finishing: try again in a moment.");
		return;
	}
	if (access("/usr/bin/python", 1) != 0) {
		done("Share Pairing needs Python 2, which this system does not have (Apple took it out in macOS 12.3). Start "
			"an older system on this laptop and share from there: it reaches every system.");
		return;
	}
	if (!shScript(sp, sizeof(sp)) || !shQuote(q, sizeof(q), sp) || !home || home[0] != '/' || !shQuote(hq, sizeof(hq), home)) {
		done(DBG ? "Share Pairing could not be started (" SHARE_SCRIPT ".command is missing from the pane)." :
			idN("Share Pairing could not be started. Install AspireSMC again."));   /* r1 */
		return;
	}
	gShDir[0] = 0;
	for (int i = 0; i < 20 && !gShDir[0]; i++) {   /* a private folder (0700) for the two FIFOs and the script */
		snprintf(p, sizeof(p), "/tmp/aspire-share-%u-%d-%d", getuid(), getpid(), i);
		if (mkdir(p, 0700) == 0)
			snprintf(gShDir, sizeof(gShDir), "%s", p);
	}
	snprintf(cmd, sizeof(cmd), "/usr/bin/mkfifo -m 600 '%s/o' '%s/a'", gShDir, gShDir);
	int ok = gShDir[0] && system(cmd) == 0;
	if (ok) {
		/* review 7d-v: root gets a clean environment, as sudo gives the Terminal run: nothing of the user's session
		   (PYTHONPATH, exported shell functions and the like) reaches it; HOME is the user's, for the log */
		/* devslots7e: root runs a copy of the script, made in a root-only mktemp folder in /tmp (sticky: the user can
		   neither swap the folder nor the file) and checked against SHARE_MD5 (the Mac's patched script), as Collect
		   Logs checks its collectors (collector_md5.h); a mismatch runs nothing and says so in plain words. The
		   Terminal way (Option-click) runs as the user, who gives the password to the script there. */
		snprintf(cmd, sizeof(cmd), "cd / && t=$(/usr/bin/mktemp -d /tmp/aspire-share-pin.XXXXXXXX) && /bin/chmod 700 \"$t\" && "
			"/bin/cp %s \"$t/s.command\" && [ \"$(/sbin/md5 -q \"$t/s.command\" 2>/dev/null)\" = " SHARE_MD5 " ] || "
			"{ [ -n \"$t\" ] && /bin/rm -rf \"$t\"; echo '@@FAIL Share Pairing was not started: its script in the pane is not "
			"the one that came with it (it was changed or damaged). Install the pane again.' > '%s/o'; exit 1; }; "
			"/usr/bin/env -i PATH=/usr/bin:/bin:/usr/sbin:/sbin HOME=%s EFI5920G_GUI=1 "
			"EFI5920G_SHARE_ACTION=session EFI5920G_SHARE_ANSWER='%s/a' /bin/sh \"$t/s.command\" > '%s/o' 2>&1; "
			"rc=$?; /bin/rm -rf \"$t\"; exit $rc", q, gShDir, hq, gShDir, gShDir);
		ok = rtPrep(gShDir, cmd);
	}
	/* the reader: holds o open read-write (so it never sees an early end), starts osascript in the background, and
	   prints o's lines until osascript's own end line */
	if (ok)
		ok = rtFill(gShCmd, sizeof(gShCmd), "cd / || exit 1; exec 3<>@/o || exit 1; "
			"( " RT_SH "; echo OSA_END $r >&3 ) < /dev/null > /dev/null 2>&1 & "
			"while IFS= read -r l <&3; do case $l in \"OSA_END \"*) printf '\\100\\100OSA %s\\n' \"${l#OSA_END }\"; break;; esac; printf '%s\\n' \"$l\"; done",
			gShDir);
	if (!ok) {
		if (gShDir[0]) {
			snprintf(cmd, sizeof(cmd), "/bin/rm -rf '%s'", gShDir);
			system(cmd);
		}
		gShDir[0] = 0;
		done("Share Pairing could not be started.");
		return;
	}
	shReset();
	shSheetBuild();
	for (int i = 0; i < 3; i++)
		m0(gShPop[i], "removeAllItems");
	shSetState(SH_READING);
	shStatus("Your password is needed to read the pairings.");
	shSheetOpen();
	gShBusy = 1;
	((void (*)(id, SEL, SEL, id, id))objc_msgSend)(C("NSThread"), S("detachNewThreadSelector:toTarget:withObject:"),
		S("shareThread:"), gSelf, (id)0);
}
static void shareDev(id self, SEL _cmd, id sender) { shFillFrom(); shSync(); }
static void shareFrom(id self, SEL _cmd, id sender) { shFillTo(); shSync(); }
static void shareTo(id self, SEL _cmd, id sender) { shSync(); }
static void shareCancel(id self, SEL _cmd, id sender) {
	if (gShState == SH_READY)
		shSend(0, 0, 0);
	else if (gShState == SH_READING)
		gShCancelled = 1;                          /* answered "no" once the list is in (shLine) */
	else
		return;
	shSheetClose();
	note("Share Pairing cancelled: nothing was changed.");
}
static void shareGo(id self, SEL _cmd, id sender) {
	if (gShState == SH_DONE) {
		shSheetClose();
		return;
	}
	int d = shDevSel(), f = shFromSel(), t = shToSel();
	if (gShState != SH_READY || d < 0 || f < 0 || t == -2)
		return;
	shSetState(SH_COPYING);
	shStatus("Copying the pairing\xE2\x80\xA6");
	shSend(gShDev[d].addr, gShSys[f].root, t == -1 ? "all" : gShSys[t].root);
}
static void shareUnselect(void) {                 /* the pane goes away: an open sheet's answer is no */
	if (gShShown && gShState == SH_READY) {
		shSend(0, 0, 0);
		shSheetClose();
	} else if (gShShown && gShState == SH_READING) {
		gShCancelled = 1;
		shSheetClose();
	} else if (gShShown && gShState == SH_DONE)
		shSheetClose();
}
static void podsShare(id self, SEL _cmd, id sender) {
	inAdvDone(self, _cmd, sender);                 /* c18: from the Options sheet: one sheet at a time */
	if (optClick())                                /* the owner's standard: Option-click = Terminal */
		podsShareTerm();
	else
		shareStart();
}
static void podsBt(id self, SEL _cmd, id sender) {
	inAdvDone(self, _cmd, sender);
	CFStringRef p = CFStringCreateWithCString(0, "/System/Library/PreferencePanes/Bluetooth.prefPane", kCFStringEncodingUTF8);
	BOOL ok = p ? ((BOOL (*)(id, SEL, id))objc_msgSend)(m0(C("NSWorkspace"), "sharedWorkspace"), S("openFile:"), (id)p) : 0;
	if (p) CFRelease(p);
	done(ok ? "Bluetooth preferences opened: open the AirPods case, hold its button until the light blinks white, then pair "
		"(passkey 0000 if one is asked for)." : "Bluetooth preferences could not be opened.");
}
/* 2.9.8, second round: Connect / Disconnect (the menu bar app does it) */
static void podsLink(id self, SEL _cmd, id sender) {
	PodsState p;
	if (!podsLoad(&p)) {
		done(idN("Start the AspireSMC menu bar app first: it holds the AirPods link."));
		return;
	}
	if (p.link >= 1 && p.link != 4 && p.away) {    /* pods-handoff */
		pods_cmd(PODS_CMD_TAKEBACK, 0);
		done("Taking the AirPods back from your other device.");
	} else if (p.link >= 1) {
		pods_cmd(PODS_CMD_DISCONNECT, 0);
		done("Disconnecting the AirPods; connecting by themselves waits 10 minutes.");
	} else {
		pods_cmd(PODS_CMD_CONNECT, 0);
		done("Connecting the AirPods: have the case open near the laptop.");
	}
	gPodsHold = CFAbsoluteTimeGetCurrent() + 2.0;
}
static void podsRename(id self, SEL _cmd, id sender) {
	char nm[96], b[200];
	size_t i = 0, j;
	id s = m0(gU->pRename, "stringValue");
	if (!s || !CFStringGetCString((CFStringRef)s, nm, sizeof(nm), kCFStringEncodingUTF8))
		nm[0] = 0;
	while (nm[i] == ' ')
		i++;
	j = strlen(nm + i);
	while (j > 0 && nm[i + j - 1] == ' ')
		j--;
	nm[i + j] = 0;
	if (!nm[i]) {
		done("Type the new name for the AirPods first.");
		return;
	}
	PodsState p;
	if (!podsLoad(&p) || p.link != 2) {
		done("Connect the AirPods first: the name is sent to them.");
		return;
	}
	pods_rename(nm + i);
	setStr(gU->pRename, "setStringValue:", "");
	snprintf(b, sizeof(b), "New name sent to the AirPods: %s%s", nm + i, strlen(nm + i) > 31 ? " (cut to 31 bytes)" : "");
	done(b);
	gPodsHold = CFAbsoluteTimeGetCurrent() + 3.0;
}

static void radio(int dev, id sender) {
	int a = (int)mGetLong(sender, "tag");
	if (a != MON_RADIO_RESTART)                    /* shots7f P19: the switch or check box, already flipped by the click */
		a = mGetLong(sender, "state") ? MON_RADIO_ON : MON_RADIO_OFF;   /* sel-ok: sender is check()'s NSSwitch (10.15) or NSButton check box (10.0) */
	result(mon_set_radio(dev, a), a == MON_RADIO_RESTART ? "Radio restarted (off, then on)." :
		   DBG && dev == 0 ? "Done. The acer-wifi-sync daemon powers the Wi-Fi interface to match." : "Done.");   /* r1 */
	refresh(gSelf, 0, 0);
}
static void wifi(id self, SEL _cmd, id sender) { radio(0, sender); }
static void bt(id self, SEL _cmd, id sender) { radio(1, sender); }

/* r1: one help text for a reading row that rowAt() just made: on the value and on its name (rowAt adds the name right
   before the value, so the name is the view's last subview but one) */
static void rowTip(id view, id val, const char *tip) {
	id subs = m0(view, "subviews");
	long n = subs ? mGetLong(subs, "count") : 0;
	setStr(val, "setToolTip:", tip);
	if (n >= 2 && mIdx(subs, "objectAtIndex:", n - 1) == val)
		setStr(mIdx(subs, "objectAtIndex:", n - 2), "setToolTip:", tip);
}

#include "pane_gpuclk.inc"                       /* gpuclk1: Graphics speed */
/* ---- the five tabs ---- */
static void tabOverview(id v) {
	CGFloat y = section(v, COL_L, 6, "Processor", MON_ICON_CPU);
	dotAt(v, COL_L, D_CPU);
	int many = gSys.ncpu > 2, smc = smcRows();          /* 1529y */
	y = barRow(v, COL_L, y, many ? "All" : "Core 1", B_CORE0, V_CORE0, 46, 84, 70.0, 90.0);
	y = barRow(v, COL_L, y, many ? "Busiest" : "Core 2", B_CORE1, V_CORE1, 46, 84, 70.0, 90.0);
	y = graph(v, COL_L, y, 38, G_CPU, 1, 0);
	if (DBG && smc)                                /* 1529y: SMC5920G's readings, only where it is used; r1: Debug view's */
		y = row(v, COL_L, y, "Turbo (IDA)", V_TURBO);
	if (DBG && hasVal(V_MULT))                     /* shots7f P10: each only where it is read */
		y = row(v, COL_L, y, "Multiplier" MID "bus", V_MULT);
	if (DBG && hasVal(V_VOLT))
		y = row(v, COL_L, y, "Core voltage", V_VOLT);
	if (DBG && hasVal(V_THROT))
		y = row(v, COL_L, y, "Throttled", V_THROT);
	if (DBG && hasVal(V_PLIMIT))
		y = row(v, COL_L, y, "Speed limit", V_PLIMIT);
	if (hasVal(V_CPUT))
		y = row(v, COL_L, y, "Hottest" MID "Tj max", V_CPUT);
	if (DBG && cap(MON_CAP_FAN))
		y = rowAt(v, COL_L, y, "Heat guard", &gValue[V_GUARD], 70);   /* 2.9.1 */
	y = section(v, COL_L, y + 10, "Memory", MON_ICON_MEMORY);
	dotAt(v, COL_L, D_MEM);
	y = barRow(v, COL_L, y, "In use", B_MEM, V_MEMUSED, 46, 84, 80.0, 92.0);
	if (DBG) {                                     /* r1: the breakdown is Debug view's; "In use" answers it elsewhere */
	y = row(v, COL_L, y, "Wired" MID "active", V_MEM1);
	y = row(v, COL_L, y, "Inactive" MID "free", V_MEM2);
	if (paneDarwin() >= 13)                        /* shots7f P01: 10.9+ compresses memory */
		y = row(v, COL_L, y, "Compressed", V_MEMCOMP);
	y = row(v, COL_L, y, "Swap used", V_SWAP);
	}
	endCard(v, y);

	y = section(v, COL_R, 6, "Graphics", MON_ICON_GPU);
	dotAt(v, COL_R, D_GPU);
	y = barRow(v, COL_R, y, "Load", B_GPU, V_GPULOAD, 96, 64, 70.0, 90.0);   /* UI round 7: 64 (the value's room) */   /* pass 3: the same bar as Video memory's */
	if (hasVal(V_VRAM))                            /* shots7f P10: none on unified memory */
		y = barRow(v, COL_R, y, "Video memory", B_VRAM, V_VRAM, 96, 64, 85.0, 95.0);
	y = graph(v, COL_R, y, 38, G_GPU, 1, 0);
	if (smc || gpuTempHere())
		y = row(v, COL_R, y, "Temperature", V_GPUT);
	if (DBG && smc)                                /* r1: Debug view's */
		y = row(v, COL_R, y, "Clocks", V_GPUCLK);
	y = gckRow(v, y);                              /* gpuclk1 */
	if (macNoTemps())                              /* as7g: no card, no empty graph */
		endCard(v, y);
	else {
	y = section(v, COL_R, y + 10, "Temperatures", MON_ICON_TEMP);
	dotAt(v, COL_R, D_TEMP);
	y = row(v, COL_R, y, smc || (!na(gR.cpu_t[0]) && !na(gR.cpu_t[1])) ? "Processor cores" : "Processor", V_T_CORES);   /* shots7f P39 */
	if (DBG && cap(MON_CAP_EC))
		y = row(v, COL_R, y, "Processor (EC)", V_T_PROX);
	if (smc || gpuTempHere())
		y = row(v, COL_R, y, smc ? "Graphics" MID "EC" : "Graphics", V_T_GPU);
	if (hasVal(V_T_MISC))                          /* shots7f P10: "Battery" without a chipset reading */
		y = row(v, COL_R, y, smc && !na(gR.mch_t) ? "Chipset" MID "battery" : "Battery", V_T_MISC);
	y = graph(v, COL_R, y + 2, DBG && gU >= gUIs && gU < gUIs + 3 && gGck[gU - gUIs] ? 32 : 44, G_TEMP, 2, 2);   /* gpuclk1: Debug view is full with it */
	label(v, R(COL_R - 2, y - 4, COL_W + 4, 13), smc || gpuTempHere() ? "0\xE2\x80\x93" "100" DEG ": processor orange, graphics blue (dashed)" :
		"0\xE2\x80\x93" "100" DEG ": processor orange", 10.0, 0, uiSecondaryColor(), 0);   /* shots7f P20: no graphics line, no word */
	endCard(v, y + 12);
	}
	CGFloat gh = DBG && gSys.ncpu >= 2 ? graphRoom(v, y + 49, 32) : 0;
	if (gh > 0) {                                    /* graphs7b: Debug view's per-core load */
		y = section(v, COL_R, y + 22, "Load per core", MON_ICON_CPU);
		y = graphS(v, COL_R, y, gh, G_CORES, 2, 2, 100, 100);
		label(v, R(COL_R - 2, y - 4, COL_W + 4, 13), many ? "0\xE2\x80\x93" "100 %: all cores blue, busiest orange (dashed)" :
			"0\xE2\x80\x93" "100 %: core 1 blue, core 2 orange (dashed)", 10.0, 0, uiSecondaryColor(), 0);
		endCard(v, y + 12);
	}
}

static CGFloat fadeRow(id v, CGFloat x, CGFloat y);      /* 3.3.9 (pane_input.inc) */
static CGFloat cpuNameRow(id v, CGFloat x, CGFloat y);
static void graphsProbe(MonReadings *r) {          /* graphs7b: which readings this machine (or preview) has */
	if (gPreview)
		pvReadings(r);
	else
		mon_read(r);
}
/* ---- hpx7g: LaptopSMC 1.2.0 (UI-CONTRACT-hpx1). Every laptop with it: "Full speed without a battery" and the cpu-*
   readings (laptop page, Performance). HP only: the fan's target, Automatic and a speed slider (Cooling), the seven
   temperatures (Power & Cooling) and the tablet-mode switch (laptop page, Keyboard & Trackpad). A control is built only
   where the kext publishes its key; a preview publishes none. Writes: mon_lsmc_set, as the laptop page's others. */
enum { HX_NOW, HX_PH, HX_LIM, HX_TGT, HX_T0, HX_S0 = HX_T0 + 7, HX_COUNT = HX_S0 + 10 };   /* hpcare1: HX_S0, the BIOS's own sensors */
static MonLaptop gHx;
static const char *kHxPol[3] = {"Automatically", "Always", "Never"};
static const char *const kHxTemp[7] = {"Processor", "Graphics", "Outside sensor", "Board sensor", "Battery", "Charger",
	"Chipset"};
static int hxHp(void) { return gHx.loaded && !strcmp(gHx.kind, "HP"); }
static int gHxNowTip[3];                           /* r1: the state the "Now" row's help was set for, per view (-1: not yet) */
static CGFloat hxPolicyRows(id v, CGFloat y) {     /* the Performance card, under the mode */
	lsmcRead(&gHx);
	if (!gHx.cpu_ok)
		return y;
	gU->lapPol = keep(popupRow(v, COL_L, y, "Full speed without a battery", kHxPol, 3, "hxPolPick:", 0));
	setStr(gU->lapPol, "setToolTip:", "Lets the processor run at full speed when the battery is missing or worn out.");
	gU->hxAny = 1;
	y += 30;
	if (DBG) {
		y = rowAt(v, COL_L, y, "BD PROCHOT", &gU->hxV[HX_PH], 104);
		rowTip(v, gU->hxV[HX_PH], "MSR 0x1FC bit 0. Cleared: LaptopSMC turned it off. Reasserts: the firmware set it again.");
		y = rowAt(v, COL_L, y, "Limits", &gU->hxV[HX_LIM], 104);
	} else {
		y = rowAt(v, COL_L, y, "Now", &gU->hxV[HX_NOW], 104);
		gHxNowTip[gU - gUIs] = -1;                 /* hxRefresh sets its help, on a change */
	}
	return y;
}
static CGFloat hxCooling(id v, CGFloat y) {        /* the Cooling card, under the fan */
	lsmcRead(&gHx);
	if (!hxHp())
		return y;
	if (DBG && gHx.fan_tgt_ok) {                   /* r1: Debug view's */
		y = rowAt(v, COL_L, y, "Fan target", &gU->hxV[HX_TGT], 104);
		rowTip(v, gU->hxV[HX_TGT], "The fan speed the laptop is aiming for.");
		gU->hxAny = 1;
	}
	if (gHx.fan_ctl_ok) {
		gU->hxAuto = check(v, R(COL_L - 2, y + 3, COL_W, 18), "Automatic", "hxFanAuto:", 0);
		setStr(gU->hxAuto, "setToolTip:", "Lets the laptop set the fan speed by itself.");
		y += 23;
		id l = keep(label(v, R(COL_L - 2, y + 4, 104, 17), rowName("Fan speed"), 12.0, 0, uiTextColor(), 0));
		gU->hxSl = rowLbl(slider(v, R(COL_L + 104, y + 1, COL_W - 102, 21), 1000.0, 6500.0, "hxFanSlide:", 0, 0), l);
		mBool(gU->hxSl, "setContinuous:", 0);       /* one setting when the mouse lets go */
		setStr(gU->hxSl, "setToolTip:", "The fan speed, 1000 to 6500 rpm, while Automatic is off.");
		y += 26;
		gU->hxAny = 1;
	}
	return y;
}
static CGFloat hxTemps(id v, CGFloat y) {          /* Power & Cooling, right column, after Power and sleep */
	int ns = 0;                                    /* hpcare1: voltages and currents only in Debug view; istat9b: as many rows as the page has room for */
	int room = (int)(CONT_H - SUB_TOP - 8 - y - 34) / 22;
	if (room > 10) room = 10;
	for (int i = 0; i < gHx.sen_n && ns < room - gHx.temp_n; i++)
		if (DBG || gHx.sen[i].kind == 't' || gHx.sen[i].kind == 'f')
			snprintf(gU->hxSn[ns++], sizeof(gU->hxSn[0]), "%s", gHx.sen[i].name);
	if (!hxHp() || !(gHx.temp_n || ns))
		return y;
	y = section(v, COL_R, y + 10, ns ? "Sensors" : "Temperatures", MON_ICON_TEMP);
	for (int i = 0; i < 7; i++)
		if (!na(gHx.temp[i])) {
			y = rowAt(v, COL_R, y, kHxTemp[i], &gU->hxV[HX_T0 + i], 104);
			rowTip(v, gU->hxV[HX_T0 + i], "The temperature at this sensor, as the laptop reports it.");
		}
	for (int i = 0; i < ns; i++)
		y = rowAt(v, COL_R, y, gU->hxSn[i], &gU->hxV[HX_S0 + i], 150);
	gU->hxAny = 1;
	return y;
}
static void hxCareShow(const MonLaptop *l) {       /* hpcare1: the pop-up's value and the line under it */
	char b[260];
	const char *now = l->care_pend[0] ? l->care_pend : l->care;
	if (!gU->hxCare)
		return;
	for (int i = 0; i < l->care_n; i++)
		if (!strcmp(l->care_val[i], now))
			mLong(gU->hxCare, "selectItemAtIndex:", i);
	mBool(gU->hxCare, "setEnabled:", !l->care_ro);
	if (l->care_err)
		snprintf(b, sizeof(b), "The BIOS did not take the change, usually because it has a setup password. Set this in the BIOS setup (F10).");
	else if (l->care_ro)
		snprintf(b, sizeof(b), "%s: set this in the BIOS setup (F10).", l->care_name);
	else if (l->care_pend[0] && strcmp(l->care_pend, l->care))
		snprintf(b, sizeof(b), "Changes to \xE2\x80\x9C%s\xE2\x80\x9D after a restart.", l->care_pend);
	else
		snprintf(b, sizeof(b), "This is %s in HP\xE2\x80\x99s BIOS setup. The laptop keeps it in every system.", l->care_name);
	setStr(gU->hxCareT, "setStringValue:", b);
}
static void hxRefresh(void) {
	PaneUI *u = gU;
	MonLaptop *l = &gHx;
	char b[160], t[160];
	if (!u->hxAny)
		return;
	lsmcRead(l);
	if (u->lapPol && !na(l->cpu_policy) && l->cpu_policy >= 0 && l->cpu_policy <= 2)
		mLong(u->lapPol, "selectItemAtIndex:", l->cpu_policy);
	if (u->hxV[HX_NOW]) {
		const char *s = na(l->cpu_nobat) ? DASH : l->cpu_nobat ? "Full speed" : l->cpu_policy == 2 ? "Up to the laptop" :
			"Not needed";
		int st = l->cpu_nobat == 1, mi = (int)(u - gUIs);
		setStr(u->hxV[HX_NOW], "setStringValue:", s);
		if (gHxNowTip[mi] != st) {                 /* r1: on a change only (a tip set again every 2 s never shows) */
			gHxNowTip[mi] = st;
			setStr(u->hxV[HX_NOW], "setToolTip:", st ? "The processor runs at full speed. Its own heat protection still works." :
				"The laptop itself decides how fast the processor runs.");
		}
	}
	if (u->hxV[HX_PH]) {
		size_t n;
		snprintf(b, sizeof(b), "%s", na(l->cpu_bdph) ? DASH : l->cpu_bdph ? "On" : "Off");
		n = strlen(b);
		if (l->cpu_nobat == 1)
			n += (size_t)snprintf(b + n, sizeof(b) - n, MID "cleared");
		if (l->cpu_phseen == 1 && n < sizeof(b))
			n += (size_t)snprintf(b + n, sizeof(b) - n, MID "seen");
		if (!na(l->cpu_reasserts) && l->cpu_reasserts > 0 && n < sizeof(b))
			snprintf(b + n, sizeof(b) - n, MID "%d reassert%s", l->cpu_reasserts, l->cpu_reasserts == 1 ? "" : "s");
		setStr(u->hxV[HX_PH], "setStringValue:", b);   /* r1: its help is set once, with the row (hxPolicyRows) */
	}
	if (u->hxV[HX_LIM]) {
		size_t n = 0;
		b[0] = 0;
		if (!na(l->cpu_ratio))
			n += (size_t)snprintf(b + n, sizeof(b) - n, "Ratio %d", l->cpu_ratio);
		if (!na(l->cpu_pl2) && n < sizeof(b))
			n += (size_t)snprintf(b + n, sizeof(b) - n, "%sPL2 %d W", n ? MID : "", l->cpu_pl2);
		if (!na(l->cpu_limit) && n < sizeof(b))
			snprintf(b + n, sizeof(b) - n, "%s0x%04X", n ? MID : "", (unsigned)l->cpu_limit & 0xFFFFu);
		setStr(u->hxV[HX_LIM], "setStringValue:", b[0] ? b : DASH);
		if (na(l->cpu_limit))
			snprintf(t, sizeof(t), "No limit reasons on this processor (MSR 0x64F: Skylake to Comet Lake).");
		else {
			unsigned r = (unsigned)l->cpu_limit;
			snprintf(t, sizeof(t), "Limit reasons (MSR 0x64F) 0x%08X:%s%s%s%s%s", r, r & 1u ? " PROCHOT" : "", r & 2u ?
				" thermal" : "", r & 0x400u ? " PL1" : "", r & 0x800u ? " PL2" : "", r & 0xC03u ? "" : " none now");
		}
		setStr(u->hxV[HX_LIM], "setToolTip:", t);
	}
	if (u->hxV[HX_TGT]) {
		if (na(l->fan_tgt))
			snprintf(b, sizeof(b), DASH);
		else
			snprintf(b, sizeof(b), "%d rpm", l->fan_tgt);
		setStr(u->hxV[HX_TGT], "setStringValue:", b);
	}
	if (u->hxAuto) {
		int manual = !na(l->fan_set) && l->fan_set > 0;
		mLong(u->hxAuto, "setState:", !manual);
		if (u->hxSl) {
			int v = manual ? l->fan_set : na(l->fan_rpm) ? 3000 : l->fan_rpm;   /* automatic: where the fan is now */
			v = v < 1000 ? 1000 : v > 6500 ? 6500 : v;
			mDouble(u->hxSl, "setDoubleValue:", (double)v);
			mBool(u->hxSl, "setEnabled:", manual);
		}
	}
	if (u->lapTab)
		mLong(u->lapTab, "setState:", l->tab_off == 1);
	for (int i = 0; i < 7; i++)
		if (u->hxV[HX_T0 + i]) {
			if (na(l->temp[i]))
				snprintf(b, sizeof(b), DASH);
			else
				snprintf(b, sizeof(b), "%d" DEG, l->temp[i]);
			setStr(u->hxV[HX_T0 + i], "setStringValue:", b);
		}
	for (int i = 0; i < 10; i++)
		if (u->hxV[HX_S0 + i]) {                   /* hpcare1: by name, a sensor can come and go */
			snprintf(b, sizeof(b), DASH);
			for (int k = 0; k < l->sen_n; k++)
				if (!strcmp(l->sen[k].name, u->hxSn[i])) {
					int n = l->sen[k].v;
					if (l->sen[k].kind == 't' || l->sen[k].kind == 'f')
						snprintf(b, sizeof(b), l->sen[k].kind == 't' ? "%d" DEG : "%d rpm", n);
					else
						snprintf(b, sizeof(b), "%.2f %c", n / 1000.0, l->sen[k].kind == 'v' ? 'V' : 'A');
					break;
				}
			setStr(u->hxV[HX_S0 + i], "setStringValue:", b);
		}
}
static void hxCarePick(id self, SEL _cmd, id sender) {
	int i = (int)mGetLong(sender, "indexOfSelectedItem");
	char t[160];
	mon_lsmc_read(&gHx);
	if (i < 0 || i >= gHx.care_n)
		return;
	snprintf(t, sizeof(t), "Battery care: %s, after a restart.", gHx.care_val[i]);
	int kr = mon_lsmc_set_str("battery-care", gHx.care_val[i]);
	mon_lsmc_read(&gHx);
	if (gHx.care_err)
		note("The BIOS did not take the change. Set this in the BIOS setup (F10).");
	else
		resultAct(kr, t, "Battery care");
	refresh(self, 0, 0);
}
static void hxPol(id self, SEL _cmd, id sender) {
	static const char *const t[3] = {"Full speed without a battery: automatically, on the adapter when no battery is usable.",
		"Full speed without a battery: always, also with a battery.", "Full speed without a battery: never. The laptop "
		"decides."};
	int i = (int)mGetLong(sender, "indexOfSelectedItem");
	if (i < 0 || i > 2)
		return;
	int kr = mon_lsmc_set("cpu-nobattery-policy", i);
	if (kr == 0)
		mon_pref_set_int("LapNoBatPolicy", i);    /* the menu bar app sets it again after a restart */
	resultAct(kr, t[i], "Full speed without a battery");
	refresh(self, 0, 0);
}
static void hxFanSet(id self, int rpm) {
	char t[200];
	int kr = mon_lsmc_set("fan-rpm-set", rpm);
	if (rpm)
		snprintf(t, sizeof(t), "Fan held at %d rpm. It goes back to automatic at 85" DEG " and when %s sleeps.", rpm,
			thisName(1));
	else
		snprintf(t, sizeof(t), "Fan back to automatic control.");
	resultAct(kr, t, "The fan setting");
	refresh(self, 0, 0);
}
static void hxFanAuto(id self, SEL _cmd, id sender) {
	int rpm = 0;
	if (mGetLong(sender, "state") != 1) {
		double d = gU->hxSl ? mGetDouble(gU->hxSl, "doubleValue") : 3000.0;
		rpm = (int)(d + 50.0) / 100 * 100;
		rpm = rpm < 1000 ? 1000 : rpm > 6500 ? 6500 : rpm;
	}
	hxFanSet(self, rpm);
}
static void hxFanSpeed(id self, SEL _cmd, id sender) {
	int rpm = (int)(mGetDouble(sender, "doubleValue") + 50.0) / 100 * 100;
	hxFanSet(self, rpm < 1000 ? 1000 : rpm > 6500 ? 6500 : rpm);
}
static void hxTab(id self, SEL _cmd, id sender) {
	int on = mGetLong(sender, "state") == 1, kr = mon_lsmc_set("tablet-input-off", on);
	resultAct(kr, on ? "In tablet mode the keyboard and trackpad turn off. The touchscreen stays on." :
		"The keyboard and trackpad stay on in tablet mode.", "Tablet mode");
	refresh(self, 0, 0);
}
static void tabPowerPage(id v) {
	MonReadings pr;
	graphsProbe(&pr);
	CGFloat y = -4, gh;                            /* as7g: the first card at 6 whichever it is */
	gPopup = 0;
	if (!macNoFan()) {                             /* as7g: no Cooling card on a Mac without a fan */
	y = section(v, COL_L, 6, "Cooling", MON_ICON_FAN);
	dotAt(v, COL_L, D_FAN);
	y = barRow(v, COL_L, y, "Fan", B_FAN, V_FAN, 104, 92, 101.0, 102.0);   /* review 2: the pop-ups' column */
	if (!na(pr.fan_rpm))                           /* graphs7b: the fan's speed, its top level at the top */
		y = graphS(v, COL_L, y + 2, 28, G_FAN, 2, 0, !na(pr.lvl_rpm[3][1]) && pr.lvl_rpm[3][1] > 0 ? pr.lvl_rpm[3][1] : -1000, 0);
	if (DBG && cap(MON_CAP_EC))
		y = row(v, COL_L, y, "EC level" MID "sensor", V_FANEC);
	if (DBG && cap(MON_CAP_EC))
		y = row(v, COL_L, y, "Level range", V_FANWIN);
	if (cap(MON_CAP_FAN)) {                         /* 2 Dec: SMC5920G's fan controls on the 5920 / 5920G only */
		static const char *lv[5] = {"Automatic", "Level 1", "Level 2", "Level 3", "Level 4"};
		gPopup = popupRow(v, COL_L, y + 2, "Minimum speed", lv, 5, "fanPick:", 0);
		y += 28;                                   /* 1529u2: pop-ups 28 apart */
	} else
		gPopup = 0;
	y = hxCooling(v, y);                           /* hpx7g */
	if (cap(MON_CAP_FAN) || coolOnly()) {   /* 2.9.3 (on request): SMC5920G 1.5.19's cool mode, switchable while running */
		static const char *cm[5] = {"Off", "From 88" DEG, "From 85" DEG, "From 80" DEG,
			"From 75" DEG};                          /* 1529y: + From 85; shots7f P51: "75°" as everywhere */
		gU->coolPop = keep(popupRow(v, COL_L, y + 2, "Cool mode", cm + coolOnly(), 5 - coolOnly(), "coolPick:", 0));
		y += 28;
	}
	y = xpsRow(v, COL_L, y);                       /* xpsopen7f */
	}
	if (!macNoBattery()) {                         /* as7g: no Battery card on a desktop Mac */
	y = section(v, COL_L, y + 10, "Battery", MON_ICON_BATTERY);
	dotAt(v, COL_L, D_BAT);
	y = barRow(v, COL_L, y, "Charge", B_BAT, V_BATCHG, 104, 92, 25.0, 10.0);   /* review 2: one second column (104) */
	y = rowAt(v, COL_L, y, "State", &gValue[V_BATSTATE], 104);
	y = rowAt(v, COL_L, y, "Health", &gValue[V_BATHEALTH], 104);
	y = rowAt(v, COL_L, y, "Capacity", &gValue[V_BATCAP], DBG ? 64 : 104);   /* Debug: the long value with the design capacity */
	if (DBG)                                       /* r1: Debug view's */
		y = rowAt(v, COL_L, y, "Voltage" MID "power", &gValue[V_BATPOW], 104);
	if (DBG)
		y = rowAt(v, COL_L, y, "Temperature", &gValue[V_BATTEMP], 104);
	if (DBG)
		y = rowAt(v, COL_L, y, "Pack", &gValue[V_BATPACK], 104);
	gh = graphRoom(v, y + 2, 28);
	if (pr.bat_present && gh > 0) {                /* graphs7b: charge 0-100 %, power from 10 W up */
		y = graphS(v, COL_L, y + 2, gh, G_BAT, 2, 2, 100, -10000);
		label(v, R(COL_L - 2, y - 4, COL_W + 4, 13), DBG ? "Charge % blue, power (W) orange (dashed)" :   /* shots7f P20 */
			"Charge blue, power orange (dashed)", 10.0, 0, uiSecondaryColor(), 0);
		y += 12;
	}
	}
	endCard(v, y);

	if (macNoDisplay())                            /* as7g: a Mac mini / Studio / Pro: no screen of its own */
		y = -4;
	else {
	y = section(v, COL_R, 6, "Display", MON_ICON_DISPLAY);
	dotAt(v, COL_R, D_DISP);
	y = brightRow(v, COL_R, y);
	y = fadeRow(v, COL_R, y);                          /* 3.3.9: ACPIBacklight's fade */
	if (DBG && cap(MON_CAP_EC))
		y = row(v, COL_R, y, "EC backlight level", V_BLVL);
	}
	y = section(v, COL_R, y + 10, "Power and sleep", MON_ICON_POWER);
	dotAt(v, COL_R, D_PWR);
	y = row(v, COL_R, y, "Power source", V_PSRC);
	if (DBG && cap(MON_CAP_EC))                    /* 2 Dec: the lid comes from SMC5920G's EC snapshot; r1: Debug view's */
		y = rowAt(v, COL_R, y, "Lid", &gValue[V_LID], 40);
	if (DBG && cap(MON_CAP_EC) && hasVal(V_LANC))  /* shots7f P52 */
		y = row(v, COL_R, y, "Network cable", V_LANC);
	if (DBG && smcRows())                          /* 1529y: SMC5920G's wake monitor; r1: Debug view's (the dot has a failed wake) */
		y = row(v, COL_R, y, "Last wake", V_WAKE);
	if (DBG && smcRows())
		y = row(v, COL_R, y, "Wakes since boot", V_WAKES);
	if (DBG && hasVal(V_SSD))
		y = row(v, COL_R, y, "SSD power saving", V_SSD);
	if (DBG && cap(MON_CAP_EC)) {
		id mw = wrapped(v, R(COL_R - 2, y + 6, COL_W + 4, 40), "Lid, power cable and backlight update once a minute.");   /* shots7f P20 */
		y += 6 + wrapFit(mw) + 2;                  /* r1: as tall as the note (was a fixed 46) */
	}
	y = hxTemps(v, y);                             /* hpx7g */
	endCard(v, y);
	if (DBG && !na(pr.cpu_mhz[0]) && pr.cpu_mhz[0] > 0 && (gh = graphRoom(v, y + 37, 32)) > 0) {   /* graphs7b: Debug: clock */
		y = section(v, COL_R, y + 10, "Processor clock", PI_GAUGE);
		y = graphS(v, COL_R, y, gh, G_CLK, 2, 2, -1000, -1000);
		label(v, R(COL_R - 2, y - 4, COL_W + 4, 13), "Processor speed: core 1 blue, core 2 orange (dashed)", 10.0, 0,
			uiSecondaryColor(), 0);
		endCard(v, y + 12);
		y += 12;
	}
	if (DBG && cap(MON_CAP_EC) && (!na(pr.ec_t) || !na(pr.mch_t)) && (gh = graphRoom(v, y + 37, 32)) > 0) {   /* graphs7b: EC */
		y = section(v, COL_R, y + 10, "EC sensors", PI_PULSE);
		y = graphS(v, COL_R, y, gh, G_EC, 2, 2, 100, 100);
		label(v, R(COL_R - 2, y - 4, COL_W + 4, 13), "0\xE2\x80\x93" "100" DEG ": EC sensor blue, chipset (MCH) orange (dashed)",
			10.0, 0, uiSecondaryColor(), 0);
		endCard(v, y + 12);
	}
}

static void tabNetwork(id v) {
	static const char *names[N_ROWS] = {"Status", "IP address", "MAC address", "Receiving", "Sending", "Received" MID "sent"};
	static const char *tips[N_ROWS] = {"Whether this connection is up.", "This connection\xE2\x80\x99s address on the network.",
		"The card\xE2\x80\x99s own hardware address.", "How fast data is coming in now.", "How fast data is going out now.",
		"How much data this connection has received and sent."};
	const int nr = DBG ? N_ROWS : N_ROWS - 1;      /* r1: the MAC address row is Debug view's; the cards are a row shorter without it */
	for (int s = 0; s < NET_SLOTS; s++) {
		id box = keep(flipView(R((s ? COL_R : COL_L) - CARD_PAD, 0, COL_W + 2 * CARD_PAD, 178 + 58 - (N_ROWS - nr) * ROW)));   /* graphs7b: + graph */
		m1(v, "addSubview:", box);
		m0(box, "release");
		gNetBox[s] = box;
		CGFloat y = sectionT(box, CARD_PAD, 6, s ? wifiWord() : "Ethernet", s ? MON_ICON_WIFI : MON_ICON_NET, &gNetTitle[s]);
		dotAt(box, CARD_PAD, D_NET0 + s);
		for (int r = 0; r < N_ROWS; r++) {
			if (r == N_MAC && !DBG) {
				gNetV[s][r] = 0;                       /* refresh's setStr on nil does nothing */
				continue;
			}
			y = rowAt(box, CARD_PAD, y, names[r], &gNetV[s][r], 96);
			rowTip(box, gNetV[s][r], tips[r]);
		}
		y = graphS(box, CARD_PAD, y + 2, 34, G_NET0 + s, 2, 2, -10000, -10000);   /* graphs7b: from 10 KB/s up */
		label(box, R(CARD_PAD - 2, y - 4, COL_W + 4, 13), "Received blue, sent orange (dashed), per second"   /* shots7f P20 */, 10.0, 0, uiSecondaryColor(), 0);
		endCard(box, y + 12);
		mBool(box, "setHidden:", 1);
	}
	const CGFloat netEnd = 6 + 27 + nr * ROW + 5 + 12 + 58;   /* graphs7b: + the graph */   /* review 2: 12 points under the Ethernet / WiFi card, as elsewhere */
	if (!cap(MON_CAP_RADIO)) {                     /* 1529y (A-APP-7): no Wireless card where the states are not known */
		gRadioState[0] = gRadioState[1] = gToggle[0] = gToggle[1] = gRestart[0] = gRestart[1] = 0;
		return;
	}
	CGFloat y = section(v, COL_L, netEnd, "Wireless", MON_ICON_RADIO);
	dotAt(v, COL_L, D_RADIO);
	const char *rname[2] = {wifiWord(), "Bluetooth"};
	static const char *ract[2] = {"wifi:", "bt:"};
	int rad = cap(MON_CAP_RADIO);                   /* 2 Dec: the buttons are SMC5920G's */
	for (int d = 0; d < 2; d++) {                  /* shots7f P19: a switch (a check box before 10.15) and Restart */
		gRadioState[d] = 0;
		if (rad) {
			gToggle[d] = check(v, R(COL_L - 2, y + 3, COL_W - 104, 18), rname[d], ract[d], MON_RADIO_ON);
			gRestart[d] = keep(button(v, R(COL_L + COL_W + (flatBtns() ? 0 : 4) - 96, y, 96, 24), "Restart", ract[d], MON_RADIO_RESTART));
		} else
			gToggle[d] = gRestart[d] = 0;
		y += 27;
	}
	if (DBG && rad)
		y = row(v, COL_L, y + 4, "Wireless buttons", V_S_GATES);
	endCard(v, y);
	if (DBG && rad && cap(MON_CAP_WLED) && strncmp(gSys.lap, "a8730g", 6)) {          /* smc8730: the 8730G's driver leaves Bluetooth alone after sleep */
		y = section(v, COL_R, netEnd, "Bluetooth after sleep", PI_BT);
		char bw[160];                              /* shots7f P33: the box measured, the help 6 pt under it */
		btWakeText(bw, sizeof(bw));
		gBtWake = keep(wrapped(v, R(COL_R - 2, y, COL_W + 4, 66), bw));
		CGFloat bh = wrapFit(gBtWake);
		if (bh < 28)
			mRect(gBtWake, "setFrame:", R(COL_R - 2, y, COL_W + 4, bh = 28));   /* room for a two-line report */
		y += bh + 6;
		id hw = wrapped(v, R(COL_R - 2, y, COL_W + 4, 54), "Bluetooth is restarted after every wake. Restart does the same by hand.");
		y += wrapFit(hw);
		endCard(v, y + 6);
	}
}

static void tabLights(id v) {
	static const char *modes[3] = {"Follows Wi-Fi", "Always On", "Always Off"};
	char lt[40];                                   /* shots7f P34: "Wi-Fi light" ("AirPort light" on 10.6 and earlier) */
	snprintf(lt, sizeof(lt), "%s light", wifiWord());
	CGFloat y = section(v, COL_L, 6, lt, MON_ICON_LIGHT);
	dotAt(v, COL_L, D_LIGHTS);
	gU->lightX = COL_L; gU->lightY0 = y; gU->lightTop = gCardTop; gU->lightSig = 0;   /* 26 Nov: lightsLayout() */
	gLedPopup = popupRowL(v, COL_L, y, "Light", modes, 3, "ledPick:", 0, &gU->lightLbl[0]);
	y += 28;                                       /* 1529u2: pop-ups 28 apart everywhere */
	if (DBG && cap(MON_CAP_WLED)) {
		if (strncmp(gSys.lap, "a8730g", 6)) {   /* voodoo1: its driver finds the pin itself */
			const char *items[MON_LED_GPIO_ITEMS];
			static char t[MON_LED_GPIO_ITEMS][40];
			for (int i = 0; i < MON_LED_GPIO_ITEMS; i++) {
				mon_led_gpio_label(i, MON_NA, t[i], sizeof(t[i]));
				items[i] = t[i];
			}
			gPinPopup = popupRow(v, COL_L, y, "Wi-Fi light pin", items, MON_LED_GPIO_ITEMS, "pinPick:", 0);
			setStr(gPinPopup, "setToolTip:", "Which pin of the Wi-Fi card drives the light.");
			y += 28;
		}
		label(v, R(COL_L - 2, y + 2, 104, 17), "Light now", 12.0, 0, uiSecondaryColor(), 0);   /* shots7f P34: a row */
		gLedStatus = keep(label(v, R(COL_L + 104, y + 2, COL_W - 102, 17), DASH, 12.0, 0, uiTextColor(), 0));
		mLong(m0(gLedStatus, "cell"), "setLineBreakMode:", 4);   /* NSLineBreakByTruncatingTail; the tool tip says it whole */
		y += ROW;
	}
	y += 2;
	gU->lightNone = keep(wrapped(v, R(COL_L - 2, gU->lightY0 + 2, COL_W + 4, 30), "None of this laptop\xE2\x80\x99s lights can be switched from OS X."));
	setStr(gU->lightNone, "setToolTip:", "The Wi-Fi light needs this laptop\xE2\x80\x99s own driver.");
	hide(gU->lightNone, 1);
	{ int n0 = gCardN; endCard(v, y); gU->lightCard = gCardN > n0 ? gCards[gCardN - 1] : 0; }
	if (!DBG || !cap(MON_CAP_HWLIGHTS))            /* 2 Dec: these states are the 5920G EC's; r1: a readout for Debug view */
		return;
	y = section(v, COL_R, 6, "Status lights", PI_LED);
	if (DBG)
		dotAt(v, COL_R, D_HWLIGHTS);
	y = row(v, COL_R, y, "Power button light", V_L_POWER);
	y = row(v, COL_R, y, "Charge light", V_L_CHARGE);
	y = row(v, COL_R, y, "Disk light", V_L_DISK);
	y = row(v, COL_R, y, "Bluetooth light", V_L_BT);
	{
		id hw = wrapped(v, R(COL_R - 2, y + 4, COL_W + 4, 68), "The laptop runs these lights itself.");
		y += 4 + wrapFit(hw) + 6 - 72;             /* shots7f P34: the card ends under the note's last line */
		setStr(hw, "setToolTip:", "The controller blinks these lights itself; there is no command to set them.");
	}
	endCard(v, y + 72);
}

#include "../common/wfh7.h"
#include "pane_wfh.inc"
static void tabSystem(id v) {
	CGFloat y = section(v, COL_L, 6, "Hardware", PI_LAPTOP);
	if (!DBG && hasVal(V_F_PROD)) {                /* r1 (pane-new#22): the laptop's own name; the Mac model it poses as is Debug view's */
		char mb[220];                              /* written once: the BIOS page has this view's gValue[V_F_PROD] */
		id mv = 0;
		val(V_F_PROD, mb, sizeof(mb));
		y = rowAt(v, COL_L, y, "Model", &mv, 84);
		fitText(mv, mb);
		rowTip(v, mv, "Which machine this is.");
		CFRelease(mv);                             /* rowAt's keep(): the view holds it */
	} else
		y = rowAt(v, COL_L, y, "Model", &gValue[V_S_MODEL], 84);
	if (hasVal(V_S_BOARD))                         /* shots7f P10 */
		y = rowAt(v, COL_L, y, "Board", &gValue[V_S_BOARD], 84);   /* 26 Nov */
	y = rowAt(v, COL_L, y, "Processor", &gValue[V_S_CPU], 84);
	y = rowAt(v, COL_L, y, "Processor cores", &gValue[V_S_CORES], 110);   /* shots7f P42 */   /* 1529y: "4 cores · 8 threads" fits its own row */
	y = cpuNameRow(v, COL_L, y);                       /* 3.3.9: RestrictEvents */
	if (DBG)
		y = rowAt(v, COL_L, y, "Signature", &gValue[V_S_SIG], 70);
	if (DBG)
		y = rowAt(v, COL_L, y, "Microcode", &gValue[V_S_MICRO], 84);
	if (DBG && (gSys.l2_kb > 0 || gSys.l3_kb > 0 || gSys.fsb_mhz >= 533))   /* 1529y: only what is reported; r1: Debug view's */
		y = rowAt(v, COL_L, y, gSys.l3_kb || gSys.fsb_mhz < 533 ? "Cache" : "FSB" MID "cache", &gValue[V_S_BUS], 84);
	y = rowAt(v, COL_L, y, "Memory", &gValue[V_S_MEM], 84);
	y = rowAt(v, COL_L, y, "Graphics", &gValue[V_S_GPU], 84);
	y = section(v, COL_L, y + 10, "Software", PI_DOC);
	dotAt(v, COL_L, D_SOFT);
	y = rowAt(v, COL_L, y, "System", &gValue[V_S_OS], 84);
	if (DBG)
		y = rowAt(v, COL_L, y, "Kernel", &gValue[V_S_KERNEL], 84);
	endCard(v, y);

	y = section(v, COL_R, 6, "Activity", PI_PULSE);   /* shots7f P42: no disk dot here (Storage's Startup disk has it) */
	y = row(v, COL_R, y, "Time since startup", V_S_UP);
	y = row(v, COL_R, y, DBG ? "Load 1 \xC2\xB7 5 \xC2\xB7 15 min" : "Load average", V_S_LOAD);   /* 1529y: which average is which */
	y = barRow(v, COL_R, y, "Startup disk", B_DISK, V_S_DISK, 84, 96, 85.0, 95.0);
	if (DBG && cap(MON_CAP_EC)) {
		y = section(v, COL_R, y + 10, "Embedded controller", PI_BOARD);
		dotAt(v, COL_R, D_ECS);
		y = rowAt(v, COL_R, y, "Sensors", &gValue[V_S_ECT], 84);
		if (gR.ec_ok) {                            /* shots7f P42: the snapshot's rows once there is one */
			y = rowAt(v, COL_R, y, "Status bytes", &gValue[V_S_ECFLAGS], 84);
			y = rowAt(v, COL_R, y, "Backlight" MID "charge", &gValue[V_S_ECMISC], 110);
		} else if (!na(gR.ec_blvl))
			y = rowAt(v, COL_R, y, "Backlight", &gValue[V_S_ECMISC], 110);
	}
	y = section(v, COL_R, y + 10, "Tools", PI_WRENCH);
	{
		static const char *title[10] = {"System Report\xE2\x80\xA6", "Software Update\xE2\x80\xA6", "Install EFI\xE2\x80\xA6",
			"Make USB Installer\xE2\x80\xA6", "Mount EFI", "Collect Logs\xE2\x80\xA6", "Permissions\xE2\x80\xA6",
			"Extra Apps & Tools\xE2\x80\xA6", "System Fixes\xE2\x80\xA6", "OCLP Root Patches\xE2\x80\xA6"};
		static const char *act[10] = {"sysInfo:", "swUpdate:", "installEfi:", "usbMaker:", "mountEfi:", "collectLogs:",
			"permWin:", "xApps:", "fxOpen:", "lpGoOpen:"};
		static const char *tip[10] = {"Opens the system\xE2\x80\x99s own report on this machine\xE2\x80\x99s hardware and software.",
			"Opens Software Update. Hold Option for the updater for older macOS.",
			"Installs or updates the EFI on the internal disk or a USB stick. Hold Option for the ready-made setups.",
			"Create a bootable Mac OS X / macOS installer USB stick, with the EFI on it.", "",
			"Opens Collect Logs, where you choose what to gather. Hold Option to choose in Terminal.",
			"Shows the macOS permissions these tools use, with a button to turn each one on.",   /* perm7h */
			"Lists apps, browsers and utilities, each in the newest version that runs on this system.",   /* ui7m-c2 */
			"Switches for Tiger and older systems, and what takes up disk space.",
			"Gets what is missing, patches macOS for old graphics, Wi-Fi and Bluetooth, and restarts."};
		int k = 0, hack = cap(MON_CAP_HACK);          /* 3 Dec (B3): no Install EFI / USB Installer on a real Mac */
		gEfiBtn[gU - gUIs] = 0;                    /* r1: no Mount EFI button outside Debug view (efiSync, efiTitles skip nil) */
		int fx = fxWanted();                       /* c19 */
		int lp = DBG && lpGoWanted(), end = lp ? 9 : fx ? 8 : 7;   /* c24: the last one shown */
		for (int i = 0; i < 10; i++) {             /* 7b: an even grid, two equal buttons a row; no pop-ups (Option-click) */
			if (!hack && i >= 2 && i <= 4)         /* 3.4.5: Mount EFI too */
				continue;
			if (i == 4 && !DBG)                    /* r1: an expert's tool; the grid closes up (k) */
				continue;
			if (i == 6 && !pw_count())             /* perm7h: 10.14 on */
				continue;
			if (i == 8 && !fx)                     /* c19: only where one of its parts is installed */
				continue;
			if (i == 9 && !lp)
				continue;
			NSRect gr = gridR(COL_R, COL_W, k, y + (k / 2) * 27, 24);
			if (i == end && !(k & 1)) {              /* r1 (pane-new#18): alone in the last row: the row's whole width, as in Simple */
				NSRect g1 = gridR(COL_R, COL_W, k + 1, gr.origin.y, 24);
				gr.size.width = g1.origin.x + g1.size.width - gr.origin.x;
			}
			id b = button(v, gr,                   /* shots7f P06 */
				i == 4 ? efiTitle() : i == 1 ? swuTitle() : i == 5 ? logTitle() : i == 2 ? ieTitle() : title[i], act[i], 0);
			if (i == 4)
				efiKeep(b);
			else if (tip[i][0])
				setStr(b, "setToolTip:", tip[i]);
			if (i == 1)                            /* simple7d */
				gSwuBtn[gU - gUIs] = keep(b);
			else if (i == 5)
				gLogBtn[gU - gUIs] = keep(b);
			else if (i == 2)                       /* alt7e */
				gIeBtn[gU - gUIs] = keep(b);
			else if (i == 9) {                     /* c24: reads what this laptop needs, after the page is built */
				gLpGoBtn = keep(b);
				((void (*)(id, SEL, SEL, id, double))objc_msgSend)(gSelf, S("performSelector:withObject:afterDelay:"), S("lpLoadLater:"), (id)0, 0.5);
			}
			k++;
		}
		y += (k + 1) / 2 * 27 + 2;                 /* 2.7: what the last button did */
	}
	y = wfhRow(v, COL_R, y);                       /* wfh7 */
	gU->lastCmd[0] = 0;                            /* r1: Debug view's (the bottom line shows each result); lastCmd() skips nil */
	if (DBG) {
		label(v, R(COL_R - 2, y, 100, 17), "Last action", 12.0, 0, uiSecondaryColor(), 0);
		/* r1: the whole text, on two wrapping lines under the label (one 180 pt line cut every result) */
		gU->lastCmd[0] = keep(wrapped(v, R(COL_R - 2, y + 17, COL_W + 4, 28), ""));
		m1(gU->lastCmd[0], "setTextColor:", uiTextColor());
		lastCmdShow(gU->lastCmd[0], 0);
		y += 17 + 30;
	}
	endCard(v, y);
}

/* ---- 2.7: Storage: startup disk, optical drive, SD card reader ---- */
/* 2.9 (on request): what the firmware and the boot chain say, read-only. The setup-option map from
   the BIOS / IFR dumps is not in yet: the right card says so instead of showing guesses. */
#include "pane_bios.inc"                         /* bios-acer-1216: the 5920G BIOS setup, live (SMC5920G 1.5.42+) */
static int xpsHere(void);                         /* pvxps1 */
/* vtd7i (vtd-1 UI contract, 16 Dec 2026): the VT-d card. vtd= of NVRAM acer5920g-devices (written by OpenCore at every
   start from the installed config: NVRAM Delete has it), AppleVTD in the registry, the DMAR key of the ACPI Tables,
   kern.hv_support. The switch runs the package's devopt.awk (install-efi's devices_switch) on the startup disk's
   EFI/OC/config.plist as root, through the password dialog as Mount EFI does; the change takes effect at the next start.
   Read once when the card is built; nothing polls. Not in a preview, not on a real Mac; no card without vtd rows in
   LAPTOPS/ or MORE-LAPTOPS/devices.txt (Core 2 on 945 / 965) except the XPS (XPSSMC), which shows its status only. */
#define VTD_DIR "/Library/Application Support/Acer5920G/EFI-Installer/"
static int gVtdRead, gVtdShow, gVtdCan, gVtdNv, gVtdOn, gVtdCfg, gVtdSt, gVtdVx;   /* gVtdCfg: the pick in the config now */
static char gVtdAwk[120];
static id gVtdSw[3], gVtdStV[3], gVtdRb[3];          /* per view: 0 Full, 1 Simple, 2 Debug */
static int vtdRowsIn(const char *f) {               /* 1: this laptop has vtd rows, 0: none, -1: no such file */
	char line[700], k[80];
	FILE *p = fopen(f, "r");
	if (!p)
		return -1;
	int n = snprintf(k, sizeof(k), "%s\tvtd\t", gSys.lap), r = 0;
	while (!r && fgets(line, sizeof(line), p))
		r = gSys.lap[0] && n > 0 && (size_t)n < sizeof(k) && !strncmp(line, k, (size_t)n);
	fclose(p);
	return r;
}
static int vtdState(void) {                         /* 0 Apple VT-d active, 1 no DMAR table, 2 off for macOS */
	io_object_t x = IOServiceGetMatchingService(0, (CFDictionaryRef)IOServiceMatching("AppleVTD"));
	if (x) {
		IOObjectRelease(x);
		return 0;
	}
	int r = 1;
	io_object_t a = IORegistryEntryFromPath(0, "IODeviceTree:/acpi");
	if (a) {
		CFStringRef k = CFStringCreateWithCString(0, "ACPI Tables", kCFStringEncodingUTF8);
		CFStringRef dk = CFStringCreateWithCString(0, "DMAR", kCFStringEncodingUTF8);
		CFTypeRef t = k ? IORegistryEntryCreateCFProperty(a, k, 0, 0) : 0;
		if (t && dk && CFGetTypeID(t) == CFDictionaryGetTypeID() && CFDictionaryGetValue((CFDictionaryRef)t, dk))
			r = 2;
		if (t) CFRelease(t);
		if (k) CFRelease(k);
		if (dk) CFRelease(dk);
		IOObjectRelease(a);
	}
	return r;
}
static int vtxState(void) {                         /* 1: virtual machines can use VT-x */
	int v = 0;
	size_t n = sizeof(v);
	if (sysctlbyname("kern.hv_support", &v, &n, 0, 0) == 0)   /* 10.10+ */
		return v == 1;
	char f[1024];
	n = sizeof(f) - 1;
	if (sysctlbyname("machdep.cpu.features", f, &n, 0, 0) != 0)
		return 0;
	f[n < sizeof(f) ? n : sizeof(f) - 1] = 0;
	return strstr(f, " VMX") != 0 || !strncmp(f, "VMX", 3);
}
static void vtdRead(void) {
	char d[400] = "";
	gVtdRead = 1;
	if (gPreview || gSys.tier == MON_TIER_VINTAGE)
		return;
	mon_nvram_str("acer5920g-devices", d, sizeof(d));   /* Apple's GUID 7C436110-...: no prefix in IODeviceTree:/options */
	for (char *p = d; (p = strstr(p, "vtd=")) != 0; p += 4)
		if (p == d || p[-1] == ' ') {
			gVtdNv = 1;
			gVtdOn = !strncmp(p + 4, "on", 2) && (p[6] == 0 || p[6] == ' ');
			break;
		}
	gVtdCfg = gVtdOn;
	int a = vtdRowsIn(VTD_DIR "LAPTOPS/devices.txt"), b = vtdRowsIn(VTD_DIR "MORE-LAPTOPS/devices.txt");
	const char *aw = b > 0 ? VTD_DIR "MORE-LAPTOPS/devopt.awk" : VTD_DIR "LAPTOPS/devopt.awk";
	if (access(aw, 4) != 0)
		aw = b > 0 ? VTD_DIR "LAPTOPS/devopt.awk" : VTD_DIR "MORE-LAPTOPS/devopt.awk";
	snprintf(gVtdAwk, sizeof(gVtdAwk), "%s", access(aw, 4) == 0 ? aw : "");
	int xps = xpsHere(), rows = a > 0 || b > 0 || (a < 0 && b < 0 && gVtdNv);   /* no devices.txt (older package): NVRAM says */
	gVtdShow = rows || xps;
	gVtdCan = rows && !xps && gVtdNv && gVtdAwk[0];
	if (gVtdShow) {
		gVtdSt = vtdState();
		gVtdVx = vtxState();
	}
}
static const char *vtdWord(void) {
	int on = gVtdNv ? gVtdOn : gVtdSt == 0;
	return on ? "On for macOS" : "Off for macOS";
}
static const char *vtdStText(void) {
	if (gVtdCfg != gVtdOn)
		return gVtdCfg ? "On after a restart" : "Off after a restart";
	return gVtdSt == 0 ? "Apple VT-d active" : gVtdSt == 1 ? "BIOS VT-d off or absent" : "Off for macOS";
}
static const char *vtdStTip(void) {
	if (gVtdCfg != gVtdOn)
		return "VT-d changes for macOS after a restart.";
	return gVtdSt == 0 ? "macOS uses VT-d now." : gVtdSt == 1 ? "VT-d is off in the BIOS, or this laptop has none. "
		"Turn it on in the BIOS setup to use it." : "VT-d is on in the BIOS and off for macOS.";
}
static void vtdSync(void) {
	for (int m = 0; m < 3; m++) {
		if (gVtdSw[m])
			mLong(gVtdSw[m], "setState:", gVtdCfg);   /* sel-ok: gVtdSw is check()'s NSSwitch (10.15) or NSButton check box (10.0) */
		if (gVtdStV[m]) {
			setStr(gVtdStV[m], "setStringValue:", vtdStText());
			setStr(gVtdStV[m], "setToolTip:", vtdStTip());
		}
		hide(gVtdRb[m], gVtdCfg == gVtdOn || !gVtdSw[m]);
		if (m == 1 && gVtdSw[m])                   /* Simple view: the status sits where Restart appears */
			hide(gVtdStV[m], gVtdCfg != gVtdOn);
	}
}
/* the root side (c9/cards/switch.sh): $1 slot=option, any slot of devices.txt, $2 devopt.awk, $3 the list this laptop started
   with (NVRAM), $4 the list after an earlier pick, then the startup disk's EFI / FAT32 partitions. The config with one of
   those lists goes first, then any config with the slot. Prints r=<n> and the config's list: 0 switched, 2 bad arguments,
   3 the config is not in devopt.awk's form, 4 no devopt.awk, 5 no config with that slot, 6 a driver or table of the option is
   not on that EFI, 7 not written, 8 a partition could not be mounted. The old config stays as config.plist.pre-switch. */
static const char kVtdSh[] =
	"PATH=/usr/sbin:/usr/bin:/bin:/sbin; LC_ALL=C; export PATH LC_ALL\n"
	"p=$1; a=$2; n=$3; o=$4; shift 4\n"
	"case $p in *[!a-z0-9=.-]*|=*|*=|*=*=*) p=;; *=*) ;; *) p=;; esac\n"
	"[ -n \"$p\" ] || { echo r=2; exit 0; }\n"
	"s=${p%%=*}\n"
	"[ -f \"$a\" ] || { echo r=4; exit 0; }\n"
	"mp() { mount | sed -n \"s|^/dev/$1 on \\(.*\\) (.*|\\1|p\" | head -1; }\n"
	"dv() { awk '/<key>acer5920g-devices<\\/key>/ { getline; print; exit }' \"$1\"; }\n"
	"li() { dv \"$1\" | sed 's/^[^>]*>//;s/<.*//'; }\n"
	"by() { case $u in 1) diskutil unmount \"$d\";; 2) umount \"$m\"; rmdir \"$m\";; esac >/dev/null 2>&1; }\n"
	"need() { awk -v t=\"[opt $s=\" '/<dict>/ { b = \"\"; p = \"\"; c = \"\"; e = 0 } /<key>/ { k = $0 }\n"
	" /<string>/ { v = $0; sub(/^[^>]*>/, \"\", v); sub(/<.*$/, \"\", v); if (k ~ />BundlePath</) b = v; if (k ~ />Path</) p = v; if (k ~ />Comment</) c = v }\n"
	" /<true\\/>/ { if (k ~ />Enabled</) e = 1 }\n"
	" /<\\/dict>/ { if (e && index(c, t)) { if (b != \"\" && b !~ /^System/) print \"Kexts/\" b; if (p != \"\") print \"ACPI/\" p }; e = 0 }' \"$1\"; }\n"
	"r=5\n"
	"for w in 1 2; do for d in \"$@\"; do\n"
	" case $d in disk[0-9]*s[0-9]*) ;; *) continue;; esac\n"
	" case $d in *[!a-z0-9]*) continue;; esac\n"
	" m=`mp $d`; u=\n"
	" if [ -z \"$m\" ]; then diskutil mount \"$d\" >/dev/null 2>&1; m=`mp $d`; u=1; fi\n"
	" if [ -z \"$m\" ]; then\n"
	"  m=/Volumes/EFI-$d; u=2; mkdir \"$m\" 2>/dev/null || { r=8; continue; }\n"
	"  mount -t msdos /dev/$d \"$m\" >/dev/null 2>&1 || { rmdir \"$m\"; r=8; continue; }\n"
	" fi\n"
	" c=\"$m/EFI/OC/config.plist\"\n"
	" if [ -f \"$c\" ] && dv \"$c\" | grep -q \"[> ]$s=\" && { l=`li \"$c\"`; [ $w = 2 ] || [ \"$l\" = \"$n\" ] || [ \"$l\" = \"$o\" ]; }; then\n"
	"  awk -v picks=\"$p\" -f \"$a\" pass=1 \"$c\" pass=2 \"$c\" > \"$c.new\" 2>/dev/null; e=$?\n"
	"  if [ $e = 0 ] && dv \"$c.new\" | grep -q \"[> ]$p[ <]\" && [ \"`tail -n 1 \"$c.new\"`\" = \"</plist>\" ]; then\n"
	"   if need \"$c.new\" | while read f; do [ -e \"$m/EFI/OC/$f\" ] || echo x; done | grep -q x; then r=6\n"
	"   elif ! { cp \"$c\" \"$c.pre-switch\" && cmp -s \"$c\" \"$c.pre-switch\"; } 2>/dev/null; then rm -f \"$c.pre-switch\"; r=7\n"
	"   elif cat \"$c.new\" > \"$c\" && cmp -s \"$c.new\" \"$c\"; then r=0\n"
	"   else cat \"$c.pre-switch\" > \"$c\"; r=7; fi\n"
	"  elif [ $e = 3 ]; then r=3; else r=7; fi\n"
	"  rm -f \"$c.new\"; sync\n"
	"  l=`li \"$c\"`; by; echo r=$r $l; exit 0\n"
	" fi\n"
	" by\n"
	"done; done\n"
	"echo r=$r\n";
static void cdLists(char *nv, size_t nn, char *old, size_t on);
static void cdSave(const char *list);
static int vtdSwitch(const char *pick, const char *name, char *m, size_t mn) {   /* 0 done, 6 its drivers aren't there, -1; m says it */
	static char cmd[8192];
	char out[700] = "", nv[400] = "", old[700] = "";
	size_t o;
	cdLists(nv, sizeof(nv), old, sizeof(old));
	if (!gVtdAwk[0] || strchr(gVtdAwk, '\'') || efiList() <= 0 || !gEfi[0].boot) {
		snprintf(m, mn, "%s not changed: the startup disk\xE2\x80\x99s EFI partition was not found.", name);
		return -1;
	}
	o = (size_t)snprintf(cmd, sizeof(cmd), "/bin/sh -c '");
	for (const char *p = kVtdSh; *p && o + 8 < sizeof(cmd); p++) {
		if (*p == '\'') {
			memcpy(cmd + o, "'\\''", 4);
			o += 4;
		} else
			cmd[o++] = *p;
	}
	o += (size_t)snprintf(cmd + o, sizeof(cmd) - o, "' pick '%s' '%s' '%s' '%s'", pick, gVtdAwk, nv, old);
	for (int i = 0; i < gEfiN && gEfi[i].boot && o + 20 < sizeof(cmd); i++)
		o += (size_t)snprintf(cmd + o, sizeof(cmd) - o, " %s", gEfi[i].id);   /* efiList's ids are checked (efiIdOk) */
	if (o + 20 >= sizeof(cmd)) {
		snprintf(m, mn, "%s could not be changed.", name);
		return -1;
	}
	int r = efiRoot(cmd, out, sizeof(out));
	if (r == -128) {
		snprintf(m, mn, "%s not changed: no password was given.", name);
		return -1;
	}
	int code = r == 0 && !strncmp(out, "r=", 2) ? atoi(out + 2) : -1;
	if (code == 0) {
		cdSave(out + 3);
		snprintf(m, mn, "%s will be %s for macOS after a restart.", name, strchr(pick, '=') + 1);
	}
	else if (code == 5)
		snprintf(m, mn, "%s not changed: the EFI on the startup disk doesn\xE2\x80\x99t have this choice. Install the EFI again first.", name);
	else if (code == 3)
		snprintf(m, mn, "%s not changed: the EFI\xE2\x80\x99s config is not as Install Acer EFI wrote it. Choose it in Install Acer EFI.", name);
	else
		snprintf(m, mn, code == 7 ? "%s not changed: the EFI partition may be full." : code == 8 ? "%s not changed: the EFI partition could not be opened." :
			"%s could not be changed.", name);
	return code == 0 || code == 6 ? code : -1;
}
static void vtdTg(id self, SEL _cmd, id sender) {
	char m[300];
	int on = mGetLong(sender, "state") != 0;   /* sel-ok: vtdTg: is wired only to check()'s NSSwitch (10.15) or check box (10.0) */
	if (!gVtdCan || on == gVtdCfg) {
		vtdSync();
		return;
	}
	if (vtdSwitch(on ? "vtd=on" : "vtd=off", "VT-d", m, sizeof(m)) == 0)
		gVtdCfg = on;
	vtdSync();
	done(m);
}
static void vtdRst(id self, SEL _cmd, id sender) {   /* the system's own Restart question (loginwindow) */
	CFStringRef s = CFStringCreateWithCString(0, "tell application \"loginwindow\" to \xC2\xAB" "event aevtrrst\xC2\xBB", kCFStringEncodingUTF8);
	id as = s ? m1(m0(C("NSAppleScript"), "alloc"), "initWithSource:", (id)s) : 0;
	if (s) CFRelease(s);
	id err = 0;
	if (as) {
		((id (*)(id, SEL, id *))objc_msgSend)(as, S("executeAndReturnError:"), &err);
		m0(as, "release");
	}
}
/* the card at (x, y) of an open column (section() closes the card above). Full and Debug view: the switch (or VT-d: On /
   Off for macOS), Status and VT-x rows. Simple view: one row, the switch with the status beside it (Restart in its
   place after a change), or VT-d and its status. Returns the new y. */
static CGFloat vtdCard(id v, CGFloat x, CGFloat y, int simple) {
	int m = (int)(gU - gUIs);
	if (m < 0 || m > 2)
		return y;
	gVtdSw[m] = gVtdStV[m] = gVtdRb[m] = 0;
	if (!gVtdRead)
		vtdRead();
	if (!gVtdShow)
		return y;
	y = section(v, x, y + 10, "VT-d", PI_BOARD);
	if (gVtdCan) {
		gVtdSw[m] = check(v, R(x - 2, y + 3, COL_W - 104, 18), "VT-d for macOS", "vtdTg:", 0);
		setStr(gVtdSw[m], "setToolTip:", "Turns VT-d on or off for macOS only. It takes effect after a restart.");
		gVtdRb[m] = keep(button(v, R(x + COL_W + (flatBtns() ? 0 : 4) - 96, y, 96, 24), "Restart", "vtdRst:", 0));
		setStr(gVtdRb[m], "setToolTip:", "Restarts this laptop, so the VT-d change takes effect.");
		if (simple)
			gVtdStV[m] = keep(label(v, R(x + COL_W - 150, y + 4, 152, 17), "", 12.0, 0, uiTextColor(), 1));
		y += 27;
	} else {
		id n = label(v, R(x - 2, y, 110, 17), "VT-d", 12.0, 0, uiSecondaryColor(), 0);
		id val = label(v, R(x + 110, y, COL_W - 108, 17), vtdWord(), 12.0, 0, uiTextColor(), 1);
		const char *tip = !xpsHere() && !gVtdNv ? "Install the EFI again to choose VT-d here." :
			"Whether macOS may use VT-d, as the EFI sets it.";
		setStr(n, "setToolTip:", tip);
		if (simple)
			gVtdStV[m] = keep(val);                /* Simple view: the status in the one row */
		else
			setStr(val, "setToolTip:", tip);
		y += ROW;
	}
	if (!simple) {
		id sn = label(v, R(x - 2, y, 110, 17), "Status", 12.0, 0, uiSecondaryColor(), 0);
		gVtdStV[m] = keep(label(v, R(x + 110, y, COL_W - 108, 17), "", 12.0, 0, uiTextColor(), 1));
		setStr(sn, "setToolTip:", "What macOS does with VT-d now.");
		y += ROW;
		const char *t = gVtdVx ? "Virtualisation ready" : "Not available";
		const char *tip = "Virtual machines need VT-x. It is separate from VT-d.";
		id xn = label(v, R(x - 2, y, 110, 17), "VT-x", 12.0, 0, uiSecondaryColor(), 0);
		id xv = label(v, R(x + 110, y, COL_W - 108, 17), t, 12.0, 0, uiTextColor(), 1);
		setStr(xn, "setToolTip:", tip);
		setStr(xv, "setToolTip:", tip);
		y += ROW;
	}
	vtdSync();
	return y;
}
#include "pane_vlog.inc"                         /* vlog32: verbose start-up and logging, one switch */
static void tabFirmware(id v) {
	/* 2.9.6 (on request): the PC's own names first (its SMBIOS, passed on
	   by OpenCore), then what OS X is shown; the boot chain and, on the 5920G, its BIOS setup as photographed */
	int vintage = gSys.tier == MON_TIER_VINTAGE;
	CGFloat y = section(v, COL_L, 6, thisName(0), PI_LAPTOP);   /* 3.0: This Laptop / This Hackintosh / This Mac */
	y = rowAt(v, COL_L, y, "Maker", &gValue[V_F_OEM], 84);
	y = rowAt(v, COL_L, y, "Model", &gValue[V_F_PROD], 84);
	if (DBG && !vintage) {                         /* r1 (owner rule 1): the board code and the EFI profile are Debug view's */
		if (hasVal(V_F_BOARD))                     /* shots7f P10 */
			y = rowAt(v, COL_L, y, "Board", &gValue[V_F_BOARD], 84);
		y = rowAt(v, COL_L, y, "Profile", &gValue[V_F_PROFILE], 84);
	}
	if (DBG || hasVal(V_F_VENDOR) || hasVal(V_F_VER) || hasVal(V_F_DATE))   /* r1: no empty card where the firmware reports nothing */
		y = section(v, COL_L, y + 10, vintage ? "Boot ROM" : "Firmware", PI_ROM);   /* review 2: its own chip, not Memory's */
	if (hasVal(V_F_VENDOR))                        /* shots7f P12: only what the firmware reports */
		y = rowAt(v, COL_L, y, "Vendor", &gValue[V_F_VENDOR], 84);
	if (hasVal(V_F_VER))
		y = rowAt(v, COL_L, y, "Version", &gValue[V_F_VER], 84);
	if (hasVal(V_F_DATE))
		y = rowAt(v, COL_L, y, "Date", &gValue[V_F_DATE], 84);
	if (DBG && !vintage)                           /* shots7f P12: a real Mac is its own model; r1: the Mac the EFI presents is Debug view's */
		y = rowAt(v, COL_L, y, "Mac model", &gValue[V_F_MODEL], 84);
	if (DBG) {
		if (!vintage || gSys.cfg[0])               /* 3 Dec (B3): a real Mac has no EFI config (OCLP's may) */
			y = rowAt(v, COL_L, y, "EFI config", &gValue[V_F_CFG], 84);
		y = rowAt(v, COL_L, y, "Boot arguments", &gValue[V_F_ARGS], 100);
		{   /* shots7f P38: the whole line, two lines at the card's width, selectable */
			id f = gValue[V_F_ARGS];
			mRect(f, "setFrame:", R(COL_L - 2, y - 2, COL_W + 4, 30));
			mLong(m0(f, "cell"), "setLineBreakMode:", 0);
			mBool(m0(f, "cell"), "setWraps:", 1);
			mBool(f, "setSelectable:", 1);
			m1(f, "setFont:", mFloat(C("NSFont"), "systemFontOfSize:", 11.0));
			y += 30;
		}
	}
	if (!vintage && !gVtdRead)
		vtdRead();
	/* vtd7i: the VT-d card under Firmware; r1: it rewrites the EFI, so Debug view's, and in sight while it is on or changed */
	if (!vintage && (DBG || (gVtdCan && (gVtdOn || gVtdCfg != gVtdOn))))
		y = vtdCard(v, COL_L, y, 0);
	endCard(v, y);
	y = -4;                                        /* r1: with no card above it, the next one starts at 6 (y + 10) */
	if (DBG) {                                     /* r1 (owner rule 1): the boot loader and the driver names are Debug view's */
		if (!vintage || gSys.oc[0]) {              /* 3 Dec (B3): a real Mac starts itself, unless OpenCore Legacy Patcher */
			y = section(v, COL_R, 6, "Boot chain", PI_LAYERS);   /* shots7f P12: no empty card on a real Mac */
			y = rowAt(v, COL_R, y, "Boot loader", &gValue[V_F_OC], 84);
		} else                                     /* r1 (pane-old#2): a card for the row (it lay on the Startup heading) */
			y = section(v, COL_R, 6, "Software", PI_LAYERS);
		y = rowAt(v, COL_R, y, "Driver", &gValue[V_F_TIER], 84);   /* ui7l: a real Mac shows MacintoshSMC too */
		if (!vintage && (gSys.smc[0] || gSys.smc_loaded || gSys.lsmc[0]))   /* Apple's SMC, no laptop driver of ours */
			y = rowAt(v, COL_R, y, "Driver version", &gValue[V_F_SMC], 104);
		if (!vintage && gSys.oc[0] && !xpsHere())  /* vlog32 */
			y = vlgRow(v, COL_R, y);
		{   /* r1: the rows valHelp() has no text for: their help on the name label (refresh() leaves it alone) */
			static const struct { int v; const char *t; } tp[4] = {{V_F_CFG, "Which EFI config file this start used."},
				{V_F_ARGS, "Options the system was started with (from the EFI config)."},
				{V_F_OC, "The boot loader that started this system, with its version."},
				{V_F_SMC, "The version of the driver that is loaded."}};
			for (int i = 0; i < 4; i++)
				setStr(gNameL[gU - gUIs][tp[i].v], "setToolTip:", tp[i].t);
		}
	}
	if (vintage) {                                 /* shots7f P12: a Mac's own startup keys, no BIOS setup */
		int as = strstr(gSys.cpu, "Apple") || strstr(gSys.kernel, "arm64");
		y = section(v, COL_R, y + 10, "Startup", PI_BIOS);
		id w = wrapped(v, R(COL_R - 2, y + 2, COL_W + 4, 42), as ? "For startup options, shut down, then hold the power button." :
			"At startup, hold Option for another disk or Command-R for Recovery.");
		m1(w, "setFont:", mFloat(C("NSFont"), "systemFontOfSize:", 11.0));
		y += wrapFit(w) + 6;
		endCard(v, y);
		return;
	}
	y = section(v, COL_R, y + 10, "BIOS setup", PI_BIOS);
	if (cap(MON_CAP_BIOSMAP) && biosLive()) {         /* bios-acer-1216: read from this laptop now, changeable */
		y = biosCard(v, y);
	} else if (DBG && cap(MON_CAP_BIOSMAP)) {       /* r1: the photographed list is Debug view's; the other views get the one line below */
		/* from the owner's setup photos, 19 Nov 2026 (notes/5920G-bios-setup-photos-2026-11-19.md) */
		static const char *it[8][3] = {
			{"SATA Mode", "AHCI", "AHCI is the disk mode this system needs."},
			{"Network Boot", "Disabled", "Off: nothing uses the network card before the system starts, and the start is shorter."},
			{"ME Devices", "Disabled", "Off: this system has no driver for these devices."},
			{"IGD Device 2", "Disabled", "Off: keeps an unused graphics device out of the way."},
			{"Primary video", "PEG", "The GeForce card drives the screen."},
			{"Video Repost", "Disabled", "Off: the graphics driver restores the screen itself after sleep."},
			{"Sleep states", "Yes / None", "Sleep needs every sleep state enabled."},   /* shots7f P35 */
			{"Legacy USB", "Enabled", "The USB installers need the BIOS\xE2\x80\x99s own USB support."}};
		for (int i = 0; i < 8; i++) {
			id n = label(v, R(COL_R - 2, y, 110, 17), it[i][0], 12.0, 0, uiSecondaryColor(), 0);
			char t[40];
			snprintf(t, sizeof(t), "%s \xE2\x9C\x93", it[i][1]);
			id val = label(v, R(COL_R + 110, y, COL_W - 108, 17), t, 12.0, 0, uiTextColor(), 1);
			setStr(n, "setToolTip:", it[i][2]);
			setStr(val, "setToolTip:", it[i][2]);
			y += ROW;
		}
		wrapped(v, R(COL_R - 2, y + 2, COL_W + 4, 42), "Recommended for BIOS 1.3813. Press F2 at startup to change one.");   /* shots7f P35 */
		y += 44;
	} else if ((pvM() && pvM()->smcText && !strncmp(pvM()->smcText, "XPSSMC", 6)) || xpsHere()) {   /* pvxps1 */
		wrapped(v, R(COL_R - 2, y + 2, COL_W + 4, 42), "The BIOS settings are in the XPSSMC pane, on its Keyboard & BIOS tab.");
		y += 44;
	} else {
		wrapped(v, R(COL_R - 2, y + 2, COL_W + 4, 42), dellTree() || cap(MON_CAP_BIOSMAP) ? "To change this laptop\xE2\x80\x99s BIOS settings, press F2 at start." :   /* shots7f P35; r1: the 5920G's key is F2 too */
			nmKind() == MON_NM_LAPTOP ? "To change BIOS settings, press the setup key at startup (usually F2 or F10)." :
			"To change BIOS settings, press the setup key at startup (usually F2, F10 or Delete).");
		y += 44;
	}
	endCard(v, y);
}

/* 2.9.6 (on request): System is one tab with
   three pages under a segmented control. Lights only where the laptop driver runs them (AspireSMC). */
/* 1529y (A-APP-6): Lights is shown only where a light can be switched (or, on the 5920G, the EC's light states can be
   read): Full view drops its System segment, Simple view hides its card. Debug view keeps them, greyed. */
static void sysShow(PaneUI *u, int k);
static void lightsShow(int canLed) {
	int want = canLed;                             /* r1: nothing to switch, nothing to show */
	PaneUI *u = &gUIs[0];
	if (u->sysSeg && cap(MON_CAP_WLED)) {
		long n = mGetLong(u->sysSeg, "segmentCount"), w = want ? u->sysL + 1 : u->sysL;
		if (n != w) {
			const CGFloat sw = SUB_SW;             /* ui7j */
			mRect(u->sysSeg, "setFrame:", R(segX(sw, (int)w), SUB_Y, segW(sw, (int)w), 24));
			os15SegFit(u->sysSeg);                 /* acer-os15 */
			mLong(u->sysSeg, "setSegmentCount:", w);
			if (w == u->sysL + 1) {
				CFStringRef t = CFStringCreateWithCString(0, "Lights", kCFStringEncodingUTF8);
				((void (*)(id, SEL, id, long))objc_msgSend)(u->sysSeg, S("setLabel:forSegment:"), (id)t, (long)u->sysL);
				((void (*)(id, SEL, CGFloat, long))objc_msgSend)(u->sysSeg, S("setWidth:forSegment:"), sw - SEG_IN, (long)u->sysL);
				if (t) CFRelease(t);
			} else if (mGetLong(u->sysSeg, "selectedSegment") < 0 || (u->sysPage[u->sysL] && !((BOOL (*)(id, SEL))objc_msgSend)(u->sysPage[u->sysL], S("isHidden")))) {
				mLong(u->sysSeg, "setSelectedSegment:", 0);
				sysShow(u, 0);
			}
			mBool(m0(u->sysSeg, "superview"), "setNeedsDisplay:", 1);
		}
	}
	u = &gUIs[1];
	for (int i = 0; i < u->nLightView; i++)
		if (!canLed || u->lightView[i] != u->lightNone)   /* lightsLayout() owns the "none" note */
			hide(u->lightView[i], !canLed);
}
static void sysShow(PaneUI *u, int k) {
	for (int i = 0; i < 4; i++)
		if (u->sysPage[i])
			mBool(u->sysPage[i], "setHidden:", i != k);
}
static void sysSeg(id self, SEL _cmd, id sender) {
	noteClear(1);                                  /* ui7i: a sub-tab change clears the status line */
	int k = (int)mGetLong(sender, "selectedSegment");
	if (k < 0 || k > 3)
		return;
	for (int m = 0; m < 3; m++)
		if (gUIs[m].sysSeg == sender) {
			sysShow(&gUIs[m], k);                  /* UI round 7: saved as the page's fixed id (sysPageId) */
			mon_pref_set_int("PaneSysPage2", gUIs[m].sysL == 3 || !k ? k : k + 1);
		}
	efiShow();                                     /* 3.4.5 */
}
static void tabStorage(id v);
static void tabSysAll(id v) {
	static const char *nm[4] = {"This Laptop", "Storage", "BIOS", "Lights"};   /* ui7j: one or two words */
	static void (*const pg[4])(id) = {tabSystem, tabStorage, tabFirmware, tabLights};
	const PvMachine *pm = pvM();
	int stor = 0, np = 3;                          /* ui7j: Storage is a Ports page now */
	(void)pm;
	int lights = cap(MON_CAP_WLED), n = lights ? np : np - 1;   /* 2 Dec: by what the laptop has (1529y: the WiFi light) */
	gU->sysL = np - 1;
	CGFloat sw = SUB_SW, sx = segX(sw, n);         /* ui7j */
	id seg = mRect(m0(C("NSSegmentedControl"), "alloc"), "initWithFrame:", R(sx, SUB_Y, segW(sw, n), 24));
	mLong(seg, "setSegmentCount:", n);
	mLong(m0(seg, "cell"), "setControlSize:", 1);
	m1(seg, "setFont:", uiFont(UI_SMALL));
	for (int i = 0; i < n; i++) {
		int k = stor || !i ? i : i + 1;            /* shots7f P12: a real Mac has no BIOS */
		CFStringRef t = CFStringCreateWithCString(0, k == 0 ? thisName(0) : k == 2 && gSys.tier == MON_TIER_VINTAGE ? "Firmware" : nm[k], kCFStringEncodingUTF8);
		((void (*)(id, SEL, id, long))objc_msgSend)(seg, S("setLabel:forSegment:"), (id)t, (long)i);
		((void (*)(id, SEL, CGFloat, long))objc_msgSend)(seg, S("setWidth:forSegment:"), sw - SEG_IN, (long)i);
		if (t) CFRelease(t);
	}
	m1(seg, "setTarget:", gSelf);
	mSel(seg, "setAction:", S("sysSeg:"));
	setStr(seg, "setToolTip:", "Switches between the pages of the System tab.");   /* r1 */
	m1(v, "addSubview:", seg);
	gU->sysSeg = keep(seg);
	m0(seg, "release");
	for (int i = 0; i < np; i++) {                 /* Lights is built where it is not shown: the refresh code addresses it */
		id p = subPage(R(0, SUB_TOP, CONT_W, CONT_H - SUB_TOP), pg[stor || !i ? i : i + 1], 0, 0);   /* ui7j */
		m1(v, "addSubview:", p);
		gU->sysPage[i] = keep(p);
		m0(p, "release");
	}
	int L = sysPageId(), k = stor || !L ? L : (L == 1 ? 0 : L - 1);   /* UI round 7: id -> this tab's segment */
	if (k >= n)
		k = 0;
	mLong(seg, "setSelectedSegment:", k);
	sysShow(gU, k);
}

/* r1 (owner rule 2): a row that explains itself: the help on its name label, which no refresh rewrites, and on the
   value until its first reading (stSet() and lapRefresh() then give the value its own tool tip) */
static CGFloat rowAtTip(id v, CGFloat x, CGFloat y, const char *name, id *out, CGFloat labW, const char *tip) {
	y = rowAt(v, x, y, name, out, labW);
	id sv = m0(v, "subviews");
	long c = mGetLong(sv, "count");
	if (c >= 2)                                    /* rowAt() adds the name label, then the value */
		setStr(mIdx(sv, "objectAtIndex:", c - 2), "setToolTip:", tip);
	setStr(*out, "setToolTip:", tip);
	return y;
}
static void tabStorage(id v) {
	CGFloat y = section(v, COL_L, 6, "Startup disk", MON_ICON_DISK);
	dotAt(v, COL_L, D_BOOT);
	y = rowAtTip(v, COL_L, y, "Volume", &gU->st[ST_BOOT_VOL], 70, "The volume this system started from.");
	y = rowAtTip(v, COL_L, y, "Disk", &gU->st[ST_BOOT_DISK], 70, "The disk that holds the startup volume.");
	y = rowAtTip(v, COL_L, y, "Kind", &gU->st[ST_BOOT_KIND], 70, "Whether the startup disk is solid state or a hard disk, and how it is connected.");
	if (DBG)                                       /* shots7f P37: "disk0 · 240 GB · Mac OS Extended" */
		y = rowAtTip(v, COL_L, y, "Device", &gU->st[ST_BOOT_DEV], 70, "The disk\xE2\x80\x99s device name, size and format.");
	y = barRow(v, COL_L, y, "Space", B_STDISK, V_ST_SPACE, 56, 64, 90.0, 97.0);
	endCard(v, y);
	{   /* 2.9.6 (on request): its own view, shown only while a drive is there */
		id ob = flipView(R(0, y + 17, CONT_W, 2 * ROW + 40));   /* review 2: 12 points under the card above, as sectionT */
		CGFloat oy = section(ob, COL_L, 0, "Optical drive", MON_ICON_DISC);
		dotAt(ob, COL_L, D_ODD);
		oy = rowAtTip(ob, COL_L, oy, "Drive", &gU->st[ST_ODD_DRIVE], 70, "The optical drive in this machine.");
		oy = rowAtTip(ob, COL_L, oy, "Disc", &gU->st[ST_ODD_DISC], 70, "The disc in the drive, if there is one.");
		endCard(ob, oy);
		gU->tbY[0] = y + 17;                       /* ports7b: Thunderbolt in the drive's place, or under it */
		gU->tbY[1] = y + 17 + oy + 17;
		m1(v, "addSubview:", ob);
		gU->oddBox = keep(ob);
		mBool(ob, "setHidden:", 1);                /* until the first reading */
		m0(ob, "release");
	}
	{   /* ports7b (on request): Thunderbolt / USB-C, only where it is */
		CGFloat th = 27 + (DBG ? 5 : 2) * ROW + 12;   /* r1: State is Debug view's */
		id tb = flipView(R(0, gU->tbY[0], COL_R - 14, th));
		CGFloat ty = sectionT(tb, COL_L, 0, "Thunderbolt", MON_ICON_PLUG, &gU->tbTitle);
		dotAt(tb, COL_L, D_TB);
		ty = rowAtTip(tb, COL_L, ty, "Controller", &gU->st[ST_TB_NAME], 70, "The chip that runs the Thunderbolt or USB-C ports.");
		if (DBG)                                   /* r1 (owner rule 1): a link power state; the card's dot keeps "No driver loaded" */
			ty = rowAtTip(tb, COL_L, ty, "State", &gU->st[ST_TB_STATE], 70, "Whether the controller is awake. It sleeps until something is plugged in.");
		ty = rowAt(tb, COL_L, ty, "Devices", &gU->st[ST_TB_DEV], 70);
		{   /* shots7f P37: its name label, "Ports" for a USB-C controller */
			id sv = m0(tb, "subviews");
			long c = mGetLong(sv, "count");
			gU->tbDevL = c >= 2 ? keep(mIdx(sv, "objectAtIndex:", c - 2)) : 0;
		}
		if (DBG) {
			ty = rowAtTip(tb, COL_L, ty, "Driver", &gU->st[ST_TB_DRV], 70, "The driver that runs the controller.");
			ty = rowAtTip(tb, COL_L, ty, "PCI ids", &gU->st[ST_TB_IDS], 70, "The controller\xE2\x80\x99s vendor and device ids.");
		}
		endCard(tb, ty);
		m1(v, "addSubview:", tb);
		gU->tbBox = keep(tb);
		gU->tbH = th;
		gU->tbAt = 0;
		mBool(tb, "setHidden:", 1);                /* until the first reading */
		m0(tb, "release");
	}

	/* ports7b: the reader's card in its own view (SX = its column there), hidden where the laptop has no reader */
	const CGFloat SX = 20;
	id sb = flipView(R(COL_R - SX, 0, COL_W + 2 * SX, CONT_H));
	m1(v, "addSubview:", sb);
	gU->sdBox = keep(sb);
	m0(sb, "release");
	v = sb;
	y = section(v, SX, 6, "SD card reader", MON_ICON_SDCARD);
	dotAt(v, SX, D_SD);
	y = rowAtTip(v, SX, y, "Reader", &gU->st[ST_SD_READER], 70, "The built-in card reader.");
	y = rowAtTip(v, SX, y, "Card", &gU->st[ST_SD_CARD], 70, "The card in the reader, with its size.");
	y = rowAtTip(v, SX, y, "Volume", &gU->st[ST_SD_VOL], 70, "The card\xE2\x80\x99s volume, as the Finder names it.");
	if (DBG) {
		y = rowAtTip(v, SX, y, "Driver", &gU->st[ST_SD_DRIVER], 70, "The driver that runs the card reader.");
		y = rowAtTip(v, SX, y, "Device", &gU->st[ST_SD_DEV], 70, "The card\xE2\x80\x99s device name.");
	}
	{
		gU->sdOpen = keep(button(v, gridR(SX, COL_W, 0, y + 2, 24), "Open", "sdOpen:", 0));     /* shots7f P06 */
		gU->sdEject = keep(button(v, gridR(SX, COL_W, 1, y + 2, 24), "Eject", "sdEject:", 0));
		setStr(gU->sdOpen, "setToolTip:", "Shows the card in the Finder (Disk Utility when nothing on it can be mounted).");
		setStr(gU->sdEject, "setToolTip:", "Ejects the card so it can be taken out safely.");
		mBool(gU->sdOpen, "setEnabled:", 0);
		mBool(gU->sdEject, "setEnabled:", 0);
		y += 30;
	}
	if (DBG) {                                        /* r1 (owner rule 1): the status line already shows Open's and Eject's result */
		y += 2;                                       /* the last command of this pane, as in System > Tools */
		label(v, R(SX - 2, y, 100, 17), "Last action", 12.0, 0, uiSecondaryColor(), 0);
		gU->lastCmd[1] = keep(wrapped(v, R(SX - 2, y + 17, COL_W + 4, 28), ""));   /* r1: two whole lines under the label */
		m1(gU->lastCmd[1], "setTextColor:", uiTextColor());
		lastCmdShow(gU->lastCmd[1], 1);
		y += 17 + 30;
	}
	gU->sdNote = keep(wrapped(v, R(SX - 2, y + 4, COL_W + 4, 42), sdRicoh() ? "SD and SDHC cards only. Eject a card before taking it out." :
		"SD, SDHC and SDXC cards. Eject a card before taking it out."));
	gU->sdNoteK = 1 + sdRicoh();                      /* r1: the plain text stays: storeRefresh() writes its own (longer) one only when this differs */
	endCard(v, y + 46);
}

/* ---- Simple view: the 1.7 page (two columns of plain rows and the controls; no bars, graphs or tabs) ---- */
static void simpleView(id v) {
	/* 2.2: the same plain-language rule as Full view - nothing that reads like a debug screen (EC levels, SSD link
	   state, light pin, wake internals: Debug view). Sound: volume, mute and the subwoofer switch. */
	const CGFloat L = COL_L + 12, Rc = COL_R + 12;
	CGFloat y = section(v, L, 6, "Processor", MON_ICON_CPU);   /* review 2: 6, as the tabs */
	dotAt(v, L, D_CPU);
	int many = gSys.ncpu > 2, smc = smcRows();          /* 1529y: rows this machine has */
	y = rowAt(v, L, y, many ? "All" : "Core 1", &gValue[V_CORE0], 60);
	y = rowAt(v, L, y, many ? "Busiest" : "Core 2", &gValue[V_CORE1], 60);
	y = row(v, L, y, "Temperature", V_CPUT);           /* r1 (owner rule 1): no Turbo counter and no graphics clock on this page */
	if (smc || gpuTempHere()) {
		y = section(v, L, y + 10, "Graphics", MON_ICON_GPU);
		dotAt(v, L, D_GPU);
		y = row(v, L, y, "Temperature", V_GPUT);
	}
	if (!macNoDisplay()) {                         /* as7g */
	y = section(v, L, y + 10, "Display", MON_ICON_DISPLAY);
	dotAt(v, L, D_DISP);
	y = brightRow(v, L, y);
	}
	if (!macNoBattery()) {                         /* as7g: a desktop Mac is always on mains power */
	y = section(v, L, y + 10, "Battery", MON_ICON_BATTERY);
	dotAt(v, L, D_BAT);
	y = rowAt(v, L, y, "Charge", &gValue[V_BATCHG], 60);
	y = rowAt(v, L, y, "State", &gValue[V_BATSTATE], 60);
	y = row(v, L, y, "Health", V_BATHEALTH);
	y = row(v, L, y, "Power source", V_PSRC);
	}
	endCard(v, y);
	const CGFloat yL = y;                             /* simple7d: where the left column ends */

	y = -4;
	gPopup = 0;
	if (!macNoFan()) {                             /* as7g: no Cooling card on a Mac without a fan */
	y = section(v, Rc, 6, "Cooling", MON_ICON_FAN);
	dotAt(v, Rc, D_FAN);
	y = rowAt(v, Rc, y, "Fan", &gValue[V_FAN], 60);
	if (cap(MON_CAP_FAN)) {
		static const char *lv[5] = {"Automatic", "Level 1", "Level 2", "Level 3", "Level 4"};
		gPopup = popupRow(v, Rc, y + 2, "Minimum speed", lv, 5, "fanPick:", 0);
		y += 28;
	} else
		gPopup = 0;
	y = xpsRow(v, Rc, y);                          /* xpsopen7f */
	}
	if (cap(MON_CAP_RADIO)) {                      /* 1529y (A-APP-7): the radio states are SMC5920G's */
	y = section(v, Rc, y + 10, "Wireless", MON_ICON_RADIO);
	dotAt(v, Rc, D_RADIO);
	{
		const char *rname[2] = {wifiWord(), "Bluetooth"};
		static const char *ract[2] = {"wifi:", "bt:"};
		const CGFloat bx1 = Rc + COL_W + (flatBtns() ? 0 : 4);   /* the buttons' right edge */
		CGFloat bw = 96;
		for (int d = 0; d < 2; d++) {              /* r1 (pane-new#24): the button says what it restarts; both as wide as the longer title */
			char t[48];
			snprintf(t, sizeof(t), "Restart %s", rname[d]);
			gRestart[d] = keep(button(v, R(bx1 - 96, y + d * 27, 96, 24), t, ract[d], MON_RADIO_RESTART));
			if (uiFrame(gRestart[d]).size.width > bw)
				bw = uiFrame(gRestart[d]).size.width;
		}
		for (int d = 0; d < 2; d++) {              /* shots7f P19: as Full view's */
			gRadioState[d] = 0;
			mRect(gRestart[d], "setFrame:", R(bx1 - bw, y, bw, 24));
			gToggle[d] = check(v, R(Rc - 2, y + 3, COL_W - 8 - bw, 18), rname[d], ract[d], MON_RADIO_ON);
			y += 27;
		}
	}
	} else
		gRadioState[0] = gRadioState[1] = gToggle[0] = gToggle[1] = gRestart[0] = gRestart[1] = 0;
	y = section(v, Rc, y + 10, "Sound", PI_SPEAKER);
	dotAt(v, Rc, D_SND);
	label(v, R(Rc - 2, y + 4, 60, 17), rowName("Volume"), 12.0, 0, uiTextColor(), 0);
	gU->aVol[0] = slider(v, R(Rc + 58, y + 1, COL_W - 58 - 92, 21), 0.0, 100.0, "audVol:", 0, 0);
	setStr(gU->aVol[0], "setToolTip:", "Sets the volume of the sound output.");   /* r1 */
	gU->aVolTxt[0] = keep(label(v, R(Rc + COL_W - 92, y + 4, 94, 17), DASH, 11.0, 0, uiTextColor(), 1));
	y += 26;
	gU->aMute[0] = check(v, R(Rc - 2, y + 3, 70, 18), "Mute", "audMute:", 0);
	setStr(gU->aMute[0], "setToolTip:", "Silences the sound output.");   /* r1 */
	gU->subOn = check(v, R(Rc + 100, y + 3, 110, 18), "Subwoofer", "subPick:", 0);
	setStr(gU->subOn, "setToolTip:", "The bass speaker under the laptop. Its level is in Full view > Sound.");
	if (!has5920Sub())
		mBool(gU->subOn, "setHidden:", 1);   /* sel-ok: a check box or switch from check(): NSView setHidden: is 10.3 */
	y += 24;
	if (cap(MON_CAP_WLED)) {                         /* 2 Dec: no Lights card on a laptop without switchable lights (1529y: the WiFi light) */
	endCard(v, y);                                 /* 1529y: as section() would, so the Lights views can be counted */
	y += 17;
	long c0 = mGetLong(m0(v, "subviews"), "count");
	y = section(v, Rc, y, "Lights", MON_ICON_LIGHT);      /* 26 Nov: below Sound, the last card of the column */
	dotAt(v, Rc, D_LIGHTS);
	{
		static const char *modes[3] = {"Follows Wi-Fi", "Always On", "Always Off"};
		gU->lightX = Rc; gU->lightY0 = y; gU->lightTop = gCardTop; gU->lightSig = 0;
		gLedPopup = popupRowL(v, Rc, y, "Wi-Fi light", modes, 3, "ledPick:", 0, &gU->lightLbl[0]);
		y += 28;
		gU->lightNone = keep(wrapped(v, R(Rc - 2, gU->lightY0 + 2, COL_W + 4, 30), "None of this laptop\xE2\x80\x99s lights can be switched from OS X."));
		setStr(gU->lightNone, "setToolTip:", "The Wi-Fi light needs this laptop\xE2\x80\x99s own driver.");   /* r1: no driver name outside Debug view */
		hide(gU->lightNone, 1);
	}
	{ int n0 = gCardN; endCard(v, y); gU->lightCard = gCardN > n0 ? gCards[gCardN - 1] : 0; }
	{   /* 1529y: what Lights added (the card went in at the back, under them) */
		id sv = m0(v, "subviews");
		long c1 = mGetLong(sv, "count");
		gU->nLightView = 0;
		for (long i = c0 + 1; i < c1 && gU->nLightView < 11; i++)
			gU->lightView[gU->nLightView++] = mIdx(sv, "objectAtIndex:", i);
		if (gU->lightCard)
			gU->lightView[gU->nLightView++] = gU->lightCard;
	}
	} else                                         /* r1 (owner rule 1): no VT-d switch here (it rewrites the EFI): Debug view's System > BIOS has it */
		endCard(v, y);
	{   /* simple7d (on request): one even grid with no holes.
	       Three a row across both columns when the left column leaves room, else two a row under the right column.
	       The buttons of a row share its width and their frames touch (the bezels' own 6 pt insets make Aqua's 12 pt
	       gap and line the bezels up with the cards' edges); the last row sits where the old one did. Buttons this
	       machine does not get (the EFI tools on a real Mac) are left out of the grid, not left as holes: a real Mac
	       has one row of three. */
		enum { B_SR, B_SU, B_CL, B_IE, B_USB, B_FIX };   /* c19: was B_EFI, out of this page since r1 */
		static const char *title[6] = {"System Report\xE2\x80\xA6", 0, 0, "Install EFI\xE2\x80\xA6",
			"Make USB Installer\xE2\x80\xA6", "System Fixes\xE2\x80\xA6"};
		static const char *act[6] = {"sysInfo:", "swUpdate:", "collectLogs:", "installEfi:", "usbMaker:", "fxOpen:"};
		static const int ord3[6] = {B_SR, B_SU, B_CL, B_IE, B_USB, B_FIX}, ord2[6] = {B_SR, B_SU, B_IE, B_USB, B_CL, B_FIX};
		const int hack = cap(MON_CAP_HACK), n = hack ? 5 + fxWanted() : 3, m = (int)(gU - gUIs);   /* r1 (owner rule 1): no Mount EFI on this page */
		const CGFloat in = flatBtns() ? 0 : 6, bg = flatBtns() ? 8 : 0, bot = TAB_H - 30, gap = 12 + 22;   /* shots7f P06: no
		                                           inset and an 8 pt gap on 11+; P15: 22 for the Tools heading */
		const CGFloat xr = Rc - CARD_PAD + COL_W + 2 * CARD_PAD + in;   /* the right card's edge, plus the inset */
		CGFloat xa = L - CARD_PAD - in, low = (yL > y ? yL : y) + 5;    /* 5: a card ends 5 below its last row */
		int per = 3, rows = (n + per - 1) / per;
		CGFloat dy = 27, top = bot - (rows - 1) * dy;
		if (low + gap > top) {                     /* the left column reaches down too far: under the right one */
			per = 2;
			rows = (n + per - 1) / per;
			top = bot - (rows - 1) * dy;
			xa = Rc - CARD_PAD - in;
			if (y + 5 + gap > top) {
				top = y + 5 + gap;
				if (top > bot - (rows - 1) * dy + 0.5) {   /* shots1222: too low for the page: the rows close up */
					top -= 2;
					dy = (bot - top) / (rows - 1);
					if (dy < 25) dy = 25;
				}
			}
		}
		const int *ord = per == 3 ? ord3 : ord2;
		const CGFloat w = (xr - xa - (per - 1) * bg) / per;
		{                                          /* shots7f P15: the grid's heading, as a card's */
			CGFloat hx0 = xa + in + CARD_PAD;
			pictureTint(v, R(hx0 - 1, top - 21, 14, 14), paneIcon(PI_WRENCH, 14.0, 0.34));
			label(v, R(hx0 + 18, top - 22, COL_W - 20, 16), "Tools", 11.5, 1, uiTextColor(), 0);
		}
		gEfiBtn[m] = gLogBtn[m] = gSwuBtn[m] = gIeBtn[m] = 0;
		for (int k = 0, j = 0; k < 6; k++) {
			int i = ord[k];
			if ((!hack && i >= B_IE) || (i == B_FIX && n < 6))   /* 3 Dec (B3): not the EFI tools on a real Mac; r1: Mount EFI is Full and Debug view's */
				continue;
			int r0 = n - n % per, last = n % per && j >= r0;   /* a short last row: its buttons share the whole width */
			CGFloat bw = last ? (xr - xa - (n % per - 1) * bg) / (n % per) : w;
			CGFloat bx = last ? xa + (j - r0) * (bw + bg) : xa + (j % per) * (w + bg);
			const char *t = i == B_SU ? swuTitle() : i == B_CL ? logTitle() : i == B_IE ? ieTitle() : title[i];
			id sb = button(v, R(bx, top + (j / per) * dy, bw, 24), t, act[i], 0);
			if (i == B_CL) {                       /* 7b */
				setStr(sb, "setToolTip:", "Opens Collect Logs: choose what to gather in its window. Hold Option to choose in Terminal.");
				gLogBtn[m] = keep(sb);
			} else if (i == B_SU) {
				setStr(sb, "setToolTip:", "Opens Software Update. Hold Option for the updater for older macOS.");
				gSwuBtn[m] = keep(sb);
			} else if (i == B_IE) {                /* alt7e */
				setStr(sb, "setToolTip:", "Opens Install Acer EFI. Hold Option to open it at Other Setup\xE2\x80\xA6, the Aspire "
					"5920G\xE2\x80\x99s ready-made setups.");
				gIeBtn[m] = keep(sb);
			} else if (i == B_SR)                  /* r1 */
				setStr(sb, "setToolTip:", "Opens the system\xE2\x80\x99s own report on this machine\xE2\x80\x99s hardware and software.");
			else if (i == B_FIX)
				setStr(sb, "setToolTip:", "Switches for Tiger and older systems, and what takes up disk space.");
			else if (i == B_USB)
				setStr(sb, "setToolTip:", "Opens USB Installer Maker: makes a Mac OS X / macOS installer USB stick, with the EFI on it.");
			j++;
		}
	}
}

static void tabOverview(id v);
static void tabPower(id v);
static void tabNetwork(id v);
static void tabLights(id v);
static void tabSystem(id v);

/* build view m (0 full, 1 simple) the first time it is wanted; its controls land in gUIs[m] */
static void tabFirmware(id v);
static void tabSysAll(id v);
static int liveDarwin(void) {                       /* 2.8.5: Darwin major (8 = 10.4 ... 18 = 10.14, 19 = 10.15 ...) */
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
static int paneDarwin(void) { return gPreview ? kPvOs[gPv.os].darwin : liveDarwin(); }   /* 26 Nov: a preview's own */
/* ---- 26 Nov: the laptop tab (LaptopSMC, our HP / Lenovo driver), named after the kind ("ThinkPad", "IdeaPad", "HP");
   it holds only what this model's firmware reports (the kext publishes an ...-ok key per control) */
static MonLaptop gLap;
enum { LV_CHARGE, LV_DRIVER, LV_KEYS, LV_EVENTS, LV_LAST, LV_MIC, LV_LAUNCH, LV_COUNT };
static const int kPerfOrder[3] = {MON_PERF_PERFORMANCE, MON_PERF_BALANCED, MON_PERF_QUIET};
static const int kChgStop[5] = {100, 90, 80, 70, 60};
static const char *lapLaunchName(void) {
	return !strcmp(gSys.lsmc_kind, "ThinkPad") ? "ThinkVantage" : !strcmp(gSys.lsmc_kind, "IdeaPad") ? "Novo button" :
		!strcmp(gSys.lsmc_kind, "HP") ? "HP info key" : "Laptop key";   /* pass 3: short in both views ("ThinkVantage key" was cut) */
}
static void tabLaptop(id v) {
	MonLaptop *l = &gLap;
	lsmcRead(l);
	int think = !strcmp(l->kind, "ThinkPad"), idea = !strcmp(l->kind, "IdeaPad"), hp = !strcmp(l->kind, "HP");
	CGFloat y = section(v, COL_L, 6, "Performance", PI_GAUGE);
	if (l->perf_ok) {
		const char *pm[3];
		for (int i = 0; i < 3; i++)
			pm[i] = mon_perf_label(kPerfOrder[i]);
		gU->lapPerf = keep(popupRow(v, COL_L, y, "Mode", pm, 3, "lapPerf:", 0));
		setStr(gU->lapPerf, "setToolTip:", "Picks how the laptop balances speed against heat and fan noise.");   /* r1 */
		y += 30;
		if (DBG) {                                 /* r1 (owner rule 1): the machinery in Debug view, one plain line elsewhere */
			wrapped(v, R(COL_L - 2, y, COL_W + 4, 44), hp ? "HP\xE2\x80\x99s thermal profile, the one HP\xE2\x80\x99s own software sets: the firmware\xE2\x80\x99s "
				"fan curve and power limits. The menu bar app sets it again after a restart." : "Lenovo\xE2\x80\x99s dynamic thermal control "
				"(DYTC): the firmware\xE2\x80\x99s own fan curve and power limits. The menu bar app sets it again after a restart.");
			y += 46;
		} else
			y += wrapFit(wrapped(v, R(COL_L - 2, y, COL_W + 4, 44), "The laptop\xE2\x80\x99s own balance of speed, heat and fan noise.")) + 4;
	} else {
		wrapped(v, R(COL_L - 2, y + 2, COL_W + 4, 30), "This model has no performance modes.");
		y += 32;
	}
	y = hxPolicyRows(v, y);                        /* hpx7g */
	y = section(v, COL_L, y + 10, "Battery care", MON_ICON_BATTERY);
	int any = 0;
	if (l->care_ok) {                              /* hpcare1 */
		const char *cv[8];
		for (int i = 0; i < l->care_n; i++)
			cv[i] = l->care_val[i];
		gU->hxCare = keep(popupRow(v, COL_L, y, "Charging", cv, l->care_n, "hxCarePick:", 0));
		setStr(gU->hxCare, "setToolTip:", "How HP\xE2\x80\x99s BIOS looks after the battery. A change applies after a restart.");
		y += 28;
	}
	if (l->thr_ok[0]) {
		static const char *ci[5] = {"Charge to full", "Stop at 90 %", "Stop at 80 %", "Stop at 70 %", "Stop at 60 %"};
		gU->lapChg = keep(popupRow(v, COL_L, y, "Charge limit", ci, 5, "lapChg:", 0));
		setStr(gU->lapChg, "setToolTip:", "Stops charging at this level, so the battery lasts more years.");   /* r1 */
		y += 28;
		y = rowAt(v, COL_L, y, "Now", &gU->lapV[LV_CHARGE], 104);
		any = 1;
	}
	static const char *ck[4] = {"Pause charging (runs on the adapter)", "Run on battery while plugged in",
		"Conservation mode (stops near 60 %)", "Rapid charge"};
	static const char *ckTip[4] = {"Stops charging until you turn this off.", "Uses the battery even with the adapter connected.",   /* r1 */
		"For a laptop that stays plugged in: the battery ages more slowly.", "Fills the battery faster."};
	const int cok[4] = {l->inhibit_ok, l->discharge_ok, l->cons_ok, l->rapid_ok};
	for (int i = 0; i < 4; i++)
		if (cok[i]) {
			gU->lapChk[i] = check(v, R(COL_L - 2, y + 3, COL_W, 18), ck[i], "lapCheck:", i);
			setStr(gU->lapChk[i], "setToolTip:", ckTip[i]);
			y += 23;
			any = 1;
		}
	{   /* r1 (owner rule 2): one short line; the IdeaPad's two switches say it themselves */
		const char *t = think && any ? "Charging starts again 5 % below the limit." : idea && any ? 0 :
			hp ? "Battery care is set in HP\xE2\x80\x99s BIOS setup." : "This model has no battery care controls.";
		if (l->care_ok) {                          /* hpcare1: hxCareShow() fills this one in */
			gU->hxCareT = keep(wrapped(v, R(COL_L - 2, y + 4, COL_W + 4, 44), t ? t : ""));
			y += 48;
		} else if (t)
			y += wrapFit(wrapped(v, R(COL_L - 2, y + 4, COL_W + 4, 44), t)) + 8;
	}
	endCard(v, y);

	y = section(v, COL_R, 6, l->tab_ok && hp ? "Keyboard & Trackpad" : "Keyboard", PI_KEYBOARD);   /* hpx7g */
	if (l->kbd_ok) {
		static const char *k3[3] = {"Off", "Low", "High"}, *k2[2] = {"Off", "On"};
		int max = na(l->kbd_max) ? 2 : l->kbd_max;
		gU->lapKbd = keep(popupRow(v, COL_R, y, "Keyboard light", max >= 2 ? k3 : k2, max >= 2 ? 3 : 2, "lapKbd:", 0));
		setStr(gU->lapKbd, "setToolTip:", "Sets how bright the keyboard\xE2\x80\x99s light is.");   /* r1 */
		y += 30;
	}
	if (l->fnlock_ok) {
		gU->lapChk[4] = check(v, R(COL_R - 2, y + 3, COL_W, 18), "Fn lock", "lapCheck:", 4);
		setStr(gU->lapChk[4], "setToolTip:", "Swaps what the top-row keys do with and without Fn.");   /* r1 */
		y += 23;
	}
	if (l->usb_ok) {
		gU->lapChk[5] = check(v, R(COL_R - 2, y + 3, COL_W, 18), "USB charging while asleep or off", "lapCheck:", 5);
		setStr(gU->lapChk[5], "setToolTip:", "Lets a USB port charge a phone while the laptop sleeps or is off.");   /* r1 */
		y += 23;
	}
	if (l->tab_ok && hp) {                         /* hpx7g: two lines where the switch leaves too little room */
		gU->lapTab = check(v, R(COL_R - 2, y + 4, COL_W, 22), "Turn off the keyboard and trackpad in tablet mode", "hxTab:", 0);
		setStr(gU->lapTab, "setToolTip:", "Ignores the keys and the trackpad while the screen is folded back.");   /* r1 */
		gU->hxAny = 1;
		y += 30;
	}
	{
		char lt[120];
		snprintf(lt, sizeof(lt), "What this key does now. Change it in %s.", sheetName());   /* r1 */
		y = rowAtTip(v, COL_R, y + 2, lapLaunchName(), &gU->lapV[LV_LAUNCH], 104, lt);
		y = rowAtTip(v, COL_R, y, "Mic-mute key", &gU->lapV[LV_MIC], 104, "What the microphone key does now.");
		snprintf(lt, sizeof(lt), "Set what the launch key does in %s.", sheetName());
		y += wrapFit(wrapped(v, R(COL_R - 2, y + 4, COL_W + 4, 30), lt)) + 8;
	}
	if (DBG) {                                     /* r1 (owner rule 1): the driver's version, its counters and how it was written */
		y = section(v, COL_R, y + 10, "Driver", PI_WRENCH);
		y = rowAtTip(v, COL_R, y, "Driver", &gU->lapV[LV_DRIVER], 104, "The version of the laptop\xE2\x80\x99s driver, or Not loaded.");
		if (think)
			y = rowAtTip(v, COL_R, y, "Hot keys", &gU->lapV[LV_KEYS], 104, "Whether the laptop\xE2\x80\x99s special keys reach the driver.");
		y = rowAtTip(v, COL_R, y, "Events", &gU->lapV[LV_EVENTS], 104, "How many key and lid events the laptop has reported since startup.");
		y = rowAt(v, COL_R, y, "Last event", &gU->lapV[LV_LAST], 104);
		wrapped(v, R(COL_R - 2, y + 4, COL_W + 4, 58), "Our own driver, written from this firmware\xE2\x80\x99s ACPI methods. Only the "
			"controls the firmware reports are here; the keys it handles itself (brightness, volume) stay with it.");
		y += 62;                                   /* UI round 7: four lines with Lucida Grande */
	}
	endCard(v, y);
}
/* UI round 7 (owner: fold AirPods into the Sound tab): where the AirPods controls exist (10.14 and older, with the AirPods
   support) Sound has a page switch - Output & Input, then the three AirPods pages; elsewhere it is one page as before and
   the AirPods controls are built off screen (the refresh code addresses them). The tab view keeps its size. */
#include "pane_air.inc"                        /* c20: Sound > AirPlay */
/* the pages of the switch, left to right: 0 Output & Input, 1 AirPods, 4 AirPlay (2 and 3 were AirPods pages once) */
static int sndPages(int *pg, int pods, int air) {
	int n = 0;
	pg[n++] = 0;
	if (pods)
		pg[n++] = 1;
	if (air)
		pg[n++] = 4;
	return n;
}
static void sndShow(PaneUI *u, int k) {
	if (u->sndPage)
		mBool(u->sndPage, "setHidden:", k != 0);
	if (u->podsPage)
		mBool(u->podsPage, "setHidden:", k != 1);
	airHide((int)(u - gUIs), k != 4);
	if (k == 4)
		airSeen((int)(u - gUIs));
}
static void sndSeg(id self, SEL _cmd, id sender) {
	noteClear(1);                                  /* ui7i: a sub-tab change clears the status line */
	int pg[3], i = (int)mGetLong(sender, "selectedSegment"), k = -1;
	for (int m = 0; m < 3; m++)
		if (gUIs[m].podsSeg == sender && i >= 0 && i < sndPages(pg, gUIs[m].podsPage != 0, airHas(m)))
			k = pg[i];
	if (k < 0)
		return;
	for (int m = 0; m < 3; m++)
		if (gUIs[m].podsSeg == sender)
			sndShow(&gUIs[m], k);
	mon_pref_set_int("PaneSoundPage", k);
}
static void tabSound(id v) {
	static const char *nm[5] = {"Output & Input", "AirPods", 0, 0, "AirPlay"};   /* c18, c20 */
	int pods = cap(MON_CAP_PODS) != 0, air = airWanted(), pg[3], np = sndPages(pg, pods, air);
	const PvMachine *pm = pvM();
	int own = pm && pm->tab[0].label;              /* a preview of another pane's tabs: its Sound only */
	if (own || paneDarwin() > 18 || np < 2) {
		tabSoundPage(v);
		return;
	}
	CGFloat sw = 150, sx = segX(sw, np);
	id seg = mRect(m0(C("NSSegmentedControl"), "alloc"), "initWithFrame:", R(sx, 4, segW(sw, np), 24));
	mLong(seg, "setSegmentCount:", np);
	mLong(m0(seg, "cell"), "setControlSize:", 1);
	m1(seg, "setFont:", uiFont(UI_SMALL));
	for (int i = 0; i < np; i++) {
		CFStringRef t = CFStringCreateWithCString(0, nm[pg[i]], kCFStringEncodingUTF8);
		((void (*)(id, SEL, id, long))objc_msgSend)(seg, S("setLabel:forSegment:"), (id)t, (long)i);
		((void (*)(id, SEL, CGFloat, long))objc_msgSend)(seg, S("setWidth:forSegment:"), sw - SEG_IN, (long)i);
		if (t) CFRelease(t);
	}
	m1(seg, "setTarget:", gSelf);
	mSel(seg, "setAction:", S("sndSeg:"));
	setStr(seg, "setToolTip:", "Switches between the pages of the Sound tab.");   /* r1 */
	m1(v, "addSubview:", seg);
	id p = flipView(R(0, 34, CONT_W, CONT_H - 34));
	gU->vhPitch = 19;                              /* the page is 34 points shorter than the tab */
	tabSoundPage(p);
	m1(v, "addSubview:", p);
	gU->sndPage = keep(p);
	m0(p, "release");
	if (pods) {
		id pp = flipView(R(0, 34, CONT_W, CONT_H - 34));
		podsPageBuild(pp);
		m1(v, "addSubview:", pp);
		gU->podsPage = keep(pp);
		m0(pp, "release");
		podsSheetBuild();
	}
	if (air)
		airPageBuild(v);
	gU->podsSeg = keep(seg);                       /* the preview shield lets it through */
	m0(seg, "release");
	int k = mon_pref_get_int("PaneSoundPage", 0, 4, 0), at = 0;
	if (k == 2 || k == 3)                          /* the other AirPods pages, once */
		k = 1;
	for (int i = 0; i < np; i++)
		if (pg[i] == k)
			at = i;
	mLong(seg, "setSelectedSegment:", at);
	sndShow(gU, pg[at]);
}
/* 26 Nov: the tab, after Power, when LaptopSMC is loaded (built in each view that has tabs) */
#include "pane_input.inc"
#include "pane_sub7j.inc"                        /* ui7j: Input, Ports and the page helper */
#include "pane_lap7m.inc"                         /* ui7m-b: Fan & Posture */
/* UI round 7 (owner: six tabs or fewer): LaptopSMC's controls - performance, battery care, keys - are the second page of
   Power & Cooling, named after the kind as its tab was ("ThinkPad", "IdeaPad", "HP"); without LaptopSMC the tab is one
   page as before. A preview of another pane's tabs keeps its own Laptop tab (PVK_LAPTOP). */
static void powShow(PaneUI *u, int k) {
	for (int i = 0; i < 3; i++)
		if (u->powPage[i])
			mBool(u->powPage[i], "setHidden:", i != k);
}
static void powSeg(id self, SEL _cmd, id sender) {
	noteClear(1);                                  /* ui7i: a sub-tab change clears the status line */
	int k = (int)mGetLong(sender, "selectedSegment");
	if (k < 0 || k > 2)
		return;
	for (int m = 0; m < 3; m++)
		if (gUIs[m].powSeg == sender)
			powShow(&gUIs[m], k);
	mon_pref_set_int("PanePowerPage", k);
}
static void tabPower(id v) {
	const PvMachine *pm = pvM();
	if (!gSys.lsmc[0] || (pm && pm->tab[0].label)) {
		tabPowerPage(v);
		return;
	}
	int pn = lfHas() ? 3 : 2;                      /* ui7m-b: Fan & Posture where ThinkSMC / EnvySMC has them */
	const char *nm[3] = {"General", gSys.lsmc_kind[0] ? gSys.lsmc_kind : "Laptop", lfPageName()};
	CGFloat sw = SUB_SW, sx = segX(sw, pn);         /* ui7j */
	id seg = mRect(m0(C("NSSegmentedControl"), "alloc"), "initWithFrame:", R(sx, SUB_Y, segW(sw, pn), 24));
	mLong(seg, "setSegmentCount:", pn);
	mLong(m0(seg, "cell"), "setControlSize:", 1);
	m1(seg, "setFont:", uiFont(UI_SMALL));
	for (int i = 0; i < pn; i++) {
		CFStringRef t = CFStringCreateWithCString(0, nm[i], kCFStringEncodingUTF8);
		((void (*)(id, SEL, id, long))objc_msgSend)(seg, S("setLabel:forSegment:"), (id)t, (long)i);
		((void (*)(id, SEL, CGFloat, long))objc_msgSend)(seg, S("setWidth:forSegment:"), sw - SEG_IN, (long)i);
		if (t) CFRelease(t);
	}
	m1(seg, "setTarget:", gSelf);
	mSel(seg, "setAction:", S("powSeg:"));
	setStr(seg, "setToolTip:", "Switches between the pages of the Power & Cooling tab.");   /* r1 */
	m1(v, "addSubview:", seg);
	gU->powSeg = keep(seg);                        /* the preview shield lets it through */
	m0(seg, "release");
	for (int i = 0; i < pn; i++) {
		id p = subPage(R(0, SUB_TOP, CONT_W, CONT_H - SUB_TOP), i == 2 ? tabLapFan : i ? tabLaptop : tabPowerPage, 0, 0);   /* ui7j */
		m1(v, "addSubview:", p);
		gU->powPage[i] = keep(p);
		m0(p, "release");
	}
	int k = mon_pref_get_int("PanePowerPage", 0, pn - 1, 0);
	mLong(seg, "setSelectedSegment:", k);
	powShow(gU, k);
}
#include "pane_lp.inc"                         /* lp7h: the Patches tab (UI-CONTRACT-legacypatch.md v1) */
#include "pane_fix.inc"                        /* c19: Tools > System Fixes... */
#include "pane_ui7i.inc"                          /* ui7i */
static void buildMode(int m) {
	if (gCont[m] || !gMain)
		return;
	if (gPreview) {                                /* shots7f P10: rows are built only for readings this machine has */
		pvReadings(&gR);
		pvStats(&gX);
	} else {
		mon_read(&gR);
		mon_stats(&gX);
	}
	PaneUI *was = gU;
	gU = &gUIs[m];
	if (m != 1) {
		id tabs = mRect(m0(C("NSTabView"), "alloc"), "initWithFrame:", R(TAB_X, HEAD_H, TAB_W, TAB_H));
		const PvMachine *pm = pvM();               /* 26 Nov: a preview of a machine with its own pane: its tabs */
		int own = pm && pm->tab[0].label;
		m1(tabs, "setFont:", mFloat(C("NSFont"), "systemFontOfSize:", own && pm->tabPt ? (CGFloat)pm->tabPt : 13.0));   /* 2.9.4 (owner: tabs too small): 13 pt */   /* 2.9: nine tabs with AirPods */
		/* 2.7: Storage between Network and Lights & Keys */
		/* 2.9.6: seven tabs; System holds Hardware & Software, Firmware & BIOS and Lights */
		static const char *tname[NTABS] = {"Overview", "Power & Cooling", "Sound", "AirPods", "Devices", "Storage", "System"};   /* ui7j: Ports; ui7k: Devices */
		static void (*const build[NTABS])(id) = {tabOverview, tabPower, tabSound, tabSound, tabPortsN, tabStorage, tabSysAll};
		for (int i = 0; own && i < 8 && pm->tab[i].label; i++) {
			int k = pm->tab[i].kind;
			CFStringRef ident = CFStringCreateWithCString(0, pm->tab[i].label, kCFStringEncodingUTF8);
			id item = m1(m0(C("NSTabViewItem"), "alloc"), "initWithIdentifier:", (id)ident);
			if (ident) CFRelease(ident);
			setStr(item, "setLabel:", pm->tab[i].label);
			id cv = flipView(R(0, 0, CONT_W, CONT_H));
			if (k < NTABS) build[k](cv);
			else if (k == PVK_LAPTOP) tabLaptop(cv);
			else tabMock(cv, k - PVK_MOCK);
			ui7iAddCv(m, cv);
			m1(item, "setView:", cv);
			m0(cv, "release");
			m1(tabs, "addTabViewItem:", item);
			m0(item, "release");
		}
		for (int i = 0; !own && i < NTABS; i++) {
			if (i == 3 || i == 5)                  /* UI round 7: AirPods is in Sound, Storage a page of System */
				continue;
			CFStringRef ident = CFStringCreateWithCString(0, tname[i], kCFStringEncodingUTF8);
			id item = m1(m0(C("NSTabViewItem"), "alloc"), "initWithIdentifier:", (id)ident);
			if (ident) CFRelease(ident);
			{   /* 2.9.4 (26 Nov shots "Power &..." / "Lights &..."): nine tabs only fit with the short names */
				setStr(item, "setLabel:", tname[i]);   /* UI round 7: six tabs or fewer, so the full names fit */
			}
			id cv = flipView(R(0, 0, CONT_W, CONT_H));
			build[i](cv);
			ui7iAddCv(m, cv);
			/* 3.3.5 (Inspiron 1525 shots): and on the Acer laptops and real Macs only */
			int podsHere = cap(MON_CAP_PODS);          /* 2 Dec: mon_caps */
			if (i == 3 && (paneDarwin() > 18 || !podsHere)) {         /* 2.8.5 (owner): the AirPods tab on 10.14 Mojave and older only. */
				m0(item, "release");                   /* Its controls are built (the refresh code addresses them) but */
				continue;                              /* the tab is never added */
			}
			m1(item, "setView:", cv);
			m0(cv, "release");
			m1(tabs, "addTabViewItem:", item);
			m0(item, "release");
			if (i == 2)
				addInputTab(tabs, m);                  /* 3.3.9: Input after Sound */
		}
		m1(gMain, "addSubview:", tabs);
		lpAddTab(tabs, own);                       /* lp7h: Patches (10.9: Mavericks Forever; 10.14+: Graphics & Root Patches) */
		m1(tabs, "setDelegate:", gSelf);           /* 3.4.5: tabView:didSelectTabViewItem: (efiTab) */
		th2Tabs(tabs);                             /* acer-tahoe2 */
		gCont[m] = keep(tabs);
		m0(tabs, "release");
	} else {
		id sv = flipView(R(TAB_X, HEAD_H, TAB_W, TAB_H));
		simpleView(sv);
		gUi7iDirty = 1;
		m1(gMain, "addSubview:", sv);
		gCont[1] = keep(sv);
		m0(sv, "release");
	}
	gU = was;
}
static void shieldPlace(void);
static void showMode(int m) {
	m = m < 0 || m > 2 ? 0 : m;
	buildMode(m);
	if (!gCont[m])
		return;
	gMode = m;
	gU = &gUIs[m];
	osLineShow();                                  /* UI round 7: the driver version in Debug view only */
	for (int i = 0; i < 3; i++)
		if (gCont[i])
			mBool(gCont[i], "setHidden:", i != m);   /* sel-ok: gCont[] holds the tab view and the scroll view: NSView setHidden: is 10.3 */
	efiShow();                                     /* 3.4.5 */
	if (gEfiLine)
		mBool(gEfiLine, "setHidden:", m != 2);         /* which EFI config booted: Debug view */
	if (gLayoutPopup) {                            /* 2.9: Preview only in Debug view. 26 Nov (owner): a preview stays on */
		mBool(gLayoutPopup, "setHidden:", m != 2 && !gPreview);   /* through Full, Simple and every tab; Debug > This Laptop */
		mBool(gLayoutLabel, "setHidden:", m != 2 && !gPreview);   /* ends it. shots7f P14: and a running preview keeps the
		                                                          picker in every view, as the way out of it */
	}
	hdrFit();                                      /* UI round 7: the lines' room and the machine line, for this view */
	shieldPlace();
	if (gStatLine) {                               /* no blank line where it is hidden */
		NSPoint o = {gHdrX, m == 2 ? 87 : 72};      /* 7b: under the larger name */
		((void (*)(id, SEL, NSPoint))objc_msgSend)(gStatLine, S("setFrameOrigin:"), o);
	}
	memset(gValHash[m], 0, sizeof(gValHash[m]));
	memset(gDotHash[m], 0, sizeof(gDotHash[m]));       /* 2.7 */
	memset(gStHash[m], 0, sizeof(gStHash[m]));
	memset(gSig, 0, sizeof(gSig));                 /* the sound pop-ups of this view are filled again */
	gBrightSent = -1;
	gBrightHold = 0;
	gAudHold = 0;
}
static void modePick(id self, SEL _cmd, id sender) {
	int m = (int)mGetLong(sender, "indexOfSelectedItem");
	if (m < 0 || m > 2)                            /* ui7m-b2: Full, Simple and Debug View in every copy */
		m = 0;
	mon_pref_set_int("PaneView", m);
	showMode(m);
	refresh(self, 0, 0);
	char t[200];                                   /* shots7f P04: says what the view has; Debug names only what exists */
	if (m == 1)
		snprintf(t, sizeof(t), "Simple View shows the essentials on one page.");
#if 1                                          /* ui7m-b2 */
	else if (m == 2)
		snprintf(t, sizeof(t), "Debug View shows everything, including %s%s.",
			cap(MON_CAP_EC) || cap(MON_CAP_WLED) ? "controller bytes, pins and " : "",
			cap(MON_CAP_HACK) ? "boot arguments and the EFI config" : "driver details");
#endif
	else
		snprintf(t, sizeof(t), "Full View has a tab for each part of %s.", thisName(1));
	note(t);
}

/* 2.9.6 (on request): one sheet for what the menu bar app does - its icon, the on-screen display, the keys. */
static id gSheet, gSOsd, gSKey[6], gSApp;
static int gSheetIsSheet;
/* 26 Nov: [5] = the laptop's own launch key through LaptopSMC (ThinkVantage, the HP information key, the Novo button) */
static const int kKeyId[6] = {1, 7, 3, 4, 2, 8};
static const int kKeyDef[6] = {MON_KA_PANE, MON_KA_APPS, MON_KA_WEB, MON_KA_MAIL, MON_KA_LOCK, MON_KA_PANE};
/* 26 Nov (owner): the little-person key IS the arcade key on the 5920G - one key, one row */
static const char *const kKeyName[6] = {"Blue e key", "Arcade key", "Web key", "Mail key", "Pause / Break", ""};
static const char *keyName(int i) { return i == 5 ? lapLaunchName() : kKeyName[i]; }
static const char *const kActName[MON_KA_COUNT] = {"", "Open this pane", "Launchpad / Applications", "Mission Control",
	"Web browser", "Mail", "Finder", "Music / iTunes", "Play / Pause", "Lock the screen", "Nothing",
	"AirPods: next noise mode", "Connect / drop AirPods",   /* 2.9.8; pass 3: "AirPods: connect / disconnect" was cut */
	/* 26 Nov */
	"An app or file", "Screen saver", "Sleep the display", "Sleep", "Take a screenshot", "Dashboard", "Calculator",
	"Terminal", "Activity Monitor", "Wi-Fi on / off", "Bluetooth on / off", "Lights on / off", "Fan boost on / off",
	"Battery and temperature", "Insert coin (arcade)"};   /* pass 3: "Show battery and temperature" was cut */
/* shots7f P46: the name this OS X gives it: iTunes before 10.15, Music after; Launchpad on 10.7+, Applications before */
static const char *actName(int a) {
	if (a == MON_KA_APPS)
		return liveDarwin() >= 11 ? "Launchpad" : "Applications";
	if (a == MON_KA_MUSIC)
		return liveDarwin() >= 19 ? "Music" : "iTunes";
	return a > 0 && a < MON_KA_COUNT ? kActName[a] : "";
}
enum { KEY_OTHER_PICK = 1000 };                    /* the "Other..." item: opens the chooser */
static int keyAct(int i) {
	char k[16];
	snprintf(k, sizeof(k), "KeyAct%d", kKeyId[i]);
	int a = mon_pref_get_int(k, 0, MON_KA_COUNT - 1, 0);
	return a ? a : kKeyDef[i];
}
/* the app or file picked for key i (KeyApp<id>): its path and the name Finder shows; 0 = none */
static int keyPicked(int i, char *path, int np, char *name, int nn) {
	char k[16];
	snprintf(k, sizeof(k), "KeyApp%d", kKeyId[i]);
	if (mon_pref_get_str(k, path, np) != 0)
		return 0;
	CFStringRef p = CFStringCreateWithCString(0, path, kCFStringEncodingUTF8);
	id d = p ? m1(m0(C("NSFileManager"), "defaultManager"), "displayNameAtPath:", (id)p) : 0;
	if (p) CFRelease(p);
	const char *u = d ? ((const char *(*)(id, SEL))objc_msgSend)(d, S("UTF8String")) : 0;
	const char *slash = strrchr(path, '/');
	snprintf(name, nn, "%s", u && u[0] ? u : slash ? slash + 1 : path);
	return 1;
}
/* what key i does, in words ("Calculator" for a picked app) */
static void keyActTitle(int i, char *out, int n) {
	char path[1024], nm[160];
	int a = keyAct(i);
	if (a == MON_KA_OTHER && keyPicked(i, path, sizeof(path), nm, sizeof(nm)))
		snprintf(out, n, "Opens %s", nm);
	else
		snprintf(out, n, "%s", actName(a));
}
/* which actions this system can do: no Dashboard after 10.14, Mission Control from 10.7, the AirPods to 10.14, the
   radios, lights and fan with SMC5920G only */
static int keyActAvail(int a) {
	const MonSysInfo *si = gPreview ? &gSysLive : &gSys;   /* 26 Nov: Settings are this machine's, also in a preview */
	int d = liveDarwin(), smc = si->smc_loaded || si->smc[0];
	switch (a) {
	case MON_KA_DASHBOARD: return d <= 18;
	case MON_KA_MISSION: return d >= 11;
	case MON_KA_PODS_NOISE: case MON_KA_PODS_LINK: return d <= 18;
	case MON_KA_WIFI: case MON_KA_BT: case MON_KA_FAN_BOOST: return smc;
	case MON_KA_LIGHTS: return smc || !na(gR.kbd_leds);
	default: return 1;
	}
}
static void popupAdd(id p, const char *title, long tag) {
	id menu = m0(p, "menu");
	char wb[256];
	CFStringRef t = CFStringCreateWithCString(0, mon_wifi_text(title, wb, sizeof(wb), paneDarwin()), kCFStringEncodingUTF8);
	CFStringRef e = CFStringCreateWithCString(0, "", kCFStringEncodingUTF8);
	if (t && e) {
		/* addItemWithTitle: on the pop-up would drop a second item with the same title; the menu keeps both */
		id it = ((id (*)(id, SEL, id, SEL, id))objc_msgSend)(m0(C("NSMenuItem"), "alloc"),
			S("initWithTitle:action:keyEquivalent:"), (id)t, (SEL)0, (id)e);
		mLong(it, "setTag:", tag);
		m1(menu, "addItem:", it);
		m0(it, "release");
	}
	if (t) CFRelease(t);
	if (e) CFRelease(e);
}
static void popupSep(id p) { m1(m0(p, "menu"), "addItem:", m0(C("NSMenuItem"), "separatorItem")); }
/* key i's pop-up: the actions in MON_KA_ORDER that work here, then the picked app (with its icon), "Other...", "Nothing" */
static void keyMenu(int i) {
	id p = gSKey[i];
	if (!p)
		return;
	static const int order[] = MON_KA_ORDER;
	int cur = keyAct(i);
	m0(p, "removeAllItems");
	for (unsigned j = 0; j < sizeof(order) / sizeof(order[0]); j++) {
		int a = order[j];
		if (a == MON_KA_OTHER || a == MON_KA_NONE || (!keyActAvail(a) && a != cur))
			continue;
		popupAdd(p, actName(a), a);
	}
	popupSep(p);
	char path[1024], nm[160];
	if (keyPicked(i, path, sizeof(path), nm, sizeof(nm))) {
		popupAdd(p, nm, MON_KA_OTHER);
		CFStringRef ps = CFStringCreateWithCString(0, path, kCFStringEncodingUTF8);
		id icon = ps ? m1(m0(C("NSWorkspace"), "sharedWorkspace"), "iconForFile:", (id)ps) : 0;
		if (ps) CFRelease(ps);
		if (icon) {
			((void (*)(id, SEL, NSSize))objc_msgSend)(icon, S("setSize:"), (NSSize){16, 16});
			m1(m0(p, "lastItem"), "setImage:", icon);
		}
	}
	popupAdd(p, "Other\xE2\x80\xA6", KEY_OTHER_PICK);
	popupSep(p);
	popupAdd(p, kActName[MON_KA_NONE], MON_KA_NONE);
	if (!((BOOL (*)(id, SEL, long))objc_msgSend)(p, S("selectItemWithTag:"), (long)cur))
		mLong(p, "selectItemAtIndex:", 0);
}
/* ---- Menu bar readings (on request; build/menu-readings/CONTRACT.md):
   the sheet's "Menu Bar" page. The keys live in org.acer5920g.monitor; the menu bar app draws them and reloads on the
   pane's org.acer5920g.monitor.prefs post (mon_pref_hook). Every change writes a value; no key is ever removed. ---- */
#define RD_N 11                                    /* istat9: + weather (text only, off until ticked) */
#define SHEET_TOP 92                               /* the pages start under the page switch */
#define SHEET_PAGES 5                              /* Menu Bar, Display & Keys, Keep Awake, Patches (ui7k: 10.9 and 10.14+ only), c29: Readings */
static const char *const kRdId[RD_N] = {"cpu_temp", "cpu_load", "cpu_clock", "gpu_temp", "fan", "battery", "power",
	"memory", "network", "disk", "weather"};
static const char *const kRdName[RD_N] = {"Processor temperature and load", "Processor load", "Processor speed",
	"Graphics temperature and load", "Fan speed", "Battery charge and power", "Battery power", "Memory used", "Network", "Disk activity",
	"Weather"};
static const char *const kRdStyle[7] = {"Value", "Value and Bar", "Graph", "Graph and Value", "Bar Only", "Battery Icon",
	"Ring and Value"};
static const char *const kRdLabel[4] = {"None", "Above", "Before", "Icon"};
/* Appearance (contract: look keys and the 23:27 style choices): key, default, item count, label, items, tool tip */
#define RD_LOOK 9
static const struct { const char *key; int def, n; const char *name, *item[3], *tip; } kRdLook[RD_LOOK] = {
	{"MenuColor", 0, 2, "Colour", {"Monochrome", "By Level"}, "Monochrome follows the menu bar\xE2\x80\x99s own colour, Dark Mode too. "
		"By Level: green, amber from 70 % of the range, red from 90 %."},
	{"MenuTempUnit", 0, 2, "Temperature", {"Celsius", "Fahrenheit"}, "The unit for the temperatures."},
	{"MenuGraphWidth", 0, 3, "Graph width", {"Narrow", "Normal", "Wide"}, "How wide each graph and bar is."},
	{"MenuGraphStyle", 0, 3, "Graphs", {"Filled", "Line", "Columns"}, "How a graph draws the recent readings."},
	{"MenuBarStyle", 0, 3, "Bars", {"Rounded", "Pill", "Segments"}, "Rounded: a small upright bar. Pill: across. "
		"Segments: in steps."},
	{"MenuRingStyle", 0, 3, "Rings", {"Thick", "Pie", "Thin"}, "How a ring shows a percentage."},
	{"MenuIconStyle", 0, 2, "Icons", {"Outline", "Filled"}, "How the readings\xE2\x80\x99 icons are drawn, where Label is set to Icon."},   /* r1 */
	{"MenuPercentStyle", 0, 3, "Percent sign", {"Normal", "Small", "None"}, "61%, 61 with a small % sign, or just 61."},
	{0, 0, 0, 0, {0}, 0}};
static int gRdOrd[RD_N], gRdOn[RD_N], gRdRow[RD_N], gRdRows, gRdHave[RD_N], gRdHaveSet, gSheetPage;
static char gRdExtra[256];                         /* ids in MenuItems this pane does not know: written back as they were */
static id gRdBox[RD_N], gRdSty[RD_N], gRdLbl[RD_N], gRdNm[RD_N], gRdIc[RD_N];   /* c24: a row's box, look, label, name, icon */
#define RDD_ADD addMethod
#define RDD_DONE doneClass
#include "../common/rddrag.h"                    /* c24: the rows are dragged into order */
static id gRdShow, gRdSep, gRdLook[RD_LOOK], gRdCompact, gRdOffNote, gSheetPg[SHEET_PAGES], gSheetSeg;
static unsigned rdStyles(int i) {                  /* 0-4 every reading, 5 the battery, 6 the percentages */
	unsigned m = 0x1F;
	if (i >= 10)                                   /* istat9: the weather is text */
		return 1;
	if (i == 5)
		m |= 1u << 5;
	if (i == 0 || i == 3 || i == 4 || i == 5 || i == 7)      /* menumerge1: 0 is the temperature and the load */
		m |= 1u << 6;
	return m;
}
/* what this laptop has (its readings and caps, fixed for the session: the rows are built once) */
static int rdHave(int i) {
	if (!gRdHaveSet) {
		const MonSysInfo *si = gPreview ? &gSysLive : &gSys;   /* Settings are this machine's, also in a preview */
		int bat = (mon_caps(si) & MON_CAP_BATTERY) || gR.bat_present == 1;
		gRdHave[0] = 1;                            /* menumerge1: with the load (host statistics) */
		gRdHave[1] = 0;                            /* shown with 0 */
		gRdHave[2] = !na(gR.cpu_mhz[0]);
		gRdHave[3] = !na(gR.gpu_t) || !na(gR.ec_gpu_t);
		gRdHave[4] = !na(gR.fan_rpm);
		gRdHave[5] = bat;
		gRdHave[6] = 0;                            /* menumerge1: shown with 5 */
		gRdHave[7] = gRdHave[8] = gRdHave[9] = 1;  /* memory, network, disk: no driver needed */
		gRdHave[10] = 1;             /* istat9 */
		gRdHaveSet = 1;
	}
	return gRdHave[i];
}
static int prefBool(const char *key, int def) {    /* ShowReadings / MenuCompact are booleans (a number is read too) */
	CFStringRef k = CFStringCreateWithCString(0, key, kCFStringEncodingUTF8);
	CFStringRef app = CFStringCreateWithCString(0, "org.acer5920g.monitor", kCFStringEncodingUTF8);
	if (app)
		mon_pref_sync_once(app);
	CFTypeRef v = (k && app) ? CFPreferencesCopyAppValue(k, app) : 0;
	int x = def, n = 0;
	if (v && CFGetTypeID(v) == CFBooleanGetTypeID())
		x = CFBooleanGetValue((CFBooleanRef)v) ? 1 : 0;
	else if (v && CFGetTypeID(v) == CFNumberGetTypeID() && CFNumberGetValue((CFNumberRef)v, kCFNumberSInt32Type, &n))
		x = n != 0;
	if (v) CFRelease(v);
	if (k) CFRelease(k);
	if (app) CFRelease(app);
	return x;
}
static void prefSetBool(const char *key, int on) {
	CFStringRef k = CFStringCreateWithCString(0, key, kCFStringEncodingUTF8);
	CFStringRef app = CFStringCreateWithCString(0, "org.acer5920g.monitor", kCFStringEncodingUTF8);
	if (k && app) {
		CFPreferencesSetAppValue(k, on ? (CFTypeRef)kCFBooleanTrue : (CFTypeRef)kCFBooleanFalse, app);
		CFPreferencesAppSynchronize(app);
	}
	if (k) CFRelease(k);
	if (app) CFRelease(app);
	mon_pref_written();                            /* the post to the menu bar app */
}
static void rdKey(char *b, size_t n, const char *what, int i) { snprintf(b, n, "Menu%s_%s", what, kRdId[i]); }
static void rdRowsMap(void) {                      /* the rows: the readings this laptop has, in order */
	gRdRows = 0;
	for (int k = 0; k < RD_N; k++)
		if (rdHave(gRdOrd[k]))
			gRdRow[gRdRows++] = gRdOrd[k];
}
static void rdSaveItems(void);
static void rdTakeLook(int from, int to) {         /* menumerge1: Style and Label of a reading that is now part of another */
	static const char *const w[2] = {"Style", "Label"};
	char k[40];
	for (int j = 0; j < 2; j++) {
		rdKey(k, sizeof(k), w[j], from);
		int v = mon_pref_get_int(k, 0, j ? 3 : 6, j ? 3 : 2);
		rdKey(k, sizeof(k), w[j], to);
		mon_pref_set_int(k, v);
	}
}
static void rdLoad(void) {                         /* MenuItems: the shown readings in order; the rest follow in the standard order */
	char s[256], *p = s;
	int used[RD_N] = {0}, n = 0, moved = 0;
	size_t xo = 0;
	gRdExtra[0] = 0;
	if (mon_pref_get_str("MenuItems", s, sizeof(s)) != 0 || !s[0] || !strcmp(s, "clock"))   /* as the app reads it (noclock1) */
		snprintf(s, sizeof(s), "cpu_temp,fan");
	while (*p) {
		while (*p == ',' || *p == ' ')
			p++;
		char *e = p;
		while (*e && *e != ',')
			e++;
		size_t l = (size_t)(e - p);
		while (l && p[l - 1] == ' ')
			l--;
		int hit = 0;
		for (int i = 0; i < RD_N && l; i++)
			if (strlen(kRdId[i]) == l && !strncmp(kRdId[i], p, l)) {
				int h = i == 1 ? 0 : i == 6 ? 5 : i;   /* menumerge1: the load is shown with the temperature, the power with the charge */
				if (h != i) moved = 1;
				if (!used[h]) {
					gRdOrd[n++] = h;
					if (h != i) rdTakeLook(i, h);      /* the first one's look stays, as the app shows it */
				}
				used[h] = hit = 1;
				break;
			}
		if (!hit && l && !(l == 4 && !strncmp(p, "none", 4)) && !(l == 5 && !strncmp(p, "clock", 5)) && xo + l + 2 < sizeof(gRdExtra))   /* "none": the app's mark for no readings */
			xo += (size_t)snprintf(gRdExtra + xo, sizeof(gRdExtra) - xo, ",%.*s", (int)l, p);
		p = e;
	}
	for (int i = 0; i < RD_N; i++) {
		gRdOn[i] = used[i];
		if (!used[i])
			gRdOrd[n++] = i;
	}
	rdRowsMap();
	if (moved)
		rdSaveItems();
}
static void rdSaveItems(void) {
	char s[256];
	size_t o = 0;
	s[0] = 0;
	for (int k = 0; k < RD_N; k++)
		if (gRdOn[gRdOrd[k]] && o + 16 < sizeof(s))
			o += (size_t)snprintf(s + o, sizeof(s) - o, "%s%s", o ? "," : "", kRdId[gRdOrd[k]]);
	if (gRdExtra[0] && o + strlen(gRdExtra) < sizeof(s))
		snprintf(s + o, sizeof(s) - o, "%s", o ? gRdExtra : gRdExtra + 1);
	if (s[0])                                      /* never "" (that would remove the key) */
		mon_pref_set_str("MenuItems", s);
}
static void rdDeps(void);                         /* shots7f P44 */
static void rdRowOff(int r) {                      /* r1 (pane-new#14): a reading that is off shows no style or label */
	BOOL off = !gRdOn[gRdRow[r]];
	mBool(gRdSty[r], "setHidden:", off);           /* sel-ok: NSPopUpButton is a view: NSView setHidden: is 10.3 */
	mBool(gRdLbl[r], "setHidden:", off);
}
static int rdShown(void) {
	int on = 0;
	for (int r = 0; r < gRdRows; r++)
		on += gRdOn[gRdRow[r]];
	return on;
}
static void rdEnable(void) {                       /* the last reading shown keeps its box: Show readings hides them all */
	int on = rdShown();
	for (int r = 0; r < gRdRows; r++)
		mBool(gRdBox[r], "setEnabled:", !(on <= 1 && gRdOn[gRdRow[r]]));
}
static id rdIcon(int i) {                          /* the menu bar app's own icon for the reading */
	static const int k[RD_N] = {MON_ICON_CPU, MON_ICON_CPU, PI_GAUGE, MON_ICON_GPU, MON_ICON_FAN, MON_ICON_BATTERY,
		MON_ICON_POWER, MON_ICON_MEMORY, MON_ICON_NET, MON_ICON_DISK, MON_ICON_SUN};
	id img = paneIcon(k[i], 14.0, 0.34);
	if (img && modern())
		mBool(img, "setTemplate:", 1);
	return img;
}
static void rdFill(void) {
	char k[40];
	for (int r = 0; r < gRdRows; r++) {
		int i = gRdRow[r];
		setStr(gRdBox[r], "setToolTip:", i == 10 ?   /* istat9 */
			"Show the weather outside. It asks Open-Meteo.com every half hour, by your time zone\xE2\x80\x99s city." : "Show this reading in the menu bar.");
		setStr(gRdNm[r], "setStringValue:", kRdName[i]);   /* 7d: the name is the row's label; the box is a table cell */
		id ic = rdIcon(i);
		m1(gRdIc[r], "setImage:", ic);             /* sel-ok: an NSImageView (10.0) */
		if (ic)
			m0(ic, "release");
		if (responds(gRdBox[r], "setAccessibilityLabel:"))
			setStr(gRdBox[r], "setAccessibilityLabel:", kRdName[i]);
		mLong(gRdBox[r], "setState:", gRdOn[i]);
		unsigned m = rdStyles(i);
		rdKey(k, sizeof(k), "Style", i);
		int st = mon_pref_get_int(k, 0, 6, 2);     /* graphdef: Graph and Icon unless chosen, as the menu app */
		if (!(m & (1u << st)))
			st = 0;                                /* unknown values are Value */
		m0(gRdSty[r], "removeAllItems");
		for (int t = 0; t < 7; t++)
			if (m & (1u << t))
				popupAdd(gRdSty[r], kRdStyle[t], t);
		((BOOL (*)(id, SEL, long))objc_msgSend)(gRdSty[r], S("selectItemWithTag:"), (long)st);
		rdKey(k, sizeof(k), "Label", i);
		mLong(gRdLbl[r], "selectItemAtIndex:", mon_pref_get_int(k, 0, 3, 3));
	}
	rdDeps();
}
/* shots7f P44: with Show readings off, everything it governs is dimmed (as System Settings does) */
static void rdDeps(void) {
	int on = gRdShow && mGetLong(gRdShow, "state") != 0;
	mBool(gRdSep, "setEnabled:", on);
	mBool(gRdCompact, "setEnabled:", on);
	if (gRdOffNote)
		mBool(gRdOffNote, "setHidden:", on);       /* c29: says why the table is dimmed; sel-ok: a label, NSView setHidden: is 10.3 */
	for (int k = 0; k < RD_LOOK; k++)
		if (gRdLook[k])
			mBool(gRdLook[k], "setEnabled:", on);
	for (int r = 0; r < gRdRows; r++) {
		mBool(gRdSty[r], "setEnabled:", on);
		mBool(gRdLbl[r], "setEnabled:", on);
		mBool(gRdBox[r], "setEnabled:", on);
		m1(gRdNm[r], "setTextColor:", !on ? m0(C("NSColor"), "disabledControlTextColor") : gRdOn[gRdRow[r]] ? uiTextColor() : uiSecondaryColor());
		rdRowOff(r);
	}
	if (on)
		rdEnable();
	rddState(rdShown(), on);
}
static void rdSync(void) {                         /* on opening the sheet (not on every refresh: an open pop-up keeps its items) */
	if (!gRdRows)
		return;
	rdLoad();
	rdFill();
	mLong(gRdShow, "setState:", prefBool("ShowReadings", 1));
	for (int k = 0; kRdLook[k].key; k++)
		mLong(gRdLook[k], "selectItemAtIndex:", mon_pref_get_int(kRdLook[k].key, 0, kRdLook[k].n - 1, kRdLook[k].def));
	mLong(gRdCompact, "setState:", prefBool("MenuCompact", 0));
	mLong(gRdSep, "setState:", prefBool("MenuSeparateItems", 1));
	rdDeps();                                      /* shots7f P44 */
}
static void rdSepT(id self, SEL _cmd, id sender) { prefSetBool("MenuSeparateItems", mGetLong(sender, "state") != 0); }
/* contract 23:33: the menu bar app's "Menu Bar Readings..." writes PaneOpen = "menubar" and opens the pane; the pane opens
   the sheet at its Menu Bar page once and writes "" (a value, not a removal). One deferred call, no timer. */
static void paneOpenCheck(id self) {
	char s[32];
	if (mon_pref_get_str("PaneOpen", s, sizeof(s)) != 0 || strcmp(s, "menubar"))
		return;
	CFStringRef k = CFStringCreateWithCString(0, "PaneOpen", kCFStringEncodingUTF8);
	CFStringRef app = CFStringCreateWithCString(0, "org.acer5920g.monitor", kCFStringEncodingUTF8);
	CFStringRef e = CFStringCreateWithCString(0, "", kCFStringEncodingUTF8);
	if (k && app && e) {
		CFPreferencesSetAppValue(k, e, app);
		CFPreferencesAppSynchronize(app);
	}
	if (e) CFRelease(e);
	if (k) CFRelease(k);
	if (app) CFRelease(app);
	mon_pref_written();
	gSheetPage = 0;
	if (!gSheet || !((BOOL (*)(id, SEL))objc_msgSend)(gSheet, S("isVisible")))
		((void (*)(id, SEL, SEL, id, double))objc_msgSend)(self, S("performSelector:withObject:afterDelay:"), S("settingsOpen:"),
			(id)0, 0.0);
}
static void rdMaster(id self, SEL _cmd, id sender) { prefSetBool("ShowReadings", mGetLong(sender, "state") != 0); rdDeps(); }
static void rdCompactT(id self, SEL _cmd, id sender) { prefSetBool("MenuCompact", mGetLong(sender, "state") != 0); }
static void rdLookPick(id self, SEL _cmd, id sender) {
	long t = mGetLong(sender, "tag"), i = mGetLong(sender, "indexOfSelectedItem");
	if (t >= 0 && t < RD_LOOK - 1 && i >= 0 && i < kRdLook[t].n)
		mon_pref_set_int(kRdLook[t].key, (int)i);
}
/* c24: reading i in the menu bar (on) or not, in front of the reading `before` (-1: after the others). The shown ones come
   first, in the menu bar's order; the rest follow in the standard order, as rdLoad() reads them back. */
static void rdPut(int i, int on, int before) {
	int was[RD_N], old[RD_N], ord[RD_N], n = 0;
	for (int k = 0; k < RD_N; k++)
		was[k] = -1;
	for (int r = 0; r < gRdRows; r++)
		was[gRdRow[r]] = r;
	gRdOn[i] = on;
	for (int k = 0; k < RD_N; k++) {
		int o = gRdOrd[k];
		if (on && o == before)
			ord[n++] = i;
		if (o != i && gRdOn[o])
			ord[n++] = o;
	}
	if (on && before < 0)
		ord[n++] = i;
	for (int k = 0; k < RD_N; k++)
		if (!gRdOn[k])
			ord[n++] = k;
	if (n != RD_N)                                 /* can't be: `before` is one of the shown */
		return;
	memcpy(gRdOrd, ord, sizeof ord);
	rdRowsMap();
	rdFill();
	rdSaveItems();
	for (int r = 0; r < gRdRows; r++)
		old[r] = was[gRdRow[r]];
	rddSlide(old);
}
/* a row let go at another place: among the shown ones it takes that place (one that was off is turned on), below them it
   is turned off; the last one shown stays */
static void rdDrop(int from, int to) {
	int s = rdShown(), i, on;
	if (from < 0 || from >= gRdRows || to < 0 || to >= gRdRows)
		return;
	i = gRdRow[from];
	if (from < s)
		on = to < s || s == 1, s--;
	else
		on = to < s;
	int at = to < s ? to : s;                      /* its place among the other shown ones */
	int next = at + (from <= at);                  /* the row that stands there now, the held one left out */
	rdPut(i, on, on && at < s ? gRdRow[next] : -1);
}
static void rdShowT(id self, SEL _cmd, id sender) {
	long r = mGetLong(sender, "tag");
	if (r < 0 || r >= gRdRows)
		return;
	int i = gRdRow[r];
	rdPut(i, mGetLong(sender, "state") != 0, -1);
}
static void rdStyleT(id self, SEL _cmd, id sender) {
	long r = mGetLong(sender, "tag");
	id it = m0(sender, "selectedItem");
	if (r < 0 || r >= gRdRows || !it)
		return;
	char k[40];
	rdKey(k, sizeof(k), "Style", gRdRow[r]);
	mon_pref_set_int(k, (int)mGetLong(it, "tag"));
}
static void rdLabelT(id self, SEL _cmd, id sender) {
	long r = mGetLong(sender, "tag"), i = mGetLong(sender, "indexOfSelectedItem");
	if (r < 0 || r >= gRdRows || i < 0 || i > 3)
		return;
	char k[40];
	rdKey(k, sizeof(k), "Label", gRdRow[r]);
	mon_pref_set_int(k, (int)i);
}
static void rdUpT(id self, SEL _cmd, id sender) { long r = mGetLong(sender, "tag"); if (r > 0) rdDrop((int)r, (int)r - 1); }   /* the row's menu */
static void rdDownT(id self, SEL _cmd, id sender) { long r = mGetLong(sender, "tag"); if (r < rdShown() - 1) rdDrop((int)r, (int)r + 1); }
/* ---- Keep Awake (CONTRACT.md, Keep Awake; AwakeCupStyle 10 Dec): the sheet's third page. The pane writes the settings
   and AwakeCommand ("<minutes>/<stamp>" starts, "off/<stamp>" stops); the menu bar app does the keeping awake and writes
   AwakeActive / AwakeUntil, which this page reads on the pane's own refresh. The pane itself never keeps the laptop
   awake, and no timer is added. ---- */
static const char *const kAwLen[6] = {"Until Turned Off", "15 Minutes", "30 Minutes", "1 Hour", "2 Hours", "5 Hours"};
static const int kAwMin[6] = {0, 15, 30, 60, 120, 300};
static const char *const kAwBat[5] = {"Never", "At 10 %", "At 20 %", "At 30 %", "At 50 %"};
static const int kAwPct[5] = {0, 10, 20, 30, 50};
static const char *const kAwCupName[3] = {"Teacup", "Teacup From Above", "Mug"};
static id gAwSt, gAwLen, gAwGo, gAwDisp, gAwLid, gAwBat, gAwCup, gAwCupSt;   /* r1 (pane-new#13): gAwGo is the one on/off switch */
static unsigned gAwSeq;
static double gAwHold;                             /* the switch is the user's until then (the app answers through its preferences) */
static int awIdx(const int *v, int n, int x) {
	for (int i = 0; i < n; i++)
		if (v[i] == x)
			return i;
	return -1;
}
static void awSync(void) {                         /* each refresh while the sheet is up: the app's state only */
	if (!gAwSt)
		return;
	int run = appRunning(), on = run && mon_pref_get_int("AwakeActive", 0, 1, 0);
	int until = mon_pref_get_int("AwakeUntil", 0, 0x7fffffff, 0);
	char b[120];
	if (!run)
		snprintf(b, sizeof(b), "Needs the menu bar app, which is not running.");
	else if (!on)
		snprintf(b, sizeof(b), "Off: the system sleeps as usual.");
	else if (until > 0) {
		long m = (long)((until - CFAbsoluteTimeGetCurrent()) / 60.0 + 0.999);
		if (m < 1)
			m = 1;
		if (m < 60)
			snprintf(b, sizeof(b), "On: %ld minute%s left.", m, m == 1 ? "" : "s");
		else
			snprintf(b, sizeof(b), "On: %ld h %02ld min left.", m / 60, m % 60);
	} else
		snprintf(b, sizeof(b), "On until you stop it.");
	setStr(gAwSt, "setStringValue:", b);
	mBool(gAwGo, "setEnabled:", run);
	if (CFAbsoluteTimeGetCurrent() >= gAwHold)
		mLong(gAwGo, "setState:", on);
}
static void awLoad(void) {                         /* on opening the sheet: the settings (an open pop-up keeps its items) */
	if (!gAwSt)
		return;
	int i = awIdx(kAwMin, 6, mon_pref_get_int("AwakeDefaultMin", 0, 300, 0));
	mLong(gAwLen, "selectItemAtIndex:", i < 0 ? 0 : i);
	mLong(gAwDisp, "setState:", mon_pref_get_int("AwakeDisplay", 0, 1, 1));
	if (gAwLid)
		mLong(gAwLid, "setState:", mon_pref_get_int("AwakeLid", 0, 1, 0));
	if (gAwBat) {
		i = awIdx(kAwPct, 5, mon_pref_get_int("AwakeBatteryStop", 0, 50, 20));
		mLong(gAwBat, "selectItemAtIndex:", i < 0 ? 2 : i);
	}
	int cup = mon_pref_get_int("AwakeCup", 0, 1, 1);
	mLong(gAwCup, "setState:", cup);
	mLong(gAwCupSt, "selectItemAtIndex:", mon_pref_get_int("AwakeCupStyle", 0, 2, 0));
	mBool(gAwCupSt, "setEnabled:", cup);
	awSync();
}
static void awCmd(const char *what) {              /* the app acts once on each new stamp */
	char c[64];
	snprintf(c, sizeof(c), "%s/%.0f.%u", what, CFAbsoluteTimeGetCurrent(), ++gAwSeq);
	mon_pref_set_str("AwakeCommand", c);           /* never "": the key is not removed */
}
static void awGoT(id self, SEL _cmd, id sender) {   /* r1 (pane-new#13): the switch: on starts, off stops */
	char m[16];
	snprintf(m, sizeof(m), "%d", mon_pref_get_int("AwakeDefaultMin", 0, 300, 0));
	awCmd(sender && sender == gAwGo && !mGetLong(sender, "state") ? "off" : m);
	gAwHold = CFAbsoluteTimeGetCurrent() + 3.0;
}
static void awStopT(id self, SEL _cmd, id sender) { awCmd("off"); }
static void awLenT(id self, SEL _cmd, id sender) {
	long i = mGetLong(sender, "indexOfSelectedItem");
	if (i >= 0 && i < 6)
		mon_pref_set_int("AwakeDefaultMin", kAwMin[i]);
}
static void awOptT(id self, SEL _cmd, id sender) { /* tag 0 the display, 1 the lid, 2 the cup */
	static const char *const k[3] = {"AwakeDisplay", "AwakeLid", "AwakeCup"};
	long t = mGetLong(sender, "tag");
	if (t < 0 || t > 2)
		return;
	int on = mGetLong(sender, "state") != 0;
	mon_pref_set_int(k[t], on);
	if (t == 2)
		mBool(gAwCupSt, "setEnabled:", on);
}
static void awBatT(id self, SEL _cmd, id sender) {
	long i = mGetLong(sender, "indexOfSelectedItem");
	if (i >= 0 && i < 5)
		mon_pref_set_int("AwakeBatteryStop", kAwPct[i]);
}
static void awCupT(id self, SEL _cmd, id sender) {
	long i = mGetLong(sender, "indexOfSelectedItem");
	if (i >= 0 && i < 3)
		mon_pref_set_int("AwakeCupStyle", (int)i);
}
static CGFloat awPage(id v, CGFloat y0) {          /* returns the page's height */
	int maj, min;
	osVer(&maj, &min);
	CGFloat y = section(v, COL_L, y0, "Keep Awake", PI_CLOCK);
	gAwSt = keep(label(v, R(COL_L - 2, y + 2, COL_W + 4, 16), "", 11.0, 0, uiSecondaryColor(), 0));
	y += 26;
	gAwLen = popupRow(v, COL_L, y, "Length", (const char **)kAwLen, 6, "awLen:", 0);
	setStr(gAwLen, "setToolTip:", "How long the system is kept awake. The menu bar app\xE2\x80\x99s Keep Awake menu has the "
		"same lengths.");
	y += 30;
	gAwGo = check(v, R(COL_L - 2, y, COL_W, 18), "Keep Awake", "awGo:", 0);   /* r1 (pane-new#13): one switch, not Start and Stop */
	setStr(gAwGo, "setToolTip:", "Keeps the system awake for the length chosen above. Turn off to let it sleep as usual.");
	gAwHold = 0;
	y += 22;
	gAwDisp = check(v, R(COL_L - 2, y, COL_W, 18), "Keep the display on too", "awOpt:", 0);
	setStr(gAwDisp, "setToolTip:", "Also keeps the display from sleeping while Keep Awake is on.");   /* r1 */
	y += 22;
	if (maj > 10 || (maj == 10 && min >= 5)) {     /* the closed-lid setting needs 10.5 or later (as the app checks) */
		gAwLid = check(v, R(COL_L - 2, y, COL_W, 18), "Stay awake with the lid closed", "awOpt:", 1);
		setStr(gAwLid, "setToolTip:", "With the lid closed it stops by itself if the processor reaches 95" DEG ".");
		y += 22;
	}
	if (rdHave(5)) {                               /* a battery */
		y += 4;
		gAwBat = popupRow(v, COL_L, y, "Stop on battery", (const char **)kAwBat, 5, "awBat:", 0);
		setStr(gAwBat, "setToolTip:", "On battery, Keep Awake stops when the charge falls to this level.");
		y += 26;
	}
	y += 4;
	endCard(v, y);
	id lcard = gCardN ? gCards[gCardN - 1] : 0;    /* shots7f P30: both cards end at the taller one's end */
	CGFloat yl = y;
	y = section(v, COL_R, y0, "In the menu bar", PI_MENUBAR);
	gAwCup = check(v, R(COL_R - 2, y, COL_W, 18), "Show a cup while it is on", "awOpt:", 2);
	setStr(gAwCup, "setToolTip:", "A small cup next to the menu bar icon while Keep Awake is on, also with the "
		"readings hidden.");
	y += 26;
	gAwCupSt = popupRow(v, COL_R, y, "Cup", (const char **)kAwCupName, 3, "awCup:", 0);
	setStr(gAwCupSt, "setToolTip:", "Picks which cup shows in the menu bar.");   /* r1 */
	y += 32;
	wrapped(v, R(COL_R - 2, y, COL_W + 4, 42), "Keep Awake stops when the menu bar app quits.");   /* shots7f P30; r1: one line */
	y += 46;
	if (yl > y)
		y = yl;
	endCard(v, y);
	if (lcard && gCardN && gCards[gCardN - 1] != lcard)
		((void (*)(id, SEL, NSSize))objc_msgSend)(lcard, S("setFrameSize:"), uiFrame(gCards[gCardN - 1]).size);
	awLoad();
	return (y > yl ? y : yl) + 8;
}
/* the page switch: 0 Menu Bar, 1 Display & Keys (a real Mac: On-Screen Display), 2 Keep Awake */
static CGFloat gSheetH[SHEET_PAGES], gSheetW;
static id gSheetDone, gSheetV, gSheetOuter[SHEET_PAGES];   /* shots7f P44: a page's scroll view, where it has one */
static const int kSheetSeg[SHEET_PAGES] = {0, 4, 1, 2, 3};   /* c29: the pages in the order of the switch; Patches last, it may be missing */
static void sheetShow(int k) {                     /* the sheet takes the page's own height (Done and the note move with it) */
	if (k < 0 || k >= SHEET_PAGES || (gSheetSeg && !gSheetPg[k]))   /* ui7k: no Patches page on this macOS */
		k = 0;
	gSheetPage = k;
	for (int i = 0; i < SHEET_PAGES; i++)
		if (gSheetPg[i])
			mBool(gSheetOuter[i] ? gSheetOuter[i] : gSheetPg[i], "setHidden:", i != k);   /* sel-ok: a flipped NSView or its NSScrollView: NSView setHidden: is 10.3 */
	for (int i = 0; gSheetSeg && i < SHEET_PAGES; i++)
		if (kSheetSeg[i] == k)
			mLong(gSheetSeg, "setSelectedSegment:", i);
	if (!gSheet || !gSheetDone || !gSheetV || gSheetH[k] <= 0)
		return;
	CGFloat yb = SHEET_TOP + gSheetH[k] + 8, H = yb + 42;
	NSRect r = uiFrame(gSheetDone);
	r.origin.y = yb;
	mRect(gSheetDone, "setFrame:", r);
	r = uiFrame(gSApp);
	r.origin.y = yb + 5;
	mRect(gSApp, "setFrame:", r);
	if (gUi7iStart) {                              /* ui7i B7 */
		NSRect q = uiFrame(gUi7iStart);
		q.origin.y = yb;
		mRect(gUi7iStart, "setFrame:", q);
	}
	{   /* the window's top edge stays where it is (an open sheet stays on its title bar; setContentSize: moves the top) */
		NSRect f = uiFrame(gSheet), c = uiFrame(gSheetV);
		CGFloat dh = H - c.size.height;
		f.origin.y -= dh;
		f.size.height += dh;
		f.size.width += gSheetW - c.size.width;
		((void (*)(id, SEL, NSRect, BOOL, BOOL))objc_msgSend)(gSheet, S("setFrame:display:animate:"), f, (BOOL)1, (BOOL)0);   /* r1 (pane-new#12): in one step */
	}
	((void (*)(id, SEL, NSSize))objc_msgSend)(gSheetV, S("setFrameSize:"), (NSSize){gSheetW, H});
}
static void sheetSeg(id self, SEL _cmd, id sender) {
	long k = mGetLong(sender, "selectedSegment");
	k = k >= 0 && k < SHEET_PAGES ? kSheetSeg[k] : -1;
	if (k >= 0 && gSheetPg[k])
		sheetShow((int)k);
	if (k == 3 && gSheetPg[3])                     /* ui7k: Patches reads the engine each time it shows */
		lpTabSeen(0, gSheetPg[3]);
}
static id sheetPages(id v, CGFloat W) {            /* the switch and both pages in v; returns page 0 */
	const char *nm[SHEET_PAGES] = {"Menu Bar", "Readings", cap(MON_CAP_HACK) ? "Display & Keys" : "On-Screen Display", "Keep Awake", "Patches"};
	int np = lpWanted() ? SHEET_PAGES : SHEET_PAGES - 1;   /* ui7k: Patches only where the pane had that tab */
	CGFloat sw = np > 4 ? 114 : 132;
	id seg = mRect(m0(C("NSSegmentedControl"), "alloc"), "initWithFrame:", R(segX(sw, np), 58, segW(sw, np), 24));
	mLong(seg, "setSegmentCount:", np);
	mLong(m0(seg, "cell"), "setControlSize:", 1);
	m1(seg, "setFont:", uiFont(UI_SMALL));
	for (int i = 0; i < np; i++) {
		CFStringRef t = CFStringCreateWithCString(0, nm[i], kCFStringEncodingUTF8);
		((void (*)(id, SEL, id, long))objc_msgSend)(seg, S("setLabel:forSegment:"), (id)t, (long)i);
		((void (*)(id, SEL, CGFloat, long))objc_msgSend)(seg, S("setWidth:forSegment:"), sw - SEG_IN, (long)i);
		if (t) CFRelease(t);
	}
	m1(seg, "setTarget:", gSelf);
	mSel(seg, "setAction:", S("sheetSeg:"));
	setStr(seg, "setToolTip:", "Switches between the pages of Settings.");   /* r1 */
	m1(v, "addSubview:", seg);
	gSheetSeg = keep(seg);
	m0(seg, "release");
	for (int i = 0; i < np; i++) {
		id p = flipView(R(0, SHEET_TOP, W, 400));
		m1(v, "addSubview:", p);
		gSheetPg[kSheetSeg[i]] = keep(p);
		m0(p, "release");
	}
	return gSheetPg[0];
}
/* the rest of the Menu Bar page, under the icon pop-up at y (still in the "Menu bar" card); returns the page's height.
   7d (on request): three full-width cards on the
   pane's grid, so the sheet fits 1280 x 800 with a large Dock. "Menu bar": the icon and the three switches in two
   columns. "Appearance": the eight look pop-ups in three columns. "Readings", on its own page: a table on 32 pt rows of small
   (11 pt) controls: a table-cell check box and the name, the Style and Label pop-ups sized to their items, one small
   up / down control (the ends greyed); the column titles sit on the card's title line. */
#define RD_ROW 32                                  /* c29: was 24, too tight to drag */
#define RD_IN ((RD_ROW - 24) / 2)                  /* keeps a row's controls in its middle */
static CGFloat rdPage(id v, CGFloat y, CGFloat y0, CGFloat W) {
	static const int kCol[3][3] = {{0, 1, 7}, {2, 3, 4}, {5, 6, -1}};   /* kRdLook by column: general; graphs, bars; rings, icons */
	y = y0 + 27;                                   /* row 1: the Icon pop-up (left) and the master switch (right) */
	gRdShow = check(v, R(COL_R - 2, y + 3, COL_W, 18), "Show readings in the menu bar", "rdMaster:", 0);
	setStr(gRdShow, "setToolTip:", "Shows the readings ticked below beside the menu bar icon.");   /* r1 */
	y += 26;
	gRdSep = check(v, R(COL_L - 2, y + 2, COL_W, 18), "Each reading as its own item", "rdSep:", 0);   /* contract 23:36 */
	setStr(gRdSep, "setToolTip:", "Each reading gets its own place in the menu bar and its own menu, with a graph and "
		"details. Off: all the readings in one item.");
	gRdCompact = check(v, R(COL_R - 2, y + 2, COL_W, 18), "Compact spacing", "rdCompact:", 0);
	setStr(gRdCompact, "setToolTip:", "Less space between the readings.");
	y += 24;
	gCardW = W - 2 * COL_L;
	endCard(v, y);
	y = section(v, COL_L, y + 10, "Appearance", PI_SLIDERS);
	gCardW = W - 2 * COL_L;
	{   /* each column as wide as its widest label and pop-up; what is left widens the pop-ups (16 pt between columns) */
		id lb[3][3];
		CGFloat lw[3] = {0, 0, 0}, pw[3] = {0, 0, 0}, tot = 2 * 16, x = COL_L - 2;
		for (int c = 0; c < 3; c++)
			for (int j = 0; j < 3; j++) {
				int k = kCol[c][j];
				lb[c][j] = 0;
				if (k < 0)
					continue;
				lb[c][j] = label(v, R(x, y + j * 24 + 3, 20, 17), kRdLook[k].name, 12.0, 0, uiTextColor(), 0);
				CGFloat w = uiFit(lb[c][j]);
				if (w > lw[c])
					lw[c] = w;
				gRdLook[k] = popup(v, R(x, y + j * 24, 10, 22), (const char **)kRdLook[k].item, kRdLook[k].n, "rdLook:", k);
				setStr(gRdLook[k], "setToolTip:", kRdLook[k].tip);
				w = uiFrame(gRdLook[k]).size.width;
				if (w > pw[c])
					pw[c] = w;
			}
		for (int c = 0; c < 3; c++)
			tot += lw[c] + 6 + pw[c];
		CGFloat extra = (gCardW + 4 - tot) / 3;
		if (extra < 0)
			extra = 0;
		for (int c = 0; c < 3; c++) {
			for (int j = 0; j < 3; j++) {
				int k = kCol[c][j];
				if (k < 0)
					continue;
				NSRect f = uiFrame(lb[c][j]);
				f.origin.x = x;
				f.size.width = lw[c];
				mRect(lb[c][j], "setFrame:", f);
				mRect(gRdLook[k], "setFrame:", R(x + lw[c] + 6, y + j * 24, pw[c] + extra, 22));
			}
			x += lw[c] + 6 + pw[c] + extra + 16;
		}
	}
	y += 3 * 24;
	endCard(v, y);
	CGFloat hp = y + 8, yh = y0;
	v = gSheetPg[4];                               /* c29: the readings have their own page */
	y = section(v, COL_L, yh, "Readings", PI_GAUGE);
	gCardW = W - 2 * COL_L;
	rdLoad();
	CGFloat rx = COL_L - 6, rw = gCardW + 12, lx = 0, sx = 0;   /* a row runs from edge to edge of the card */
	rddBegin(gRdRows, rdShown(), 1, rdDrop, gSelf, S("rdUp:"), S("rdDown:"));
	for (int r = 0; r < gRdRows; r++) {
		id w = rddRow(v, r, R(rx, y + r * RD_ROW, rw, RD_ROW));
		setStr(w, "setToolTip:", "Drag to change the order in the menu bar.");
		gRdLbl[r] = popup(w, R(rw - RDD_GRIP - 4 - 10, 1 + RD_IN, 10, 22), (const char **)kRdLabel, 4, "rdLabel:", r);   /* right edge kept */
		lx = uiFrame(gRdLbl[r]).origin.x;
		setStr(gRdLbl[r], "setToolTip:", "The reading\xE2\x80\x99s name: none, small above the value, before it, or the reading\xE2\x80\x99s icon.");
		gRdSty[r] = popup(w, R(lx - 6 - 10, 1 + RD_IN, 10, 22), (const char **)kRdStyle, 7, "rdStyle:", r);
		sx = uiFrame(gRdSty[r]).origin.x;
		setStr(gRdSty[r], "setToolTip:", "How this reading looks: a value, a bar, a graph, a ring or a battery shape.");   /* r1 */
		gRdBox[r] = check(w, R(4, 3 + RD_IN, 18, 18), "", "rdShow:", r);   /* a table cell: a check box on every OS */
		setStr(gRdBox[r], "setToolTip:", "Show this reading in the menu bar.");
		uiAvailForget(gRdBox[r]);                  /* r1 (pane-old#4): a table's cells are dimmed, never hidden: the one reading */
		uiAvailForget(gRdLbl[r]);                  /* that is on keeps its (dimmed) box, and with Show readings off the whole */
		uiAvailForget(gRdSty[r]);                  /* table is dimmed, as rdDeps() means it */
		pictureTint(w, R(28, 5 + RD_IN, 14, 14), rdIcon(gRdRow[r]));
		id sv = m0(w, "subviews");
		gRdIc[r] = keep(((id (*)(id, SEL, unsigned long))objc_msgSend)(sv, S("objectAtIndex:"), (unsigned long)mGetLong(sv, "count") - 1));
		gRdNm[r] = keep(label(w, R(47, 5 + RD_IN, 120, 15), kRdName[gRdRow[r]], 11.0, 0, uiTextColor(), 0));
		rddCtl(r, gRdBox[r]);
		rddCtl(r, gRdSty[r]);
		rddCtl(r, gRdLbl[r]);
	}
	for (int r = 0; r < gRdRows; r++) {            /* the names run to the Style column (they change places on a move) */
		NSRect f = uiFrame(gRdNm[r]);
		f.size.width = sx - 8 - 47;
		mRect(gRdNm[r], "setFrame:", f);
	}
	label(v, R(rx + sx + 8, yh + 3, 60, 13), "Style", 10.0, 0, uiSecondaryColor(), 0);   /* on the title line */
	label(v, R(rx + lx + 8, yh + 3, 50, 13), "Label", 10.0, 0, uiSecondaryColor(), 0);
	y += gRdRows * RD_ROW;
	endCard(v, y);
	gRdOffNote = keep(label(v, R(COL_L - 2, y + 8, gCardW, 15), "Readings are switched off on the Menu Bar page.", 11.0, 0, uiSecondaryColor(), 0));
	gSheetH[4] = y + 8 + 15 + 4;
	rdFill();
	return hp;
}
static void sheetSync(void) {
	if (!gSheet)
		return;
	mLong(gSOsd, "setState:", mon_pref_get_int("ShowOSD", 0, 1, 1));
	iconShow();
	for (int i = 0; i < 6; i++)
		keyMenu(i);
	if (gRdShow) {                                 /* readings: the app's menu item flips it too */
		mLong(gRdShow, "setState:", prefBool("ShowReadings", 1));
		rdDeps();                                  /* shots7f P44 */
	}
	awSync();                                      /* Keep Awake: the app's state */
	{                                              /* ui7i B7: a Start button in place of "open it from Applications" */
		int run = appRunning();
		setStr(gSApp, "setStringValue:", run ? "The menu bar app is running: changes apply at once." :
			"The menu bar app is not running.");
		if (gUi7iStart)
			mBool(gUi7iStart, "setHidden:", run);
	}
	for (int k = 0; k < SHEET_PAGES; k++)
		ui7iSheet(gSheetPg[k]);
}
static const char *idUtf8(id o) { return o ? ((const char *(*)(id, SEL))objc_msgSend)(o, S("UTF8String")) : 0; }
/* "Other...": an app, a document or a folder; an app's bundle id is kept too, so the key still works after it moves */
static int keyChoose(int i) {
	id op = m0(C("NSOpenPanel"), "openPanel");
	if (!op)
		return 0;
	mBool(op, "setCanChooseFiles:", 1);
	mBool(op, "setCanChooseDirectories:", 1);
	mBool(op, "setAllowsMultipleSelection:", 0);
	char t[160];
	snprintf(t, sizeof(t), "Choose what the %s opens", keyName(i));
	setStr(op, "setMessage:", t);
	setStr(op, "setPrompt:", "Choose");
	CFStringRef dir = CFStringCreateWithCString(0, "/Applications", kCFStringEncodingUTF8);
	if (dir) {
		if (responds(op, "setDirectoryURL:")) {    /* 10.6 and later */
			id u = m1(C("NSURL"), "fileURLWithPath:", (id)dir);
			if (u)
				m1(op, "setDirectoryURL:", u);
		} else
			m1(op, "setDirectory:", (id)dir);
		CFRelease(dir);
	}
	if (mGetLong(op, "runModal") != 1)             /* NSOKButton */
		return 0;
	id urls = m0(op, "URLs");
	id u = urls && mGetLong(urls, "count") > 0 ? mIdx(urls, "objectAtIndex:", 0) : 0;
	const char *path = u ? idUtf8(m0(u, "path")) : 0;
	if (!path || !path[0])
		return 0;
	char k[16], pc[1024];
	snprintf(pc, sizeof(pc), "%s", path);
	snprintf(k, sizeof(k), "KeyApp%d", kKeyId[i]);
	mon_pref_set_str(k, pc);
	id b = m1(C("NSBundle"), "bundleWithPath:", m0(u, "path"));
	const char *bid = b ? idUtf8(m0(b, "bundleIdentifier")) : 0;
	size_t L = strlen(pc);
	snprintf(k, sizeof(k), "KeyBid%d", kKeyId[i]);
	mon_pref_set_str(k, L > 4 && !strcmp(pc + L - 4, ".app") && bid ? bid : 0);
	return 1;
}
static void keyPick(id self, SEL _cmd, id sender) {
	int i = (int)mGetLong(sender, "tag");
	id it = m0(sender, "selectedItem");
	int a = it ? (int)mGetLong(it, "tag") : -1;
	if (i < 0 || i > 5)
		return;
	if (a == KEY_OTHER_PICK) {
		if (!keyChoose(i)) {
			keyMenu(i);                                /* cancelled: back to what it was */
			return;
		}
		a = MON_KA_OTHER;
	}
	if (a < 1 || a >= MON_KA_COUNT)
		return;
	char k[16], t[240], w[200];
	snprintf(k, sizeof(k), "KeyAct%d", kKeyId[i]);
	mon_pref_set_int(k, a == kKeyDef[i] ? 0 : a);
	keyMenu(i);
	keyActTitle(i, w, sizeof(w));
	snprintf(t, sizeof(t), "%s: %s%s.", keyName(i), w, a == kKeyDef[i] ? " (its standard action)" : "");
	note(t);
}
static void keyReset(id self, SEL _cmd, id sender) {
	for (int i = 0; i < 6; i++) {
		char k[16];
		snprintf(k, sizeof(k), "KeyAct%d", kKeyId[i]);
		mon_pref_set_int(k, 0);
		snprintf(k, sizeof(k), "KeyApp%d", kKeyId[i]);
		mon_pref_set_str(k, 0);
		snprintf(k, sizeof(k), "KeyBid%d", kKeyId[i]);
		mon_pref_set_str(k, 0);
	}
	sheetSync();
	note("Launch keys: back to their standard actions.");
}
/* ---- 26 Nov: the laptop tab's values and controls (gU: the view that shows) */
static void lapRefresh(void) {
	if (!gU->lapV[LV_LAUNCH])                      /* r1: the launch key row is in every view (the Driver card is Debug view's) */
		return;                                    /* no laptop tab in this view */
	MonLaptop *l = &gLap;
	char b[120];
	lsmcRead(l);
	lfRefresh(l);                                  /* ui7m-b */
	hxCareShow(l);
	if (gU->lapPerf)
		for (int i = 0; i < 3; i++)
			if (kPerfOrder[i] == l->perf)
				mLong(gU->lapPerf, "selectItemAtIndex:", i);
	if (gU->lapChg) {
		int sel = -1;
		for (int i = 0; i < 5; i++)
			if (!na(l->stop[0]) && (kChgStop[i] >= 100 ? l->stop[0] >= 100 : l->stop[0] == kChgStop[i]))
				sel = i;
		mLong(gU->lapChg, "selectItemAtIndex:", sel);
		mon_lsmc_charge_label(l->start[0], l->stop[0], b, sizeof(b));
		if (l->thr_ok[1] && !na(l->stop[1])) {
			char c[64];
			mon_lsmc_charge_label(l->start[1], l->stop[1], c, sizeof(c));
			size_t n = strlen(b);
			snprintf(b + n, sizeof(b) - n, "; battery 2: %s", c);
		}
		setStr(gU->lapV[LV_CHARGE], "setToolTip:", b);
		if (!na(l->stop[0]) && !na(l->start[0]) && l->start[0] > 0 && l->stop[0] < 100)   /* review 2, pass 3 (Debug too): fits the row; the tip has the rest */
			snprintf(b, sizeof(b), "From %d to %d %%", l->start[0], l->stop[0]);
		else if (!DBG)
			mon_lsmc_charge_label(l->start[0], l->stop[0], b, sizeof(b));
		setStr(gU->lapV[LV_CHARGE], "setStringValue:", b);
	}
	const int on[6] = {l->inhibit[0], l->discharge[0], l->cons, l->rapid, l->fnlock, l->usb};
	for (int i = 0; i < 6; i++)
		if (gU->lapChk[i])
			mLong(gU->lapChk[i], "setState:", on[i] == 1);
	if (gU->lapKbd && !na(l->kbd))
		mLong(gU->lapKbd, "selectItemAtIndex:", l->kbd);
	if (DBG)
		snprintf(b, sizeof(b), "LaptopSMC %s" MID "%s", l->ver[0] ? l->ver : DASH, l->kind[0] ? l->kind : DASH);
	else                                           /* review 2: Full view, the version alone (the tab names the kind) */
		snprintf(b, sizeof(b), "Version %s", l->ver[0] ? l->ver : DASH);
	setStr(gU->lapV[LV_DRIVER], "setStringValue:", l->loaded ? b : "Not loaded");
	if (gU->lapV[LV_KEYS])
		setStr(gU->lapV[LV_KEYS], "setStringValue:", na(l->hotkeys) ? DASH : l->hotkeys ? "On" : "Off");
	snprintf(b, sizeof(b), na(l->events) ? DASH : "%d since start", l->events);
	setStr(gU->lapV[LV_EVENTS], "setStringValue:", b);
	mon_lsmc_event_name(l->kind, na(l->last_event) ? 0 : (unsigned)l->last_event, b, sizeof(b));
	setStr(gU->lapV[LV_LAST], "setToolTip:", b);
	if (!DBG && strstr(b, " (0x"))                 /* review 2: no event code in Full view */
		*strstr(b, " (0x") = 0;
	setStr(gU->lapV[LV_LAST], "setStringValue:", b);
	{
		char w[200];
		keyActTitle(5, w, sizeof(w));
		setStr(gU->lapV[LV_LAUNCH], "setStringValue:", w);
	}
	setStr(gU->lapV[LV_MIC], "setStringValue:", appRunning() ? (l->mic_ok ? "Microphone, with its light" : "Microphone on / off") :
		"Needs the menu bar app");
}
static void lapPerf(id self, SEL _cmd, id sender) {
	int i = (int)mGetLong(sender, "indexOfSelectedItem");
	if (i < 0 || i > 2)
		return;
	int m = kPerfOrder[i], kr = mon_lsmc_set("perf-mode", m);
	char t[160];
	if (kr == 0)
		mon_pref_set_int("LapPerfMode", m);            /* the menu bar app sets it again after a restart */
	snprintf(t, sizeof(t), "Performance mode: %s.", mon_perf_label(m));
	resultAct(kr, t, "Performance mode");
	refresh(self, 0, 0);
}
static void lapChg(id self, SEL _cmd, id sender) {
	int i = (int)mGetLong(sender, "indexOfSelectedItem");
	if (i < 0 || i > 4)
		return;
	int stop = kChgStop[i], kr = mon_lsmc_charge(&gLap, stop);
	char t[160];
	if (stop >= 100)
		snprintf(t, sizeof(t), "The battery charges to full again.");
	else
		snprintf(t, sizeof(t), "Charging stops at %d %% and starts again below %d %%. The battery keeps it over restarts.",
			stop, stop - 5);
	resultAct(kr, t, "Battery charging");
	refresh(self, 0, 0);
}
static void lapCheck(id self, SEL _cmd, id sender) {
	static const char *key[6] = {"inhibit-charge-1", "force-discharge-1", "conservation", "rapid-charge", "fn-lock", "usb-charging"};
	static const char *what[6] = {"Charging paused", "Running on battery while plugged in", "Conservation mode", "Rapid charge",
		"Fn lock", "USB charging while asleep"};
	int i = (int)mGetLong(sender, "tag"), on = mGetLong(sender, "state") == 1;
	if (i < 0 || i > 5)
		return;
	int kr = mon_lsmc_set(key[i], on);
	char t[120];
	snprintf(t, sizeof(t), "%s: %s.", what[i], on ? "on" : "off");
	resultAct(kr, t, what[i]);
	refresh(self, 0, 0);
}
static void lapKbd(id self, SEL _cmd, id sender) {
	int i = (int)mGetLong(sender, "indexOfSelectedItem"), kr = mon_lsmc_set("kbd-light", i);
	resultAct(kr, i == 0 ? "Keyboard light off." : "Keyboard light on.", "The keyboard light");
	refresh(self, 0, 0);
}
static void settingsDone(id self, SEL _cmd, id sender);
#include "pane_nv.inc"                           /* nvweb */
static void settingsDone(id self, SEL _cmd, id sender) {
	if (!gSheet)
		return;
	if (gSheetIsSheet)
		m1(m0(C("NSApplication"), "sharedApplication"), "endSheet:", gSheet);
	m1(gSheet, "orderOut:", (id)0);
}
static void settingsOpen(id self, SEL _cmd, id sender) {
	if (!gSheet) {
		gRowLKeep = 1;
		const CGFloat W = CONT_W;
		id v = flipView(R(0, 0, W, 600));
		uiCtlCompact(v);                           /* r1 (pane-new#3): 26: the sheet's controls as compact as the pane's own (ctl7f) */
		label(v, R(COL_L - 2, 14, W - 28, 18), sheetName(), 13.0, 1, uiTextColor(), 0);
		wrapped(v, R(COL_L - 2, 34, W - 28, 16), lpWanted() ? (cap(MON_CAP_HACK) ? "The menu bar app, the launch keys, Keep "
			"Awake and the system patches." : "The menu bar app, Keep Awake and the system patches.") : cap(MON_CAP_HACK) ?
			idN("What the AspireSMC menu bar app shows and what the laptop\xE2\x80\x99s launch keys do.") :
			idN("What the AspireSMC menu bar app shows."));   /* 3 Dec (B3); ui7k: + Patches */
		id sv = v;                                 /* readings (9 Dec): the pages are built in v, then v is the sheet again */
		v = sheetPages(sv, W);
		CGFloat y0 = 4, y = section(v, COL_L, y0, "Menu bar", PI_MENUBAR);
		{
			gSIcon = popupRow(v, COL_L, y, "Icon", (const char **)gIconName, ICON_BASE, "iconPick:", 0);
			gIconMore = 0;
			iconItems(0);
			setStr(gSIcon, "setToolTip:", "The menu bar icon. Automatic picks the one for this machine\xE2\x80\x99s maker.");   /* r1 */
		}
		y += 30;
		CGFloat hp = rdPage(v, y, y0, W);           /* readings: the rest of the Menu Bar page */
		v = gSheetPg[1];
		y = section(v, COL_L, y0, "On-screen display", MON_ICON_DISPLAY);
		/* 1529v (ui): small, 11 pt, as every other check box; missed-1: through check(), so a switch on 10.15+ */
		{   /* shots7f P31: a real Mac (no Launch keys card) gets the full width; the note as tall as its text */
			int hack = cap(MON_CAP_HACK);
			CGFloat cw = hack ? COL_W : COL_R + COL_W - COL_L;
			gSOsd = check(v, R(COL_L - 2, y, hack ? COL_W : 300, 18), "Show special-key changes on screen", "osdToggle:", 0);
			setStr(gSOsd, "setToolTip:", "Shows a panel on screen when one of the things listed below happens.");   /* r1 */
			id w = wrapped(v, R(COL_L - 2, y + 24, cw + 4, 42), hack ? "Brightness, the Wi-Fi and Bluetooth switches, "
				"the power adapter, low battery and the launch keys." : "The power adapter and low battery.");   /* 1529t-rv */
			y += 24 + wrapFit(w) + 6;
			gCardW = cw;
		}
		endCard(v, y);
		CGFloat yl = y;
		if (cap(MON_CAP_HACK)) {   /* 3 Dec (B3): a real Mac's keyboard has no launch keys and no Pause / Break */
		y = section(v, COL_R, y0, "Launch keys", PI_KEYCAP);
		{
			int acer = cap(MON_CAP_LAUNCH);                /* the Dells, HP and Lenovo have Pause / Break only (26 Nov) */
			for (int i = acer ? 0 : 4; i < 6; i++) {
				if (i == 5 && !gSys.lsmc[0])               /* 26 Nov: the laptop's own key, with LaptopSMC */
					break;
				gSKey[i] = popupRow(v, COL_R, y, keyName(i), 0, 0, "keyPick:", i);   /* items: keyMenu() */
				setStr(gSKey[i], "setToolTip:", "What this key does when you press it.");   /* r1 */
				y += 26;
			}
			if (acer) {
				/* 26 Nov: no "Arcade key" line here any more - it is the pop-up above (owner: one key, not two) */
				static const char *fx[2][2] = {{"\xE2\x82\xAC and $ keys", "Brightness down / up"},
					{"Fn + \xE2\x86\x90 \xE2\x86\x92", "Brightness (laptop\xE2\x80\x99s own)"}};
				for (int i = 0; i < 2; i++) {
					static const char *fxTip = "These keys change the brightness and cannot be given another job.";   /* r1 */
					setStr(label(v, R(COL_R - 2, y + 2, 104, 17), fx[i][0], 12.0, 0, uiSecondaryColor(), 0), "setToolTip:", fxTip);
					setStr(label(v, R(COL_R + 104, y + 2, COL_W - 102, 17), fx[i][1], 12.0, 0, uiTextColor(), 1), "setToolTip:", fxTip);   /* shots7f P24 */
					y += ROW;
				}
			}
			y += 4;
			setStr(button(v, R(COL_R + 100, y, COL_W - 94, 24), "Use Standard Keys", "keyReset:", 0), "setToolTip:",
				"Gives every launch key back the job it had at the start.");   /* r1 */
			y += 30;
		}
		endCard(v, y);
		}
		CGFloat h1 = (y > yl ? y : yl) + 8, h2 = awPage(gSheetPg[2], y0), ph = hp > h1 ? hp : h1;   /* Keep Awake: page 3 */
		gNvBase = h1;
		nvBuild(gSheetPg[1], yl);                  /* nvweb: hidden until nvOpened() finds it belongs here */
		if (h2 > ph)
			ph = h2;
		if (gSheetH[4] > ph)
			ph = gSheetH[4];
		gSheetH[0] = hp;
		gSheetH[1] = h1;
		gSheetH[2] = h2;
		if (gSheetPg[3]) {                         /* ui7k: Patches, moved here from its own tab */
			PaneUI *ou = gU;
			gU = gUIs;                             /* its views live in gLp[0] */
			lpBuild(gSheetPg[3]);
			gU = ou;
			gLp[0].item = keep(gSheetPg[3]);       /* lpTabSeen() matches on it */
			lpShowOne(&gLp[0]);
			gSheetH[3] = CONT_H;
			if (gSheetH[3] > ph)
				ph = gSheetH[3];
		}
		for (int k = 0; k < SHEET_PAGES; k++)
			if (gSheetPg[k])
				((void (*)(id, SEL, NSSize))objc_msgSend)(gSheetPg[k], S("setFrameSize:"), (NSSize){W, gSheetH[k]});
		{   /* shots7f P44: the Readings page scrolls when the sheet would not fit the screen's
			   visible frame (a big Dock at 1366 x 768); the sheet keeps the title bar, page switch and Done in view */
			id scr = m0(C("NSScreen"), "mainScreen");
			NSRect vf = scr ? ((NSRect (*)(id, SEL))objc_msgSend_stret)(scr, S("visibleFrame")) : R(0, 0, 0, 0);
			CGFloat maxH = vf.size.height - SHEET_TOP - 8 - 42 - 22 - 24;   /* the title bar and a margin */
			if (maxH > 200 && gSheetH[4] > maxH) {
				id sc = mRect(m0(C("NSScrollView"), "alloc"), "initWithFrame:", R(0, SHEET_TOP, W, maxH));
				mBool(sc, "setHasVerticalScroller:", 1);
				mLong(sc, "setBorderType:", 0);    /* NSNoBorder */
				if (responds(sc, "setDrawsBackground:"))
					mBool(sc, "setDrawsBackground:", 0);
				m0(gSheetPg[4], "removeFromSuperview");   /* kept (keep()) */
				((void (*)(id, SEL, NSPoint))objc_msgSend)(gSheetPg[4], S("setFrameOrigin:"), (NSPoint){0, 0});   /* sel-ok: NSView setFrameOrigin: is 10.0 */
				m1(sc, "setDocumentView:", gSheetPg[4]);
				m1(sv, "addSubview:", sc);
				gSheetOuter[4] = keep(sc);
				m0(sc, "release");
				gSheetH[4] = maxH;
				ph = h1 > maxH ? h1 : maxH;
				if (h2 > ph)
					ph = h2;
			}
			if (maxH > 200 && gSheetPg[3] && gSheetH[3] > maxH) {   /* ui7k: Patches scrolls the same way */
				id sc = mRect(m0(C("NSScrollView"), "alloc"), "initWithFrame:", R(0, SHEET_TOP, W, maxH));
				mBool(sc, "setHasVerticalScroller:", 1);
				mLong(sc, "setBorderType:", 0);
				if (responds(sc, "setDrawsBackground:"))
					mBool(sc, "setDrawsBackground:", 0);
				m0(gSheetPg[3], "removeFromSuperview");
				((void (*)(id, SEL, NSPoint))objc_msgSend)(gSheetPg[3], S("setFrameOrigin:"), (NSPoint){0, 0});   /* sel-ok: NSView setFrameOrigin: is 10.0 */
				m1(sc, "setDocumentView:", gSheetPg[3]);
				m1(sv, "addSubview:", sc);
				gSheetOuter[3] = keep(sc);
				m0(sc, "release");
				gSheetH[3] = maxH;
			}
			if (ph < gSheetH[3])
				ph = gSheetH[3];
		}
		gSheetW = W;
		gSheetV = sv;
		v = sv;
		CGFloat yb = SHEET_TOP + ph + 8;
		gSApp = keep(label(v, R(COL_L - 2, yb + 5, W - 150, 16), "", 10.0, 0, uiSecondaryColor(), 0));
		id done = button(v, R(W - 110, yb, 96, 26), "Done", "settingsDone:", 0);
		setStr(done, "setKeyEquivalent:", "\r");
		{
			char dt[48];
			snprintf(dt, sizeof(dt), "Closes %s.", sheetName());   /* r1 */
			setStr(done, "setToolTip:", dt);
		}
		escTwin(v, done);   /* acer-esc1 */
		gUi7iStart = keep(button(v, R(W - 110 - 12 - 150, yb, 150, 26), "Start Menu Bar App", "ui7iStartApp:", 0));   /* ui7i B7 */
		setStr(gUi7iStart, "setToolTip:", "Starts the menu bar app, so these settings take effect.");   /* r1 */
		uiAvailForget(gUi7iStart);
		gSheetDone = keep(done);                   /* readings: sheetShow moves it */
		CGFloat H = yb + 42;
		((void (*)(id, SEL, NSSize))objc_msgSend)(v, S("setFrameSize:"), (NSSize){W, H});
		{   /* 2.9.8 (owner's 10.9.5 screenshot: the pane showed through the sheet): an opaque window-colour plate under
			   everything, so the semi-transparent cards sit on a solid sheet */
			id bg = mRect(m0(C("NSBox"), "alloc"), "initWithFrame:", R(0, 0, W, H));
			if (responds(bg, "setFillColor:")) {       /* selfix7e: the custom box is 10.5; 10.4's sheet is its opaque window alone */
				mLong(bg, "setBoxType:", 4);           /* NSBoxCustom */
				mLong(bg, "setTitlePosition:", 0);
				mLong(bg, "setBorderType:", 0);        /* NSNoBorder */
				m1(bg, "setFillColor:", m0(C("NSColor"), "windowBackgroundColor"));
				mLong(bg, "setAutoresizingMask:", 18); /* width and height sizable */
				((void (*)(id, SEL, id, long, id))objc_msgSend)(v, S("addSubview:positioned:relativeTo:"), bg, -1L, (id)0);
			}
			m0(bg, "release");
		}
		gSheet = ((id (*)(id, SEL, NSRect, unsigned long, unsigned long, BOOL))objc_msgSend)(m0(C("NSPanel"), "alloc"),
			S("initWithContentRect:styleMask:backing:defer:"), R(0, 0, W, H), 1UL /* titled */, 2UL /* buffered */, 1);
		mBool(gSheet, "setReleasedWhenClosed:", 0);
		mBool(gSheet, "setOpaque:", 1);
		m1(gSheet, "setBackgroundColor:", m0(C("NSColor"), "windowBackgroundColor"));
		mFloat(gSheet, "setAlphaValue:", 1.0);
		setStr(gSheet, "setTitle:", sheetName());
		m1(gSheet, "setContentView:", v);
		m0(v, "release");
		gRowLKeep = 0;
	}
	sheetSync();
	rdSync();                                      /* readings: read again on each opening */
	awLoad();
	nvOpened();                                    /* nvweb */
	sheetShow(gSheetPage);
	if (gSheetPage == 3 && gSheetPg[3])            /* r1: the Patches page opens on its remembered page: read it now */
		lpTabSeen(0, gSheetPg[3]);
	id win = gMain ? m0(gMain, "window") : 0;
	gSheetIsSheet = win != 0;
	if (win)
		((void (*)(id, SEL, id, id, id, SEL, void *))objc_msgSend)(m0(C("NSApplication"), "sharedApplication"),
			S("beginSheet:modalForWindow:modalDelegate:didEndSelector:contextInfo:"), gSheet, win, (id)0, (SEL)0, (void *)0);
	else {                                         /* no window to hang it on: a plain panel */
		m0(gSheet, "center");
		m1(gSheet, "makeKeyAndOrderFront:", (id)0);
	}
}

static void ui7kOpenPatches(void) {            /* ui7k: PaneOpen = "patches": Settings on its Patches page */
	gSheetPage = 3;
	if (!gSheet || !((BOOL (*)(id, SEL))objc_msgSend)(gSheet, S("isVisible")))
		settingsOpen(gSelf, 0, 0);
	if (!gSheetPg[3])
		return;
	sheetShow(3);
	lpTabSeen(0, gSheetPg[3]);
}
static int ui7kPatchesShown(void) {
	return gSheet && gSheetPage == 3 && gSheetPg[3] && ((BOOL (*)(id, SEL))objc_msgSend)(gSheet, S("isVisible"));
}

/* ---- 26 Nov: Preview: the shield, the header picture, starting and ending a preview, the Custom Preview sheet ---- */
/* the shield (class Acer5920GShield, an NSButton): over the views' controls while a preview shows, so nothing reaches
   this machine; the page switches under it (System and AirPods tabs' segmented controls) get their clicks */
static CGFloat gShW, gShH;
#ifdef __i386__
#define POINT_ENC "{_NSPoint=ff}"
#else
#define POINT_ENC "{CGPoint=dd}"
#endif
static id shieldHit(id self, SEL _cmd, NSPoint p) {
	if (((BOOL (*)(id, SEL))objc_msgSend)(self, S("isHidden")))
		return 0;
	id sup = m0(self, "superview");
	NSPoint q = ((NSPoint (*)(id, SEL, NSPoint, id))objc_msgSend)(self, S("convertPoint:fromView:"), p, sup);
	if (q.x < 0 || q.y < 0 || q.x >= gShW || q.y >= gShH)
		return 0;
	PaneUI *u = &gUIs[gMode < 0 || gMode > 2 ? 0 : gMode];
	int sm = (int)(u - gUIs);
	id pass[5] = {u->sysSeg, u->podsSeg, u->powSeg, gSubSeg[sm][SG_INPUT], gSubSeg[sm][SG_PORTS]};   /* ui7j: + Input, Ports */
	for (int i = 0; i < 5; i++) {
		id c = pass[i];
		if (!c || !m0(c, "window"))
			continue;                              /* on a tab that is not showing */
		if (responds(c, "isHiddenOrHasHiddenAncestor") && ((BOOL (*)(id, SEL))objc_msgSend)(c, S("isHiddenOrHasHiddenAncestor")))
			continue;
		id cs = m0(c, "superview");
		NSPoint r = ((NSPoint (*)(id, SEL, NSPoint, id))objc_msgSend)(cs, S("convertPoint:fromView:"), p, sup);
		if (((id (*)(id, SEL, NSPoint))objc_msgSend)(c, S("hitTest:"), r))
			return 0;                              /* the control below takes it */
	}
	return self;
}
static void shieldPlace(void) {                    /* over the shown view, on top of everything built since */
	if (!gShield || !gMain)
		return;
	NSRect r = gMode == 1 ? R(TAB_X, HEAD_H, TAB_W, TAB_H) : R(TAB_X + 2, HEAD_H + 30, TAB_W - 4, TAB_H - 34);
	gShW = r.size.width;
	gShH = r.size.height;
	mRect(gShield, "setFrame:", r);
	m0(gShield, "removeFromSuperview");
	m1(gMain, "addSubview:", gShield);
	mBool(gShield, "setHidden:", gPreview == 0);   /* sel-ok: gShield is an NSButton (or its subclass): NSView setHidden: is 10.3 */
}

/* header picture: a preview's own (the XPS photo, the E6230 icon), a real Mac's or a PC desktop's computer, the
   owner's 5920G icon, else a drawn laptop of the maker's family */
static id gHdrPic;
static id bundleImage(const char *name, const char *ext) {   /* +1 */
	CFStringRef n = CFStringCreateWithCString(0, name, kCFStringEncodingUTF8);
	CFStringRef t = CFStringCreateWithCString(0, ext, kCFStringEncodingUTF8);
	id path = (n && t && gSelf) ? m2(m0(gSelf, "bundle"), "pathForResource:ofType:", (id)n, (id)t) : 0;
	if (n) CFRelease(n);
	if (t) CFRelease(t);
	return path ? m1(m0(C("NSImage"), "alloc"), "initWithContentsOfFile:", path) : 0;
}
/* 10 Dec: a real Mac's own icon, as About This Mac shows it: CoreTypes.bundle lists every model code under
   UTTypeTagSpecification / com.apple.device-model-code, with UTTypeIconFile on that type or on one it conforms to.
   Foundation only (NSDictionary reads the binary plist too); nil on a system without the entry. */
static int strIn(id v, id want) {                  /* v: a string or an array of strings */
	if (!v) return 0;
	if (((signed char (*)(id, SEL, id))objc_msgSend)(v, S("isKindOfClass:"), (id)C("NSArray"))) {
		long n = (long)m0(v, "count");
		for (long i = 0; i < n; i++)
			if (((signed char (*)(id, SEL, id))objc_msgSend)(((id (*)(id, SEL, unsigned long))objc_msgSend)(v,
				S("objectAtIndex:"), (unsigned long)i), S("isEqual:"), want)) return 1;
		return 0;
	}
	return ((signed char (*)(id, SEL, id))objc_msgSend)(v, S("isEqual:"), want) != 0;
}
static id cfs(const char *c) { return (id)CFStringCreateWithCString(0, c, kCFStringEncodingUTF8); }   /* +1 */
static id macModelIcon(const char *model) {        /* +1 */
	static const char *const res = "/System/Library/CoreServices/CoreTypes.bundle/Contents/Resources/";
	if (!model || !model[0]) return 0;
	id pl = cfs("/System/Library/CoreServices/CoreTypes.bundle/Contents/Info.plist");
	id d = pl ? m1(C("NSDictionary"), "dictionaryWithContentsOfFile:", pl) : 0;
	if (pl) CFRelease((CFTypeRef)pl);
	id kDecl = cfs("UTExportedTypeDeclarations"), kTag = cfs("UTTypeTagSpecification"), kDev = cfs("com.apple.device-model-code"),
	   kIcon = cfs("UTTypeIconFile"), kConf = cfs("UTTypeConformsTo"), kId = cfs("UTTypeIdentifier"), want = cfs(model);
	id decls = d ? m1(d, "objectForKey:", kDecl) : 0, hit = 0, img = 0;
	long n = decls ? (long)m0(decls, "count") : 0;
	for (long i = 0; i < n && !hit; i++) {
		id t = ((id (*)(id, SEL, unsigned long))objc_msgSend)(decls, S("objectAtIndex:"), (unsigned long)i);
		id tags = m1(t, "objectForKey:", kTag);
		if (tags && strIn(m1(tags, "objectForKey:", kDev), want)) hit = t;
	}
	for (int depth = 0; hit && depth < 6; depth++) {   /* the icon, or the parent type's */
		id icon = m1(hit, "objectForKey:", kIcon);
		if (icon) {
			char name[256], path[512];
			if (CFStringGetCString((CFStringRef)icon, name, sizeof(name), kCFStringEncodingUTF8)) {
				snprintf(path, sizeof(path), "%s%s%s", res, name, strchr(name, '.') ? "" : ".icns");
				id p = cfs(path);
				img = p ? m1(m0(C("NSImage"), "alloc"), "initWithContentsOfFile:", p) : 0;
				if (p) CFRelease((CFTypeRef)p);
			}
			break;
		}
		id conf = m1(hit, "objectForKey:", kConf), next = 0;
		for (long i = 0; conf && i < n && !next; i++) {
			id t = ((id (*)(id, SEL, unsigned long))objc_msgSend)(decls, S("objectAtIndex:"), (unsigned long)i);
			id tid = m1(t, "objectForKey:", kId);
			if (tid && tid != hit && strIn(conf, tid)) next = t;
		}
		hit = next;
	}
	id ks[] = {kDecl, kTag, kDev, kIcon, kConf, kId, want};
	for (unsigned i = 0; i < sizeof(ks) / sizeof(ks[0]); i++)
		if (ks[i]) CFRelease((CFTypeRef)ks[i]);
	return img;
}
static id modeImage(const char *name, const char *ext) {   /* +1; 10 Dec: "<name>-dark" in Dark Mode (10.14+) */
	id v = gMainV ? gMainV : gHdrPic;
	if (v && isDark(v) && strcmp(name, "Preview-XPS9550")) {   /* ui7j: the XPS's dark picture vanished on the dark header */
		char dn[160];
		snprintf(dn, sizeof(dn), "%s-dark", name);
		id img = bundleImage(dn, ext);
		if (img) return img;
	}
	return bundleImage(name, ext);
}
static const char *lapIconName(const char *lap) {  /* 10 Dec: Lap-<id> / Laptop / Preview-XPS9550 */
	for (size_t i = 0; lap && lap[0] && i < sizeof(LAPICONS) / sizeof(LAPICONS[0]); i++)
		if (!strcmp(lap, LAPICONS[i].id)) return LAPICONS[i].icon;
	return 0;
}
static id headerImage(void) {                      /* +1 */
	const PvMachine *pm = pvM();
	id img = pm && pm->icon ? modeImage(pm->icon, pm->iconExt) : 0;
	if (!img && gSys.tier == MON_TIER_VINTAGE)        /* 10 Dec: a real Mac's own model icon */
		img = macModelIcon(gSys.model);
	if (!img && gSys.tier != MON_TIER_VINTAGE && gSys.lap[0]) {   /* 10 Dec: the model's own icon */
		const char *ic = lapIconName(gSys.lap);
		if (ic && !strcmp(ic, "Preview-XPS9550"))
			img = modeImage(ic, "png");
		else if (ic)
			img = modeImage(ic, "icns");
	}
	if (!img && (gSys.tier == MON_TIER_VINTAGE || (gSys.tier == MON_TIER_LEGACY && !gSys.lap[0]))) {
		CFStringRef cn = CFStringCreateWithCString(0, "NSComputer", kCFStringEncodingUTF8);   /* NSImageNameComputer */
		id ci = cn ? m1(C("NSImage"), "imageNamed:", (id)cn) : 0;
		if (cn) CFRelease(cn);
		if (ci)
			img = m0(ci, "copy");
	}
	if (!img) {
		int fam = mon_lap_family(gSys.lap);
		img = fam != MON_FAM_5920G ? (id)mon_laptop_image(fam, 96.0) : modeImage("Laptop", "icns");
	}
	if (img) {
		NSSize sz = {96.0, 96.0};
		((void (*)(id, SEL, NSSize))objc_msgSend)(img, S("setSize:"), sz);
	}
	return img;
}
static void headerIcon(void) {
	if (!gHdrPic)
		return;
	id img = headerImage();
	m1(gHdrPic, "setImage:", img);
	if (img)
		m0(img, "release");
}

/* every view is built again for the machine now shown (tabs, rows and controls follow gSys) */
static void pvTearDown(void) {
	ui7iTearDown();                                /* ui7i */
	for (int m = 0; m < 3; m++) {
		if (gCont[m]) {
			m0(gCont[m], "removeFromSuperview");
			CFRelease(gCont[m]);
			gCont[m] = 0;
		}
		memset(&gUIs[m], 0, sizeof(gUIs[m]));
		memset(gGV[m], 0, sizeof(gGV[m]));
		memset(gNameL[m], 0, sizeof(gNameL[m]));
		memset(gValHash[m], 0, sizeof(gValHash[m]));
		memset(gDotHash[m], 0, sizeof(gDotHash[m]));
		memset(gStHash[m], 0, sizeof(gStHash[m]));
		gTipWas[m] = -1;
	}
	for (int g = 0; g < G_COUNT; g++) {
		gG[g].view = 0;
		gG[g].n = 0;
	}
	for (int i = 0; i < gCardN; i++)
		CFRelease(gCards[i]);
	gCardN = 0;
	{                                              /* shots7f E: the views' rows go with them; the sheet's stay */
		int k = 0;
		for (int i = 0; i < gRowLN; i++)
			if (gRowL[i].keep)
				gRowL[k++] = gRowL[i];
		gRowLN = k;
		gRowLAt = k % ROWL_MAX;
	}
	memset(gSideHash, 0, sizeof(gSideHash));
	gCardOpen = 0;
	gCoolTip = 0;
	/* 2 Dec: controls a machine may not have (mon_caps) are built only where it has them, so none may point into the
	   views just released */
	gPopup = gPinPopup = gLedPopup = gLedStatus = gBtWake = 0;
	gToggle[0] = gToggle[1] = gRestart[0] = gRestart[1] = 0;
	memset(gSig, 0, sizeof(gSig));
	gU = &gUIs[gMode < 0 || gMode > 2 ? 0 : gMode];
}
static void pvMenuSync(void) {
	if (gLayoutPopup)
		((BOOL (*)(id, SEL, long))objc_msgSend)(gLayoutPopup, S("selectItemWithTag:"), (long)gPreview);
}
static void pvRebuild(void) {
	pvTearDown();
	headerIcon();
	headerLines();
	showMode(gMode);
	pvMenuSync();
	refresh(gSelf, 0, 0);
}
static void pvNote(void) {
	const PvMachine *m = pvM();
	char t[480];
	if (!m)
		return;
	snprintf(t, sizeof(t), "Preview: %s" MID "%s" MID "%s" MID "%s. %s", m->menu, kPvOs[gPv.os].name, kPvCfg[gPv.cfg].name,
		kPvScen[gPv.scen], m->what);
	note(t);
	gNoteT = 0;                                    /* shots7f P04: the preview's line stays while it runs */
	snprintf(t, sizeof(t), "Made-up data, nothing read from this machine. Controls are read-only; the page switches "
		"work. Ends with Preview > %s.", gLiveName);   /* shots7f P14: the picker shows in every view while a preview runs */
	setStr(gNote, "setToolTip:", t);
}
static void pvStart(int mach, int os, int cfg, int sc) {
	if (mach <= 0 || mach >= PV_N)
		return;
	if (!gPreview)
		gSysLive = gSys;                           /* this machine's identity, back with "This Laptop" */
	gPreview = mach;
	gPv.os = os < 0 || os >= PVOS_COUNT ? kPvMach[mach].os : os;
	gPv.cfg = cfg < 0 || cfg >= PV_NCFG ? 0 : cfg;
	gPv.scen = sc < 0 || sc >= SC_COUNT ? 0 : sc;
	gPv.t0 = CFAbsoluteTimeGetCurrent();
	pvSys(&gSys);
	pvRebuild();
	pvNote();
}
static void pvStop(void) {
	if (!gPreview)
		return;
	gPreview = 0;
	gSys = gSysLive;
	mon_sysinfo(&gSys);
	pvRebuild();
	char t[80];
	snprintf(t, sizeof(t), "%s: the live pane.", gLiveName);   /* shots7f P14 */
	note(t);
	setStr(gNote, "setToolTip:", "");
}

/* Custom Preview...: machine, OS, EFI config and scenario, as a sheet */
static id gPvSheet, gPvPop[4], gPvWhat;
static int gPvSheetIsSheet;
static void pvSheetClose(void) {
	if (!gPvSheet)
		return;
	if (gPvSheetIsSheet)
		m1(m0(C("NSApplication"), "sharedApplication"), "endSheet:", gPvSheet);
	m1(gPvSheet, "orderOut:", (id)0);
}
static void pvSheetSync(void) {                    /* the machine's line and its usual OS */
	int mach = (int)mGetLong(gPvPop[0], "indexOfSelectedItem") + 1;
	if (mach <= 0 || mach >= PV_N)
		return;
	char t[96];
	snprintf(t, sizeof(t), "Its usual OS (%s)", kPvOs[kPvMach[mach].os].name);
	setStr(mIdx(gPvPop[1], "itemAtIndex:", 0), "setTitle:", t);
	setStr(gPvWhat, "setStringValue:", kPvMach[mach].what);
}
static void pvSheetMach(id self, SEL _cmd, id sender) { pvSheetSync(); }
static void pvSheetCancel(id self, SEL _cmd, id sender) {
	pvSheetClose();
	pvMenuSync();
}
static void pvSheetGo(id self, SEL _cmd, id sender) {
	int mach = (int)mGetLong(gPvPop[0], "indexOfSelectedItem") + 1;
	int os = (int)mGetLong(gPvPop[1], "indexOfSelectedItem");
	int cfg = (int)mGetLong(gPvPop[2], "indexOfSelectedItem"), sc = (int)mGetLong(gPvPop[3], "indexOfSelectedItem");
	pvSheetClose();
	pvStart(mach, os > 0 ? os - 1 : kPvMach[mach].os, cfg, sc);
	pvMenuSync();
}
static void pvCustom(void) {
	const CGFloat W = 470, H = 268;
	if (!gPvSheet) {
		id v = flipView(R(0, 0, W, H));
		uiCtlCompact(v);                           /* r1 (pane-new#3) */
		label(v, R(18, 14, W - 36, 18), "Custom Preview", 13.0, 1, uiTextColor(), 0);
		wrapped(v, R(18, 34, W - 36, 28), "Every reading is made up; nothing is read from this machine.");
		static const char *lab[4] = {"Machine", "System", "EFI config", "Scenario"};
		static const char *labTip[4] = {"Which machine the preview shows.", "Which system it seems to run.",   /* r1 */
			"Which EFI config it seems to use.", "What the made-up machine is doing."};
		const char *items[PVOS_COUNT + 1];
		for (int k = 0; k < 4; k++) {
			int n = 0;
			if (k == 0)
				for (int i = 1; i < PV_N; i++) items[n++] = kPvMach[i].menu;
			else if (k == 1) {
				items[n++] = "Its usual OS";
				for (int i = 0; i < PVOS_COUNT; i++) items[n++] = kPvOs[i].name;
			} else if (k == 2)
				for (int i = 0; i < PV_NCFG; i++) items[n++] = kPvCfg[i].name;
			else
				for (int i = 0; i < SC_COUNT; i++) items[n++] = kPvScen[i];
			label(v, R(18, 72 + k * 32, 96, 17), lab[k], 12.0, 0, uiSecondaryColor(), 1);
			gPvPop[k] = popup(v, R(122, 68 + k * 32, W - 140, 24), items, n, "pvSheetMach:", 0);   /* read on Preview */
			setStr(gPvPop[k], "setToolTip:", labTip[k]);
		}
		gPvWhat = keep(wrapped(v, R(122, 196, W - 140, 30), ""));
		id cancel = button(v, R(W - 214, H - 40, 96, 28), "Cancel", "pvSheetCancel:", 0);
		setStr(cancel, "setKeyEquivalent:", "\x1b");
		setStr(cancel, "setToolTip:", "Closes this sheet and starts no preview.");   /* r1 */
		id go = button(v, R(W - 114, H - 40, 96, 28), "Preview", "pvSheetGo:", 0);
		setStr(go, "setKeyEquivalent:", "\r");
		setStr(go, "setToolTip:", "Shows the pane as the chosen machine, with made-up readings.");   /* r1 */
		gPvSheet = ((id (*)(id, SEL, NSRect, unsigned long, unsigned long, BOOL))objc_msgSend)(m0(C("NSPanel"), "alloc"),
			S("initWithContentRect:styleMask:backing:defer:"), R(0, 0, W, H), 1UL, 2UL, 1);
		mBool(gPvSheet, "setReleasedWhenClosed:", 0);
		setStr(gPvSheet, "setTitle:", "Custom Preview");
		m1(gPvSheet, "setContentView:", v);
		m0(v, "release");
	}
	mLong(gPvPop[0], "selectItemAtIndex:", gPreview > 0 ? gPreview - 1 : 0);
	mLong(gPvPop[1], "selectItemAtIndex:", gPreview && gPv.os != kPvMach[gPreview].os ? gPv.os + 1 : 0);
	mLong(gPvPop[2], "selectItemAtIndex:", gPreview ? gPv.cfg : 0);
	mLong(gPvPop[3], "selectItemAtIndex:", gPreview ? gPv.scen : 0);
	pvSheetSync();
	id win = gMain ? m0(gMain, "window") : 0;
	gPvSheetIsSheet = win != 0;
	if (win)
		((void (*)(id, SEL, id, id, id, SEL, void *))objc_msgSend)(m0(C("NSApplication"), "sharedApplication"),
			S("beginSheet:modalForWindow:modalDelegate:didEndSelector:contextInfo:"), gPvSheet, win, (id)0, (SEL)0, (void *)0);
	else {
		m0(gPvSheet, "center");
		m1(gPvSheet, "makeKeyAndOrderFront:", (id)0);
	}
}
static void layoutPick(id self, SEL _cmd, id sender) {
	id it = m0(sender, "selectedItem");
	long k = it ? mGetLong(it, "tag") : 0;
	if (k == PV_CUSTOM) {
		pvMenuSync();                              /* the menu keeps showing what is previewed until Preview is pressed */
		pvCustom();
	} else if (k <= 0)
		pvStop();
	else
		pvStart((int)k, kPvMach[k].os, 0, 0);
}

/* 1529y (A-APP-3 step 2): after each write to org.acer5920g.monitor (mon_io.c / mon_pods.c call mon_pref_hook), a
   distributed "org.acer5920g.monitor.prefs" tells the menu bar app to read the preferences again; it reads them by itself
   every 10 s as well. No object, no user info (allowed from a sandboxed host). */
extern void *CFNotificationCenterGetDistributedCenter(void);
extern void CFNotificationCenterPostNotification(void *center, CFStringRef name, const void *object, const void *info,
	unsigned char deliverImmediately);
static void panePrefPost(void) {
	static CFStringRef n;
	if (!n)
		n = CFStringCreateWithCString(0, "org.acer5920g.monitor.prefs", kCFStringEncodingUTF8);
	void *c = CFNotificationCenterGetDistributedCenter();
	if (c && n)
		CFNotificationCenterPostNotification(c, n, 0, 0, 1);
}
/* 1529y (A-APP-5): the version in this pane's own Info.plist (bundleForClass: System Preferences is mainBundle), and
   (RC sweep 7) a footer by tier: the identity this machine gets (AspireSMC / LegacySMC / LaptopSMC / MacintoshSMC) and
   what the Settings sheet holds here */
static const char *paneVersion(void) {
	static char v[24];
	if (v[0])
		return v;
	/* 7b: [self bundle] (NSPreferencePane); bundleForClass: of this run-time class is System Preferences' own bundle */
	id b = gSelf ? m0(gSelf, "bundle") : 0, mb7 = m0(C("NSBundle"), "mainBundle");
	if (!b || b == mb7) {                          /* ui7i K1: by its identifier (bundleForClass: of a run-time class is the host) */
		CFStringRef bi = CFStringCreateWithCString(0, "as.acer5920g.prefpane", kCFStringEncodingUTF8);
		b = bi ? m1(C("NSBundle"), "bundleWithIdentifier:", (id)bi) : 0;
		if (bi) CFRelease(bi);
	}
	if (!b || b == mb7)
		b = m1(C("NSBundle"), "bundleForClass:", (id)objc_getClass("Acer5920GPane"));
	if (b == mb7)
		return "?";
	CFStringRef k = CFStringCreateWithCString(0, "CFBundleShortVersionString", kCFStringEncodingUTF8);
	id s = b && k ? m1(b, "objectForInfoDictionaryKey:", (id)k) : 0;
	if (k) CFRelease(k);
	const char *u = s && CFGetTypeID((CFTypeRef)s) == CFStringGetTypeID() ? ((const char *(*)(id, SEL))objc_msgSend)(s, S("UTF8String")) : 0;
	snprintf(v, sizeof(v), "%s", u && u[0] ? u : "?");
	return v;
}
static void footerLine(void) {
	char b[200];
	if (!gNote)
		return;
	/* UI round 1: the name and version only (the rest repeated the Settings... button's tool tip) */
	snprintf(b, sizeof(b), "%s %s%s%s", idN("AspireSMC"), paneVersion(), ACER_DBG ? " \xC2\xB7 " : "", ACER_DBG_LABEL);   /* ui7j */   /* UI round 7: the pane's own name (not the driver's) */
	note(b);
	gNoteT = 0;                                    /* shots7f P04: the footer itself stays */
	setStr(gNote, "setToolTip:", "Readings update every 2 seconds.");   /* UI round 7: the rate lives here, not in the footer */
}
/* 1529y (macOS 26 Tahoe): System Settings shows a legacy pane in a window whose title bar lies over the top of the
   content, which hid the header (the Simple view's first). From Darwin 25 the main view is TAHOE_PAD taller and its content
   starts that much lower (bounds origin; the view is flipped); tahoeTop() then measures how much of the view really is
   under the title bar (contentLayoutRect, 10.10+) and moves the content to just below it. Nothing changes before 25. */
#define TAHOE_PAD 32
static CGFloat gTopInset;
static void topInset(CGFloat t) {
	gTopInset = t;
	((void (*)(id, SEL, NSPoint))objc_msgSend)(gMain, S("setBoundsOrigin:"), (NSPoint){0, -t});
	mBool(gMain, "setNeedsDisplay:", 1);
}
static void tahoeTop(void) {
	if (liveDarwin() < 25 || !gMain)
		return;
	id w = m0(gMain, "window"), sv = m0(gMain, "superview");
	if (!w || !sv || !responds(w, "contentLayoutRect"))
		return;
	NSRect lr = ((NSRect (*)(id, SEL))objc_msgSend_stret)(w, S("contentLayoutRect"));
	NSRect fr = ((NSRect (*)(id, SEL))objc_msgSend_stret)(gMain, S("frame"));
	NSRect inW = ((NSRect (*)(id, SEL, NSRect, id))objc_msgSend_stret)(sv, S("convertRect:toView:"), fr, (id)0);
	CGFloat over = inW.origin.y + inW.size.height - (lr.origin.y + lr.size.height);
	if (over < 0)
		over = 0;
	if (over > 120 || (over > gTopInset - 0.5 && over < gTopInset + 0.5))
		return;
	topInset(over);
}
static id loadMainView(id self, SEL _cmd) {
	gSelf = self;
	mon_pref_hook = panePrefPost;
	gUi7iOn = 1;                                   /* ui7i */
	int tahoe = liveDarwin() >= 25;                /* 1529y */
	id view = flipView(R(0, 0, PANE_W, PANE_H + (tahoe ? TAHOE_PAD : 0)));
	/* header: the owner's Acer laptop icon at 96 points, name, hardware / OS / EFI lines and a live status line */
	mon_sysinfo(&gSys);
	/* the laptop the EFI profile names (NVRAM acer5920g-model) or the PCI ids show; the 5920G keeps the owner's icon,
	   the other models get a drawn generic laptop (mon_draw.c), a real Mac or a PC with no laptop profile the system's
	   computer icon (26 Nov: headerImage(), also used by the preview) */
	CGFloat tx = 126;
	gHdrPic = keep(mRect(m0(C("NSImageView"), "alloc"), "initWithFrame:", R(16, 8, 96, 96)));
	mLong(gHdrPic, "setImageScaling:", C("NSAnimationContext") ? 3 : 0);         /* proportionally up or down */
	m1(view, "addSubview:", gHdrPic);
	m0(gHdrPic, "release");
	headerIcon();
	/* UI round 7: the machine as one bold-small heading, the rest in the secondary text colour, system font sizes. Widths
	   are set below, once the controls on the right are sized to their titles (hdrFit) */
	gNameLine = keep(label(view, R(tx, 17, 300, 22), "", 11.0, 1, uiTextColor(), 0));   /* 7b: 17 pt (on request) */
	gHwLine = keep(label(view, R(tx, 42, 300, 16), "", 11.0, 0, uiSecondaryColor(), 0));
	gOsLine = keep(label(view, R(tx, 57, 300, 16), "", 11.0, 0, uiSecondaryColor(), 0));
	gEfiLine = keep(label(view, R(tx, 72, 300, 16), "", 11.0, 0, uiSecondaryColor(), 0));
	gStatLine = keep(label(view, R(tx, 87, 300, 16), "", 11.0, 0, uiSecondaryColor(), 0));
	m1(gNameLine, "setFont:", mFloat(C("NSFont"), "boldSystemFontOfSize:", 17.0));
	m1(gHwLine, "setFont:", uiFont(UI_SMALL));
	m1(gOsLine, "setFont:", uiFont(UI_SMALL));
	m1(gEfiLine, "setFont:", uiFont(UI_SMALL));
	m1(gStatLine, "setFont:", uiFont(UI_SMALL));
	gHdrX = tx;

	gMain = keep(view);
	gMainV = gMain;
	if (tahoe)
		topInset(TAHOE_PAD);                       /* 1529y: under the title bar until tahoeTop() measures it */
	{
		static const char *modes[3] = {"Full View", "Simple View", "Debug View"};   /* ui7m-b2: Debug + Preview in every copy */
		gModePopup = popup(view, R(PANE_W - 132, 14, 116, 24), modes, 3, "modePick:", 0);
		setStr(gModePopup, "setToolTip:", "Full View has a tab for each part. Simple View fits the essentials on one page.");   /* r1 */
		gMode = mon_pref_get_int("PaneView", 0, 2, mon_pref_get_int("PaneSimple", 0, 1, 0));
		mLong(gModePopup, "selectItemAtIndex:", gMode);
		/* 2.9.6: Settings... just above the tab bar, on the right */
		/* UI round 7: a "Settings..." button inside a settings pane named nothing; it says what it opens now */
		char st[64];
		snprintf(st, sizeof(st), "%s\xE2\x80\xA6", sheetName());
		gSheetBtn = button(view, R(PANE_W - 132, HEAD_H - 28, 116, 24), st, "settingsOpen:", 0);
		setStr(gSheetBtn, "setToolTip:", cap(MON_CAP_HACK) ? "Choose the menu bar icon, on-screen display and launch keys." :
			"Choose the menu bar icon and on-screen display.");
	}
	{   /* 2.9: Preview (Debug view) and the shield that makes a preview read-only. 26 Nov: made-up machines, with
		   "Custom Preview..." at the bottom of the menu (machine, OS, EFI config, scenario) */
		/* 2.9.4 (26 Nov shots): label + 250 pt menu lay over the hardware and OS lines. Now a menu as wide as the view menu,
		   right under it, clear of the header text; the name line says "<laptop> · preview" while one is shown */
		snprintf(gLiveName, sizeof(gLiveName), "%s", thisName(0));   /* shots7f P14: this machine's own name, not a preview's */
		/* r1 (pane-old#18): no 10 pt "Preview" caption under it: the name line says "<machine> · preview" and the first item
		   is this machine's own name (gLayoutLabel stays nil; showMode()'s message to it does nothing) */
		gLayoutPopup = popup(view, R(PANE_W - 132, 42, 116, 24), 0, 0, "layoutPick:", 0);
		for (int i = 0; i < PV_N; i++) {
			popupAdd(gLayoutPopup, i ? kPvMach[i].menu : gLiveName, i);   /* shots7f P14: "This Mac" on a real Mac */
			if (i == 0)
				popupSep(gLayoutPopup);
		}
		popupSep(gLayoutPopup);
		popupAdd(gLayoutPopup, "Custom Preview\xE2\x80\xA6", PV_CUSTOM);
		pvMenuSync();
		fitAtLeast(gLayoutPopup, 1);               /* UI round 7: the longest machine name uncut */
		char tt[160];
		snprintf(tt, sizeof(tt), "Shows the pane as it looks on another machine, with made-up readings. Pick %s to end it.", gLiveName);   /* r1 */
		setStr(gLayoutPopup, "setToolTip:", tt);
		gShield = keep(mRect(m0(C(objc_getClass("Acer5920GShield") ? "Acer5920GShield" : "NSButton"), "alloc"), "initWithFrame:",
			R(TAB_X + 2, HEAD_H + 30, TAB_W - 4, TAB_H - 34)));
		mBool(gShield, "setBordered:", 0);
		mBool(gShield, "setTransparent:", 1);
		setStr(gShield, "setTitle:", "");
		mBool(gShield, "setHidden:", 1);   /* sel-ok: gShield is an NSButton (or its subclass): NSView setHidden: is 10.3 */
	}
	showMode(gMode);                               /* shieldPlace(): after the views' containers, on top of the tab contents */
	hdrFit();                                      /* UI round 7 */

	gNote = keep(label(view, R(22, PANE_H - 31, PANE_W - 44, 29), "", 11.0, 0, uiSecondaryColor(), 0));   /* missed-1 */
	m1(gNote, "setFont:", uiFont(UI_SMALL));
	mLong(m0(gNote, "cell"), "setLineBreakMode:", 0);   /* UI round 7: a long message wraps to a second line */
	mBool(m0(gNote, "cell"), "setWraps:", 1);
	footerLine();                                  /* 1529y: the bundle's own version, by tier */
	ui7iFooter(view);                              /* ui7i: Show unavailable options */


	uiCtlCompact(view);                            /* ctl7f: 26 keeps the 1280x800 fit */
	m1(self, "setMainView:", view);
	m0(self, "mainViewDidLoad");
	m0(view, "release");                           /* NSPreferencePane holds it (setMainView:) */
	return view;
}

static void hdrFit(void) {
	CGFloat r = PANE_W - 16;
	id c[3] = {gModePopup, gLayoutPopup, gSheetBtn};
	{   /* r1 (pane-old#18): those showing share one left edge and one width, the widest one's own (the preview pop-up's
		   while it shows, 116 pt otherwise) */
		static CGFloat w0[3];                      /* each control's width as it was built */
		CGFloat w = 0;
		int on[3];
		for (int i = 0; i < 3; i++) {
			on[i] = c[i] && !((BOOL (*)(id, SEL))objc_msgSend)(c[i], S("isHidden"));   /* sel-ok: two pop-ups and a button: NSView isHidden is 10.3 */
			if (c[i] && w0[i] <= 0)
				w0[i] = uiFrame(c[i]).size.width;
			if (on[i] && w0[i] > w)
				w = w0[i];
		}
		for (int i = 0; i < 3; i++)
			if (on[i]) {
				NSRect f = uiFrame(c[i]);
				f.origin.x = PANE_W - 16 - w;
				f.size.width = w;
				mRect(c[i], "setFrame:", f);
			}
	}
	for (int i = 0; i < 3; i++)                    /* only those showing (Preview is Debug view's) */
		if (c[i] && !((BOOL (*)(id, SEL))objc_msgSend)(c[i], S("isHidden")) && uiFrame(c[i]).origin.x < r)   /* sel-ok: c[] holds two pop-ups and a button: NSView isHidden is 10.3 */
			r = uiFrame(c[i]).origin.x;
	if (gSheetBtn) {                               /* the button's right edge on the pop-ups' */
		NSRect b = uiFrame(gSheetBtn);
		b.origin.x = PANE_W - 16 - b.size.width;
		mRect(gSheetBtn, "setFrame:", b);
		if (b.origin.x < r)
			r = b.origin.x;
	}
	id l[5] = {gNameLine, gHwLine, gOsLine, gEfiLine, gStatLine};
	for (int i = 0; i < 5; i++) {
		if (!l[i])
			continue;
		NSRect f = uiFrame(l[i]);
		f.size.width = r - 10 - f.origin.x;
		mRect(l[i], "setFrame:", f);
	}
	headerLines();
}
/* 1529y (A-APP-9): the notices after which the window may show again (object nil: System Preferences' own windows) */
static void paneWake(id self, SEL _cmd, id note) {
	if (gCam9M >= 0 && !paneSeen())                /* c9: hidden, minimized or covered */
		cam9Stop();
	if (!gTimerWanted || !gAsleep || !paneSeen())
		return;
	gAsleep = 0;
	refresh(self, 0, 0);
	timerStart(self);
}
/* the display and the machine each have their own flag: a wake of the machine (a dark wake too) does not restart the
   refresh while the display still sleeps; only the notice that clears the last flag does */
static void paneScreens(id self, SEL _cmd, id note) {
	id nm = note ? m0(note, "name") : 0;
	const char *u = nm ? ((const char *(*)(id, SEL))objc_msgSend)(nm, S("UTF8String")) : 0;
	if (!u)
		return;
	int *f = strstr(u, "Screens") ? &gDispOff : strstr(u, "Session") ? &gSessOff : &gSysOff, off = strstr(u, "Sleep") || strstr(u, "Resign");
	*f = off;
	if (off) {
		cam9Stop();
		if (gTimer) {
			timerStop();
			gAsleep = 1;
		}
		return;
	}
	if (!gDispOff && !gSysOff && !gSessOff)
		paneWake(self, _cmd, note);
}
static void wakeWatch(id self, int on) {
	static const char *const nm[] = {"NSApplicationDidUnhideNotification", "NSApplicationDidBecomeActiveNotification",
		"NSWindowDidDeminiaturizeNotification", "NSWindowDidBecomeKeyNotification", "NSWindowDidBecomeMainNotification",
		"NSWindowDidChangeOcclusionStateNotification",   /* 10.9 and later, never posted before */
		"NSWindowDidMiniaturizeNotification", "NSApplicationDidHideNotification"};   /* c9 */
	static CFStringRef n[8];
	static int watching;
	id nc = m0(C("NSNotificationCenter"), "defaultCenter");
	if (!nc || on == watching)
		return;
	watching = on;
	id wc = m0(m0(C("NSWorkspace"), "sharedWorkspace"), "notificationCenter");
	if (!on) {
		m1(nc, "removeObserver:", self);
		if (wc)
			m1(wc, "removeObserver:", self);
		return;
	}
	ddcPaneWatch(self);                            /* ddc1: the bus is held at sleep and user switching (review L5) */
	{   /* UI round 7: no refresh while the display sleeps (10.6+) or the machine sleeps (every OS X) */
		static const char *const wn[6] = {"NSWorkspaceScreensDidSleepNotification", "NSWorkspaceScreensDidWakeNotification",
			"NSWorkspaceWillSleepNotification", "NSWorkspaceDidWakeNotification",
			"NSWorkspaceSessionDidResignActiveNotification", "NSWorkspaceSessionDidBecomeActiveNotification"};   /* c7: 10.3+ */
		static CFStringRef w[6];
		for (int i = 0; wc && i < 6; i++) {
			if (!w[i])
				w[i] = CFStringCreateWithCString(0, wn[i], kCFStringEncodingUTF8);
			if (w[i])
				((void (*)(id, SEL, id, SEL, id, id))objc_msgSend)(wc, S("addObserver:selector:name:object:"), self,
					S("paneScreens:"), (id)w[i], (id)0);
		}
	}
	for (int i = 0; i < 8; i++) {
		if (!n[i])
			n[i] = CFStringCreateWithCString(0, nm[i], kCFStringEncodingUTF8);   /* kept: the centre holds on to the name */
		if (n[i])
			((void (*)(id, SEL, id, SEL, id, id))objc_msgSend)(nc, S("addObserver:selector:name:object:"), self, S("paneWake:"),
				(id)n[i], (id)0);
	}
}
static CGFloat gTigerGrow;                         /* tigerw1: points added to Tiger's System Preferences window */
static void tigerWiden(id self, int on) {          /* tigerw1: Tiger's window is 75 pt narrower than the 668 pane */
	if (liveDarwin() != 8)
		return;
	id mv = m0(self, "mainView");
	id win = mv ? m0(mv, "window") : 0, sup = mv ? m0(mv, "superview") : 0;
	if (!win || !sup)
		return;
	NSRect f = uiFrame(win);
	if (on) {
		CGFloat have = uiFrame(sup).size.width;
		if (gTigerGrow > 0 || have <= 0 || have >= PANE_W)
			return;
		gTigerGrow = PANE_W - have;
		f.origin.x -= (CGFloat)(int)(gTigerGrow / 2);
		f.size.width += gTigerGrow;
	} else {
		if (gTigerGrow <= 0)
			return;
		f.origin.x += (CGFloat)(int)(gTigerGrow / 2);
		f.size.width -= gTigerGrow;
		gTigerGrow = 0;
	}
	((void (*)(id, SEL, NSRect, BOOL))objc_msgSend)(win, S("setFrame:display:"), f, (BOOL)1);
	if (on) {                                      /* the pane at the left edge of the wider content */
		NSRect m = uiFrame(mv);
		m.origin.x = 0;
		mRect(mv, "setFrame:", m);
	}
}

static void didSelect(id self, SEL _cmd) {
	tigerWiden(self, 1);                           /* tigerw1 */
	mon_sysinfo(gPreview ? &gSysLive : &gSys);     /* SMC5920G may have loaded / been replaced since the pane was built */
	headerLines();
	tahoeTop();                                    /* 1529y */
	mon_bright_again();                            /* bri7e: each pane open looks for the brightness again */
	refresh(self, 0, 0);
	efiShow();                                     /* 3.4.5 */
	optWatch(1);                                   /* 7b */
	gTimerWanted = 1;
	gAsleep = 0;
	gDispOff = gSysOff = gSessOff = 0;                        /* UI round 7: picked by hand, so the display is on */
	wakeWatch(self, 1);
	timerStart(self);
	paneOpenCheck(self);                            /* readings: opened from the menu bar app */
	podsOpenCheck(self);                            /* pods7j: PaneOpen = "airpods" (the AirPods menu item) */
	coolOpenCheck();                                /* ui7l: PaneOpen = "cooling" (the Fan menu) */
	nvOpenCheck();                                  /* nvweb: PaneOpen = "webdriver" */
	lpPaneShown();                                  /* lp7h: PaneOpen = "patches" (the menu app's notice); the tab reads again */
	static int permShown;                          /* perm7h: once per pane opening (host process), only when needed */
	if (!permShown && !gPreview && pw_missing(0)) {
		permShown = 1;
		pw_open("Something the AspireSMC tools need is switched off.");
	}
}

static void willUnselect(id self, SEL _cmd) { tigerWiden(self, 0); }   /* c7b P3: the view is still in its window here */
static void didUnselect(id self, SEL _cmd) {
	gTigerGrow = 0;                                /* tigerw1 */
	gEfiListed = 0;                                /* 3.4.5: read the EFI list again next time */
	shareUnselect();                               /* 7d */
	fxUnselect();                                  /* c19 */
	lpUnselect();                                  /* lp7h */
	ddcPaneClose();                                /* ddc1: the DDC worker ends with the pane */
	cam9Stop();
	d7KeepDone(1);                                 /* keep17: closing the pane keeps the size that was picked */
	optWatch(0);                                   /* 7b */
	gTimerWanted = 0;
	gAsleep = 0;
	wakeWatch(self, 0);
	timerStop();
}

__attribute__((constructor)) static void registerPane(void) {
	if (objc_getClass("Acer5920GPane"))
		return;
	Class super = (Class)objc_getClass("NSPreferencePane");
	Class nsview = (Class)objc_getClass("NSView");
	if (!super || !nsview)
		return;
	if (!objc_getClass("Acer5920GFlip")) {
		Class f = newClass(nsview, "Acer5920GFlip");
		if (f) {
			addMethod(f, S("isFlipped"), (IMP)yes, "c@:");
			addMethod(f, S("viewDidChangeEffectiveAppearance"), (IMP)flipAppearance, "v@:");   /* 10.14 */
			doneClass(f);
		}
	}
	if (!objc_getClass("Acer5920GGraph")) {
		Class g = newClass(nsview, "Acer5920GGraph");
		if (g) {
			addMethod(g, S("drawRect:"), (IMP)graphDraw, "v@:" RECT_ENC);
			doneClass(g);
		}
	}
	{                                              /* c24: the readings' rows */
		Class rr = (Class)objc_getClass("Acer5920GReadingRow");
		rddClass(rr ? rr : newClass(nsview, "Acer5920GReadingRow"), rr != 0);
	}
	if (!objc_getClass("Acer5920GTry")) {          /* graphs7b: Keyboard & Trackpad > Try It */
		Class t = newClass(nsview, "Acer5920GTry");
		if (t) {
			addMethod(t, S("drawRect:"), (IMP)inTryDraw, "v@:" RECT_ENC);
			addMethod(t, S("isFlipped"), (IMP)yes, "c@:");
			addMethod(t, S("acceptsFirstResponder"), (IMP)yes, "c@:");
			addMethod(t, S("acceptsFirstMouse:"), (IMP)yes, "c@:@");
			static const char *const dn[3] = {"mouseDown:", "rightMouseDown:", "otherMouseDown:"},
				*const up[3] = {"mouseUp:", "rightMouseUp:", "otherMouseUp:"};
			for (int i = 0; i < 3; i++) {
				addMethod(t, S(dn[i]), (IMP)inTryDown, "v@:@");
				addMethod(t, S(up[i]), (IMP)inTryUp, "v@:@");
			}
			addMethod(t, S("mouseDragged:"), (IMP)inTryDrag, "v@:@");
			addMethod(t, S("scrollWheel:"), (IMP)inTryScroll, "v@:@");
			addMethod(t, S("keyDown:"), (IMP)inTryKey, "v@:@");
			addMethod(t, S("flagsChanged:"), (IMP)inTryKey, "v@:@");
			addMethod(t, S("keyUp:"), (IMP)inTryKeyUp, "v@:@");
			doneClass(t);
		}
	}
	if (!objc_getClass("Acer5920GBar") && objc_getClass("NSLevelIndicator")) {   /* 1529s: the per-OS bars */
		Class b = newClass((Class)objc_getClass("NSLevelIndicator"), "Acer5920GBar");
		if (b) {
			addMethod(b, S("drawRect:"), (IMP)barDraw, "v@:" RECT_ENC);
			addMethod(b, S("isFlipped"), (IMP)yes, "c@:");
			addMethod(b, S("isOpaque"), (IMP)no, "c@:");
			addMethod(b, S("wantsUpdateLayer"), (IMP)no, "c@:");   /* review: a layer-backed window (10.14+) still calls drawRect: */
			static const char *const nudge[4] = {"updateCell:", "updateCellInside:", "drawCell:", "drawCellInside:"};
			for (int i = 0; i < 4; i++)                /* never the system's own bar over this one */
				addMethod(b, S(nudge[i]), (IMP)barNudge, "v@:@");
			doneClass(b);
		}
	}
	if (!objc_getClass("Acer5920GLevelCell") && objc_getClass("NSSliderCell")) {   /* podslook7b: the Adaptive Audio level */
		Class lc = newClass((Class)objc_getClass("NSSliderCell"), "Acer5920GLevelCell");
		if (lc) {
#ifdef __LP64__
			addMethod(lc, S("knobThickness"), (IMP)lvThick, "d@:");
#else
			addMethod(lc, S("knobThickness"), (IMP)lvThick, "f@:");
#endif
			addMethod(lc, S("barRectFlipped:"), (IMP)lvBar, RECT_ENC "@:c");
			addMethod(lc, S("knobRectFlipped:"), (IMP)lvKnob, RECT_ENC "@:c");
			addMethod(lc, S("drawBarInside:flipped:"), (IMP)lvDrawBar, "v@:" RECT_ENC "c");
			addMethod(lc, S("drawKnob:"), (IMP)lvDrawKnob, "v@:" RECT_ENC);
			doneClass(lc);
		}
	}
	{   /* 1529s: the cards and the AirPods drawing */
		static const char *const nm[3] = {"Acer5920GCard", "Acer5920GCardHi", "Acer5920GPodArt"};
		for (int i = 0; i < 3; i++)
			if (!objc_getClass(nm[i])) {
				Class k = newClass(nsview, nm[i]);
				if (!k)
					continue;
				addMethod(k, S("drawRect:"), i < 2 ? (IMP)cardDraw : (IMP)podArtDraw, "v@:" RECT_ENC);
				if (i < 2)                         /* shots7f (lesson 13): drawn again in the window's appearance */
					addMethod(k, S("viewDidMoveToWindow"), (IMP)cardColours, "v@:");
				addMethod(k, S("isFlipped"), (IMP)yes, "c@:");
				doneClass(k);
			}
	}
	if (!objc_getClass("Acer5920GShield")) {           /* 26 Nov: the preview's shield (page switches let through) */
		Class sh = newClass((Class)objc_getClass("NSButton"), "Acer5920GShield");
		if (sh) {
			addMethod(sh, S("hitTest:"), (IMP)shieldHit, "@@:" POINT_ENC);
			doneClass(sh);
		}
	}
	Class c = newClass(super, "Acer5920GPane");
	if (!c)
		return;
	addMethod(c, S("loadMainView"), (IMP)loadMainView, "@@:");
	addMethod(c, S("didSelect"), (IMP)didSelect, "v@:");
	addMethod(c, S("willUnselect"), (IMP)willUnselect, "v@:");
	addMethod(c, S("didUnselect"), (IMP)didUnselect, "v@:");
	addMethod(c, S("ui7iAll:"), (IMP)ui7iAll, "v@:@");   /* ui7i */
	addMethod(c, S("ui7iStartApp:"), (IMP)ui7iStartApp, "v@:@");
	addMethod(c, S("tabView:didSelectTabViewItem:"), (IMP)efiTab, "v@:@@");   /* 3.4.5: the tab views' delegate */
	static const struct { const char *sel; IMP imp; } m[] = {
		{"refresh:", (IMP)refresh}, {"fanPick:", (IMP)fanPick}, {"coolPick:", (IMP)coolPick}, {"wifi:", (IMP)wifi}, {"bt:", (IMP)bt},
		{"brightness:", (IMP)brightness}, {"ledPick:", (IMP)ledPick}, {"pinPick:", (IMP)pinPick}, {"sysInfo:", (IMP)sysInfo}, {"xpsOpen:", (IMP)xpsOpen},
		{"swUpdate:", (IMP)swUpdate}, {"installEfi:", (IMP)installEfi}, {"collectLogs:", (IMP)collectLogs}, {"logKindPick:", (IMP)logKindPick},
		{"usbMaker:", (IMP)usbMaker}, {"permWin:", (IMP)permWin}, {"xApps:", (IMP)xApps}, {"wfhOpen:", (IMP)wfhOpen}, {"biosOpen:", (IMP)biosOpen}, {"biosTg:", (IMP)biosTg}, {"biosPop:", (IMP)biosPop}, {"biosDone:", (IMP)biosDone}, {"vtdTg:", (IMP)vtdTg}, {"vtdRst:", (IMP)vtdRst}, {"vlgTg:", (IMP)vlgTg}, {"mountEfi:", (IMP)mountEfi}, {"efiPick:", (IMP)efiPick}, {"osdToggle:", (IMP)osdToggle}, {"iconPick:", (IMP)iconPick},
		{"audDev:", (IMP)audDev}, {"audSrc:", (IMP)audSrc}, {"audVol:", (IMP)audVol}, {"audBal:", (IMP)audBal}, {"audMute:", (IMP)audMute},
		{"audRate:", (IMP)audRate}, {"audThru:", (IMP)audThru}, {"vhChan:", (IMP)vhChan}, {"vhSlide:", (IMP)vhSlide}, {"vhMath:", (IMP)vhMath},
		{"modePick:", (IMP)modePick}, {"layoutPick:", (IMP)layoutPick}, {"subPick:", (IMP)subPick}, {"podsPick:", (IMP)podsPick},
		{"sdOpen:", (IMP)sdOpenP}, {"sdEject:", (IMP)sdEjectP},
		{"sysSeg:", (IMP)sysSeg}, {"subSeg:", (IMP)subSeg}, {"cdChange:", (IMP)cdChange}, {"cdPick:", (IMP)cdPick},   /* ui7l */ {"d7ResPick:", (IMP)d7ResPick}, {"d7Keep:", (IMP)d7Keep}, {"d7Back:", (IMP)d7Back}, {"d7Eject:", (IMP)d7Eject}, {"d7Report:", (IMP)d7Report}, {"d7RefreshT:", (IMP)d7RefreshT}, {"d7Settings:", (IMP)d7Settings}, {"d7Detect:", (IMP)d7Detect}, {"d7Mirror:", (IMP)d7Mirror}, {"d7Hi:", (IMP)d7Hi}, {"gckPick:", (IMP)gckPick}, {"ddcSl:", (IMP)ddcSl}, {"ddcPick:", (IMP)ddcPick}, {"ddcMuteP:", (IMP)ddcMuteP}, {"ddcInP:", (IMP)ddcInP}, {"ddcPreP:", (IMP)ddcPreP}, {"ddcSync:", (IMP)ddcSync}, {"ddcOnP:", (IMP)ddcOnP}, {"ddcSoft:", (IMP)ddcSoft}, {"ddcNote:", (IMP)ddcNote},   /* ddc1 */ {"tp7Row:", (IMP)tp7Row}, {"kb7Row:", (IMP)kb7Row}, {"cam7Row:", (IMP)cam7Row}, {"cam7Reset:", (IMP)cam7Reset}, {"cam7Booth:", (IMP)cam7Booth}, {"cam9Toggle:", (IMP)cam9Toggle},   /* c9 */ {"cam7Copy:", (IMP)cam7Copy}, {"lfPt:", (IMP)lfPt}, {"lfAdd:", (IMP)lfAdd}, {"lfDel:", (IMP)lfDel}, {"lfApply:", (IMP)lfApply}, {"lfMode:", (IMP)lfMode}, {"lfKeep:", (IMP)lfKeep}, {"inStrip:", (IMP)inStrip},   /* ui7m */ {"inAdvSeg:", (IMP)inAdvSeg}, {"inKbAdv:", (IMP)inKbAdv}, {"inTpAdv:", (IMP)inTpAdv}, {"inAdvDone:", (IMP)inAdvDone}, {"inPointer:", (IMP)inPointer},   /* ui7j */
		{"tchCheck:", (IMP)tchCheck}, {"tchPop:", (IMP)tchPop}, {"tchSlide:", (IMP)tchSlide}, {"tchReset:", (IMP)tchReset}, {"tchOpen:", (IMP)tchOpen},   /* touch1 */
		{"inCheck:", (IMP)inCheck}, {"inPop:", (IMP)inPop}, {"inField:", (IMP)inField},
		{"inSwipe:", (IMP)inSwipe}, {"inLearn:", (IMP)inLearn}, {"inLearnTick:", (IMP)inLearnTick}, {"inMapAdd:", (IMP)inMapAdd},
		{"inMapRemove:", (IMP)inMapRemove}, {"inReset:", (IMP)inReset}, {"vhCopy:", (IMP)vhCopy}, {"inOpenTrackpad:", (IMP)inOpenTrackpad}, {"inSeg:", (IMP)inSeg},
		{"inNoop:", (IMP)inNoop}, {"fadePick:", (IMP)fadePick}, {"cpuNameSet:", (IMP)cpuNameSet}, {"settingsOpen:", (IMP)settingsOpen}, {"settingsDone:", (IMP)settingsDone},
		{"sheetSeg:", (IMP)sheetSeg}, {"rdMaster:", (IMP)rdMaster}, {"rdCompact:", (IMP)rdCompactT}, {"rdLook:", (IMP)rdLookPick},
		{"rdShow:", (IMP)rdShowT}, {"rdStyle:", (IMP)rdStyleT}, {"rdLabel:", (IMP)rdLabelT}, {"rdUp:", (IMP)rdUpT},
		{"awGo:", (IMP)awGoT}, {"awStop:", (IMP)awStopT}, {"awLen:", (IMP)awLenT}, {"awOpt:", (IMP)awOptT}, {"awBat:", (IMP)awBatT},
		{"awCup:", (IMP)awCupT},                                                                             /* Keep Awake */
		{"rdDown:", (IMP)rdDownT}, {"rdSep:", (IMP)rdSepT},                                                     /* readings, 9 Dec */
		{"keyPick:", (IMP)keyPick}, {"keyReset:", (IMP)keyReset},
		{"lapPerf:", (IMP)lapPerf}, {"lapChg:", (IMP)lapChg}, {"hxCarePick:", (IMP)hxCarePick}, {"lapCheck:", (IMP)lapCheck}, {"lapKbd:", (IMP)lapKbd},
		{"hxPolPick:", (IMP)hxPol}, {"hxFanAuto:", (IMP)hxFanAuto}, {"hxFanSlide:", (IMP)hxFanSpeed}, {"hxTab:", (IMP)hxTab},   /* hpx7g */
		{"podsOpt:", (IMP)podsOpt}, {"sndSeg:", (IMP)sndSeg}, {"powSeg:", (IMP)powSeg}, {"podsShare:", (IMP)podsShare}, {"podsBt:", (IMP)podsBt}, {"podsRename:", (IMP)podsRename},   /* 2.9.8 */
		{"podsLink:", (IMP)podsLink}, {"podsFlush:", (IMP)podsFlush}, {"podsModeSeg:", (IMP)podsModeSeg}, {"podsVol:", (IMP)podsVol},   /* pods7j */   /* 1529s */
		{"paneWake:", (IMP)paneWake}, {"paneScreens:", (IMP)paneScreens},                  /* 1529y */
		{"pvSheetMach:", (IMP)pvSheetMach}, {"pvSheetCancel:", (IMP)pvSheetCancel}, {"pvSheetGo:", (IMP)pvSheetGo},   /* 26 Nov */
		{"shareThread:", (IMP)shareThread}, {"efiBgThread:", (IMP)efiBgThread}, {"efiBgDone:", (IMP)efiBgDone}, {"shareLine:", (IMP)shareLineM}, {"shareDev:", (IMP)shareDev},     /* 7d */
		{"shareFrom:", (IMP)shareFrom}, {"shareTo:", (IMP)shareTo}, {"shareCancel:", (IMP)shareCancel}, {"shareGo:", (IMP)shareGo},
	};
	for (size_t i = 0; i < sizeof(m) / sizeof(m[0]); i++)
		addMethod(c, S(m[i].sel), m[i].imp, "v@:@");
	lpRegister(c);                                 /* lp7h */
	nvRegister(c);                                 /* nvweb */
	fxRegister(c);                                 /* c19 */
	airRegister(c);                                /* c20 */
	doneClass(c);
}
