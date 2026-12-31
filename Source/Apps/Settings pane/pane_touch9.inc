/* pane_touch9.inc (touch1, 24 Dec 2026): Input > Touchscreen, the settings of the menu app's Touch Assist (tcha1), with the
   XPS pane's names, defaults and order. Included by pane_sub7j.inc. Built only on macOS 26 and only where VoodooI2CHID's
   touchscreen driver is loaded; there is no such page anywhere else. The menu app reads the settings at each touch; after
   Touch Assist was off it notices within about 10 s that it is on again. */
#define TCH_N 12
#define TCH_SCROLL 8
/* tcha2: PermTouch is the menu app's answer: 1 only with a build of that driver that Touch Assist works with */
static int touchHere(void) { return paneDarwin() >= 25 && mon_pref_get_int("PermTouch", 0, 1, 0) && mon_drv_present("VoodooI2CTouchscreenHIDEventDriver"); }
static const struct { const char *key, *title, *tip; int def; } kTch[TCH_N] = {
	{"TouchAssist", "Touch Assist", "Makes the touchscreen easier to use with macOS. Turning it on can take about 10 seconds.", 1},
	{"TouchSnap", "Bigger touch targets", "A tap just beside a button, check box, menu or link lands on it.", 1},
	{"TouchDragFix", "Drag from where your finger lands", "Window, slider and file drags start on what you touched.", 1},
	{"TouchTrail", "Show a touch trail", "Draws a short line behind your finger, so you can see where you touched.", 0},
	{"TouchLabel", "Show names of small buttons", "Small controls and menu bar items show their name above your finger.", 1},
	{"TouchHideCursor", "Hide the pointer while touching", "The pointer comes back when you use the trackpad or a mouse.", 1},
	{"TouchLog", "Record how touches go", "Notes the timing and distance of each touch, never text, names or what is in a window. "
		"Collect Logs includes it.", 1},
	{"TouchQuickTaps", "Separate quick taps", "Two quick taps on neighbouring buttons count as one tap on each.", 1},
	{"TouchScroll", "Scroll with one finger", "Swipe up or down on a page or list to scroll it.", 1},
	{"TouchButtons", "Larger window buttons", "Tap near the red, yellow and green buttons to see bigger ones.", 1},
	{"TouchFlick", "Flick windows to one side", "Flick a window by its title bar and it fills that half of the screen.", 1},
	{"TouchEdges", "Swipe in for the Dock and menu bar", "When they are hidden, swipe in from the edge of the screen to show them.", 1},
};
/* the sliders; 4 is the target size, on its own card */
#define TCH_SIZE 4
static const struct { const char *key, *title, *tip; int lo, hi, step, def; } kTchS[5] = {
	{"TouchScrollSpeed", "Scrolling speed", "At 100 % the page moves exactly with your finger.", 50, 300, 25, 100},
	{"TouchGlide", "Glide", "How far a page keeps moving after you let go.", 0, 200, 25, 100},
	{"TouchIconHold", "Icon menu after", "How long to hold an icon until its menu opens. Move sooner to drag the icon.", 500, 2000, 100, 900},
	{"TouchHold", "Rest before drag", "If your finger rests this long before it moves, it drags instead of scrolling.", 100, 480, 10, 250},
	{"TouchSnapRadius", "Touch target size", "How far beside a button a tap may land and still press it.", 8, 40, 1, 22},
};
static id gTch[3][TCH_N], gTchV[3][5], gTchVt[3][5], gTchHi[3], gTch3[3], gTch3B[3];
static int tchOn(int i) { return mon_pref_get_int(kTch[i].key, 0, 1, kTch[i].def); }
static int tchVal(int i) { return mon_pref_get_int(kTchS[i].key, kTchS[i].lo, kTchS[i].hi, kTchS[i].def); }
static void tchSync(void) {
	int on = tchOn(0);
	for (int m = 0; m < 3; m++) {
		for (int i = 0; i < TCH_N; i++)
			if (gTch[m][i]) {
				mLong(gTch[m][i], "setState:", tchOn(i));
				mBool(gTch[m][i], "setEnabled:", i == 0 || on);
			}
		for (int i = 0; i < 5; i++) {
			if (!gTchV[m][i])
				continue;
			int v = tchVal(i);
			char t[24];
			if (i < 2) snprintf(t, sizeof t, v ? "%d %%" : "Off", v);
			else if (i == 2) snprintf(t, sizeof t, "%d.%d s", v / 1000, v % 1000 / 100);
			else snprintf(t, sizeof t, i == 3 ? "%d ms" : "%d pt", v);
			mDouble(gTchV[m][i], "setDoubleValue:", v);
			mBool(gTchV[m][i], "setEnabled:", on && (i == 2 || tchOn(i == TCH_SIZE ? 1 : TCH_SCROLL)));
			setStr(gTchVt[m][i], "setStringValue:", t);
		}
		if (gTchHi[m]) {
			mLong(gTchHi[m], "selectItemAtIndex:", mon_pref_get_int("TouchHighlight", 0, 2, 1));
			mBool(gTchHi[m], "setEnabled:", on);
		}
		if (gTch3[m]) {                            /* the menu's order is Look Up 1, On-Screen Keyboard 2, Nothing 0 */
			int k = mon_pref_get_int("TouchThreeTap", 0, 2, 1);
			mLong(gTch3[m], "selectItemAtIndex:", k ? k - 1 : 2);
			mBool(gTch3[m], "setEnabled:", on);
			mBool(gTch3B[m], "setEnabled:", on && k == 2);
		}
	}
}
static void tchCheck(id self, SEL _cmd, id sender) {
	long i = mGetLong(sender, "tag");
	if (i < 0 || i >= TCH_N)
		return;
	mon_pref_set_int(kTch[i].key, mGetLong(sender, "state") != 0);
	tchSync();
}
static void tchPop(id self, SEL _cmd, id sender) {     /* tag 0 the highlight, 1 the three-finger tap */
	long k = mGetLong(sender, "indexOfSelectedItem");
	if (k < 0 || k > 2)
		return;
	if (mGetLong(sender, "tag") == 0)
		mon_pref_set_int("TouchHighlight", (int)k);
	else {
		mon_pref_set_int("TouchThreeTap", k == 2 ? 0 : (int)k + 1);
		if (k == 1)
			note("To show the keyboard, tick only Accessibility Keyboard in Accessibility > Shortcut.");
	}
	tchSync();
}
static void tchOpen(id self, SEL _cmd, id sender) {    /* with several ticked, Option-Command-F5 opens a panel instead */
	openUrlStr("x-apple.systempreferences:com.apple.Accessibility-Settings.extension?Shortcut");
}
static void tchSlide(id self, SEL _cmd, id sender) {
	long i = mGetLong(sender, "tag");
	if (i < 0 || i > 4)
		return;
	int s = kTchS[i].step, r = (int)(mGetDouble(sender, "doubleValue") / s + 0.5) * s;
	r = r < kTchS[i].lo ? kTchS[i].lo : r > kTchS[i].hi ? kTchS[i].hi : r;
	if (r != tchVal((int)i))
		mon_pref_set_int(kTchS[i].key, r);
	tchSync();
}
static void tchReset(id self, SEL _cmd, id sender) {   /* all but Touch Assist itself and the touch log */
	for (int i = 1; i < TCH_N; i++)
		if (strcmp(kTch[i].key, "TouchLog"))
			mon_pref_set_int(kTch[i].key, kTch[i].def);
	for (int i = 0; i < 5; i++)
		mon_pref_set_int(kTchS[i].key, kTchS[i].def);
	mon_pref_set_int("TouchHighlight", 1);
	mon_pref_set_int("TouchThreeTap", 1);
	tchSync();
	note("The touch settings are back to how they came.");
}
static CGFloat tchSwRow(id v, CGFloat x, CGFloat y, int i) {
	int m = gU - gUIs;
	gTch[m][i] = keep(check(v, R(x - 2, y + 2, COL_W, 18), kTch[i].title, "tchCheck:", i));
	setStr(gTch[m][i], "setToolTip:", kTch[i].tip);
	return y + 24;
}
static CGFloat tchSlRow(id v, CGFloat x, CGFloat y, int i) {
	int m = gU - gUIs;
	setStr(label(v, R(x - 2, y + 4, 104, 17), rowName(kTchS[i].title), 12.0, 0, uiRowLabelColor(), 0), "setToolTip:", kTchS[i].tip);
	gTchV[m][i] = slider(v, R(x + 108, y + 3, COL_W - 108 - 50, 19), kTchS[i].lo, kTchS[i].hi, "tchSlide:", i, 1);
	setStr(gTchV[m][i], "setToolTip:", kTchS[i].tip);
	if (responds(gTchV[m][i], "setAccessibilityLabel:"))
		setStr(gTchV[m][i], "setAccessibilityLabel:", kTchS[i].title);
	gTchVt[m][i] = keep(label(v, R(x + COL_W - 46, y + 4, 46, 17), "", 11.0, 0, uiSecondaryColor(), 2));
	return y + 26;
}
static void touchPage(id v) {
	static const char *hi[] = {"None", "Subtle", "Blue"}, *t3[] = {"Look Up", "On-Screen Keyboard", "Nothing"};
	int m = gU - gUIs;
	CGFloat y = section(v, COL_L, 6, "Touch Assist", PI_TRACKPAD);
	for (int i = 0; i < TCH_SCROLL; i++)
		if (i < 6 || DBG)                          /* the touch log and Separate quick taps: Debug view */
			y = tchSwRow(v, COL_L, y, i);
	gTchHi[m] = popupRow(v, COL_L, y, "Touch highlight", hi, 3, "tchPop:", 0);
	setStr(gTchHi[m], "setToolTip:", "Shades the control under your finger while you touch it.");
	y = tchSlRow(v, COL_L, y + 28, TCH_SIZE);
	setStr(button(v, R(COL_L - 6, y + 2, 170, 26), "Reset Touch Settings", "tchReset:", 0), "setToolTip:",
		"Puts Touch Assist, scrolling, windows and icons back to how they came.");
	endCard(v, y + 32);
	y = section(v, COL_R, 6, "Scrolling & Gestures", PI_SLIDERS);
	y = tchSwRow(v, COL_R, y, TCH_SCROLL);
	y = tchSlRow(v, COL_R, y, 0);
	y = tchSlRow(v, COL_R, y, 1);
	if (DBG)
		y = tchSlRow(v, COL_R, y, 3);
	gTch3[m] = popupRow(v, COL_R, y, "Three-finger tap", t3, 3, "tchPop:", 1);
	setStr(gTch3[m], "setToolTip:", "Tap a word with three fingers to look it up, or show the keyboard instead. Three-finger swipes stay as they are.");
	gTch3B[m] = keep(button(v, R(COL_R - 6, y + 28, 216, 26), "Open Accessibility Shortcut\xE2\x80\xA6", "tchOpen:", 0));
	setStr(gTch3B[m], "setToolTip:", "With only Accessibility Keyboard ticked there, a three-finger tap shows and hides the keyboard.");
	endCard(v, y + 58);
	y = section(v, COL_R, y + 68, "Windows & Icons", PI_LAYERS);
	for (int i = TCH_SCROLL + 1; i < TCH_N; i++)
		y = tchSwRow(v, COL_R, y, i);
	y = tchSlRow(v, COL_R, y, 2);
	endCard(v, y);
	tchSync();
}
