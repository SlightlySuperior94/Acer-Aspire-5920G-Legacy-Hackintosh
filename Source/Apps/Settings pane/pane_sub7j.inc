/* pane_sub7j.inc (ui-round7j, 16 Dec 2026; owner: the XPS pane's layout on the Acer pane too). Included by
   Acer5920GPane.c after pane_input.inc.
   Input  = Keyboard / Trackpad. Keyboard: the keyboard driver's settings, the on-screen keys and the BIOS's keys;
            Trackpad: the trackpad driver's settings and macOS's Trackpad settings. Each has Advanced… at the bottom
            right, a sheet with what was on the old Input pages: Change Keys and All Settings (keyboard); Scrolling,
            All Settings and Try It, and Pointer Control… (trackpad).
   Ports  = Network / Storage (Wi-Fi, Bluetooth and Ethernet; the startup disk, the optical drive and the SD card).
   System = This Laptop / BIOS / Lights (tabSysAll, with the same page switch).
   The page switch sits SUB_Y under the tab bar, the pages SUB_TOP down; a page taller than its room scrolls (only
   then). Each part remembers its page (PaneInputPart, PanePortsPage). */
static void ui7iAddCv(int m, id cv);
enum { SG_INPUT, SG_PORTS, SG_N };
static id gSubSeg[3][SG_N], gSubPg[3][SG_N][6];   /* ui7m: up to 6 pages */
static const char *const kSubPref[SG_N] = {"PaneInputPart", "PanePortsPage"};

static CGFloat subBottom(id v) {                   /* the lowest edge of v's subviews */
	CGFloat b = 0;
	id subs = m0(v, "subviews");
	long n = subs ? mGetLong(subs, "count") : 0;
	for (long i = 0; i < n; i++) {
		NSRect f = ui_rect(mIdx(subs, "objectAtIndex:", i), "frame");
		if (f.origin.y + f.size.height > b)
			b = f.origin.y + f.size.height;
	}
	return b;
}
static CGFloat subBottomR(id v) {                  /* r1: the same for what reaches into the right column, where Advanced… goes */
	CGFloat b = 0;
	id subs = m0(v, "subviews");
	long n = subs ? mGetLong(subs, "count") : 0;
	for (long i = 0; i < n; i++) {
		NSRect f = ui_rect(mIdx(subs, "objectAtIndex:", i), "frame");
		if (f.origin.x + f.size.width > COL_R - CARD_PAD && f.origin.y + f.size.height > b)
			b = f.origin.y + f.size.height;
	}
	return b;
}
static void ddcScroll(id doc, id sv, CGFloat room);   /* ddc1: pane_ddc.inc */
/* a page at fr built by b; adv: an "Advanced…" button bottom right (its action); +1 */
static id subPage(NSRect fr, void (*b)(id), const char *adv, const char *advTip) {
	id pg = flipView(fr);
	id doc = flipView(R(0, 0, fr.size.width, 3000));
	b(doc);
	CGFloat H = fr.size.height, bottom = subBottom(doc);
	if (adv) {
		CGFloat yr = subBottomR(doc), ya = yr + 12 > H - 38 ? yr + 12 : H - 38;
		setStr(button(doc, R(COL_R + COL_W - 116, ya, 120, 28), "Advanced\xE2\x80\xA6", adv, 0), "setToolTip:", advTip);
		if (ya + 34 > bottom)
			bottom = ya + 34;
	}
	if (bottom <= H) {                             /* fits: the page is the document itself */
		((void (*)(id, SEL, NSSize))objc_msgSend)(doc, S("setFrameSize:"), (NSSize){fr.size.width, H});
		m1(pg, "addSubview:", doc);
	} else {                                       /* taller than its room: it scrolls */
		id sv = mRect(m0(C("NSScrollView"), "alloc"), "initWithFrame:", R(0, 0, fr.size.width, H));
		mBool(sv, "setHasVerticalScroller:", 1);
		mBool(sv, "setDrawsBackground:", 0);
		mLong(sv, "setBorderType:", 0);
		((void (*)(id, SEL, NSSize))objc_msgSend)(doc, S("setFrameSize:"), (NSSize){fr.size.width - 16, bottom + 8});
		if (paneDarwin() < 11)                     /* tiger32: before 10.7 the scroll bar always shows: the cards move 5 pt left of it */
			((void (*)(id, SEL, NSPoint))objc_msgSend)(doc, S("setBoundsOrigin:"), (NSPoint){5, 0});   /* sel-ok: NSView 10.0 */
		m1(sv, "setDocumentView:", doc);
		ddcScroll(doc, sv, H);                     /* ddc1 */
		m1(pg, "addSubview:", sv);
		m0(sv, "release");
	}
	m0(doc, "release");
	return pg;
}
/* a page switch of n segments (110 pt each) at SUB_Y in v; act: its action; +0, kept by the caller */
static id subSwitch(id v, int n, const char *const *names, const char *act, const char *tipText) {
	CGFloat sw = n > 5 ? 102 : SUB_SW, sx = segX(sw, n);   /* ui7m: 6 pages (Camera) still inside the pane */
	id seg = mRect(m0(C("NSSegmentedControl"), "alloc"), "initWithFrame:", R(sx, SUB_Y, segW(sw, n), 24));
	mLong(seg, "setSegmentCount:", n);
	mLong(m0(seg, "cell"), "setControlSize:", 1);
	m1(seg, "setFont:", uiFont(UI_SMALL));
	for (int i = 0; i < n; i++) {
		CFStringRef t = CFStringCreateWithCString(0, names[i], kCFStringEncodingUTF8);
		((void (*)(id, SEL, id, long))objc_msgSend)(seg, S("setLabel:forSegment:"), (id)t, (long)i);
		((void (*)(id, SEL, CGFloat, long))objc_msgSend)(seg, S("setWidth:forSegment:"), sw - SEG_IN, (long)i);
		if (t) CFRelease(t);
	}
	m1(seg, "setTarget:", gSelf);
	mSel(seg, "setAction:", S(act));
	if (tipText)
		setStr(seg, "setToolTip:", tipText);
	m1(v, "addSubview:", seg);
	m0(seg, "release");
	return seg;
}
static void subShow(int m, int g, int k) {
	for (int i = 0; i < 6; i++)
		if (gSubPg[m][g][i])
			mBool(gSubPg[m][g][i], "setHidden:", i != k);
}
static void cam9Watch(void);
static void subSeg(id self, SEL _cmd, id sender) {
	noteClear(1);                                  /* a status line belongs to the page it came from */
	int k = (int)mGetLong(sender, "selectedSegment");
	if (k < 0 || k > 5)
		return;
	for (int m = 0; m < 3; m++)
		for (int g = 0; g < SG_N; g++)
			if (gSubSeg[m][g] && gSubSeg[m][g] == sender) {
				subShow(m, g, k);
				mon_pref_set_int(kSubPref[g], k);
			}
	cam9Watch();                                   /* c9: the camera goes off with its page, not 2 s later */
}
/* one tab of n pages (n 1: the page alone, no switch) */
static void subTabs(id v, int g, int n, const char *const *names, void (*const *b)(id), const char *const *adv,
	const char *const *advTip, const char *tipText) {
	int m = gU - gUIs;
	if (n == 1) {
		id pg = subPage(R(0, 0, CONT_W, CONT_H), b[0], adv ? adv[0] : 0, advTip ? advTip[0] : 0);   /* sel-ok: adv[] holds only "inKbAdv:" / "inTpAdv:", methods this pane class adds itself */
		m1(v, "addSubview:", pg);
		m0(pg, "release");
		return;
	}
	gSubSeg[m][g] = keep(subSwitch(v, n, names, "subSeg:", tipText));
	for (int i = 0; i < n; i++) {
		id pg = subPage(R(0, SUB_TOP, CONT_W, CONT_H - SUB_TOP), b[i], adv ? adv[i] : 0, advTip ? advTip[i] : 0);   /* sel-ok: adv[] holds only "inKbAdv:" / "inTpAdv:", methods this pane class adds itself */
		m1(v, "addSubview:", pg);
		gSubPg[m][g][i] = keep(pg);
		m0(pg, "release");
	}
	int k = mon_pref_get_int(kSubPref[g], 0, n - 1, 0);
	mLong(gSubSeg[m][g], "setSelectedSegment:", k);
	subShow(m, g, k);
}

/* ---- Input ---- */
#include "pane_tp7m.inc"                          /* ui7m: per-era Trackpad pages, Keyboard card */
static void inKbPage(id v) {
	int m = gU - gUIs;
	if (gInCls[IN_KB]) {
		gInPart = 1;                               /* the keyboard driver's card only; Change Keys is under Advanced… */
		inPageKeyboard(v);
		gInPart = 0;
	} else {
		CGFloat y = section(v, COL_L, 6, "Keyboard", PI_KEYBOARD);
		id w = wrapped(v, R(COL_L - 2, y + 2, COL_W + 4, 30), "Modifier keys and shortcuts are in Keyboard settings.");
		(void)w;
		y += 34;
		setStr(button(v, R(COL_L - 6, y, 160, 28), paneDarwin() >= 22 ? "Keyboard Settings\xE2\x80\xA6" : "Keyboard Preferences\xE2\x80\xA6", "inOpenTrackpad:", 1), "setToolTip:",
			"Modifier keys, shortcuts and input sources are set there.");
		endCard(v, y + 32);
	}
	CGFloat y = section(v, COL_R, 6, "On-screen display", PI_KEYCAP);
	gOsdChk[m] = keep(check(v, R(COL_R - 2, y + 2, COL_W, 18), "Show special-key changes on screen", "osdToggle:", 0));
	mLong(gOsdChk[m], "setState:", mon_pref_get_int("ShowOSD", 0, 1, 1));
	setStr(gOsdChk[m], "setToolTip:", "Shows a panel when brightness, wireless or power changes or a launch key is pressed.");
	y += 28;
	if (biosLive()) {                              /* the 5920G's BIOS (SMC5920G 1.5.42+): Num Lock at start, key click */
		endCard(v, y);
		y = section(v, COL_R, y + 10, "Keys at startup", PI_ROM);
		id w = wrapped(v, R(COL_R - 2, y + 2, COL_W + 4, 30), "Num Lock and the key click before Mac OS X starts are BIOS settings.");
		(void)w;
		y += 34;
		setStr(button(v, R(COL_R - 6, y, 190, 28), "Change BIOS Settings\xE2\x80\xA6", "biosOpen:", 0), "setToolTip:",
			"Num Lock at start, the key click and other start-up choices.");
		y += 32;
	}
	endCard(v, y);
	kb7Card(v, COL_R, y + 10);                    /* ui7m: Key Repeat, Delay Until Repeat, F-keys */
}
static id gAdvV[3][2], gAdvS[3][2], gAdvSeg[3][2], gAdvPg[3][2][4], gAdvOpen;
static void inAllKb(id v) { gInAllDev = IN_KB; inPageAll(v); gInAllDev = -1; }
static void inAllTp(id v) { gInAllDev = IN_TP; inPageAll(v); gInAllDev = -1; }
static void inKeysPage(id v) {                     /* Change Keys: the remap card, in the middle of the sheet */
	id in = flipView(R((CONT_W - COL_W) / 2 - COL_R, 0, CONT_W + COL_R, CONT_H));
	gInPart = 2;
	inPageKeyboard(in);
	gInPart = 0;
	m1(v, "addSubview:", in);
	m0(in, "release");
}
static void inAdvSeg(id self, SEL _cmd, id sender) {
	int k = (int)mGetLong(sender, "selectedSegment");
	for (int m = 0; m < 3; m++)
		for (int w = 0; w < 2; w++)
			if (gAdvSeg[m][w] && gAdvSeg[m][w] == sender)
				for (int i = 0; i < 4; i++)
					if (gAdvPg[m][w][i])
						mBool(gAdvPg[m][w][i], "setHidden:", i != k);
	inSyncAll();
}
static void inPointer(id self, SEL _cmd, id sender) {
	if (liveDarwin() >= 22)                        /* Ventura and later: System Settings */
		openUrlStr("x-apple.systempreferences:com.apple.Accessibility-Settings.extension?PointerControl");
	else if (!(liveDarwin() >= 14 && openUrlStr("x-apple.systempreferences:com.apple.preference.universalaccess?Mouse")))
		openAppPath("/System/Library/PreferencePanes/UniversalAccessPref.prefPane");
}
/* the sheet's content: a page switch (when there is more than one page), the pages, Done (and Pointer Control…) */
static void inAdvBuild(int w) {
	int m = gU - gUIs;
	static const char *const kbN[2] = {"Change Keys", "All Settings"}, *const tpN[4] = {"Touch & Buttons", "Scrolling", "Try It", "All Settings"};
	void (*const kbB[2])(id) = {inKeysPage, inAllKb}, (*const tpB[4])(id) = {inPageTrackpad, inPageScroll, inPageTry, inAllTp};
	const char *const *nm = w ? tpN : kbN;
	void (*const *b)(id) = w ? tpB : kbB;
	int first = 0, n = w ? 4 : 2;
	if (!DBG)                                      /* r1 (owner rule 1): every driver setting is for Debug */
		n--;
	if (!w && !(gInCls[IN_KB] && inHas(IN_KB, "5920G Key Remap")))
		first = 1;                                 /* no key map here: All Settings alone (Debug) */
	if (first >= n)
		return;
	const CGFloat W = CONT_W, PH = CONT_H - 34, top = n - first > 1 ? SUB_TOP : 14, H = top + PH + 58;
	id v = flipView(R(0, 0, W, H));
	uiCtlCompact(v);                               /* r1 (pane-new#3) */
	if (n - first > 1)
		gAdvSeg[m][w] = keep(subSwitch(v, n - first, nm + first, "inAdvSeg:", w ? "The trackpad\xE2\x80\x99s other settings." :
			"Change what a key does, or every keyboard setting."));
	for (int i = first; i < n; i++) {
		id pg = flipView(R(0, top, W, PH));
		b[i](pg);
		m1(v, "addSubview:", pg);
		gAdvPg[m][w][i - first] = keep(pg);
		mBool(pg, "setHidden:", i != first);
		m0(pg, "release");
	}
	if (gAdvSeg[m][w])
		mLong(gAdvSeg[m][w], "setSelectedSegment:", 0);
	if (w)
		setStr(button(v, R(COL_L - 6, H - 46, 170, 28), "Pointer Control\xE2\x80\xA6", "inPointer:", 0), "setToolTip:",
			"Opens Accessibility: three-finger drag, and ignoring the trackpad when a mouse is in.");
	id d = button(v, R(W - 20 - 96, H - 46, 96, 28), "Done", "inAdvDone:", 0);
	setStr(d, "setToolTip:", "Closes this sheet.");
	setStr(d, "setKeyEquivalent:", "\r");
	escTwin(v, d);   /* acer-esc1 */
	gAdvV[m][w] = keep(v);
	gAdvS[m][w] = 0;                               /* c18: views built anew (after a preview): a new sheet, not the old controls */
	ui7iAddCv(m, v);
	m0(v, "release");
}
static void inAdvDone(id self, SEL _cmd, id sender) {
	if (!gAdvOpen)
		return;
	if (gMain && m0(gMain, "window"))
		m1(m0(C("NSApplication"), "sharedApplication"), "endSheet:", gAdvOpen);
	m1(gAdvOpen, "orderOut:", (id)0);
	gAdvOpen = 0;
}
static void advSheet(id *sh, id v, const char *title) {   /* c18: also the AirPods options; *sh: its window, made once */
	if (gAdvOpen || !v)
		return;
	if (!*sh) {
		NSRect f = ui_rect(v, "frame");
		id s = ((id (*)(id, SEL, NSRect, unsigned long, unsigned long, BOOL))objc_msgSend)(m0(C("NSPanel"), "alloc"),
			S("initWithContentRect:styleMask:backing:defer:"), R(0, 0, f.size.width, f.size.height), 1UL, 2UL, 1);
		mBool(s, "setReleasedWhenClosed:", 0);
		setStr(s, "setTitle:", title);
		m1(s, "setContentView:", v);
		*sh = s;                                   /* +1 from alloc: kept */
	}
	gAdvOpen = *sh;
	id win = gMain ? m0(gMain, "window") : 0;
	if (win)
		((void (*)(id, SEL, id, id, id, SEL, void *))objc_msgSend)(m0(C("NSApplication"), "sharedApplication"),
			S("beginSheet:modalForWindow:modalDelegate:didEndSelector:contextInfo:"), gAdvOpen, win, (id)0, (SEL)0, (void *)0);
	else {
		m0(gAdvOpen, "center");
		m1(gAdvOpen, "makeKeyAndOrderFront:", (id)0);
	}
}
static void inAdvShow(int w) {
	int m = gMode == 2 ? 2 : 0;
	if (gAdvOpen || !gAdvV[m][w])
		return;
	inSync(m);
	advSheet(&gAdvS[m][w], gAdvV[m][w], w ? "Trackpad Options" : "Keyboard: Advanced");
}
static void inKbAdv(id self, SEL _cmd, id sender) { inAdvShow(0); }
static void inTpAdv(id self, SEL _cmd, id sender) { inAdvShow(1); }

#include "pane_touch9.inc"                       /* touch1: Touchscreen, macOS 26 with a touchscreen */
/* subTabs(), with Touchscreen as the last page where there is one */
static void inTabs(id v, int n, const char *const *nm, void (*const *b)(id), const char *const *adv, const char *const *tip, const char *t) {
	const char *n6[6], *a6[6], *t6[6];
	void (*b6[6])(id);
	if (n > 5 || !touchHere()) {
		subTabs(v, SG_INPUT, n, nm, b, adv, tip, t);
		return;
	}
	for (int i = 0; i < n; i++) {
		n6[i] = nm[i];
		b6[i] = b[i];
		a6[i] = adv ? adv[i] : 0;
		t6[i] = tip ? tip[i] : 0;
	}
	n6[n] = "Touchscreen";
	b6[n] = touchPage;
	a6[n] = t6[n] = 0;
	subTabs(v, SG_INPUT, n + 1, n6, b6, a6, t6, n > 1 ? "Keyboard, trackpad and touchscreen settings." : "Keyboard and touchscreen settings.");
}
static void tabInput(id v) {
	int m = inView();
	(void)inTabOld;
	gInN[m] = 0;
	for (int k = 0; k < 3; k++)
		gInTry[m][k] = 0;
	gInTryL[m] = gInScrL[m] = 0;
	/* c24 (the owner, 30 Dec): Keyboard | Trackpad: one Trackpad page, as the AirPods one; its Options\xE2\x80\xA6 sheet has the rest */
	static const char *const nm[2] = {"Keyboard", "Trackpad"};
	static void (*const b[2])(id) = {inKbPage, tp7Page};
	int tp = gInCls[IN_TP] != 0;
	int kbMore = gInCls[IN_KB] && (DBG || inHas(IN_KB, "5920G Key Remap"));   /* r1: as inAdvBuild(): no page, no button */
	const char *const adv[2] = {kbMore ? "inKbAdv:" : 0, 0};   /* without a keyboard driver there is nothing more to show */
	static const char *const at[2] = {"Change what a key does, and the keyboard\xE2\x80\x99s other settings.", 0};
	inTabs(v, tp ? 2 : 1, nm, b, adv, at, tp ? "Keyboard or trackpad settings." : 0);
	if (gInCls[IN_KB])
		inAdvBuild(0);
	if (tp)
		inAdvBuild(1);
	inSync(m);
}
#include "pane_cards7l.inc"                       /* ui7l devopts-5 */
#include "pane_dev7m.inc"                         /* ui7m: Displays, USB */
#include "pane_ddc.inc"                           /* ddc1: Monitors & TVs */
#include "pane_cam7m.inc"                         /* ui7m: Camera */
static void tabPortsN(id v) {
	static const char *const nm[6] = {"Displays", "USB", "Camera", "Network", "Storage", "Cards"};   /* ui7m: Displays, USB first */
	static void (*const b[6])(id) = {tabDisplays, tabUSB, tabCamera, tabNetwork, tabStorage, tabCards};
	static const char *const nm5[5] = {"Displays", "USB", "Network", "Storage", "Cards"};
	static void (*const b5[5])(id) = {tabDisplays, tabUSB, tabNetwork, tabStorage, tabCards};
	if (cam7Present())                             /* ui7m: Camera only where the camera driver is (or in Custom Preview) */
		subTabs(v, SG_PORTS, 6, nm, b, 0, 0, "Screens, USB devices, the camera, the network, disks, or this laptop\xE2\x80\x99s cards.");
	else
		subTabs(v, SG_PORTS, 5, nm5, b5, 0, 0, "Screens, USB devices, the network, disks, or this laptop\xE2\x80\x99s cards.");
}
