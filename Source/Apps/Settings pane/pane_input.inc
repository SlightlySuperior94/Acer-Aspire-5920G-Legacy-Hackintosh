/* ---- 3.3.9 (3 Dec 2026, on request): the Input tab. Every setting the PS/2 trackpad and keyboard drivers take while running, on plain pages, and
   all of them on "All settings". A row is there only when its driver publishes the setting. A change is live and
   remembered (mon_drv_set); the menu bar app sets them again at login. What System Preferences owns (tap to click,
   dragging, scroll direction, double-click speed) stays there: a button opens its pane. */
enum { IN_TP, IN_KB };
static const char *gInCls[2];                    /* the trackpad / keyboard driver's class on this machine, 0 = none */
static void inFind(void) {
	static const char *const tp[] = {"ApplePS2SynapticsTouchPad", "ApplePS2ALPSGlidePoint", "ApplePS2SentelicFSP", "ApplePS2Elan" /* voodoo1 */, 0};
	gInCls[IN_TP] = 0;
	for (int i = 0; tp[i]; i++)
		if (mon_drv_present(tp[i])) {
			gInCls[IN_TP] = tp[i];
			break;
		}
	gInCls[IN_KB] = mon_drv_present("ApplePS2Keyboard") ? "ApplePS2Keyboard" : 0;
}

/* steps relative to the driver's own value (each laptop profile has its own): names and factors */
static const char *const kInRelName[4][5] = {
	{"Much slower", "Slower", "Normal", "Faster", "Much faster"},
	{"Much lighter", "Lighter", "Normal", "Firmer", "Much firmer"},
	{"Much shorter", "Shorter", "Normal", "Longer", "Much longer"},
	{"Much less", "Less", "Normal", "More", "Much more"}};
static const double kInRelF[4][5] = {{2.0, 1.4, 1.0, 0.7, 0.5}, {0.6, 0.8, 1.0, 1.25, 1.5}, {0.5, 0.7, 1.0, 1.4, 2.0},
	{0.5, 0.7, 1.0, 1.4, 2.0}};
/* fixed times in ms */
static const int kInMs[2][7] = {{0, 100, 250, 500, 750, 1000, 1500}, {0, 250, 500, 1000, 1500, 2000, 3000}};

typedef struct {
	unsigned char dev, page, col;
	char ui;                                     /* c check, C check on a number, r steps, m ms list, h heading, F Force Click (voodoo1) */
	char kind;                                   /* n 32-bit, l 64-bit ns, b bool */
	const char *key, *name, *tip;
	int set;
} InRow;
static const InRow kInRows[] = {
	{IN_TP, 0, 0, 'h', 0, 0, "Pointer", 0, 0},
	{IN_TP, 0, 0, 'r', 'n', "Resolution", "Pointer speed", "How fast the pointer moves when you slide a finger on the trackpad.", 0},
	{IN_TP, 0, 0, 'r', 'n', "FingerZ", "Touch needed", "How firmly a finger must press before the pad counts it as a touch (FingerZ).", 1},
	{IN_TP, 0, 0, 'c', 'b', "SmoothInput", "Smooth out the pointer\xE2\x80\x99s movement", "Averages the last few positions (SmoothInput): steadier, a little slower to follow.", 0},
	{IN_TP, 0, 0, 'h', 0, 0, "Tapping and clicking", 0, 0},
	{IN_TP, 0, 0, 'r', 'l', "MaxTapTime", "Tap length", "The longest touch that still counts as a tap (MaxTapTime).", 2},
	{IN_TP, 0, 0, 'r', 'l', "MaxDragTime", "Tap-and-drag time", "How soon after a tap a touch starts a drag (MaxDragTime).", 2},
	{IN_TP, 0, 0, 'c', 'b', "StabilizeTapping", "Steadier taps", "A tap that moves a little is still a tap, not a small movement (StabilizeTapping).", 0},
	{IN_TP, 0, 0, 'c', 'b', "ImmediateClick", "Click as soon as the tap ends", "The click is sent at once instead of after the double-tap wait (ImmediateClick).", 0},
	{IN_TP, 0, 0, 'c', 'b', "FakeMiddleButton", "Both buttons together are a middle click", "For a middle click, such as opening a link in a new tab, on a trackpad with two buttons (FakeMiddleButton).", 0},
	{IN_TP, 0, 0, 'c', 'b', "SwapDoubleTriple", "Swap two- and three-finger taps", "Try it if the two-finger and three-finger taps feel the wrong way round (SwapDoubleTriple).", 0},
	{IN_TP, 0, 1, 'h', 0, 0, "Palm and typing", 0, 0},
	{IN_TP, 0, 1, 'm', 'l', "QuietTimeAfterTyping", "Ignore after typing", "How long the pad ignores touches after a key press, so a palm does not move the pointer (QuietTimeAfterTyping).", 0},
	{IN_TP, 0, 1, 'c', 'b', "ProcessUSBMouseStopsTrackpad", "A USB mouse can turn the pad off", "With macOS set to ignore the trackpad when a mouse is present, a USB mouse counts (ProcessUSBMouseStopsTrackpad).", 0},
	{IN_TP, 0, 1, 'c', 'b', "ProcessBluetoothMouseStopsTrackpad", "A Bluetooth mouse can turn the pad off", "With macOS set to ignore the trackpad when a mouse is present, a Bluetooth mouse counts (ProcessBluetoothMouseStopsTrackpad).", 0},
	{IN_TP, 0, 1, 'h', 0, 0, "Buttons", 0, 0},
	{IN_TP, 0, 1, 'c', 'b', "MouseMiddleScroll", "Middle button and move to scroll", "Scroll by holding the middle button while you slide a finger on the trackpad (MouseMiddleScroll).", 0},
	{IN_TP, 0, 1, 'c', 'b', "ClickPadTrackBoth", "Drag with a second finger while clicking", "For a trackpad that clicks as a whole: press with one finger and drag with another (ClickPadTrackBoth).", 0},
	{IN_TP, 0, 1, 'F', 'n', "ForceTouchMode", "Force Click", "What counts as a Force Click, as on a newer MacBook (ForceTouchMode).", 0},   /* voodoo1: Voodoo study P4 */
	{IN_TP, 0, 1, 'h', 0, 0, "Pointing stick", 0, 0},                 /* voodoo1: Voodoo study P3 */
	{IN_TP, 0, 1, 'r', 'n', "TrackpointMultiplierX", "Sideways speed", "How far the pointer moves sideways for a push on the stick (TrackpointMultiplierX).", 3},
	{IN_TP, 0, 1, 'r', 'n', "TrackpointMultiplierY", "Up / down speed", "How far the pointer moves up and down for a push on the stick (TrackpointMultiplierY).", 3},
	{IN_TP, 1, 0, 'h', 0, 0, "Scrolling", 0, 0},
	{IN_TP, 1, 0, 'r', 'n', "VerticalScrollDivisor", "Edge scroll speed", "How fast the page moves when you slide a finger along the right edge (VerticalScrollDivisor).", 0},
	{IN_TP, 1, 0, 'r', 'n', "HorizontalScrollDivisor", "Bottom scroll speed", "Scrolling along the bottom edge (HorizontalScrollDivisor).", 0},
	{IN_TP, 1, 0, 'r', 'n', "MultiFingerVerticalDivisor", "Two-finger speed", "Two-finger scrolling up and down (MultiFingerVerticalDivisor).", 0},
	{IN_TP, 1, 0, 'r', 'n', "MultiFingerHorizontalDivisor", "Two-finger sideways", "How fast the page moves sideways with two fingers (MultiFingerHorizontalDivisor).", 0},
	{IN_TP, 1, 0, 'r', 'n', "CircularScrollDivisor", "Circular scroll speed", "How fast the page moves when you scroll by drawing circles on the trackpad (CircularScrollDivisor).", 0},
	{IN_TP, 1, 0, 'r', 'n', "MomentumScrollMultiplier", "Momentum", "How far a flick keeps scrolling (MomentumScrollMultiplier).", 3},
	{IN_TP, 1, 0, 'c', 'b', "StickyVerticalScrolling", "Edge scrolling keeps going", "Edge scrolling carries on while the finger rests at the end (StickyVerticalScrolling).", 0},
	{IN_TP, 1, 0, 'c', 'b', "StickyHorizontalScrolling", "Bottom scrolling keeps going", "Scrolling along the bottom edge carries on while the finger rests at the end (StickyHorizontalScrolling).", 0},
	{IN_TP, 1, 0, 'c', 'b', "StickyMultiFingerScrolling", "Two-finger scrolling keeps going", "Two-finger scrolling carries on while the fingers rest at the end (StickyMultiFingerScrolling).", 0},
	{IN_TP, 1, 1, 'h', 0, 0, "Three-finger swipes", 0, 0},
	{IN_TP, 1, 1, 'C', 'n', "SwipeNatural", "Natural swipe direction", "The swipe goes the way the fingers go (SwipeNatural).", 0},
	{IN_TP, 1, 1, 'r', 'n', "SwipeDeltaX", "Sideways distance", "How far three fingers move sideways before it counts as a swipe (SwipeDeltaX).", 2},
	{IN_TP, 1, 1, 'r', 'n', "SwipeDeltaY", "Up / down distance", "How far three fingers move up or down before it counts as a swipe (SwipeDeltaY).", 2},
	{IN_TP, 1, 2, 'h', 0, 0, "4-way button", 0, 0},
	{IN_TP, 1, 2, 'r', 'n', "ExtButtonDelay", "Wait before repeat", "How long the button is held before it repeats (ExtButtonDelay).", 2},
	{IN_TP, 1, 2, 'r', 'n', "ExtButtonRepeat", "Repeat interval", "The time between repeats while held (ExtButtonRepeat).", 2},
	{IN_TP, 1, 2, 'r', 'n', "ExtButtonStep", "Scroll step", "How far one press scrolls (ExtButtonStep).", 3},
	{IN_KB, 2, 0, 'h', 0, 0, "Keys", 0, 0},   /* ui7m */
	{IN_KB, 2, 0, 'c', 'b', "Swap command and option", "Swap Command and Option", "The Windows key and the Alt key change places.", 0},
	{IN_KB, 2, 0, 'c', 'b', "Swap capslock and left control", "Swap Caps Lock and left Control", "Caps Lock works as Control, and the left Control key as Caps Lock.", 0},
	{IN_KB, 2, 0, 'c', 'b', "Make Application key into right windows", "Menu key is right Command", "Makes the Menu key, which a Mac keyboard lacks, a second Command key.", 0},
	{IN_KB, 2, 0, 'c', 'b', "Make Application key into Apple Fn key", "Menu key is Fn", "Makes the Menu key work as fn, for the Mac shortcuts that use it.", 0},
	{IN_KB, 2, 0, 'c', 'b', "Use ISO layout keyboard", "ISO keyboard (swap ` and \xC2\xA7)", "For keyboards with the extra key beside left Shift.", 0},
	{IN_KB, 2, 0, 'c', 'b', "Make right modifier keys into Hangul and Hanja", "Right Alt and Control type Hangul / Hanja", "For Korean: the right Alt and Control keys switch to Hangul and Hanja.", 0},
	{IN_KB, 2, 0, 'c', 'b', "RemapPrntScr", "Print Screen takes a screenshot", "The Print Screen key acts as Command-Shift-3 (RemapPrntScr).", 0},   /* ui7m-b: Voodoo study P2 */
	{IN_KB, 2, 0, 'c', 'b', "NumLockSupport", "Number pad follows Num Lock", "The number pad types numbers while Num Lock is on (NumLockSupport).", 0},
	{IN_KB, 2, 0, 'c', 'b', "BrightnessHack", "Brightness keys step once", "For a model whose brightness keys repeat on their own (BrightnessHack).", 0},
	{IN_KB, 2, 0, 'm', 'n', "SleepPressTime", "Hold sleep key for", "How long the sleep key must be held before the laptop sleeps (SleepPressTime). Off = at once.", 1},
	{IN_KB, 2, 0, 'm', 'n', "HIDF12EjectDelay", "Hold Eject for", "How long the Eject key must be held (HIDF12EjectDelay).", 1},
	{IN_KB, 2, 0, 'C', 'n', "LogScanCodes", "Log key codes in Console", "Every key\xE2\x80\x99s code goes to system.log (LogScanCodes); for finding a key to remap.", 0},
};
static int tp7Multi(void);                         /* c24: pane_tp7m.inc */
#define IN_ROWS ((int)(sizeof(kInRows) / sizeof(kInRows[0])))

/* every setting for "All settings" (RehabMan 1.9.2 run-time keys; System Preferences' own are left out) */
static const char *const kInAllTpN[] = {"FingerZ", "DivisorX", "DivisorY", "EdgeRight", "EdgeLeft", "EdgeTop", "EdgeBottom", "LeftEdge", "RightEdge", "TopEdge", "BottomEdge",
	"VerticalScrollDivisor", "HorizontalScrollDivisor", "CircularScrollDivisor", "CenterX", "CenterY", "CircularScrollTrigger",
	"MultiFingerWLimit", "MultiFingerVerticalDivisor", "MultiFingerHorizontalDivisor", "ZLimit", "MouseMultiplierX",
	"MouseMultiplierY", "MouseScrollMultiplierX", "MouseScrollMultiplierY", "WakeDelay", "TapThresholdX", "TapThresholdY",
	"DoubleTapThresholdX", "DoubleTapThresholdY", "ZoneLeft", "ZoneRight", "ZoneTop", "ZoneBottom", "DisableZoneLeft",
	"DisableZoneRight", "DisableZoneTop", "DisableZoneBottom", "DisableZoneControl", "Resolution", "ScrollResolution",
	"SwipeDeltaX", "SwipeDeltaY", "RightClickZoneLeft", "RightClickZoneRight", "RightClickZoneTop", "RightClickZoneBottom",
	"HIDScrollZoomModifierMask", "ButtonCount", "ScrollPhases", "ExtButtons", "SwipeNatural", "ExtButtonUp", "ExtButtonDown",
	"ExtButtonLeft", "ExtButtonRight", "ExtButtonMiddle", "ExtButtonStep", "ExtButtonDelay", "ExtButtonRepeat", "ExtButtonStuck",
	"ExtButtonMediaPad", "ExtButtonHold", "ExtButtonMediaGap", "ExtButtonMediaHigh", "ExtButtonLog", "DragLockTempMask",
	"MomentumScrollThreshY", "MomentumScrollMultiplier", "MomentumScrollDivisor", "MomentumScrollSamplesMin",
	"FingerChangeIgnoreDeltas", "BogusDeltaThreshX", "BogusDeltaThreshY", "UnitsPerMMX", "UnitsPerMMY", "ScrollDeltaThreshX",
	"ScrollDeltaThreshY", "TrackpadCornerSecondaryClick", "TrackpointScrollXMultiplier", "TrackpointScrollYMultiplier",
	"ForceTouchPressureThreshold", "ForceTouchCustomDownThreshold", "ForceTouchCustomUpThreshold", "ForceTouchCustomPower",   /* voodoo1 */
	"TrackpointDeadzone", "TrackpointMultiplierX", "TrackpointMultiplierY", "TrackpointDividerX", "TrackpointDividerY",
	"TrackpointScrollMultiplierX", "TrackpointScrollMultiplierY", "MouseResolution", "MouseSampleRate", 0};
static const char *const kInAllTpB[] = {"StickyHorizontalScrolling", "StickyVerticalScrolling", "StickyMultiFingerScrolling",
	"StabilizeTapping", "DisableLEDUpdate", "SmoothInput", "UnsmoothInput", "SkipPassThrough", "ForcePassThrough", "Thinkpad",
	"HWResetOnStart", "SwapDoubleTriple", "ClickPadTrackBoth", "ImmediateClick", "MouseMiddleScroll", "FakeMiddleButton",
	"DynamicEWMode", "ProcessUSBMouseStopsTrackpad", "ProcessBluetoothMouseStopsTrackpad", 0};
static const char *const kInAllTpL[] = {"MaxDragTime", "MaxTapTime", "QuietTimeAfterTyping", "MomentumScrollTimer",
	"ClickPadClickTime", "MiddleClickTime", "DragExitDelayTime", 0};
/* 1529v (security): LogScanCodes left out of All settings: it logs every key pressed (passwords too); Debug view only */
static const char *const kInAllKbN[] = {"SleepPressTime", "HIDF12EjectDelay", 0};
static const char *const kInAllKbB[] = {"RemapPrntScr", "NumLockSupport", "BrightnessHack", "Swap command and option", "Swap capslock and left control",
	"Make Application key into right windows", "Make Application key into Apple Fn key", "Use ISO layout keyboard",
	"Make right modifier keys into Hangul and Hanja", 0};
static const char *const kInAllKbL[] = {"MaximumMacroTime", 0};

/* the controls of each view: what they set */
typedef struct { id ctl; unsigned char dev; char ui, kind; const char *key; int set; } InCtl;
static InCtl gInC[3][200];
static int gInN[3];
static void inTryRedraw(void);              /* graphs7b */
static int gInPart, gInAllDev = -1;              /* ui7j: inPageKeyboard part (1 card, 2 key map); All Settings device */
static id gInPage[3][5], gInSeg[3], gInSwLR[3], gInSwUD[3], gInLearnBtn[3], gInLearnL[3], gInAs[3], gInMaps[3], gInNote[3];
static int gInLearnKey = -1;                     /* the key "Press a key" found: index << 8 | Mac code */
static id gInLearnTimer;
static double gInLearnUntil;

static int inView(void) { return gU == &gUIs[2] ? 2 : gU == &gUIs[1] ? 1 : 0; }
static int inAdd(id ctl, int dev, int ui, int kind, const char *key, int set) {
	int m = inView();
	if (gInN[m] >= (int)(sizeof(gInC[0]) / sizeof(gInC[0][0])))
		return -1;
	InCtl *c = &gInC[m][gInN[m]];
	c->ctl = ctl, c->dev = (unsigned char)dev, c->ui = (char)ui, c->kind = (char)kind, c->key = key, c->set = set;
	mLong(ctl, "setTag:", gInN[m]);
	return gInN[m]++;
}
static InCtl *inOf(id sender, int *mOut) {
	long t = mGetLong(sender, "tag");
	for (int m = 0; m < 3; m++)
		if (t >= 0 && t < gInN[m] && gInC[m][t].ctl == sender) {
			if (mOut) *mOut = m;
			return &gInC[m][t];
		}
	return 0;
}
static int inHas(int dev, const char *key) {
	long long v;
	char s[8];
	return gInCls[dev] && (!mon_drv_get(gInCls[dev], key, &v) || !mon_drv_get_str(gInCls[dev], key, s, sizeof s));
}
/* voodoo1: Force Click (VoodooPS2 2.3 and later, 10.12 and later). Which ways a pad has: ALPS V3-V5 no pad button, ALPS V7
   and Elan no pressure. "Pass the raw pressure" (3) is left out: VoodooPS2 says never to use it. */
static const struct { int mode; const char *n, *d; } kInForce[4] = {{0, "Off", "0: off"}, {1, "Press the pad", "1: pad button"},
	{2, "Press with a flat finger", "2: wide tap"}, {4, "Press harder", "4: pressure curve"}};
static int inForce(int *k) {                       /* the rows of kInForce this pad has; 0 = no Force Click here */
	long long v = 0;
	int n = 0;
	if (liveDarwin() < 16 || !gInCls[IN_TP] || (!inHas(IN_TP, "ForceTouchMode") && !inHas(IN_TP, "ForceTouchPressureThreshold")))
		return 0;
	int elan = !strcmp(gInCls[IN_TP], "ApplePS2Elan"), alps = !strcmp(gInCls[IN_TP], "ApplePS2ALPSGlidePoint");
	int ver = alps && !mon_drv_get(gInCls[IN_TP], "ALPS Version", &v) ? (int)(v >> 8) & 15 : 0;
	for (int i = 0; i < 4; i++) {
		int m = kInForce[i].mode;
		if ((m == 1 && ver >= 3 && ver <= 5) || (m > 1 && (elan || ver == 7)))
			continue;
		k[n++] = i;
	}
	return n;
}
static int inForceIdx(void) {                      /* the row shown: the driver starts with 1 where it publishes none */
	int k[4], n = inForce(k);
	long long v = 1;
	mon_drv_get(gInCls[IN_TP], "ForceTouchMode", &v);
	for (int i = 0; i < n; i++)
		if (kInForce[k[i]].mode == v)
			return i;
	return -1;
}
static int inShow(const InRow *r) { int k[4]; return r->ui == 'F' ? inForce(k) > 0 : inHas(r->dev, r->key); }
static long long inMomentumClamp(const InCtl *c, long long v);
/* padfeel1 (menubar/padfeel.inc): with the pad's 50 : 70 scale, Normal is the value set with it, not the driver's own */
static int inBase(const InCtl *c, long long *b) {
	long long x = 0, y = 0;
	if (mon_drv_default(gInCls[c->dev], c->key, b))
		return 1;
	if (c->dev == IN_TP && !mon_drv_get(gInCls[IN_TP], "UnitsPerMMX", &x) && !mon_drv_get(gInCls[IN_TP], "UnitsPerMMY", &y) && x == 50 && y == 70) {
		if (!strcmp(c->key, "Resolution"))
			*b = 2700;
		else if (!strcmp(c->key, "MultiFingerHorizontalDivisor") || !strcmp(c->key, "SwipeDeltaX"))
			*b = (*b * 7 + 2) / 5;
	}
	return 0;
}
static int inRelIdx(const InCtl *c) {
	long long cur = 0, base = 0;
	if (mon_drv_get(gInCls[c->dev], c->key, &cur) || inBase(c, &base) || base <= 0)
		return 2;
	double best = 1e18;
	int k = 2;
	for (int i = 0; i < 5; i++) {                  /* against what inPop writes, the Momentum limit included */
		long long t = (long long)((double)base * kInRelF[c->set][i] + 0.5);
		if (t < 1) t = 1;
		t = inMomentumClamp(c, t);
		double d = cur > t ? (double)(cur - t) : (double)(t - cur);
		if (d < best) best = d, k = i;
	}
	return k;
}
static int inMsIdx(const InCtl *c) {
	long long v = 0;
	if (mon_drv_get(gInCls[c->dev], c->key, &v))
		return 0;
	if (c->kind == 'l')
		v /= 1000000;
	int k = 0;
	for (int i = 0; i < 7; i++)
		if ((v > kInMs[c->set][i] ? v - kInMs[c->set][i] : kInMs[c->set][i] - v) <
			(v > kInMs[c->set][k] ? v - kInMs[c->set][k] : kInMs[c->set][k] - v))
			k = i;
	return k;
}

/* ---- the key remapper: names of PS/2 keys (the driver's index) and Mac keys (ADB codes) */
static const struct { int i; const char *n; } kInPs2[] = {{0x01, "Esc"}, {0x0e, "Backspace"}, {0x0f, "Tab"}, {0x1c, "Enter"},
	{0x1d, "Left Ctrl"}, {0x2a, "Left Shift"}, {0x36, "Right Shift"}, {0x38, "Left Alt"}, {0x39, "Space"}, {0x3a, "Caps Lock"},
	{0x3b, "F1"}, {0x3c, "F2"}, {0x3d, "F3"}, {0x3e, "F4"}, {0x3f, "F5"}, {0x40, "F6"}, {0x41, "F7"}, {0x42, "F8"}, {0x43, "F9"},
	{0x44, "F10"}, {0x57, "F11"}, {0x58, "F12"}, {0x45, "Num Lock"}, {0x46, "Scroll Lock"}, {0x29, "` key"}, {0x56, "\\ key (ISO)"},
	{0x11c, "Keypad Enter"}, {0x11d, "Right Ctrl"}, {0x135, "Keypad /"}, {0x137, "Print Screen"}, {0x138, "Right Alt"},
	{0x147, "Home"}, {0x148, "Up"}, {0x149, "Page Up"}, {0x14b, "Left"}, {0x14d, "Right"}, {0x14f, "End"}, {0x150, "Down"},
	{0x151, "Page Down"}, {0x152, "Insert"}, {0x153, "Delete"}, {0x15b, "Left Windows"}, {0x15c, "Right Windows"},
	{0x15d, "Menu"}, {0x15e, "Power"}, {0x15f, "Sleep"}, {0x163, "Wake"}, {0x110, "Previous track"}, {0x119, "Next track"},
	{0x120, "Mute"}, {0x122, "Play / Pause"}, {0x124, "Stop"}, {0x12e, "Volume down"}, {0x130, "Volume up"}, {0x132, "Web / Home"},
	{0x14a, "Hold key"}, {0x174, "e key"}, {0x112, "Arcade key"}, {0x165, "Search"}, {0x16c, "Mail"}, {0, 0}};
static const struct { int a; const char *n; } kInMac[] = {{0x37, "Command"}, {0x36, "Right Command"}, {0x3a, "Option"},
	{0x3d, "Right Option"}, {0x3b, "Control"}, {0x3e, "Right Control"}, {0x38, "Shift"}, {0x3c, "Right Shift"},
	{0x39, "Caps Lock"}, {0x3f, "fn"}, {0x35, "Escape"}, {0x33, "Delete"}, {0x75, "Forward Delete"}, {0x24, "Return"},
	{0x4c, "Enter"}, {0x30, "Tab"}, {0x31, "Space"}, {0x73, "Home"}, {0x77, "End"}, {0x74, "Page Up"}, {0x79, "Page Down"},
	{0x7b, "Left arrow"}, {0x7c, "Right arrow"}, {0x7e, "Up arrow"}, {0x7d, "Down arrow"}, {0x7a, "F1"}, {0x78, "F2"},
	{0x63, "F3"}, {0x76, "F4"}, {0x60, "F5"}, {0x61, "F6"}, {0x62, "F7"}, {0x64, "F8"}, {0x65, "F9"}, {0x6d, "F10"},
	{0x67, "F11"}, {0x6f, "F12"}, {0x69, "F13"}, {0x6b, "F14 (dimmer)"}, {0x71, "F15 (brighter)"}, {0x6a, "F16"},
	{0x40, "F17"}, {0x4f, "F18"}, {0x50, "F19"}, {0x92, "Eject"}, {0x48, "Volume up"}, {0x49, "Volume down"}, {0x4a, "Mute"},
	{0x34, "Play / Pause"}, {0x42, "Next track"}, {0x4d, "Previous track"}, {0xa0, "Mission Control"}, {0x83, "Launchpad"},
	{0x32, "` (grave)"}, {0x0a, "\xC2\xA7 (ISO)"}, {0x6c, "Hold key"}, {0x80, "Nothing (key off)"}, {0, 0}};
#define IN_MAC ((int)(sizeof(kInMac) / sizeof(kInMac[0])) - 1)
static void inPs2Name(int i, char *o, size_t n) {
	for (int k = 0; kInPs2[k].n; k++)
		if (kInPs2[k].i == i) {
			snprintf(o, n, "%s", kInPs2[k].n);
			return;
		}
	snprintf(o, n, i >= 0x100 ? "Key e0 %02x" : "Key %02x", i & 0xff);
}
static const char *inMacName(int a) {
	for (int k = 0; kInMac[k].n; k++)
		if (kInMac[k].a == a)
			return kInMac[k].n;
	return 0;
}
/* the driver's remap list "kkk=aa,..." */
static int inMaps(int *idx, int *adb, int max) {
	char s[600];
	int n = 0;
	if (!gInCls[IN_KB] || mon_drv_get_str(gInCls[IN_KB], "5920G Key Remap", s, sizeof s))
		return 0;
	for (char *p = s; *p && n < max;) {
		int k = 0, a = 0;
		if (sscanf(p, "%x=%x", &k, &a) == 2 && k > 0 && k < 0x200 && a >= 0 && a < 0x100)
			idx[n] = k, adb[n] = a, n++;
		char *c = strchr(p, ',');
		if (!c)
			break;
		p = c + 1;
	}
	return n;
}
static void inMapsSet(const int *idx, const int *adb, int n) {
	char s[600];
	size_t o = 0;
	s[0] = 0;
	for (int i = 0; i < n && o + 12 < sizeof s; i++)
		o += (size_t)snprintf(s + o, sizeof s - o, "%s%x=%02x", o ? "," : "", idx[i], adb[i]);
	mon_drv_set(gInCls[IN_KB], "5920G Key Remap", 's', 0, s, 1);
}
static void inMapsShow(int m) {
	int idx[16], adb[16], n = inMaps(idx, adb, 16);
	if (!gInMaps[m])
		return;
	m0(gInMaps[m], "removeAllItems");
	if (!n)
		setStr(gInMaps[m], "addItemWithTitle:", "No keys changed");
	for (int i = 0; i < n; i++) {
		char a[40], t[100];
		const char *mn = inMacName(adb[i]);
		inPs2Name(idx[i], a, sizeof a);
		snprintf(t, sizeof t, "%s \xE2\x86\x92 %s", a, mn ? mn : "?");
		setStr(gInMaps[m], "addItemWithTitle:", t);
	}
	mBool(gInMaps[m], "setEnabled:", n > 0);
}

/* ---- the three-finger swipes (the keyboard driver's actions) */
static const char *const kInLR[4][2] = {{0, 0}, {"3b d, 7b d, 7b u, 3b u", "3b d, 7c d, 7c u, 3b u"},
	{"37 d, 21 d, 21 u, 37 u", "37 d, 1e d, 1e u, 37 u"}, {"", ""}};
static const char *const kInUD[3][2] = {{0, 0}, {"3b d, 7e d, 7e u, 3b u", "3b d, 7d d, 7d u, 3b u"}, {"", ""}};
static int inSwipeIdx(int ud) {
	char a[64];
	long long cu = 0;
	if (!gInCls[IN_KB] || mon_drv_get(gInCls[IN_KB], "5920G swipe custom", &cu) || !cu)
		return 0;
	if (mon_drv_get_str(gInCls[IN_KB], ud ? "ActionSwipeUp" : "ActionSwipeLeft", a, sizeof a))
		return 0;
	int n = ud ? 3 : 4;
	for (int i = 1; i < n; i++)
		if (!strcmp(a, ud ? kInUD[i][0] : kInLR[i][0]))
			return i;
	return n - 1;
}

static void inSync(int m) {
	PaneUI *was = gU;
	gU = &gUIs[m];
	for (int i = 0; i < gInN[m]; i++) {
		InCtl *c = &gInC[m][i];
		long long v = 0;
		char b[32];
		if (!c->key || !gInCls[c->dev])
			continue;
		switch (c->ui) {
		case 'c': case 'C':
			if (!mon_drv_get(gInCls[c->dev], c->key, &v))
				mLong(c->ctl, "setState:", v ? 1 : 0);   /* sel-ok: ui 'c' / 'C' controls are made by check() (inRows and inAllRows, the only inAdd callers): NSButton, or NSSwitch on 10.15+, both have setState: */
			break;
		case 'r':
			mLong(c->ctl, "selectItemAtIndex:", inRelIdx(c));
			break;
		case 'm':
			mLong(c->ctl, "selectItemAtIndex:", inMsIdx(c));
			break;
		case 'F':
			mLong(c->ctl, "selectItemAtIndex:", inForceIdx());   /* -1: a mode set elsewhere */
			break;
		case 'f':
			if (!mon_drv_get(gInCls[c->dev], c->key, &v)) {
				snprintf(b, sizeof b, "%lld", c->kind == 'l' ? v / 1000000 : v);
				setStr(c->ctl, "setStringValue:", b);
			}
			break;
		}
	}
	if (gInSwLR[m]) mLong(gInSwLR[m], "selectItemAtIndex:", inSwipeIdx(0));
	if (gInSwUD[m]) mLong(gInSwUD[m], "selectItemAtIndex:", inSwipeIdx(1));
	inMapsShow(m);
	gU = was;
}
static void inSyncAll(void) {
	for (int m = 0; m < 3; m++)
		if (gInN[m] || gInMaps[m] || gInSwLR[m])
			inSync(m);
}

/* ---- actions */
static void inCheck(id self, SEL _cmd, id sender) {
	InCtl *c = inOf(sender, 0);
	if (!c || !gInCls[c->dev])
		return;
	long st = mGetLong(sender, "state") ? 1 : 0;
	mon_drv_set(gInCls[c->dev], c->key, c->kind == 'b' ? 'b' : 'n', st, 0, 1);
	inSyncAll();
}
static long long inMomentumClamp(const InCtl *c, long long v) {
	if (!strcmp(c->key, "MomentumScrollMultiplier")) {
		long long dv = 0;
		if (mon_drv_get(gInCls[c->dev], "MomentumScrollDivisor", &dv) || dv < 2)
			dv = 100;
		if (v >= dv)
			v = dv - 1;
	}
	return v;
}
static void inPop(id self, SEL _cmd, id sender) {
	InCtl *c = inOf(sender, 0);
	long k = mGetLong(sender, "indexOfSelectedItem");
	if (!c || !gInCls[c->dev] || k < 0)
		return;
	long long v;
	if (c->ui == 'F') {                          /* voodoo1 */
		int f[4], n = inForce(f);
		if (k >= n)
			return;
		v = kInForce[f[k]].mode;
	} else if (c->ui == 'r') {
		long long base = 0;
		if (k > 4 || inBase(c, &base) || base <= 0)
			return;
		v = (long long)((double)base * kInRelF[c->set][k] + 0.5);
		if (v < 1)
			v = 1;                                     /* divisors and speeds: never 0 */
		v = inMomentumClamp(c, v);
	} else {
		if (k > 6)
			return;
		v = kInMs[c->set][k];
		if (c->kind == 'l')
			v *= 1000000;
	}
	mon_drv_set(gInCls[c->dev], c->key, c->kind, v, 0, 1);
	inSyncAll();
	inTryRedraw();                                     /* graphs7b: the Pointer speed preview */
}
static void inField(id self, SEL _cmd, id sender) {
	InCtl *c = inOf(sender, 0);
	if (!c || !gInCls[c->dev])
		return;
	long long v = (int)mGetLong(sender, "intValue");
	if (v < 0)
		v = 0;
	if (strstr(c->key, "Divisor") || !strcmp(c->key, "Resolution") || !strcmp(c->key, "ScrollResolution"))
		if (v < 1) v = 1;
	v = inMomentumClamp(c, v);
	if (c->kind == 'l')
		v *= 1000000;
	mon_drv_set(gInCls[c->dev], c->key, c->kind, v, 0, 1);
	inSyncAll();
}
static void inSwipe(id self, SEL _cmd, id sender) {
	const char *kb = gInCls[IN_KB];
	int ud = -1;
	for (int m = 0; m < 3; m++)
		if (sender == gInSwLR[m]) ud = 0;
		else if (sender == gInSwUD[m]) ud = 1;
	long k = mGetLong(sender, "indexOfSelectedItem");
	if (!kb || ud < 0 || k < 0 || k >= (ud ? 3 : 4))
		return;
	const char *ka = ud ? "ActionSwipeUp" : "ActionSwipeLeft", *kz = ud ? "ActionSwipeDown" : "ActionSwipeRight";
	if (k == 0) {                                  /* follow the Trackpad pane again (10.6: the profile's keys) */
		char dk[96], b[80];
		snprintf(dk, sizeof dk, "DrvDef:%s", kb);
		if (!mon_kv_get(dk, ka, b, sizeof b) && b[0] == 's') mon_drv_set(kb, ka, 's', 0, b + 1, 0);
		if (!mon_kv_get(dk, kz, b, sizeof b) && b[0] == 's') mon_drv_set(kb, kz, 's', 0, b + 1, 0);
		mon_drv_forget(kb, ka);
		mon_drv_forget(kb, kz);
		if (inSwipeIdx(!ud) == 0)                    /* both follow: not custom any more */
			mon_drv_set(kb, "5920G swipe custom", 'b', 0, 0, 1);
	} else {
		mon_drv_set(kb, "5920G swipe custom", 'b', 1, 0, 1);
		mon_drv_set(kb, ka, 's', 0, ud ? kInUD[k][0] : kInLR[k][0], 1);
		mon_drv_set(kb, kz, 's', 0, ud ? kInUD[k][1] : kInLR[k][1], 1);
		if (inSwipeIdx(!ud) == 0) {                  /* the other pair keeps what it does now */
			char a[64], z[64];
			const char *oa = ud ? "ActionSwipeLeft" : "ActionSwipeUp", *oz = ud ? "ActionSwipeRight" : "ActionSwipeDown";
			if (!mon_drv_get_str(kb, oa, a, sizeof a) && !mon_drv_get_str(kb, oz, z, sizeof z)) {
				mon_drv_set(kb, oa, 's', 0, a, 1);
				mon_drv_set(kb, oz, 's', 0, z, 1);
			}
		}
	}
	inSyncAll();
}
static void inLearnTick(id self, SEL _cmd, id timer) {
	long long v = 0;
	int done = CFAbsoluteTimeGetCurrent() > gInLearnUntil;
	if (gInCls[IN_KB] && !mon_drv_get(gInCls[IN_KB], "5920G last key", &v) && v > 0) {
		gInLearnKey = (int)v;
		done = 1;
	}
	if (!done)
		return;
	m0(gInLearnTimer, "invalidate");
	m0(gInLearnTimer, "release");
	gInLearnTimer = 0;
	char t[120], a[40];
	if (gInLearnKey > 0) {
		const char *now = inMacName(gInLearnKey & 0xff);
		inPs2Name(gInLearnKey >> 8, a, sizeof a);
		snprintf(t, sizeof t, "%s (now %s)", a, now ? now : "a key with no Mac name");
	} else {
		mon_drv_set(gInCls[IN_KB], "5920G learn", 'n', 0, 0, 0);
		snprintf(t, sizeof t, "No key pressed. Try again.");
	}
	for (int m = 0; m < 3; m++) {
		if (gInLearnL[m]) setStr(gInLearnL[m], "setStringValue:", t);
		if (gInLearnBtn[m]) mBool(gInLearnBtn[m], "setEnabled:", 1);
	}
}
static void inLearn(id self, SEL _cmd, id sender) {
	if (!gInCls[IN_KB] || gInLearnTimer)
		return;
	gInLearnKey = -1;
	if (mon_drv_set(gInCls[IN_KB], "5920G learn", 'n', 1, 0, 0))
		return;
	gInLearnUntil = CFAbsoluteTimeGetCurrent() + 15.0;
	for (int m = 0; m < 3; m++) {
		if (gInLearnL[m]) setStr(gInLearnL[m], "setStringValue:", "Press the key you want to change\xE2\x80\xA6");
		if (gInLearnBtn[m]) mBool(gInLearnBtn[m], "setEnabled:", 0);
	}
	id t = ((id (*)(id, SEL, double, id, SEL, id, BOOL))objc_msgSend)(C("NSTimer"),
		S("scheduledTimerWithTimeInterval:target:selector:userInfo:repeats:"), 0.25, gSelf, S("inLearnTick:"), (id)0, 1);
	gInLearnTimer = t ? keep(t) : 0;
}
static void inMapAdd(id self, SEL _cmd, id sender) {
	int m = 0;
	for (int i = 0; i < 3; i++)
		if (gInAs[i] && m0(gInAs[i], "superview") == m0(sender, "superview")) m = i;
	long k = gInAs[m] ? mGetLong(gInAs[m], "indexOfSelectedItem") : -1;
	if (gInLearnKey <= 0 || k < 0 || k >= IN_MAC || !gInCls[IN_KB]) {
		if (gInNote[m]) setStr(gInNote[m], "setStringValue:", "First press \xE2\x80\x9C" "Choose Key\xE2\x80\x9D and press the key.");
		return;
	}
	int idx[17], adb[17], n = inMaps(idx, adb, 16), key = gInLearnKey >> 8, j;
	for (j = 0; j < n && idx[j] != key; j++)
		;
	if (j == n && n == 16) {
		if (gInNote[m]) setStr(gInNote[m], "setStringValue:", "Up to 16 keys can be changed.");
		return;
	}
	idx[j] = key, adb[j] = kInMac[k].a;
	if (j == n) n++;
	inMapsSet(idx, adb, n);
	if (gInNote[m]) setStr(gInNote[m], "setStringValue:", "");
	inSyncAll();
}
static void inMapRemove(id self, SEL _cmd, id sender) {
	int idx[16], adb[16], n = inMaps(idx, adb, 16), m = 0;
	for (int i = 0; i < 3; i++)
		if (gInMaps[i] && m0(gInMaps[i], "superview") == m0(sender, "superview")) m = i;
	long k = mGetLong(sender, "tag") == 1 ? -2 : gInMaps[m] ? mGetLong(gInMaps[m], "indexOfSelectedItem") : -1;
	if (k == -2)
		n = 0;                                     /* Remove all */
	else if (k >= 0 && k < n) {
		for (int i = (int)k; i + 1 < n; i++)
			idx[i] = idx[i + 1], adb[i] = adb[i + 1];
		n--;
	} else
		return;
	inMapsSet(idx, adb, n);
	inSyncAll();
}
static void inReset(id self, SEL _cmd, id sender) {
	int dev = (int)mGetLong(sender, "tag");
	if (dev < 0 || dev > 1 || !gInCls[dev])
		return;
	mon_drv_reset(gInCls[dev]);
	if (dev == IN_KB) {                            /* the pane's own keys back to none / following the Trackpad pane */
		mon_drv_set(gInCls[IN_KB], "5920G Key Remap", 's', 0, "", 0);
		mon_drv_set(gInCls[IN_KB], "5920G swipe custom", 'b', 0, 0, 0);
	}
	inSyncAll();
}
static void inOpenTrackpad(id self, SEL _cmd, id sender) {
	CFStringRef p = CFStringCreateWithCString(0, mGetLong(sender, "tag") ? "/System/Library/PreferencePanes/Keyboard.prefPane" :
		"/System/Library/PreferencePanes/Trackpad.prefPane", kCFStringEncodingUTF8);
	if (p) {
		((BOOL (*)(id, SEL, id))objc_msgSend)(m0(C("NSWorkspace"), "sharedWorkspace"), S("openFile:"), (id)p);
		CFRelease(p);
	}
}
static void inSeg(id self, SEL _cmd, id sender) {
	noteClear(1);                                  /* ui7i */
	int k = (int)mGetLong(sender, "selectedSegment");
	for (int m = 0; m < 3; m++)
		if (gInSeg[m] == sender)
			for (int i = 0; i < 5; i++)                   /* graphs7b: + Try It */
				if (gInPage[m][i]) mBool(gInPage[m][i], "setHidden:", i != k);
	mon_pref_set_int("PaneInputPage", k);
	inSyncAll();
}

/* ---- graphs7b: Try It. Three drawings per view: 0 the trackpad (takes the clicks, scrolls and keys done on it), 1 the
   Pointer speed preview, 2 the scroll direction preview. Only events sent to the drawing itself are seen; nothing is
   watched while the pane is hidden. */
static id gInTry[3][3], gInTryL[3], gInScrL[3];
static void inTryRedraw(void) {
	for (int m = 0; m < 3; m++)
		for (int k = 0; k < 3; k++)
			if (gInTry[m][k])
				mBool(gInTry[m][k], "setNeedsDisplay:", 1);
}
static int inNatural(void) {                       /* System Preferences' scroll direction (natural from 10.7 on) */
	if (gInNat >= 0)
		return gInNat;
	CFStringRef k = CFStringCreateWithCString(0, "com.apple.swipescrolldirection", kCFStringEncodingUTF8);
	CFStringRef app = CFStringCreateWithCString(0, "kCFPreferencesAnyApplication", kCFStringEncodingUTF8);
	CFTypeRef v = (k && app) ? CFPreferencesCopyAppValue(k, app) : 0;
	int x = liveDarwin() >= 11;
	if (v && CFGetTypeID(v) == CFBooleanGetTypeID())
		x = CFBooleanGetValue((CFBooleanRef)v) ? 1 : 0;
	if (v) CFRelease(v);
	if (k) CFRelease(k);
	if (app) CFRelease(app);
	return gInNat = x;
}
static void inScrCaption(void) {
	for (int m = 0; m < 3; m++)
		if (gInScrL[m])
			setStr(gInScrL[m], "setStringValue:", m == 2 ? (inNatural() ? "com.apple.swipescrolldirection = 1 (natural): content follows the fingers" :
				"com.apple.swipescrolldirection = 0: content moves against the fingers") :
				paneDarwin() >= 22 ? (inNatural() ? "Natural: the page follows your fingers." :
				"The page moves against your fingers, as a scroll bar does (System Settings > Trackpad).") :
				inNatural() ? "Natural: the page moves the way your fingers move (System Preferences > Trackpad)." :
				"The page moves against your fingers, as a scroll bar does (System Preferences > Trackpad).");   /* integrate: Settings on 13+ */
}
static void inTryNote(const char *full, const char *dbg) {
	for (int m = 0; m < 3; m++)
		if (gInTryL[m])
			setStr(gInTryL[m], "setStringValue:", m == 2 ? dbg : full);
	inTryRedraw();
}
static void inTryPt(id self, id ev) {
	NSPoint p = ((NSPoint (*)(id, SEL))objc_msgSend)(ev, S("locationInWindow"));
	gInPt = ((NSPoint (*)(id, SEL, NSPoint, id))objc_msgSend)(self, S("convertPoint:fromView:"), p, (id)0);
	gInHasPt = 1;
}
static void inTryDown(id self, SEL _cmd, id ev) {
	int b = _cmd == S("rightMouseDown:") ? 2 : _cmd == S("otherMouseDown:") ? 4 : 1;
	long n = mGetLong(ev, "clickCount");
	char f[80], d[120];
	gInBtn |= b;
	gInEv++;
	inTryPt(self, ev);
	id w = m0(self, "window");
	if (w)
		m1(w, "makeFirstResponder:", self);        /* so the keys typed next come here */
	snprintf(f, sizeof f, "%s", b == 2 ? "Secondary click (right button or two-finger tap)" : b == 4 ? "Middle click" :
		n >= 2 ? "Double-click" : "Click");
	snprintf(d, sizeof d, "%s clickCount %ld at %.0f, %.0f", b == 2 ? "rightMouseDown:" : b == 4 ? "otherMouseDown:" : "mouseDown:",
		n, (double)gInPt.x, (double)gInPt.y);
	inTryNote(f, d);
}
static void inTryUp(id self, SEL _cmd, id ev) {
	gInBtn &= ~(_cmd == S("rightMouseUp:") ? 2 : _cmd == S("otherMouseUp:") ? 4 : 1);
	inTryRedraw();
}
static void inTryDrag(id self, SEL _cmd, id ev) {
	char d[80];
	gInEv++;
	inTryPt(self, ev);
	snprintf(d, sizeof d, "mouseDragged: at %.0f, %.0f", (double)gInPt.x, (double)gInPt.y);
	inTryNote("Dragging", d);
}
static void inTryScroll(id self, SEL _cmd, id ev) {
	double dx = mGetDouble(ev, "deltaX"), dy = mGetDouble(ev, "deltaY");
	char d[100];
	gInEv++;
	gInScrX = dx > 0 ? 1 : dx < 0 ? -1 : 0;
	gInScrY = dy > 0 ? 1 : dy < 0 ? -1 : 0;
	if (responds(ev, "isDirectionInvertedFromDevice")) {   /* 10.7: what the setting is now */
		int nat = ((BOOL (*)(id, SEL))objc_msgSend)(ev, S("isDirectionInvertedFromDevice")) != 0;
		if (nat != gInNat) {
			gInNat = nat;
			inScrCaption();
		}
	}
	snprintf(d, sizeof d, "scrollWheel: deltaX %.1f deltaY %.1f", dx, dy);
	inTryNote(gInScrY > 0 ? "Scrolling toward the top" : gInScrY < 0 ? "Scrolling toward the bottom" :
		gInScrX > 0 ? "Scrolling toward the left" : gInScrX < 0 ? "Scrolling toward the right" : "Scrolling", d);
}
static void inTryKey(id self, SEL _cmd, id ev) {
	int mod = _cmd == S("flagsChanged:"), kc = (int)(mGetLong(ev, "keyCode") & 0xffff);
	char f[64], d[100];
	if (!mod && kc == 0x30) {                      /* integrate: Tab (Shift-Tab) leaves the drawing, as from any control */
		m1(m0(self, "window"), (mGetLong(ev, "modifierFlags") & (1L << 17)) ? "selectPreviousKeyView:" : "selectNextKeyView:", self);
		return;
	}
	gInKeyN++;
	if (mod) {
		snprintf(f, sizeof f, "Modifier key");
		snprintf(d, sizeof d, "flagsChanged: keyCode 0x%02X flags 0x%lX", kc, (unsigned long)mGetLong(ev, "modifierFlags") >> 16);
	} else {
		id ch = m0(ev, "charactersIgnoringModifiers");
		const char *u = ch ? ((const char *(*)(id, SEL))objc_msgSend)(ch, S("UTF8String")) : 0;
		if (u && u[0] > 0x20 && u[0] < 0x7f && !u[1])
			snprintf(f, sizeof f, "Key pressed: %c", u[0]);
		else
			snprintf(f, sizeof f, "Key pressed");
		snprintf(d, sizeof d, "keyDown: keyCode 0x%02X", kc);
	}
	inTryNote(f, d);
}
static void inTryKeyUp(id self, SEL _cmd, id ev) {}
static void tryMove(id p, CGFloat x, CGFloat y) { ((void (*)(id, SEL, NSPoint))objc_msgSend)(p, S("moveToPoint:"), (NSPoint){x, y}); }
static void tryLine(id p, CGFloat x, CGFloat y) { ((void (*)(id, SEL, NSPoint))objc_msgSend)(p, S("lineToPoint:"), (NSPoint){x, y}); }
static void tryArrow(CGFloat x0, CGFloat y0, CGFloat x1, CGFloat y1, CGFloat w, id col) {   /* a line with a head at 1 */
	id p = m0(C("NSBezierPath"), "bezierPath");
	((void (*)(id, SEL, CGFloat))objc_msgSend)(p, S("setLineWidth:"), w);
	mLong(p, "setLineJoinStyle:", 1);
	CGFloat dx = x1 - x0, dy = y1 - y0, l = dx * dx + dy * dy;
	tryMove(p, x0, y0);
	tryLine(p, x1, y1);
	if (l > 1) {
		double n = 0;                              /* the length, by Newton (no libm call) */
		for (double g = l; g > 0 && g != n; ) { n = g; g = (g + l / g) / 2; }
		dx /= n; dy /= n;
		tryMove(p, x1 - dx * 6 + dy * 4, y1 - dy * 6 - dx * 4);
		tryLine(p, x1, y1);
		tryLine(p, x1 - dx * 6 - dy * 4, y1 - dy * 6 + dx * 4);
	}
	m0(col, "set");
	m0(p, "stroke");
}
static void trySurface(NSRect r, int era, int dk, int lit) {   /* the pad's or a button's face, each OS X's way */
	id p = roundPath(r, kRad[era] + 2);
	if (lit) {
		CGFloat c[3];
		eraColour(era, 0, c);
		m0(rgbA(c, dk ? 0.55 : 0.45), "set");
		m0(p, "fill");
	} else if (dk)
		pathFill(p, greyA(1.0, 0.09));
	else if (era <= 1) {
		m0(C("NSGraphicsContext"), "saveGraphicsState");
		m0(p, "addClip");
		gradRect(r, white(0.97, 1.0), white(0.86, 1.0));   /* Aqua: brushed, lit from the top */
		m0(C("NSGraphicsContext"), "restoreGraphicsState");
	} else
		pathFill(p, white(era == 3 ? 0.97 : 0.95, 1.0));
	m0(dk ? greyA(1.0, 0.18) : greyA(0.0, era <= 1 ? 0.30 : 0.16), "set");
	m0(p, "stroke");
}
static void inTryDraw(id self, SEL _cmd, NSRect dirty) {
	int m = -1, k = -1;
	for (int i = 0; i < 3; i++)
		for (int j = 0; j < 3; j++)
			if (gInTry[i][j] == self) { m = i; k = j; }
	if (k < 0)
		return;
	NSRect b = boundsOf(self);
	CGFloat w = b.size.width, h = b.size.height, c[3], o[3];
	int era = osEra(), dk = isDark(self);
	eraColour(era, 0, c);
	eraColour(era, 1, o);
	if (k == 0) {                                  /* the trackpad, its buttons under it */
		CGFloat ph = h - 30, bw = (w - 6) / 2;
		trySurface(R(1.5, 1.5, w - 3, ph), era, dk, 0);
		trySurface(R(1.5, ph + 4.5, bw, 24), era, dk, (gInBtn & 1) || (gInBtn & 4));
		trySurface(R(w - 1.5 - bw, ph + 4.5, bw, 24), era, dk, (gInBtn & 2) || (gInBtn & 4));
		if (gInHasPt && gInPt.x > 2 && gInPt.x < w - 2 && gInPt.y > 2 && gInPt.y < ph) {   /* the last touch */
			id t = ovalPath(R(gInPt.x - 9, gInPt.y - 9, 18, 18));
			pathFill(t, rgbA(c, 0.30));
			m0(rgbA(c, 0.9), "set");
			m0(t, "stroke");
		}
		if (gInScrY)                               /* the last scroll, up / down at the right edge */
			tryArrow(w - 16, ph / 2 + gInScrY * 22, w - 16, ph / 2 - gInScrY * 22, 2.0, rgbA(c, 1.0));
		if (gInScrX)
			tryArrow(w / 2 + gInScrX * 30, ph - 12, w / 2 - gInScrX * 30, ph - 12, 2.0, rgbA(c, 1.0));
		return;
	}
	if (k == 1) {                                  /* Pointer speed: one finger movement, the pointer's travel per step */
		int idx = 2;
		for (int i = 0; i < gInN[m]; i++)
			if (gInC[m][i].key && !strcmp(gInC[m][i].key, "Resolution") && gInC[m][i].ctl &&
				responds(gInC[m][i].ctl, "indexOfSelectedItem")) {   /* tryfix7d: the pop-up, not All Settings' number field */
				long s = mGetLong(gInC[m][i].ctl, "indexOfSelectedItem");
				if (s >= 0 && s <= 4)
					idx = (int)s;
				break;
			}
		trySurface(R(1.5, 4.5, 64, h - 9), era, dk, 0);
		pathFill(ovalPath(R(12, h / 2 - 5, 10, 10)), rgbA(c, 0.8));
		tryArrow(17, h / 2, 52, h / 2, 3.0, rgbA(c, 1.0));
		CGFloat x0 = 84;
		m0(dk ? greyA(1.0, 0.25) : greyA(0.0, 0.25), "set");
		for (int i = 0; i < 5; i++)                /* where each step would take it */
			fillR(R(x0 + 52 / kInRelF[0][i] - 0.5, h / 2 + 8, 1, 6));
		CGFloat x1 = x0 + 52 / kInRelF[0][idx];
		tryArrow(x0, h / 2, x1, h / 2, 2.0, rgbA(o, 1.0));
		id a = m0(C("NSBezierPath"), "bezierPath");   /* the arrow pointer where it ends */
		static const CGFloat pt[7][2] = {{0, 0}, {0, 14}, {3.5, 10.5}, {6, 16}, {8.5, 15}, {6, 9.5}, {10.5, 9.5}};
		for (int i = 0; i < 7; i++)
			(i ? tryLine : tryMove)(a, x1 + 3 + pt[i][0], h / 2 - 8 + pt[i][1]);
		m0(a, "closePath");
		pathFill(a, white(0.0, 1.0));
		m0(white(1.0, 1.0), "set");
		m0(a, "stroke");
		return;
	}
	/* scroll direction: two fingers going down, and which way the page goes */
	trySurface(R(1.5, 2.5, 58, h - 5), era, dk, 0);
	m0(dk ? greyA(1.0, 0.30) : greyA(0.0, 0.22), "set");
	for (int i = 0; i < 5; i++)
		fillR(R(9, 9 + i * 8, i == 4 ? 26 : 42, 3));
	int nat = inNatural();
	tryArrow(74, nat ? 10 : h - 10, 74, nat ? h - 10 : 10, 2.0, rgbA(o, 1.0));
	pathFill(ovalPath(R(100, 6, 9, 9)), rgbA(c, 0.8));
	pathFill(ovalPath(R(112, 6, 9, 9)), rgbA(c, 0.8));
	tryArrow(110.5, 16, 110.5, h - 8, 3.0, rgbA(c, 1.0));
}
static void inPageTry(id v) {
	int m = inView();
	gInNat = -1;
	CGFloat y = section(v, COL_L, 6, "Try it here", PI_TRACKPAD);
	id p = mRect(m0(C("Acer5920GTry"), "alloc"), "initWithFrame:", R(COL_L, y + 2, COL_W, 132));
	m1(v, "addSubview:", p);
	gInTry[m][0] = keep(p);
	m0(p, "release");
	setStr(p, "setToolTip:", "Click, scroll and drag here, or click and type, to see what the trackpad and keys do.");
	y += 138;
	gInTryL[m] = keep(label(v, R(COL_L - 2, y, COL_W + 4, 17), DBG ? "No event yet" : "Click, scroll or type on the drawing above.",
		11.0, 0, uiTextColor(), 0));
	y = graphS(v, COL_L, y + 20, 34, G_INPUT, 2, 2, -4, -4);
	label(v, R(COL_L - 2, y - 4, COL_W + 4, 13), DBG ? "Events per 2 s: mouse blue, key orange (dashed)" :
		"Clicks and scrolls blue, keys orange (dashed)", 10.0, 0, uiSecondaryColor(), 0);
	endCard(v, y + 12);
	CGFloat y2 = 6;
	if (inHas(IN_TP, "Resolution")) {
		y2 = section(v, COL_R, 6, "Pointer speed", PI_TRACKPAD);
		p = mRect(m0(C("Acer5920GTry"), "alloc"), "initWithFrame:", R(COL_R, y2 + 2, COL_W, 50));
		m1(v, "addSubview:", p);
		gInTry[m][1] = keep(p);
		setStr(p, "setToolTip:", "Shows how far the pointer travels at the chosen Pointer speed.");
		m0(p, "release");
		y2 += 56;
		wrapped(v, R(COL_R - 2, y2, COL_W + 4, 30), DBG ? "Resolution steps \xC3\x97 2, 1.4, 1, 0.7, 0.5: pointer travel for one "
			"finger movement (blue)" : "Pointer travel (orange) for one finger movement (blue).");
		y2 += 32;
		endCard(v, y2);
		y2 += 10;
	}
	y2 = section(v, COL_R, y2, "Scroll direction", PI_TRACKPAD);
	p = mRect(m0(C("Acer5920GTry"), "alloc"), "initWithFrame:", R(COL_R, y2 + 2, COL_W, 50));
	m1(v, "addSubview:", p);
	gInTry[m][2] = keep(p);
	setStr(p, "setToolTip:", "Shows which way the page moves when two fingers slide down.");
	m0(p, "release");
	y2 += 56;
	gInScrL[m] = keep(wrapped(v, R(COL_R - 2, y2, COL_W + 4, 30), ""));
	inScrCaption();
	endCard(v, y2 + 32);
}

/* ---- building */
static id inPopRow(id v, CGFloat x, CGFloat y, const char *name, const char **items, int n, const char *action) {
	CGFloat lw = DBG && strlen(name) > 18 ? 170 : 132;   /* pass 3: Debug's long key names (MultiFingerHorizontalDivisor) were cut */
	id l = keep(label(v, R(x - 2, y + 4, lw, 17), DBG ? name : rowName(name), DBG ? 10.0 : 12.0, 0, uiTextColor(), 0));   /* shots7f P24 */
	if (DBG)
		setStr(l, "setToolTip:", name);
	return rowLbl(popup(v, R(x + lw - 2, y, COL_W - lw + 4, 24), items, n, action, 0), l);
}
static const char *inTip(const char *tip, const char *key, char *b, size_t n) {
	char pat[80];
	const char *a, *e;
	if (DBG || !key)
		return tip;
	snprintf(pat, sizeof(pat), " (%s", key);
	a = strstr(tip, pat);
	e = a ? strchr(a, ')') : 0;
	if (!a || !e)
		return tip;
	const char *k = a + strlen(pat);                 /* ")" or ": more words)" */
	if (*k == ':' && k[1] == ' ')
		snprintf(b, n, "%.*s (%.*s)%s", (int)(a - tip), tip, (int)(e - k - 2), k + 2, e + 1);
	else if (k == e)
		snprintf(b, n, "%.*s%s", (int)(a - tip), tip, e + 1);
	else
		return tip;
	return b;
}
static CGFloat inRows(id v, int page, int col, CGFloat y) {
	CGFloat x = col ? COL_R : COL_L;              /* col 2: the right column again, below col 1 (review 2) */
	int open = 0;
	for (int i = 0; i < IN_ROWS; i++) {
		const InRow *r = &kInRows[i];
		if (r->page != page || r->col != col)
			continue;
		if (r->ui == 'h') {                          /* a heading only when a row under it is there */
			int any = 0;
			for (int j = i + 1; j < IN_ROWS && kInRows[j].ui != 'h' && kInRows[j].page == page && kInRows[j].col == col; j++)
				any |= inShow(&kInRows[j]) && (kInRows[j].ui != 'C' || strcmp(kInRows[j].key, "LogScanCodes") || DBG);
			if (any) {
				y = section(v, x, open ? y + 10 : y, r->name, r->dev == IN_KB ? PI_KEYBOARD : PI_TRACKPAD);
				open = 1;
			}
			continue;
		}
		if (!inShow(r) || (!strcmp(r->key, "LogScanCodes") && !DBG))
			continue;
		const char *nm = DBG ? r->key : r->name;
		id c;
		if (r->ui == 'c' || r->ui == 'C') {
			c = check(v, R(x - 2, y + 2, COL_W, 18), nm, "inCheck:", 0);
			y += 22;
		} else if (r->ui == 'F') {                   /* voodoo1 */
			int f[4], n = inForce(f);
			const char *it[4];
			for (int k = 0; k < n; k++) it[k] = DBG ? kInForce[f[k]].d : kInForce[f[k]].n;
			c = inPopRow(v, x, y, nm, it, n, "inPop:");
			y += 28;
		} else if (r->ui == 'r') {
			const char *it[5];
			for (int k = 0; k < 5; k++) it[k] = kInRelName[r->set][k];
			c = inPopRow(v, x, y, nm, it, 5, "inPop:");
			y += 28;                                 /* review 2: pop-ups 28 apart, as the other tabs */
		} else {
			char t[7][24];
			const char *it[7];
			for (int k = 0; k < 7; k++) {
				int ms = kInMs[r->set][k];
				if (!ms) snprintf(t[k], sizeof t[k], "Off");
				else snprintf(t[k], sizeof t[k], "%g s", ms / 1000.0);   /* r1: seconds throughout */
				it[k] = t[k];
			}
			c = inPopRow(v, x, y, nm, it, 7, "inPop:");
			y += 28;
		}
		if (r->tip) {                              /* UI round 1: the driver's key name is for Debug view */
			char tb[260];
			setStr(c, "setToolTip:", inTip(r->tip, r->key, tb, sizeof(tb)));
		}
		inAdd(c, r->dev, r->ui, r->kind, r->key, r->set);
	}
	return open ? y : -1;
}
static void inPageTrackpad(id v) {
	CGFloat y = inRows(v, 0, 0, 6);
	if (y < 0) y = 6;
	endCard(v, y);
	CGFloat y2 = inRows(v, 0, 1, 6);
	if (y2 < 0) y2 = 6;
	id b = button(v, R(COL_R - 6, y2 + 2, 180, 26), "Restore Trackpad Defaults", "inReset:", IN_TP);
	setStr(b, "setToolTip:", "Puts back every trackpad setting changed here, as the laptop\xE2\x80\x99s profile had it.");
	endCard(v, y2 + 30);
}
static CGFloat inSwipes(id v, CGFloat x, CGFloat y2) {   /* c24: what three-finger swipes do: on the older Trackpad page, or with Scrolling */
	if (gInCls[IN_KB] && inHas(IN_KB, "ActionSwipeLeft")) {
		int m = inView();
		static const char *lr[4] = {"Follow Trackpad settings", "Switch spaces", "Back / Forward", "Off"};   /* review 2: shorter, */
		static const char *ud[3] = {"Follow Trackpad settings", "Mission Control", "Off"};                  /* were cut */
		if (liveDarwin() < 11)
			ud[1] = "Expos\xC3\xA9";
		if (x == COL_L) y2 = section(v, x, y2, "Three-finger swipes", PI_TRACKPAD);
		if (liveDarwin() < 11)
			lr[0] = ud[0] = "Laptop default";            /* review 2: "As the laptop profile has it" was cut */
		gInSwLR[m] = keep(inPopRow(v, x, y2, "Swipe left / right", lr, 4, "inSwipe:"));
		setStr(gInSwLR[m], "setToolTip:", "What a three-finger swipe left or right does: change desktop, or go back and forward.");
		y2 += 28;
		gInSwUD[m] = keep(inPopRow(v, x, y2, "Swipe up / down", ud, 3, "inSwipe:"));
		setStr(gInSwUD[m], "setToolTip:", "What a three-finger swipe up or down does, such as showing all open windows.");
		y2 += 28;
		if (x == COL_L) endCard(v, y2);
	}
	return y2;
}
static void inPageScroll(id v) {
	CGFloat y = inRows(v, 1, 0, 6);
	if (y > 0) endCard(v, y);
	CGFloat y2 = inRows(v, 1, 1, 6);
	if (tp7Multi()) {                              /* c24: otherwise they are on the Trackpad page itself */
		if (y2 < 0 && gInCls[IN_KB] && inHas(IN_KB, "ActionSwipeLeft"))
			y2 = section(v, COL_R, 6, "Three-finger swipes", PI_TRACKPAD);
		y2 = inSwipes(v, COL_R, y2);
	}
	/* review 2: the 4-way button's rows (col 2) under the swipes, so the swipe pop-ups stay in the swipes' card */
	CGFloat y3 = inRows(v, 1, 2, y2 > 0 ? y2 + 10 : 6);
	if (y3 > 0) endCard(v, y3);
	else if (y2 > 0) endCard(v, y2);
}
static void inStrip(id self, SEL _cmd, id sender) {   /* ui7m-b */
	if (!responds(sender, "indexOfSelectedItem") || !gInCls[IN_TP])
		return;
	int k = (int)mGetLong(sender, "indexOfSelectedItem");
	if (k < 0 || k > 2)
		return;
	int kr = mon_drv_set(gInCls[IN_TP], "ExtButtonMode", 'n', k - 1, 0, 1);
	resultAct(kr, k == 2 ? "Touch strip: media keys." : k == 1 ? "Touch strip: scrolling." : "Touch strip: standard.",
		"The touch strip");
}
static void inPageKeyboard(id v) {
	int m = inView();
	id b = 0;
	if (gInPart != 2) {                            /* ui7j: part 2 (the key map) goes in Keyboard: Advanced */
	CGFloat y = inRows(v, 2, 0, 6);
	if (y < 0) y = 6;
	if (gInCls[IN_TP] && inHas(IN_TP, "ExtButtonMode")) {   /* ui7m-b: the touch strip and scroll button (5920G driver builds) */
		static const char *const sm[3] = {"Standard", "Scroll", "Media keys"};
		long long cur = -1;
		mon_drv_get(gInCls[IN_TP], "ExtButtonMode", &cur);
		id p = popupRow(v, COL_L, y + 2, "Touch strip", (const char **)sm, 3, "inStrip:", 0);
		mLong(p, "selectItemAtIndex:", cur < -1 || cur > 1 ? 0 : (long)(cur + 1));
		setStr(p, "setToolTip:", "What the lit strip above the keyboard and the 4-way button do: scroll, or play and volume.");
		y += 32;
	}
	b = button(v, R(COL_L - 6, y + 2, 150, 26), paneDarwin() >= 22 ? "Keyboard Settings\xE2\x80\xA6" : "Keyboard Preferences\xE2\x80\xA6", "inOpenTrackpad:", 1);
	setStr(b, "setToolTip:", "Opens macOS\xE2\x80\x99s own Keyboard settings.");
	b = button(v, R(COL_L + COL_W + 4 - 126, y + 2, 126, 26), "Restore Defaults", "inReset:", IN_KB);
	setStr(b, "setToolTip:", "Puts back the keyboard settings, the changed keys and the three-finger swipes.");
	endCard(v, y + 30);
	}
	if (gInPart == 1 || !gInCls[IN_KB] || !inHas(IN_KB, "5920G Key Remap"))
		return;
	CGFloat y2 = section(v, COL_R, 6, "Change what a key does", PI_KEYCAP);
	gInLearnBtn[m] = keep(button(v, R(COL_R - 6, y2 - 2, 110, 26), "Choose Key\xE2\x80\xA6", "inLearn:", 0));
	setStr(gInLearnBtn[m], "setToolTip:", "Press this, then the key you want to change. That key is not typed.");
	gInLearnL[m] = keep(label(v, R(COL_R + 106, y2 + 3, COL_W - 106, 17), "", 11.0, 0, uiTextColor(), 0));
	y2 += 28;
	{
		const char *it[IN_MAC];
		for (int k = 0; k < IN_MAC; k++) it[k] = kInMac[k].n;
		gInAs[m] = keep(inPopRow(v, COL_R, y2, "Acts as", it, IN_MAC, "inNoop:"));
		setStr(gInAs[m], "setToolTip:", "The job the chosen key should do from now on.");
		mLong(gInAs[m], "selectItemAtIndex:", 0);
	}
	y2 += 28;
	b = button(v, R(COL_R + COL_W - 104, y2 - 2, 108, 26), "Change Key", "inMapAdd:", 0);
	setStr(b, "setToolTip:", "Gives the chosen key the job picked in Acts as.");
	gInNote[m] = keep(label(v, R(COL_R - 2, y2 + 3, COL_W - 108, 17), "", 10.5, 0, uiSecondaryColor(), 0));
	y2 += 30;
	label(v, R(COL_R - 2, y2 + 4, COL_W, 17), "Changed keys", 11.0, 1, uiTextColor(), 0);
	y2 += 20;
	gInMaps[m] = keep(popup(v, R(COL_R - 2, y2, COL_W + 2, 24), 0, 0, "inNoop:", 0));
	setStr(gInMaps[m], "setToolTip:", "The keys you have changed. Pick one, then Remove, to undo it.");
	y2 += 28;
	b = button(v, R(COL_R - 6, y2 - 2, 110, 26), "Remove", "inMapRemove:", 0);
	setStr(b, "setToolTip:", "Gives the key picked above its usual job back.");
	b = button(v, R(COL_R + 100, y2 - 2, 110, 26), "Remove All", "inMapRemove:", 1);
	setStr(b, "setToolTip:", "Gives every changed key its usual job back.");
	y2 += 28;
	wrapped(v, R(COL_R - 2, y2, COL_W, 44), "A changed key works in every app and is set again each time you log in.");
	endCard(v, y2 + 44);
}
static void inAllRows(id doc, int dev, const char *const *keys, int kind, CGFloat *y, int build) {
	for (int i = 0; keys[i]; i++) {
		if (!inHas(dev, keys[i]))
			continue;
		if (build) {
			label(doc, R(14, *y + 3, 330, 17), keys[i], 11.0, 0, uiTextColor(), 0);
			id c;
			if (kind == 'b') {
				c = check(doc, R(350, *y + 1, 22, 18), "", "inCheck:", 0);
				setStr(c, "setToolTip:", "Turns this driver setting on or off at once.");
				inAdd(c, dev, 'c', 'b', keys[i], 0);
			} else {
				c = keep(mRect(m0(C("NSTextField"), "alloc"), "initWithFrame:", R(350, *y, 90, 21)));
				mLong(m0(c, "cell"), "setControlSize:", 1);
				m1(c, "setFont:", mFloat(C("NSFont"), "systemFontOfSize:", 11.0));
				mBool(c, "setEditable:", 1);
				m1(c, "setTarget:", gSelf);
				mSel(c, "setAction:", S("inField:"));
				m1(doc, "addSubview:", c);
				m0(c, "release");
				setStr(c, "setToolTip:", "Type a number and press Return.");
				inAdd(c, dev, 'f', kind, keys[i], 0);
				if (kind == 'l')
					label(doc, R(446, *y + 3, 40, 17), "ms", 11.0, 0, uiSecondaryColor(), 0);
			}
		}
		*y += 24;
	}
}
/* voodoo1 (Voodoo study P1): what the drivers say about themselves, read-only, Debug view only */
static void inFacts(id doc, int dev, CGFloat *y, int build) {
	static const char *const fk[] = {"RM,Version", "RM,Build", "RM,TrackpadInfo", "ALPS Version", "Board ID", "Clickpad", "Trackpoint", "Bus",
		"Intertouch Support", "VoodooInputSupported", "5920G byte timing", "PS2 MUX", 0};
	if (!DBG)
		return;
	const char *cls[2] = {gInCls[dev], dev == IN_KB ? "ApplePS2Controller" : 0};
	for (int c = 0; c < 2 && cls[c]; c++)
		for (int i = 0; fk[i]; i++) {
			char t[160];
			long long n;
			if (mon_drv_get_str(cls[c], fk[i], t, sizeof t)) {
				if (mon_drv_get(cls[c], fk[i], &n))
					continue;
				snprintf(t, sizeof t, !strcmp(fk[i], "ALPS Version") ? "0x%llx" : "%lld", n);
			}
			if (build) {
				label(doc, R(14, *y + 3, 200, 17), fk[i], 11.0, 0, uiSecondaryColor(), 0);
				id l = label(doc, R(220, *y + 3, CONT_W - 26 - 230, 17), t, 11.0, 0, uiTextColor(), 0);
				mLong(m0(l, "cell"), "setLineBreakMode:", 4);
				setStr(l, "setToolTip:", t);
			}
			*y += 20;
		}
}
static void inPageAll(id v) {
	static const char *const *const tl[2][3] = {{kInAllTpN, kInAllTpB, kInAllTpL}, {kInAllKbN, kInAllKbB, kInAllKbL}};
	static const int kd[3] = {'n', 'b', 'l'};
	CGFloat h = 10;
	for (int d = 0; d < 2; d++) {
		if (!gInCls[d] || (gInAllDev >= 0 && d != gInAllDev)) continue;   /* ui7j */
		h += 26;
		inFacts(0, d, &h, 0);
		for (int t = 0; t < 3; t++) inAllRows(0, d, tl[d][t], kd[t], &h, 0);
	}
	h += 10;
	id sv = mRect(m0(C("NSScrollView"), "alloc"), "initWithFrame:", R(4, 0, CONT_W - 8, CONT_H - 38));
	mBool(sv, "setHasVerticalScroller:", 1);
	mBool(sv, "setDrawsBackground:", 0);
	mLong(sv, "setBorderType:", 0);
	id doc = flipView(R(0, 0, CONT_W - 26, h > CONT_H - 38 ? h : CONT_H - 38));
	CGFloat y = 10;
	for (int d = 0; d < 2; d++) {
		if (!gInCls[d] || (gInAllDev >= 0 && d != gInAllDev)) continue;   /* ui7j */
		char t[96];
		snprintf(t, sizeof t, DBG ? "%s (%s)" : "%s", d ? "Keyboard driver" : "Trackpad driver", gInCls[d]);   /* r1 */
		label(doc, R(10, y + 2, 480, 18), t, 12.0, 1, uiTextColor(), 0);
		y += 26;
		inFacts(doc, d, &y, 1);
		for (int k = 0; k < 3; k++) inAllRows(doc, d, tl[d][k], kd[k], &y, 1);
	}
	m1(sv, "setDocumentView:", doc);
	m0(doc, "release");
	m1(v, "addSubview:", sv);
	m0(sv, "release");
}
static void inNoop(id self, SEL _cmd, id sender) {}
static void inTabOld(id v) {                       /* ui7j: before the Keyboard / Trackpad tabs (pane_sub7j.inc) */
	static const char *nm[5] = {"Trackpad", "Scrolling & Swipes", "Keyboard", "All Settings", "Try It"};   /* graphs7b */
	static void (*const pg[5])(id) = {inPageTrackpad, inPageScroll, inPageKeyboard, inPageAll, inPageTry};
	int m = inView(), n = gInCls[IN_TP] ? 5 : 4;      /* Try It where a trackpad driver is loaded */
	CGFloat sw = n == 5 ? 122 : 140, sx = segX(sw, n);
	id seg = mRect(m0(C("NSSegmentedControl"), "alloc"), "initWithFrame:", R(sx, 4, segW(sw, n), 24));
	mLong(seg, "setSegmentCount:", n);
	mLong(m0(seg, "cell"), "setControlSize:", 1);
	m1(seg, "setFont:", mFloat(C("NSFont"), "systemFontOfSize:", 11.0));
	for (int i = 0; i < n; i++) {
		CFStringRef t = CFStringCreateWithCString(0, nm[i], kCFStringEncodingUTF8);
		((void (*)(id, SEL, id, long))objc_msgSend)(seg, S("setLabel:forSegment:"), (id)t, (long)i);
		((void (*)(id, SEL, CGFloat, long))objc_msgSend)(seg, S("setWidth:forSegment:"), sw - SEG_IN, (long)i);
		if (t) CFRelease(t);
	}
	m1(seg, "setTarget:", gSelf);
	mSel(seg, "setAction:", S("inSeg:"));
	m1(v, "addSubview:", seg);
	gInSeg[m] = keep(seg);
	m0(seg, "release");
	gInN[m] = 0;
	for (int k = 0; k < 3; k++)
		gInTry[m][k] = 0;
	gInTryL[m] = gInScrL[m] = 0;
	gInPage[m][4] = 0;
	for (int i = 0; i < n; i++) {
		id p = flipView(R(0, 34, CONT_W, CONT_H - 34));
		pg[i](p);
		m1(v, "addSubview:", p);
		gInPage[m][i] = keep(p);
		m0(p, "release");
	}
	int k = mon_pref_get_int("PaneInputPage", 0, n - 1, 0);
	if (k >= 4)                                    /* tryfix7d: Try It is never the page a pane opens on */
		k = 0;
	mLong(seg, "setSelectedSegment:", k);
	for (int i = 0; i < n; i++)
		mBool(gInPage[m][i], "setHidden:", i != k);
	inSync(m);
}
/* the tab, where a PS/2 trackpad or keyboard driver is loaded (not in a preview of another machine) */
static void tabInput(id v);
static void addInputTab(id tabs, int m) {
	(void)m;
	if (gPreview)
		return;
	inFind();
	if (!gInCls[IN_TP] && !gInCls[IN_KB] && !cap(MON_CAP_HACK))   /* ui7j: the on-screen keys and the BIOS keys too */
		return;
	CFStringRef ident = CFStringCreateWithCString(0, "Input", kCFStringEncodingUTF8);
	id item = m1(m0(C("NSTabViewItem"), "alloc"), "initWithIdentifier:", (id)ident);
	if (ident) CFRelease(ident);
	setStr(item, "setLabel:", gInCls[IN_TP] ? "Keyboard & Trackpad" : "Keyboard");   /* r1; the identifier stays "Input" */
	id cv = flipView(R(0, 0, CONT_W, CONT_H));
	tabInput(cv);
	m1(item, "setView:", cv);
	m0(cv, "release");
	m1(tabs, "addTabViewItem:", item);
	m0(item, "release");
}

/* ---- 3.3.9: brightness fade (ACPIBacklight: how big each step is and how often, live) */
static id gFadePop[3];
static const char *kFadeName[4] = {"Instant", "Quick", "Normal", "Slow"};
static int fadeIdx(void) {
	long long st = 0, st0 = 0, to = 0, to0 = 0;
	if (mon_drv_get("ACPIBacklightPanel", "SmoothStep2", &st) || mon_drv_default("ACPIBacklightPanel", "SmoothStep2", &st0) ||
		mon_drv_get("ACPIBacklightPanel", "SmoothTimeout2", &to) || mon_drv_default("ACPIBacklightPanel", "SmoothTimeout2", &to0))
		return 2;
	if (st >= 0xFFFF) return 0;
	if (st0 > 0 && st > st0) return 1;
	if (to0 > 0 && to > to0) return 3;
	return 2;
}
static void fadePick(id self, SEL _cmd, id sender) {
	long k = mGetLong(sender, "indexOfSelectedItem");
	if (k < 0 || k > 3)
		return;
	for (int i = 0; i < 3; i++) {
		char ks[24], kt[24];
		long long st0 = 0, to0 = 0;
		snprintf(ks, sizeof ks, "SmoothStep%d", i);
		snprintf(kt, sizeof kt, "SmoothTimeout%d", i);
		if (mon_drv_default("ACPIBacklightPanel", ks, &st0) || mon_drv_default("ACPIBacklightPanel", kt, &to0) || st0 < 1 || to0 < 1)
			continue;
		long long st = k == 0 ? 0xFFFF : k == 1 ? st0 * 2 : st0, to = k == 3 ? to0 * 2 : to0;
		mon_drv_set("ACPIBacklightPanel", ks, 'n', st, 0, 1);
		mon_drv_set("ACPIBacklightPanel", kt, 'n', to, 0, 1);
	}
	for (int m = 0; m < 3; m++)
		if (gFadePop[m]) mLong(gFadePop[m], "selectItemAtIndex:", fadeIdx());
}
static CGFloat fadeRow(id v, CGFloat x, CGFloat y) {
	long long t;
	/* bri7e: no fade row while the driver is set directly (RawBrightness goes straight to _BCM; nothing fades) */
	if (gPreview || gSys.tier == MON_TIER_VINTAGE /* as7g */ || mon_bright_via() == 2 ||
		mon_drv_get("ACPIBacklightPanel", "SmoothStep2", &t))
		return y;
	id p = popupRow(v, x, y, "Brightness fade", kFadeName, 4, "fadePick:", 0);
	setStr(p, "setToolTip:", "How the screen moves to a new brightness: Instant jumps, Slow fades gently.");
	mLong(p, "selectItemAtIndex:", fadeIdx());
	gFadePop[inView()] = p;
	return y + 27;
}

/* ---- 3.3.9: the processor name in About This Mac (RestrictEvents revcpu / revcpuname, NVRAM, after a restart) */
static id gCpuName[3];
static void cpuNameSet(id self, SEL _cmd, id sender) {
	int m = 0;
	for (int i = 0; i < 3; i++)
		if (gCpuName[i] && m0(gCpuName[i], "superview") == m0(sender, "superview")) m = i;
	char in[128] = "", nm[52], cmd[700], d[80];
	static char sh[3000];
	id s = gCpuName[m] ? m0(gCpuName[m], "stringValue") : 0;
	if (s) CFStringGetCString((CFStringRef)s, in, sizeof in, kCFStringEncodingUTF8);
	size_t o = 0;
	for (const char *p = in; *p && o < 48; p++) {     /* letters, digits, spaces and . , ( ) @ + - _ only */
		char c = *p;
		if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '.' || c == ',' ||
			c == '(' || c == ')' || c == '@' || c == '+' || c == '-' || c == '_')
			nm[o++] = c;
	}
	while (o && nm[o - 1] == ' ') o--;
	nm[o] = 0;
	if (nm[0])
		snprintf(cmd, sizeof cmd, "/usr/sbin/nvram 4D1FDA02-38C7-4A6A-9CC6-4BCCA8B30102:revcpu=%%01 "
			"\"4D1FDA02-38C7-4A6A-9CC6-4BCCA8B30102:revcpuname=%s\"", nm);
	else
		snprintf(cmd, sizeof cmd, "/usr/sbin/nvram -d 4D1FDA02-38C7-4A6A-9CC6-4BCCA8B30102:revcpu; "
			"/usr/sbin/nvram -d 4D1FDA02-38C7-4A6A-9CC6-4BCCA8B30102:revcpuname");
	if (rtDir(d, sizeof d) && rtPrep(d, cmd) && rtFill(sh, sizeof sh, "( cd /; " RT_SH "; /bin/rm -rf @ ) < /dev/null > /dev/null 2>&1 &", d))
		system(sh);
	else
		c5RmTmp(d);
	setStr(gCpuName[m], "setStringValue:", nm);
}
static CGFloat cpuNameRow(id v, CGFloat x, CGFloat y) {
	if (gPreview || !mon_drv_present("RestrictEvents"))
		return y;
	int m = inView();
	char cur[64];
	mon_nvram_str("4D1FDA02-38C7-4A6A-9CC6-4BCCA8B30102:revcpuname", cur, sizeof cur);
	if (!DBG && !cur[0])                           /* r1: Debug view only, unless a name is set */
		return y;
	label(v, R(x - 2, y + 4, 84, 17), "Name shown", 12.0, 0, uiSecondaryColor(), 0);
	id tf = keep(mRect(m0(C("NSTextField"), "alloc"), "initWithFrame:", R(x + 84, y + 1, COL_W - 84 - 52, 21)));
	mLong(m0(tf, "cell"), "setControlSize:", 1);
	m1(tf, "setFont:", mFloat(C("NSFont"), "systemFontOfSize:", 11.0));
	mBool(tf, "setEditable:", 1);
	setStr(tf, "setStringValue:", cur);
	setStr(tf, "setToolTip:", "The processor name shown in About This Mac. Leave it empty for the real name.");
	m1(v, "addSubview:", tf);
	m0(tf, "release");
	gCpuName[m] = tf;
	setStr(button(v, R(x + COL_W - 52, y - 2, 56, 26), "Set", "cpuNameSet:", 0), "setToolTip:",
		"Saves the name. Asks for your password; it shows after a restart.");
	return y + 24;
}
