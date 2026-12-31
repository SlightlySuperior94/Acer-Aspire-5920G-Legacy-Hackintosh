/* perm_win.h (perm7h, on request):
   the one Permissions window, shared by the menu app (Permissions... item, launch / wake check), the pane (Tools >
   Permissions..., opened by itself when a needed switch is off) and Install Acer EFI (after a good extras install).
   Spec: macos-permissions-check skill, section 6.

   Include after ../common/ui_native.h and the file's newClass / addMethod / doneClass, with PW_HOST set to the tool
   (PW_MENU, PW_PANE or PW_INST) and PW_DARWIN() its Darwin major, PW_THIS(lower) its "This Laptop" / "this Mac".

   The table (kPw) is what our code really uses (audit 10 Dec), per release:
   - Accessibility, menu app: CGEventPost (Mojave on asks for it) for the AirPods stem presses (pods run on 10.14 and
     older only) and a launch key set to Play / Pause (any release). 10.9 - 10.13 post without asking; 10.4 posts with
     IOHIDPostEvent (no check), so there is no row before 10.14.
   - Automation menu app > iTunes: the AirPods pause / resume (AppleScript to iTunes; 10.14 only, pods stop at 18).
   - Automation pane host > Terminal: the Option-click text menus (optional; the host is System Settings / System
     Preferences, not ours, so no Fix there).
   - Automation Install Acer EFI > loginwindow: Restart Now.
   - Files & Folders > Desktop, Collect Logs: saving the file there (10.15+).
   - Input Monitoring, and Accessibility again, menu app: Touch Assist, only on macOS 26 with a touchscreen (touch1).
   Not used anywhere: Screen Recording (screencapture runs only below 10.14), Full Disk Access,
   Bluetooth (IOBluetooth is loaded only where pods run, 10.14 and older), Local Network. So nothing needs a relaunch.
   No rows on 10.4 - 10.13.

   Live state: the owner reads its own switch (AXIsProcessTrusted, AEDeterminePermissionToAutomateTarget without
   asking; both are read fresh each time, so a switch works at once, with no quit and reopen) and keeps it in the shared
   preferences (org.acer5920g.monitor, PermState_<key>: 1 on, 2 off, 3 not asked yet); the others show that. While the
   window is visible a 1 s timer reads again (and asks a running menu app to read its own), stopped when the window
   closes, hides or is minimized; nothing runs while it is not shown and nothing keeps the machine awake.
   Open... asks first (the system's own prompt) and then opens the exact Privacy & Security page. Fix (macOS 10.15 on,
   our own bundle ids only): tccutil reset <service> <id> and ask again, for a switch that shows on but does not work. */
#ifndef PERM_WIN_H
#define PERM_WIN_H

enum { PW_MENU = 1, PW_PANE = 2, PW_INST = 4, PW_LOGS = 8 };
enum { PW_AX = 1, PW_AE = 2, PW_FILE = 3, PW_IN = 4 };
#define PW_DOMAIN "org.acer5920g.monitor"
#define PW_KA_PLAY 8                            /* MON_KA_PLAY (mon_io.h) */
typedef struct {
	const char *key, *name, *why;
	int minD, maxD, owner, kind, optional;
	const char *svc, *bid, *target;             /* tccutil service and our bundle id (0: no Fix); the Apple event target */
	unsigned int aeClass, aeId;
} PwRow;
static const PwRow kPw[] = {
	{"ax", "Accessibility: AspireSMC", "Lets the AirPods stem presses and a launch key set to Play / Pause send the "
		"media keys.", 18, 99, PW_MENU, PW_AX, 0, "Accessibility", "org.acer5920g.monitor", 0, 0, 0},
	{"input", "Input Monitoring: AspireSMC", "Lets Touch Assist see where your fingers are on the touchscreen.", 25, 99, PW_MENU,
		PW_IN, 0, "ListenEvent", "org.acer5920g.monitor", 0, 0, 0},   /* touch1 */
	{"itunes", "Automation: AspireSMC \xE2\x86\x92 iTunes", "Pauses iTunes when an AirPod is taken out and plays it again "
		"when it goes back in.", 18, 18, PW_MENU, PW_AE, 0, 0, 0, "com.apple.iTunes", 0x2A2A2A2A, 0x2A2A2A2A},
	{"term", 0, "Option-click on Collect Logs or Mount EFI runs its text menu in Terminal. Optional.", 18, 99, PW_PANE, PW_AE,
		1, 0, 0, "com.apple.Terminal", 0x2A2A2A2A, 0x2A2A2A2A},
	{"restart", "Automation: Install Acer EFI \xE2\x86\x92 loginwindow", "Lets Restart Now in Install Acer EFI restart %s.",
		18, 99, PW_INST, PW_AE, 0, "AppleEvents", "org.acer5920g.installer", "com.apple.loginwindow", 0x61657674, 0x72727374},
	{"downloads", "Files & Folders: Collect Logs \xE2\x86\x92 Downloads Folder", "Lets Collect Logs save its file in your "
		"Downloads folder (where it goes unless you pick another).", 19, 99, PW_LOGS, PW_FILE, 0, "SystemPolicyDownloadsFolder",
		"org.acer5920g.collectlogs", 0, 0, 0},   /* ui7m-c3 */
	{"desktop", "Files & Folders: Collect Logs \xE2\x86\x92 Desktop", "Only when you pick the Desktop in its Save to menu. "
		"Optional.", 19, 99, PW_LOGS, PW_FILE, 1, "SystemPolicyDesktopFolder", "org.acer5920g.collectlogs", 0, 0, 0},
};
#define PW_N ((int)(sizeof(kPw) / sizeof(kPw[0])))

extern void *dlsym(void *handle, const char *symbol);
static id pw_ns(const char *u) {
	CFStringRef s = CFStringCreateWithCString(0, u, kCFStringEncodingUTF8);
	return s ? ui_m0((id)s, "autorelease") : 0;
}
static void pw_key(char *k, size_t n, const char *pre, const char *key) { snprintf(k, n, "%s%s", pre, key); }
static int pw_prefInt(const char *key, int def) {
	CFStringRef k = CFStringCreateWithCString(0, key, kCFStringEncodingUTF8), a = CFStringCreateWithCString(0, PW_DOMAIN,
		kCFStringEncodingUTF8);
	CFTypeRef v = k && a ? CFPreferencesCopyAppValue(k, a) : 0;
	int r = def;
	if (v && CFGetTypeID(v) == CFNumberGetTypeID())
		CFNumberGetValue((CFNumberRef)v, kCFNumberSInt32Type, &r);
	if (v) CFRelease(v);
	if (k) CFRelease(k);
	if (a) CFRelease(a);
	return r;
}
static void pw_prefSet(const char *key, int val) {
	if (pw_prefInt(key, -99) == val)
		return;                                    /* written only when it changes */
	CFStringRef k = CFStringCreateWithCString(0, key, kCFStringEncodingUTF8), a = CFStringCreateWithCString(0, PW_DOMAIN,
		kCFStringEncodingUTF8);
	CFNumberRef v = CFNumberCreate(0, kCFNumberSInt32Type, &val);
	if (k && a && v) {
		CFPreferencesSetAppValue(k, v, a);
		CFPreferencesAppSynchronize(a);
	}
	if (v) CFRelease(v);
	if (k) CFRelease(k);
	if (a) CFRelease(a);
}
static void pw_sync(void) {
	CFStringRef a = CFStringCreateWithCString(0, PW_DOMAIN, kCFStringEncodingUTF8);
	if (a) {
		CFPreferencesAppSynchronize(a);
		CFRelease(a);
	}
}
/* touch1: the menu app says whether this is macOS 26 with a touchscreen */
static int pw_touch(void) { return PW_DARWIN() >= 25 && pw_prefInt("PermTouch", 0) == 1 && pw_prefInt("TouchAssist", 1) != 0; }
static int pw_playKey(void) {
	for (int k = 1; k <= 8; k++) {
		char n[16];
		snprintf(n, sizeof(n), "KeyAct%d", k);
		if (pw_prefInt(n, 0) == PW_KA_PLAY)
			return 1;
	}
	return 0;
}
static int pw_needed(int i) {                   /* this row applies here, now */
	int d = PW_DARWIN();
	const PwRow *r = &kPw[i];
	if (d < r->minD || d > r->maxD)
		return 0;
	if (!strcmp(r->key, "itunes"))
		return pw_prefInt("PermPods", 0) == 1;     /* the menu app says whether its AirPods control runs here */
	if (!strcmp(r->key, "ax"))
		return (d == 18 && pw_prefInt("PermPods", 0) == 1) || pw_touch() || pw_playKey();
	if (r->kind == PW_IN)
		return pw_touch();
	return 1;
}
static int pw_count(void) {
	int n = 0;
	for (int i = 0; i < PW_N; i++)
		n += pw_needed(i);
	return n;
}
/* the owner's own switch, read fresh: 1 on, 2 off, 3 not asked yet, 0 cannot tell here (the other app is not running) */
typedef struct { unsigned int type; void *data; } PwDesc;
static int pw_ae(const PwRow *r, int ask) {
	int (*mk)(unsigned int, const void *, long, PwDesc *) = (int (*)(unsigned int, const void *, long, PwDesc *))dlsym((void *)-2,
		"AECreateDesc");
	int (*rm)(PwDesc *) = (int (*)(PwDesc *))dlsym((void *)-2, "AEDisposeDesc");
	int (*det)(const PwDesc *, unsigned int, unsigned int, unsigned char) = (int (*)(const PwDesc *, unsigned int,
		unsigned int, unsigned char))dlsym((void *)-2, "AEDeterminePermissionToAutomateTarget");
	PwDesc d = {0, 0};
	if (!mk || !rm || !det || mk(0x62756E64 /* typeApplicationBundleID 'bund' */, r->target, (long)strlen(r->target), &d) != 0)
		return 0;
	int e = det(&d, r->aeClass, r->aeId, ask ? 1 : 0);
	rm(&d);
	return e == 0 ? 1 : e == -1743 ? 2 : e == -1744 ? 3 : 0;   /* -600: the target is not running */
}
static int pw_ax(void) {
	unsigned char (*t)(void) = (unsigned char (*)(void))dlsym((void *)-2, "AXIsProcessTrusted");
	return t ? (t() ? 1 : 2) : 0;
}
static int pw_input(void) {                      /* touch1: IOHIDCheckAccess(kIOHIDRequestTypeListenEvent) */
	int (*f)(int) = (int (*)(int))dlsym((void *)-2, "IOHIDCheckAccess");   /* sym-ok: 10.15+, NULL-tested */
	int r = f ? f(1) : -1;
	return r == 0 ? 1 : r == 1 ? 2 : r == 2 ? 3 : 0;
}
static int pw_read(int i) {
	const PwRow *r = &kPw[i];
	char k[40];
	pw_key(k, sizeof(k), "PermState_", r->key);
	if (r->owner == PW_HOST) {
		int s = r->kind == PW_AX ? pw_ax() : r->kind == PW_AE ? pw_ae(r, 0) : r->kind == PW_IN ? pw_input() : 0;
		if (s) {
			pw_prefSet(k, s);
			return s;
		}
	}
	return pw_prefInt(k, 0);
}
static void pw_post(const char *name) {
	/* looked up: Install Acer EFI does not link them */
	void *(*dc)(void) = (void *(*)(void))dlsym((void *)-2, "CFNotificationCenterGetDistributedCenter");
	void (*post)(void *, CFStringRef, const void *, const void *, unsigned char) = (void (*)(void *, CFStringRef,
		const void *, const void *, unsigned char))dlsym((void *)-2, "CFNotificationCenterPostNotification");
	CFStringRef n = CFStringCreateWithCString(0, name, kCFStringEncodingUTF8);
	void *c = dc ? dc() : 0;
	if (c && n && post)
		post(c, n, 0, 0, 1);                       /* no object, no user info: allowed from a sandboxed host */
	if (n) CFRelease(n);
}
static void pw_page(const char *anchor) {        /* as7g's link per release */
	char u[160];
	id ws = ui_m0(UI_C("NSWorkspace"), "sharedWorkspace");
	if (PW_DARWIN() >= 26) {
		snprintf(u, sizeof(u), "x-apple.systempreferences:com.apple.settings.PrivacySecurity.extension?%s", anchor);
		id url = ui_m1(UI_C("NSURL"), "URLWithString:", pw_ns(u));
		if (url && ((BOOL (*)(id, SEL, id))objc_msgSend)(ws, UI_S("openURL:"), url))
			return;
	}
	snprintf(u, sizeof(u), "x-apple.systempreferences:com.apple.preference.security?%s", anchor);
	id url = ui_m1(UI_C("NSURL"), "URLWithString:", pw_ns(u));
	if (url)
		((BOOL (*)(id, SEL, id))objc_msgSend)(ws, UI_S("openURL:"), url);
}
static const char *pw_anchor(const PwRow *r) {
	return r->kind == PW_AX ? "Privacy_Accessibility" : r->kind == PW_AE ? "Privacy_Automation" : r->kind == PW_IN ? "Privacy_ListenEvent" : "Privacy_FilesAndFolders";
}

/* ---- asking: the system's own prompt first (off the main thread for Apple events: it waits for the answer) ---- */
static volatile int gPwAskDone = -1;            /* row whose background ask has finished: its page opens on the tick */
static int gPwAskPage[PW_N];
static void pw_class(void);
static void pw_askThread(id self, SEL _c, id num) {
	id pool = ui_m0(ui_m0(UI_C("NSAutoreleasePool"), "alloc"), "init");
	int i = (int)((long (*)(id, SEL))objc_msgSend)(num, UI_S("longValue"));
	if (i >= 0 && i < PW_N)
		pw_ae(&kPw[i], 1);
	if (i >= 0 && i < PW_N && gPwAskPage[i])
		gPwAskDone = i;
	ui_m0(pool, "drain");
}
static id gPwCtl;
static void pw_ask(int i, int page) {           /* page: open the settings page after the prompt (else the prompt only) */
	const PwRow *r = &kPw[i];
	if (r->owner != PW_HOST) {
		if (r->owner == PW_MENU) {                 /* the running menu app asks for itself */
			char n[80];
			snprintf(n, sizeof(n), "org.acer5920g.monitor.perm.ask.%s", r->key);
			pw_post(n);
		}
		if (page)
			pw_page(pw_anchor(r));
		return;
	}
	if (r->kind == PW_AX) {
		unsigned char (*t)(id) = (unsigned char (*)(id))dlsym((void *)-2, "AXIsProcessTrustedWithOptions");
		id *kp = (id *)dlsym((void *)-2, "kAXTrustedCheckOptionPrompt");
		if (t && kp && *kp) {                      /* {kAXTrustedCheckOptionPrompt: YES}: the system's prompt */
			id *yes = (id *)dlsym((void *)-2, "kCFBooleanTrue");
			id o = yes && *yes ? ((id (*)(id, SEL, id, id))objc_msgSend)(UI_C("NSDictionary"),
				UI_S("dictionaryWithObject:forKey:"), *yes, *kp) : 0;
			if (o && t(o) && !page)
				return;
		}
		if (page)
			pw_page(pw_anchor(r));
		return;
	}
	if (r->kind == PW_IN) {                       /* touch1: the system's prompt; it does not wait for the answer */
		unsigned char (*f)(int) = (unsigned char (*)(int))dlsym((void *)-2, "IOHIDRequestAccess");   /* sym-ok: 10.15+, NULL-tested */
		if (f)
			f(1);
	}
	if (r->kind == PW_AE) {
		pw_class();
		if (gPwCtl) {                              /* the prompt waits for its answer: not on the main thread */
			id num = ((id (*)(id, SEL, int))objc_msgSend)(UI_C("NSNumber"), UI_S("numberWithInt:"), i);
			gPwAskPage[i] = page;
			((void (*)(id, SEL, SEL, id, id))objc_msgSend)(UI_C("NSThread"), UI_S("detachNewThreadSelector:toTarget:withObject:"),
				UI_S("pwAsk:"), gPwCtl, num);
			return;                                /* the page opens on the window's tick once the prompt is answered */
		}
		pw_ae(r, 1);
	}
	if (page)
		pw_page(pw_anchor(r));
}

/* ---- the window ---- */
static id gPwWin, gPwTimer, gPwHead, gPwState[PW_N], gPwOpen[PW_N], gPwFix[PW_N];
static int gPwRow[PW_N], gPwRows, gPwAsked[PW_N], gPwFixAt[PW_N];
static char gPwNote[200];
static id pw_label(id cv, NSRect f, const char *t, CGFloat size, int bold, int grey) {
	id l = ((id (*)(id, SEL, NSRect))objc_msgSend)(ui_m0(UI_C("NSTextField"), "alloc"), UI_S("initWithFrame:"), f);
	ui_m1(l, "setStringValue:", pw_ns(t));
	((void (*)(id, SEL, BOOL))objc_msgSend)(l, UI_S("setEditable:"), 0);
	((void (*)(id, SEL, BOOL))objc_msgSend)(l, UI_S("setSelectable:"), 0);
	((void (*)(id, SEL, BOOL))objc_msgSend)(l, UI_S("setBordered:"), 0);
	((void (*)(id, SEL, BOOL))objc_msgSend)(l, UI_S("setDrawsBackground:"), 0);
	ui_m1(l, "setFont:", ((id (*)(id, SEL, CGFloat))objc_msgSend)(UI_C("NSFont"), UI_S(bold ? "boldSystemFontOfSize:" :
		"systemFontOfSize:"), size));
	if (grey) {
		id col = UI_C("NSColor");
		ui_m1(l, "setTextColor:", ui_responds(col, "secondaryLabelColor") ? ui_m0(col, "secondaryLabelColor") :
			ui_m0(col, "disabledControlTextColor"));
	}
	ui_m1(cv, "addSubview:", l);
	ui_m0(l, "release");
	return l;
}
static id pw_button(id cv, NSRect f, const char *t, const char *act, long tag) {
	id b = ((id (*)(id, SEL, NSRect))objc_msgSend)(ui_m0(UI_C("NSButton"), "alloc"), UI_S("initWithFrame:"), f);
	ui_m1(b, "setTitle:", pw_ns(t));
	((void (*)(id, SEL, unsigned long))objc_msgSend)(b, UI_S("setBezelStyle:"), 1UL);   /* NSRoundedBezelStyle: push button */
	ui_m1(b, "setTarget:", gPwCtl);
	((void (*)(id, SEL, SEL))objc_msgSend)(b, UI_S("setAction:"), UI_S(act));
	((void (*)(id, SEL, long))objc_msgSend)(b, UI_S("setTag:"), tag);
	ui_m1(cv, "addSubview:", b);
	ui_m0(b, "release");
	return b;
}
static const char *pw_settings(void) { return PW_DARWIN() >= 22 ? "System Settings" : "System Preferences"; }
static void pw_rowName(int i, char *o, size_t n) {
	if (!strcmp(kPw[i].key, "term"))
		snprintf(o, n, "Automation: %s \xE2\x86\x92 Terminal", pw_settings());
	else
		snprintf(o, n, "%s", kPw[i].name);
}
static void pw_refresh(void) {
	if (!gPwWin)
		return;
	pw_sync();
	for (int j = 0; j < gPwRows; j++) {
		int i = gPwRow[j], s = pw_read(i);
		const PwRow *r = &kPw[i];
		ui_m1(gPwState[j], "setStringValue:", pw_ns(s == 1 ? "\xE2\x9C\x93 On" : s == 2 ? "\xE2\x9C\x95 Off" : s == 3 ?
			"\xE2\x9C\x95 Not asked yet" : r->owner == PW_LOGS ? "Asks when it saves" : "Not checked yet"));
		/* Fix: only for our own ids, 10.15 on (tccutil takes a bundle id from 10.15), once Open... was used and it is
		   still not on (a switch that shows on for an old copy of the app) */
		int fix = r->svc && r->bid && PW_DARWIN() >= 19 && gPwAsked[j] && s != 1;
		((void (*)(id, SEL, BOOL))objc_msgSend)(gPwFix[j], UI_S("setHidden:"), !fix);
	}
}
static void pw_stopTimer(void) {
	if (gPwTimer) {
		ui_m0(gPwTimer, "invalidate");
		gPwTimer = 0;
	}
}
static void pw_startTimer(void) {
	if (gPwTimer || !gPwWin)
		return;
	gPwTimer = ((id (*)(id, SEL, double, id, SEL, id, BOOL))objc_msgSend)(UI_C("NSTimer"),
		UI_S("scheduledTimerWithTimeInterval:target:selector:userInfo:repeats:"), 1.0, gPwCtl, UI_S("pwTick:"), (id)0, 1);
}
static void pw_tick(id self, SEL _c, id t) {
	int vis = gPwWin && ((BOOL (*)(id, SEL))objc_msgSend)(gPwWin, UI_S("isVisible")) &&
		!((BOOL (*)(id, SEL))objc_msgSend)(gPwWin, UI_S("isMiniaturized"));
	if (!vis) {                                    /* closed, hidden or in the Dock: no timer until it shows again */
		pw_stopTimer();
		return;
	}
	if (gPwAskDone >= 0) {                         /* the Apple event prompt was answered: now the page */
		int i = gPwAskDone;
		gPwAskDone = -1;
		if (pw_ae(&kPw[i], 0) != 1)
			pw_page(pw_anchor(&kPw[i]));
	}
	for (int j = 0; j < gPwRows; j++)              /* Fix: ask again a moment after tccutil reset */
		if (gPwFixAt[j] && --gPwFixAt[j] == 0)
			pw_ask(gPwRow[j], 1);
	if (PW_HOST != PW_MENU)
		for (int j = 0; j < gPwRows; j++)
			if (kPw[gPwRow[j]].owner == PW_MENU) {  /* a running menu app reads its own switches now */
				pw_post("org.acer5920g.monitor.perm.check");
				break;
			}
	pw_refresh();
}
static void pw_openRow(id self, SEL _c, id sender) {
	long j = ((long (*)(id, SEL))objc_msgSend)(sender, UI_S("tag"));
	if (j < 0 || j >= gPwRows)
		return;
	gPwAsked[j] = 1;
	pw_ask(gPwRow[j], 1);
	pw_refresh();
}
static void pw_fixRow(id self, SEL _c, id sender) {
	long j = ((long (*)(id, SEL))objc_msgSend)(sender, UI_S("tag"));
	if (j < 0 || j >= gPwRows)
		return;
	const PwRow *r = &kPw[gPwRow[j]];
	if (!r->svc || !r->bid || strncmp(r->bid, "org.acer5920g.", 14) != 0)
		return;                                    /* our own ids only */
	id av[3] = {pw_ns("reset"), pw_ns(r->svc), pw_ns(r->bid)};
	id args = ((id (*)(id, SEL, id *, unsigned long))objc_msgSend)(UI_C("NSArray"), UI_S("arrayWithObjects:count:"), av, 3UL);
	id task = ((id (*)(id, SEL, id, id))objc_msgSend)(UI_C("NSTask"), UI_S("launchedTaskWithLaunchPath:arguments:"),
		pw_ns("/usr/bin/tccutil"), args);
	syslog(5, "AspireSMC: permissions: tccutil reset %s %s %s", r->svc, r->bid, task ? "started" : "failed");
	char k[40];
	pw_key(k, sizeof(k), "PermState_", r->key);
	pw_prefSet(k, 3);
	gPwFixAt[j] = 2;                               /* ask again on the second tick, once tccutil is done */
	pw_startTimer();
}
static void pw_done(id self, SEL _c, id sender) { if (gPwWin) ui_m1(gPwWin, "performClose:", (id)0); }
static void pw_willClose(id self, SEL _c, id n) { pw_stopTimer(); }
static void pw_shown(id self, SEL _c, id n) {   /* deminiaturized, app shown again: the live check again */
	if (gPwWin && ((BOOL (*)(id, SEL))objc_msgSend)(gPwWin, UI_S("isVisible"))) {
		pw_refresh();
		pw_startTimer();
	}
}
static void pw_hid(id self, SEL _c, id n) { pw_stopTimer(); }
static void pw_class(void) {
	if (gPwCtl)
		return;
	Class c = (Class)UI_C("AcerPermCtl");
	if (!c) {
		c = newClass((Class)UI_C("NSObject"), "AcerPermCtl");
		if (!c)
			return;
		static const struct { const char *sel; IMP imp; } m[] = {
			{"pwTick:", (IMP)pw_tick}, {"pwOpenRow:", (IMP)pw_openRow}, {"pwFixRow:", (IMP)pw_fixRow}, {"pwDone:", (IMP)pw_done},
			{"pwAsk:", (IMP)pw_askThread}, {"windowWillClose:", (IMP)pw_willClose},
			{"windowDidMiniaturize:", (IMP)pw_hid}, {"windowDidDeminiaturize:", (IMP)pw_shown}, {"pwAppHid:", (IMP)pw_hid},
			{"pwAppShown:", (IMP)pw_shown},
		};
		for (size_t i = 0; i < sizeof(m) / sizeof(m[0]); i++)
			addMethod(c, UI_S(m[i].sel), m[i].imp, "v@:@");
		doneClass(c);
	}
	gPwCtl = ui_m0(ui_m0((id)c, "alloc"), "init");
	id nc = ui_m0(UI_C("NSNotificationCenter"), "defaultCenter");
	((void (*)(id, SEL, id, SEL, id, id))objc_msgSend)(nc, UI_S("addObserver:selector:name:object:"), gPwCtl,
		UI_S("pwAppHid:"), pw_ns("NSApplicationDidHideNotification"), (id)0);
	((void (*)(id, SEL, id, SEL, id, id))objc_msgSend)(nc, UI_S("addObserver:selector:name:object:"), gPwCtl,
		UI_S("pwAppShown:"), pw_ns("NSApplicationDidUnhideNotification"), (id)0);
}
/* note: 0, or one line on top (why it opened by itself) */
static void pw_open(const char *note) {
	if (!pw_count())
		return;                                    /* 10.4 - 10.13, or nothing used here */
	pw_class();
	if (!gPwCtl)
		return;
	snprintf(gPwNote, sizeof(gPwNote), "%s", note ? note : "");
	if (gPwWin) {                                  /* built again: the rows can change (a launch key set to Play) */
		pw_stopTimer();
		((void (*)(id, SEL, id))objc_msgSend)(gPwWin, UI_S("setDelegate:"), (id)0);
		ui_m1(gPwWin, "orderOut:", (id)0);
		ui_m0(gPwWin, "release");
		gPwWin = 0;
	}
	gPwRows = 0;
	for (int i = 0; i < PW_N; i++)
		if (pw_needed(i)) {
			gPwAsked[gPwRows] = gPwFixAt[gPwRows] = 0;
			gPwRow[gPwRows++] = i;
		}
	const CGFloat pwW = 580, pwRH = 64, pwTop = 92;   /* r1: room for a four-line header */
	CGFloat pwH = pwTop + gPwRows * pwRH + 52;
	gPwWin = ((id (*)(id, SEL, NSRect, unsigned long, unsigned long, BOOL))objc_msgSend)(ui_m0(UI_C("NSWindow"), "alloc"),
		UI_S("initWithContentRect:styleMask:backing:defer:"), (NSRect){{0, 0}, {pwW, pwH}}, 1UL | 2UL | 4UL, 2UL, 0);
	ui_m1(gPwWin, "setTitle:", pw_ns("Permissions"));
	((void (*)(id, SEL, BOOL))objc_msgSend)(gPwWin, UI_S("setReleasedWhenClosed:"), 0);
	ui_m1(gPwWin, "setDelegate:", gPwCtl);
	id cv = ui_m0(gPwWin, "contentView");
	char t[400];
	snprintf(t, sizeof(t), "%s%sThe switches the AspireSMC tools use on %s. Each is in %s > %s. Open\xE2\x80\xA6 asks "
		"first, then shows the page%s", gPwNote,
		gPwNote[0] ? " " : "", PW_THIS(1), pw_settings(), PW_DARWIN() >= 22 ? "Privacy & Security" :
		"Security & Privacy > Privacy", pw_touch() ? ". If macOS offers to quit and reopen AspireSMC, let it." :   /* touch1 */
		"; a switch works as soon as it is on, without quitting anything.");
	gPwHead = pw_label(cv, (NSRect){{20, pwH - pwTop + 8}, {pwW - 40, 68}}, t, 12, 0, 0);
	for (int j = 0; j < gPwRows; j++) {
		const PwRow *r = &kPw[gPwRow[j]];
		CGFloat y = pwH - pwTop - (j + 1) * pwRH;
		char nm[120], why[240];
		pw_rowName(gPwRow[j], nm, sizeof(nm));
		snprintf(why, sizeof(why), r->why, PW_THIS(1));
		if (r->kind == PW_AX && pw_touch())          /* touch1 */
			snprintf(why, sizeof(why), "Lets Touch Assist press, drag and scroll where you touch%s.", pw_playKey() ?
				", and a Play / Pause launch key send the media keys" : "");
		else if (r->kind == PW_AX && PW_DARWIN() >= 19)   /* r1: from 10.15 macOS runs the AirPods itself */
			snprintf(why, sizeof(why), "Lets a launch key set to Play / Pause send the media keys.");
		pw_label(cv, (NSRect){{20, y + 38}, {328, 18}}, nm, 13, 1, 0);
		pw_label(cv, (NSRect){{20, y + 4}, {340, 32}}, why, 11, 0, 1);
		gPwState[j] = pw_label(cv, (NSRect){{352, y + 38}, {116, 18}}, "", 12, 0, 0);
		gPwOpen[j] = pw_button(cv, (NSRect){{470, y + 32}, {96, 28}}, "Open\xE2\x80\xA6", "pwOpenRow:", j);
		gPwFix[j] = pw_button(cv, (NSRect){{470, y + 4}, {96, 28}}, "Fix", "pwFixRow:", j);
		ui_m1(gPwFix[j], "setToolTip:", pw_ns("Switched on but still off here? Fix makes macOS forget the old entry for "
			"this app and asks again."));
	}
	id d = pw_button(cv, (NSRect){{pwW - 110, 14}, {96, 28}}, "Done", "pwDone:", 0);
	ui_m1(d, "setKeyEquivalent:", pw_ns("\r"));
	pw_refresh();
	ui_m0(gPwWin, "center");
	((void (*)(id, SEL, BOOL))objc_msgSend)(ui_m0(UI_C("NSApplication"), "sharedApplication"),
		UI_S("activateIgnoringOtherApps:"), 1);
	ui_m1(gPwWin, "makeKeyAndOrderFront:", (id)0);
	pw_startTimer();
}
/* any needed switch that reads off (the pane opens the window by itself then; the menu app at launch / wake when one went
   from on to off). Optional rows do not count. went: only a switch that was on before. */
__attribute__((unused)) static int pw_missing(int went) {
	int n = 0;
	for (int i = 0; i < PW_N; i++) {
		if (!pw_needed(i) || kPw[i].optional)
			continue;
		char k[40];
		pw_key(k, sizeof(k), "PermState_", kPw[i].key);
		int was = pw_prefInt(k, 0), s = pw_read(i);
		if (s == 2 && (!went || was == 1))
			n++;
	}
	return n;
}
#endif
