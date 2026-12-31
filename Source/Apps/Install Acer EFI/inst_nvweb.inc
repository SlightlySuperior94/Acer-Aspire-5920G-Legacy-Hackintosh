/* inst_nvweb.inc (nvweb, 23 Dec 2026): "NVIDIA Web Driver..." in the app menu and, on 10.8 - 10.13, in the Extras sheet
   where 11+ has Root Patches.... Both are there only on a hackintosh with an NVIDIA card that gains, or with the driver in
   (nvgain: N line of listAsync, the script's `show`), and the script (../common/nvweb.h; else the one in this download). The sheet: the switch, what the script says, Restart. On
   11+ it is the contract's one line and Root Patches.... Status: in the background when the sheet opens, tick: reads it. */
static id gNvSheet, gNvTg, gNvT, gNvBar, gNvB[2];
static int gNvModal, gNvLoading, gNvWantOn;
static char gNvFile[256];
static int nvHave(void) {                          /* 2 installed, 1 in this download, 0 none */
	char p[1300];
	if (nvPath())
		return 2;
	snprintf(p, sizeof(p), "%s/" NV_REL, gSrc);
	return access(p, 4) == 0;
}
static const char *nvProbe(void) {                 /* listAsync: one more command, with the script (gDarwin comes with the same list) */
	char p[1300];
	snprintf(p, sizeof(p), "%s/" NV_REL, gSrc);    /* this download's own: an installed one may be older */
	return !lpArm() && access(p, 4) == 0 ? "/bin/bash ./" NV_REL " show 2>/dev/null | /usr/bin/grep -q '^NVWEB:show=1' && printf 'N\\t1\\n'; " : "";
}
static void nvItem(void) {                         /* the lists are in: the menu item, made once */
	if (!gNvGpu || gNvIt || !gNvMenu || (!nvRange(gDarwin) && gDarwin < 20) || realMac() || !nvHave())
		return;
	gNvIt = ((id (*)(id, SEL, id, SEL, id))objc_msgSend)(m0(C("NSMenuItem"), "alloc"), S("initWithTitle:action:keyEquivalent:"),
		ns(nvRange(gDarwin) ? "Graphics Driver\xE2\x80\xA6" : "NVIDIA Web Driver\xE2\x80\xA6"), S("nvPressed:"), ns(""));   /* r1 (D-056): named as its sheet on 10.8 to 10.13; macOS 11+ (Advanced only, D-055) keeps the old name */
	m1(gNvIt, "setTarget:", gTarget);
	m1(gNvIt, "setToolTip:", ns(nvRange(gDarwin) ? "Chooses between Apple\xE2\x80\x99s graphics driver and NVIDIA\xE2\x80\x99s own (OS X 10.10 to macOS 10.13)." :
		"What an NVIDIA card needs on this version of macOS."));
	long i = ((long (*)(id, SEL, id))objc_msgSend)(gNvMenu, S("indexOfItem:"), gNvAfter);
	((void (*)(id, SEL, id, long))objc_msgSend)(gNvMenu, S("insertItem:atIndex:"), gNvIt, i + 1);
}
static void nvSync(void) {
	char b[1300];
	int old = gDarwin >= 20, busy = gState == ST_NVWEB, btn = old || (!busy && !gNvMsg[0] && nvPending());
	if (!gNvSheet)
		return;
	if (old)
		snprintf(b, sizeof(b), NV_OLD11);
	else if (busy)
		snprintf(b, sizeof(b), "%s", nvStep(gNvWantOn));
	else
		nvText(b, sizeof(b));
	mRect(gNvT, "setFrame:", R(22, old ? 44 : 72, 416, busy ? 60 : 84));   /* the bar's place too while it is hidden */
	setText(gNvT, b);
	uiToggleSet(gNvTg, busy ? gNvWantOn : nvOn());
	uiToggleEnable(gNvTg, !busy && !gBusy && !gNvLoading && nvCan());
	mBool(gNvBar, "setHidden:", !busy);
	m1(gNvBar, busy ? "startAnimation:" : "stopAnimation:", (id)0);
	mBool(gNvB[0], "setHidden:", !btn);
	mBool(gNvB[1], "setEnabled:", !busy);
}
static void nvList(void) {                         /* status, as the user */
	static int n;
	char cmd[3600], p[1300], q[2700], qf[600];
	if (gDarwin >= 20 || gNvLoading)
		return;
	snprintf(gNvFile, sizeof(gNvFile), "%s/nv-%d", runDir(), ++n);
	snprintf(p, sizeof(p), "%s/" NV_REL, gSrc);
	shq(nvPath() ? nvPath() : p, q, sizeof(q));
	shq(gNvFile, qf, sizeof(qf));
	int k = snprintf(cmd, sizeof(cmd), "( { /bin/bash %s status 2>/dev/null; " NV_RUNS "; } > %s.part; mv %s.part %s ) > /dev/null 2>&1 < /dev/null &",
		q, qf, qf, qf);
	gNvLoading = k > 0 && (size_t)k < sizeof(cmd) && bgSys(cmd);
}
static void nvTick(void) {                         /* tick: the status is in */
	char l[400];
	NvWeb w;
	if (!gNvLoading || access(gNvFile, 0) != 0)
		return;
	gNvLoading = 0;
	nvStart(&w);
	FILE *f = fopen(gNvFile, "r");
	while (f && fgets(l, sizeof(l), f))
		nvLine(&w, l, "");
	if (f)
		fclose(f);
	unlink(gNvFile);
	nvTake(&w);
	nvSync();
}
static void nvFinished(const char *why, int nopw) {   /* the run ended (finished), or never started */
	nvEnd(gNvWantOn, nopw);
	char b[1300];
	gState = ST_IDLE;
	if (why && !nopw)
		snprintf(gNvMsg, sizeof(gNvMsg), "%s", why);
	bar(0, 0);                                     /* r1 (installer#5) */
	nvText(b, sizeof(b));
	say(b);
	finishIdle();
	nvList();                                      /* the real state again; no switching until it is in */
	nvSync();
}
static void nvPicked(id self, SEL _c, id sender) {
	static char cmd[12000];
	char run[6000], qs[2700], q1[300], q2[300];
	int on = uiToggleOn(gNvTg), n;
	const char *home = getenv("HOME");
	if (gState != ST_IDLE || gBusy || gNvLoading || !nvCan() || on == nvOn()) {
		nvSync();
		return;
	}
	if (rs9Stop()) {                               /* restart9 */
		nvSync();
		return;
	}
	nvStart(&gNvRun);
	gNvWantOn = on;
	gNvMsg[0] = 0;
	begin("Switching the NVIDIA Web Driver (enter your password when asked)\xE2\x80\xA6");
	gSeq++;
	snprintf(gProg, sizeof(gProg), "%s/%d.progress", runDir(), gSeq);
	snprintf(gOut, sizeof(gOut), "%s/%d.out", runDir(), gSeq);
	gProgOff = gOutOff = 0;
	gExit = -999;
	shq(gProg, q1, sizeof(q1));
	shq(gOut, q2, sizeof(q2));
	if (nvPath())                                  /* the installed script: only when root alone can change it */
		n = nvRoot(run, sizeof(run), nvPath(), on) ? 1 : -1;
	else {                                         /* the download's own, as its other scripts */
		shq(gSrc, qs, sizeof(qs));
		n = snprintf(run, sizeof(run), "cd %s && " SAFE_SCRIPT("./" NV_REL, "nvidia-webdriver.command")
			"echo NVWEB:darwin=0 && %s /bin/bash ./" NV_REL " %s --yes", qs, rootEnv(home ? home : "/tmp"), on ? "on" : "off");
	}
	int k = snprintf(cmd, sizeof(cmd), "rm -f %s %s; ( echo \"Install Acer EFI %s - NVIDIA Web Driver %s\"; echo; %s; x=$?; "
		"%secho \"EXIT $x\" >> %s ) > %s 2>&1 < /dev/null &", q1, q2, appVer(), on ? "on" : "off", run, keepLog("webdriver", q2), q1, q2);
	gState = ST_NVWEB;
	nvSync();
	if (n < 0 || (size_t)n >= sizeof(run) || k < 0 || (size_t)k >= sizeof(cmd) || runRoot(cmd) != 0)   /* never a command cut short (as root) */
		nvFinished("It could not be started. Try again in a moment.", 0);
	else
		nvKept(2);                                 /* until nvEnd() */
}
static void nvButton(id self, SEL _c, id sender) {
	long t = mGetLong(sender, "tag");
	if (gState == ST_NVWEB)                        /* the sheet is the run's window until it ends */
		return;
	id app = m0(C("NSApplication"), "sharedApplication");
	if (gNvModal)
		m0(app, "stopModal");
	else
		m1(app, "endSheet:", gNvSheet);
	m1(gNvSheet, "orderOut:", (id)0);
	if (t == 1 && gDarwin >= 20)
		lpPressed(0, 0, 0);
	else if (t == 1)
		restartNow();
}
static void nvPressed(id self, SEL _c, id sender) {
	const CGFloat w = 460, h = 206;
	id app = m0(C("NSApplication"), "sharedApplication");
	int old = gDarwin >= 20;
	if (gBusy || cfVisible(gNvSheet) || cfVisible(gCfSheet) || cfVisible(gSheet) || cfVisible(gLpSheet) || m0(app, "modalWindow"))
		return;
	if (!gNvSheet) {
		gNvSheet = ((id (*)(id, SEL, NSRect, unsigned long, unsigned long, BOOL))objc_msgSend)(m0(C("NSPanel"), "alloc"),
			S("initWithContentRect:styleMask:backing:defer:"), R(0, 0, w, h), 1, 2, 0);
		mBool(gNvSheet, "setReleasedWhenClosed:", 0);
		id cv = mRect(m0(C("AcerInstFlip"), "alloc"), "initWithFrame:", R(0, 0, w, h)), was = gView;
		m1(gNvSheet, "setContentView:", cv);
		m0(cv, "release");
		gView = cv;
		label(R(20, 14, w - 40, 20), "Graphics Driver", 14.0, 1, 0);
		gNvTg = uiToggle(gView, R(20, 44, w - 40, 22), "Use NVIDIA\xE2\x80\x99s own graphics driver", gTarget, S("nvPicked:"), 0);   /* r1 (D-057) */
		uiToggleTip(gNvTg, "On uses NVIDIA\xE2\x80\x99s own driver, off uses Apple\xE2\x80\x99s. Takes effect after a restart.");
		uiToggleHide(gNvTg, old);
		gNvT = label(R(22, old ? 44 : 72, w - 44, 60), "", 11.0, 0, grey(0.40));
		gNvBar = mRect(m0(C("NSProgressIndicator"), "alloc"), "initWithFrame:", R(20, 136, w - 40, 16));
		mBool(gNvBar, "setIndeterminate:", 1);
		m1(gView, "addSubview:", gNvBar);
		m0(gNvBar, "release");
		gNvB[0] = button(R(w - 16 - 100 - (old ? 190 : 140), h - 42, old ? 190 : 140, 32), old ? "Graphics Acceleration\xE2\x80\xA6" : "Restart", "nvButton:", -1);
		mLong(gNvB[0], "setTag:", 1);
		m1(gNvB[0], "setToolTip:", ns(old ? "Closes this sheet and opens Graphics Acceleration." : "Restarts the laptop now, so the driver change takes effect."));
		gNvB[1] = button(R(w - 16 - 100, h - 42, 100, 32), "Done", "nvButton:", -1);
		m1(gNvB[1], "setKeyEquivalent:", ns("\r"));
		m1(gNvB[1], "setToolTip:", ns(old ? "Closes this sheet." : "Closes this sheet. A switch you made takes effect at the next restart."));
		escTwin(gView, gNvB[1], "nvButton:");
		gView = was;
	}
	gNvMsg[0] = 0;
	nvList();
	nvSync();
	uiCtlCompact(gNvSheet);                        /* r1: before the fit, as main() does */
	uiFitTree(m0(gNvSheet, "contentView"));
	SEL bs = S("beginSheet:modalForWindow:modalDelegate:didEndSelector:contextInfo:");
	gNvModal = !((BOOL (*)(id, SEL, SEL))objc_msgSend)(app, S("respondsToSelector:"), bs);
	if (gNvModal) {
		m0(gNvSheet, "center");
		m1(app, "runModalForWindow:", gNvSheet);
	} else
		sheetBegin(app, bs, gNvSheet);
}
