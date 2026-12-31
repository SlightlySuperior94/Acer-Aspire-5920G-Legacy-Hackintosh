/* pane_ddc.inc - Devices > Displays: "Monitors & TVs", external screens over DDC/CI (ddc1, 17 Dec 2026).
   Owner 17 Dec: "full DDC/CI and monitor/tv control ... include advanced controls on the prefpane display tabs ...
   volume and contrast control for tvs and monitors also in pane tab". ../common/ddc_core.c does the bus work on its
   own thread; this card only reads its copy (ddc_get) and queues changes (ddc_set), so nothing here waits for a screen.
   One card across both columns under the Displays cards:
     left:  Screen (pop-up, when more than one), Brightness, Contrast, Volume + Mute
     right: Input (the screen's own list), and in Full / Debug view Picture (colour preset), Sharpness, Red / Green /
            Blue; "Follow the built-in brightness" (pref DDCSync, the menu app does it), "Dim in software"
            (DDCSoftDim: Never / When the screen can't / Always), and a line saying how the screen is reached.
   A control the screen does not list in its capabilities is greyed (not hidden: the rows stay where they are). A screen
   that never answers keeps working sliders (what was sent is shown; brightness falls back to software dimming).
   The worker starts when this page is first built and stops when the pane closes (ddcPaneClose from didUnselect).
   Included after pane_dev7m.inc; ddcCard(v) at the end of tabDisplays, ddcPaneRefresh() from dev7mRefresh. */
#include "../common/ddc_core.h"

enum { DDC_P_BRIGHT, DDC_P_CONTRAST, DDC_P_VOLUME, DDC_P_SHARP, DDC_P_RED, DDC_P_GREEN, DDC_P_BLUE, DDC_P_N };
static const int kDdcPSlot[DDC_P_N] = {DDC_BRIGHT, DDC_CONTRAST, DDC_VOLUME, DDC_SHARP, DDC_RED, DDC_GREEN, DDC_BLUE};
static id gDdcPick[3], gDdcSl[3][DDC_P_N], gDdcPct[3][DDC_P_N], gDdcMute[3], gDdcIn[3], gDdcPre[3], gDdcSync[3],
	gDdcSoft[3], gDdcInfo[3], gDdcNone[3], gDdcViews[3][64];
static int gDdcViewN[3], gDdcShown[3] = {-1, -1, -1};   /* the card's views: shown while there is an external screen */
static int gDdcSel, gDdcPGen = -1, gDdcStarted, gDdcInCodes[3][16], gDdcInN[3], gDdcPickN[3] = {-1, -1, -1};
static double gDdcPHold;
static uint32_t gDdcSelId;                        /* v9 (R8): the display the controls show, not its place in the list */
static int ddcPSel(void) { return gDdcSelId ? ddc_index_of(gDdcSelId) : -1; }   /* -1: gone, ignored by ddc_get / ddc_set */
static const int kDdcPre[] = {0x01, 0x02, 0x04, 0x05, 0x06, 0x08, 0x0B};
static const char *const kDdcPreName[] = {"sRGB", "Native", "Warm (5000 K)", "Daylight (6500 K)", "Cool (7500 K)",
	"Cold (9300 K)", "Your own (User 1)"};

static void ddcPaneRefresh(void);
static void ddcPageFit(int m);
/* v9 (review L5): no bus traffic while the display or the machine sleeps, or another user is at the screen. One owner of
   the hold: each reason has its bit, the bus is free when none is left. */
enum { DDC_OFF_DISPLAY = 1, DDC_OFF_SLEEP = 2, DDC_OFF_USER = 4 };
static int gDdcOff, gDdcWaitMs;
static double gDdcQuiet;                           /* v11 (A10-5): no bus traffic before this */
/* v11 (P1): the ms left of the quiet time after a wake, also one this pane did not see (it was not the one shown) */
static int ddcLeft(void) {
	double now = CFAbsoluteTimeGetCurrent(), left = gDdcQuiet - now;
	struct { long s; int us; int pad; } wt = {0, 0, 0};
	size_t n = sizeof wt;
	if (left > 6.0) left = 0;                      /* the clock was changed */
	if (sysctlbyname("kern.waketime", &wt, &n, 0, 0) == 0 && wt.s > 0) {
		double since = now - ((double)wt.s + wt.us / 1e6 - 978307200.0);
		if (since >= 0 && 6.0 - since > left) left = 6.0 - since;
	}
	return left > 0 ? (int)(left * 1000.0) : 0;
}
/* v11 (P2): CGDisplayRegisterReconfigurationCallback: a monitor plugged in or removed while the pane is open */
static void ddcReconfP(uint32_t display, uint32_t flags, void *info) {
	if (!(flags & 1) && gDdcStarted && !gDdcOff) ddc_rescan(2500);   /* after the change */
}
static int ddcOnConsole(void) {                    /* 1 at the screen (or unknown); as the menu app's fusOnConsole */
	CFDictionaryRef (*cp)(void) = (CFDictionaryRef (*)(void))dlsym((void *)-2, "CGSessionCopyCurrentDictionary");
	CFDictionaryRef d = cp ? cp() : 0;
	CFStringRef k = CFStringCreateWithCString(0, "kCGSSessionOnConsoleKey", kCFStringEncodingUTF8);
	CFTypeRef v = d && k ? CFDictionaryGetValue(d, k) : 0;
	int on = v && CFGetTypeID(v) == CFBooleanGetTypeID() ? CFBooleanGetValue((CFBooleanRef)v) != 0 : 1;
	if (k) CFRelease(k);
	if (d) CFRelease(d);
	return on;
}
static void ddcOffSet(int bit, int on, int waitMs) {
	int was = gDdcOff;
	gDdcOff = on ? was | bit : was & ~bit;
	if (!on && (was & bit) && waitMs > gDdcWaitMs) gDdcWaitMs = waitMs;
	if (gDdcOff && !was && gDdcStarted) ddc_pause(-1);
	if (!gDdcOff && was) {
		int left = ddcLeft();                      /* a user switch never cuts the wait after a wake */
		if (left > gDdcWaitMs) gDdcWaitMs = left;
		gDdcQuiet = CFAbsoluteTimeGetCurrent() + gDdcWaitMs / 1000.0;
		if (gDdcStarted) { ddc_pause(gDdcWaitMs); ddc_rescan(gDdcWaitMs); }
		gDdcWaitMs = 0;
	}
}
static void ddcPaneStart(void) {
	if (gDdcStarted || gPreview || !mon_pref_get_int("DDCOn", 0, 1, 1))
		return;
	ddc_set_nogamma(1);                            /* the menu app owns the gamma (it lasts after this pane closes) */
	ddc_pause(gDdcOff || !ddcOnConsole() ? -1 : ddcLeft());   /* before the worker exists: a background session sends nothing */
	if (ddc_start(0) == 0) {
		static int watching;
		gDdcStarted = 1;
		if (!watching) {
			int (*reg)(void (*)(uint32_t, uint32_t, void *), void *) =
				(int (*)(void (*)(uint32_t, uint32_t, void *), void *))dlsym((void *)-2, "CGDisplayRegisterReconfigurationCallback");
			watching = 1;                          /* sym-ok: 10.3+, NULL-checked; once, the pane's code is never unloaded */
			if (reg) reg(ddcReconfP, 0);
		}
		ddc_set_softdim(mon_pref_get_int("DDCSoftDim", 0, 2, 1));
	}
}
static void ddcPaneClose(void) { if (gDdcStarted) { ddc_stop(); gDdcStarted = 0; } }
/* c7b (M2 / P2): "Control external screens" in More Displays, always there; the menu app reads it from the same post */
static id gDdcSw[3];
static void ddcSwitch(id v, NSRect r, int m) {
	gDdcSw[m] = keep(check(v, r, "Control external screens", "ddcOnP:", 0));
	setStr(gDdcSw[m], "setToolTip:", "Sets a monitor\xE2\x80\x99s or TV\xE2\x80\x99s brightness, sound and input from here. Off: it is left alone.");
	mLong(gDdcSw[m], "setState:", mon_pref_get_int("DDCOn", 0, 1, 1));   /* sel-ok: check() control, setState: 10.0 / NSSwitch 10.15 */
	mBool(gDdcSw[m], "setEnabled:", !gPreview);    /* sel-ok: check() control: NSControl setEnabled: 10.0 */
}
static void ddcOnP(id self, SEL _cmd, id sender) {
	int on = mGetLong(sender, "state") != 0;       /* sel-ok: check(): NSSwitch (10.15) or NSButton (10.0) */
	if (gPreview) return;
	mon_pref_set_int("DDCOn", on);
	mon_pref_written();
	if (on) ddcPaneStart(); else ddcPaneClose();
	for (int m = 0; m < 3; m++) if (gDdcSw[m]) mLong(gDdcSw[m], "setState:", on);   /* sel-ok: as ddcSwitch */
	gDdcPGen = -1;
	gDdcPHold = 0;
	ddcPaneRefresh();
}
static void ddcNote(id self, SEL _cmd, id note) {
	id nm = note ? m0(note, "name") : 0;
	const char *u = nm ? ((const char *(*)(id, SEL))objc_msgSend)(nm, S("UTF8String")) : 0;
	if (!u) return;
	if (strstr(u, "Session")) ddcOffSet(DDC_OFF_USER, strstr(u, "Resign") != 0, 1500);
	else if (strstr(u, "Screens")) ddcOffSet(DDC_OFF_DISPLAY, strstr(u, "Sleep") != 0, 6000);
	else {
		int sleep = strstr(u, "WillSleep") != 0;
		ddcOffSet(DDC_OFF_SLEEP, sleep, 6000);     /* the framebuffers train their links first */
		if (!sleep) ddcOffSet(DDC_OFF_DISPLAY, 0, 6000);   /* v11 (P6): never left held by a missed screens-wake notice */
	}
}
/* from wakeWatch when the pane is shown; its removeObserver: when the pane goes covers these too */
static void ddcPaneWatch(id self) {
	static const char *const nm[6] = {"NSWorkspaceScreensDidSleepNotification", "NSWorkspaceScreensDidWakeNotification",
		"NSWorkspaceWillSleepNotification", "NSWorkspaceDidWakeNotification",
		"NSWorkspaceSessionDidResignActiveNotification", "NSWorkspaceSessionDidBecomeActiveNotification"};
	static CFStringRef n[6];
	id wc = m0(m0(C("NSWorkspace"), "sharedWorkspace"), "notificationCenter");
	for (int i = 0; wc && i < 6; i++) {
		if (!n[i]) n[i] = CFStringCreateWithCString(0, nm[i], kCFStringEncodingUTF8);   /* kept: the centre holds on to it */
		if (n[i])
			((void (*)(id, SEL, id, SEL, id, id))objc_msgSend)(wc, S("addObserver:selector:name:object:"), self,
				S("ddcNote:"), (id)n[i], (id)0);
	}
	gDdcOff = ddcOnConsole() ? 0 : DDC_OFF_USER;   /* opened by hand: awake and lit */
	gDdcWaitMs = 0;
	if (gDdcStarted) ddc_pause(gDdcOff ? -1 : ddcLeft());
	if (gDdcIn[0] || gDdcIn[1] || gDdcIn[2]) {     /* v10 (S2): the pane shown again with its card built: the worker too */
		ddcPaneStart();
		gDdcPGen = -1;
		ddcPaneRefresh();
	}
}

static CGFloat ddcSlRow(id v, CGFloat x, CGFloat y, const char *name, int p, int m) {
	label(v, R(x - 2, y + 4, 90, 17), rowName(name), 12.0, 0, uiRowLabelColor(), 0);
	gDdcSl[m][p] = slider(v, R(x + 90, y + 1, COL_W - 90 - 42, 21), 0, 100, "ddcSl:", p, 0);
	static const char *const tip[DDC_P_N] = {        /* r1; the volume's is set in ddcCard() */
		"Sets how bright the external screen is.", "Sets the external screen\xE2\x80\x99s own contrast.", 0, "The screen\xE2\x80\x99s own sharpness setting.",
		"The screen\xE2\x80\x99s red level. Changing it moves the colours away from the preset.",
		"The screen\xE2\x80\x99s green level. Changing it moves the colours away from the preset.",
		"The screen\xE2\x80\x99s blue level. Changing it moves the colours away from the preset."};
	if (tip[p])
		setStr(gDdcSl[m][p], "setToolTip:", tip[p]);
	gDdcPct[m][p] = keep(label(v, R(x + COL_W - 40, y + 4, 40, 17), DASH, 11.0, 0, uiSecondaryColor(), 2));
	return y + 28;
}
/* v11 (P7): the page is as tall as what it shows: without the card it does not scroll into empty space */
static id gDdcDoc[3], gDdcScr[3];
static CGFloat gDdcRoom[3], gDdcTop[3], gDdcFull[3];
static void ddcPageFit(int m) {
	if (!gDdcScr[m]) return;                       /* it fits as it is */
	CGFloat h = gDdcShown[m] == 1 ? gDdcFull[m] : gDdcTop[m] + 8 > gDdcRoom[m] ? gDdcTop[m] + 8 : gDdcRoom[m];
	((void (*)(id, SEL, NSSize))objc_msgSend)(gDdcDoc[m], S("setFrameSize:"), (NSSize){ui_rect(gDdcDoc[m], "frame").size.width, h});   /* sel-ok: flipView(): NSView 10.0 */
}
static void ddcScroll(id doc, id sv, CGFloat room) {   /* from subPage: this page scrolls */
	for (int m = 0; m < 3; m++)
		if (doc == gDdcDoc[m]) {
			gDdcScr[m] = sv;
			gDdcRoom[m] = room;
			gDdcFull[m] = ui_rect(doc, "frame").size.height;   /* sel-ok: flipView(): NSView 10.0 */
			mBool(sv, "setAutohidesScrollers:", 1);   /* sel-ok: NSScrollView 10.3 */
			ddcPageFit(m);
		}
}
#define DDC_INFO_TIP "How this screen is reached and whether it answers."   /* r1 */
static void ddcCard(id v) {
	int m = (int)(gU - gUIs), full = m != 0;
	CGFloat y = subBottom(v) + 10, w = COL_R + COL_W - COL_L;
	gDdcDoc[m] = v;
	gDdcScr[m] = 0;
	gDdcTop[m] = y - 10;
	ddcPaneStart();
	id before = m0(m0(v, "subviews"), "copy");    /* to know which views are this card's */
	CGFloat yl = section(v, COL_L, y, "Monitors & TVs", MON_ICON_DISPLAY), yr = yl, xl = COL_L, xr = COL_R;
	gDdcNone[m] = keep(wrapped(v, R(xl - 2, yl, w, 32), gPreview ? "Preview: an external screen\xE2\x80\x99s controls show here." :
		"Plug in a monitor or TV to set its brightness, volume and input here."));
	static const char *const one[1] = {"\xE2\x80\x94"};
	gDdcPick[m] = popupRow(v, xl, yl, "Screen", (const char **)one, 1, "ddcPick:", 0);
	setStr(gDdcPick[m], "setToolTip:", "The external screen these controls change.");
	yl += 30;
	yl = ddcSlRow(v, xl, yl, "Brightness", DDC_P_BRIGHT, m);
	yl = ddcSlRow(v, xl, yl, "Contrast", DDC_P_CONTRAST, m);
	yl = ddcSlRow(v, xl, yl, "Volume", DDC_P_VOLUME, m);
	setStr(gDdcSl[m][DDC_P_VOLUME], "setToolTip:", "The screen\xE2\x80\x99s own speakers or headphone socket (HDMI and DisplayPort sound).");
	gDdcMute[m] = keep(check(v, R(xl + 88, yl, COL_W - 88, 18), "Mute the screen\xE2\x80\x99s sound", "ddcMuteP:", 0));
	setStr(gDdcMute[m], "setToolTip:", "Silences the screen\xE2\x80\x99s speakers. Off brings the volume back.");
	yl += 26;
	static const char *const none[1] = {"\xE2\x80\x94"};
	gDdcIn[m] = popupRow(v, xr, yr, "Input", (const char **)none, 1, "ddcInP:", 0);
	setStr(gDdcIn[m], "setToolTip:", "Which socket the screen shows. To get this picture back, use the screen\xE2\x80\x99s own buttons.");
	yr += 30;
	if (full) {
		gDdcPre[m] = popupRow(v, xr, yr, "Picture", (const char **)kDdcPreName, 7, "ddcPreP:", 0);
		setStr(gDdcPre[m], "setToolTip:", "The screen\xE2\x80\x99s colour preset.");
		yr += 30;
		yr = ddcSlRow(v, xr, yr, "Sharpness", DDC_P_SHARP, m);
		yr = ddcSlRow(v, xr, yr, "Red", DDC_P_RED, m);
		yr = ddcSlRow(v, xr, yr, "Green", DDC_P_GREEN, m);
		yr = ddcSlRow(v, xr, yr, "Blue", DDC_P_BLUE, m);
	}
	gDdcSync[m] = keep(check(v, R(xr - 2, yr, COL_W, 18), "Follow the built-in brightness", "ddcSync:", 0));
	setStr(gDdcSync[m], "setToolTip:", "The brightness keys and slider change the external screens too.");
	yr += 26;
	static const char *const soft[3] = {"Never", "When the screen can\xE2\x80\x99t", "Always"};
	gDdcSoft[m] = 0;
	if (DBG || mon_pref_get_int("DDCSoftDim", 0, 2, 1) != 1) {   /* r1: Debug View's, but another choice than the default stays in sight */
		gDdcSoft[m] = popupRow(v, xr, yr, "Dim in software", (const char **)soft, 3, "ddcSoft:", 0);
		setStr(gDdcSoft[m], "setToolTip:", "Darkens the picture itself for a screen that won\xE2\x80\x99t take a brightness setting.");
		yr += 32;
	}
	CGFloat yb = (yl > yr ? yl : yr) + 2;
	gDdcInfo[m] = keep(wrapped(v, R(xl - 2, yb, w, 30), ""));
	setStr(gDdcInfo[m], "setToolTip:", DDC_INFO_TIP);
	gCardW = w;
	endCard(v, yb + 32);
	gCardW = COL_W;
	id sv = m0(v, "subviews");
	gDdcViewN[m] = 0;
	for (long k = 0, n = mGetLong(sv, "count"); k < n && gDdcViewN[m] < 64; k++) {
		id o = ((id (*)(id, SEL, unsigned long))objc_msgSend)(sv, S("objectAtIndex:"), (unsigned long)k);
		if (!((BOOL (*)(id, SEL, id))objc_msgSend)(before, S("containsObject:"), o))
			gDdcViews[m][gDdcViewN[m]++] = keep(o);
	}
	m0(before, "release");
	gDdcShown[m] = -1;
	gDdcPickN[m] = -1;
	gDdcPGen = -1;
	ddcPaneRefresh();
}
static void ddcEnable(id o, int on) { if (o) mBool(o, "setEnabled:", on && !gPreview); }   /* sel-ok: NSSlider / NSPopUpButton / check() control: NSControl setEnabled: 10.0 */
/* the level the menu app dims this screen to, -1: none, or not dimmed in software */
static int ddcSoftPct(int i) {
	DdcScreen s;
	char k[64];
	if (!gDdcStarted || !ddc_is_soft(i) || ddc_get(i, &s) != 0) return -1;
	snprintf(k, sizeof k, "DDCSoftPct.%u.%u.%u", (unsigned)s.vendor, (unsigned)s.model, (unsigned)s.serial);
	return mon_pref_get_int(k, 0, 100, -1);
}
static void ddcPaneRefresh(void) {
	static int softSeen = -1, needSeen;
	int n = gDdcStarted ? ddc_count() : 0, sp = ddcSoftPct(ddcPSel());
	int need = gDdcStarted && ddc_is_soft(ddcPSel()) && !appRunning();   /* c7b P4: only the menu app dims */
	if (need != needSeen) { needSeen = need; gDdcPGen = -1; }
	if (sp != softSeen) { softSeen = sp; gDdcPGen = -1; }   /* v11c (V11B-2): the menu app or the keys changed it */
	if (CFAbsoluteTimeGetCurrent() < gDdcPHold || ddc_generation() == gDdcPGen) return;   /* dragging / nothing new */
	gDdcPGen = ddc_generation();
	DdcScreen s;
	int at = ddcPSel(), sig = n;
	gDdcSel = at >= 0 ? at : 0;
	int have = n > 0 && ddc_get(gDdcSel, &s) == 0;
	if (gDdcStarted) gDdcSelId = have ? s.id : 0;   /* v11 (P5): the choice is kept while the worker is stopped */
	for (int i = 0; i < n; i++) {
		DdcScreen t;
		if (ddc_get(i, &t) != 0) continue;
		sig = (int)((unsigned)sig * 31u + (unsigned)t.id) & 0x7FFFFFFF;   /* another set of screens: the list is made again */
	}
	for (int m = 0; m < 3; m++) {
		if (!gDdcIn[m]) continue;
		int show = gPreview || n > 0;              /* c7b P1: also a screen without DDC, its dimming is set here */
		if (show != gDdcShown[m]) {
			for (int k = 0; k < gDdcViewN[m]; k++) hide(gDdcViews[m][k], !show);
			gDdcShown[m] = show;
			ddcPageFit(m);
		}
		hide(gDdcNone[m], have || !show);
		if (gDdcPickN[m] != sig) {                   /* the screen list */
			m0(gDdcPick[m], "removeAllItems");
			for (int i = 0; i < n; i++) {
				DdcScreen t;
				if (ddc_get(i, &t) == 0) setStr(gDdcPick[m], "addItemWithTitle:", t.name);
			}
			if (!n) setStr(gDdcPick[m], "addItemWithTitle:", "\xE2\x80\x94");
			gDdcPickN[m] = sig;
		}
		if (n) mLong(gDdcPick[m], "selectItemAtIndex:", gDdcSel);
		ddcEnable(gDdcPick[m], n > 1);
		for (int p = 0; p < DDC_P_N; p++) {
			id sl = gDdcSl[m][p];
			if (!sl) continue;
			const DdcVal *dv = have ? &s.v[kDdcPSlot[p]] : 0;
			int ok = have && s.via != DDC_VIA_NONE && dv->listed != 0 && (dv->known || !s.answers);
			if (p == DDC_P_BRIGHT) ok = have;      /* software dimming covers it */
			if (p >= DDC_P_SHARP && have && dv->listed != 1) ok = 0;
			int pct = -1;
			if (ok) {
				int soft = p == DDC_P_BRIGHT ? ddcSoftPct(gDdcSel) : -1;   /* v11 (P4) */
				if (soft >= 0) pct = soft;
				else if (p == DDC_P_BRIGHT && s.soft) pct = s.softpct;
				else {
					int max = dv->max > 0 ? dv->max : 100, c = dv->cur < 0 ? max / 2 : dv->cur;
					pct = (c * 100 + max / 2) / max;
				}
				mDouble(sl, "setDoubleValue:", pct);
			}
			ddcEnable(sl, ok);
			char b[16];
			snprintf(b, sizeof b, "%d %%", pct);
			setStr(gDdcPct[m][p], "setStringValue:", pct >= 0 ? b : DASH);
		}
		int vol = have && s.via != DDC_VIA_NONE && s.v[DDC_VOLUME].listed != 0;
		ddcEnable(gDdcMute[m], vol);
		mLong(gDdcMute[m], "setState:", have && s.v[DDC_VOLUME].cur == 0);   /* sel-ok: check(): NSSwitch (10.15) or NSButton, setState: on both */
		m0(gDdcIn[m], "removeAllItems");
		gDdcInN[m] = 0;
		if (have)
			for (int k = 0; k < s.ninputs && k < 16; k++) {
				char nb[32];
				setStr(gDdcIn[m], "addItemWithTitle:", ddc_input_name(s.inputs[k], nb, sizeof nb));
				gDdcInCodes[m][gDdcInN[m]++] = s.inputs[k];
				if ((s.v[DDC_INPUT].cur & 0xFF) == s.inputs[k]) mLong(gDdcIn[m], "selectItemAtIndex:", k);
			}
		if (!gDdcInN[m]) setStr(gDdcIn[m], "addItemWithTitle:", have && s.via != DDC_VIA_NONE && s.busy ? "Reading\xE2\x80\xA6" : "\xE2\x80\x94");
		ddcEnable(gDdcIn[m], gDdcInN[m] > 0);
		if (gDdcPre[m]) {
			int pv = have ? s.v[DDC_PRESET].cur : -1, k = -1;
			for (int i = 0; i < 7; i++) if (kDdcPre[i] == pv) k = i;
			if (k >= 0) mLong(gDdcPre[m], "selectItemAtIndex:", k);
			ddcEnable(gDdcPre[m], have && s.via != DDC_VIA_NONE && s.v[DDC_PRESET].listed == 1);
		}
		mLong(gDdcSync[m], "setState:", mon_pref_get_int("DDCSync", 0, 1, 1));   /* sel-ok: check() control, setState: 10.0 / NSSwitch 10.15 */
		ddcEnable(gDdcSync[m], 1);
		mLong(gDdcSoft[m], "selectItemAtIndex:", mon_pref_get_int("DDCSoftDim", 0, 2, 1));
		ddcEnable(gDdcSoft[m], 1);
		char info[200] = "";
		if (have && ddc_is_soft(gDdcSel) && !appRunning())
			snprintf(info, sizeof info, "To dim this screen, start the AspireSMC menu bar app.");
		else if (have && m != 2)                       /* r1: how it is reached is Debug View's */
			snprintf(info, sizeof info, "%s", s.via == DDC_VIA_NONE || s.answers ? "" : s.busy ? "Asking the screen\xE2\x80\xA6" :
				"The screen does not answer: settings are sent, not read back.");
		else if (have)
			snprintf(info, sizeof info, "%s%s%s", ddc_via_name(s.soft ? DDC_VIA_NONE : s.via),
				s.via != DDC_VIA_NONE && !s.answers ? (s.busy ? " \xC2\xB7 asking the screen\xE2\x80\xA6" :
					" \xC2\xB7 the screen does not answer: settings are sent, not read back") : "",
				s.caps[0] ? " \xC2\xB7 the screen lists its controls" : "");
		setStr(gDdcInfo[m], "setStringValue:", info);
		if (m == 2) setStr(gDdcInfo[m], "setToolTip:", have && s.caps[0] ? s.caps : DDC_INFO_TIP);
	}
}
static void ddcSoftPref(const DdcScreen *s, int pct) {   /* the menu app keeps software dimming after the pane closes */
	char k[64];
	snprintf(k, sizeof k, "DDCSoftPct.%u.%u.%u", (unsigned)s->vendor, (unsigned)s->model, (unsigned)s->serial);
	mon_pref_set_int(k, pct);
	mon_pref_written();
}
static void ddcSl(id self, SEL _cmd, id sender) {
	int p = (int)mGetLong(sender, "tag"), pct = (int)(mGetDouble(sender, "doubleValue") + 0.5);
	DdcScreen s;
	gDdcPHold = CFAbsoluteTimeGetCurrent() + 1.5;
	if (p < 0 || p >= DDC_P_N || ddc_get(ddcPSel(), &s) != 0) return;
	int slot = kDdcPSlot[p], max = s.v[slot].max > 0 ? s.v[slot].max : 100;
	ddc_set(ddcPSel(), slot, (pct * max + 50) / 100);
	if (slot == DDC_BRIGHT && ddc_is_soft(ddcPSel())) ddcSoftPref(&s, pct);   /* v6: the core's rule, before the first write too */
	char b[16];
	snprintf(b, sizeof b, "%d %%", pct);
	for (int m = 0; m < 3; m++) setStr(gDdcPct[m][p], "setStringValue:", b);
}
static void ddcPick(id self, SEL _cmd, id sender) {
	long k = mGetLong(sender, "indexOfSelectedItem");
	DdcScreen t;
	if (k >= 0 && ddc_get((int)k, &t) == 0) { gDdcSelId = t.id; gDdcPGen = -1; gDdcPHold = 0; ddcPaneRefresh(); }
}
/* mute1: the volume to 0 and back (MonitorControl's way): a TV may take VCP 0x8D and ignore it. The volume to go back to
   is a pref, by screen, so the menu app and the pane can undo each other's mute; 25 when there is none */
static void ddcMuteSet(int i, const DdcScreen *s, int on) {
	char k[64];
	int vol = s->v[DDC_VOLUME].cur;
	snprintf(k, sizeof k, "DDCMuteVol.%u.%u.%u", (unsigned)s->vendor, (unsigned)s->model, (unsigned)s->serial);
	if (on) {
		if (vol > 0) mon_pref_set_int(k, vol);
		ddc_set(i, DDC_VOLUME, 0);
		return;
	}
	if (s->v[DDC_MUTE].cur == 1) ddc_set(i, DDC_MUTE, 2);   /* muted by its own command */
	if (vol <= 0) ddc_set(i, DDC_VOLUME, mon_pref_get_int(k, 1, 65535, 25));
}
static void ddcMuteP(id self, SEL _cmd, id sender) {
	DdcScreen s;
	int on = mGetLong(sender, "state") != 0;   /* sel-ok: NSSwitch (10.15) or NSButton check box (10.0) */
	if (ddc_get(ddcPSel(), &s) != 0) return;
	ddcMuteSet(ddcPSel(), &s, on);
	gDdcPGen = -1;
}
static void ddcInP(id self, SEL _cmd, id sender) {
	int m = (int)(gU - gUIs);
	long k = mGetLong(sender, "indexOfSelectedItem");
	if (k < 0 || k >= gDdcInN[m]) return;
	ddc_set(ddcPSel(), DDC_INPUT, gDdcInCodes[m][k]);
	note("Input switched. If the picture went, use the screen\xE2\x80\x99s own buttons to switch back.");
}
static void ddcPreP(id self, SEL _cmd, id sender) {
	long k = mGetLong(sender, "indexOfSelectedItem");
	if (k >= 0 && k < 7) ddc_set(ddcPSel(), DDC_PRESET, kDdcPre[k]);
}
static void ddcSync(id self, SEL _cmd, id sender) {
	mon_pref_set_int("DDCSync", mGetLong(sender, "state") != 0);   /* sel-ok: check(): NSSwitch (10.15) or NSButton (10.0) */
	mon_pref_written();
}
static void ddcSoft(id self, SEL _cmd, id sender) {
	long k = mGetLong(sender, "indexOfSelectedItem");
	if (k < 0 || k > 2) return;
	mon_pref_set_int("DDCSoftDim", (int)k);
	mon_pref_written();
	ddc_set_softdim((int)k);
}
/* the main Brightness slider of the pane (Power page and Displays): the external screens follow it at once */
static void ddcPaneFollow(int pct) {
	if (!gDdcStarted || !mon_pref_get_int("DDCSync", 0, 1, 1)) return;
	pct = mon_bright_round(pct);                   /* v11 (A10-2): as the menu app will read it */
	ddc_set_bright_all(pct);
	for (int i = 0; i < ddc_count(); i++) {
		DdcScreen s;
		if (ddc_is_soft(i) && ddc_get(i, &s) == 0) ddcSoftPref(&s, pct);   /* what the card shows and the menu app dims to */
	}
}
