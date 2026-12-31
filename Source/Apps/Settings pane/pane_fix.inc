/* pane_fix.inc (c19, 30 Dec 2026): Tools > System Fixes... (the owner, 30 Dec: the Tiger fixes, the secure connections of older systems and the space
   finder "a button in the prefpane" they can switch on and off). #included after pane_lp.inc, whose run sheet and root side (lpRunSet, lpRoot,
   kind LPK_FIX) it uses. Each part is a script the installer put in root's own folder; root runs it only when its md5 is the one below and
   nobody but root can change it. States are read on a worker thread each time the sheet opens. */
#if !defined(__arm64__) && !defined(__aarch64__)
#ifndef FX_SUP
#define FX_SUP "/Library/Application Support/Acer5920G"      /* the click harness points it at its own folder */
#endif
#define FX_TIGER_D FX_SUP "/EFI-Installer/Extras/tiger-apple"
#define FX_TIGER "tiger-apple.command"
#define FX_TIGER_MD5 "4fb4f227e4e73da74132f90bbbfcd241"
#define FX_TIGER_PY "tiger_apple.py"
#define FX_TIGER_PY_MD5 "c2f7a7c9ed76eada94c05f2ba5380a07"
#define FX_TLS_D FX_SUP "/systemtls"
#define FX_TLS "system-tls.command"
#define FX_TLS_MD5 "d5e4f885802f92533e0d36f3e210fc41"
#define FX_TLS_CA "ssl_anchors.pem"
#define FX_TLS_CA_MD5 "3eb350b75644630260fc416e58d7eddf"
#define FX_SPACE_D FX_SUP "/EFI-Installer/Extras/space-finder"
#define FX_SPACE "space-finder.command"
#define FX_SPACE_MD5 "dfc1511a35e898d4c3abbf52b01c0037"
#define FX_LOG "/Library/Logs/5920G Free Up Space.log"        /* in the user's home, written as the user */
#define FX_NV 3
#define FX_NIT 60
enum { FXJ_NONE, FXJ_TLS, FXJ_TIGER, FXJ_SCAN, FXJ_CLEAR };
typedef struct { char vol[300], st[2][8]; } FxTiger;          /* st: on off own na */
typedef struct { char vol[300], st[16], text[200]; } FxTls;   /* [0] is the running system */
static FxTiger gFxTg[FX_NV], gFxTgNew[FX_NV];
static FxTls gFxTls[FX_NV], gFxTlsNew[FX_NV];
static int gFxNTg, gFxNTgNew, gFxNTls, gFxNTlsNew, gFxReading, gFxRead;
static id gFxP, gFxV, gFxWait, gFxDone, gFxTlsG[FX_NV], gFxTlsSw[FX_NV], gFxTlsT[FX_NV], gFxTlsH[FX_NV], gFxTgG[FX_NV], gFxTgSw[FX_NV][2], gFxTgT[FX_NV][2], gFxTgH[FX_NV], gFxSpG;
static struct { int job, vol, part, on; } gFxJ;               /* what the run sheet asks about, then does */
static int gFxRestart;
static char gFxFail[300], gFxLast[300];
/* Free Up Space */
static struct { int n, on; long kb; char kind[16], vol[300], path[520], twin[300]; } gFxIt[FX_NIT];
static int gFxNIt, gFxState, gFxSafeOn;                      /* state: 0 not looked yet, 1 looking, 2 the list, 3 clearing */
static long gFxSafeKb, gFxFreed;
static char gFxSafeT[200], gFxId[24], gFxVols[900], gFxStop[260];
static id gFxSpP, gFxSpT, gFxSpBar, gFxSpSc, gFxSpDv, gFxSpSum, gFxSpGo, gFxSpNo, gFxSpLog, gFxRow[FX_NIT + 1], gFxRowT[FX_NIT + 1];

static int fxHas(const char *dir, const char *f) {
	char p[400];
	snprintf(p, sizeof(p), "%s/%s", dir, f);
	return access(p, 0) == 0;
}
static int fxHasTiger(void) { int d = liveDarwin(); return d >= 10 && d <= 21 && fxHas(FX_TIGER_D, FX_TIGER); }
static int fxHasTls(void) { int d = liveDarwin(); return d >= 10 && d <= 13 && fxHas(FX_TLS_D, FX_TLS); }
static int fxHasSpace(void) { int d = liveDarwin(); return d >= 9 && d <= 15 && fxHas(FX_SPACE_D, FX_SPACE); }
static int fxWanted(void) { return cap(MON_CAP_HACK) && (fxHasTiger() || fxHasTls() || fxHasSpace()); }
static const char *fxName(const char *vol) {                 /* the volume's name out of its path */
	const char *s = strrchr(vol, '/');
	return s && s[1] ? s + 1 : vol;
}
static void fxSize(char *b, size_t n, long kb) {
	if (kb >= 1048576)
		snprintf(b, n, "%.1f GB", kb / 1048576.0);
	else
		snprintf(b, n, "%ld MB", (kb + 1023) / 1024);
}
/* the words between | in s, in place; returns how many */
static int fxSplit(char *s, char **w, int max, char sep) {
	int k = 0;
	while (k < max) {
		w[k++] = s;
		if (!(s = strchr(s, sep)))
			break;
		*s++ = 0;
	}
	return k;
}

/* ---- the states, on a worker thread, as the user ---- */
static void fxBg(id self, SEL _cmd, id arg) {
	id pool = m0(m0(C("NSAutoreleasePool"), "alloc"), "init");
	char l[800], *w[4], *e;
	FILE *f;
	gFxNTgNew = gFxNTlsNew = 0;
	if (fxHasTiger() && (f = popen("/bin/bash '" FX_TIGER_D "/" FX_TIGER "' list 2>/dev/null", "r"))) {
		while (fgets(l, sizeof(l), f)) {
			if ((e = strchr(l, '\n')))
				*e = 0;
			if (gFxNTgNew < FX_NV && l[0] == '/' && fxSplit(l, w, 4, '\t') == 3 && strlen(w[0]) < 300) {
				FxTiger *t = &gFxTgNew[gFxNTgNew++];
				snprintf(t->vol, sizeof(t->vol), "%s", w[0]);
				snprintf(t->st[0], sizeof(t->st[0]), "%.7s", w[1]);
				snprintf(t->st[1], sizeof(t->st[1]), "%.7s", w[2]);
			}
		}
		pclose(f);
	}
	if (fxHasTls() && (f = popen("/bin/bash '" FX_TLS_D "/" FX_TLS "' status 2>/dev/null", "r"))) {
		while (fgets(l, sizeof(l), f)) {
			if ((e = strchr(l, '\n')))
				*e = 0;
			if (gFxNTlsNew < FX_NV && !strncmp(l, "@@TLS /", 7) && fxSplit(l + 6, w, 3, '|') == 3 && strlen(w[0]) < 300) {
				FxTls *t = &gFxTlsNew[gFxNTlsNew++];
				snprintf(t->vol, sizeof(t->vol), "%s", w[0]);
				snprintf(t->st, sizeof(t->st), "%.15s", w[1]);
				snprintf(t->text, sizeof(t->text), "%s", w[2]);
			}
		}
		pclose(f);
	}
	((void (*)(id, SEL, SEL, id, BOOL))objc_msgSend)(gSelf, S("performSelectorOnMainThread:withObject:waitUntilDone:"), S("fxIn:"), (id)0, 0);
	m0(pool, "release");
}

/* ---- the sheet ---- */
static void fxSheetH(id p, id v, CGFloat H) {               /* a new height; the top edge stays where it is */
	NSRect f = uiFrame(p), c = uiFrame(v);
	CGFloat dh = H - c.size.height;
	if (dh > -1 && dh < 1)
		return;
	f.origin.y -= dh;
	f.size.height += dh;
	((void (*)(id, SEL, NSRect, BOOL, BOOL))objc_msgSend)(p, S("setFrame:display:animate:"), f, (BOOL)1, (BOOL)0);
	((void (*)(id, SEL, NSSize))objc_msgSend)(v, S("setFrameSize:"), (NSSize){c.size.width, H});
}
static CGFloat fxNote(id t, CGFloat y, const char *s) {      /* the small line under a switch */
	NSRect r = uiFrame(t);
	lpLabelSet(t, s);
	mRect(t, "setFrame:", R(r.origin.x, y, 440, 15 * (1 + (int)strlen(s) / 85)));
	return y + wrapFit(t);
}
static void fxShow(void) {
	char b[400];
	CGFloat y = 48, k;
	if (!gFxP)
		return;
	hide(gFxWait, !gFxReading && gFxRead && (gFxNTg || gFxNTls || fxHasSpace()));
	lpLabelSet(gFxWait, gFxReading || !gFxRead ? "Reading\xE2\x80\xA6" : "There is nothing to switch here.");
	if (!gFxRead) {
		for (int i = 0; i < FX_NV; i++) {
			hide(gFxTlsG[i], 1);
			hide(gFxTgG[i], 1);
		}
		y += 24;
	}
	for (int i = 0; gFxRead && i < FX_NV; i++) {              /* secure connections: this system, then others where it is on */
		FxTls *t = &gFxTls[i];
		int have = i < gFxNTls && strcmp(t->st, "unsupported"), on = !strcmp(t->st, "on") || !strcmp(t->st, "restart-on");
		hide(gFxTlsG[i], !have);
		if (!have)
			continue;
		mLong(gFxTlsSw[i], "setState:", on);             /* sel-ok: check()'s NSSwitch (10.15) or NSButton (10.0): -setState: */
		mBool(gFxTlsSw[i], "setEnabled:", !gFxReading && !gLpBusy && strcmp(t->st, "blocked"));
		if (i) {
			snprintf(b, sizeof(b), "Secure Connections on \xE2\x80\x9C%s\xE2\x80\x9D", fxName(t->vol));
			lpLabelSet(gFxTlsH[i], b);
			snprintf(b, sizeof(b), "%s", t->text[0] ? t->text : "It can be switched off from here.");
		} else
			snprintf(b, sizeof(b), "%s", t->text[0] ? t->text : "Safari, Mail and other apps can use today\xE2\x80\x99s secure websites and mail servers (TLS 1.2).");
		k = fxNote(gFxTlsT[i], 42, b);
		mRect(gFxTlsG[i], "setFrame:", R(20, y, 480, k + 14));
		y += k + 14;
	}
	for (int i = 0; gFxRead && i < FX_NV; i++) {              /* Tiger */
		static const char *nt[2] = {"From Apple\xE2\x80\x99s 10.4.11 update, for the 5920G. The old files are kept.", "Apple\xE2\x80\x99s NVIDIA driver. Needs the switch above."};
		FxTiger *t = &gFxTg[i];
		int have = i < gFxNTg && (strcmp(t->st[0], "na") || strcmp(t->st[1], "na"));
		hide(gFxTgG[i], !have);
		if (!have)
			continue;
		snprintf(b, sizeof(b), "Mac OS X Tiger on \xE2\x80\x9C%s\xE2\x80\x9D", fxName(t->vol));
		lpLabelSet(gFxTgH[i], b);
		k = 22;
		for (int j = 0; j < 2; j++) {
			int na = !strcmp(t->st[j], "na"), own = !strcmp(t->st[j], "own");
			hide(gFxTgSw[i][j], na);
			hide(gFxTgT[i][j], na);
			if (na)
				continue;
			mLong(gFxTgSw[i][j], "setState:", own || !strcmp(t->st[j], "on"));   /* sel-ok: as above */
			mBool(gFxTgSw[i][j], "setEnabled:", !own && !gFxReading && !gLpBusy);
			k = fxNote(gFxTgT[i][j], k + 20, own ? "Already Apple\xE2\x80\x99s own." : nt[j]) + 6;
		}
		mRect(gFxTgG[i], "setFrame:", R(20, y, 480, k + 8));
		y += k + 8;
	}
	hide(gFxSpG, !fxHasSpace());
	if (fxHasSpace()) {
		mRect(gFxSpG, "setFrame:", R(20, y, 480, 62));
		y += 62;
	}
	mRect(gFxDone, "setFrame:", R(420, y + 10, 100, 28));
	fxSheetH(gFxP, gFxV, y + 50);
}
static void fxIn(id self, SEL _cmd, id arg) {
	memcpy(gFxTg, gFxTgNew, sizeof(gFxTg));
	memcpy(gFxTls, gFxTlsNew, sizeof(gFxTls));
	gFxNTg = gFxNTgNew;
	gFxNTls = gFxNTlsNew;
	gFxReading = 0;
	gFxRead = 1;
	fxShow();
}
static void fxLook(void) {
	if (gFxReading || gLpBusy)
		return;
	gFxReading = 1;
	((void (*)(id, SEL, SEL, id, id))objc_msgSend)(C("NSThread"), S("detachNewThreadSelector:toTarget:withObject:"), S("fxBg:"), gSelf, (id)0);
}
static void fxBuild(void) {
	if (gFxP)
		return;
	gFxP = keep(lpPanel(540, 200, "System Fixes", &gFxV, 1));
	gFxWait = keep(label(gFxV, R(20, 46, 480, 17), "Reading\xE2\x80\xA6", 11.0, 0, uiSecondaryColor(), 0));
	for (int i = 0; i < FX_NV; i++) {
		id g = gFxTlsG[i] = keep(flipView(R(20, 48, 480, 70)));
		m1(gFxV, "addSubview:", g);
		m0(g, "release");
		gFxTlsH[i] = keep(label(g, R(0, 0, 470, 17), "Secure Connections", 12.0, 1, uiTextColor(), 0));
		gFxTlsSw[i] = check(g, R(0, 22, 470, 18), "Modern secure connections", "fxTls:", i);
		setStr(gFxTlsSw[i], "setToolTip:", "On adds TLS 1.2 for every app; off puts Apple\xE2\x80\x99s files back. Needs a restart.");
		gFxTlsT[i] = keep(wrapped(g, R(18, 42, 440, 28), ""));
	}
	for (int i = 0; i < FX_NV; i++) {
		static const char *nm[2] = {"Apple\xE2\x80\x99s kernel and drivers", "Graphics acceleration"};
		id g = gFxTgG[i] = keep(flipView(R(20, 48, 480, 120)));
		m1(gFxV, "addSubview:", g);
		m0(g, "release");
		gFxTgH[i] = keep(label(g, R(0, 0, 470, 17), "Mac OS X Tiger", 12.0, 1, uiTextColor(), 0));
		for (int j = 0; j < 2; j++) {
			gFxTgSw[i][j] = check(g, R(0, 22 + j * 44, 470, 18), nm[j], "fxTiger:", i * 2 + j);
			setStr(gFxTgSw[i][j], "setToolTip:", j ? "On puts Apple\xE2\x80\x99s graphics driver on Tiger; off takes it out." : "On puts Apple\xE2\x80\x99s files on Tiger; off puts the old ones back.");
			gFxTgT[i][j] = keep(wrapped(g, R(18, 42 + j * 44, 440, 20), ""));
		}
	}
	gFxSpG = keep(flipView(R(20, 48, 480, 62)));
	m1(gFxV, "addSubview:", gFxSpG);
	m0(gFxSpG, "release");
	label(gFxSpG, R(0, 0, 470, 17), "Disk Space", 12.0, 1, uiTextColor(), 0);
	wrapped(gFxSpG, R(0, 24, 320, 30), "Finds what takes up room on every system on this laptop. Nothing goes until you choose it.");
	setStr(button(gFxSpG, R(340, 22, 140, 24), "Free Up Space\xE2\x80\xA6", "fxSpace:", 0), "setToolTip:", "Looks through this laptop\xE2\x80\x99s disks and shows what can go.");
	gFxDone = keep(button(gFxV, R(420, 160, 100, 28), "Done", "lpSheetDone:", 0));
	setStr(gFxDone, "setToolTip:", "Closes this sheet.");
	setStr(gFxDone, "setKeyEquivalent:", "\r");
	escTwin(gFxV, gFxDone);
}
static void fxOpen(id self, SEL _cmd, id sender) {
	fxBuild();
	fxLook();
	fxShow();
	lpSheetOpen(gFxP);
}

/* ---- the root side ---- */
/* one command for root: the script in dir, only when it and a file beside it are the ones this pane came with and root's alone */
static int fxRoot(char *w, size_t n, const char *dir, const char *f, const char *md5, const char *f2, const char *md52, const char *args) {
	int k = snprintf(w, n, "( D='%s'; [ -z \"$(/usr/bin/find '" FX_SUP "' '" FX_SUP "/EFI-Installer' \"$D/..\" \"$D\" \"$D/%s\" \"$D/%s\" -prune \\( -type l -o ! -user 0 -o -perm -020 -o -perm -002 \\) "
		"-print 2>&1 | /usr/bin/head -1)\" ] && [ \"$(/sbin/md5 -q \"$D/%s\")\" = %s ] && [ \"$(/sbin/md5 -q \"$D/%s\")\" = %s ] || "
		"{ echo '@@FAIL This part is not the one that came with the pane. Run Install Acer EFI again.'; exit 1; }; /bin/bash \"$D/%s\" %s )",
		dir, f, f2, f, md5, f2, md52, f, args);
	gFxFail[0] = gFxLast[0] = 0;
	gFxRestart = 0;
	return k > 0 && (size_t)k < n;
}
static int fxClearCmd(char *c, size_t n);
static int fxCmd(char *c, size_t n) {                /* lpRunGo(): what root does for the run sheet's button */
	char a[700], q[640];
	if (gFxJ.job == FXJ_TLS) {
		if (gFxJ.vol) {
			if (gFxJ.on || !shQuote(q, sizeof(q), gFxTls[gFxJ.vol].vol))
				return 0;
			snprintf(a, sizeof(a), "off %s", q);
		} else
			snprintf(a, sizeof(a), "%s", gFxJ.on ? "on" : "off");
		return fxRoot(c, n, FX_TLS_D, FX_TLS, FX_TLS_MD5, FX_TLS_CA, FX_TLS_CA_MD5, a);
	}
	if (gFxJ.job == FXJ_TIGER) {
		if (!shQuote(q, sizeof(q), gFxTg[gFxJ.vol].vol))
			return 0;
		snprintf(a, sizeof(a), "%s %s %s", gFxJ.on ? "on" : "off", q, gFxJ.part ? "nvidia" : "system");
		return fxRoot(c, n, FX_TIGER_D, FX_TIGER, FX_TIGER_MD5, FX_TIGER_PY, FX_TIGER_PY_MD5, a);
	}
	return gFxJ.job == FXJ_CLEAR && fxClearCmd(c, n);
}
static void fxAsk(const char *title, const char *body, const char *go) {
	fxShow();                                          /* the switch goes back to what is true until it is done */
	lpRunBuild();
	gLpRunKind = LPK_FIX;
	lpRunSet(LPS_CONFIRM, title, body, go, "Cancel");
	setStr(gLpRunGo, "setToolTip:", "Asks for your administrator password.");
	lpSheetOpen(gLpRunP);
}
static void fxTls(id self, SEL _cmd, id sender) {
	long i = mGetLong(sender, "tag");
	int on = mGetLong(sender, "state") != 0;           /* sel-ok: check()'s NSSwitch (10.15) or NSButton (10.0) */
	char b[600];
	if (i < 0 || i >= gFxNTls || gLpBusy || gFxReading || (on && i)) {
		fxShow();
		return;
	}
	gFxJ.job = FXJ_TLS;
	gFxJ.vol = (int)i;
	gFxJ.on = on;
	if (!on)
		snprintf(b, sizeof(b), "Apple\xE2\x80\x99s own files go back%s%s%s. %s", i ? " in \xE2\x80\x9C" : "", i ? fxName(gFxTls[i].vol) : "", i ? "\xE2\x80\x9D" : "",
			i ? "It takes a moment." : "It takes a few minutes and needs a restart.");
	else if (liveDarwin() == 10)
		snprintf(b, sizeof(b), "This changes two of Snow Leopard\xE2\x80\x99s own files. Apple\xE2\x80\x99s are kept, and off puts them back. It takes a few minutes and needs a restart.\n\n"
			"If Snow Leopard doesn\xE2\x80\x99t start afterwards, turn the laptop off and on again: the second start puts Apple\xE2\x80\x99s files back by itself.");
	else
		snprintf(b, sizeof(b), "This adds AquaTransport, which every app then uses for secure connections. Off takes it out again. It needs the internet and a restart.");
	fxAsk(on ? "Switch on modern secure connections?" : "Switch off modern secure connections?", b, on ? "Switch On" : "Switch Off");
}
static void fxTiger(id self, SEL _cmd, id sender) {
	long t = mGetLong(sender, "tag");
	int on = mGetLong(sender, "state") != 0, i = (int)(t / 2), j = (int)(t % 2);   /* sel-ok: as in fxTls() */
	char b[600];
	if (t < 0 || i >= gFxNTg || gLpBusy || gFxReading) {
		fxShow();
		return;
	}
	const char *n = fxName(gFxTg[i].vol);
	int sys = !strcmp(gFxTg[i].st[0], "off"), nv = !strcmp(gFxTg[i].st[1], "on");
	gFxJ.job = FXJ_TIGER;
	gFxJ.vol = i;
	gFxJ.part = j;
	gFxJ.on = on;
	if (on)
		snprintf(b, sizeof(b), "This puts %s on \xE2\x80\x9C%s\xE2\x80\x9D. %s come from Apple, so stay online. The old files are kept, and off puts them back.",
			j ? sys ? "Apple\xE2\x80\x99s kernel, drivers and NVIDIA driver" : "Apple\xE2\x80\x99s NVIDIA driver" : "Apple\xE2\x80\x99s kernel, drivers and start-up file", n,
			j ? sys ? "363 MB" : "16 MB" : "347 MB");
	else
		snprintf(b, sizeof(b), "The files \xE2\x80\x9C%s\xE2\x80\x9D had before go back.%s", n, !j && nv ? " Graphics acceleration goes off too, because it needs them." : "");
	fxAsk(on ? j ? "Switch on graphics acceleration?" : "Put Apple\xE2\x80\x99s kernel and drivers on Tiger?" :
		j ? "Switch off graphics acceleration?" : "Take Apple\xE2\x80\x99s kernel and drivers out?", b, on ? "Switch On" : "Switch Off");
}

/* ---- Free Up Space ---- */
static const char *fxKind(const char *k) {
	static const char *t[][2] = {{"trash", "everything in the Trash"}, {"iphone", "a backup of an iPhone, iPad or iPod"}, {"update", "a downloaded Apple update"},
		{"previous", "an older system an installer put aside"}, {"build", "Xcode\xE2\x80\x99s build files; it makes them again"}, {"installer", "an OS X installer app"},
		{"image", "a disk image or installer package"}, {"archive", "a packed file"}, {"ipsw", "software for an iPhone, iPad or iPod"}, {"logs", "a log collection"}};
	for (size_t i = 0; i < sizeof(t) / sizeof(t[0]); i++)
		if (!strcmp(k, t[i][0]))
			return t[i][1];
	return "a big file";
}
static int fxLogPath(char *p, size_t n) {
	const char *h = getenv("HOME");
	int k = h ? snprintf(p, n, "%s" FX_LOG, h) : 0;
	return k > 0 && (size_t)k < n;
}
static long fxChosen(void) {
	long kb = gFxSafeOn ? gFxSafeKb : 0;
	for (int i = 0; i < gFxNIt; i++)
		if (gFxIt[i].on)
			kb += gFxIt[i].kb;
	return kb;
}
static void fxSpShow(void) {
	char b[1200], s[40];
	long kb = fxChosen();
	int busy = gFxState == 1 || gFxState == 3, list = gFxState == 2;
	if (!gFxSpP)
		return;
	hide(gFxSpBar, !busy);
	m1(gFxSpBar, busy ? "startAnimation:" : "stopAnimation:", (id)0);
	hide(gFxSpSc, !list);
	hide(gFxSpSum, !list && !busy);
	mRect(gFxSpSum, "setFrame:", busy ? R(20, 154, 540, 17) : R(130, 425, 200, 17));   /* under the bar, or beside the buttons */
	if (list) {
		fxSize(s, sizeof(s), kb);
		snprintf(b, sizeof(b), "%s chosen", s);
		lpLabelSet(gFxSpSum, b);
	}
	setStr(gFxSpGo, "setTitle:", list ? "Clear\xE2\x80\xA6" : "Look");
	setStr(gFxSpGo, "setToolTip:", list ? "Asks once more, then clears what is ticked." : "Looks through the disks. Changes nothing. Asks for your password.");
	mBool(gFxSpGo, "setEnabled:", !busy && (!list || kb > 0));
	setStr(gFxSpNo, "setTitle:", busy ? "Stop" : "Done");
	hide(gFxSpLog, busy || !fxLogPath(b, sizeof(b)) || access(b, 0) != 0);
}
static void fxRows(void) {                           /* the list after a look: the safe things first, then one by one */
	char b[900], s[40];
	CGFloat y = 8;
	for (int i = 0; i <= FX_NIT; i++) {
		int have = i ? i <= gFxNIt : gFxSafeKb > 0;
		hide(gFxRow[i], !have);
		hide(gFxRowT[i], !have);
		if (!have)
			continue;
		if (i) {
			const char *p = strrchr(gFxIt[i - 1].path, '/');
			fxSize(s, sizeof(s), gFxIt[i - 1].kb);
			snprintf(b, sizeof(b), "%s  %s", s, !strcmp(gFxIt[i - 1].kind, "trash") ? "Trash" : p ? p + 1 : gFxIt[i - 1].path);
		} else {
			fxSize(s, sizeof(s), gFxSafeKb);
			snprintf(b, sizeof(b), "%s  Caches and old reports", s);
		}
		setStr(gFxRow[i], "setTitle:", b);
		mLong(gFxRow[i], "setState:", i ? gFxIt[i - 1].on : gFxSafeOn);
		mRect(gFxRow[i], "setFrame:", R(8, y, 510, 18));
		if (i)
			snprintf(b, sizeof(b), "%s: %s%s%s", gFxIt[i - 1].vol, fxKind(gFxIt[i - 1].kind), gFxIt[i - 1].twin[0] ? ". Another copy: " : "", gFxIt[i - 1].twin);
		else
			snprintf(b, sizeof(b), "Safe to clear: apps make them again. %s.", gFxSafeT);
		lpLabelSet(gFxRowT[i], b);
		setStr(gFxRowT[i], "setToolTip:", i ? gFxIt[i - 1].path : "Only what nothing has changed for a while, and nothing in use.");
		setStr(gFxRow[i], "setToolTip:", i ? gFxIt[i - 1].path : "Only what nothing has changed for a while, and nothing in use.");
		mRect(gFxRowT[i], "setFrame:", R(26, y + 18, 492, 14));
		y += 38;
	}
	((void (*)(id, SEL, NSSize))objc_msgSend)(gFxSpDv, S("setFrameSize:"), (NSSize){526, 262});   /* one page first: the list goes back to its top */
	((void (*)(id, SEL, NSSize))objc_msgSend)(gFxSpDv, S("setFrameSize:"), (NSSize){526, y > 262 ? y : 262});
}
static void fxSpace(id self, SEL _cmd, id sender) {
	const CGFloat W = 580, H = 460;
	if (gLpBusy && gFxState != 1 && gFxState != 3)
		return;
	if (!gFxSpP) {
		id v;
		gFxSpP = keep(lpPanel(W, H, "Free Up Space", &v, 1));
		gFxSpT = keep(wrapped(v, R(20, 38, W - 40, 80), ""));
		m1(gFxSpT, "setTextColor:", uiTextColor());
		gFxSpBar = keep(mRect(m0(C("NSProgressIndicator"), "alloc"), "initWithFrame:", R(20, 128, W - 40, 20)));
		mLong(gFxSpBar, "setStyle:", 0);
		m1(v, "addSubview:", gFxSpBar);
		gFxSpSc = keep(mRect(m0(C("NSScrollView"), "alloc"), "initWithFrame:", R(20, 128, W - 40, 264)));
		mBool(gFxSpSc, "setHasVerticalScroller:", 1);
		mLong(gFxSpSc, "setBorderType:", 2);
		gFxSpDv = keep(flipView(R(0, 0, 526, 262)));
		for (int i = 0; i <= FX_NIT; i++) {            /* rows of a list: check boxes on every system */
			id c = mRect(m0(C("NSButton"), "alloc"), "initWithFrame:", R(8, 8 + i * 38, 510, 18));
			mLong(c, "setButtonType:", 3);             /* NSSwitchButton */
			mLong(m0(c, "cell"), "setControlSize:", 1);
			mLong(m0(c, "cell"), "setLineBreakMode:", 5);   /* NSLineBreakByTruncatingMiddle */
			m1(c, "setFont:", mFloat(C("NSFont"), "systemFontOfSize:", 11.0));
			m1(c, "setTarget:", gSelf);
			mSel(c, "setAction:", S("fxTick:"));
			mLong(c, "setTag:", i);
			m1(gFxSpDv, "addSubview:", c);
			gFxRow[i] = c;
			gFxRowT[i] = keep(label(gFxSpDv, R(26, 26 + i * 38, 492, 14), "", 10.0, 0, uiSecondaryColor(), 0));
		}
		m1(gFxSpSc, "setDocumentView:", gFxSpDv);
		m1(v, "addSubview:", gFxSpSc);
		gFxSpSum = keep(label(v, R(130, H - 35, 200, 17), "", 11.0, 0, uiSecondaryColor(), 0));
		gFxSpLog = keep(button(v, R(14, H - 40, 100, 28), "Show Log", "fxLog:", 0));
		setStr(gFxSpLog, "setToolTip:", "Opens the list of everything that was found and cleared.");
		gFxSpNo = keep(button(v, R(W - 230, H - 40, 100, 28), "Done", "fxSpNo:", 0));
		setStr(gFxSpNo, "setKeyEquivalent:", "\x1b");
		gFxSpGo = keep(button(v, R(W - 120, H - 40, 100, 28), "Look", "fxSpGo:", 0));
		setStr(gFxSpGo, "setKeyEquivalent:", "\r");
	}
	if (!gFxState) {
		lpLabelSet(gFxSpT, "This looks through every system on this laptop for old installers, big files, caches and the Trash. It changes nothing and takes a few minutes. Then you tick what may go.");
	}
	fxSpShow();
	lpSheetOpen(gFxSpP);
}
static void fxSpFail(const char *t) {
	gFxState = 0;
	lpLabelSet(gFxSpT, t);
	fxSpShow();
}
static void fxLine(char *l) {                        /* lpLine(): a line of the root side */
	char *w[6];
	id st = gFxJ.job >= FXJ_SCAN ? gFxSpSum : gLpRunStat, bar = gFxJ.job >= FXJ_SCAN ? gFxSpBar : gLpRunBar;
	if (!strncmp(l, "@@PCT ", 6)) {
		mBool(bar, "setIndeterminate:", 0);
		mDouble(bar, "setDoubleValue:", atoi(l + 6));
	} else if (!strncmp(l, "@@SAY ", 6)) {
		snprintf(gLpStep, sizeof(gLpStep), "%.190s\xE2\x80\xA6", l + 6);
		lpLabelSet(st, gLpStep);
	} else if (!strncmp(l, "@@FAIL ", 7))
		snprintf(gFxFail, sizeof(gFxFail), "%s", l + 7);
	else if (!strncmp(l, "@@DONE", 6)) {
		gFxRestart = strstr(l, "restart") != 0;
		if (gFxJ.job == FXJ_SCAN && l[6] == ' ')
			snprintf(gFxId, sizeof(gFxId), "%.20s", l + 7);
		else if (gFxJ.job == FXJ_CLEAR && l[6] == ' ')
			gFxFreed = atoi(l + 7);
	} else if (!strncmp(l, "@@SAFE ", 7) && fxSplit(l + 7, w, 2, '|') == 2) {
		gFxSafeKb = atoi(w[0]);
		snprintf(gFxSafeT, sizeof(gFxSafeT), "%s", w[1]);
	} else if (!strncmp(l, "@@VOL ", 6) && fxSplit(l + 6, w, 5, '|') == 5) {
		char a[40], b[40];
		size_t k = strlen(gFxVols);
		fxSize(a, sizeof(a), atoi(w[2]));
		fxSize(b, sizeof(b), atoi(w[3]));
		snprintf(gFxVols + k, sizeof(gFxVols) - k, "%s%s: %s of %s", k ? ", " : "", w[0], a, b);
	} else if (!strncmp(l, "@@ITEM ", 7) && gFxNIt < FX_NIT && fxSplit(l + 7, w, 6, '|') == 6) {
		int i = gFxNIt++;
		gFxIt[i].n = atoi(w[0]);
		gFxIt[i].on = 0;
		gFxIt[i].kb = atoi(w[1]);
		snprintf(gFxIt[i].kind, sizeof(gFxIt[i].kind), "%s", w[2]);
		snprintf(gFxIt[i].vol, sizeof(gFxIt[i].vol), "%s", w[3]);
		snprintf(gFxIt[i].path, sizeof(gFxIt[i].path), "%s", w[4]);
		snprintf(gFxIt[i].twin, sizeof(gFxIt[i].twin), "%s", w[5]);
	} else if (!strncmp(l, "@@LOG ", 6)) {
		char p[700];
		FILE *f = fxLogPath(p, sizeof(p)) ? fopen(p, "a") : 0;
		if (f) {
			fputs(l + 6, f);
			fputs("\n", f);
			fclose(f);
		}
	} else if (strncmp(l, "@@", 2)) {                    /* Tiger's plain sentences */
		while (*l == ' ')
			l++;
		if (*l) {
			snprintf(gFxLast, sizeof(gFxLast), "%s", l);
			lpLabelSet(st, gFxLast);
		}
	}
}
static void fxRunDone(int good, int nopw) {          /* lpDoneM(): the root side is done */
	char m[1300], s[40];
	const char *no = "Nothing was changed: no password was given.";
	if (gFxStop[0])
		rmdir(gFxStop);
	gFxStop[0] = 0;
	if (gFxJ.job == FXJ_SCAN) {
		if (!good) {
			fxSpFail(nopw ? no : gFxFail[0] ? gFxFail : "The look didn\xE2\x80\x99t finish. Try again.");
			return;
		}
		gFxState = 2;
		gFxSafeOn = gFxSafeKb > 0;
		snprintf(m, sizeof(m), "%sFree now: %s.", gFxNIt || gFxSafeKb ? "Tick what may go. What you clear can\xE2\x80\x99t be brought back. " : "Nothing worth clearing was found. ", gFxVols);
		lpLabelSet(gFxSpT, m);
		fxRows();
		fxSpShow();
		done("The disks were looked at. Nothing was changed.");
		return;
	}
	if (gFxJ.job == FXJ_CLEAR) {
		fxSize(s, sizeof(s), gFxFreed);
		snprintf(m, sizeof(m), "Freed %s. Free now: %s. The log names everything that went and what was left alone.", s, gFxVols);
		fxSpFail(good ? m : nopw ? no : gFxFail[0] ? gFxFail : "The clearing didn\xE2\x80\x99t finish. The log says what went.");
		done(good ? "Space was cleared." : "Nothing more was cleared.");
		return;
	}
	if (nopw)
		snprintf(m, sizeof(m), "%s", no);
	else if (!good)
		snprintf(m, sizeof(m), "%s", gFxFail[0] ? gFxFail : gFxLast[0] ? gFxLast : "It stopped before it was finished.");
	else
		snprintf(m, sizeof(m), "%s", gFxRestart ? "Restart to finish." : gFxJ.on ? "It is switched on." : "It is switched off.");
	done(m);
	if (gLpShown == gLpRunP) {
		lpRunSet(good ? LPS_OK : LPS_FAIL, good ? "Done" : nopw ? "Not started" : "Not finished", m, good && gFxRestart ? "Restart" : 0, good && gFxRestart ? "Later" : "Close");
		fxLook();
	}
}
static int fxSpCmd(char *c, size_t n, int job, const char *words) {
	char args[900];
	/* Stop makes this folder (a folder, so no planted link is followed); root only looks whether it is there */
	snprintf(gFxStop, sizeof(gFxStop), "%s/aspire-space-stop-%u-%d", LP_TMP, getuid(), getpid());
	rmdir(gFxStop);
	gFxJ.job = job;
	gFxVols[0] = 0;
	gFxFreed = 0;
	snprintf(args, sizeof(args), "%s %s", words, gFxStop);
	return fxRoot(c, n, FX_SPACE_D, FX_SPACE, FX_SPACE_MD5, FX_SPACE, FX_SPACE_MD5, args);
}
static void fxSpBegan(int ok) {                      /* the sheet while root works */
	if (!ok) {
		gFxStop[0] = 0;
		fxSpFail("It could not be started. Try again in a moment.");
		return;
	}
	gFxState = gFxJ.job == FXJ_SCAN ? 1 : 3;
	mBool(gFxSpBar, "setIndeterminate:", 1);
	lpLabelSet(gFxSpSum, "Your administrator password is needed\xE2\x80\xA6");
	lpLabelSet(gFxSpT, gFxState == 1 ? "Looking. Nothing is changed. This takes a few minutes." : "Clearing what you ticked.");
	fxSpShow();
}
static int fxClearCmd(char *c, size_t n) {
	char a[600];
	size_t k;
	snprintf(a, sizeof(a), "clear %s %s ", gFxId, gFxSafeOn ? "safe" : "-");
	k = strlen(a);
	for (int i = 0; i < gFxNIt; i++)
		if (gFxIt[i].on)
			snprintf(a + strlen(a), sizeof(a) - strlen(a), "%s%d", strlen(a) > k ? "," : "", gFxIt[i].n);
	if (strlen(a) == k)
		snprintf(a + k, sizeof(a) - k, "-");
	return fxSpCmd(c, n, FXJ_CLEAR, a);
}
static int fxBegan(int ok) {                         /* lpRunGo(): Clear goes on in its own sheet */
	if (gFxJ.job != FXJ_CLEAR)
		return 0;
	lpSheetOpen(gFxSpP);
	fxSpBegan(ok);
	return 1;
}
static void fxSpGo(id self, SEL _cmd, id sender) {
	char s[40], b[120], c[3600];
	if (gLpBusy || gFxState == 1 || gFxState == 3)
		return;
	if (gFxState == 2) {
		fxSize(s, sizeof(s), fxChosen());
		snprintf(b, sizeof(b), "Clear %s for good?", s);
		gFxJ.job = FXJ_CLEAR;
		fxAsk(b, "What you ticked goes at once and can\xE2\x80\x99t be brought back, not even from the Trash. Anything in use, or changed since the look, stays.", "Clear");
		setStr(gLpRunGo, "setKeyEquivalent:", "");       /* Cancel is the default here */
		setStr(gLpRunNo, "setKeyEquivalent:", "\r");
		return;
	}
	gFxNIt = gFxSafeOn = 0;
	gFxSafeKb = 0;
	gFxSafeT[0] = gFxId[0] = 0;
	fxSpBegan(fxSpCmd(c, sizeof(c), FXJ_SCAN, "scan") && lpRoot(LPK_FIX, 0, c));
}
static void fxStopIt(void) {
	if (gFxStop[0])
		mkdir(gFxStop, 0700);
}
static void fxUnselect(void) {                       /* the pane goes away: a look stops; what is being cleared finishes */
	if (gFxState == 1)
		fxStopIt();
}
static void fxSpNo(id self, SEL _cmd, id sender) {   /* Done; while it runs: Stop */
	if (gFxState == 1 || gFxState == 3) {
		fxStopIt();
		lpLabelSet(gFxSpSum, "Stopping\xE2\x80\xA6");
		return;
	}
	lpSheetClose();
}
static void fxBack(void) {                           /* the run sheet closed: back to the sheet it came from */
	if (gFxJ.job == FXJ_CLEAR)
		fxSpace(gSelf, 0, 0);
	else
		fxOpen(gSelf, 0, 0);
}
static void fxTick(id self, SEL _cmd, id sender) {
	long i = mGetLong(sender, "tag");
	int on = mGetLong(sender, "state") != 0;           /* sel-ok: an NSButton check box (10.0) */
	if (i == 0)
		gFxSafeOn = on;
	else if (i > 0 && i <= gFxNIt)
		gFxIt[i - 1].on = on;
	fxSpShow();
}
static void fxLog(id self, SEL _cmd, id sender) {
	char p[700];
	if (!fxLogPath(p, sizeof(p)) || access(p, 0) != 0 || !efiOpen(p))
		done("There is no log yet.");
}
static void fxRegister(Class c) {
	static const struct { const char *sel; IMP imp; } m[] = {{"fxOpen:", (IMP)fxOpen}, {"fxBg:", (IMP)fxBg}, {"fxIn:", (IMP)fxIn}, {"fxTls:", (IMP)fxTls},
		{"fxTiger:", (IMP)fxTiger}, {"fxSpace:", (IMP)fxSpace}, {"fxSpGo:", (IMP)fxSpGo}, {"fxSpNo:", (IMP)fxSpNo}, {"fxTick:", (IMP)fxTick}, {"fxLog:", (IMP)fxLog}};
	for (size_t i = 0; i < sizeof(m) / sizeof(m[0]); i++)
		addMethod(c, S(m[i].sel), m[i].imp, "v@:@");
}
#else   /* the Apple silicon pane: real Macs only */
static int fxWanted(void) { return 0; }
static void fxUnselect(void) {}
static void fxRegister(Class c) {}
#endif
