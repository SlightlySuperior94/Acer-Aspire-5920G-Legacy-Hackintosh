/* pane_nv.inc (nvweb, 23 Dec 2026): Settings > Display & Keys, the NVIDIA Web Driver card under On-screen display.
   #included just before settingsDone(). The card is there only on a hackintosh with the script (../common/nvweb.h):
   10.10 - 10.13 with a card that gains (nvHere(): Maxwell, Pascal), or where the driver is installed: the switch; 11+ with
   such a card: one line and Root Patches...; other machines: dimmed with Show Unavailable Options, else hidden. No preview.
   Read on a worker thread each time Settings opens; the switching is lpRoot() (pane_lp.inc), its lines come with the
   pane's 2 s refresh. */
#if !defined(__arm64__) && !defined(__aarch64__)
static id gNvV, gNvSw, gNvT, gNvB, gNvBar, gNvCard;
static CGFloat gNvY, gNvBase, gNvTop;              /* the card's place on the page, the page's height without it, the switch's y */
static int gNvMode, gNvReading, gNvWantOn;
static NvWeb gNvNew;                               /* the worker's */
static int nvMode(void) {                          /* 0 no card, 1 the switch, 2 the 11+ line, 3 not for this machine */
	int d = paneDarwin();
	if (!cap(MON_CAP_HACK) || (!gPreview && !nvPath()))
		return 0;
	if (!gPreview && nvHere(mon_nv_gain(), d)) {
		if (nvRange(d))
			return 1;
		if (d >= 20 && gSheetPg[3])
			return 2;
	}
	return !gPreview && uiAvailShowAll() ? 3 : 0;
}
static void nvShow(int now) {                      /* now: the sheet is open (it takes the new height) */
	char b[1300];
	int m = gNvMode = nvMode(), busy = gLpBusy && gLpBusyKind == LPK_NVWEB;
	if (!gNvV)
		return;
	if (m == 1 && gPreview)
		snprintf(b, sizeof(b), "On. NVIDIA\xE2\x80\x99s own driver runs the graphics.");
	else if (m == 1 && busy)
		snprintf(b, sizeof(b), "%s", nvStep(gNvWantOn));
	else if (m == 1) {
		nvText(b, sizeof(b));
		if (DBG && gNv.got > 0) {
			size_t k = strlen(b);
			snprintf(b + k, sizeof(b) - k, "\nDriver %s, %s. On at this start: %s.", gNv.ver[0] ? gNv.ver : "not installed",
				gNv.loaded ? "loaded" : "not loaded", gNv.boot ? "yes" : "no");
		}
	} else
		snprintf(b, sizeof(b), m == 2 ? NV_OLD11 : "For newer NVIDIA graphics (GeForce GTX 900 and 10 series) on OS X 10.10 to macOS 10.13.");
	hide(gNvV, !m);
	hide(gNvSw, m == 2);
	mLong(gNvSw, "setState:", m == 1 && (gPreview || (busy ? gNvWantOn : nvOn())));   /* sel-ok: gNvSw is check()'s NSSwitch (10.15) or NSButton check box (10.0) */
	mBool(gNvSw, "setEnabled:", m == 1 && (gPreview || (!busy && !gNvReading && nvCan())));   /* sel-ok: as above, an NSControl (10.0) */
	setStr(gNvT, "setStringValue:", b);
	CGFloat y = gNvTop + (m == 2 ? 0 : 24);
	mRect(gNvT, "setFrame:", R(COL_L - 2, y, COL_W + 4, 60));
	y += wrapFit(gNvT) + 6;
	int btn = m == 2 || (m == 1 && !gPreview && !busy && !gNvMsg[0] && nvPending());
	setStr(gNvB, "setTitle:", m == 2 ? "Root Patches\xE2\x80\xA6" : "Restart");
	setStr(gNvB, "setToolTip:", m == 2 ? "Opens the Patches page, where graphics for this macOS are set up." :
		"Restarts this laptop to finish switching the graphics driver.");
	mRect(gNvB, "setFrame:", R(COL_L - 4, y, 130, 24));
	mRect(gNvBar, "setFrame:", R(COL_L, y + 2, COL_W, 16));
	hide(gNvB, !btn);
	hide(gNvBar, !busy);
	m1(gNvBar, busy ? "startAnimation:" : "stopAnimation:", (id)0);
	if (btn || busy)
		y += 28;
	if (gNvCard) {
		NSRect r = uiFrame(gNvCard);
		r.size.height = y - r.origin.y + 5;
		mRect(gNvCard, "setFrame:", r);
	}
	mRect(gNvV, "setFrame:", R(0, gNvY, COL_L + COL_W + 14, y + 8));
	CGFloat h = m && gNvY + y + 8 > gNvBase ? gNvY + y + 8 : gNvBase;
	if (h == gSheetH[1])
		return;
	gSheetH[1] = h;
	((void (*)(id, SEL, NSSize))objc_msgSend)(gSheetPg[1], S("setFrameSize:"), (NSSize){gSheetW ? gSheetW : CONT_W, h});
	if (now && gSheetPage == 1)
		sheetShow(1);
}
static void nvBuild(id page, CGFloat yl) {         /* yl: the end of the On-screen display card */
	gNvV = keep(flipView(R(0, yl + 10, COL_L + COL_W + 14, 100)));
	gNvY = yl + 10;
	m1(page, "addSubview:", gNvV);
	m0(gNvV, "release");
	CGFloat y = gNvTop = section(gNvV, COL_L, 7, "Graphics driver", MON_ICON_GPU);
	gNvSw = check(gNvV, R(COL_L - 2, y, COL_W, 18), "NVIDIA Web Driver", "nvTg:", 0);
	setStr(gNvSw, "setToolTip:", "NVIDIA\xE2\x80\x99s own graphics driver instead of Apple\xE2\x80\x99s. Needs your password and a restart.");
	gNvT = keep(wrapped(gNvV, R(COL_L - 2, y + 24, COL_W + 4, 60), ""));
	gNvB = keep(button(gNvV, R(COL_L - 4, y + 90, 130, 24), "Restart", "nvBtn:", 0));
	gNvBar = keep(mRect(m0(C("NSProgressIndicator"), "alloc"), "initWithFrame:", R(COL_L, y + 90, COL_W, 16)));
	mLong(gNvBar, "setStyle:", 0);
	mLong(gNvBar, "setControlSize:", 1);
	mBool(gNvBar, "setIndeterminate:", 1);
	m1(gNvV, "addSubview:", gNvBar);
	int n = gCardN;
	endCard(gNvV, y + 60);
	gNvCard = gCardN > n ? gCards[n] : 0;
	uiAvailForget(gNvV);                           /* the switch stays in view when it can't be used: the line says why */
}
static void nvBg(id self, SEL _cmd, id arg) {      /* worker thread: the script's status, as the user */
	id pool = m0(m0(C("NSAutoreleasePool"), "alloc"), "init");
	const char *p = nvPath();
	char c[300], l[400];
	nvStart(&gNvNew);
	snprintf(c, sizeof(c), "/bin/bash '%s' status 2>/dev/null; " NV_RUNS, p ? p : "/dev/null");   /* one of two fixed paths */
	FILE *f = popen(c, "r");
	while (f && fgets(l, sizeof(l), f))
		nvLine(&gNvNew, l, "");
	if (f)
		pclose(f);
	((void (*)(id, SEL, SEL, id, BOOL))objc_msgSend)(gSelf, S("performSelectorOnMainThread:withObject:waitUntilDone:"),
		S("nvIn:"), (id)0, 0);
	m0(pool, "release");
}
static void nvIn(id self, SEL _cmd, id arg) {
	gNvReading = 0;
	nvTake(&gNvNew);
	nvShow(1);
}
static void nvRead(void) {
	if (gNvMode != 1 || gPreview || gNvReading || (gLpBusy && gLpBusyKind == LPK_NVWEB))
		return;
	gNvReading = 1;
	mBool(gNvSw, "setEnabled:", 0);                /* sel-ok: as in nvShow(); until the answer is in */
	((void (*)(id, SEL, SEL, id, id))objc_msgSend)(C("NSThread"), S("detachNewThreadSelector:toTarget:withObject:"),
		S("nvBg:"), gSelf, (id)0);
}
static void nvOpened(void) {                       /* Settings opens */
	if (!(gLpBusy && gLpBusyKind == LPK_NVWEB))
		gNvMsg[0] = 0;
	nvShow(0);
	nvRead();
}
static void nvRunLine(const char *l) {             /* lpLine(): a line of the root side */
	nvLine(&gNvRun, l, thisName(1));
	nvShow(1);
}
static void nvRunDone(int nopw) {                  /* lpDoneM(): the root side is done */
	char b[1300];
	nvEnd(gNvWantOn, nopw);
	nvShow(1);
	nvText(b, sizeof(b));
	done(b);
	nvRead();                                      /* the real state again */
}
static void nvTg(id self, SEL _cmd, id sender) {
	char c[3000];
	int on = mGetLong(sender, "state") != 0;       /* sel-ok: nvTg: is wired only to check()'s NSSwitch (10.15) or check box (10.0) */
	if (gNvMode == 1 && !gPreview && !gLpBusy && !gNvReading && nvCan() && on != nvOn()) {
		nvStart(&gNvRun);
		gNvWantOn = on;
		gNvMsg[0] = 0;
		if (!nvRoot(c, sizeof(c), nvPath(), on) || !lpRoot(LPK_NVWEB, 0, c))
			snprintf(gNvMsg, sizeof(gNvMsg), "It could not be started. Try again in a moment.");
		else
			nvKept(2);                             /* until nvEnd() */
	}
	nvShow(1);
}
static void nvBtn(id self, SEL _cmd, id sender) {
	if (gNvMode == 2) {
		sheetShow(3);
		lpTabSeen(0, gSheetPg[3]);
	} else if (gNvMode == 1 && !gPreview) {
		settingsDone(self, 0, 0);
		vtdRst(self, 0, 0);
	}
}
static void nvOpenCheck(void) {                    /* the menu bar app's NVIDIA Web Driver...: PaneOpen = "webdriver" */
	char s[32];
	if (mon_pref_get_str("PaneOpen", s, sizeof(s)) != 0 || strcmp(s, "webdriver"))
		return;
	mon_pref_set_str("PaneOpen", "");
	gSheetPage = 1;
	if (gSheet && ((BOOL (*)(id, SEL))objc_msgSend)(gSheet, S("isVisible")))
		sheetShow(1);
	else
		((void (*)(id, SEL, SEL, id, double))objc_msgSend)(gSelf, S("performSelector:withObject:afterDelay:"), S("settingsOpen:"),
			(id)0, 0.0);
}
static void nvRegister(Class c) {
	addMethod(c, S("nvTg:"), (IMP)nvTg, "v@:@");
	addMethod(c, S("nvBtn:"), (IMP)nvBtn, "v@:@");
	addMethod(c, S("nvBg:"), (IMP)nvBg, "v@:@");
	addMethod(c, S("nvIn:"), (IMP)nvIn, "v@:@");
}
#else   /* the Apple silicon pane: real Macs only */
static CGFloat gNvBase;
static void nvBuild(id page, CGFloat yl) { (void)page; }
static void nvOpened(void) {}
static void nvOpenCheck(void) {}
static void nvRegister(Class c) {}
#endif
