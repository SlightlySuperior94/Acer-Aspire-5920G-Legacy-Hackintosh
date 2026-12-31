/* mon_podsbar.inc (podsbar1, on request; "the menu bar icon to VERY CLOSELY
   match actual examples on macOS of the AirPods Pro 3").
   Its own status item while AirPods are connected (PodsState.link 2, 4 or 5; kept 10 s through 1 / 3 so it does not
   flicker), on 10.4 - 10.14 only: from 10.15 macOS has its own AirPods menu and the app does not talk to them there.
   Layout copied from the owner's own Tahoe screenshots (16 Dec, AirPods Pro 3, Sound menu with the AirPods row
   open): Sound with its volume slider; the AirPods row (blue round icon, name, "buds 100%  case 46%"); Listening Mode
   as a checked list with each mode's icon (Off only where the AirPods allow it, Adaptive only where they have it);
   the Adaptive level under it while Adaptive is on; Conversation Awareness Off / On; the other-device line with Use Them Here;
   Disconnect; "<name> Preferences..." (the pane) and "Sound Preferences...". 10.4 (no views in menus): plain items.
   Nothing polls: the app's 1 s tick reads pods_get (a copy) and touches the menu only when a shown value changed;
   the volume is read when the menu opens. Included from mon_readitems.inc after mon_istat.inc. */

#define PB_W ((CGFloat)ROW_W)                      /* r1: grows with the menu font, as the main menu */
static struct {
	id si, menu;
	id rowIt, rowIv, rowName, rowSub, rowTxt;
	id volHdr, volIt, volSl, volSub, volLv[5];
	id lmHdr, mode[5], caHdr, caOff, caOn;
	id othSep, othIt, takeIt, sigIt, setIt;
	int open;
	unsigned hash;
	double seen;
} gPb;

/* ---- the AirPods Pro glyph, measured from the owner's Tahoe menu bar shot (AirPods Pro 3, 2x): two buds 17.3 x 13 pt
   facing each other. Each: a solid head with a small dark sensor dot, the ear tip on the OUTER side as a half-tone disc
   with a dark centre, a thin gap between tip and head, and a short straight stem under the head's inner half.
   s = 1 is the menu bar size (crisp at 1x and 2x); oy is the glyph's bottom. */
static void pbOval(CGFloat cx, CGFloat cy, CGFloat r, id path) {
	NSRect o = {{cx - r, cy - r}, {2 * r, 2 * r}};
	((void (*)(id, SEL, NSRect))objc_msgSend)(path, S("appendBezierPathWithOvalInRect:"), o);
}
static void pbBud(CGFloat ox, CGFloat oy, CGFloat s, int mirror, id c) {
#define PX(x) (mirror ? ox + (17.3 - (x)) * s : ox + (x) * s)
#define PY(y) (oy + (y) * s)
	CGFloat tx = PX(2.3), ty = PY(7.8), tr = 2.05 * s;
	m0(C("NSGraphicsContext"), "saveGraphicsState");
	id clip = m0(C("NSBezierPath"), "bezierPath");     /* everything but the gap round the tip and the sensor dot */
	NSRect all = {{ox - 2 * s, oy - 2 * s}, {22 * s, 18 * s}};
	((void (*)(id, SEL, NSRect))objc_msgSend)(clip, S("appendBezierPathWithRect:"), all);
	pbOval(tx, ty, tr + 0.6 * s, clip);
	pbOval(PX(6.4), PY(10.95), 0.55 * s, clip);
	mLong(clip, "setWindingRule:", 1);              /* NSEvenOddWindingRule */
	m0(clip, "addClip");
	id head = m0(C("NSBezierPath"), "bezierPath");
	pbOval(PX(5.0), PY(9.6), 2.95 * s, head);         /* the head */
	rdFill(head, c);
	rdFill(rdRound(mirror ? PX(5.95) : PX(3.1), PY(0.2), 2.85 * s, 5.85 * s, 0.75 * s), c);   /* the stem, a hair below */
	m0(C("NSGraphicsContext"), "restoreGraphicsState");
	m0(C("NSGraphicsContext"), "saveGraphicsState");
	clip = m0(C("NSBezierPath"), "bezierPath");        /* the tip, half-tone, with its dark centre */
	((void (*)(id, SEL, NSRect))objc_msgSend)(clip, S("appendBezierPathWithRect:"), all);
	pbOval(tx, ty, 0.55 * s, clip);
	mLong(clip, "setWindingRule:", 1);
	m0(clip, "addClip");
	id tip = m0(C("NSBezierPath"), "bezierPath");
	pbOval(tx, ty, tr, tip);
	rdFill(tip, rdAlpha(c, 0.5));
	m0(C("NSGraphicsContext"), "restoreGraphicsState");
#undef PX
#undef PY
}
static void pbGlyph(CGFloat ox, CGFloat oy, CGFloat s, id c) {
	pbBud(ox, oy, s, 0, c);
	pbBud(ox, oy, s, 1, c);
}
static id pbGlyphImage(id c) {                     /* +1: the menu bar image, 20 x 22, buds from 4.5 to 17.5 pt */
	NSSize sz = {20.0, 22.0};
	id img = ((id (*)(id, SEL, NSSize))objc_msgSend)(m0(C("NSImage"), "alloc"), S("initWithSize:"), sz);
	MonHi hi;
	mon_hi_begin(&hi, img);
	do {
		pbGlyph(1.35, 4.5, 1.0, c);
	} while (mon_hi_next(&hi));
	return img;
}

/* ---- the AirPods row: blue round icon, name, "buds 100%  case 46%" ---- */
static void pbText(CGFloat x, CGFloat y, const char *s, CGFloat size, id colour, CGFloat *end) {
	id f = mFloat(C("NSFont"), "systemFontOfSize:", size), keep = rdInk;
	rdInk = colour;
	CGFloat w = rdText(x, y, s, f, 0);
	rdInk = keep;
	if (end) *end = x + w;
}
static id pbIconImage(void) {                      /* +1: 26 pt */
	MonHi hi;
	id img = isImgNew(26, 26, &hi);
	do {
		NSRect o = {{0.5, 0.5}, {25, 25}};
		rdFill(((id (*)(id, SEL, NSRect))objc_msgSend)(C("NSBezierPath"), S("bezierPathWithOvalInRect:"), o), isBlue());
		pbGlyph(13 - 17.3 * 0.82 / 2, 13 - 13 * 0.82 / 2, 0.82, grey(1.0));
	} while (mon_hi_next(&hi));
	return img;
}
static CGFloat pbBolt(CGFloat x, id c) {           /* a drawn bolt (no font has one on 10.5) */
	id bp = m0(C("NSBezierPath"), "bezierPath");
	rdMove(bp, x + 4.2, 13, 0); rdMove(bp, x, 6.6, 1); rdMove(bp, x + 2.6, 6.6, 1);
	rdMove(bp, x + 1.6, 1.5, 1); rdMove(bp, x + 5.8, 8.2, 1); rdMove(bp, x + 3.2, 8.2, 1);
	m0(bp, "closePath");
	rdFill(bp, c);
	return x + 6;
}
static id pbLevelsImage(const PodsState *p) {      /* +1: the second line, 200 x 15 */
	MonHi hi;
	id img = isImgNew(200, 15, &hi), g = rdAlpha(rdInk, 0.55);
	do {
		CGFloat x = 0;
		char t[24];
		int l = p->batt[0], r = p->batt[1];
		if (l >= 0 || r >= 0) {
			pbGlyph(x, 2.5, 0.62, g);
			x += 13;
			if (l >= 0 && r >= 0 && l != r) snprintf(t, sizeof(t), "L %d%%  R %d%%", l, r);
			else snprintf(t, sizeof(t), "%d%%", l >= 0 ? l : r);
			pbText(x, 0.5, t, 11, g, &x);
			if (p->chg[0] == 1 || p->chg[1] == 1) x = pbBolt(x + 2, g);
			x += 10;
		}
		if (p->batt[2] >= 0) {
			rdFill(rdRound(x, 3.5, 11, 7.5, 2.0), g);   /* the case */
			rdFill(rdRound(x, 8.6, 11, 0.8, 0), isClassic() || !rdDark() ? grey(1.0) : grey(0.15));   /* its lid line */
			x += 15;
			snprintf(t, sizeof(t), "%d%%", p->batt[2]);
			pbText(x, 0.5, t, 11, g, &x);
			if (p->chg[2] == 1) pbBolt(x + 2, g);
		}
	} while (mon_hi_next(&hi));
	return img;
}

/* ---- rows ---- */
static id pbRow(CGFloat h) {
	id v = mRect(m0(C("NSView"), "alloc"), "initWithFrame:", R(0, 0, PB_W, h));
	mLong(v, "setAutoresizingMask:", 2);
	return v;
}
static id pbHeader(id m, const char *t) {          /* Tahoe's grey section title */
#ifdef __i386__
	if (gClassic) {
		id it = addItem(m, t, 0, 0);
		mBool(it, "setEnabled:", 0);
		return it;
	}
#endif
	id v = pbRow(20);
	label(v, R(INSET_L - 2, 2, PB_W - INSET_L - INSET_R, 15), t, mFloat(C("NSFont"), "boldSystemFontOfSize:", 11.0), tgrey(0.5), 0);
	addViewItem(m, v);
	return gLastViewItem;
}
static id pbIconItem(id m, const char *t, const char *act, long tag, int icon) {
	id it = addItem(m, t, act, tag);
	if (icon >= 0) {
		id ic = (id)mon_icon_image(icon, 16.0, 0.0);
		if (ic) { m1(it, "setImage:", ic); m0(ic, "release"); }
	}
	return it;
}

static void pbBuildTail(id m);
#ifdef __i386__
static void pbBuildClassic(id m) {                 /* 10.4: the row as text, Volume as a submenu of levels */
		gPb.rowTxt = addItem(m, "AirPods", 0, 0);
		mBool(gPb.rowTxt, "setEnabled:", 0);
		m1(gPb.rowTxt, "setToolTip:", ns("The charge of each AirPod and of the case."));
		gPb.volSub = newMenu("Volume");
		for (int i = 0; i < 5; i++) {
			char t[16];
			snprintf(t, sizeof(t), "%d %%", i * 25);
			gPb.volLv[i] = addItem(gPb.volSub, t, "pbVolLv:", i * 25);
		}
		gPb.volIt = addItem(m, "Volume", 0, 0);
		m1(gPb.volIt, "setToolTip:", ns("How loud the AirPods play."));
		m1(gPb.volIt, "setSubmenu:", gPb.volSub);
		m0(gPb.volSub, "release");
		pbBuildTail(m);
}
#endif
static void pbBuild(void) {
	id m = gPb.menu;
#ifdef __i386__
	if (gClassic) { pbBuildClassic(m); return; }
#endif
	{
		gPb.volHdr = pbHeader(m, "Sound");
		id v = pbRow(26);
		gPb.volSl = mRect(m0(C("NSSlider"), "alloc"), "initWithFrame:", R(INSET_L - 2, 2, PB_W - INSET_L - INSET_R + 2, 22));
		((void (*)(id, SEL, double))objc_msgSend)(gPb.volSl, S("setMinValue:"), 0.0);
		((void (*)(id, SEL, double))objc_msgSend)(gPb.volSl, S("setMaxValue:"), 100.0);
		mBool(gPb.volSl, "setContinuous:", 1);
		m1(gPb.volSl, "setToolTip:", ns("How loud the AirPods play."));
		m1(gPb.volSl, "setTarget:", gTarget);
		((void (*)(id, SEL, SEL))objc_msgSend)(gPb.volSl, S("setAction:"), S("pbVol:"));
		mLong(gPb.volSl, "setAutoresizingMask:", 2);
		m1(v, "addSubview:", gPb.volSl);
		m0(gPb.volSl, "release");
		addViewItem(m, v);
		gPb.volIt = gLastViewItem;
		addSeparator(m);
		v = pbRow(40);                             /* the AirPods row */
		gPb.rowIv = mRect(m0(C("NSImageView"), "alloc"), "initWithFrame:", R(INSET_L - 4, 7, 26, 26));
		id ic = pbIconImage();
		m1(gPb.rowIv, "setImage:", ic);
		m0(ic, "release");
		mLong(gPb.rowIv, "setImageScaling:", 2);
		m1(v, "addSubview:", gPb.rowIv);
		m0(gPb.rowIv, "release");
		gPb.rowName = label(v, R(INSET_L + 30, 20, PB_W - INSET_L - 30 - INSET_R, LBL_H), "AirPods",
			mFloat(C("NSFont"), "systemFontOfSize:", FONT_SZ), tgrey(0.0), 0);
		gPb.rowSub = mRect(m0(C("NSImageView"), "alloc"), "initWithFrame:", R(INSET_L + 31, 4, 200, 15));
		mLong(gPb.rowSub, "setImageScaling:", 2);
		mLong(gPb.rowSub, "setImageAlignment:", 4);     /* NSImageAlignLeft */
		m1(v, "addSubview:", gPb.rowSub);
		m0(gPb.rowSub, "release");
		addViewItem(m, v);
		gPb.rowIt = gLastViewItem;
	}
	pbBuildTail(m);
}
static void pbBuildTail(id m) {
	gPb.lmHdr = pbHeader(m, "Listening Mode");
	static const int order[4] = {1, 3, 4, 2};      /* Tahoe's order: Off, Transparency, Adaptive, Noise Cancellation */
	static const char *const mn[5] = {"", "Off", "Noise Cancellation", "Transparency", "Adaptive"};
	static const char *const mt[5] = {"", "No noise control.", "Blocks outside sound.",
		"Lets outside sound in, so you hear what is around you.", "Blocks more or less noise as your surroundings change."};
	for (int i = 0; i < 4; i++) {
		int k = order[i];
		gPb.mode[k] = pbIconItem(m, mn[k], "podsMode:", k, MON_ICON_NC_OFF + k - 1);
		m1(gPb.mode[k], "setToolTip:", ns(mt[k]));
	}
	gPb.caHdr = pbHeader(m, "Conversation Awareness");
	gPb.caOff = addItem(m, "Off", "pbCa:", 0);   /* commands: 1 on, 0 off (the state reads 2 for off) */
	gPb.caOn = addItem(m, "On", "pbCa:", 1);
	m1(gPb.caOff, "setToolTip:", ns("The AirPods keep the volume as it is when you speak."));
	m1(gPb.caOn, "setToolTip:", ns("The AirPods lower the sound when you start to speak."));
	gPb.othSep = m0(C("NSMenuItem"), "separatorItem");
	m1(m, "addItem:", gPb.othSep);
	gPb.othIt = addItem(m, "", 0, 0);
	mBool(gPb.othIt, "setEnabled:", 0);
	gPb.takeIt = addItem(m, "Use Them Here", "pbTake:", 0);
	m1(gPb.takeIt, "setToolTip:", ns("Moves the sound back here from your other device."));
	gPb.sigIt = addItem(m, "", 0, 0);
	mBool(gPb.sigIt, "setEnabled:", 0);
	addSeparator(m);
	id it = addItem(m, "Disconnect", "podsDisc:", 0);
	m1(it, "setToolTip:", ns("Ends the connection. The AirPods stay paired."));
	gPb.setIt = addItem(m, "", "pbPrefs:", 0);     /* pbSync writes the title */
	m1(gPb.setIt, "setToolTip:", ns("Opens the AirPods page of the settings pane."));
	char t[48];
	snprintf(t, sizeof(t), "Sound %s\xE2\x80\xA6", settingsWord());
	it = addItem(m, t, "pbSound:", 0);
	m1(it, "setToolTip:", ns("The system\xE2\x80\x99s own sound output and input choices."));
}

static unsigned pbHash(const PodsState *p) {
	unsigned h = isHash(p->name);
	const int v[] = {p->link, p->batt[0], p->batt[1], p->batt[2], p->chg[0], p->chg[1], p->chg[2], p->mode, p->ca,
		p->allowOff, p->leftMin, p->others, p->otherKind, p->away, p->signal, pods_adaptive(p), rdDark()};
	for (size_t i = 0; i < sizeof(v) / sizeof(v[0]); i++) h = (h ^ (unsigned)v[i]) * 16777619u;
	return h;
}
static void pbSync(const PodsState *p, int force) {
	unsigned h = pbHash(p);
	if (!force && h == gPb.hash) return;
	gPb.hash = h;
	char t[160], a[96];
	const char *nm = p->name[0] ? p->name : "AirPods";
	pods_left_text(p, a, sizeof(a));                /* "About 3 h 10 min left": the row's help tag */
	if (isClassic()) {
		int n = snprintf(t, sizeof(t), "%s", nm);
		static const char *const pn[3] = {"Left", "Right", "Case"};
		for (int i = 0; i < 3; i++)
			if (p->batt[i] >= 0)
				n += snprintf(t + n, sizeof(t) - n, " \xC2\xB7 %s %d %%%s", pn[i], p->batt[i],
					p->chg[i] == 1 ? " (charging)" : "");
		m1(gPb.rowTxt, "setTitle:", ns(t));
	} else {
		m1(gPb.rowName, "setStringValue:", ns(nm));
		id img = pbLevelsImage(p);
		m1(gPb.rowSub, "setImage:", img);
		m0(img, "release");
		m1(gPb.rowName, "setToolTip:", a[0] ? ns(a) : 0);
	}
	snprintf(t, sizeof(t), "%s %s\xE2\x80\xA6", nm, settingsWord());   /* Tahoe: "Your Name's AirPods Pro Settings..." */
	m1(gPb.setIt, "setTitle:", ns(t));
	for (int k = 1; k <= 4; k++) {
		mLong(gPb.mode[k], "setState:", p->mode == k);
		itemHide(gPb.mode[k], !p->mode || (k == 1 && p->allowOff != 1) || (k == 4 && pods_adaptive(p) < 1));
	}
	itemHide(gPb.lmHdr, !p->mode);
	mLong(gPb.caOff, "setState:", p->ca == 2);
	mLong(gPb.caOn, "setState:", p->ca == 1);
	itemHide(gPb.caHdr, p->ca != 1 && p->ca != 2);
	itemHide(gPb.caOff, p->ca != 1 && p->ca != 2);
	itemHide(gPb.caOn, p->ca != 1 && p->ca != 2);
	pods_others_text(p, t, sizeof(t));
	m1(gPb.othIt, "setTitle:", ns(t));
	itemHide(gPb.othIt, !t[0]);
	itemHide(gPb.takeIt, !p->away);
	pods_signal_text(p, a, sizeof(a));
	m1(gPb.sigIt, "setTitle:", ns(a));
	itemHide(gPb.sigIt, !a[0]);
	itemHide(gPb.othSep, !t[0] && !p->away && !a[0]);
}
/* the volume, when the menu opens: shown only while a Bluetooth output (the AirPods) is the sound output */
static void pbVolume(void) {
	AudState a;
	aud_read(&a);
	int ok = a.out.cur >= 0 && a.out.hasVol && a.out.volSettable && aud_is_bt(a.out.dev[a.out.cur]);
	if (ok && gPb.volSl) mLong(gPb.volSl, "setIntValue:", a.out.vol);
	if (ok && gPb.volSub)
		for (int i = 0; i < 5; i++) mLong(gPb.volLv[i], "setState:", (a.out.vol + 12) / 25 == i);
	itemHide(gPb.volHdr, !ok);
	itemHide(gPb.volIt, !ok);
}

/* ---- the status item ---- */
static void pbIcon(void) {
	int tm = flat();                               /* a template on 10.10+ (as the cup): dark menu bar, highlight */
	id img = pbGlyphImage(tm ? grey(0.0) : grey(0.13)), alt = 0;
	if (tm) mBool(img, "setTemplate:", 1);
	else alt = pbGlyphImage(grey(1.0));
	m1(gPb.si, "setImage:", img);
	m1(gPb.si, "setAlternateImage:", alt);
	m0(img, "release");
	if (alt) m0(alt, "release");
}
static void pbShow(int on) {
	if (!on) {
		if (!gPb.si) return;
		if (((BOOL (*)(id, SEL, SEL))objc_msgSend)(gPb.si, S("respondsToSelector:"), S("setVisible:"))) {
			mBool(gPb.si, "setVisible:", 0);       /* 10.12+: it keeps its place */
			return;
		}
		m1(m0(C("NSStatusBar"), "systemStatusBar"), "removeStatusItem:", gPb.si);
		m0(gPb.si, "release");
		gPb.si = 0;
		return;
	}
	if (gPb.si) {
		if (((BOOL (*)(id, SEL, SEL))objc_msgSend)(gPb.si, S("respondsToSelector:"), S("setVisible:")) &&
			((BOOL (*)(id, SEL, SEL))objc_msgSend)(gPb.si, S("respondsToSelector:"), S("isVisible")) &&
			!((BOOL (*)(id, SEL))objc_msgSend)(gPb.si, S("isVisible")))
			mBool(gPb.si, "setVisible:", 1);
		return;
	}
	id si = mFloat(m0(C("NSStatusBar"), "systemStatusBar"), "statusItemWithLength:", -1.0);
	m0(si, "retain");
	if (!((BOOL (*)(id, SEL, SEL))objc_msgSend)(si, S("respondsToSelector:"), S("button")))
		mBool(si, "setHighlightMode:", 1);
	if (((BOOL (*)(id, SEL, SEL))objc_msgSend)(si, S("respondsToSelector:"), S("setAutosaveName:")))
		m1(si, "setAutosaveName:", ns("AspireSMC.pods"));
	if (((BOOL (*)(id, SEL, SEL))objc_msgSend)(si, S("respondsToSelector:"), S("setToolTip:")))
		m1(si, "setToolTip:", ns("AirPods"));
	if (!gPb.menu) {
		gPb.menu = newMenu("AirPods");
		m1(gPb.menu, "setDelegate:", gTarget);
		pbBuild();
	}
	m1(si, "setMenu:", gPb.menu);
	gPb.si = si;
	gPb.hash = 0;
	pbIcon();
}
/* from tick(), once a second */
static void pbApply(void) {
	PodsState p;
	if (darwinMajor() > 18 || !rdBoolPref("MenuPodsItem", 1)) { pbShow(0); return; }
	pods_get(&p);
	double now = CFAbsoluteTimeGetCurrent();
	int on = p.link == 2 || p.link == 4 || p.link == 5;
	if (on) gPb.seen = now;
	else if ((p.link == 1 || p.link == 3) && gPb.si && now - gPb.seen < 10.0) on = 1;
	pbShow(on);
	if (on) pbSync(&p, 0);
}
static int pbMenuEvent(id menu, SEL sel) {
	if (!menu || menu != gPb.menu) return 0;
	if (sel == S("menuWillOpen:")) { gPb.open = 1; return 1; }
	PodsState p;
	pods_get(&p);
	pbSync(&p, 1);
	pbVolume();
	return 1;
}
static void pbMenuClosed(id menu) {
	if (menu && menu == gPb.menu) gPb.open = 0;
}

/* ---- actions ---- */
static void aPbVol(id self, SEL _c, id sender) { aud_set_volume(0, (int)mGetLong(sender, "intValue")); }
static void aPbVolLv(id self, SEL _c, id sender) { aud_set_volume(0, (int)mGetLong(sender, "tag")); pbVolume(); }
static void aPbCa(id self, SEL _c, id sender) { pods_send(PODS_CMD_CA, (int)mGetLong(sender, "tag")); }
static void aPrefs(id self, SEL _c, id sender);
static void aPbPrefs(id self, SEL _c, id sender) {   /* the pane opens on its AirPods tab (PaneOpen hook) */
	mon_pref_set_str("PaneOpen", "airpods");
	aPrefs(self, _c, sender);
}
static void aPbTake(id self, SEL _c, id sender) { pods_send(PODS_CMD_TAKEBACK, 0); }
static void aPbSound(id self, SEL _c, id sender) {
	if (!mB1(m0(C("NSWorkspace"), "sharedWorkspace"), "openFile:", ns("/System/Library/PreferencePanes/Sound.prefPane")))
		NSBeep();
}
