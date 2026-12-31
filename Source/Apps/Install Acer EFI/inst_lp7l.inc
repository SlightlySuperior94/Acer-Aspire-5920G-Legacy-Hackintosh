/* ---- lp7l (contract INTEGRATION-CONTRACT.md v2 157f1ebd, 8.1): Root Patches… ----
   macOS 11 and later on this laptop, an old graphics card or Wi-Fi card: the LegacyPatch engine (our native OpenCore
   Legacy Patcher) puts acceleration back by patching the system volume. Off by default (the default trees stay rootless).
   The sheet asks the zip's own engine (Extras/legacypatch/legacypatch detect --data Extras/OCLP/lpdata.txt, read-only, as
   the user) which sets this laptop needs, and kdk-local.command find for a Kernel Debug Kit on a disk. On: Install puts the
   laptop's root-patch setup on the EFI (its catalog row whose file name holds "rootpatch", as Other Setup… would; the
   5920G's variant oclp-rootpatch where it has no row), then, in the same root run and only when install-efi succeeded:
   engine + lpdata + mfdata + kdk-local + payload DMG (SHA-256 checked when the sums file is there) into
   /Library/Application Support/LegacyPatch, wanted.txt (firstboot=1, skip=, add=, launchpad=) when none is there, the prefs
   (AutoRepatch 2/1/0, Skip), legacypatchd in /Library/LaunchDaemons (never loaded now: it runs at the next start-up), and
   the Kernel Debug Kit through kdk-local.command install when ticked. A system that is already root patched
   (OpenCore-Legacy-Patcher.plist) keeps the root-patch setup: Install refuses the rootless one for this system's own disk. */
#define LP_MAXSET 8
static id gLpSheet, gLpTg, gLpWhyL, gLpSetTg[LP_MAXSET], gLpKdkTg, gLpAuto, gLpAutoL, gLpSetsL, gLpDesc, gLpDone;
static int gLpAdvLay = 1;                          /* r1: the layout the sheet has: 1 as built (Advanced), 0 Basic (lpLay) */
static int gLpModal, gLpLoading, gLpNSet, gLpSetKdk[LP_MAXSET], gLpSetMod[LP_MAXSET], gLpEng, gLpRan, gLpDmg, gLpCfIdx = -1, gLpCfKnown,
	gLpVariant, gLpOn, gLpWantCf, gLpKdkShown;
static char gLpHost[200];                          /* c24: the engine's own "not on this macOS" (check_host_os), empty: fine */
static void lpMainFill(void);
static char gLpFile[256], gLpSet[LP_MAXSET][40], gLpKdk[1024], gLpKdkName[128], gLpCfPath[120];
static int lpPatched(void) { return access("/System/Library/CoreServices/OpenCore-Legacy-Patcher.plist", 0) == 0; }
static int lpArm(void) {
	int arm = 0;
	size_t an = sizeof(arm);
	return sysctlbyname("hw.optional.arm64", &arm, &an, 0, 0) == 0 && arm;
}
static const char *lpTitle(const char *c) {        /* the set class (lpdata's row id) in plain words */
	static const char *const m[][2] = {
		{"NvidiaTesla", "NVIDIA GeForce 8000 \xE2\x80\x93 300 (Tesla)"}, {"NvidiaKepler", "NVIDIA GeForce 600 \xE2\x80\x93 700 (Kepler)"},
		{"NvidiaWebDriver", "NVIDIA Web Driver"}, {"IntelGMAX3100", "Intel GMA X3100"}, {"IntelIronLake", "Intel HD Graphics (2010)"},
		{"IntelSandyBridge", "Intel HD Graphics 3000"}, {"IntelIvyBridge", "Intel HD Graphics 4000"},
		{"IntelHaswell", "Intel HD / Iris (Haswell)"}, {"IntelBroadwell", "Intel HD / Iris (Broadwell)"},
		{"IntelSkylake", "Intel HD 520 / 530 (Skylake)"}, {"AMDTeraScale1", "AMD Radeon HD 2000 \xE2\x80\x93 4000"},
		{"AMDTeraScale2", "AMD Radeon HD 5000 \xE2\x80\x93 6000"}, {"AMDLegacyGCN", "AMD Radeon HD 7000 \xE2\x80\x93 R9 (GCN)"},
		{"AMDPolaris", "AMD Radeon RX 400 \xE2\x80\x93 500"}, {"AMDVega", "AMD Radeon Vega"}, {"AMDNavi", "AMD Radeon RX 5000"},
		{"DisplayBacklight", "Screen brightness"}, {"GraphicsMultiplexer", "Graphics switching"},
		{"LegacyAudio", "Sound (older chips)"}, {"ModernAudio", "Sound"}, {"LegacyWireless", "Older Wi-Fi cards"},
		{"ModernWireless", "Wi-Fi (BCM94360 family)"}, {"PCIeFaceTimeCamera", "FaceTime camera"}, {"T1SecurityChip", "T1 chip"},
		{"USB11Controller", "USB 1.1 ports (keyboard, trackpad, camera)"}, {"Mod.CPUMissingAVX", "Processors without AVX (OCLP-Mod)"},
		{"Mod.KeyboardBacklight", "Keyboard light (OCLP-Mod)"}, {"Mod.LegacyLaunchpad", "Classic Launchpad (OCLP-Mod)"},
		{"Mod.LegacyUSBHOST", "Older USB host (OCLP-Mod)"}};
	for (size_t i = 0; i < sizeof(m) / sizeof(m[0]); i++)
		if (!strcmp(m[i][0], c))
			return m[i][1];
	return c;
}
static int lpThisSystem(void) {                    /* the System pick covers the macOS running now, as an installed system */
	int lo, hi;
	if (kindSel() == 1)
		return 0;
	cfSpan(&lo, &hi);
	return gDarwin >= lo && gDarwin <= hi;
}
static int lpActive(void) {                        /* Install puts the root-patch setup on and stages the patches */
	if (!gLpOn)
		return 0;
	if (gLpVariant)
		return 1;
	return gLpCfPath[0] && !strcmp(gCfPath, gLpCfPath);
}
static const char *lpVarEnv(void) {                /* presets(): the 5920G's variant in place of the hardware picks */
	static char b[700];
	if (!lpActive() || !gLpVariant || gCfPath[0])
		return 0;
	const char *g = strstr(hwEnv(), " EFI5920G_PRESET_GPU=");
	snprintf(b, sizeof(b), " EFI5920G_PRESET_VARIANT=oclp-rootpatch%s%s", g ? g : "", devEnv());
	return b;
}
static void lpAsync(void) {                        /* detect + kdk find from the zip, in the background; tick: -> lpDone */
	static int n;
	static char cmd[3200];
	char q[1100], qf[300];
	if (gLpLoading)
		unlink(gLpFile);
	snprintf(gLpFile, sizeof(gLpFile), "%s/lp-%d", runDir(), ++n);
	shq(gSrc, q, sizeof(q));
	shq(gLpFile, qf, sizeof(qf));
	snprintf(cmd, sizeof(cmd), "( E=%s/Extras; L=\"$E/legacypatch/legacypatch\"; { [ -f \"$L\" ] && echo LPAPP:eng=1; "
		"[ -f \"$E/OCLP/LegacyPatch-Payloads.dmg\" ] && echo LPAPP:dmg=1; "
		"[ -x \"$L\" ] && [ -f \"$E/OCLP/lpdata.txt\" ] && \"$L\" detect --data \"$E/OCLP/lpdata.txt\" 2>/dev/null | grep '^LP:'; "
		"[ -x \"$L\" ] && [ -f \"$E/OCLP/lpdata.txt\" ] && \"$L\" validate --data \"$E/OCLP/lpdata.txt\" 2>/dev/null | grep '^LP:check_host_os=fail:'; "
		"[ -f \"$E/legacypatch/kdk-local.command\" ] && /bin/bash \"$E/legacypatch/kdk-local.command\" find 2>/dev/null | grep '^KDK:file='; "
		"} > %s.part; mv %s.part %s ) > /dev/null 2>&1 < /dev/null &", q, qf, qf, qf);
	gLpLoading = 1;
	bgSys(cmd);                                     /* ui7m-c5: the shell starts on a worker thread */
}
static void lpFill(void);
static void lpHostText(const char *t) {            /* "the graphics patch is made for macOS 26.7, this is 26.3.2 - update macOS first" as sentences */
	const char *d = strstr(t, " - ");
	if (d)
		snprintf(gLpHost, sizeof(gLpHost), "%.*s. %s.", (int)(d - t), t, d + 3);
	else
		snprintf(gLpHost, sizeof(gLpHost), "%s.", t);
	char *u = d ? gLpHost + (d - t) + 2 : 0;
	if (gLpHost[0] >= 'a' && gLpHost[0] <= 'z')
		gLpHost[0] -= 32;
	if (u && *u >= 'a' && *u <= 'z')
		*u -= 32;
}
static void lpDone(void) {
	FILE *f = fopen(gLpFile, "r");
	char line[1300];
	gLpLoading = 0;
	gLpNSet = gLpEng = gLpRan = gLpDmg = 0;
	gLpKdk[0] = gLpKdkName[0] = gLpHost[0] = 0;
	if (f) {
		while (fgets(line, sizeof(line), f)) {
			for (char *e = line; *e; e++)
				if (*e == '\r' || *e == '\n') {
					*e = 0;
					break;
				}
			if (!strcmp(line, "LPAPP:eng=1"))
				gLpEng = 1;
			else if (!strncmp(line, "LP:engine=", 10))   /* c7d: its first line of every answer */
				gLpRan = 1;
			else if (!strncmp(line, "LP:check_host_os=fail:", 22))
				lpHostText(line + 22);
			else if (!strcmp(line, "LPAPP:dmg=1"))
				gLpDmg = 1;
			else if (!strncmp(line, "LP:set=", 7) && gLpNSet < LP_MAXSET) {   /* Class|mk|native=0|items=N|kdk=K|... */
				char *c = line + 7, *bar = strchr(c, '|');
				if (!bar || !strstr(bar, "|native=0|") || strstr(bar, "|items=0|"))
					continue;
				*bar = 0;
				snprintf(gLpSet[gLpNSet], sizeof(gLpSet[0]), "%s", c);
				gLpSetKdk[gLpNSet] = strstr(bar + 1, "|kdk=1") != 0;
				gLpSetMod[gLpNSet] = !strncmp(c, "Mod.", 4);
				gLpNSet++;
			} else if (!strncmp(line, "KDK:file=", 9) && strcmp(line + 9, "none")) {
				char *bar = strrchr(line + 9, '|');
				if (bar) {
					*bar = 0;
					snprintf(gLpKdkName, sizeof(gLpKdkName), "%s", bar + 1);
				}
				snprintf(gLpKdk, sizeof(gLpKdk), "%s", line + 9);
			}
		}
		fclose(f);
	}
	unlink(gLpFile);
	for (int i = 0; gLpSheet && i < gLpNSet; i++)   /* OCLP-Mod parts start off, the rest on */
		uiToggleSet(gLpSetTg[i], !gLpSetMod[i]);
	lpFill();
}
static void lpCfIn(void) {                         /* cfDone: the laptop's setups are in; the root-patch one, if any */
	int ks = kindSel(), best = -1;
	const char *want = ks == 2 ? "installed-mkext" : "installed";
	if (!gLpWantCf)
		return;
	gLpWantCf = 0;
	for (int i = 0; i < gNCf; i++) {
		const char *b = strrchr(gCf[i].path, '/');
		if (!strstr(b ? b + 1 : gCf[i].path, "rootpatch") || !cfFits(i) || !strncmp(gCf[i].kind, "installer", 9))
			continue;
		if (best < 0 || (!strcmp(gCf[i].kind, want) && strcmp(gCf[best].kind, want)))
			best = i;
	}
	gLpCfIdx = best;
	gLpCfKnown = 1;
	lpFill();
}
static int lpVariantOk(void) {                     /* the 5920G: oclp-rootpatch is one of the variants listed now */
	const char *v = devVl(curL());
	return v && strstr(v, "oclp-rootpatch") != 0;
}
static int lpHaveSetup(void) { return gLpCfIdx >= 0 || lpVariantOk(); }
static const char *lpWhyNot(void) {                /* 0: the switch may be turned on */
	if (realMac() || macMode())
		return "Root patches are for PC laptops. A real Mac uses Apple\xE2\x80\x99s own macOS for its graphics.";
	if (lpArm())
		return "Root patches are for Intel laptops.";
	if (gDarwin < 20)
		return "Root patches are for macOS 11 and later. Start from that system, then open this again.";
	if (curL() < 0 || isMore(curL()))
		return curL() < 0 ? "Pick the laptop first." : "This laptop\xE2\x80\x99s ready EFI has no root-patch setup yet.";
	if (!lpThisSystem())
		return "Pick the system running now (and Use For: Installed system): the patches go on this system.";
	if (gLpLoading || (gLpWantCf && !gLpCfKnown))
		return "Checking the graphics and Wi-Fi cards\xE2\x80\xA6";
	if (!gLpEng)
		return "This folder cannot patch graphics. Use the newest EFI download.";   /* r1 (D-066) */
	if (!gLpRan && gLpDmg)
		return gDarwin >= 22 ? "The patch engine could not run; macOS may have blocked it. Allow it in System Settings > "
			"Privacy & Security, then open this again." : "The patch engine could not run; macOS may have blocked it. Allow "
			"it in System Preferences > Security & Privacy, then open this again.";
	if (!gLpNSet && gLpRan)
		return "This laptop\xE2\x80\x99s hardware works without root patches on this system.";
	if (!gLpDmg)
		return "The patch files are missing from this folder. Open the app from the EFI-5920G-READY disk image, which has them.";   /* ui7m-c4 reviewer: COMP_LP since 1530j */
	if (gLpHost[0] && !lpPatched())
		return gLpHost;
	if (!lpHaveSetup())
		return "This laptop has no root-patch setup for this system in this folder yet.";
	return 0;
}
static void lpSync(void) {                         /* the switch and the main window follow gLpOn */
	if (gLpOn && !gLpVariant && gLpCfIdx >= 0 && gLpCfIdx < gNCf) {
		sdUse(gLpCfIdx);                           /* as Use This Setup (the same fields) */
		snprintf(gLpCfPath, sizeof(gLpCfPath), "%s", gCf[gLpCfIdx].path);
	} else if (gLpOn && !gLpCfPath[0] && lpVariantOk()) {
		gLpVariant = 1;
		if (gCfPath[0])
			cfClear();
	}
	refreshChoices();
}
static void lpFill(void) {
	lpMainFill();
	if (!gLpSheet)
		return;
	const char *why = lpWhyNot();
	int patched = lpPatched() && lpThisSystem() && curT() >= 0 && onSysDisk(curT());
	if (patched && !why && !gLpOn) {               /* 8.1: an already patched system keeps the root-patch setup */
		gLpOn = 1;
		lpSync();
	}
	uiToggleSet(gLpTg, gLpOn && !why);
	uiToggleEnable(gLpTg, !why && !patched && !gBusy);
	if (why)
		setText(gLpWhyL, why);
	else if (patched)
		setText(gLpWhyL, "This system is patched already, so this stays on. To turn it off, revert the patches in "
			"Settings\xE2\x80\xA6 \xE2\x80\xBA Patches first.");   /* r1 (D-066): the plain words */
	else if (gLpOn)
		setText(gLpWhyL, "On: the patches go on at the next startup after Install.");
	else
		setText(gLpWhyL, gLpAdvLay ? "Off: this system stays as Apple made it. The rows below are the patches it would get." :
			"Off: this system stays as Apple made it.");
	int any = !why;
	mBool(gLpSetsL, "setHidden:", !any || !gLpAdvLay);   /* r1 (D-067): the patch rows are Advanced; lpStage reads every switch as before */
	for (int i = 0; i < LP_MAXSET; i++) {
		int show = any && i < gLpNSet && gLpAdvLay;
		uiToggleHide(gLpSetTg[i], !show);
		if (show) {
			uiToggleSetTitle(gLpSetTg[i], lpTitle(gLpSet[i]));
			uiToggleEnable(gLpSetTg[i], gLpOn && !gBusy);
		}
	}
	int kdk = 0;
	for (int i = 0; i < gLpNSet; i++)
		if (gLpSetKdk[i])
			kdk = 1;
	int kshow = any && kdk && gLpKdk[0];
	gLpKdkShown = kshow;
	uiToggleHide(gLpKdkTg, !kshow || !gLpAdvLay);   /* r1 (D-068): hidden in Basic; kshow and gLpKdkShown as they were, so the kit is still installed */
	if (kshow) {
		char t[220];
		snprintf(t, sizeof(t), "Also install the Kernel Debug Kit (%s)", gLpKdkName[0] ? gLpKdkName : "found on a disk");
		uiToggleSetTitle(gLpKdkTg, t);
		uiToggleEnable(gLpKdkTg, gLpOn && !gBusy);
	}
	mBool(gLpAuto, "setHidden:", !any);
	mBool(gLpAutoL, "setHidden:", !any);
	mBool(gLpAuto, "setEnabled:", gLpOn && !gBusy);
}
static void lpKeep(int on);
static void lpPicked(id self, SEL _c, id sender) {
	if (gBusy || lpWhyNot())
		return;
	if (sender == gLpTg) {
		gLpOn = uiToggleOn(gLpTg);
		lpKeep(gLpOn);                         /* c24: remembered, as the main window's tick */
		if (!gLpOn) {
			if (gLpCfPath[0] && !strcmp(gCfPath, gLpCfPath))
				cfClear();
			gLpCfPath[0] = 0;
			gLpVariant = 0;
			refreshChoices();
			say("Graphics acceleration: off.");   /* r1 (D-070) */
		} else {
			lpSync();
			say("Graphics acceleration: on. It takes effect at the next startup after Install.");
		}
	}
	lpFill();
}
static void lpSheetEnd(void) {
	id app = m0(C("NSApplication"), "sharedApplication");
	if (gLpModal)
		m0(app, "stopModal");
	else
		m1(app, "endSheet:", gLpSheet);
	m1(gLpSheet, "orderOut:", (id)0);
}
static void lpButton(id self, SEL _c, id sender) { lpSheetEnd(); }
static void lpSheetBuild(void) {
	const CGFloat w = 600, h = 392;
	gLpSheet = ((id (*)(id, SEL, NSRect, unsigned long, unsigned long, BOOL))objc_msgSend)(m0(C("NSPanel"), "alloc"),
		S("initWithContentRect:styleMask:backing:defer:"), R(0, 0, w, h), 1, 2, 0);
	mBool(gLpSheet, "setReleasedWhenClosed:", 0);
	id cv = mRect(m0(C("AcerInstFlip"), "alloc"), "initWithFrame:", R(0, 0, w, h));
	m1(gLpSheet, "setContentView:", cv);
	m0(cv, "release");
	id was = gView;
	gView = cv;
	label(R(20, 14, w - 40, 20), "Graphics Acceleration", 14.0, 1, 0);
	gLpDesc = label(R(20, 36, w - 40, 58), "On macOS 11 and later, old graphics and Wi-Fi cards only work fully once the system is patched. Undo it any time in AspireSMC\xE2\x80\x99s Settings\xE2\x80\xA6 \xE2\x80\xBA Patches.",
		11.0, 0, grey(0.40));
	gLpTg = uiToggle(gView, R(20, 100, w - 40, 24), "Graphics acceleration", gTarget, S("lpPicked:"), 0);
	uiToggleTip(gLpTg, "Lets an old graphics or Wi-Fi card work fully. Starts after Install and a restart.");
	gLpWhyL = label(R(22, 128, w - 44, 30), "", 11.0, 0, grey(0.42));
	gLpSetsL = label(R(20, 166, w - 40, 17), "Patches this laptop gets:", 12.0, 0, grey(0.0));
	for (int i = 0; i < LP_MAXSET; i++) {
		CGFloat x = i & 1 ? 20 + (w - 40) / 2 : 20, y = 190 + (i / 2) * 28;
		gLpSetTg[i] = uiToggle(gView, R(x, y, (w - 40) / 2 - 8, 24), "", gTarget, S("lpPicked:"), 1);
		uiToggleTip(gLpSetTg[i], "Turn off to leave this part of the system as it is.");
		uiToggleHide(gLpSetTg[i], 1);
	}
	gLpKdkTg = uiToggle(gView, R(20, 304, w - 40, 24), "Also install the Kernel Debug Kit", gTarget, S("lpPicked:"), 1);
	uiToggleTip(gLpKdkTg, "Some patches need this kit from Apple. Install copies the one found on a disk here.");
	uiToggleHide(gLpKdkTg, 1);
	gLpAutoL = label(R(20, 338, 170, 17), "After macOS updates:", 12.0, 0, grey(0.0));
	((void (*)(id, SEL, long))objc_msgSend)(gLpAutoL, S("setAlignment:"), UI_RIGHT);
	gLpAuto = popup(R(196, 334, 260, 26), "lpPicked:");
	m1(gLpAuto, "addItemWithTitle:", ns("Ask Me First"));
	m1(gLpAuto, "addItemWithTitle:", ns("Patch Again Automatically"));
	m1(gLpAuto, "addItemWithTitle:", ns("Leave Alone"));
	m1(gLpAuto, "setToolTip:", ns("What to do when a macOS update takes the patches off."));
	id done = button(R(w - 16 - 100, h - 46, 100, 32), "Done", "lpButton:", -1);
	m1(done, "setToolTip:", ns("Closes this sheet. The choices are used at the next Install."));
	m1(done, "setKeyEquivalent:", ns("\r"));
	escTwin(gView, done, "lpButton:");   /* acer-esc1 */
	gLpDone = done;
	gView = was;
}
/* r1 (D-067, D-068): Basic has no patch rows and no Kernel Debug Kit switch, so After macOS updates, Done and the sheet's
   lower edge move up by the room those rows had (168 pt), and back for Advanced. Only from lpPressed, while the sheet is
   closed: an open sheet keeps its shape even if Advanced comes on meanwhile (the pane's Change), and lpFill hides by
   gLpAdvLay, the layout the sheet has, for the same reason. Nothing is reset: every switch keeps its state. */
static void lpLay(void) {
	const CGFloat w = 600, h = 392, up = 168;
	int adv = gAdv != 0;
	if (!gLpSheet || adv == gLpAdvLay)
		return;
	gLpAdvLay = adv;
	CGFloat d = adv ? 0 : up;
	moveTo(gLpAutoL, 20, 338 - d);
	moveTo(gLpAuto, 196, 334 - d);
	moveTo(gLpDone, w - 16 - 100, h - 46 - d);
	sheetTall(gLpSheet, w, h - d);                 /* sheet13 */
}
static void lpSheetMake(void) {
	if (gLpSheet)
		return;
	lpSheetBuild();
	for (int i = 0; i < LP_MAXSET; i++)            /* the defaults: every set on except OCLP-Mod ones (set as the list comes in) */
		uiToggleSet(gLpSetTg[i], 1);
}
static void lpPressed(id self, SEL _c, id sender) {
	if (gBusy || cfVisible(gLpSheet) || cfVisible(gCfSheet) || cfVisible(gSheet) || m0(m0(C("NSApplication"), "sharedApplication"), "modalWindow"))
		return;
	lpSheetMake();
	gLpCfKnown = 0;
	gLpCfIdx = -1;
	if (cfAllowed() && !isMore(curL()) && gDarwin >= 20) {
		gLpWantCf = 1;
		cfAsync();                                 /* the laptop's setups; tick: -> cfDone -> lpCfIn */
	}
	lpAsync();
	lpLay();
	lpFill();
	uiCtlCompact(gLpSheet);                        /* r1: before the fit, as main() does */
	uiFitTree(m0(gLpSheet, "contentView"));
	id app = m0(C("NSApplication"), "sharedApplication");
	SEL bs = S("beginSheet:modalForWindow:modalDelegate:didEndSelector:contextInfo:");
	gLpModal = !((BOOL (*)(id, SEL, SEL))objc_msgSend)(app, S("respondsToSelector:"), bs);
	if (gLpModal) {
		m0(gLpSheet, "center");
		m1(app, "runModalForWindow:", gLpSheet);
	} else
		sheetBegin(app, bs, gLpSheet);
}
/* installPressed: 1 = do not install. A root patched system's own disk keeps the root-patch setup (8.1), and a root-patch
   choice that no longer fits (another laptop or system picked since) is said, not dropped quietly. */
static int lpAutoStep(void);
static int lpRefuse(void) {
	if (lpAutoStep()) {
		say("Still checking the graphics and Wi-Fi cards. Press Install again in a moment.");
		return 1;
	}
	int t = curT(), mine = t >= 0 && onSysDisk(t) && lpThisSystem() && !realMac() && !macMode();
	const char *msg = 0;
	if (mine && lpPatched() && !lpActive())
		msg = "This system has root patches. Revert them in Settings\xE2\x80\xA6 \xE2\x80\xBA Patches first, or keep the root-patch setup.";
	else if (gLpOn && !lpActive())
		msg = "Root patches are no longer set up: the laptop, system or setup changed since they were turned on.";
	if (!msg)
		return 0;
	id al = m0(m0(C("NSAlert"), "alloc"), "init");
	m1(al, "setMessageText:", ns("Not installed yet"));
	m1(al, "setInformativeText:", ns(msg));
	m1(al, "addButtonWithTitle:", ns("Graphics Acceleration\xE2\x80\xA6"));
	m1(al, "addButtonWithTitle:", ns("Cancel"));
	long a = mGetLong(al, "runModal");
	m0(al, "release");
	gLpOn = 0;
	gLpVariant = 0;
	lpMainFill();
	say(msg);
	if (a == 1000)
		lpPressed(0, 0, 0);
	return 1;
}
#include "../common/lp_put.h"                     /* the checked file list and lp_put() */
/* start(): the staging, after install-efi (rc 0) in the same root run */
static void lpStage(char *out, size_t n) {
	const char *home = getenv("HOME");
	char qs[1100], qk[2100], qp[300], skip[400] = "", add[400] = "", arr[500] = "";
	out[0] = 0;
	if (!lpActive())
		return;
	for (int i = 0; i < gLpNSet; i++) {
		int on = uiToggleOn(gLpSetTg[i]);
		char *d = gLpSetMod[i] ? (on ? add : 0) : (on ? 0 : skip);
		if (d)
			snprintf(d + strlen(d), 400 - strlen(d), "%s%s", d[0] ? "," : "", gLpSet[i]);
		if (!gLpSetMod[i] && !on)
			snprintf(arr + strlen(arr), sizeof(arr) - strlen(arr), " %s", gLpSet[i]);
	}
	int ar = selIndex(gLpAuto), arv = ar == 1 ? 1 : ar == 2 ? 0 : 2;   /* Ask 2, Automatically 1, Leave Alone 0 */
	int kdk = gLpKdk[0] && gLpKdkShown && uiToggleOn(gLpKdkTg);
	shq(gSrc, qs, sizeof(qs));
	shq(gProg, qp, sizeof(qp));
	shq(gLpKdk, qk, sizeof(qk));
	snprintf(out, n, "if [ $rc = 0 ]; then echo; echo '==== Root patches (LegacyPatch) ===='; E=%s/Extras; "
		"d='/Library/Application Support/LegacyPatch'; lpok=1; %slp_put \"$E\" \"$d\" || lpok=0; "
		"if [ $lpok = 1 ]; then "
		"[ -f \"$d/wanted.txt\" ] || { echo firstboot=1; echo skip=%s; echo add=%s; echo launchpad=; } > \"$d/wanted.txt\"; /bin/chmod 644 \"$d/wanted.txt\"; "
		"/usr/bin/defaults write /Library/Preferences/org.aspire5920g.legacypatch AutoRepatch -int %d; "
		"%s%s%s"
		"P=/Library/LaunchDaemons/org.aspire5920g.legacypatchd.plist; printf '%%s\\n' '<?xml version=\"1.0\" encoding=\"UTF-8\"?>' "
		"'<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">' '<plist version=\"1.0\">' "
		"'<dict>' '<key>Label</key><string>org.aspire5920g.legacypatchd</string>' '<key>ProgramArguments</key><array>' "
		"'<string>/Library/Application Support/LegacyPatch/legacypatch</string><string>auto</string></array>' "
		"'<key>RunAtLoad</key><true/>' '<key>LowPriorityIO</key><true/>' '<key>ProcessType</key><string>Background</string>' "
		"'<key>StandardOutPath</key><string>/Library/Application Support/LegacyPatch/last-auto.txt</string>' "
		"'<key>StandardErrorPath</key><string>/Library/Application Support/LegacyPatch/last-auto.txt</string>' '</dict>' '</plist>' > \"$P\"; "
		"/usr/sbin/chown root:wheel \"$P\" && /bin/chmod 644 \"$P\" || { echo '  root patches: cannot set up the startup job'; lpok=0; }; "
		"%s%s%s%s%s"
		"fi; "
		"if [ $lpok = 1 ]; then echo '  root patches: engine, patch files and legacypatchd are in place. The patches go on at the next "
		"startup (Settings\xE2\x80\xA6 > Patches shows them; Revert is there too).'; else echo '  root patches were NOT set up (see above). "
		"The EFI is installed; open Graphics Acceleration\xE2\x80\xA6 again after fixing it, or use Settings\xE2\x80\xA6 > Patches.'; fi; echo \"LPRC $((1 - lpok))\" >> %s; fi; ",
		qs, LP_PUT,
		skip, add,                             /* engine 0.4.0: every key=value line (OCLP thread, 16 Dec) */
		arv,
		arr[0] ? "/usr/bin/defaults write /Library/Preferences/org.aspire5920g.legacypatch Skip -array" : "", arr, arr[0] ? "; " : "",
		kdk ? "echo '  Kernel Debug Kit:'; " : "", kdk ? rootEnv(home ? home : "/tmp") : "",
		kdk ? " /bin/bash \"$d/kdk-local.command\" install " : "", kdk ? qk : "",
		kdk ? " || echo '  the Kernel Debug Kit was not installed: Settings\xE2\x80\xA6 > Patches > Downloads\xE2\x80\xA6 can get it later'; " : "", qp);
}
/* ---- c24: the patches picked beforehand (on request) ----
   On the 5920G and the 8730G, started from macOS 11 or later and installing for that system on a disk inside the laptop, the
   same questions the sheet asks are asked at the start, and when all is there the switch goes on as if it had been clicked.
   A tick in the main window says so before Install and takes it off in one click; off is remembered (NoRootPatches). Anything
   missing: nothing is patched, and the line under the tick says why. Other laptops: only when the pane asks (OpenPatches). */
static id gLpMain, gLpMainL, gLpMainU;             /* the tick, its line, Software Update… in place of the tick */
static int gLpAutoSt, gLpOwn, gLpMainOn, gLpAsk;   /* 0 not asked, 1 reading, 2 known; put on by this; the row shows; the pane asked */
static double gLpAutoAt;
static void lpKeep(int on) {
	long v = !on;
	prefNum("NoRootPatches", &v, 1);
	gLpOwn = on;
}
static int lpAutoFits(void) {
	int l = curL(), t = curT();
	return gDarwin >= 20 && l >= 0 && t >= 0 && !isMore(l) && !realMac() && !macMode() && !lpArm() && gDetected[0] && !strcmp(gDetected, gL[l].id) &&
		(gLpAsk || !strcmp(gL[l].id, "a5920g") || !strcmp(gL[l].id, "a8730g")) && lpThisSystem() && isInternal(t);
}
static void lpOffNow(void) {
	if (gLpCfPath[0] && !strcmp(gCfPath, gLpCfPath))
		cfClear();
	gLpCfPath[0] = 0;
	gLpOn = gLpVariant = gLpOwn = 0;
}
static const char *lpMainTitle(void) {             /* what the detected sets are for */
	static char b[120];
	const char *w[4];
	int g = 0, f = 0, u = 0, a = 0, n = 0;
	for (int i = 0; i < gLpNSet; i++) {
		const char *c = gLpSet[i];
		if (gLpSetMod[i])
			continue;
		if (!strncmp(c, "Nvidia", 6) || !strncmp(c, "Intel", 5) || !strncmp(c, "AMD", 3)) g = 1;
		else if (strstr(c, "Wireless")) f = 1;
		else if (!strncmp(c, "USB", 3)) u = 1;
		else if (strstr(c, "Audio")) a = 1;
	}
	if (g) w[n++] = "graphics";
	if (f) w[n++] = "Wi-Fi";
	if (a) w[n++] = "sound";
	if (u) w[n++] = "USB";
	snprintf(b, sizeof(b), "Patch macOS for %s", n ? "" : "this laptop");
	for (int i = 0; i < n; i++)
		snprintf(b + strlen(b), sizeof(b) - strlen(b), "%s%s", !i ? "" : i == n - 1 ? " and " : ", ", w[i]);
	return b;
}
static void lpMainShow(int on) {                   /* the row's right half: the patches, or the boot code's words as before */
	if (on == gLpMainOn)
		return;
	gLpMainOn = on;
	id v[2] = {gBoot, gBootInfo};
	const CGFloat w[2] = {on ? 330 : W - 2 * LX, on ? 314 : W - 2 * LX - 18};
	for (int i = 0; i < 2; i++) {
		NSRect r;
		GET_RECT(&r, v[i], "frame");
		r.size.width = w[i];
		mRect(v[i], "setFrame:", r);
		gDevBase[i ? DV_BOOTI : DV_BOOT].size.width = w[i];
	}
}
static void lpMainFill(void) {
	if (!gLpMain)
		return;
	int rd = gLpAutoSt == 1 || gLpLoading || (gLpWantCf && !gLpCfKnown);   /* the sheet asks again when it opens */
	const char *why = rd ? 0 : lpWhyNot();
	int show = gLpAutoSt && lpAutoFits() && !(!rd && gLpRan && !gLpNSet && !lpPatched());   /* nothing to patch: no row */
	int upd = show && why == gLpHost && strstr(gLpHost, "pdate macOS") != 0;
	BOOL under = ((BOOL (*)(id, SEL))objc_msgSend)(gBootInfo, S("isHidden"));   /* sel-ok: a label (NSView isHidden 10.3) */
	char b[200], a[24], z[40];
	lpMainShow(show);
	mBool(gLpMain, "setHidden:", !show || upd);
	mBool(gLpMainU, "setHidden:", !upd);
	mBool(gLpMainL, "setHidden:", !show || under);
	if (!show)
		return;
	setText(gBootInfo, "Needed to start from this disk. The old code is saved.");
	m1(gLpMain, "setTitle:", ns(gLpAutoSt == 2 && gLpNSet ? lpMainTitle() : "Patch macOS for this laptop"));
	mLong(gLpMain, "setState:", lpActive());
	mBool(gLpMain, "setEnabled:", !rd && !why && !gBusy && !lpPatched());
	mBool(gLpMainU, "setEnabled:", !gBusy);
	if (rd)
		snprintf(b, sizeof(b), "Checking the graphics and Wi-Fi cards\xE2\x80\xA6");
	else if (why == gLpHost && why && strstr(why, "macOS ") && sscanf(strstr(why, "macOS "), "macOS %20[0-9.], this is %30[0-9.]", a, z) == 2) {
		size_t k = strlen(z);
		if (k && z[k - 1] == '.')
			z[k - 1] = 0;
		snprintf(b, sizeof(b), upd ? "The patches need macOS %s, this is %s." : "The patches go up to macOS %s, this is %s. Not patched.", a, z);
	} else if (why)
		snprintf(b, sizeof(b), "Not patched: %s", !gLpEng || !gLpDmg ? "the patch files are not in this folder." : !gLpRan ?
			"macOS stopped the patcher from running." : !lpHaveSetup() ? "no patch setup for this system here." : "they are not made for this macOS.");
	else if (lpPatched())
		snprintf(b, sizeof(b), "Patched already, so this stays on.");
	else
		snprintf(b, sizeof(b), "%s", lpActive() ? "Changes macOS. Its protection (SIP) is partly off." : strstr(lpMainTitle(), "graphics") ?
			"macOS stays as Apple made it, without 3D graphics." : "macOS stays as Apple made it.");
	setText(gLpMainL, b);
	const char *tip = why ? why : lpPatched() ? "Take the patches out in Settings\xE2\x80\xA6 \xE2\x80\xBA Patches first." :
		"The patches go on at the next startup after Install.";
	m1(gLpMain, "setToolTip:", ns(tip));
	m1(gLpMainL, "setToolTip:", ns(tip));
}
static void lpMainPressed(id self, SEL _c, id sender) {
	int on = mGetLong(gLpMain, "state") != 0;
	if (gBusy || gLpLoading || gLpAutoSt != 2 || lpWhyNot()) {
		lpMainFill();
		return;
	}
	lpKeep(on);
	if (on) {
		gLpOn = 1;
		gLpVariant = 0;
		gLpCfPath[0] = 0;
		lpSync();
	} else {
		lpOffNow();
		refreshChoices();
	}
	lpFill();
	say(on ? "The patches go on at the next startup after Install." : "macOS stays as Apple made it.");
}
static void lpMainUpdate(id self, SEL _c, id sender) {   /* only where macOS itself is older than the patches */
	bgSys(gDarwin >= 22 ? "/usr/bin/open 'x-apple.systempreferences:com.apple.Software-Update-Settings.extension' > /dev/null 2>&1 &" :
		"/usr/bin/open 'x-apple.systempreferences:com.apple.preferences.softwareupdate' > /dev/null 2>&1 &");
}
static int lpAutoStep(void) {                      /* from the timer and before Install; 1: still reading */
	static char was[120];
	char key[120] = "";
	if (!gLpMain || gBusy || gListing || cfVisible(gLpSheet))
		return 0;
	int fits = lpAutoFits();
	if (fits)
		snprintf(key, sizeof(key), "%s|%s|%d|%d|%s|%d", gL[curL()].id, cfBuild(), curR(), gCfKeepKind >= 0 ? gCfKeepKind : kindSel(), gT[curT()].id, gLpAsk);
	if (strcmp(key, was)) {                        /* another laptop, system, use or disk: from the start */
		snprintf(was, sizeof(was), "%s", key);
		gLpAutoSt = 0;
		if (gLpOwn)
			lpOffNow();
		if (gLpMainOn) {                       /* the row goes: the words it changed come back */
			lpMainFill();
			refreshChoices();
		}
	}
	if (!fits)
		return 0;
	if (gLpOwn && gLpOn && !lpActive()) {          /* another setup was picked: that one counts */
		gLpOn = gLpVariant = gLpOwn = 0;
		gLpCfPath[0] = 0;
		lpFill();
	}
	if (!gLpAutoSt) {
		if (gCfLoading || gVlLoading || cfVisible(gCfSheet))
			return 0;
		lpSheetMake();                         /* its switches are what lpStage reads; it stays closed */
		gLpCfKnown = 0;
		gLpCfIdx = -1;
		if (cfAllowed()) {
			gLpWantCf = 1;
			cfAsync();
		}
		lpAsync();
		gLpAutoSt = 1;
		gLpAutoAt = CFAbsoluteTimeGetCurrent();
		lpMainFill();                          /* the row is there, then the words that depend on it */
		refreshChoices();
		return 1;
	}
	if (gLpAutoSt == 1) {
		if ((gLpLoading || (gLpWantCf && !gLpCfKnown)) && CFAbsoluteTimeGetCurrent() - gLpAutoAt < 60.0)
			return 1;
		long no = 0;
		gLpLoading = 0;                        /* after a minute: no answer, so nothing is patched and the row says why */
		gLpWantCf = 0;
		gLpAutoSt = 2;
		prefNum("NoRootPatches", &no, 0);
		if ((!no || gLpAsk) && !gLpOn && !lpWhyNot()) {
			gLpOn = gLpOwn = 1;
			lpSync();
		}
		lpFill();
	}
	return 0;
}
static void lpTick(void) {                         /* tick: (the existing timer) */
	if (gLpLoading && access(gLpFile, 0) == 0)
		lpDone();
	lpAutoStep();
}
