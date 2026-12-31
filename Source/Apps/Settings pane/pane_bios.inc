/* pane_bios.inc (bios-acer-1216, 16 Dec 2026; on request). Included by Acer5920GPane.c just before tabFirmware().

   SMC5920G 1.5.42+ reads and changes the 5920G's BIOS setup items of acer_bios.h in CMOS:
     {"bios-read": true}           -> "bios" (CFData, one byte per item: its option, 0xFF unknown) + "bios-state" (text)
     {"bios-set": item << 8 | opt} -> writes one writable item, then publishes both again
   The kext refuses (and says why in "bios-state") when the RTC checksum or any item does not match the BIOS 1.3813
   layout, when -smc5920g-nobios is set, or when the caller is not signed in at the laptop's screen.
   Firmware & BIOS page: the Mac OS X items live (✓ right / ⚠ change in setup), and "Change BIOS Settings…" opens a
   sheet with the pane's check() control: a native switch (10.15+) or check box (older) for each on/off item and a pop-up for Num Lock. Each change
   is saved at once, as System Settings does, and takes effect at the next start. Older SMC5920G, another BIOS or a
   preview: the photographed recommended list, as before (the caller's else branch). */
#include "acer_bios.h"

static unsigned char gBiosV[ACER_BIOS_COUNT];
static char gBiosState[160];
static int gBiosShown;
static id gBiosSheet, gBiosStatus, gBiosCtl[ACER_BIOS_COUNT];

static io_object_t biosSvc(void) { return IOServiceGetMatchingService(0, (CFDictionaryRef)IOServiceMatching("SMC5920G")); }

/* publishes "bios" / "bios-state" on SMC5920G after one set call; 0 = read and the layout matched, -1 = no answer
   (an SMC5920G older than 1.5.42, or none), 1 = the kext refused (gBiosState says why) */
static int biosCall(const char *key, CFTypeRef val) {
	io_object_t e = biosSvc();
	int r = -1;
	gBiosState[0] = 0;
	memset(gBiosV, 0xFF, sizeof(gBiosV));
	if (!e)
		return -1;
	CFStringRef k = CFStringCreateWithCString(0, key, kCFStringEncodingUTF8);
	if (k) {
		IORegistryEntrySetCFProperty(e, k, val);   /* the result is in bios-state, also when refused */
		CFRelease(k);
	}
	CFStringRef ks = CFStringCreateWithCString(0, "bios-state", kCFStringEncodingUTF8);
	CFStringRef kd = CFStringCreateWithCString(0, "bios", kCFStringEncodingUTF8);
	CFTypeRef st = ks ? IORegistryEntryCreateCFProperty(e, ks, 0, 0) : 0;
	CFTypeRef d = kd ? IORegistryEntryCreateCFProperty(e, kd, 0, 0) : 0;
	if (st && CFGetTypeID(st) == CFStringGetTypeID())
		CFStringGetCString((CFStringRef)st, gBiosState, sizeof(gBiosState), kCFStringEncodingUTF8);
	if (d && CFGetTypeID(d) == CFDataGetTypeID() && CFDataGetLength((CFDataRef)d) == ACER_BIOS_COUNT)
		memcpy(gBiosV, CFDataGetBytePtr((CFDataRef)d), ACER_BIOS_COUNT);
	if (gBiosState[0])
		r = strncmp(gBiosState, "ok", 2) == 0 && gBiosV[0] != 0xFF ? 0 : 1;
	if (st) CFRelease(st);
	if (d) CFRelease(d);
	if (ks) CFRelease(ks);
	if (kd) CFRelease(kd);
	IOObjectRelease(e);
	return r;
}
static int biosRead(void) { return biosCall("bios-read", kCFBooleanTrue); }
static int biosSet(int k, int opt) {
	int32_t v = (int32_t)(k << 8 | opt);
	CFNumberRef n = CFNumberCreate(0, kCFNumberSInt32Type, &v);
	int r = n ? biosCall("bios-set", n) : -1;
	if (n)
		CFRelease(n);
	return r == 0 && gBiosV[k] == opt ? 0 : r ? r : 1;
}
/* the live card is for this laptop only, never in a preview */
static int biosLive(void) { return !gPreview && biosRead() == 0; }

/* the Mac OS X items as they are set now, then the button; returns the card's new bottom */
static CGFloat biosCard(id v, CGFloat y) {
	int bad = 0, unk = 0;                          /* r1: the rows marked as wrong, and those that could not be read */
	for (int k = 0; k < ACER_BIOS_COUNT; k++) {
		const AcerBiosSetting *s = &kAcerBios[k];
		if (s->writable)
			continue;
		int o = gBiosV[k] < s->n ? gBiosV[k] : -1, ok = o >= 0 && (s->good < 0 || o == s->good);
		unk += o < 0;
		if (!DBG && (ok || o < 0))                     /* r1: outside Debug View only what the person has to change */
			continue;
		bad += !ok && o >= 0;
		char t[64], tip[400];
		snprintf(t, sizeof(t), "%s %s", o >= 0 ? s->opt[o] : "Unknown", o < 0 ? "" : ok ? "\xE2\x9C\x93" : "\xE2\x9A\xA0");
		snprintf(tip, sizeof(tip), "%s%s", s->help, ok ? "" : s->good >= 0 && o >= 0 ? "\nThis is not the right setting for Mac OS X: "
			"press F2 when the laptop starts to change it." : "");
		if (!DBG)
			snprintf(tip, sizeof(tip), "This should be %s for Mac OS X. Press F2 when the laptop starts to change it.", s->opt[s->good]);
		id n = label(v, R(COL_R - 2, y, 110, 17), s->name, 12.0, 0, uiSecondaryColor(), 0);
		id val = label(v, R(COL_R + 110, y, COL_W - 108, 17), t, 12.0, 0, uiTextColor(), 1);
		setStr(n, "setToolTip:", tip);
		setStr(val, "setToolTip:", tip);
		y += ROW;
	}
	id b = button(v, R(COL_R, y + 4, 180, 28), "Change BIOS Settings\xE2\x80\xA6", "biosOpen:", 0);
	setStr(b, "setToolTip:", "Start-up, processor and keyboard settings of this laptop\xE2\x80\x99s BIOS, without pressing F2.");
	NSRect r = uiFrame(b);
	r.origin.x = COL_R + COL_W - r.size.width + 4;   /* right edge on the card's, as the other card buttons */
	mRect(b, "setFrame:", r);
	y += 36;
	id w = wrapped(v, R(COL_R - 2, y, COL_W + 4, 42), DBG ? "Read from this laptop\xE2\x80\x99s BIOS just now (\xE2\x9C\x93 = right for Mac OS X). "
		"The items above change only in BIOS setup (F2 at start)." :
		bad ? "To change the items marked \xE2\x9A\xA0, press F2 when the laptop starts." :
		unk ? "Some BIOS settings could not be read, so they can\xE2\x80\x99t be checked here." :
		"This laptop\xE2\x80\x99s BIOS is set right for Mac OS X.");   /* r1 */
	y += wrapFit(w) + 6;
	return y;
}

static void biosSay(const char *t) { if (gBiosStatus) setStr(gBiosStatus, "setStringValue:", t); }
static void biosSync(void) {                       /* the sheet's controls from gBiosV */
	for (int k = 0; k < ACER_BIOS_COUNT; k++) {
		const AcerBiosSetting *s = &kAcerBios[k];
		id c = gBiosCtl[k];
		int o = gBiosV[k] < s->n ? gBiosV[k] : -1;
		if (!c)
			continue;
		if (s->on < 0) {
			mLong(c, "selectItemAtIndex:", o < 0 ? 0 : o);
			mBool(c, "setEnabled:", o >= 0);   /* sel-ok: c is an NSPopUpButton (NSControl, 10.0) */
		} else {
			mLong(c, "setState:", o == s->on);   /* sel-ok: c is check()'s NSSwitch (10.15) or NSButton check box (10.0) */
			mBool(c, "setEnabled:", o >= 0);   /* sel-ok: check()'s NSSwitch or NSButton (NSControl, 10.0) */
		}
	}
}
static void biosSaved(int k, int r) {
	char t[300];
	if (r == 0)
		snprintf(t, sizeof(t), "Saved. It takes effect the next time this laptop starts.");
	else if (r < 0)
		snprintf(t, sizeof(t), "Not saved: the laptop driver did not answer. Restart, then try again.");
	else
		snprintf(t, sizeof(t), "Not saved: %s.", gBiosState[0] ? gBiosState : "the BIOS did not keep the change");
	biosSay(t);
	if (r)
		biosRead();                                /* show what the BIOS holds now */
	biosSync();
}
static void biosTg(id self, SEL _cmd, id sender) {
	int k = (int)mGetLong(sender, "tag");
	if (k < 0 || k >= ACER_BIOS_COUNT || kAcerBios[k].on < 0 || !kAcerBios[k].writable)
		return;
	int on = mGetLong(sender, "state") != 0,   /* sel-ok: check()'s NSSwitch (10.15) or check box (10.0) */
	    want = on ? kAcerBios[k].on : !kAcerBios[k].on;
	biosSaved(k, biosSet(k, want));
}
static void biosPop(id self, SEL _cmd, id sender) {
	int k = (int)mGetLong(sender, "tag"), o = (int)mGetLong(sender, "indexOfSelectedItem");
	if (k < 0 || k >= ACER_BIOS_COUNT || kAcerBios[k].on >= 0 || !kAcerBios[k].writable || o < 0 || o >= kAcerBios[k].n)
		return;
	biosSaved(k, biosSet(k, o));
}
static void biosDone(id self, SEL _cmd, id sender) {
	if (!gBiosSheet || !gBiosShown)
		return;
	gBiosShown = 0;
	m1(m0(C("NSApplication"), "sharedApplication"), "endSheet:", gBiosSheet);
	m1(gBiosSheet, "orderOut:", (id)0);
}
static void biosBuild(void) {
	const CGFloat W = 440;
	static const char *grp[3] = {"Startup", "Performance", "Keyboard"};
	CGFloat y, H;
	int rows = 0, pops = 0;
	for (int k = 0; k < ACER_BIOS_COUNT; k++)
		if (kAcerBios[k].writable) {
			if (kAcerBios[k].on < 0)
				pops++;
			else
				rows++;
		}
	H = 72 + 3 * 28 + rows * 26 + pops * 30 + 58 + 48;
	id v = flipView(R(0, 0, W, H));
	uiCtlCompact(v);                               /* r1 (pane-new#3) */
	label(v, R(20, 16, W - 40, 18), "BIOS Settings", 13.0, 1, uiTextColor(), 0);
	wrapped(v, R(20, 38, W - 40, 28), "Changes are saved at once and take effect at the next start.");
	y = 72;
	for (int g = 0; g < 3; g++) {
		label(v, R(20, y, W - 40, 17), grp[g], 12.0, 1, uiSecondaryColor(), 0);
		y += 22;
		for (int k = 0; k < ACER_BIOS_COUNT; k++) {
			const AcerBiosSetting *s = &kAcerBios[k];
			if (!s->writable || strcmp(s->group, grp[g]))
				continue;
			if (s->on < 0) {                       /* Num Lock: three options */
				id l = label(v, R(30, y + 4, 150, 17), "Num Lock at start", 12.0, 0, uiTextColor(), 0);
				gBiosCtl[k] = popup(v, R(190, y, 150, 24), (const char **)s->opt, s->n, "biosPop:", k);
				setStr(l, "setToolTip:", s->help);
				setStr(gBiosCtl[k], "setToolTip:", s->help);
				y += 30;
			} else {
				gBiosCtl[k] = check(v, R(30, y, W - 60, 22), s->chk, "biosTg:", k);   /* kept; NSSwitch on 10.15+ */
				setStr(gBiosCtl[k], "setToolTip:", s->help);
				y += 26;
			}
		}
		y += 6;
	}
	gBiosStatus = keep(label(v, R(20, y + 4, W - 40, 44), "", 11.0, 0, uiSecondaryColor(), 0));
	mLong(m0(gBiosStatus, "cell"), "setLineBreakMode:", 0);   /* NSLineBreakByWordWrapping */
	mBool(m0(gBiosStatus, "cell"), "setWraps:", 1);
	mRect(gBiosStatus, "setFrame:", R(20, y + 4, W - 40, 44));
	id done = button(v, R(W - 114, H - 40, 96, 28), "Done", "biosDone:", 0);
	setStr(done, "setToolTip:", "Closes this sheet. Every change is already saved.");
	setStr(done, "setKeyEquivalent:", "\r");
	escTwin(v, done);   /* acer-esc1 */
	gBiosSheet = keep(((id (*)(id, SEL, NSRect, unsigned long, unsigned long, BOOL))objc_msgSend)(m0(C("NSPanel"), "alloc"),
		S("initWithContentRect:styleMask:backing:defer:"), R(0, 0, W, H), 1UL, 2UL, 1));
	m0(gBiosSheet, "release");                     /* keep() holds it */
	mBool(gBiosSheet, "setReleasedWhenClosed:", 0);
	setStr(gBiosSheet, "setTitle:", "BIOS Settings");
	m1(gBiosSheet, "setContentView:", v);
	m0(v, "release");
}
static void biosOpen(id self, SEL _cmd, id sender) {
	if (gPreview || gBiosShown)
		return;
	if (!gBiosSheet)
		biosBuild();
	int r = biosRead();
	biosSync();
	biosSay(r == 0 ? "" : r < 0 ? "The laptop driver did not answer, so nothing can be changed here. Restart, then try again." :
		gBiosState);
	id win = gMain ? m0(gMain, "window") : 0;
	gBiosShown = 1;
	if (win)
		((void (*)(id, SEL, id, id, id, SEL, void *))objc_msgSend)(m0(C("NSApplication"), "sharedApplication"),
			S("beginSheet:modalForWindow:modalDelegate:didEndSelector:contextInfo:"), gBiosSheet, win, (id)0, (SEL)0, (void *)0);
	else {
		m0(gBiosSheet, "center");
		m1(gBiosSheet, "makeKeyAndOrderFront:", (id)0);
	}
}
