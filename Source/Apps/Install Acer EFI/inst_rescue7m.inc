/* ui7m-c4 rescue: Make Rescue USB... (on request). The work is Extras/make-rescue-usb.command (the builder's script);
   this sheet only lists, asks and shows. Contract (sent to the builder 17 Dec 00:23 UTC):
     --list (as the user):  @@DISK diskN|bytes|media name|protocol|removable   (external whole disks only: never internal, the
                            start-up disk, BackupUSB or a disk with a system on it)
                            @@EFI path|label|date   (the zip's EFI first, then the newest backups)   then @@DONE -
     --make diskN --confirm diskN --efi <path> (as root, EFI5920G_GUI=1): @@STEP n/total text, @@PCT p, then @@DONE <volume>
                            or @@FAIL reason; exit 0 / 1. The script checks the disk against the --list rules again itself.
   The person picks the stick and the start-up files, and types the stick's disk name (disk3) before Make is enabled.
   Every call here is on NSTextField / NSPopUpButton / NSProgressIndicator / NSPanel as the Extra Apps sheet uses them (10.4+);
   the typed-name check is the NSControl delegate's controlTextDidChange: (10.0+). */
#define RU_LIB "/Library/Application Support/Acer5920G/EFI-Installer/Extras/make-rescue-usb.command"
#define RU_W 520
#define RU_H 330
#define RU_MAXD 16
#define RU_MAXE 24
static char gRuScript[1200], gRuFile[300], gRuWhy[300], gRuVol[200];
static int gRuLoading, gRuModal, gRuND, gRuNE, gRuStep, gRuSteps, gRuGot;
static id gRuBtn, gRuItem, gRuSheet, gRuDisk, gRuEfi, gRuAsk, gRuField, gRuStat, gRuBar, gRuB[4];
static struct { char id[24], name[120]; unsigned long long bytes; } gRd[RU_MAXD];
static struct { char path[700], label[160]; } gRe[RU_MAXE];

static void ruFind(void) {
	snprintf(gRuScript, sizeof(gRuScript), "%s/Extras/make-rescue-usb.command", gSrc);
	if (!gSrc[0] || access(gRuScript, 0) != 0)
		snprintf(gRuScript, sizeof(gRuScript), "%s", RU_LIB);
	if (access(gRuScript, 0) != 0)
		gRuScript[0] = 0;
	if (gRuBtn)
		mBool(gRuBtn, "setHidden:", !gRuScript[0]);   /* show only what exists */
	if (gRuItem)
		mBool(gRuItem, "setEnabled:", gRuScript[0] != 0);
}
static int ruDiskOk(const char *s) {                  /* diskN only: it goes on the root command line */
	if (strncmp(s, "disk", 4) || !s[4])
		return 0;
	for (s += 4; *s; s++)
		if (*s < '0' || *s > '9')
			return 0;
	return 1;
}
static void ruSize(unsigned long long b, char *o, size_t n) {   /* decimal units, as Finder counts them */
	double g = b / 1e9;
	if (b == 0)
		snprintf(o, n, "size unknown");
	else if (g >= 1000)
		snprintf(o, n, "%.1f TB", g / 1000);
	else if (g >= 10)
		snprintf(o, n, "%.0f GB", g);
	else if (g >= 1)
		snprintf(o, n, "%.1f GB", g);
	else
		snprintf(o, n, "%.0f MB", b / 1e6);
}
static unsigned long long ruU64(const char *s) {    /* SDK-less: no strtoull */
	unsigned long long v = 0;
	for (; *s >= '0' && *s <= '9'; s++)
		v = v * 10 + (unsigned)(*s - '0');
	return v;
}
static int ruPick(id p) { return p ? (int)mGetLong(p, "indexOfSelectedItem") : -1; }
static void ruBarSet(double v, int busy) {
	if (!gRuBar)
		return;
	mBool(gRuBar, "setHidden:", !busy && v <= 0);
	mBool(gRuBar, "setIndeterminate:", busy);
	if (busy)
		m1(gRuBar, "startAnimation:", (id)0);
	else {
		m1(gRuBar, "stopAnimation:", (id)0);   /* no animation while nothing runs */
		mDouble(gRuBar, "setDoubleValue:", v);
	}
}
static void ruEnable(void) {
	if (!gRuSheet)
		return;
	int d = ruPick(gRuDisk), e = ruPick(gRuEfi), idle = gState == ST_IDLE && !gBusy, ok = 0;
	char ask[400], sz[40];
	if (d >= 0 && d < gRuND) {
		ruSize(gRd[d].bytes, sz, sizeof(sz));
		snprintf(ask, sizeof(ask), "Everything on \xE2\x80\x9C%s\xE2\x80\x9D (%s) will be erased. To go ahead, type its disk name, %s:",
			gRd[d].name, sz, gRd[d].id);
		ok = !strcmp(utf8(m0(gRuField, "stringValue")), gRd[d].id);
	} else
		snprintf(ask, sizeof(ask), "Plug in the USB stick to use (4 GB or more). Everything on it will be erased.");
	setText(gRuAsk, ask);
	mBool(gRuDisk, "setEnabled:", idle && !gRuLoading && gRuND > 0);
	mBool(gRuEfi, "setEnabled:", idle && !gRuLoading && gRuNE > 0);
	mBool(gRuField, "setEnabled:", idle && d >= 0 && d < gRuND);
	mBool(gRuB[3], "setEnabled:", idle && !gRuLoading);
	mBool(gRuB[1], "setEnabled:", idle);
	mBool(gRuB[2], "setEnabled:", idle && !gRuLoading && ok && e >= 0 && e < gRuNE);
}
static void ruList(void) {                            /* --list in the background, as the user; ruDone reads it (tick:) */
	static int n;
	static char cmd[6000];
	char d[1200], q[2500], qf[300];
	if (gRuLoading)
		unlink(gRuFile);
	snprintf(gRuFile, sizeof(gRuFile), "%s/ru-%d", runDir(), ++n);
	snprintf(d, sizeof(d), "%s", gRuScript);
	char *sl = strrchr(d, '/');
	if (sl)
		*sl = 0;
	shq(d, q, sizeof(q));
	shq(gRuFile, qf, sizeof(qf));
	snprintf(cmd, sizeof(cmd), "( ( cd %s && /usr/bin/env EFI5920G_GUI=1 /bin/bash ./make-rescue-usb.command --list 2>/dev/null ) "
		"> %s.part; mv %s.part %s ) > /dev/null 2>&1 < /dev/null &", q, qf, qf, qf);
	gRuLoading = 1;
	gRuND = gRuNE = 0;
	m0(gRuDisk, "removeAllItems");
	addItem(gRuDisk, "Looking for USB sticks\xE2\x80\xA6");
	m0(gRuEfi, "removeAllItems");
	addItem(gRuEfi, "Looking for startup files\xE2\x80\xA6");
	setText(gRuStat, "");
	ruEnable();
	bgSys(cmd);                                        /* ui7m-c5: backgrounded (&), started on a worker thread */
}
static void ruDone(void) {
	FILE *f = fopen(gRuFile, "r");
	static char line[2000];
	char *fl[6], t[400], sz[40];
	gRuLoading = 0;
	gRuND = gRuNE = 0;
	if (f) {
		while (fgets(line, sizeof(line), f)) {
			if (!strncmp(line, "@@DISK ", 7) && gRuND < RU_MAXD) {
				int k = xaSplit(line + 7, fl, 5);
				if (k < 3 || !ruDiskOk(fl[0]) || strlen(fl[0]) >= sizeof(gRd[0].id))
					continue;
				snprintf(gRd[gRuND].id, sizeof(gRd[0].id), "%s", fl[0]);
				gRd[gRuND].bytes = ruU64(fl[1]);
				snprintf(gRd[gRuND].name, sizeof(gRd[0].name), "%s", fl[2][0] ? fl[2] : "USB stick");
				gRuND++;
			} else if (!strncmp(line, "@@EFI ", 6) && gRuNE < RU_MAXE) {
				int k = xaSplit(line + 6, fl, 3);
				if (k < 1 || fl[0][0] != '/' || strlen(fl[0]) >= sizeof(gRe[0].path))
					continue;
				snprintf(gRe[gRuNE].path, sizeof(gRe[0].path), "%s", fl[0]);
				if (k > 2 && fl[2][0])
					snprintf(gRe[gRuNE].label, sizeof(gRe[0].label), "%s (%s)", k > 1 && fl[1][0] ? fl[1] : "EFI", fl[2]);
				else
					snprintf(gRe[gRuNE].label, sizeof(gRe[0].label), "%s", k > 1 && fl[1][0] ? fl[1] : "EFI");
				gRuNE++;
			}
		}
		fclose(f);
	}
	unlink(gRuFile);
	if (!gRuSheet)
		return;
	m0(gRuDisk, "removeAllItems");
	for (int i = 0; i < gRuND; i++) {
		ruSize(gRd[i].bytes, sz, sizeof(sz));
		snprintf(t, sizeof(t), "%s, %s (%s)", gRd[i].name, sz, gRd[i].id);
		addItem(gRuDisk, t);
	}
	if (!gRuND)
		addItem(gRuDisk, "No USB stick found. Plug one in, then click Rescan.");
	m0(gRuEfi, "removeAllItems");
	for (int i = 0; i < gRuNE; i++)
		addItem(gRuEfi, gRe[i].label);
	if (!gRuNE)
		addItem(gRuEfi, "No Startup Files Found in This Folder");   /* r1 (D-071) */
	m1(gRuField, "setStringValue:", ns(""));
	ruEnable();
}
static void ruTick(void) {
	if (gRuLoading && access(gRuFile, 0) == 0)
		ruDone();
}
static void ruBuild(void) {
	const CGFloat w = RU_W, h = RU_H;
	gRuSheet = ((id (*)(id, SEL, NSRect, unsigned long, unsigned long, BOOL))objc_msgSend)(m0(C("NSPanel"), "alloc"),
		S("initWithContentRect:styleMask:backing:defer:"), R(0, 0, w, h), 1, 2, 0);
	mBool(gRuSheet, "setReleasedWhenClosed:", 0);
	id cv = mRect(m0(C("AcerInstFlip"), "alloc"), "initWithFrame:", R(0, 0, w, h));
	m1(gRuSheet, "setContentView:", cv);
	m0(cv, "release");
	id was = gView;
	gView = cv;
	label(R(20, 14, w - 40, 20), "Make Rescue USB", 14.0, 1, 0);
	label(R(20, 36, w - 40, 44), "Makes a USB stick this laptop can start from when the EFI on its disk fails.", 11.0, 0, grey(0.40));
	id l = label(R(20, 92, 110, 17), "USB Stick:", 12.0, 0, grey(0.0));
	((void (*)(id, SEL, long))objc_msgSend)(l, S("setAlignment:"), UI_RIGHT);
	gRuDisk = popup(R(136, 87, w - 136 - 20 - 112, 26), "ruPicked:");
	m1(gRuDisk, "setToolTip:", ns("The USB stick to use. Everything on it is erased."));
	gRuB[3] = button(R(w - 20 - 104, 84, 104, 32), "Rescan", "ruButton:", -1);
	mLong(gRuB[3], "setTag:", 4);
	m1(gRuB[3], "setToolTip:", ns("Looks for USB sticks again, after you plug one in."));
	l = label(R(20, 126, 110, 17), "Startup Files:", 12.0, 0, grey(0.0));
	((void (*)(id, SEL, long))objc_msgSend)(l, S("setAlignment:"), UI_RIGHT);
	gRuEfi = popup(R(136, 121, w - 136 - 20, 26), "ruPicked:");
	m1(gRuEfi, "setToolTip:", ns("The EFI that goes on the stick: the one in this folder, or a backup Install Acer EFI made "
		"before an install."));
	gRuAsk = label(R(20, 160, w - 40, 32), "", 12.0, 0, grey(0.15));
	gRuField = mRect(m0(C("NSTextField"), "alloc"), "initWithFrame:", R(20, 196, 180, 22));
	m1(gRuField, "setFont:", font(12.0, 0));
	m1(gRuField, "setDelegate:", gTarget);            /* controlTextDidChange: enables Make when the name matches */
	m1(gRuField, "setToolTip:", ns("Type the stick\xE2\x80\x99s disk name exactly as shown above (for example disk3)."));
	m1(cv, "addSubview:", gRuField);
	m0(gRuField, "release");
	gRuStat = label(R(20, 230, w - 40, 34), "", 12.0, 0, grey(0.15));
	gRuBar = mRect(m0(C("NSProgressIndicator"), "alloc"), "initWithFrame:", R(20, 268, w - 40, 12));
	mLong(gRuBar, "setStyle:", 0);
	mBool(gRuBar, "setIndeterminate:", 0);
	mDouble(gRuBar, "setMinValue:", 0.0);
	mDouble(gRuBar, "setMaxValue:", 100.0);
	mBool(gRuBar, "setHidden:", 1);
	m1(cv, "addSubview:", gRuBar);
	m0(gRuBar, "release");
	gRuB[0] = button(R(16, h - 46, 110, 32), "Show Log", "ruButton:", -1);
	mLong(gRuB[0], "setTag:", 3);
	m1(gRuB[0], "setToolTip:", ns("Every line of the run in the log window (Window > Show Log, Command-L)."));
	gRuB[1] = button(R(w - 16 - 170 - 96, h - 46, 96, 32), "Close", "ruButton:", -1);
	mLong(gRuB[1], "setTag:", 2);
	m1(gRuB[1], "setToolTip:", ns("Closes this sheet. Only Make Rescue USB erases a stick."));
	m1(gRuB[1], "setKeyEquivalent:", ns("\x1b"));
	gRuB[2] = button(R(w - 16 - 170, h - 46, 170, 32), "Make Rescue USB", "ruButton:", -1);   /* it asks for the password */
	uiThDestructive(gRuB[2]);                      /* acer-tahoe2: it erases the stick (11+); r1: so never the Return button */
	mLong(gRuB[2], "setTag:", 1);
	m1(gRuB[2], "setToolTip:", ns("Asks for your password, then erases the stick and copies the startup files to it."));
	gView = was;
}
static void ruEnd(void) {
	id app = m0(C("NSApplication"), "sharedApplication");
	ruBarSet(0, 0);
	if (gRuModal)
		m0(app, "stopModal");
	else
		m1(app, "endSheet:", gRuSheet);
	m1(gRuSheet, "orderOut:", (id)0);
}
static void rescuePressed(id self, SEL _c, id sender) {
	if (!gRuScript[0]) {
		say("Make Rescue USB needs the whole EFI folder: open Install Acer EFI from the EFI folder or disk image.");   /* r1 (D-043) */
		return;
	}
	if (gBusy || gState != ST_IDLE || cfVisible(gRuSheet) || cfVisible(gXaSheet) || cfVisible(gClSheet) || cfVisible(gSheet) ||
	    cfVisible(gCfSheet) || m0(m0(C("NSApplication"), "sharedApplication"), "modalWindow")) {
		NSBeep();
		return;
	}
	if (!gRuSheet)
		ruBuild();
	gRuWhy[0] = gRuVol[0] = 0;
	ruBarSet(0, 0);
	ruList();
	id app = m0(C("NSApplication"), "sharedApplication");
	SEL bs = S("beginSheet:modalForWindow:modalDelegate:didEndSelector:contextInfo:");
	uiCtlCompact(gRuSheet);                        /* r1: before the fit, as main() does */
	uiFitTree(m0(gRuSheet, "contentView"));
	gRuModal = !((BOOL (*)(id, SEL, SEL))objc_msgSend)(app, S("respondsToSelector:"), bs);
	if (gRuModal) {
		m0(gRuSheet, "center");
		m1(app, "runModalForWindow:", gRuSheet);
	} else
		sheetBegin(app, bs, gRuSheet);
}
static void ruPicked(id self, SEL _c, id sender) {
	if (sender == gRuDisk)
		m1(gRuField, "setStringValue:", ns(""));   /* another stick: type its name again */
	ruEnable();
}
static void ruTyped(id self, SEL _c, id note) { ruEnable(); }   /* controlTextDidChange: */
static void ruFinished(int rc, const char *why) {     /* the run ended, or never started (why) */
	char m[700];
	int ok;
	gState = ST_IDLE;
	if (why)
		snprintf(m, sizeof(m), "%s", why);
	else if (gRuWhy[0])
		snprintf(m, sizeof(m), "The rescue USB was not made: %s", gRuWhy);
	else if (rc != 0)
		snprintf(m, sizeof(m), "The rescue USB was not made: Show Log (Command-L) says why.");
	else
		snprintf(m, sizeof(m), "Done: the rescue USB%s%s%s is ready and ejected. To use it, plug it in and pick it in the "
			"laptop\xE2\x80\x99s startup menu.", gRuVol[0] ? " \xE2\x80\x9C" : "", gRuVol, gRuVol[0] ? "\xE2\x80\x9D" : "");
	ok = !why && !gRuWhy[0] && rc == 0;
	bar(0, 0);
	say(m);
	if (!why)
		notice(ok, ok ? "Rescue USB made" : "The rescue USB was not made", m);
	finishIdle();
	if (gRuSheet) {
		ruBarSet(ok ? 100 : 0, 0);
		ruList();                                  /* the stick is gone (ejected) or changed */
		setText(gRuStat, m);
	}
}
static void ruMake(void) {
	static char cmd[8000], qch[3000];
	char d[1200], q1[300], q2[300], qd[2500], qe[1500], ch[1400], id[24];
	const char *home = getenv("HOME");
	int di = ruPick(gRuDisk), ei = ruPick(gRuEfi);
	if (di < 0 || di >= gRuND || ei < 0 || ei >= gRuNE || !ruDiskOk(gRd[di].id) ||
	    strcmp(utf8(m0(gRuField, "stringValue")), gRd[di].id))
		return;
	snprintf(id, sizeof(id), "%s", gRd[di].id);
	if (rs9Stop())                                 /* restart9 */
		return;
	begin("Making the rescue USB (enter your password when asked)\xE2\x80\xA6");
	gMacSaid = 0;
	gRuWhy[0] = gRuVol[0] = 0;
	gRuStep = 0;
	gRuSteps = 1;
	gRuGot = 0;
	setText(gRuStat, "Enter your password when asked\xE2\x80\xA6");
	ruBarSet(0, 1);
	gSeq++;
	snprintf(gProg, sizeof(gProg), "%s/%d.progress", runDir(), gSeq);
	snprintf(gOut, sizeof(gOut), "%s/%d.out", runDir(), gSeq);
	gProgOff = gOutOff = 0;
	gExit = -999;
	gRun[0] = 0;
	snprintf(d, sizeof(d), "%s", gRuScript);
	char *sl = strrchr(d, '/');
	if (sl)
		*sl = 0;
	shq(gProg, q1, sizeof(q1));
	shq(gOut, q2, sizeof(q2));
	shq(d, qd, sizeof(qd));
	shq(gRe[ei].path, qe, sizeof(qe));
	snprintf(ch, sizeof(ch), "Install Acer EFI %s - Make Rescue USB | disk: %s (%s) | EFI: %s | from %s", appVer(), id,
		gRd[di].name, gRe[ei].path, gRuScript);
	shq(ch, qch, sizeof(qch));
	int cn = snprintf(cmd, sizeof(cmd), "rm -f %s %s; ( echo %s; echo; cd %s && "
		SAFE_SCRIPT("./make-rescue-usb.command", "make-rescue-usb.command") "%s EFI5920G_GUI=1 /bin/bash "
		"./make-rescue-usb.command --make %s --confirm %s --efi %s; x=$?; %secho \"EXIT $x\" >> %s ) > %s 2>&1 < /dev/null &",
		q1, q2, qch, qd, rootEnv(home ? home : "/tmp"), id, id, qe, keepLog("rescue-usb", q2), q1, q2);
	gState = ST_RESCUE;
	m1(gRuField, "setStringValue:", ns(""));       /* never a second run on the same typing */
	ruEnable();
	if (cn < 0 || (size_t)cn >= sizeof(cmd) || runRoot(cmd) != 0)   /* never a command cut short (as root) */
		ruFinished(-1, "Could not start as administrator: nothing was erased.");
}
static void ruButton(id self, SEL _c, id sender) {
	long t = mGetLong(sender, "tag");
	if (t == 3) {
		logShow(1);
		return;
	}
	if (gState == ST_RESCUE)                       /* the sheet is the run's window until it ends */
		return;
	if (t == 1) {
		if (gState == ST_IDLE && !gBusy)
			ruMake();
		return;
	}
	if (t == 4) {
		if (gState == ST_IDLE && !gBusy)
			ruList();
		return;
	}
	ruEnd();
}
/* the run's @@ lines (outLine, while gState is ST_RESCUE): 1 = taken */
static int ruLine(const char *c) {
	char l[800], m[700];
	if (strncmp(c, "@@", 2))
		return 0;
	snprintf(l, sizeof(l), "%s", c + 2);
	chomp(l);
	if (!strncmp(l, "STEP ", 5)) {
		int a = 0, b = 0;
		const char *nm = strchr(l + 5, ' ');
		sscanf(l + 5, "%d/%d", &a, &b);
		gRuStep = a > 0 ? a : 1;
		gRuSteps = b >= gRuStep ? b : gRuStep;
		snprintf(m, sizeof(m), "%s (%d of %d)\xE2\x80\xA6", nm ? nm + 1 : "Working", gRuStep, gRuSteps);
		setText(gRuStat, m);
		ruBarSet(100.0 * (gRuStep - 1) / gRuSteps, 0);
		bar(100.0 * (gRuStep - 1) / gRuSteps, 0);
		textAdd(m), textAdd("\n");
	} else if (!strncmp(l, "PCT ", 4)) {
		int p = atoi(l + 4);
		if (p < 0) p = 0;
		if (p > 100) p = 100;
		double x = 100.0 * ((gRuStep > 0 ? gRuStep - 1 : 0) + p / 100.0) / (gRuSteps > 0 ? gRuSteps : 1);
		ruBarSet(x, 0);
		bar(x, 0);
	} else if (!strncmp(l, "DONE ", 5)) {
		snprintf(gRuVol, sizeof(gRuVol), "%s", strcmp(l + 5, "-") ? l + 5 : "");
		gRuGot = 1;
		snprintf(m, sizeof(m), "The rescue USB is ready: %s\n", gRuVol[0] ? gRuVol : "made");
		textAdd(m);
	} else if (!strncmp(l, "FAIL ", 5)) {
		snprintf(gRuWhy, sizeof(gRuWhy), "%s", l + 5);
		snprintf(m, sizeof(m), "Stopped: %s\n", l + 5);
		textAdd(m);
	} else
		return 0;
	return 1;
}
