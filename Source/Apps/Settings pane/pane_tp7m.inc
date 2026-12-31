/* pane_tp7m.inc (ui-round 7m, 17 Dec 2026). Owner 17 Dec: "have the trackpad/all other devices redesign logic follow the
   design principles of the OS they'd be running on so trackpad section on snow leopard looks alot like on in snow
   leopard"; mockups approved 17 Dec 5:12 AM. Input > Trackpad shows macOS's own trackpad settings laid out as the
   running macOS's Trackpad pane (build/ui-catalog/NATIVE-PANES.md):
     10.4-10.5  Keyboard & Mouse > Trackpad: speed sliders, Trackpad Gestures, Trackpad Options
     10.6       one page: One / Two / Three / Four Fingers groups of check boxes, speed sliders at the right
     10.7-12    Point & Click / Scroll & Zoom / More Gestures pages, a check box per gesture with its pop-up
     13-26      the same pages as System Settings lists (name left, switch or pop-up right)
   c24 (the owner, 30 Dec): one page, not a tab for each; the driver's own settings are in its Options... sheet. Only rows a PS/2 pad can do are shown (no Force
   Click, click firmness or Quiet Click). The keys are the ones macOS's pane writes, and go to the driver as well (c14). Included after pane_dev7m.inc. */
#define kTp7Dbl 13                                 /* kCFNumberDoubleType */
static double tp7Get(const char *dom, const char *key, double def) {
	CFStringRef d = CFStringCreateWithCString(0, dom, kCFStringEncodingUTF8), k = CFStringCreateWithCString(0, key, kCFStringEncodingUTF8);
	CFTypeRef p = d && k ? CFPreferencesCopyAppValue(k, d) : 0;
	double v = def;
	if (p && CFGetTypeID(p) == CFBooleanGetTypeID())
		v = CFBooleanGetValue((CFBooleanRef)p) ? 1 : 0;
	else if (p && CFGetTypeID(p) == CFNumberGetTypeID())
		CFNumberGetValue((CFNumberRef)p, kTp7Dbl, &v);
	if (p) CFRelease(p);
	if (d) CFRelease(d);
	if (k) CFRelease(k);
	return v;
}
/* c14: writing the preference alone changes nothing until the next login. IOHIDSystem takes the same key and hands it to every
   keyboard and pad driver; our pad driver (1.9.2, 10.6-10.11) takes it directly as well. gTp7Live: a driver took it. */
#define TP7_PAD "ApplePS2SynapticsTouchPad"
static int gTp7Live, gTp7Miss;                    /* gTp7Miss: 10.12 and later, a key macOS did not take (inp_live.inc) */
#include "inp_live.inc"
static int tp7Ours(void) { long long v = 0; return !mon_drv_get(TP7_PAD, "MaxDragTime", &v); }   /* the newer VoodooPS2 pad has the same class, not this key */
static void tp7Push(const char *key, char kind, double v) {
	int pad = !strncmp(key, "Trackpad", 8) || !strcmp(key, "Clicking") || !strcmp(key, "Dragging") || !strcmp(key, "DragLock") ||
		!strcmp(key, "USBMouseStopsTrackpad") || strstr(key, "NoAction");
	const char *k = !strcmp(key, "com.apple.trackpad.scaling") ? "HIDTrackpadAcceleration" :
		!strcmp(key, "com.apple.trackpad.scrolling") ? "HIDTrackpadScrollAcceleration" :   /* c24 */
		!strcmp(key, "com.apple.mouse.doubleClickThreshold") ? "HIDClickTime" :
		!strcmp(key, "KeyRepeat") ? "HIDKeyRepeat" : !strcmp(key, "InitialKeyRepeat") ? "HIDInitialKeyRepeat" :
		!strcmp(key, "com.apple.keyboard.fnState") ? "HIDFKeyMode" : pad ? key : 0;
	if (!k)
		return;
	if (!strncmp(k, "HIDTrackpad", 11)) v = v * 65536 + 0.5;
	else if (!strcmp(k, "HIDClickTime")) v = v * 1e9;
	else if (!strcmp(k, "HIDKeyRepeat") || !strcmp(k, "HIDInitialKeyRepeat")) v = v * 15e6;   /* steps of 15 ms, in ns */
	else if (kind == 'b') v = v != 0;
	int n = !strcmp(k, "HIDClickTime") || strstr(k, "Repeat") ? 'l' : 'n';
	int hid = mon_drv_set("IOHIDSystem", k, n, (long long)v, 0, 0);
	if (pad ? tp7Ours() && !mon_drv_set(TP7_PAD, k, n, (long long)v, 0, 0) : hid == 0)
		gTp7Live = 1;
}
static void tp7Set(const char *dom, const char *key, char kind, double v) {   /* kind b bool, i int, f double */
	const char *doms[2] = {dom, !strcmp(dom, "com.apple.AppleMultitouchTrackpad") ? "com.apple.driver.AppleBluetoothMultitouch.trackpad" : 0};
	int inp = paneDarwin() >= 16 && strcmp(dom, "com.apple.dock");   /* before that our own pad driver takes them (tp7Push) */
	if (inp)
		inpBackEnd(key, v);
	for (int j = 0; j < 2 && doms[j]; j++) {
		CFStringRef d = CFStringCreateWithCString(0, doms[j], kCFStringEncodingUTF8), k = CFStringCreateWithCString(0, key, kCFStringEncodingUTF8);
		int x = (int)v;
		CFTypeRef val = kind == 'b' ? CFRetain(v != 0 ? kCFBooleanTrue : kCFBooleanFalse)
			: kind == 'f' ? (CFTypeRef)CFNumberCreate(0, kTp7Dbl, &v) : (CFTypeRef)CFNumberCreate(0, kCFNumberSInt32Type, &x);
		if (d && k && val) {
			CFPreferencesSetAppValue(k, val, d);
			CFPreferencesAppSynchronize(d);
		}
		if (val) CFRelease(val);
		if (d) CFRelease(d);
		if (k) CFRelease(k);
	}
	tp7Push(key, kind, v);
	if (inp) {
		if (inpLive(key, kind, v)) gTp7Live = 1;
		else gTp7Miss = 1;
	}
}
#define TPD "com.apple.AppleMultitouchTrackpad"
#define TPG ".GlobalDomain"
#define TPK "com.apple.dock"
enum { TP_SPEED, TP_LOOKUP, TP_SECOND, TP_TAP, TP_NATURAL, TP_PINCH, TP_SMART, TP_ROTATE, TP_PAGES, TP_APPS,
	TP_NC, TP_MC, TP_EXPOSE, TP_LAUNCH, TP_DESKTOP,
	/* 10.4-10.6 rows */
	TP_DRAG, TP_DRAGLOCK, TP_CORNER, TP_SCROLL, TP_HSCROLL, TP_2TAP, TP_3SWIPE, TP_4VERT, TP_4HORIZ, TP_MOUSESTOP, TP_DBL, TP_SCRSPEED, TP_PALM, TP_N };
typedef struct { int page; char ui; const char *name, *sub; const char *items[4]; int n; } Tp7Row;   /* ui s switch, p pop-up, l slider */
static const Tp7Row kTp7[TP_N] = {
	{0, 'l', "Tracking speed", 0, {0}, 0},
	{0, 'p', "Look up & data detectors", 0, {"Off", "Tap with Three Fingers"}, 2},
	{0, 'p', "Secondary click", 0, {"Off", "Click or Tap with Two Fingers", "Click in Bottom Right Corner", "Click in Bottom Left Corner"}, 4},
	{0, 's', "Tap to click", "Tap with one finger", {0}, 0},
	{1, 's', "Natural scrolling", "Content tracks finger movement", {0}, 0},
	{1, 's', "Zoom in or out", "Pinch with two fingers", {0}, 0},
	{1, 's', "Smart zoom", "Double-tap with two fingers", {0}, 0},
	{1, 's', "Rotate", "Rotate with two fingers", {0}, 0},
	{2, 'p', "Swipe between pages", 0, {"Off", "Scroll Left or Right with Two Fingers", "Swipe with Three Fingers"}, 3},
	{2, 'p', "Swipe between full-screen apps", 0, {"Off", "Swipe Left or Right with Three Fingers", "Swipe Left or Right with Four Fingers"}, 3},
	{2, 's', "Notification Centre", "Swipe left from the right edge with two fingers", {0}, 0},
	{2, 'p', "Mission Control", 0, {"Off", "Swipe Up with Three Fingers", "Swipe Up with Four Fingers"}, 3},
	{2, 's', "App Expos\xC3\xA9", "Swipe down with the Mission Control fingers", {0}, 0},
	{2, 's', "Launchpad", "Pinch with thumb and three fingers", {0}, 0},
	{2, 's', "Show Desktop", "Spread with thumb and three fingers", {0}, 0},
	{9, 's', "Dragging", 0, {0}, 0},
	{9, 's', "Drag Lock", 0, {0}, 0},
	{9, 's', "Secondary Click (bottom right corner)", 0, {0}, 0},
	{9, 's', "Scroll", 0, {0}, 0},
	{9, 's', "Allow horizontal scrolling", 0, {0}, 0},
	{9, 's', "Secondary Tap", 0, {0}, 0},
	{9, 's', "Swipe to Navigate", 0, {0}, 0},
	{9, 's', "Swipe up or down for Expos\xC3\xA9", 0, {0}, 0},
	{9, 's', "Swipe left or right to switch applications", 0, {0}, 0},
	{9, 's', "Ignore trackpad when mouse is present", 0, {0}, 0},
	{9, 'l', "Double-Click Speed", 0, {0}, 0},
	{9, 'l', "Scrolling Speed", 0, {0}, 0},   /* c24 */
	{9, 's', "Ignore accidental trackpad input", 0, {0}, 0},
};
static const char *const kTp7Tip[TP_N] = {        /* r1: the tooltips, in kTp7 order */
	"How fast the pointer moves when you slide a finger on the trackpad.",
	"Tap a word with three fingers to look it up.",
	"How to right-click: with two fingers, or in a bottom corner of the trackpad.",
	"A light tap counts as a click, so you needn\xE2\x80\x99t press the button.",
	"On: the page follows your fingers. Off: it moves the other way, like a scroll bar.",
	"Makes a photo, map or web page bigger or smaller.",
	"Zooms in on the text or picture under the pointer, and out again.",
	"Turns a photo or other item round.",
	"Swipe to go back or forward a page, as in a web browser.",
	"Swipe sideways to move between full-screen apps and desktops.",
	"Shows your notifications when you swipe in from the trackpad\xE2\x80\x99s right edge.",
	"Swipe up to see every open window at once.",
	"Shows all the windows of the app in front.",
	"Shows all your apps, ready to open.",
	"Moves the windows aside so you can see the desktop.",
	"Tap twice and keep the finger down to drag, without pressing the button.",
	"A drag carries on after you lift the finger, until you tap again.",
	"A click in the bottom right corner counts as a right-click.",
	"Slide two fingers on the trackpad to scroll.",
	"Two fingers can scroll sideways as well as up and down.",
	"A tap with two fingers counts as a right-click.",
	"Swipe three fingers left or right to go back or forward.",
	"Swipe four fingers up to show the desktop, or down to show all windows.",
	"Swipe four fingers sideways to pick another open app.",
	"Turns the trackpad off while a mouse is connected.",
	"How quickly two clicks must follow each other to count as a double-click.",
	"How fast a page moves when you scroll with two fingers.",
	"Ignores a palm resting on the trackpad, also while you type.",
};
static int tp7Era(void) {                          /* 0 10.4-10.5, 1 10.6, 2 10.7-12, 3 13-26 */
	int d = paneDarwin();
	return d < 10 ? 0 : d == 10 ? 1 : d < 22 ? 2 : 3;
}
static id gTp7[3][TP_N], gTp7b[3][TP_N];           /* gTp7b: the pop-up beside a check box (10.7-12 look) */
static int tp7Value(int i) {                       /* the row's value as macOS's pane shows it */
	switch (i) {
	case TP_SPEED: return (int)(tp7Get(TPG, "com.apple.trackpad.scaling", 1.0) * 100 + 0.5);
	case TP_DBL: return (int)(tp7Get(TPG, "com.apple.mouse.doubleClickThreshold", 0.5) * 100 + 0.5);
	case TP_SCRSPEED: return (int)(tp7Get(TPG, "com.apple.trackpad.scrolling", 0.3125) * 100 + 0.5);
	case TP_PALM: return tp7Get(TPD, "PalmNoAction When Typing", 1) != 0;
	case TP_LOOKUP: return tp7Get(TPD, "TrackpadThreeFingerTapGesture", 0) == 2;
	case TP_SECOND:
		if (tp7Get(TPD, "TrackpadRightClick", 1)) return 1;
		return (int)tp7Get(TPD, "TrackpadCornerSecondaryClick", 0) == 2 ? 2 : (int)tp7Get(TPD, "TrackpadCornerSecondaryClick", 0) == 1 ? 3 : 0;
	case TP_TAP: return tp7Get(TPD, "Clicking", 0) != 0;
	case TP_NATURAL: return tp7Get(TPG, "com.apple.swipescrolldirection", 1) != 0;
	case TP_PINCH: return tp7Get(TPD, "TrackpadPinch", 1) != 0;
	case TP_SMART: return tp7Get(TPD, "TrackpadTwoFingerDoubleTapGesture", 1) != 0;
	case TP_ROTATE: return tp7Get(TPD, "TrackpadRotate", 1) != 0;
	case TP_PAGES: return tp7Get(TPD, "TrackpadThreeFingerHorizSwipeGesture", 2) == 1 ? 2 : tp7Get(TPG, "AppleEnableSwipeNavigateWithScrolls", 1) ? 1 : 0;
	case TP_APPS: return tp7Get(TPD, "TrackpadThreeFingerHorizSwipeGesture", 2) == 2 ? 1 : tp7Get(TPD, "TrackpadFourFingerHorizSwipeGesture", 2) == 2 ? 2 : 0;
	case TP_NC: return tp7Get(TPD, "TrackpadTwoFingerFromRightEdgeSwipeGesture", 3) != 0;
	case TP_MC: return !tp7Get(TPK, "showMissionControlGestureEnabled", 1) ? 0 : tp7Get(TPD, "TrackpadThreeFingerVertSwipeGesture", 2) == 2 ? 1 : 2;
	case TP_EXPOSE: return tp7Get(TPK, "showAppExposeGestureEnabled", 0) != 0;
	case TP_LAUNCH: return tp7Get(TPK, "showLaunchpadGestureEnabled", 1) != 0;
	case TP_DESKTOP: return tp7Get(TPK, "showDesktopGestureEnabled", 1) != 0;
	case TP_DRAG: return tp7Get(TPD, "Dragging", 0) != 0;
	case TP_DRAGLOCK: return tp7Get(TPD, "DragLock", 0) != 0;
	case TP_CORNER: return (int)tp7Get(TPD, "TrackpadCornerSecondaryClick", 0) == 2;
	case TP_SCROLL: return tp7Get(TPD, "TrackpadScroll", 1) != 0;
	case TP_HSCROLL: return tp7Get(TPD, "TrackpadHorizScroll", 1) != 0;
	case TP_2TAP: return tp7Get(TPD, "TrackpadRightClick", 1) != 0;
	case TP_3SWIPE: return tp7Get(TPD, "TrackpadThreeFingerSwipeGesture", 1) != 0;
	case TP_4VERT: return tp7Get(TPD, "TrackpadFourFingerVertSwipeGesture", 2) != 0;
	case TP_4HORIZ: return tp7Get(TPD, "TrackpadFourFingerHorizSwipeGesture", 2) != 0;
	case TP_MOUSESTOP: return tp7Get(TPD, "USBMouseStopsTrackpad", 0) != 0;
	}
	return 0;
}
static void tp7Put(int i, int v) {
	switch (i) {
	case TP_SPEED: tp7Set(TPG, "com.apple.trackpad.scaling", 'f', v / 100.0); break;
	case TP_DBL: tp7Set(TPG, "com.apple.mouse.doubleClickThreshold", 'f', v / 100.0); break;
	case TP_SCRSPEED: tp7Set(TPG, "com.apple.trackpad.scrolling", 'f', v / 100.0); break;
	case TP_PALM:
		tp7Set(TPD, "PalmNoAction When Typing", 'b', v);
		tp7Set(TPD, "PalmNoAction Permanent", 'b', v);
		tp7Set(TPD, "OutsidezoneNoAction When Typing", 'b', v);
		break;
	case TP_LOOKUP: tp7Set(TPD, "TrackpadThreeFingerTapGesture", 'i', v ? 2 : 0); break;
	case TP_SECOND:
		tp7Set(TPD, "TrackpadRightClick", 'b', v == 1);
		tp7Set(TPD, "TrackpadCornerSecondaryClick", 'i', v == 2 ? 2 : v == 3 ? 1 : 0);
		break;
	case TP_TAP:
		tp7Set(TPD, "Clicking", 'b', v);
		tp7Set(TPG, "com.apple.mouse.tapBehavior", 'i', v ? 1 : 0);   /* the login window and every user read this one */
		break;
	case TP_NATURAL: tp7Set(TPG, "com.apple.swipescrolldirection", 'b', v); break;
	case TP_PINCH: tp7Set(TPD, "TrackpadPinch", 'b', v); break;
	case TP_SMART: tp7Set(TPD, "TrackpadTwoFingerDoubleTapGesture", 'b', v); break;
	case TP_ROTATE: tp7Set(TPD, "TrackpadRotate", 'b', v); break;
	case TP_PAGES:
		tp7Set(TPG, "AppleEnableSwipeNavigateWithScrolls", 'b', v == 1);
		if (v == 2) {                              /* three fingers for pages: full-screen apps move to four */
			tp7Set(TPD, "TrackpadThreeFingerHorizSwipeGesture", 'i', 1);
			tp7Set(TPD, "TrackpadFourFingerHorizSwipeGesture", 'i', 2);
		} else if (tp7Get(TPD, "TrackpadThreeFingerHorizSwipeGesture", 2) == 1)
			tp7Set(TPD, "TrackpadThreeFingerHorizSwipeGesture", 'i', 0);
		break;
	case TP_APPS:
		tp7Set(TPD, "TrackpadThreeFingerHorizSwipeGesture", 'i', v == 1 ? 2 : tp7Get(TPD, "TrackpadThreeFingerHorizSwipeGesture", 2) == 1 ? 1 : 0);
		tp7Set(TPD, "TrackpadFourFingerHorizSwipeGesture", 'i', v == 2 ? 2 : 0);
		break;
	case TP_NC: tp7Set(TPD, "TrackpadTwoFingerFromRightEdgeSwipeGesture", 'i', v ? 3 : 0); break;
	case TP_MC:
		tp7Set(TPK, "showMissionControlGestureEnabled", 'b', v != 0);
		tp7Set(TPD, "TrackpadThreeFingerVertSwipeGesture", 'i', v == 1 ? 2 : 0);
		tp7Set(TPD, "TrackpadFourFingerVertSwipeGesture", 'i', v == 2 ? 2 : 0);
		break;
	case TP_EXPOSE: tp7Set(TPK, "showAppExposeGestureEnabled", 'b', v); break;
	case TP_LAUNCH: tp7Set(TPK, "showLaunchpadGestureEnabled", 'b', v); tp7Set(TPD, "TrackpadFourFingerPinchGesture", 'i', v ? 2 : 0); break;
	case TP_DESKTOP: tp7Set(TPK, "showDesktopGestureEnabled", 'b', v); tp7Set(TPD, "TrackpadFiveFingerPinchGesture", 'i', v ? 2 : 0); break;
	case TP_DRAG: tp7Set(TPD, "Dragging", 'b', v); break;
	case TP_DRAGLOCK: tp7Set(TPD, "DragLock", 'b', v); break;
	case TP_CORNER: tp7Set(TPD, "TrackpadCornerSecondaryClick", 'i', v ? 2 : 0); break;
	case TP_SCROLL: tp7Set(TPD, "TrackpadScroll", 'b', v); break;
	case TP_HSCROLL: tp7Set(TPD, "TrackpadHorizScroll", 'b', v); break;
	case TP_2TAP: tp7Set(TPD, "TrackpadRightClick", 'b', v); break;
	case TP_3SWIPE: tp7Set(TPD, "TrackpadThreeFingerSwipeGesture", 'b', v);
		tp7Push("TrackpadThreeFingerHorizSwipeGesture", 'i', v ? 1 : 0); break;   /* our pad driver's name for it */
	case TP_4VERT: tp7Set(TPD, "TrackpadFourFingerVertSwipeGesture", 'i', v ? 2 : 0); break;
	case TP_4HORIZ: tp7Set(TPD, "TrackpadFourFingerHorizSwipeGesture", 'i', v ? 2 : 0); break;
	case TP_MOUSESTOP: tp7Set(TPD, "USBMouseStopsTrackpad", 'i', v ? 1 : 0); break;
	}
}
/* c14: our pad driver has nothing these four could switch: its swipe down is Mission Control's, and it counts three fingers at most */
static int tp7Cant(int i) { return (i == TP_SMART || i == TP_EXPOSE || i == TP_LAUNCH || i == TP_DESKTOP) && tp7Ours(); }
/* c24: does macOS itself see a multi-touch trackpad? It does with VoodooInput and on a real Mac; the Acers' own pad driver is a plain
   PS/2 pad, for which macOS's Trackpad settings show the older page. */
static int gTp7Multi = -1;
static int tp7Multi(void) {
	io_object_t it = 0, e = 0;
	if (gPreview)
		return paneDarwin() >= 16;
	if (gTp7Multi < 0) {
		if (!IOServiceGetMatchingServices(0, (CFDictionaryRef)IOServiceMatching("AppleMultitouchDevice"), &it) && it) {
			if ((e = IOIteratorNext(it)))
				IOObjectRelease(e);
			IOObjectRelease(it);
		}
		gTp7Multi = e != 0;
	}
	return gTp7Multi;
}
static void tp7Dep(int m, int i, int on) {         /* c24: a row that needs the one above it */
	if (gTp7[m][i])
		mBool(gTp7[m][i], "setEnabled:", on && !gPreview); /* sel-ok: a check box or switch from check() / tp7Box(): NSControl setEnabled: is 10.0 */
}
static void tp7Sync(void) {
	for (int m = 0; m < 3; m++)
		for (int i = 0; i < TP_N; i++) {
			id c = gTp7[m][i];
			if (!c)
				continue;
			char tip[240];
			snprintf(tip, sizeof(tip), kTp7[i].sub ? "%s. %s" : "%s%s", kTp7[i].sub ? kTp7[i].sub : "", kTp7Tip[i]);   /* c24: how, then what */
			setStr(c, "setToolTip:", tip);
			if (gTp7b[m][i])
				setStr(gTp7b[m][i], "setToolTip:", tip);
			int v = tp7Value(i);
			if (kTp7[i].ui == 's' || (kTp7[i].n == 2 && !gTp7b[m][i]))   /* c24: off or one way = a switch */
				mLong(c, "setState:", v != 0); /* sel-ok: a check box or switch from check(), a pop-up or a slider: NSControl setState:/setEnabled: are 10.0 */
			else if (kTp7[i].ui == 'l')
				mDouble(c, "setDoubleValue:", (double)v);
			else if (gTp7b[m][i]) {                /* check box + pop-up of the other choices */
				mLong(c, "setState:", v != 0); /* sel-ok: a check box or switch from check(), a pop-up or a slider: NSControl setState:/setEnabled: are 10.0 */
				mLong(gTp7b[m][i], "selectItemAtIndex:", v > 0 && v < kTp7[i].n ? v - 1 : 0);   /* sel-ok: pop-up */
				mBool(gTp7b[m][i], "setEnabled:", v != 0 && !gPreview);
			} else
				mLong(c, "selectItemAtIndex:", v >= 0 && v < kTp7[i].n ? v : 0);   /* sel-ok: pop-up */
			if (gPreview)
				mBool(c, "setEnabled:", 0); /* sel-ok: a check box or switch from check(), a pop-up or a slider: NSControl setState:/setEnabled: are 10.0 */
		}
	for (int m = 0; m < 3; m++) {
		tp7Dep(m, TP_HSCROLL, tp7Value(TP_SCROLL));
		tp7Dep(m, TP_DRAG, tp7Value(TP_TAP));
		tp7Dep(m, TP_DRAGLOCK, tp7Value(TP_TAP) && tp7Value(TP_DRAG));
	}
}
static void tp7Row(id self, SEL _cmd, id sender) {
	if (!sender || !responds(sender, "tag"))
		return;
	long i = mGetLong(sender, "tag");
	int pop2 = i >= 100;                           /* the pop-up beside a check box */
	if (pop2) i -= 100;
	if (i < 0 || i >= TP_N || gPreview)
		return;
	int m = (int)(gU - gUIs);
	int v;
	if (pop2)
		v = responds(sender, "indexOfSelectedItem") ? (int)mGetLong(sender, "indexOfSelectedItem") + 1 : 1;
	else if (kTp7[i].ui == 'p' && gTp7b[m][i])
		v = responds(sender, "state") && mGetLong(sender, "state") ? (int)mGetLong(gTp7b[m][i], "indexOfSelectedItem") + 1 : 0;
	else if (kTp7[i].ui == 's' || kTp7[i].n == 2)
		v = responds(sender, "state") && mGetLong(sender, "state") != 0;
	else if (kTp7[i].ui == 'l')
		v = (int)(((double (*)(id, SEL))objc_msgSend)(sender, S("doubleValue")) + 0.5);
	else
		v = responds(sender, "indexOfSelectedItem") ? (int)mGetLong(sender, "indexOfSelectedItem") : 0;
	gTp7Live = gTp7Miss = 0;
	tp7Put((int)i, v);
	if (i == TP_TAP)   /* this computer's own value too: macOS reads it before the one tp7Put writes */
		system(v ? "/usr/bin/defaults -currentHost write -g com.apple.mouse.tapBehavior -int 1 >/dev/null 2>&1" :
			"/usr/bin/defaults -currentHost write -g com.apple.mouse.tapBehavior -int 0 >/dev/null 2>&1");
	tp7Sync();
	note(gTp7Live && !gTp7Miss && i != TP_PAGES ? "Saved. It takes effect now." :
		i == TP_MC || i == TP_EXPOSE || i == TP_LAUNCH || i == TP_DESKTOP ? "Saved. It takes effect after you log out and back in."
		: "Saved. macOS uses it from the next login.");
}
static id tp7Box(id v, NSRect r, const char *title, long tag) {   /* a real check box on every OS (the 10.4-12 panes had them) */
	id b = mRect(m0(C("NSButton"), "alloc"), "initWithFrame:", r);
	mLong(b, "setButtonType:", 3);                 /* NSSwitchButton */
	setStr(b, "setTitle:", title);
	m1(b, "setFont:", uiFont(UI_SMALL));
	m1(b, "setTarget:", gSelf);
	mSel(b, "setAction:", S("tp7Row:"));
	mLong(b, "setTag:", tag);
	m1(v, "addSubview:", b);
	m0(b, "release");
	return keep(b);
}
static id tp7Slider(id v, CGFloat x, CGFloat y, CGFloat w, const char *name, int i, double lo, double hi, int ticks) {
	label(v, R(x - 2, y, w, 17), name, 12.0, 0, uiTextColor(), 0);
	id sl = keep(mRect(m0(C("NSSlider"), "alloc"), "initWithFrame:", R(x, y + 18, w, 24)));
	mDouble(sl, "setMinValue:", lo);
	mDouble(sl, "setMaxValue:", hi);
	if (ticks) mLong(sl, "setNumberOfTickMarks:", ticks);
	m1(sl, "setTarget:", gSelf);
	mSel(sl, "setAction:", S("tp7Row:"));
	mLong(sl, "setTag:", i);
	m1(v, "addSubview:", sl);
	m0(sl, "release");
	label(v, R(x, y + 44, 60, 14), i == TP_DBL ? "Fast" : "Slow", 10.0, 0, uiSecondaryColor(), 0);
	label(v, R(x + w - 60, y + 44, 60, 14), i == TP_DBL ? "Slow" : "Fast", 10.0, 0, uiSecondaryColor(), 1);
	return sl;
}
static void tp7Btns(id v, CGFloat y) {          /* c24: at the foot of the right column */
	setStr(button(v, R(COL_R - 6, y, 186, 26), paneDarwin() >= 22 ? "Trackpad Settings\xE2\x80\xA6" : "Trackpad Preferences\xE2\x80\xA6",
		"inOpenTrackpad:", 0), "setToolTip:", "Opens the system\xE2\x80\x99s own Trackpad settings.");
	setStr(button(v, R(COL_R + COL_W + 6 - 96, y, 96, 26), "Options\xE2\x80\xA6", "inTpAdv:", 0), "setToolTip:",
		"This trackpad\xE2\x80\x99s extras: touch, palms, buttons and scrolling, with a place to try them.");
}
static id tp7Pop(id v, CGFloat x, CGFloat y, const char *name, const char *const *it, int n, int i) {   /* a row: name left, pop-up right */
	label(v, R(x - 2, y + 5, COL_W - 118, 16), name, 11.0, 0, uiTextColor(), 0);
	return keep(popup(v, R(x + COL_W + 2 - 118, y, 118, 24), (const char **)it, n, "tp7Row:", i));
}
static const char *const kTpSec[4] = {"Off", "Two Fingers", "Bottom Right Corner", "Bottom Left Corner"};
/* the older Trackpad page (Keyboard & Mouse > Trackpad on 10.4 and 10.5; on later systems what macOS shows for a pad that is not
   multi-touch): the speed sliders, Trackpad Gestures, Trackpad Options */
static void tp7PageE0(id v) {
	int m = (int)(gU - gUIs), d = paneDarwin();
	CGFloat y = section(v, COL_L, 6, "Trackpad", PI_TRACKPAD);
	gTp7[m][TP_SPEED] = tp7Slider(v, COL_L + 4, y, COL_W - 8, "Tracking Speed", TP_SPEED, 0, 300, 10);
	y += 64;
	gTp7[m][TP_DBL] = tp7Slider(v, COL_L + 4, y, COL_W - 8, "Double-Click Speed", TP_DBL, 15, 500, 10);
	y += 64;
	gTp7[m][TP_SCRSPEED] = tp7Slider(v, COL_L + 4, y, COL_W - 8, "Scrolling Speed", TP_SCRSPEED, 0, 100, 8);
	y += 64;
	endCard(v, y);
	y = inSwipes(v, COL_L, y + 10);
	CGFloat yr = section(v, COL_R, 6, "Trackpad Gestures", PI_TRACKPAD);
	static const int g[] = {TP_SCROLL, TP_HSCROLL, TP_NATURAL}, o[] = {TP_TAP, TP_DRAG, TP_DRAGLOCK, TP_PALM, TP_MOUSESTOP};
	for (int k = 0; k < 3; k++) {
		if (g[k] == TP_NATURAL && d < 11)          /* Lion's */
			continue;
		gTp7[m][g[k]] = tp7Box(v, R(COL_R - 2 + (g[k] == TP_HSCROLL ? 18 : 0), yr, COL_W, 20), g[k] == TP_SCROLL ?
			"Use two fingers to scroll" : kTp7[g[k]].name, g[k]);
		yr += 22;
	}
	if (d >= 9) {                                  /* Leopard's */
		gTp7[m][TP_SECOND] = tp7Pop(v, COL_R, yr + 1, "Secondary click", kTpSec, 4, TP_SECOND);
		yr += 30;
	}
	endCard(v, yr + 2);
	yr = section(v, COL_R, yr + 12, "Trackpad Options", PI_TRACKPAD);
	for (int k = 0; k < 5; k++) {
		if (o[k] == TP_PALM && !inHas(IN_TP, "PalmNoAction When Typing"))
			continue;
		gTp7[m][o[k]] = tp7Box(v, R(COL_R - 2 + (o[k] == TP_DRAG ? 18 : o[k] == TP_DRAGLOCK ? 36 : 0), yr, COL_W, 20),
			o[k] == TP_TAP ? (d < 10 ? "Clicking" : "Tap to click") : kTp7[o[k]].name, o[k]);
		yr += 22;
	}
	endCard(v, yr + 2);
	tp7Btns(v, yr + 14);
	tp7Sync();
}
/* 10.6: one page, finger groups, speed sliders at the right (no gesture movie: the 5920G pad has no multi-touch video) */
static void tp7PageE1(id v) {
	int m = (int)(gU - gUIs);
	static const struct { const char *h; int r[4]; } grp[4] = {
		{"One Finger", {TP_TAP, TP_DRAG, TP_DRAGLOCK, TP_CORNER}}, {"Two Fingers", {TP_SCROLL, TP_ROTATE, TP_PINCH, TP_2TAP}},
		{"Three Fingers", {TP_3SWIPE, -1, -1, -1}}, {"Four Fingers", {TP_4VERT, TP_4HORIZ, -1, -1}}};
	CGFloat y = section(v, COL_L, 6, "Trackpad Gestures", PI_TRACKPAD);
	for (int g = 0; g < 4; g++) {
		label(v, R(COL_L - 2, y, COL_W, 17), grp[g].h, 12.0, 1, uiTextColor(), 0);
		y += 19;
		for (int k = 0; k < 4 && grp[g].r[k] >= 0; k++) {
			int i = grp[g].r[k];
			gTp7[m][i] = tp7Box(v, R(COL_L + 10, y, COL_W - 12, 20), i == TP_TAP ? "Tap to Click" : i == TP_PINCH ? "Pinch Open & Close" : kTp7[i].name, i);
			y += 21;
		}
		y += 4;
	}
	endCard(v, y);
	CGFloat yr = section(v, COL_R, 6, "Speed", PI_TRACKPAD);
	gTp7[m][TP_SPEED] = tp7Slider(v, COL_R + 4, yr, COL_W - 8, "Tracking Speed", TP_SPEED, 0, 300, 10);
	yr += 64;
	gTp7[m][TP_DBL] = tp7Slider(v, COL_R + 4, yr, COL_W - 8, "Double-Click Speed", TP_DBL, 15, 500, 10);
	yr += 64;
	gTp7[m][TP_MOUSESTOP] = tp7Box(v, R(COL_R - 2, yr, COL_W, 20), kTp7[TP_MOUSESTOP].name, TP_MOUSESTOP);
	yr += 24;
	endCard(v, yr);
	tp7Btns(v, yr + 14);
	tp7Sync();
}
/* c24: 10.7 to 26 with a multi-touch trackpad: macOS's three tabs as three cards on one page. 10.7-12: a check box per gesture with its
   pop-up under it. 13-26: System Settings' rows, name left and switch or pop-up right, a hairline between them. */
static CGFloat tp7Card(id v, CGFloat x, CGFloat y, int page) {
	static const char *const title[3] = {"Point & Click", "Scroll & Zoom", "More Gestures"};
	static const char *const pg[3] = {"Off", "Two Fingers", "Three Fingers"}, *const ap[3] = {"Off", "Three Fingers", "Four Fingers"};
	int m = (int)(gU - gUIs), d = paneDarwin(), e3 = d >= 22, first = 1;
	y = section(v, x, y, title[page], PI_TRACKPAD);
	for (int i = 0; i < TP_DRAG; i++) {
		if (kTp7[i].page != page || tp7Cant(i) || (i == TP_NC && d < 15) || (i == TP_SMART && d < 11) ||
			(i == TP_LAUNCH && d >= 25))           /* 26: no Launchpad row (NATIVE-PANES.md) */
			continue;
		if (e3 && !first) {
			id sep = mRect(m0(C("NSBox"), "alloc"), "initWithFrame:", R(x, y - 2, COL_W, 1));
			mLong(sep, "setBoxType:", 2);           /* NSBoxSeparator */
			m1(v, "addSubview:", sep);
			m0(sep, "release");
		}
		first = 0;
		if (kTp7[i].ui == 'l') {
			label(v, R(x - 2, y + 4, 112, 17), kTp7[i].name, 11.0, 0, uiTextColor(), 0);
			id sl = keep(mRect(m0(C("NSSlider"), "alloc"), "initWithFrame:", R(x + 112, y + 2, COL_W - 112, 22)));
			mDouble(sl, "setMinValue:", 0.0);
			mDouble(sl, "setMaxValue:", 300.0);
			mLong(sl, "setNumberOfTickMarks:", 10);
			m1(sl, "setTarget:", gSelf);
			mSel(sl, "setAction:", S("tp7Row:"));
			mLong(sl, "setTag:", i);
			m1(v, "addSubview:", sl);
			m0(sl, "release");
			gTp7[m][i] = sl;
			y += 28;
		} else if (e3) {
			if (kTp7[i].ui == 's' || kTp7[i].n == 2)
				gTp7[m][i] = keep(check(v, R(x - 2, y + 3, COL_W + 1, 20), i == TP_LOOKUP ? "Look up & data detectors" : kTp7[i].name, "tp7Row:", i));
			else
				gTp7[m][i] = tp7Pop(v, x, y + 1, i == TP_APPS ? "Swipe between apps" : kTp7[i].name,
					i == TP_SECOND ? kTpSec : i == TP_PAGES ? pg : ap, kTp7[i].n, i);
			y += 28;
		} else {
			gTp7[m][i] = tp7Box(v, R(x - 2, y, COL_W, 20), kTp7[i].name, i);
			y += 22;
			if (kTp7[i].ui == 'p') {
				gTp7b[m][i] = keep(popup(v, R(x + 16, y - 1, COL_W - 14, 24), (const char **)kTp7[i].items + 1, kTp7[i].n - 1, "tp7Row:", 100 + i));
				y += 27;
			}
		}
	}
	endCard(v, y);
	return y;
}
static void tp7Page(id v) {
	int e = tp7Multi() ? tp7Era() : 0;
	if (e < 2) {
		e ? tp7PageE1(v) : tp7PageE0(v);
		return;
	}
	tp7Card(v, COL_L, tp7Card(v, COL_L, 6, 0) + 10, 1);
	tp7Btns(v, tp7Card(v, COL_R, 6, 2) + 14);
	tp7Sync();
}

/* Keyboard: macOS's own keyboard settings (Key Repeat, Delay Until Repeat, the F-keys), every era; at the next login */
static id gKb7[3][3];
static void kb7Sync(void) {
	for (int m = 0; m < 3; m++) {
		if (gKb7[m][0]) mDouble(gKb7[m][0], "setDoubleValue:", 120.0 - tp7Get(TPG, "KeyRepeat", 6));
		if (gKb7[m][1]) mDouble(gKb7[m][1], "setDoubleValue:", 120.0 - tp7Get(TPG, "InitialKeyRepeat", 68));
		if (gKb7[m][2]) mLong(gKb7[m][2], "setState:", tp7Get(TPG, "com.apple.keyboard.fnState", 0) != 0); /* sel-ok: a check box or switch from check(), a pop-up or a slider: NSControl setState:/setEnabled: are 10.0 */
		for (int k = 0; k < 3; k++)
			if (gKb7[m][k] && gPreview) mBool(gKb7[m][k], "setEnabled:", 0); /* sel-ok: a check box or switch from check(), a pop-up or a slider: NSControl setState:/setEnabled: are 10.0 */
	}
}
static void kb7Row(id self, SEL _cmd, id sender) {
	if (!sender || !responds(sender, "tag") || gPreview)
		return;
	long t = mGetLong(sender, "tag");
	gTp7Live = gTp7Miss = 0;
	if (t == 2)
		tp7Set(TPG, "com.apple.keyboard.fnState", 'b', responds(sender, "state") && mGetLong(sender, "state") != 0);
	else {
		double v = 120.0 - ((double (*)(id, SEL))objc_msgSend)(sender, S("doubleValue"));
		tp7Set(TPG, t ? "InitialKeyRepeat" : "KeyRepeat", 'i', v < 2 ? 2 : v);
	}
	kb7Sync();
	note(gTp7Live && !gTp7Miss ? "Saved. It takes effect now." : "Saved. macOS uses it from the next login.");
}
static CGFloat kb7Card(id v, CGFloat x, CGFloat y) {
	int m = (int)(gU - gUIs);
	y = section(v, x, y, paneDarwin() >= 22 ? "Keyboard" : "Key Repeat", PI_KEYBOARD);
	static const char *const nm[2] = {"Key Repeat", "Delay Until Repeat"};
	for (int k = 0; k < 2; k++) {
		label(v, R(x - 2, y, COL_W, 17), paneDarwin() >= 22 ? (k ? "Delay until repeat" : "Key repeat rate") : nm[k], 12.0, 0, uiTextColor(), 0);
		id sl = keep(mRect(m0(C("NSSlider"), "alloc"), "initWithFrame:", R(x + 4, y + 18, COL_W - 8, 24)));
		mDouble(sl, "setMinValue:", k ? 0.0 : 0.0);
		mDouble(sl, "setMaxValue:", k ? 105.0 : 118.0);   /* 120 - value: InitialKeyRepeat 15..120, KeyRepeat 2..120 */
		mLong(sl, "setNumberOfTickMarks:", 8);
		m1(sl, "setTarget:", gSelf);
		mSel(sl, "setAction:", S("kb7Row:"));
		mLong(sl, "setTag:", k);
		m1(v, "addSubview:", sl);
		m0(sl, "release");
		gKb7[m][k] = sl;
		setStr(sl, "setToolTip:", k ? "How long you hold a key before it starts to repeat." : "How fast a key repeats while you hold it down.");
		label(v, R(x + 4, y + 44, 80, 14), k ? "Long" : "Slow", 10.0, 0, uiSecondaryColor(), 0);
		label(v, R(x + COL_W - 84, y + 44, 80, 14), k ? "Short" : "Fast", 10.0, 0, uiSecondaryColor(), 1);
		y += 62;
	}
	gKb7[m][2] = keep(check(v, R(x - 2, y + 2, COL_W, 18), paneDarwin() >= 22 ? "Use F1, F2, etc. as function keys" :
		pswUse() ? "Use F1, F2, etc. as standard function keys" :   /* r1: one line beside a switch */
		"Use all F1, F2, etc. keys as standard function keys", "kb7Row:", 2));
	setStr(gKb7[m][2], "setToolTip:", "On: the top row types F1-F12, and Fn gives brightness, volume and the other key symbols.");
	y += 26;
	endCard(v, y);
	kb7Sync();
	return y;
}
