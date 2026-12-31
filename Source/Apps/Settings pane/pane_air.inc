/* pane_air.inc - c20: Sound > AirPlay (30 Dec 2026; on request).
   The switch, the name, the output and the buffer of "AirPlay Speaker" (build/airplay-1), a small program of this user that
   lets an iPhone, iPad or Mac on the network play its sound here. Off by default, no administrator, no password. Its own
   header (airplay_ctl.h) writes the login item and reads the state; the page only where ap_offered() says yes: 10.6.8, a
   64-bit processor, the program in this pane. launchctl waits until the old one has quit, so it runs on a worker thread. */
#if !defined(__arm64__) && !defined(__aarch64__)
#include "airplay_ctl.h"
#ifdef __i386__
#pragma weak AudioObjectGetPropertyData
#endif
extern int AudioObjectGetPropertyData(uint32_t obj, const void *a, uint32_t qsize, const void *q, uint32_t *size, void *out);
static struct { id page, on, name, out, buf, st, sub, log; } gAir[3];
static char gAirExe[1024];
static AudSide gAirDev;                              /* the outputs in the pop-up, after "System Output" */
static char gAirUid[AUD_MAXDEV][256];
static ApSet gAirSet;                                /* what the worker starts with: written only while none runs */
static int gAirBusy, gAirAgain, gAirOn, gAirBad;     /* gAirBusy: 1 a worker runs; gAirOn: what it does; gAirBad: the last start failed */
static double gAirT0;                                /* since when it says "starting" */

static int airWanted(void) {                         /* 1 = this system gets the page */
	static int known;
	if (!known) {
		id bp = gSelf ? m0(m0(gSelf, "bundle"), "bundlePath") : 0;
		const char *p = bp ? (const char *)m0(bp, "UTF8String") : 0;
		if (!p)
			return 0;
		known = ap_offered(p, gAirExe, sizeof(gAirExe)) ? 1 : 2;
	}
	return known == 1 && paneDarwin() == liveDarwin();
}
static void airDevUid(uint32_t dev, char *o, size_t n) {
	struct { uint32_t sel, scope, el; } a = {0x75696420 /* 'uid ' */, 0x676c6f62 /* 'glob' */, 0};
	CFStringRef s = 0;
	uint32_t size = sizeof(s);
	o[0] = 0;
	if (AudioObjectGetPropertyData && AudioObjectGetPropertyData(dev, &a, 0, 0, &size, &s) == 0 && s) {
		if (!CFStringGetCString(s, o, (CFIndex)n, kCFStringEncodingUTF8))
			o[0] = 0;
		CFRelease(s);
	}
}
/* the pop-up: the system's output, every output there is now, and a chosen one that is not connected */
static void airOutFill(int m) {
	char uid[256], nm[120], t[160];
	int pick = 0;
	AudState a;
	id p = gAir[m].out;
	if (!p)
		return;
	aud_read(&a);
	gAirDev = a.out;
	mon_pref_get_str("AirPlayOutput", uid, sizeof(uid));
	m0(p, "removeAllItems");
	setStr(p, "addItemWithTitle:", "System Output");
	for (int i = 0; i < gAirDev.ndev && i < AUD_MAXDEV; i++) {
		airDevUid(gAirDev.dev[i], gAirUid[i], sizeof(gAirUid[i]));
		snprintf(t, sizeof(t), "%s", gAirDev.devName[i]);
		for (int k = 0; k < i; k++)                  /* a pop-up holds each title once */
			if (!strcmp(gAirDev.devName[k], gAirDev.devName[i]))
				snprintf(t, sizeof(t), "%s (%d)", gAirDev.devName[i], i + 1);
		setStr(p, "addItemWithTitle:", t);
		if (uid[0] && !strcmp(uid, gAirUid[i]))
			pick = i + 1;
	}
	if (uid[0] && !pick) {
		mon_pref_get_str("AirPlayOutputName", nm, sizeof(nm));
		snprintf(t, sizeof(t), "%s (not connected)", nm[0] ? nm : "Chosen output");
		setStr(p, "addItemWithTitle:", t);
		pick = gAirDev.ndev + 1;
	}
	mLong(p, "selectItemAtIndex:", pick);
}
static void airShow(int m) {
	ApStatus st;
	char t[420], log[1024];
	const char *w = "Off";
	int on, k;
	if (!gAir[m].page)
		return;
	ap_status(&st);
	on = gAirBusy ? gAirOn : st.state != AP_OFF;
	k = gAirBusy ? AP_STARTING : st.state;
	if (k != AP_STARTING)
		gAirT0 = 0;
	else if (!gAirT0)
		gAirT0 = CFAbsoluteTimeGetCurrent();
	else if (!gAirBusy && CFAbsoluteTimeGetCurrent() - gAirT0 > 15)
		k = AP_FAULT;
	t[0] = 0;
	if (gAirBusy)
		w = gAirOn ? "Starting\xE2\x80\xA6" : "Turning off\xE2\x80\xA6";
	else if (k == AP_STARTING)
		w = "Starting\xE2\x80\xA6";
	else if (k == AP_WAITING) {
		w = "Ready";
		snprintf(t, sizeof(t), "On an iPhone, iPad or Mac, choose \xE2\x80\x9C%s\xE2\x80\x9D in the list of AirPlay speakers.", st.name);
	} else if (k == AP_PLAYING) {
		w = "Playing";
		snprintf(t, sizeof(t), "The other device shows it as \xE2\x80\x9C%s\xE2\x80\x9D.", st.name);
	} else if (k == AP_FAULT || gAirBad) {
		w = "Not working";
		snprintf(t, sizeof(t), "It didn\xE2\x80\x99t start, or it stopped by itself. %s The log says why.", on ? "Turn it off and on again." : "Turn it on again.");
	}
	if (st.fallback && (k == AP_WAITING || k == AP_PLAYING))
		snprintf(t + strlen(t), sizeof(t) - strlen(t), " The chosen output isn\xE2\x80\x99t connected, so it plays through the system\xE2\x80\x99s output.");
	mLong(gAir[m].on, "setState:", on);
	setStr(gAir[m].st, "setStringValue:", w);
	setStr(gAir[m].sub, "setStringValue:", t);
	mBool(gAir[m].log, "setEnabled:", apLog(log, sizeof(log)) && access(log, 0) == 0);
}
static void airBg(id self, SEL _cmd, id arg) {       /* the worker: turns it on (again) or off, as this user */
	id pool = m0(m0(C("NSAutoreleasePool"), "alloc"), "init");
	gAirBad = (gAirOn ? ap_start(gAirExe, &gAirSet) : ap_stop()) != 0;
	((void (*)(id, SEL, SEL, id, BOOL))objc_msgSend)(gSelf, S("performSelectorOnMainThread:withObject:waitUntilDone:"), S("airIn:"), (id)0, 0);
	m0(pool, "release");
}
static void airGo(int on) {
	if (gAirBusy) {                                  /* once more when this one is through */
		gAirAgain = on ? 2 : 1;
		return;
	}
	mon_pref_get_str("AirPlayName", gAirSet.name, sizeof(gAirSet.name));
	mon_pref_get_str("AirPlayOutput", gAirSet.uid, sizeof(gAirSet.uid));
	gAirSet.buffer = mon_pref_get_int("AirPlayBuffer", AP_FAST, AP_STABLE, AP_BALANCED);
	gAirBusy = 1;
	gAirOn = on;
	gAirT0 = 0;
	((void (*)(id, SEL, SEL, id, id))objc_msgSend)(C("NSThread"), S("detachNewThreadSelector:toTarget:withObject:"), S("airBg:"), gSelf, (id)0);
	for (int m = 0; m < 3; m++)
		airShow(m);
}
static void airIn(id self, SEL _cmd, id arg) {
	int again = gAirAgain;
	gAirBusy = gAirAgain = 0;
	if (again)
		airGo(again == 2);
	else if (gAirBad)
		done(gAirOn ? "AirPlay couldn\xE2\x80\x99t be turned on." : "AirPlay couldn\xE2\x80\x99t be turned off.");
	for (int m = 0; m < 3; m++)
		airShow(m);
}
static void airOnOff(id self, SEL _cmd, id sender) { airGo(mGetLong(sender, "state") == 1); }
static void airAgain(void) {                         /* a setting changed: takes effect at once when it is on */
	if (gAirBusy ? gAirOn : ap_is_on())
		airGo(1);
}
static void airName(id self, SEL _cmd, id sender) {
	char t[256], was[256], *s = t;
	CFStringRef v = (CFStringRef)m0(sender, "stringValue");
	if (!v || !CFStringGetCString(v, t, sizeof(t), kCFStringEncodingUTF8))
		return;
	while (*s == ' ')
		s++;
	for (size_t n = strlen(s); n && s[n - 1] == ' '; )
		s[--n] = 0;
	mon_pref_get_str("AirPlayName", was, sizeof(was));
	if (!strcmp(s, was))
		return;
	mon_pref_set_str("AirPlayName", s);
	airAgain();
}
static void airOut(id self, SEL _cmd, id sender) {
	if (!gAir[gMode].page)
		return;
	long i = mGetLong(gAir[gMode].out, "indexOfSelectedItem") - 1;
	if (i >= gAirDev.ndev)                           /* the one that is not connected: it stays as it is */
		return;
	mon_pref_set_str("AirPlayOutput", i < 0 ? 0 : gAirUid[i]);
	mon_pref_set_str("AirPlayOutputName", i < 0 ? 0 : gAirDev.devName[i]);
	airAgain();
}
static void airBuf(id self, SEL _cmd, id sender) {
	if (!gAir[gMode].page)
		return;
	mon_pref_set_int("AirPlayBuffer", (int)mGetLong(gAir[gMode].buf, "indexOfSelectedItem"));
	airAgain();
}
static void airLog(id self, SEL _cmd, id sender) {
	char p[1024];
	if (!apLog(p, sizeof(p)) || access(p, 0) != 0 || !efiOpen(p))
		done("There is no log yet.");
}
static void airCredits(id self, SEL _cmd, id sender) {
	char p[1100], *e;
	snprintf(p, sizeof(p), "%s", gAirExe);
	if ((e = strstr(p, "/MacOS/")))
		snprintf(e, sizeof(p) - (size_t)(e - p), "/Resources/Credits.txt");
	if (!e || !efiOpen(p))
		done("The credits couldn\xE2\x80\x99t be opened.");
}
static id airPageBuild(id tab) {
	static const char *none[1] = {"System Output"};
	static const char *buf[4] = {"Fast", "Balanced", "Quality", "Stable"};
	int m = (int)(gU - gUIs);
	char t[256];
	id v = flipView(R(0, 34, CONT_W, CONT_H - 34)), f;
	CGFloat y = section(v, COL_L, 6, "AirPlay", PI_SPEAKER);
	gAir[m].on = keep(check(v, R(COL_L - 2, y, COL_W, 18), "Play sound from other devices", "airOnOff:", 0));
	setStr(gAir[m].on, "setToolTip:", "Lets an iPhone, iPad or Mac on your network play its sound here.");
	y += 28;
	f = label(v, R(COL_L - 2, y + 4, 104, 17), rowName("Name"), 12.0, 0, uiRowLabelColor(), 0);
	id tf = mRect(m0(C("NSTextField"), "alloc"), "initWithFrame:", R(COL_L + 104, y + 1, COL_W - 102, 22));
	m1(tf, "setFont:", uiFont(UI_SMALL));
	mLong(m0(tf, "cell"), "setControlSize:", 1);
	mBool(tf, "setEditable:", 1);
	mBool(tf, "setSelectable:", 1);
	m1(tf, "setTarget:", gSelf);
	mSel(tf, "setAction:", S("airName:"));
	setStr(tf, "setToolTip:", "The name other devices see. Press Return to use it; empty is the laptop\xE2\x80\x99s own name.");
	setStr(m0(tf, "cell"), "setPlaceholderString:", "The laptop\xE2\x80\x99s name");
	mon_pref_get_str("AirPlayName", t, sizeof(t));
	setStr(tf, "setStringValue:", t);
	m1(v, "addSubview:", tf);
	gAir[m].name = keep(tf);
	m0(tf, "release");
	y += 28;
	gAir[m].out = keep(popupRow(v, COL_L, y, "Output", none, 1, "airOut:", 0));
	setStr(gAir[m].out, "setToolTip:", "Where the sound plays.");
	y += 28;
	gAir[m].buf = keep(popupRow(v, COL_L, y, "Buffer", buf, 4, "airBuf:", 0));
	setStr(gAir[m].buf, "setToolTip:", "Fast follows video best. Stable has the fewest gaps on slow Wi-Fi.");
	mLong(gAir[m].buf, "selectItemAtIndex:", mon_pref_get_int("AirPlayBuffer", AP_FAST, AP_STABLE, AP_BALANCED));
	y += 28;
	endCard(v, y);
	y = section(v, COL_R, 6, "Status", MON_ICON_RADIO);
	gAir[m].st = keep(label(v, R(COL_R - 2, y, COL_W, 17), "Off", 12.0, 1, uiTextColor(), 0));
	mRect(gAir[m].st, "setFrame:", R(COL_R - 2, y, COL_W, 17));   /* the words change: the whole width */
	y += 19;
	gAir[m].sub = keep(wrapped(v, R(COL_R - 2, y, COL_W + 4, 54), ""));
	y += 58;
	wrapped(v, R(COL_R - 2, y, COL_W + 4, 28), AP_WARNING);
	y += 32;
	gAir[m].log = keep(button(v, R(COL_R - 8, y, 96, 26), "Show Log", "airLog:", 0));
	setStr(gAir[m].log, "setToolTip:", "Opens what AirPlay wrote down since it was last turned on.");
	f = button(v, R(COL_R + COL_W - 88, y, 96, 26), "Credits", "airCredits:", 0);
	setStr(f, "setToolTip:", "Shows whose work AirPlay here is built on, and the licences.");
	y += 30;
	endCard(v, y);
	m1(tab, "addSubview:", v);
	gAir[m].page = keep(v);
	m0(v, "release");
	return v;
}
static void airSeen(int m) {                         /* the page comes up */
	if (!gAir[m].page)
		return;
	airOutFill(m);
	airShow(m);
}
static void airRefresh(void) {                       /* every 2 s, and only while the page is on screen */
	int m = gMode < 0 || gMode > 2 ? 0 : gMode;
	id p = gAir[m].page;
	if (p && m0(p, "window") && !((BOOL (*)(id, SEL))objc_msgSend)(p, S("isHidden")))   /* sel-ok: a view (NSView isHidden 10.3) */
		airShow(m);
}
static void airHide(int m, int hide) {
	if (gAir[m].page)
		mBool(gAir[m].page, "setHidden:", hide);
}
static int airHas(int m) { return gAir[m].page != 0; }
static void airRegister(Class c) {
	static const struct { const char *sel; IMP imp; } m[] = {{"airOnOff:", (IMP)airOnOff}, {"airBg:", (IMP)airBg}, {"airIn:", (IMP)airIn},
		{"airName:", (IMP)airName}, {"airOut:", (IMP)airOut}, {"airBuf:", (IMP)airBuf}, {"airLog:", (IMP)airLog}, {"airCredits:", (IMP)airCredits}};
	for (size_t i = 0; i < sizeof(m) / sizeof(m[0]); i++)
		addMethod(c, S(m[i].sel), m[i].imp, "v@:@");
}
#else   /* the Apple silicon pane */
static int airWanted(void) { return 0; }
static id airPageBuild(id tab) { return 0; }
static void airSeen(int m) {}
static void airRefresh(void) {}
static void airHide(int m, int hide) {}
static int airHas(int m) { return 0; }
static void airRegister(Class c) {}
#endif
