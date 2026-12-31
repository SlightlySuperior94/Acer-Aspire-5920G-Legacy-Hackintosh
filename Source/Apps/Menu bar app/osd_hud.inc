/* osd_hud.inc - the on-screen displays (OSD / HUD) of AspireSMC, XPSSMC and LegacySMC. One file, included by each menu
 * bar app's mon_app.c where its own OSD code used to be (10 Dec 2026, on request).
 *
 * Every display looks like the brightness / volume HUD of the OS X / macOS it runs on, drawn from scratch (no Apple
 * artwork is copied or loaded):
 *   look 0  10.4 - 10.9   the grey translucent rounded square low in the middle, white symbol, 16 white squares
 *   look 1  10.10 - 10.15 the frosted square (light, or dark with the dark menu bar / Dark Mode), 16 thin blocks
 *   look 2  11 - 15       the frosted square with bigger corners and one rounded bar cut into 16 segments
 *   look 3  26 Tahoe      a Liquid Glass panel at the top right under the menu bar: symbol in a circle, title, slider
 * Light / Dark is read each time a display opens (10.10 - 10.13: the dark menu bar setting; 10.14+: the app's
 * appearance), so a change of mode needs no restart. Symbols are drawn at the screen's pixel density (Retina sharp).
 * Increase Contrast adds an edge, Reduce Motion drops the slide (10.12+), Reduce Transparency is the system's own.
 *
 * Nothing runs while no display is up: one one-shot timer per display; 10.5 and later fade with Core Animation, 10.4
 * fades with a 30 ms timer for half a second. No power assertions.
 *
 * The app provides before the #include: id/SEL/CGFloat/NSRect types, objc_msgSend, objc_msgSend_stret, sel_registerName,
 * objc_getClass, darwinMajor(), mon_pref_get_int(), mon_icon_image() and the MON_ICON_* list (mon_draw.h), and the
 * CFRunLoop timer calls. It registers the view class "AcerOSDView" with drawRect: = osdDraw.
 * It calls: osdShow(icon, level, text), osdShowSub(icon, level, title, subtitle), osdPresentCard(secs) (with
 * gHudCardDraw set), and reads gOsdState / gOsdUntil / gQuietUntil.
 * Preferences: ShowOSD (0 off), OsdLook (0 automatic, 1 - 4 force look 0 - 3, for testing on one machine).
 */

/* symbols the shared mon_draw.c does not have (drawn here as vectors) */
enum { HUD_G_CAPS_ON = 0x100, HUD_G_CAPS_OFF, HUD_G_KBD, HUD_G_KBD_OFF, HUD_G_CUP, HUD_G_CUP_OFF, HUD_G_WIFI_OFF,
	HUD_G_BT_OFF, HUD_G_SCROLL, HUD_G_MEDIA, HUD_G_TOUCHPAD, HUD_G_TOUCHPAD_OFF, HUD_G_BT, HUD_G_LAST,
	HUD_G_BATT = 0x200 /* + 0 - 16 filled, 17 = no level: full */,
	HUD_G_PODS = 0x300 /* + family * 2 (+ 1: its case); families: */ };
enum { HUD_PODS_LONG, HUD_PODS_MID, HUD_PODS_PRO, HUD_PODS_MAX };   /* AirPods 1-2; 3, 4, 5; Pro 1-3; Max */

#ifdef __i386__
extern double objc_msgSend_fpret(id self, SEL op, ...);
#define HUD_FP objc_msgSend_fpret
#else
#define HUD_FP objc_msgSend
#endif
extern void CFRunLoopTimerInvalidate(CFRunLoopTimerRef timer);

static SEL hS(const char *n) { return sel_registerName(n); }
static id hC(const char *n) { return objc_getClass(n); }
static id h0(id o, const char *s) { return o ? ((id (*)(id, SEL))objc_msgSend)(o, hS(s)) : 0; }
static id h1(id o, const char *s, id a) { return o ? ((id (*)(id, SEL, id))objc_msgSend)(o, hS(s), a) : 0; }
static void hB(id o, const char *s, BOOL v) { if (o) ((void (*)(id, SEL, BOOL))objc_msgSend)(o, hS(s), v); }
static void hL(id o, const char *s, long v) { if (o) ((void (*)(id, SEL, long))objc_msgSend)(o, hS(s), v); }
static void hF(id o, const char *s, CGFloat v) { if (o) ((void (*)(id, SEL, CGFloat))objc_msgSend)(o, hS(s), v); }
static void hD(id o, const char *s, double v) { if (o) ((void (*)(id, SEL, double))objc_msgSend)(o, hS(s), v); }
static double hGetF(id o, const char *s) { return o ? ((double (*)(id, SEL))HUD_FP)(o, hS(s)) : 0.0; }
static int hResp(id o, const char *s) { return o && ((BOOL (*)(id, SEL, SEL))objc_msgSend)(o, hS("respondsToSelector:"), hS(s)); }
static NSRect hR(CGFloat x, CGFloat y, CGFloat w, CGFloat h) { NSRect r = {{x, y}, {w, h}}; return r; }
static NSPoint hP(CGFloat x, CGFloat y) { NSPoint p = {x, y}; return p; }
static id hStr(const char *s) { return ((id (*)(id, SEL, const char *))objc_msgSend)(hC("NSString"), hS("stringWithUTF8String:"), s ? s : ""); }
static id hWhite(CGFloat w, CGFloat a) {
	return ((id (*)(id, SEL, CGFloat, CGFloat))objc_msgSend)(hC("NSColor"), hS("colorWithCalibratedWhite:alpha:"), w, a);
}

/* ---- state */
static int gOsdSteps;                             /* > 0: the level is a step of this many (osdShowSteps) */
static int gOsdStyle;                              /* the look (0 - 3), chosen when a display opens */
static int gOsdDark;                               /* the dark variant of looks 1 - 3 */
static int gOsdState;                              /* 0 hidden, 1 shown, 2 going */
static double gOsdUntil, gQuietUntil;
static id gOsdWin, gOsdView, gOsdFx;
static int gOsdFxKind;                             /* 0 none, 1 frosted (NSVisualEffectView), 2 glass (NSGlassEffectView) */
static CFRunLoopTimerRef gOsdFade;
static int gOsdIcon = -1, gOsdLevel = -1, gOsdCard;
static char gOsdText[64], gOsdSub[200];
static int gOsdNote, gOsdLines;                   /* r2: a notice, and the lines of its text on the square looks */
static char gOsdLine[3][96];
static CGFloat gOsdW = 200, gOsdH = 200, gOsdFont = 13, gOsdScale = 1, gOsdAlpha;
static NSRect gOsdRect;
static void (*gHudCardDraw)(CGFloat ink, CGFloat w, CGFloat h);   /* the app's card (AspireSMC: the AirPods) */
static CGFloat gHudCardW = 330, gHudCardH = 118;

static int hudDarwin(void) {
	int f = mon_pref_get_int("OsdLook", 0, 4, 0);
	if (f)
		return f == 1 ? 13 : f == 2 ? 17 : f == 3 ? 24 : 25;
	return darwinMajor();
}
static int hudLookFor(int d) { return d >= 25 ? 3 : d >= 20 ? 2 : d >= 14 ? 1 : 0; }

static int hudIsDark(int d) {
	if (d < 14)
		return 0;
	if (d < 18) {                                  /* 10.10 - 10.13: General > Use dark menu bar and Dock */
		id ud = h0(hC("NSUserDefaults"), "standardUserDefaults");
		id v = h1(ud, "stringForKey:", hStr("AppleInterfaceStyle"));
		const char *u = v ? (const char *)h0(v, "UTF8String") : 0;
		return u && strstr(u, "Dark") != 0;
	}
	id app = h0(hC("NSApplication"), "sharedApplication");
	id ap = hResp(app, "effectiveAppearance") ? h0(app, "effectiveAppearance") : 0;
	id nm = ap ? h0(ap, "name") : 0;
	const char *u = nm ? (const char *)h0(nm, "UTF8String") : 0;
	return u && strstr(u, "Dark") != 0;
}
static int hudWsFlag(const char *sel) {           /* Accessibility > Display settings (10.10 / 10.12 and later) */
	id ws = h0(hC("NSWorkspace"), "sharedWorkspace");
	return hResp(ws, sel) && ((BOOL (*)(id, SEL))objc_msgSend)(ws, hS(sel));
}

/* ---- drawing helpers (y up, the view's own points) */
static id hudPath(void) { return h0(hC("NSBezierPath"), "bezierPath"); }
static void hudRoundIn(id p, NSRect r, CGFloat rad) {     /* 10.0 arcs, so Tiger gets the same corners */
	CGFloat x0 = r.origin.x, y0 = r.origin.y, x1 = x0 + r.size.width, y1 = y0 + r.size.height;
	CGFloat m = (r.size.width < r.size.height ? r.size.width : r.size.height) / 2;
	if (rad > m) rad = m;
	SEL arc = hS("appendBezierPathWithArcFromPoint:toPoint:radius:");
	((void (*)(id, SEL, NSPoint))objc_msgSend)(p, hS("moveToPoint:"), hP((x0 + x1) / 2, y0));
	((void (*)(id, SEL, NSPoint, NSPoint, CGFloat))objc_msgSend)(p, arc, hP(x1, y0), hP(x1, y1), rad);
	((void (*)(id, SEL, NSPoint, NSPoint, CGFloat))objc_msgSend)(p, arc, hP(x1, y1), hP(x0, y1), rad);
	((void (*)(id, SEL, NSPoint, NSPoint, CGFloat))objc_msgSend)(p, arc, hP(x0, y1), hP(x0, y0), rad);
	((void (*)(id, SEL, NSPoint, NSPoint, CGFloat))objc_msgSend)(p, arc, hP(x0, y0), hP(x1, y0), rad);
	h0(p, "closePath");
}
static void hudFill(NSRect r, CGFloat rad, CGFloat white, CGFloat alpha) {
	id p = hudPath();
	hudRoundIn(p, r, rad);
	h0(hWhite(white, alpha), "set");
	h0(p, "fill");
}
static void hudStrokeRound(NSRect r, CGFloat rad, CGFloat white, CGFloat alpha, CGFloat lw) {
	id p = hudPath();
	hudRoundIn(p, r, rad);
	hF(p, "setLineWidth:", lw);
	h0(hWhite(white, alpha), "set");
	h0(p, "stroke");
}
static void hudSave(void) { h0(hC("NSGraphicsContext"), "saveGraphicsState"); }
static void hudRestore(void) { h0(hC("NSGraphicsContext"), "restoreGraphicsState"); }

/* a font of the running system: weight 0 regular, 1 medium, 2 semibold, 3 bold (named weights only on 10.11+) */
static id hudFont(CGFloat size, int weight) {
	id F = hC("NSFont");
	if (weight && weight < 3 && hResp(F, "systemFontOfSize:weight:"))
		return ((id (*)(id, SEL, CGFloat, CGFloat))objc_msgSend)(F, hS("systemFontOfSize:weight:"), size, weight == 1 ? 0.23 : 0.3);
	return ((id (*)(id, SEL, CGFloat))objc_msgSend)(F, hS(weight >= 2 ? "boldSystemFontOfSize:" : "systemFontOfSize:"), size);
}
static id hudAttrs(CGFloat size, int weight, CGFloat ink, CGFloat alpha, int shadow) {
	id keys[3] = {hStr("NSFont"), hStr("NSColor"), hStr("NSShadow")};
	id vals[3] = {hudFont(size, weight), hWhite(ink, alpha), 0};
	unsigned long n = 2;
	if (shadow && hC("NSShadow")) {                /* look 0: the soft dark shadow under white text */
		id sh = h0(h0(hC("NSShadow"), "alloc"), "init");
		NSSize off = {0, -1};
		((void (*)(id, SEL, NSSize))objc_msgSend)(sh, hS("setShadowOffset:"), off);
		hF(sh, "setShadowBlurRadius:", 2.0);
		h1(sh, "setShadowColor:", hWhite(0.0, 0.55));
		h0(sh, "autorelease");
		vals[2] = sh;
		n = 3;
	}
	return ((id (*)(id, SEL, id *, id *, unsigned long))objc_msgSend)(hC("NSDictionary"),
		hS("dictionaryWithObjects:forKeys:count:"), vals, keys, n);
}
static CGFloat hudTextW(const char *s, CGFloat size, int weight) {
	if (!s || !s[0])
		return 0;
	NSSize ts = ((NSSize (*)(id, SEL, id))objc_msgSend)(hStr(s), hS("sizeWithAttributes:"), hudAttrs(size, weight, 0, 1, 0));
	return ts.width;
}
/* x < 0: centred in the panel */
static void hudText(const char *s, CGFloat x, CGFloat y, CGFloat size, int weight, CGFloat ink, CGFloat alpha) {
	if (!s || !s[0])
		return;
	id attr = hudAttrs(size, weight, ink, alpha, gOsdStyle == 0);
	if (x < 0) {
		NSSize ts = ((NSSize (*)(id, SEL, id))objc_msgSend)(hStr(s), hS("sizeWithAttributes:"), attr);
		x = (gOsdW - ts.width) / 2.0;
	}
	((void (*)(id, SEL, NSPoint, id))objc_msgSend)(hStr(s), hS("drawAtPoint:withAttributes:"), hP(x, y), attr);
}

/* ---- symbols */
static NSRect gG;                                  /* the symbol's box while one is drawn */
static NSPoint hu(CGFloat x, CGFloat y) { return hP(gG.origin.x + x * gG.size.width, gG.origin.y + y * gG.size.height); }
static void gMv(id p, CGFloat x, CGFloat y) { ((void (*)(id, SEL, NSPoint))objc_msgSend)(p, hS("moveToPoint:"), hu(x, y)); }
static void gLn(id p, CGFloat x, CGFloat y) { ((void (*)(id, SEL, NSPoint))objc_msgSend)(p, hS("lineToPoint:"), hu(x, y)); }
static void gCv(id p, CGFloat x, CGFloat y, CGFloat ax, CGFloat ay, CGFloat bx, CGFloat by) {
	((void (*)(id, SEL, NSPoint, NSPoint, NSPoint))objc_msgSend)(p, hS("curveToPoint:controlPoint1:controlPoint2:"), hu(x, y), hu(ax, ay), hu(bx, by));
}
static void gRound(id p, CGFloat x0, CGFloat y0, CGFloat x1, CGFloat y1, CGFloat r) {
	NSPoint a = hu(x0, y0), b = hu(x1, y1);
	hudRoundIn(p, hR(a.x, a.y, b.x - a.x, b.y - a.y), r * gG.size.width);
}
static void gStroke(id p, CGFloat lw) {
	hF(p, "setLineWidth:", lw * gG.size.width);
	hL(p, "setLineCapStyle:", 1);
	hL(p, "setLineJoinStyle:", 1);
	h0(p, "stroke");
}
static void gSlash(CGFloat ink, CGFloat alpha, CGFloat lw) {   /* the "off" stroke, top left to bottom right */
	id p = hudPath();
	gMv(p, 0.14, 0.88);
	gLn(p, 0.86, 0.12);
	h0(hWhite(ink, alpha), "set");
	gStroke(p, lw);
}
/* everything but a band around the slash: what an "off" symbol is drawn through, so the slash stands free */
static void gSlashClip(CGFloat lw) {
	id p = hudPath();
	hL(p, "setWindingRule:", 1);                   /* NSEvenOddWindingRule */
	NSRect b = gG;
	((void (*)(id, SEL, NSRect))objc_msgSend)(p, hS("appendBezierPathWithRect:"), hR(b.origin.x - 4, b.origin.y - 4, b.size.width + 8, b.size.height + 8));
	CGFloat d = lw * 1.6;                          /* half the band, in units of the box */
	gMv(p, 0.14 - d, 0.88 - d); gLn(p, 0.86 - d, 0.12 - d); gLn(p, 0.86 + d, 0.12 + d); gLn(p, 0.14 + d, 0.88 + d);
	h0(p, "closePath");
	h0(p, "addClip");
}

static void glyphCaps(int on) {
	id p = hudPath();                              /* an arrow up, and a bar under it when Caps Lock is on */
	gMv(p, 0.50, 0.90); gLn(p, 0.14, 0.52); gLn(p, 0.33, 0.52); gLn(p, 0.33, 0.32); gLn(p, 0.67, 0.32);
	gLn(p, 0.67, 0.52); gLn(p, 0.86, 0.52); h0(p, "closePath");
	if (on)
		h0(p, "fill");
	gStroke(p, 0.055);
	id b = hudPath();
	gRound(b, 0.33, 0.12, 0.67, 0.22, 0.02);
	if (on)
		h0(b, "fill");
	else
		gStroke(b, 0.045);
}
static void glyphKbd(void) {
	id p = hudPath();                              /* a keyboard, light rising from it */
	gRound(p, 0.10, 0.14, 0.90, 0.50, 0.06);
	gStroke(p, 0.05);
	for (int row = 0; row < 3; row++)
		for (int k = 0; k < (row == 2 ? 1 : 6); k++) {
			id q = hudPath();
			if (row == 2)
				gRound(q, 0.30, 0.21, 0.70, 0.27, 0.02);
			else
				gRound(q, 0.18 + k * 0.111, 0.40 - row * 0.085, 0.25 + k * 0.111, 0.45 - row * 0.085, 0.01);
			h0(q, "fill");
		}
	static const CGFloat ray[5][4] = {{0.50, 0.62, 0.50, 0.88}, {0.30, 0.60, 0.22, 0.80}, {0.70, 0.60, 0.78, 0.80},
		{0.14, 0.56, 0.04, 0.66}, {0.86, 0.56, 0.96, 0.66}};
	for (int i = 0; i < 5; i++) {
		id r = hudPath();
		gMv(r, ray[i][0], ray[i][1]);
		gLn(r, ray[i][2], ray[i][3]);
		gStroke(r, 0.05);
	}
}
static void glyphCup(void) {
	id p = hudPath();                              /* the outline tea cup the owner picked for Keep Awake */
	gMv(p, 0.14, 0.60); gLn(p, 0.74, 0.60);
	gCv(p, 0.58, 0.18, 0.74, 0.38, 0.70, 0.22);
	gLn(p, 0.30, 0.18);
	gCv(p, 0.14, 0.60, 0.18, 0.22, 0.14, 0.38);
	h0(p, "closePath");
	gStroke(p, 0.05);
	id h = hudPath();                              /* handle */
	gMv(h, 0.735, 0.52);
	gCv(h, 0.70, 0.30, 0.96, 0.52, 0.92, 0.30);
	gStroke(h, 0.05);
	id s = hudPath();                              /* saucer */
	gMv(s, 0.08, 0.10); gLn(s, 0.82, 0.10);
	gStroke(s, 0.05);
	for (int i = 0; i < 2; i++) {                  /* steam */
		CGFloat x = 0.34 + i * 0.18;
		id w = hudPath();
		gMv(w, x, 0.68);
		gCv(w, x, 0.92, x - 0.08, 0.76, x + 0.08, 0.84);
		gStroke(w, 0.045);
	}
}
static void glyphScroll(void) {
	id p = hudPath();                              /* the four-way button in scroll mode: a wheel and arrows */
	gRound(p, 0.34, 0.20, 0.66, 0.80, 0.16);
	gStroke(p, 0.05);
	id w = hudPath();
	gMv(w, 0.50, 0.40); gLn(w, 0.50, 0.60);
	gStroke(w, 0.06);
	id u = hudPath();
	gMv(u, 0.40, 0.90); gLn(u, 0.50, 0.98); gLn(u, 0.60, 0.90);
	gStroke(u, 0.05);
	id d = hudPath();
	gMv(d, 0.40, 0.10); gLn(d, 0.50, 0.02); gLn(d, 0.60, 0.10);
	gStroke(d, 0.05);
}
static void glyphMedia(void) {
	id p = hudPath();                              /* play and pause, side by side */
	gMv(p, 0.10, 0.24); gLn(p, 0.10, 0.76); gLn(p, 0.48, 0.50); h0(p, "closePath");
	h0(p, "fill");
	id a = hudPath();
	gRound(a, 0.60, 0.24, 0.70, 0.76, 0.02);
	gRound(a, 0.80, 0.24, 0.90, 0.76, 0.02);
	h0(a, "fill");
}
static void glyphBt(void) {
	id p = hudPath();                              /* the Bluetooth rune */
	gMv(p, 0.28, 0.30); gLn(p, 0.70, 0.70); gLn(p, 0.50, 0.90); gLn(p, 0.50, 0.10); gLn(p, 0.70, 0.30); gLn(p, 0.28, 0.70);
	gStroke(p, 0.07);
}
static void glyphBattery(int lv) {
	id p = hudPath();                              /* a battery filled to the level the display shows */
	gRound(p, 0.08, 0.30, 0.84, 0.70, 0.08);
	gStroke(p, 0.05);
	id t = hudPath();
	gRound(t, 0.87, 0.42, 0.93, 0.58, 0.02);
	h0(t, "fill");
	CGFloat f = lv > 16 ? 1.0 : lv / 16.0;
	if (f > 0) {
		id b = hudPath();
		gRound(b, 0.135, 0.355, 0.135 + 0.65 * f < 0.17 ? 0.17 : 0.135 + 0.65 * f, 0.645, 0.04);
		h0(b, "fill");
	}
}
static void glyphTouchpad(void) {
	id p = hudPath();
	gRound(p, 0.14, 0.16, 0.86, 0.84, 0.08);
	gStroke(p, 0.05);
	id b = hudPath();
	gMv(b, 0.50, 0.16); gLn(b, 0.50, 0.32);
	gMv(b, 0.14, 0.32); gLn(b, 0.86, 0.32);
	gStroke(b, 0.04);
}

/* ---- AirPods, drawn from each model's real proportions (millimetres from Apple's tech specs), original line art.
   A shape is filled whole; the details (speaker, lid line, the gap at the ear tip) are cut out with an even-odd clip. */
static CGFloat gMmS, gMmX, gMmY, gMmM;              /* millimetres to the unit box: scale, origin, mirror (1 / -1) */
static NSPoint mm(CGFloat x, CGFloat y) { return hu(gMmX + gMmM * x * gMmS, gMmY + y * gMmS); }
static NSRect mmRect(CGFloat x0, CGFloat y0, CGFloat x1, CGFloat y1) {
	NSPoint a = mm(x0, y0), b = mm(x1, y1);
	CGFloat l = a.x < b.x ? a.x : b.x, r = a.x < b.x ? b.x : a.x;
	return hR(l, a.y, r - l, b.y - a.y);
}
static void mmOval(id p, CGFloat cx, CGFloat cy, CGFloat rx, CGFloat ry) {
	((void (*)(id, SEL, NSRect))objc_msgSend)(p, hS("appendBezierPathWithOvalInRect:"), mmRect(cx - rx, cy - ry, cx + rx, cy + ry));
}
static void mmRound(id p, CGFloat x0, CGFloat y0, CGFloat x1, CGFloat y1, CGFloat r) {
	hudRoundIn(p, mmRect(x0, y0, x1, y1), r * gMmS * gG.size.width);
}
static id mmCut;                                   /* the clip being built: everything, minus the cut-outs */
static void mmCutBegin(void) {
	mmCut = hudPath();
	hL(mmCut, "setWindingRule:", 1);
	NSRect b = gG;
	((void (*)(id, SEL, NSRect))objc_msgSend)(mmCut, hS("appendBezierPathWithRect:"), hR(b.origin.x - 4, b.origin.y - 4, b.size.width + 8, b.size.height + 8));
}
static void mmCutEnd(void) { h0(mmCut, "addClip"); }
static void mmFill(id p) { h0(p, "fill"); }
/* one earbud, stem foot at (0, 0), the head toward -x (gMmM turns it round for the other ear) */
static void podsBud(int fam) {
	hudSave();
	mmCutBegin();
	if (fam == HUD_PODS_LONG) {                    /* AirPods 1 / 2: 16.5 x 18 x 40.5 mm, long stem */
		mmOval(mmCut, -8.6, 32.4, 1.7, 2.4);       /* speaker */
		mmRound(mmCut, -1.6, 1.3, 1.6, 2.1, 0.4);  /* the mic grille at the foot */
	} else if (fam == HUD_PODS_MID) {              /* AirPods 3 / 4 / 5: 18 x 19 x 30.5 mm, shorter stem */
		mmOval(mmCut, -9.8, 22.2, 1.9, 2.6);
		mmRound(mmCut, -1.5, 1.2, 1.5, 2.0, 0.4);
	} else {                                       /* Pro: 21.8 x 24 x 30.9 mm, ear tip, short stem */
		mmRound(mmCut, -10.6, 14.6, -9.7, 24.6, 0.45);   /* where the silicone tip meets the body */
		mmOval(mmCut, 1.6, 25.6, 1.3, 1.3);        /* the vent */
		mmRound(mmCut, -1.6, 1.2, 1.6, 2.0, 0.4);
	}
	mmCutEnd();
	if (fam == HUD_PODS_LONG) {                    /* each part filled by itself: overlaps never cancel out */
		id st = hudPath(); mmRound(st, -2.75, 0, 2.75, 30, 2.75); mmFill(st);
		id hd = hudPath(); mmOval(hd, -3.4, 31.6, 8.25, 8.9); mmFill(hd);
	} else if (fam == HUD_PODS_MID) {
		id st = hudPath(); mmRound(st, -2.6, 0, 2.6, 19, 2.6); mmFill(st);
		id hd = hudPath(); mmOval(hd, -3.6, 21.4, 9.1, 9.4); mmFill(hd);
	} else {
		id st = hudPath(); mmRound(st, -2.75, 0, 2.75, 18, 2.75); mmFill(st);
		id bd = hudPath(); mmOval(bd, -2.2, 21.2, 9.8, 9.6); mmFill(bd);       /* the body */
		id tp = hudPath(); mmOval(tp, -12.0, 19.6, 4.0, 4.7); mmFill(tp);      /* the ear tip, a little low, as worn */
	}
	hudRestore();
}
static void podsPair(int fam) {
	static const CGFloat ext[3] = {11.65, 12.7, 16.0}, out[3] = {4.85, 5.5, 7.6}, ht[3] = {40.5, 30.8, 30.9};
	/* reach of a bud from its stem to the inside and the outside, and its height */
	CGFloat half = ext[fam] + out[fam], gap = fam == HUD_PODS_PRO ? 4.0 : 2.5, w = 2 * half + gap;
	gMmS = 0.88 / ht[fam];
	if (w * gMmS > 0.94)
		gMmS = 0.94 / w;
	gMmY = (1.0 - ht[fam] * gMmS) / 2.0;
	CGFloat c = 0.5, o = (gap / 2 + ext[fam]) * gMmS;      /* each stem foot sits half a gap + its head's reach out */
	gMmM = -1; gMmX = c - o; podsBud(fam);         /* left ear, head turned inward */
	gMmM = 1;  gMmX = c + o; podsBud(fam);
}
static void podsMax(void) {                        /* 168.6 x 187.3 mm: canopy band, arms, two cups */
	gMmS = 0.90 / 187.3;
	gMmX = 0.5; gMmY = 0.05; gMmM = 1;
	hudSave();
	mmCutBegin();
	for (int s = -1; s <= 1; s += 2)               /* the ear cushions' edge on each cup */
		mmRound(mmCut, s < 0 ? -46 : 42, 12, s < 0 ? -42 : 46, 84, 2);
	mmCutEnd();
	static const CGFloat part[4][5] = {{-84.3, 0, -36, 96, 20}, {36, 0, 84.3, 96, 20},
		{-64, 92, -56, 122, 3}, {56, 92, 64, 122, 3}};   /* the cups, the arms into the band */
	for (int i = 0; i < 4; i++) {
		id c = hudPath();
		mmRound(c, part[i][0], part[i][1], part[i][2], part[i][3], part[i][4]);
		mmFill(c);
	}
	hudRestore();
	id b = hudPath();                              /* the band, a thick arch */
	((void (*)(id, SEL, NSPoint))objc_msgSend)(b, hS("moveToPoint:"), mm(-60, 118));
	((void (*)(id, SEL, NSPoint, NSPoint, NSPoint))objc_msgSend)(b, hS("curveToPoint:controlPoint1:controlPoint2:"),
		mm(60, 118), mm(-62, 200), mm(62, 200));
	hF(b, "setLineWidth:", 15 * gMmS * gG.size.width);
	hL(b, "setLineCapStyle:", 1);
	h0(b, "stroke");
}
static void podsCase(int fam) {
	/* AirPods 1 / 2 stand tall (44.3 x 53.5); 3 / 4 / 5 (50.1 x 46.2) and Pro (60.6 x 45.2) lie wide */
	static const CGFloat cw[3] = {44.3, 50.1, 60.6}, ch[3] = {53.5, 46.2, 45.2}, cr[3] = {11, 16, 13}, lid[3] = {37.5, 31.5, 30.5};
	if (fam > HUD_PODS_PRO)
		fam = HUD_PODS_PRO;
	CGFloat big = cw[fam] > ch[fam] ? cw[fam] : ch[fam];
	gMmS = 0.86 / big;
	gMmX = 0.5; gMmY = (1.0 - ch[fam] * gMmS) / 2.0; gMmM = 1;
	hudSave();
	mmCutBegin();
	mmRound(mmCut, -cw[fam], lid[fam] - 0.5, cw[fam], lid[fam] + 0.5, 0);   /* the lid line */
	mmOval(mmCut, 0, lid[fam] - 7, 1.3, 1.3);     /* the light */
	mmCutEnd();
	id p = hudPath();
	mmRound(p, -cw[fam] / 2, 0, cw[fam] / 2, ch[fam], cr[fam]);
	mmFill(p);
	hudRestore();
}
static void glyphPods(int g) {
	int fam = (g - HUD_G_PODS) / 2, isCase = (g - HUD_G_PODS) & 1;
	if (fam == HUD_PODS_MAX)
		podsMax();
	else if (isCase)
		podsCase(fam);
	else
		podsPair(fam);
}

/* every symbol is made once as an image at the screen's pixel density (Retina sharp) and drawn with the panel's
   opacity, so overlapping strokes never show darker; kept while the look, mode and density stay the same */
#define HUD_CACHE 40
static struct { int kind, px; CGFloat ink; id img; } gHudImg[HUD_CACHE];
static void hudGlyphPaint(int g, CGFloat ink);
static id hudCached(int kind, int px, CGFloat ink) {
	int slot = -1;
	for (int i = 0; i < HUD_CACHE; i++)
		if (gHudImg[i].img && gHudImg[i].kind == kind && gHudImg[i].px == px && gHudImg[i].ink == ink)
			return gHudImg[i].img;
	for (int i = 0; i < HUD_CACHE && slot < 0; i++)
		if (!gHudImg[i].img || gHudImg[i].kind == kind)
			slot = i;
	if (slot < 0)
		slot = 0;
	if (gHudImg[slot].img)
		h0(gHudImg[slot].img, "release");
	gHudImg[slot].kind = kind;
	gHudImg[slot].px = px;
	gHudImg[slot].ink = ink;
	if (kind < HUD_G_CAPS_ON)
		gHudImg[slot].img = (id)mon_icon_image(kind, (double)px, (double)ink);
	else {
		NSSize sz = {px, px};
		id img = ((id (*)(id, SEL, NSSize))objc_msgSend)(h0(hC("NSImage"), "alloc"), hS("initWithSize:"), sz);
		if (img) {
			h0(img, "lockFocus");
			gG = hR(0, 0, px, px);
			hudGlyphPaint(kind, ink);
			h0(img, "unlockFocus");
		}
		gHudImg[slot].img = img;
	}
	return gHudImg[slot].img;
}
static void hudIcon(int kind, NSRect r, CGFloat ink, CGFloat alpha) {
	int px = (int)(r.size.width * gOsdScale + 0.5);
	id img = kind >= 0 ? hudCached(kind, px, ink) : 0;
	if (img) {
		NSRect zero = {{0, 0}, {0, 0}};
		((void (*)(id, SEL, NSRect, NSRect, unsigned long, CGFloat))objc_msgSend)(img,
			hS("drawInRect:fromRect:operation:fraction:"), r, zero, 2 /* source over */, alpha);
	}
}
/* our own symbols, drawn at full strength into the box gG (the cached image) */
static void hudGlyphPaint(int g, CGFloat ink) {
	NSRect box = gG;
	h0(hWhite(ink, 1.0), "set");
	if (g >= HUD_G_PODS && g < HUD_G_PODS + 8) {
		glyphPods(g);
		return;
	}
	if (g >= HUD_G_BATT && g <= HUD_G_BATT + 17) {
		glyphBattery(g - HUD_G_BATT);
		return;
	}
	switch (g) {
		case HUD_G_CAPS_ON:  glyphCaps(1); break;
		case HUD_G_CAPS_OFF: glyphCaps(0); break;
		case HUD_G_KBD:      glyphKbd(); break;
		case HUD_G_CUP:      glyphCup(); break;
		case HUD_G_SCROLL:   glyphScroll(); break;
		case HUD_G_MEDIA:    glyphMedia(); break;
		case HUD_G_TOUCHPAD: glyphTouchpad(); break;
		case HUD_G_BT:       glyphBt(); break;
		case HUD_G_KBD_OFF: case HUD_G_CUP_OFF: case HUD_G_TOUCHPAD_OFF: case HUD_G_WIFI_OFF: case HUD_G_BT_OFF:
			hudSave();
			gSlashClip(0.05);
			if (g == HUD_G_KBD_OFF) glyphKbd();
			else if (g == HUD_G_CUP_OFF) glyphCup();
			else if (g == HUD_G_TOUCHPAD_OFF) glyphTouchpad();
			else if (g == HUD_G_BT_OFF) glyphBt();
			else {
				NSRect zero = {{0, 0}, {0, 0}};
				id w = (id)mon_icon_image(MON_ICON_WIFI, box.size.width, (double)ink);
				if (w) {
					((void (*)(id, SEL, NSRect, NSRect, unsigned long, CGFloat))objc_msgSend)(w,
						hS("drawInRect:fromRect:operation:fraction:"), box, zero, 2, 1.0);
					h0(w, "release");
				}
			}
			hudRestore();
			gG = box;
			gSlash(ink, 1.0, 0.06);
			break;
		default: break;
	}
}
static void hudGlyph(int g, NSRect r, CGFloat ink, CGFloat alpha) {
	if (g == MON_ICON_BATTERY)                     /* the battery shows the level in the picture too */
		g = HUD_G_BATT + (gOsdLevel < 0 ? 17 : gOsdLevel > 16 ? 16 : gOsdLevel);
	hudIcon(g, r, ink, alpha);
}

/* ---- the meters. Brightness keeps the system's own 16 ticks; a setting with a few steps (keyboard light, fan) shows
   one segment per step; anything else with a level (battery) is one smooth bar. Same place and colours per look. */
static void hudBar(NSRect r, CGFloat rad, int lit, CGFloat ink, int dark) {
	if (gOsdStyle == 0)
		hudFill(r, rad, lit ? 1.0 : 0.0, lit ? 0.96 : 0.42);
	else
		hudFill(r, rad, ink, lit ? (gOsdStyle == 1 ? 0.86 : 0.88) : dark ? 0.18 : 0.14);
}
static void hudMeter(CGFloat ink, int dark) {
	int lv = gOsdLevel;
	if (lv < 0)
		return;
	CGFloat x0, y, tw, h;                          /* the meter's row in each look */
	if (gOsdStyle == 0)      { tw = 166.5; h = 9; x0 = (gOsdW - tw) / 2.0; y = 20; }
	else if (gOsdStyle == 1) { tw = 175; h = 6; x0 = (gOsdW - tw) / 2.0; y = 22; }
	else if (gOsdStyle == 2) { tw = gOsdW - 48; h = 8; x0 = 24; y = 24; }
	else                     { x0 = gOsdH / 2 + 30; tw = gOsdW - x0 - 22; h = 6; y = 16; }   /* acer-tahoe2 */
	if (gOsdSteps > 0) {                           /* one segment per step, clearly apart */
		int n = gOsdSteps > 16 ? 16 : gOsdSteps;
		CGFloat gap = gOsdStyle <= 1 ? 6 : 5, sw = (tw - (n - 1) * gap) / n;
		for (int i = 0; i < n; i++)
			hudBar(hR(x0 + i * (sw + gap), y, sw, h), gOsdStyle == 1 ? 1.0 : h / 2, i < lv, ink, dark);
		return;
	}
	if (lv > 16)
		lv = 16;
	if (gOsdIcon != MON_ICON_SUN) {                /* one smooth bar */
		hudBar(hR(x0, y, tw, h), gOsdStyle == 0 ? h / 2 : gOsdStyle == 1 ? 3.0 : h / 2, 0, ink, dark);
		if (lv > 0)
			hudBar(hR(x0, y, tw * lv / 16.0 < h ? h : tw * lv / 16.0, h), gOsdStyle == 1 ? 3.0 : h / 2, 1, ink, dark);
		return;
	}
	if (gOsdStyle == 0) {                          /* 10.4 - 10.9: 16 squares, white when lit, dark when not */
		for (int i = 0; i < 16; i++)
			hudBar(hR(x0 + i * 10.5, y, 9, 9), 1.0, i < lv, ink, dark);
	} else if (gOsdStyle == 1) {                   /* 10.10 - 10.15: 16 thin blocks */
		for (int i = 0; i < 16; i++)
			hudFill(hR(x0 + i * 10, y, 9, 6), 0.0, ink, i < lv ? 0.86 : dark ? 0.16 : 0.13);
	} else if (gOsdStyle == 2) {                   /* 11 - 15: one rounded bar, 16 segments with hairline gaps */
		CGFloat sw = (tw - 15) / 16.0;
		hudSave();
		id clip = hudPath();
		hudRoundIn(clip, hR(x0, y, tw, h), h / 2);
		h0(clip, "addClip");
		for (int i = 0; i < 16; i++)
			hudFill(hR(x0 + i * (sw + 1), y, sw, h), 0.0, ink, i < lv ? 0.88 : dark ? 0.18 : 0.14);
		hudRestore();
	} else {                                       /* 26: a slim slider, filled to the level */
		hudFill(hR(x0, y, tw, h), h / 2, ink, dark ? 0.20 : 0.14);
		if (lv > 0)
			hudFill(hR(x0, y, tw * lv / 16.0 < h ? h : tw * lv / 16.0, h), h / 2, ink, 0.90);
	}
}

/* r2: a notice's text in up to three lines of the given width, broken at spaces; what does not fit ends in an ellipsis */
static void hudWrap(CGFloat room) {
	const char *p = gOsdSub;
	gOsdLines = 0;
	while (*p && gOsdLines < 3) {
		char *o = gOsdLine[gOsdLines++];
		size_t end = 0, i = 0;
		while (p[i] && i < sizeof(gOsdLine[0]) - 4) {
			do i++; while (p[i] && p[i] != ' ' && i < sizeof(gOsdLine[0]) - 4);
			while (i && (p[i] & 0xC0) == 0x80) i--;    /* never inside a character */
			memcpy(o, p, i);
			o[i] = 0;
			if (i <= end || (end && hudTextW(o, 11, 0) > room))
				break;
			end = i;
		}
		if (!end)
			break;
		o[end] = 0;
		p += end;
		while (*p == ' ') p++;
		if (*p && gOsdLines == 3)
			memcpy(o + end, "\xE2\x80\xA6", 4);
	}
}
/* ---- layout: the panel's size and the caption's size for what is to be shown */
static CGFloat hudCaptionMax(void) { return gOsdStyle == 3 ? 380 : 320; }
static void hudLayout(void) {
	if (gOsdCard) {
		gOsdW = gHudCardW;                         /* the app sizes its card for the look */
		gOsdH = gHudCardH;
		return;
	}
	if (gOsdStyle == 3) {                          /* Tahoe: as wide as the words need, 300 at least */
		gOsdFont = 13;
		gOsdH = gOsdLevel >= 0 || gOsdSub[0] ? 64 : 52;
		CGFloat x0 = gOsdH / 2 + 30;               /* acer-tahoe2: concentric circle (gap H/2 - 20) + 40 + 10 */
		CGFloat need = x0 + 22 + hudTextW(gOsdText, 13, 2), sub = x0 + 22 + hudTextW(gOsdSub, 11, 0);
		if (sub > need) need = sub;
		gOsdW = need < 300 ? 300 : need > hudCaptionMax() ? hudCaptionMax() : need;
		return;
	}
	gOsdW = gOsdH = 200;
	int wt = gOsdStyle == 0 ? 3 : gOsdStyle == 1 ? 0 : 2;
	CGFloat f = gOsdStyle == 0 ? 15 : gOsdStyle == 1 ? 16 : 14;
	CGFloat room = gOsdW - 24;
	while (f > 11 && hudTextW(gOsdText, f, wt) > room)
		f -= 1;                                    /* smaller first, then a wider panel: never cut, never wrapped */
	CGFloat tw = hudTextW(gOsdText, f, wt);
	if (tw > room)
		gOsdW = tw + 24 > hudCaptionMax() ? hudCaptionMax() : tw + 24;
	gOsdFont = f;
	gOsdLines = 0;
	if (gOsdNote && gOsdLevel < 0 && gOsdSub[0]) {   /* r2: the notice's text under its title (was left out) */
		if (gOsdW < 280)
			gOsdW = 280;
		hudWrap(gOsdW - 32);
		gOsdH += gOsdLines * 15 + 4;
	}
}

/* the panel's corner radius: the system's own per look; Tahoe's pill, or its rounded glass card */
static CGFloat hudRadius(void) {
	return gOsdStyle == 0 ? 20 : gOsdStyle == 1 ? 18 : gOsdStyle == 2 ? 22 : gOsdCard ? 26 : gOsdH / 2;
}
/* c29: the glass draws its rim and its shadow outside its own frame, so its window is this much larger on every side */
static CGFloat hudPad(void) { return gOsdStyle == 3 && hC("NSGlassEffectView") ? 16 : 0; }   /* ctl-ok: the glass itself is uiCtlGlass's */
/* ---- drawRect: of AcerOSDView */
static void osdDraw(id self, SEL _c, NSRect dirty) {
	int dark = gOsdDark;
	CGFloat ink = gOsdStyle == 0 ? 1.0 : dark ? 1.0 : 0.0;
	CGFloat inkA = gOsdStyle == 0 ? 1.0 : dark ? 0.90 : gOsdStyle == 1 ? 0.74 : 0.78;
	CGFloat rad = hudRadius();
	NSRect all = hR(0, 0, gOsdW, gOsdH);
	if (gOsdStyle == 0)
		hudFill(all, rad, 0.0, 0.38);              /* the classic grey glass */
	else if (!gOsdFxKind)                          /* no frosted view: a plain fill in its tone */
		hudFill(all, rad, dark ? 0.14 : 0.95, gOsdStyle == 3 ? 0.84 : 0.90);
	if (gOsdStyle >= 1 && hudWsFlag("accessibilityDisplayShouldIncreaseContrast"))
		hudStrokeRound(hR(0.5, 0.5, gOsdW - 1, gOsdH - 1), rad, dark ? 1.0 : 0.0, 0.45, 1.0);
	else if (gOsdStyle == 3 && gOsdFxKind != 2)    /* a bright rim; the real glass has its own (c29) */
		hudStrokeRound(hR(0.5, 0.5, gOsdW - 1, gOsdH - 1), rad, 1.0, dark ? 0.16 : 0.55, 1.0);
	if (gOsdCard) {
		if (gHudCardDraw)
			gHudCardDraw(ink, gOsdW, gOsdH);
		return;
	}
	if (gOsdStyle == 3) {
		/* the symbol in a soft circle on the left, the title (and the slider or a second line) beside it */
		CGFloat cy = gOsdH / 2;
		CGFloat px = cy - 20;                      /* acer-tahoe2: the circle shares the capsule end's centre (concentric) */
		hudFill(hR(px, cy - 20, 40, 40), 20, ink, dark ? 0.14 : 0.08);
		hudGlyph(gOsdIcon, hR(px + 8, cy - 12, 24, 24), ink, inkA);
		CGFloat ty = gOsdLevel >= 0 || gOsdSub[0] ? gOsdH - 30 : cy - 9;
		hudText(gOsdText, px + 50, ty, 13, 2, ink, dark ? 0.95 : 0.86);
		if (gOsdLevel >= 0)
			hudMeter(ink, dark);
		else if (gOsdSub[0])
			hudText(gOsdSub, px + 50, 14, 11, 0, ink, dark ? 0.62 : 0.55);
		return;
	}
	/* the square looks: the symbol in the upper part, then the caption and / or the meter */
	CGFloat gs = gOsdStyle == 0 ? 112 : gOsdStyle == 1 ? 104 : 96;
	int text = gOsdText[0] != 0, meter = gOsdLevel >= 0;
	CGFloat up = gOsdLines ? gOsdLines * 15 + 4 : 0;   /* r2: the notice's lines stand below the title */
	CGFloat gy = meter && text ? 74 : meter || text ? 66 + up : (gOsdH - gs) / 2;
	if (meter && text)
		gs -= 12;
	hudGlyph(gOsdIcon, hR((gOsdW - gs) / 2.0, gy + (meter && text ? 6 : 0), gs, gs), ink, inkA);
	if (meter)
		hudMeter(ink, dark);
	if (text) {
		int wt = gOsdStyle == 0 ? 3 : gOsdStyle == 1 ? 0 : 2;
		CGFloat f = meter ? (gOsdFont > 13 ? 13 : gOsdFont) : gOsdFont;
		hudText(gOsdText, -1, meter ? 40 : 24 + up, f, wt, ink, gOsdStyle == 0 ? 1.0 : inkA);
		for (int i = 0; i < gOsdLines; i++)
			hudText(gOsdLine[i], -1, 4 + up - i * 15, 11, 0, ink, gOsdStyle == 0 ? 1.0 : inkA);
	}
}

/* ---- the window */
static void hudReleaseImages(void) {
	for (int i = 0; i < HUD_CACHE; i++)
		if (gHudImg[i].img) {
			h0(gHudImg[i].img, "release");
			gHudImg[i].img = 0;
		}
}
static void hudBuildFx(void) {
	if (gOsdFx) {                                  /* the look or the mode changed: a new effect view */
		h0(gOsdView, "removeFromSuperview");
		h0(gOsdFx, "release");
		gOsdFx = 0;
	}
	gOsdFxKind = 0;
	CGFloat pad = hudPad();
	if (gOsdStyle == 3 && hC("NSGlassEffectView")) {       /* ctl-ok: macOS 26 Liquid Glass, built by uiCtlGlass */
		id box = ((id (*)(id, SEL, NSRect))objc_msgSend)(h0(hC("NSView"), "alloc"), hS("initWithFrame:"), hR(0, 0, gOsdW + 2 * pad, gOsdH + 2 * pad));
		id in = box ? uiCtlGlass(box, hR(pad, pad, gOsdW, gOsdH)) : 0;   /* the glass's content view */
		id g = in ? h0(in, "superview") : 0;
		if (g && g != box && hResp(g, "setCornerRadius:")) {   /* sel-ok: g is the NSGlassEffectView (26) */
			hF(g, "setCornerRadius:", hudRadius());   /* sel-ok: NSGlassEffectView 26, responds-tested above */
			if (hResp(g, "setStyle:"))
				hL(g, "setStyle:", 0);             /* regular: follows Clear / Tinted and Reduce Transparency itself */
			if (hResp(g, "setTintColor:"))         /* c29: towards Light or Dark, so the words read well over any window */
				h1(g, "setTintColor:", gOsdDark ? hWhite(0.08, 0.5) : hWhite(1.0, 0.45));   /* sel-ok: NSGlassEffectView 26, responds-tested */
			hL(g, "setAutoresizingMask:", 18);     /* follows a resized OSD */
			((void (*)(id, SEL, NSRect))objc_msgSend)(gOsdView, hS("setFrame:"), hR(0, 0, gOsdW, gOsdH));
			hL(gOsdView, "setAutoresizingMask:", 18);
			h1(in, "addSubview:", gOsdView);
			gOsdFx = box;
			gOsdFxKind = 2;
		} else if (box)
			h0(box, "release");
	}
	if (!gOsdFx && gOsdStyle >= 1 && hC("NSVisualEffectView")) {
		gOsdFx = ((id (*)(id, SEL, NSRect))objc_msgSend)(h0(hC("NSVisualEffectView"), "alloc"), hS("initWithFrame:"), hR(0, 0, gOsdW, gOsdH));
		if (gOsdFx) {
			int d = darwinMajor();
			/* 10.10 - 10.13: Light (1) / Dark (2) with the vibrant appearances; 10.14+: the HUD material (13) in Aqua /
			   Dark Aqua, which is what the system's own bezel uses */
			hL(gOsdFx, "setMaterial:", d >= 18 ? 13 : gOsdDark ? 2 : 1);
			const char *ap = d >= 18 ? (gOsdDark ? "NSAppearanceNameDarkAqua" : "NSAppearanceNameAqua") :
				gOsdDark ? "NSAppearanceNameVibrantDark" : "NSAppearanceNameVibrantLight";
			id a = h1(hC("NSAppearance"), "appearanceNamed:", hStr(ap));
			if (a && hResp(gOsdFx, "setAppearance:"))
				h1(gOsdFx, "setAppearance:", a);
			hL(gOsdFx, "setBlendingMode:", 0);     /* behind the window */
			hL(gOsdFx, "setState:", 1);            /* always active */
			hB(gOsdFx, "setWantsLayer:", 1);
			id layer = h0(gOsdFx, "layer");
			if (layer) {
				hF(layer, "setCornerRadius:", hudRadius());
				hB(layer, "setMasksToBounds:", 1);
			}
			h1(gOsdFx, "addSubview:", gOsdView);
			gOsdFxKind = 1;
		}
	}
	h1(gOsdWin, "setContentView:", gOsdFx ? gOsdFx : gOsdView);
	hB(gOsdWin, "setHasShadow:", 0);               /* c29: the glass brings its own; the window's lay on top of it as a box */
}
static id hudScreen(void) {                        /* the screen with the menu bar, as the system's own displays */
	id all = h0(hC("NSScreen"), "screens");
	if (all && ((unsigned long (*)(id, SEL))objc_msgSend)(all, hS("count")))
		return ((id (*)(id, SEL, unsigned long))objc_msgSend)(all, hS("objectAtIndex:"), 0UL);
	return h0(hC("NSScreen"), "mainScreen");
}
static NSRect hudPlace(id screen) {
	NSRect fr = ((NSRect (*)(id, SEL))objc_msgSend_stret)(screen, hS("frame"));
	if (gOsdStyle == 3) {                          /* top right, under Control Center */
		CGFloat bar = hGetF(h0(hC("NSStatusBar"), "systemStatusBar"), "thickness");
		if (bar < 20 || bar > 60)
			bar = 24;
		CGFloat pad = hudPad();                    /* c29: 8 pt from the edge and the menu bar, as the system's own */
		return hR(fr.origin.x + fr.size.width - gOsdW - 8 - pad, fr.origin.y + fr.size.height - bar - gOsdH - 8 - pad, gOsdW + 2 * pad, gOsdH + 2 * pad);
	}
	CGFloat up = fr.size.height < 760 ? fr.size.height * 0.175 : 140;   /* low in the middle */
	return hR(fr.origin.x + (fr.size.width - gOsdW) / 2.0, fr.origin.y + up, gOsdW, gOsdH);
}

static void hudAnimate(NSRect to, CGFloat alpha, double secs) {
	int glassIn = gOsdFxKind == 2 && alpha > 0.5;  /* osdglass1: glass entrance fades the content, never the window */
	id ctx = hC("NSAnimationContext");                /* 10.5+; drawn by the window server, no ticks of ours */
	if (!ctx || !hResp(gOsdWin, "animator")) {
		((void (*)(id, SEL, NSRect, BOOL))objc_msgSend)(gOsdWin, hS("setFrame:display:"), to, 1);
		hF(glassIn ? gOsdView : gOsdWin, "setAlphaValue:", alpha);   /* sel-ok: NSView 10.5, glass is 26 */
		return;
	}
	h0(ctx, "beginGrouping");
	id cur = h0(ctx, "currentContext");
	hD(cur, "setDuration:", secs);
	id tf = hC("CAMediaTimingFunction");
	if (tf && hResp(cur, "setTimingFunction:"))
		h1(cur, "setTimingFunction:", h1(tf, "functionWithName:", hStr(alpha > 0.5 ? "easeOut" : "easeInEaseOut")));
	id an = h0(gOsdWin, "animator");
	((void (*)(id, SEL, NSRect, BOOL))objc_msgSend)(an, hS("setFrame:display:"), to, 1);
	if (glassIn)                                   /* rev1222: replaces a fade-out still running on the window */
		hF(an, "setAlphaValue:", 1.0);
	hF(glassIn ? h0(gOsdView, "animator") : an, "setAlphaValue:", alpha);   /* sel-ok: NSView animator 10.5, glass is 26 */
	h0(ctx, "endGrouping");
}
static void hudTimer(CFRunLoopTimerRef t, void *info) {
	double now = CFAbsoluteTimeGetCurrent();
	int classic = !hC("NSAnimationContext");      /* 10.4: our own fade, 30 ms steps for 0.5 s */
	if (gOsdState == 1 && now >= gOsdUntil - 0.01) {
		gOsdState = 2;
		if (classic) {
			gOsdAlpha = 1.0;
			CFRunLoopTimerSetNextFireDate(t, now + 0.03);
			return;
		}
		NSRect up = gOsdRect;
		if (gOsdStyle == 3 && !hudWsFlag("accessibilityDisplayShouldReduceMotion"))
			up.origin.y += 6;
		hudAnimate(up, 0.0, gOsdStyle == 3 ? 0.35 : 0.5);
		CFRunLoopTimerSetNextFireDate(t, now + (gOsdStyle == 3 ? 0.4 : 0.55));
	} else if (gOsdState == 2) {
		if (classic && (gOsdAlpha -= 0.06) > 0.0) {
			hF(gOsdWin, "setAlphaValue:", gOsdAlpha);
			CFRunLoopTimerSetNextFireDate(t, now + 0.03);
			return;
		}
		h1(gOsdWin, "orderOut:", (id)0);           /* gone: nothing of ours runs any more */
		gOsdState = 0;
		CFRunLoopTimerSetNextFireDate(t, now + 1.0e9);
	} else if (gOsdState == 1) {
		CFRunLoopTimerSetNextFireDate(t, gOsdUntil);
	}
}
static void hudArm(double at) {
	if (!gOsdFade) {
		gOsdFade = CFRunLoopTimerCreate(0, at, 1.0e9, 0, 0, hudTimer, 0);   /* one-shot in practice: re-armed */
		CFRunLoopAddTimer(CFRunLoopGetMain(), gOsdFade, kCFRunLoopCommonModes);
	} else
		CFRunLoopTimerSetNextFireDate(gOsdFade, at);
}

static void osdPresent(double secs) {
	id screen = hudScreen();
	if (!screen)
		return;
	int d = hudDarwin(), look = hudLookFor(d), dark = look ? hudIsDark(d) : 0;
	CGFloat sc = hResp(screen, "backingScaleFactor") ? (CGFloat)hGetF(screen, "backingScaleFactor") :
		hResp(screen, "userSpaceScaleFactor") ? (CGFloat)hGetF(screen, "userSpaceScaleFactor") : 1.0;
	if (sc < 1.0 || sc > 4.0)
		sc = 1.0;
	int changed = !gOsdWin || look != gOsdStyle || dark != gOsdDark;
	if (changed || sc != gOsdScale)
		hudReleaseImages();
	gOsdStyle = look;
	gOsdDark = dark;
	gOsdScale = sc;
	hudLayout();
	NSRect wr = hudPlace(screen);
	if (!gOsdWin) {
		gOsdWin = ((id (*)(id, SEL, NSRect, unsigned long, unsigned long, BOOL))objc_msgSend)(h0(hC("NSWindow"), "alloc"),
			hS("initWithContentRect:styleMask:backing:defer:"), wr, 0, 2, 0);   /* borderless, buffered */
		if (!gOsdWin)
			return;
		hB(gOsdWin, "setReleasedWhenClosed:", 0);
		hB(gOsdWin, "setOpaque:", 0);
		h1(gOsdWin, "setBackgroundColor:", h0(hC("NSColor"), "clearColor"));
		hB(gOsdWin, "setIgnoresMouseEvents:", 1);
		hL(gOsdWin, "setLevel:", 1000);            /* above everything but the screen saver */
		if (darwinMajor() >= 11)                   /* all Spaces, stationary, not in window cycling, over full screen */
			hL(gOsdWin, "setCollectionBehavior:", 1 | 16 | 64 | 256);
		gOsdView = ((id (*)(id, SEL, NSRect))objc_msgSend)(h0(hC("AcerOSDView"), "alloc"), hS("initWithFrame:"), hR(0, 0, gOsdW, gOsdH));
	}
	if (changed || (gOsdFxKind && gOsdFx && gOsdStyle == 3))
		hudBuildFx();                              /* glass: its radius follows the panel's height */
	if (gOsdFx) {
		((void (*)(id, SEL, NSRect))objc_msgSend)(gOsdFx, hS("setFrame:"), hR(0, 0, wr.size.width, wr.size.height));
		if (gOsdFxKind == 1) {
			id layer = h0(gOsdFx, "layer");
			if (layer)
				hF(layer, "setCornerRadius:", hudRadius());
		}
	}
	((void (*)(id, SEL, NSRect))objc_msgSend)(gOsdView, hS("setFrame:"), hR(0, 0, gOsdW, gOsdH));
	hB(gOsdView, "setNeedsDisplay:", 1);
	gOsdRect = wr;
	int motion = gOsdStyle == 3 && !hudWsFlag("accessibilityDisplayShouldReduceMotion");
	if (gOsdState != 1 || changed) {
		NSRect from = wr;
		if (motion && gOsdState == 0)
			from.origin.y += 10;                   /* Tahoe: drops in from under the menu bar */
		if (gOsdState == 0 || changed) {
			((void (*)(id, SEL, NSRect, BOOL))objc_msgSend)(gOsdWin, hS("setFrame:display:"), from, 0);
			if (!(gOsdFxKind == 2 && gOsdState == 2))   /* rev1222: mid-exit glass comes back in hudAnimate */
				hF(gOsdWin, "setAlphaValue:", gOsdStyle == 0 || gOsdFxKind == 2 ? 1.0 : 0.0);   /* the classic bezel simply appears */
			if (gOsdFxKind == 2)
				hF(gOsdView, "setAlphaValue:", 0.0);   /* sel-ok: NSView 10.5, glass is 26. osdglass1: glass live from the first frame, content fades in */
		}
		h0(gOsdWin, "orderFrontRegardless");
		if (gOsdStyle) {
			hudAnimate(wr, 1.0, gOsdState == 2 ? 0.12 : motion ? 0.28 : 0.15);
		}
		else {
			((void (*)(id, SEL, NSRect, BOOL))objc_msgSend)(gOsdWin, hS("setFrame:display:"), wr, 1);
			hF(gOsdWin, "setAlphaValue:", 1.0);
		}
	} else                                         /* already up: same place, new content, no new animation */
		((void (*)(id, SEL, NSRect, BOOL))objc_msgSend)(gOsdWin, hS("setFrame:display:"), wr, 1);
	gOsdState = 1;
	gOsdUntil = CFAbsoluteTimeGetCurrent() + secs;
	hudArm(gOsdUntil);
}

/* icon = MON_ICON_* or HUD_G_*, level 0 - 16 or -1 (with steps > 0: step 0 - steps), title; sub = a second line or 0 */
static double gHudSecs = 1.5;                     /* shots7f D: how long hudShow keeps the panel up */
static void hudShow(int icon, int level, int steps, const char *text, const char *sub) {
	if (!mon_pref_get_int("ShowOSD", 0, 1, 1))
		return;
	gOsdCard = 0;
	gOsdIcon = icon;
	if ((!text || !text[0]) && hudLookFor(hudDarwin()) == 3)   /* Tahoe's panels always name what changed */
		text = icon == MON_ICON_SUN ? "Display" : icon == HUD_G_KBD || icon == HUD_G_KBD_OFF ? "Keyboard" : text;
	gOsdSteps = steps >= 1 && steps <= 16 && level >= 0 ? steps : 0;
	gOsdLevel = level < 0 ? -1 : gOsdSteps ? (level > steps ? steps : level) : level > 16 ? 16 : level;
	snprintf(gOsdText, sizeof(gOsdText), "%s", text ? text : "");
	snprintf(gOsdSub, sizeof(gOsdSub), "%s", sub ? sub : "");
	osdPresent(gHudSecs);
}
/* shots7f D (growl): a notice that had nowhere else to go (10.4 - 10.7 without Growl), 4 s on the display */
__attribute__((unused)) static void osdShowNotice(int icon, const char *text, const char *sub) {
	gHudSecs = sub && sub[0] ? 6.0 : 4.0;          /* r2: time to read the text too */
	gOsdNote = 1;
	hudShow(icon, -1, 0, text, sub);
	gOsdNote = 0;
	gHudSecs = 1.5;
}
__attribute__((unused)) static void osdShowSub(int icon, int level, const char *text, const char *sub) { hudShow(icon, level, 0, text, sub); }
static void osdShow(int icon, int level, const char *text) { hudShow(icon, level, 0, text, 0); }
/* a setting with a few steps (keyboard light 0 - 2, fan 0 - 4): one segment per step */
__attribute__((unused)) static void osdShowSteps(int icon, int step, int steps, const char *text) {
	hudShow(icon, step, steps, text, 0);
}
/* the app's own card (gHudCardDraw), gHudCardW x gHudCardH on the square looks */
__attribute__((unused)) static void osdPresentCard(double secs) {
	if (!mon_pref_get_int("ShowOSD", 0, 1, 1))
		return;
	gOsdCard = 1;
	osdPresent(secs);
}
