/* mon_istat.inc - iStat Menus-style dropdowns for the per-reading menu bar items, and the Keep Awake cup as its own
 * menu bar item (on request,
 * "more detailed prettier drop downs with better graphs, go over everything iStat menus does for its drop downs and
 * add ALOT of the same features and layout", "including drop down use in leopard").
 * Included by mon_readitems.inc just before riFill (patch_istat8.py).
 *
 * Layout of each reading's menu (iStat Menus 7 order): section header, the big history graph (two series mirrored for
 * network), the last hour (minute averages), the detail rows (label left, value right, like the main menu), a second
 * section where iStat has one (per core, graphics, memory kinds, volumes, interfaces, sensors, Bluetooth batteries),
 * the top five processes for processor and memory, then the actions.
 *
 * Leopard: the menus were filled twice (menuNeedsUpdate: and then menuWillOpen:, both mapped to aMenuWillOpen), so on
 * 10.5 the menu was rebuilt while it was already being put on screen (wrong size, empty or stale rows). Now it is
 * built only in menuNeedsUpdate: (10.3+); menuWillOpen: (10.5+) just marks it open. While a reading menu is open the
 * values, graphs and process lists are updated in place every 2 s from the app's 0.5 s tick (no timer of its own,
 * nothing at all runs while every menu is closed, so nothing here can keep the laptop awake).
 * 10.4 (no menu item views): the same content as plain rows, no pictures. */

extern FILE *popen(const char *cmd, const char *mode);
extern int pclose(FILE *f);
extern char *fgets(char *s, int n, FILE *f);

#define IS_W   ROW_W
#define IS_GW  (IS_W - 24.0)                               /* graph width: 12 pt in from both sides of the 288 pt menu */
#define IS_MAXSLOT 96
static int isOpen = -1;                            /* the reading whose menu is open (RD_*), -1 none; RD_N = the cup */
static int isUpd;                                  /* 1: update the views made last time, in the same order */
static id isSlot[IS_MAXSLOT];
static unsigned isSlotKey[IS_MAXSLOT];             /* what each view showed when it was made (label hash) */
static int isSlotN, isSlotOk, isSlotTot;            /* r1: isSlotTot: how many views the last full fill made */
static void isForget(void) {                       /* revc10b: the menus are about to go, with the views in isSlot */
	isOpen = isKickMid = -1;
	isSlotN = isSlotOk = isSlotTot = 0;
	memset(isSlotKey, 0, sizeof(isSlotKey));
	memset(isSlot, 0, sizeof(isSlot));
}
static int isDbg;                                  /* r1: debugView() when the menu was filled: the expert rows show */
static id isCupItem, isCupMenu;

/* ---- history: net in / out (raw bytes/s) beside rdHist, and a minute average per reading for the last hour ---- */
#define IS_HOUR 60
static int isNRx[RD_HIST], isNTx[RD_HIST], isNn, isNp;
static unsigned char isHr[RD_N][IS_HOUR];
static int isHrN[RD_N], isHrP[RD_N], isMinSum[RD_N], isMinCnt[RD_N];
static CFAbsoluteTime isMinAt[RD_N];

static void isNetRates(int *rx, int *tx) {
	*rx = *tx = 0;
	for (int i = 0; rdHaveS && i < rdS.nnet; i++)
		if (rdS.net[i].link == 1) {
			if (rdS.net[i].rx_rate != MON_NA && rdS.net[i].rx_rate > 0) *rx += rdS.net[i].rx_rate;
			if (rdS.net[i].tx_rate != MON_NA && rdS.net[i].tx_rate > 0) *tx += rdS.net[i].tx_rate;
		}
}
/* from rdApply, once per sample of a shown reading */
static void isSample(int mid, const RdVal *v) {
	if (mid == RD_NETWORK) {
		isNetRates(&isNRx[isNp], &isNTx[isNp]);
		isNp = (isNp + 1) % RD_HIST;
		if (isNn < RD_HIST) isNn++;
	}
	CFAbsoluteTime now = CFAbsoluteTimeGetCurrent();
	if (!isMinAt[mid] || now < isMinAt[mid]) isMinAt[mid] = now;
	if (v->ok) {
		isMinSum[mid] += v->pct < 0 ? 0 : v->pct;
		isMinCnt[mid]++;
	}
	if (now - isMinAt[mid] >= 60.0) {              /* by the clock: a nap or a sleep leaves a gap, not a stretch */
		if (isMinCnt[mid]) {
			isHr[mid][isHrP[mid]] = (unsigned char)(isMinSum[mid] / isMinCnt[mid]);
			isHrP[mid] = (isHrP[mid] + 1) % IS_HOUR;
			if (isHrN[mid] < IS_HOUR) isHrN[mid]++;
		}
		isMinSum[mid] = isMinCnt[mid] = 0;
		isMinAt[mid] = now;
	}
}

/* ---- rows ---- */
static int isClassic(void) {
#ifdef __i386__
	return gClassic;
#else
	return 0;
#endif
}
static unsigned isHash(const char *k) {
	unsigned h = 2166136261u;
	while (k && *k) h = (h ^ (unsigned char)*k++) * 16777619u;
	return h;
}
/* update mode: the next view made last time, 0 once out of step (a row came or went: the rest stays as it was,
   never a value beside the wrong label, and isFill then makes the menu anew) */
static id isNextSlot(const char *key) {
	if (!isSlotOk || isSlotN >= IS_MAXSLOT || isSlotKey[isSlotN] != isHash(key)) { isSlotOk = 0; return 0; }
	return isSlot[isSlotN++];
}
static void isKeep(id v, const char *key) {
	if (isSlotN < IS_MAXSLOT) { isSlotKey[isSlotN] = isHash(key); isSlot[isSlotN++] = v; }
}
static void isHeader(id m, const char *t, int icon) {
	if (!isUpd) addHeader(m, t, icon);
}
/* "Label        value": grey label left, value right (the main menu's rows); dot >= 0: a coloured key square first */
static id isDotColour(int dot);
static void isKV(id m, const char *l, const char *val, int dot, const char *tip) {   /* r1: tip = the row's help tag */
#ifdef __i386__
	if (gClassic) {
		char t[200];
		snprintf(t, sizeof(t), "%s: %s", l, val);
		id it = addItem(m, t, 0, 0);
		mBool(it, "setEnabled:", 0);
		if (tip) m1(it, "setToolTip:", ns(tip));
		return;
	}
#endif
	if (isUpd) {
		id f = isNextSlot(l);
		if (f) m1(f, "setStringValue:", ns(val));
		return;
	}
	id v = mRect(m0(C("NSView"), "alloc"), "initWithFrame:", R(0, 0, IS_W, ROW_H));
	mLong(v, "setAutoresizingMask:", 2);
	if (tip) m1(v, "setToolTip:", ns(tip));
	CGFloat lx = INSET_L - 2;
	if (dot >= 0) {                                /* a key square for the memory bar */
		NSSize sz = {9.0, 9.0};
		id img = ((id (*)(id, SEL, NSSize))objc_msgSend)(m0(C("NSImage"), "alloc"), S("initWithSize:"), sz);
		MonHi hi;
		mon_hi_begin(&hi, img);
		do {
			rdFill(rdRound(0.5, 0.5, 8, 8, 2.0), isDotColour(dot));
		} while (mon_hi_next(&hi));
		id iv = mRect(m0(C("NSImageView"), "alloc"), "initWithFrame:", R(lx + 1, 4, 9, 9));
		m1(iv, "setImage:", img);
		m0(img, "release");
		m1(v, "addSubview:", iv);
		m0(iv, "release");
		lx += 14;
	}
	id lb = label(v, R(lx, LBL_Y, LABEL_W + 30 - (lx - INSET_L + 2), LBL_H), l, mFloat(C("NSFont"), "systemFontOfSize:", FONT_SZ),
		tgrey(0.42), 0);
	mLong(lb, "setAutoresizingMask:", 4);
	CGFloat vx = INSET_L + LABEL_W - 12;           /* shots1222: a short label leaves its room to the value */
	NSSize ls = ((NSSize (*)(id, SEL))objc_msgSend)(m0(lb, "cell"), S("cellSize"));   /* sel-ok: NSCell 10.0 */
	if (ls.width > 8 && lx + ls.width + 6 < vx) vx = lx + ls.width + 6;
	id f = label(v, R(vx, LBL_Y, IS_W - INSET_R - vx, LBL_H), val,
		rdFont(FONT_SZ, 0), tgrey(0.0), 1);         /* r1: digits of one width */
	mLong(f, "setAutoresizingMask:", 1);
	addViewItem(m, v);
	isKeep(f, l);
}
/* a process row: the name gets the room, the value is short */
static void isProcRow(id m, const char *name, const char *val, const char *tip) {
#ifdef __i386__
	if (gClassic) { isKV(m, name, val, -1, tip); return; }
#endif
	if (isUpd) {
		id a = isNextSlot("proc"), b = isNextSlot("proc");
		if (a) m1(a, "setStringValue:", ns(name));
		if (b) m1(b, "setStringValue:", ns(val));
		return;
	}
	id v = mRect(m0(C("NSView"), "alloc"), "initWithFrame:", R(0, 0, IS_W, ROW_H));
	mLong(v, "setAutoresizingMask:", 2);
	if (tip) m1(v, "setToolTip:", ns(tip));
	id a = label(v, R(INSET_L - 2, LBL_Y, IS_W - INSET_L - INSET_R - 70, LBL_H), name, mFloat(C("NSFont"), "systemFontOfSize:", FONT_SZ),
		tgrey(0.42), 0);                           /* r1: name grey, value dark, as every other row */
	id b = label(v, R(IS_W - INSET_R - 70, LBL_Y, 70, LBL_H), val, rdFont(FONT_SZ, 0), tgrey(0.0), 1);
	mLong(b, "setAutoresizingMask:", 1);
	addViewItem(m, v);
	isKeep(a, "proc");
	isKeep(b, "proc");
}
/* a picture row (graph, bars); img is +1 and released here. 10.4: nothing */
static void isPic(id m, id img, CGFloat h, const char *tip) {
#ifdef __i386__
	if (gClassic) { m0(img, "release"); return; }
#endif
	char key[16];
	snprintf(key, sizeof(key), "pic%d", (int)h);   /* r1: another height (one more bar) is another view */
	if (isUpd) {
		id iv = isNextSlot(key);
		if (iv) m1(iv, "setImage:", img);
		m0(img, "release");
		return;
	}
	id v = mRect(m0(C("NSView"), "alloc"), "initWithFrame:", R(0, 0, IS_W, h + 6));
	if (tip) m1(v, "setToolTip:", ns(tip));
	id iv = mRect(m0(C("NSImageView"), "alloc"), "initWithFrame:", R(12, 3, IS_GW, h));
	m1(iv, "setImage:", img);
	m0(img, "release");
	mLong(iv, "setImageScaling:", 2);              /* NSImageScaleNone: drawn at its own size */
	m1(v, "addSubview:", iv);
	m0(iv, "release");
	addViewItem(m, v);
	isKeep(iv, key);
}

/* ---- colours (owner 10 Dec: big graphs blue, second series orange, warnings orange / red, bars green) ---- */
static id isBlue(void)   { return rgba(0.04, 0.48, 1.00, 1.0); }
static id isOrange(void) { return rgba(1.00, 0.58, 0.00, 1.0); }
static id isRed(void)    { return rgba(0.92, 0.24, 0.22, 1.0); }
static id isGreen(void)  { return rgba(0.25, 0.72, 0.29, 1.0); }   /* the pane's green family (Aqua #54B33D, system green) */
static id isDotColour(int dot) {
	switch (dot) {
	case 0: return rgba(0.95, 0.42, 0.18, 1.0);   /* wired */
	case 1: return isBlue();                      /* apps */
	case 2: return rgba(0.62, 0.38, 0.92, 1.0);   /* compressed */
	case 3: return rgba(0.45, 0.70, 0.95, 1.0);   /* cached */
	case 5: return isGreen();                     /* menumerge1: the charge, and the line over it */
	case 6: return isOrange();
	default: return rdAlpha(rdInk ? rdInk : grey(0.5), 0.25);   /* free */
	}
}
static id isInk(void) { return isClassic() || !rdDark() ? grey(0.0) : grey(1.0); }

/* ---- drawing ---- */
static id isImgNew(CGFloat w, CGFloat h, MonHi *hi) {   /* then: do { ...draw... } while (mon_hi_next(&hi)); */
	NSSize sz = {w, h};
	id img = ((id (*)(id, SEL, NSSize))objc_msgSend)(m0(C("NSImage"), "alloc"), S("initWithSize:"), sz);
	mon_hi_begin(hi, img);
	rdInk = isInk();
	return img;
}
static void isSmallText(CGFloat x, CGFloat y, const char *s, id colour, int right) {
	id f = mFloat(C("NSFont"), "systemFontOfSize:", th2Menu() ? 11.0 : 10.0);   /* ui7l: 9 -> 10 pt, on a backing (owner: legibility); acer-tahoe2: 11 on 26 */
	id keep = rdInk;
	int d = rdDraw;
	rdInk = colour;
	rdDraw = 0;
	CGFloat w = rdText(0, 0, s, f, 0);
	rdFill(rdRound((right ? x - w : x) - 4, y - 1, w + 8, th2Menu() ? 14 : 13, th2Menu() ? 7.0 : 3.0),   /* acer-tahoe2: a capsule on 26 */
		rdAlpha(isClassic() || !rdDark() ? grey(1.0) : grey(0.08), 0.85));
	rdDraw = 1;
	rdText(right ? x - w : x, y, s, f, 0);
	rdDraw = d;
	rdInk = keep;
}
/* graph frame: a faint fill, a subtle border and quarter lines */
static void isFrame(CGFloat w, CGFloat h) {
	rdFill(rdRound(0.5, 0.5, w - 1, h - 1, 4.0), rdAlpha(rdInk, th2Menu() ? 0.05 : 0.035));
	if (!th2Menu()) {                              /* acer-tahoe3: Tahoe drops the border: the fill alone */
		id fr = rdRound(0.5, 0.5, w - 1, h - 1, 4.0);
		((void (*)(id, SEL, CGFloat))objc_msgSend)(fr, S("setLineWidth:"), 1.0);
		m0(rdAlpha(rdInk, 0.20), "set");
		m0(fr, "stroke");
	}
	for (int g = 1; g < 4; g++) {
		id p = m0(C("NSBezierPath"), "bezierPath");
		CGFloat y = 0.5 + (int)(g * h / 4.0);
		rdMove(p, 4, y, 0);
		rdMove(p, w - 4, y, 1);
		((void (*)(id, SEL, CGFloat))objc_msgSend)(p, S("setLineWidth:"), 0.5);
		m0(rdAlpha(rdInk, 0.10), "set");
		m0(p, "stroke");
	}
}
static int isLineOnly;                             /* menumerge1: the second series over the first */
static int isTwo(int mid) {                        /* the menu shows two values: the graphics card only where its load is known */
	return rdMate(mid) >= 0 && (mid != RD_GPU_TEMP || (rdHaveS && rdS.gpu_pct != MON_NA));
}
/* one series: v[0..n-1] oldest first (n <= slots), scaled to top; dir 1 up from base, -1 down from base */
static void isSeries(const int *v, int n, int slots, double top, id col, CGFloat x0, CGFloat w, CGFloat base, CGFloat span,
	int dir) {
	if (n < 2 || top <= 0) return;
	CGFloat step = (w - 6) / (slots - 1), xs = x0 + 3 + (slots - n) * step, x = xs;
	id area = m0(C("NSBezierPath"), "bezierPath"), line = m0(C("NSBezierPath"), "bezierPath");
	for (int i = 0; i < n; i++) {
		double f = v[i] < 0 ? 0 : v[i] / top;
		if (f > 1) f = 1;
		CGFloat y = base + dir * span * f;
		x = xs + i * step;
		if (!i) { rdMove(area, x, base, 0); rdMove(line, x, y, 0); }
		else rdMove(line, x, y, 1);
		rdMove(area, x, y, 1);
	}
	rdMove(area, x, base, 1);
	m0(area, "closePath");
	id G = C("NSGradient");                        /* 10.5+: the area fades out toward the base line */
	if (isLineOnly)
		;
	else if (G) {
		id g = ((id (*)(id, SEL, id, id))objc_msgSend)(m0(G, "alloc"), S("initWithStartingColor:endingColor:"),
			rdAlpha(col, 0.05), rdAlpha(col, 0.38));
		((void (*)(id, SEL, id, CGFloat))objc_msgSend)(g, S("drawInBezierPath:angle:"), area, dir > 0 ? 90.0 : 270.0);   /* sel-ok: NSGradient 10.5+, G is nil on 10.4 */
		m0(g, "release");
	} else
		rdFill(area, rdAlpha(col, 0.25));
	((void (*)(id, SEL, CGFloat))objc_msgSend)(line, S("setLineWidth:"), th2Menu() ? 2.0 : 1.5);
	mLong(line, "setLineJoinStyle:", 1);
	if (th2Menu())
		mLong(line, "setLineCapStyle:", 1);        /* acer-tahoe3 */
	m0(col, "set");
	m0(line, "stroke");
	if (th2Menu() && n > 0) {                      /* acer-tahoe3: the newest sample */
		double f = v[n - 1] < 0 ? 0 : v[n - 1] / top;
		CGFloat y = base + dir * span * (f > 1 ? 1 : f);
		rdFill(rdRound(x - 3.5, y - 3.5, 7, 7, 3.5), rdDark() ? grey(0.16) : grey(1.0));
		rdFill(rdRound(x - 2.25, y - 2.25, 4.5, 4.5, 2.25), col);
	}
}
/* nice top for a rate scale: 1, 2, 5 x 10^n bytes/s, at least 10 KB/s */
static double isNiceTop(int mx) {
	double t = 10240;
	while (t < mx) {
		double a = t * 2, b = t * 5;
		if (a >= mx) return a;
		if (b >= mx) return b;
		t *= 10;
	}
	return t;
}
/* the main graph for a reading: 264 x h; returns +1 */
static id isGraph(int mid, CGFloat h) {
	MonHi hi;
	id img = isImgNew(IS_GW, h, &hi);
	do {
		isFrame(IS_GW, h);
		char a[48], b[48];
		if (mid == RD_NETWORK) {                       /* in up from the middle (blue), out down (orange), iStat style */
			int rx[RD_HIST], tx[RD_HIST], n = isNn, mx = 0;
			for (int i = 0; i < n; i++) {
				int k = (isNp - n + i + RD_HIST) % RD_HIST;
				rx[i] = isNRx[k];
				tx[i] = isNTx[k];
				if (rx[i] > mx) mx = rx[i];
				if (tx[i] > mx) mx = tx[i];
			}
			double top = isNiceTop(mx);
			CGFloat mid0 = (int)(h / 2) + 0.5;
			isSeries(rx, n, RD_HIST, top, isBlue(), 0, IS_GW, mid0, h / 2 - 3, 1);
			isSeries(tx, n, RD_HIST, top, isOrange(), 0, IS_GW, mid0, h / 2 - 3, -1);
			mon_rate((int)top, a, sizeof(a));
			isSmallText(5, h - 13, a, rdAlpha(rdInk, 0.55), 0);
			snprintf(b, sizeof(b), "In");
			isSmallText(IS_GW - 5, h - 13, b, isBlue(), 1);
			isSmallText(IS_GW - 5, 2, "Out", isOrange(), 1);
		} else {
			int v[RD_HIST], n = rdHn[mid];
			for (int i = 0; i < n; i++)
				v[i] = rdHist[mid][(rdHp[mid] - n + i + RD_HIST) % RD_HIST];
			id col = isBlue();
			if (isTwo(mid)) {                         /* menumerge1: the load or the charge filled, the other over it */
				int s = rdSolid(mid), l = rdOver(mid);
				n = rdHn[s];
				for (int i = 0; i < n; i++)
					v[i] = rdHist[s][(rdHp[s] - n + i + RD_HIST) % RD_HIST];
				isSeries(v, n, RD_HIST, 100.0, mid == RD_BATTERY ? isGreen() : isBlue(), 0, IS_GW, 3, h - 6, 1);
				n = rdHn[l];
				for (int i = 0; i < n; i++)
					v[i] = rdHist[l][(rdHp[l] - n + i + RD_HIST) % RD_HIST];
				col = mid != RD_BATTERY && n && v[n - 1] >= 95 ? isRed() : isOrange();
				isLineOnly = 1;                        /* isSeries below draws it */
			} else if (mid == RD_GPU_TEMP) {          /* the hot band: an orange line at 85 % of Tj max */
				id p = m0(C("NSBezierPath"), "bezierPath");
				CGFloat y = 3 + (h - 6) * 0.85;
				rdMove(p, 4, y, 0);
				rdMove(p, IS_GW - 4, y, 1);
				CGFloat dash[2] = {3, 3};
				((void (*)(id, SEL, CGFloat *, long, CGFloat))objc_msgSend)(p, S("setLineDash:count:phase:"), dash, 2, 0);
				((void (*)(id, SEL, CGFloat))objc_msgSend)(p, S("setLineWidth:"), 1.0);
				m0(rdAlpha(isOrange(), 0.7), "set");
				m0(p, "stroke");
				if (n && v[n - 1] >= 85) col = v[n - 1] >= 95 ? isRed() : isOrange();
			}
			isSeries(v, n, RD_HIST, 100.0, col, 0, IS_GW, 3, h - 6, 1);
			isLineOnly = 0;
			const char *top = isTwo(mid) || mid == RD_MEMORY ? "100 %" : 0;
			if (top) isSmallText(5, h - 13, top, rdAlpha(rdInk, 0.55), 0);
		}
		isSmallText(5, 2, "4 min", rdAlpha(rdInk, 0.45), 0);   /* r1: at the oldest samples, not over the newest */
	} while (mon_hi_next(&hi));
	return img;
}
static id isHourGraph(int mid, CGFloat h) {
	MonHi hi;
	id img = isImgNew(IS_GW, h, &hi);
	do {
		isFrame(IS_GW, h);
		int v[IS_HOUR], n = isHrN[mid];
		for (int i = 0; i < n; i++)
			v[i] = isHr[mid][(isHrP[mid] - n + i + IS_HOUR) % IS_HOUR];
		int two = isTwo(mid);                    /* menumerge1 */
		if (two) {
			int s = rdSolid(mid), l = rdOver(mid), m = isHrN[s];
			int u[IS_HOUR];
			for (int i = 0; i < m; i++)
				u[i] = isHr[s][(isHrP[s] - m + i + IS_HOUR) % IS_HOUR];
			isSeries(u, m, IS_HOUR, 100.0, mid == RD_BATTERY ? isGreen() : isBlue(), 0, IS_GW, 3, h - 6, 1);
			n = isHrN[l];
			for (int i = 0; i < n; i++)
				v[i] = isHr[l][(isHrP[l] - n + i + IS_HOUR) % IS_HOUR];
			isLineOnly = 1;
		}
		isSeries(v, n, IS_HOUR, 100.0, two ? isOrange() : isBlue(), 0, IS_GW, 3, h - 6, 1);
		isLineOnly = 0;
		isSmallText(5, 2, "1 hour", rdAlpha(rdInk, 0.45), 0);
	} while (mon_hi_next(&hi));
	return img;
}
/* level bars, one per line ("Core 1 ▬▬▬▬▬  34 %"): green, orange past 70, red past 90 */
#define IS_BH 16.0                                 /* ui7l: one bar row */
static id isBars(const char *const *names, const int *pct, int n) {
	CGFloat h = n * IS_BH + 2, bx = 86, bw = IS_GW - 86 - 46;   /* shots1222: names at INSET_L; ui7l: room for "Core 4 HT" / "Average" */
	MonHi hi;
	id img = isImgNew(IS_GW, h, &hi);
	do {
		id f = mFloat(C("NSFont"), "systemFontOfSize:", 11.0);
		for (int i = 0; i < n; i++) {
			CGFloat y = h - IS_BH * (i + 1);
			id keep = rdInk;
			rdInk = rdAlpha(keep, 0.55);                 /* r1: the labels' grey */
			rdText(INSET_L - 12, y + 1, names[i], f, 0);   /* the picture starts 12 pt in */
			rdInk = keep;
			int p = pct[i] < 0 ? 0 : pct[i] > 100 ? 100 : pct[i];
			rdFill(rdRound(bx, y + 5, bw, 6, 3.0), rdAlpha(rdInk, 0.14));
			if (p > 0)
				rdFill(rdRound(bx, y + 5, p * bw / 100 < 6 ? 6 : p * bw / 100, 6, 3.0), p >= 90 ? isRed() : p >= 70 ? isOrange() : isGreen());
			char t[16];
			if (pct[i] < 0) snprintf(t, sizeof(t), "\xE2\x80\x94");
			else snprintf(t, sizeof(t), "%d %%", p);
			id k2 = rdInk;
			int d = rdDraw;
			rdDraw = 0;
			CGFloat tw = rdText(0, 0, t, f, 0);
			rdDraw = 1;
			rdText(IS_GW - 4 - tw, y + 1, t, f, 0);
			rdDraw = d;
			rdInk = k2;
		}
	} while (mon_hi_next(&hi));
	return img;
}
/* memory: one stacked bar, wired / apps / compressed / cached, free as the track */
static id isMemBar(const long long *part, long long total) {
	MonHi hi;
	id img = isImgNew(IS_GW, 16, &hi);
	do {
		rdFill(rdRound(0.5, 3, IS_GW - 1, 10, 5.0), rdAlpha(rdInk, 0.14));
		CGFloat x = 0.5;
		for (int i = 0; i < 4 && total > 0; i++) {
			CGFloat w = (IS_GW - 1) * (double)part[i] / (double)total;
			if (w < 0.5) continue;
			if (x + w > IS_GW - 0.5) w = IS_GW - 0.5 - x;
			NSRect r = {{x, 3}, {w, 10}};
			if (th2Menu()) {                           /* acer-tahoe3: System Settings' storage bar: segments in one capsule, 1 pt apart */
				m0(C("NSGraphicsContext"), "saveGraphicsState");
				m0(rdRound(0.5, 3, IS_GW - 1, 10, 5.0), "addClip");
				if (w > 2) r.size.width -= 1;
			}
			m0(isDotColour(i), "set");
			((void (*)(id, SEL, NSRect))objc_msgSend)(C("NSBezierPath"), S("fillRect:"), r);
			if (th2Menu())
				m0(C("NSGraphicsContext"), "restoreGraphicsState");
			x += w;
		}
		if (!th2Menu()) {
			id fr = rdRound(0.5, 3, IS_GW - 1, 10, 5.0);   /* round the ends: stroke the outline in the menu's own fill */
			((void (*)(id, SEL, CGFloat))objc_msgSend)(fr, S("setLineWidth:"), 1.0);
			m0(rdAlpha(rdInk, 0.18), "set");
			m0(fr, "stroke");
		}
	} while (mon_hi_next(&hi));
	return img;
}
/* the battery, big: outline, level fill, the percent beside it */
static id isBigBattery(int pct, int charging) {
	MonHi hi;
	id img = isImgNew(IS_GW, 30, &hi);
	do {
		id o = rdRound(2.5, 4.5, 52, 22, th2Menu() ? 7.0 : 5.0);   /* acer-tahoe3 */
		((void (*)(id, SEL, CGFloat))objc_msgSend)(o, S("setLineWidth:"), 1.5);
		m0(rdAlpha(rdInk, 0.55), "set");
		m0(o, "stroke");
		rdFill(rdRound(56, 11, 3, 8, 1.5), rdAlpha(rdInk, 0.55));
		int p = pct < 0 ? 0 : pct > 100 ? 100 : pct;
		if (p > 0)
			rdFill(rdRound(5.5, 7.5, 46.0 * p / 100.0 < 4 ? 4 : 46.0 * p / 100.0, 16, th2Menu() ? 4.0 : 3.0),
				p <= 10 ? isRed() : p <= 20 ? isOrange() : isGreen());
		if (charging) {                                /* a bolt */
			id b = m0(C("NSBezierPath"), "bezierPath");
			rdMove(b, 31, 24, 0); rdMove(b, 24, 14.5, 1); rdMove(b, 29.5, 14.5, 1);
			rdMove(b, 27, 6, 1); rdMove(b, 34, 16, 1); rdMove(b, 28.5, 16, 1);
			m0(b, "closePath");
			rdFill(b, grey(1.0));
		}
		char t[16];
		snprintf(t, sizeof(t), pct < 0 ? "\xE2\x80\x94" : "%d %%", p);
		rdText(70, 6, t, mFloat(C("NSFont"), "systemFontOfSize:", 17.0), 0);
	} while (mon_hi_next(&hi));
	return img;
}

/* ui7m-c5 (check_open_main2): ps and df run on a worker thread while a reading menu that shows them is open; the
   menus fill from the last result (two slots each: the worker writes one while the menu reads the other) */
typedef const struct __CFArray *CFArrayRef;
extern CFTypeID CFArrayGetTypeID(void);
extern CFIndex CFArrayGetCount(CFArrayRef);
extern const void *CFArrayGetValueAtIndex(CFArrayRef, CFIndex);
#include "mon_gpuapps.inc"
#define IS_GPUA 256                                /* gpumenu1: isBgWork's bit for gpuaTake() */
static int isGpuKind = -1;                         /* the kind of list the Graphics menu was made for; -1: no answer yet */
#define IS_JOBS 8                                  /* istat9: 3 - 6 are is9Work's (mon_istat9.inc) */
static const char *kIsCmd[3] = {"LC_ALL=C /bin/ps -axcro pcpu,comm 2>/dev/null",
	"LC_ALL=C /bin/ps -axcmo rss,comm 2>/dev/null", "LC_ALL=C /bin/df -kl 2>/dev/null"};
static char isOut[IS_JOBS][2][32768];
static volatile int isCur[IS_JOBS] = {-1, -1, -1, -1, -1, -1, -1, -1}, isBusy, isMask, isEmpty, isPend, isKickMid = -1;
static void isFill(int mid, int upd);
static char *isGets(char *line, int n, const char **pos);
static const char *isResult(int k);
static void isTemp(id m, const char *name, int c, const char *tip);
#include "mon_istat9.inc"                      /* istat9: weather, per-program use, disk health */
static void isBgWork(id self, SEL _c, id arg) {
	id pool = m0(m0(C("NSAutoreleasePool"), "alloc"), "init");
	for (int k = 0; k < IS_JOBS; k++) {
		if (!(isMask & (1 << k)))
			continue;
		int s = isCur[k] == 0 ? 1 : 0, got = 1;
		static char cmd[2048];
		for (int step = 0; ; step++) {             /* istat9: jobs from 3 on may take more than one command */
			const char *c = k < 3 ? (step ? 0 : kIsCmd[k]) : is9Step(k, step, cmd, sizeof(cmd), isOut[k][s], sizeof(isOut[k][s]));
			char *to = k < 3 ? isOut[k][s] : is9Raw, l[512];
			size_t o = 0, room = k < 3 ? sizeof(isOut[k][s]) : sizeof(is9Raw);
			if (!c)
				break;
			FILE *f = popen(c, "r");
			if (!f) {
				got = 0;
				break;
			}
			while (fgets(l, sizeof(l), f)) {
				size_t n = strlen(l);
				if (o + n + 1 < room) {
					memcpy(to + o, l, n);
					o += n;
				}
			}
			pclose(f);
			to[o] = 0;
		}
		if (!got)
			continue;
		is9Done[k] = CFAbsoluteTimeGetCurrent();
		isCur[k] = s;
		is9Seq[k]++;
	}
	if (isMask & IS_GPUA)
		gpuaTake();                                /* gpumenu1: reads the registry, no program is started */
	((void (*)(id, SEL, SEL, id, BOOL))objc_msgSend)(self, S("performSelectorOnMainThread:withObject:waitUntilDone:"),
		S("isBgDone:"), (id)0, 0);
	m0(pool, "release");
}
static void isBgDone(id self, SEL _c, id arg) {   /* main thread: the open menu shows the new numbers */
	int m = isOpen >= 0 ? isOpen : isKickMid, full = is9More(m) || isEmpty || (m == RD_GPU_TEMP && gpuaNow() && gpuaNow()->kind != isGpuKind);   /* istat9b, gpumenu1 */   /* Tiger has no menuWillOpen: (isOpen stays -1) */
	isBusy = 0;
	isEmpty = 0;
	if (!isPend) isKickMid = -1;                   /* istat9: the weather can come in with every menu closed */
	if (m >= 0 && m < RD_N && riMenu[m] && (full || isOpen >= 0 || isClassic()))   /* istat9g: a closed menu is filled when it opens */
		isFill(m, !full);                          /* full: a list that was empty gets its rows now */
	if (isPend) {                                  /* asked for while the worker ran */
		int p = isPend;
		isPend = 0;
		isBusy = 1;
		isMask = p;
		((void (*)(id, SEL, SEL, id, id))objc_msgSend)(C("NSThread"), S("detachNewThreadSelector:toTarget:withObject:"),
			S("isBgWork:"), gTarget, (id)0);
	}
}
static void isStart(int m) {                       /* istat9: jobs for no menu in particular (the weather in the bar) */
	if (isBusy) {
		isPend |= m;
		return;
	}
	isBusy = 1;
	isMask = m;
	((void (*)(id, SEL, SEL, id, id))objc_msgSend)(C("NSThread"), S("detachNewThreadSelector:toTarget:withObject:"),
		S("isBgWork:"), gTarget, (id)0);
}
static void avrcpAgain(void) { isStart(1 << J9_AVRCP); }   /* wifi34 */
static void isKick(int mid) {
	int m = mid == RD_GPU_TEMP ? IS_GPUA : mid == RD_CPU_TEMP || mid == RD_CPU_CLOCK ? 1 : mid == RD_MEMORY ? 2 : mid == RD_DISK ? 4 : 0;
	if (!gTarget)
		return;
	m |= is9Mask(mid);                             /* istat9 */
	if (!m)
		return;
	isKickMid = mid;
	if (isBusy) {
		isPend |= m;
		return;
	}
	isBusy = 1;
	isMask = m;
	((void (*)(id, SEL, SEL, id, id))objc_msgSend)(C("NSThread"), S("detachNewThreadSelector:toTarget:withObject:"),
		S("isBgWork:"), gTarget, (id)0);
}
static char *isGets(char *line, int n, const char **pos) {   /* fgets over a result */
	const char *p = *pos;
	int k = 0;
	if (!p || !*p)
		return 0;
	while (*p && k < n - 1) {
		char c = *p++;
		line[k++] = c;
		if (c == '\n')
			break;
	}
	line[k] = 0;
	*pos = p;
	return line;
}
static const char *isResult(int k) {
	int s = isCur[k];
	if (s < 0) {
		isEmpty = 1;
		return 0;
	}
	return isOut[k][s];
}
/* ---- top processes: ps, only while a menu is open (Tiger's ps has -c, -r, -m and -o too) ---- */
typedef struct { char name[40]; int v10; } IsProc;   /* v10: percent x10, or KB */
static int isTop(int mem, IsProc *o, int want) {
	const char *f = isResult(mem ? 1 : 0);        /* ui7m-c5: the worker's last ps */
	if (!f) return 0;
	char line[256];
	int n = 0, first = 1;
	while (n < want && isGets(line, sizeof(line), &f)) {
		if (first) { first = 0; continue; }          /* the heading */
		int a = 0, b = 0;
		char nm[64] = "";
		size_t l = strlen(line);
		if (l && line[l - 1] == '\n') line[l - 1] = 0;
		if (mem) { if (sscanf(line, " %d %63[^\n]", &a, nm) != 2) continue; }
		else if (sscanf(line, " %d.%d %63[^\n]", &a, &b, nm) != 3) continue;
		if (!strcmp(nm, "ps") || !strcmp(nm, "sh")) continue;
		snprintf(o[n].name, sizeof(o[n].name), "%s", !strcmp(nm, "kernel_task") ? "System (kernel)" :
			!strcmp(nm, "Acer5920GMonitor") ? "AspireSMC" : nm);
		o[n].v10 = mem ? a : a * 10 + b % 10;
		n++;
	}
	return n;
}
static void isProcs(id m, int mem) {
	IsProc p[5];
	int n = isTop(mem, p, 5);
	const char *tip = "The five apps using the most right now.";
	isHeader(m, mem ? "Most Memory" : "Most Processor Use", mem ? MON_ICON_MEMORY : MON_ICON_CPU);
	for (int i = 0; i < 5; i++) {
		char v[32];
		if (i >= n) { isProcRow(m, "", "", tip); continue; }   /* five rows always: the menu keeps its size */
		if (mem) mon_bytes((long long)p[i].v10 * 1024, v, sizeof(v));
		else snprintf(v, sizeof(v), "%d.%d %%", p[i].v10 / 10, p[i].v10 % 10);
		isProcRow(m, p[i].name, v, tip);
	}
}

/* ---- now / high / low / average over the short history ---- */
static void isStats(id m, int mid) {
	char a[48], b[48], t[96];
	int n = rdHn[mid], hi = MON_NA, lo = MON_NA, cnt = 0;
	long long sum = 0;
	for (int i = 0; i < n; i++) {
		int x = rdRaw[mid][(rdHp[mid] - n + i + RD_HIST) % RD_HIST];
		if (x == MON_NA) continue;
		if (hi == MON_NA || x > hi) hi = x;
		if (lo == MON_NA || x < lo) lo = x;
		sum += x;
		cnt++;
	}
	int now = n > 0 ? rdRaw[mid][(rdHp[mid] - 1 + RD_HIST) % RD_HIST] : MON_NA;   /* istat8b: the bar's own sample, */
	if (now == MON_NA) {                          /* so Now and Highest never disagree with the bar */
		RdVal lv;
		rdValue(mid, &lv);
		now = lv.ok ? lv.raw : MON_NA;
	}
	riFmt(mid, now, a, sizeof(a));
	isKV(m, "Now", a, -1, "The latest reading.");
	if (cnt < 2) return;                          /* r1: no rows of dashes */
	riFmt(mid, hi, a, sizeof(a));
	riFmt(mid, lo, b, sizeof(b));
	{                                              /* shots1222: "2516 / 1200 MHz": the unit once */
		char *ua = strrchr(a, ' '), *ub = strrchr(b, ' ');
		if (ua && ub && !strcmp(ua, ub)) *ua = 0;
	}
	snprintf(t, sizeof(t), "%s / %s", a, b);
	isKV(m, "Highest / lowest", t, -1, "The highest and lowest readings of the last 4 minutes.");
	riFmt(mid, (int)(sum / cnt), a, sizeof(a));
	isKV(m, "Average", a, -1, "The average over the last 4 minutes.");
}
/* menumerge1: both values of a merged item, each with its colour in the graph, then highest, lowest and average of both */
static void isStats2(id m, int mid) {
	int id2[2] = {mid, rdMate(mid)}, lo[2], hi[2], av[2], cnt[2];
	int bat = mid == RD_BATTERY, gpu = mid == RD_GPU_TEMP;
	char a[48], b[48], t[112];
	for (int k = 0; k < 2; k++) {
		int r = id2[k], n = rdHn[r], now;
		long long sum = 0;
		lo[k] = hi[k] = av[k] = MON_NA;
		cnt[k] = 0;
		for (int i = 0; i < n; i++) {
			int x = rdRaw[r][(rdHp[r] - n + i + RD_HIST) % RD_HIST];
			if (x == MON_NA) continue;
			if (hi[k] == MON_NA || x > hi[k]) hi[k] = x;
			if (lo[k] == MON_NA || x < lo[k]) lo[k] = x;
			sum += x;
			cnt[k]++;
		}
		if (cnt[k]) av[k] = (int)(sum / cnt[k]);
		now = n > 0 ? rdRaw[r][(rdHp[r] - 1 + RD_HIST) % RD_HIST] : MON_NA;
		if (now == MON_NA) {
			RdVal v;
			rdValue(r, &v);
			now = v.ok ? v.raw : MON_NA;
		}
		if (now == MON_NA) continue;
		riFmt(r, now, a, sizeof(a));
		if (r == RD_POWER && now > 0) {
			snprintf(t, sizeof(t), "%s %s", a, gR.bat_ma < 0 ? "out" : "in");
			isKV(m, "Power", t, 6, "Power going into or out of the battery right now.");
		} else
			isKV(m, bat ? k ? "Power" : "Charge" : k ? gpu ? "Busy" : "Load" : "Temperature", a, bat && !k ? 5 : !bat && k ? 1 : 6,
				bat ? k ? "Power going into or out of the battery right now." : "How full the battery is." :
				gpu ? k ? "How hard the graphics card is working." : "How hot the graphics card is." :
				k ? "How busy the processor is." : "How hot the processor is.");
	}
	if (bat) {                                     /* the charge hardly moves in 4 minutes: the power only */
		if (cnt[1] < 2) return;
		riFmt(RD_POWER, hi[1], a, sizeof(a));
		riFmt(RD_POWER, av[1], b, sizeof(b));
		snprintf(t, sizeof(t), "%s / %s", a, b);
		isKV(m, "Highest / average power", t, -1, "The highest and the average power of the last 4 minutes.");
		return;
	}
	static const char *const nm[3] = {"Highest", "Lowest", "Average"};
	static const char *const tip[3] = {"The highest temperature and load of the last 4 minutes.",
		"The lowest temperature and load of the last 4 minutes.", "The average temperature and load of the last 4 minutes."};
	for (int i = 0; i < 3; i++) {
		int *p = i == 0 ? hi : i == 1 ? lo : av;
		if (cnt[0] < 2 && cnt[1] < 2) return;
		riFmt(mid, p[0], a, sizeof(a));
		riFmt(id2[1], p[1], b, sizeof(b));
		if (cnt[0] < 2) snprintf(t, sizeof(t), "%s", b);
		else if (cnt[1] < 2) snprintf(t, sizeof(t), "%s", a);
		else snprintf(t, sizeof(t), "%s \xC2\xB7 %s", a, b);
		isKV(m, nm[i], t, -1, tip[i]);
	}
}
static int isRowHas(int row, char *v, size_t n) {  /* r1: 0 when the row's value is only the dash */
	mon_row_value(&gR, row, v, n);
	return strcmp(v, "\xE2\x80\x94") != 0;
}
static void isRowOf(id m, int row, const char *tip) {   /* one of the main menu's rows, by its own label */
	char v[96];
	if (isRowHas(row, v, sizeof(v))) isKV(m, mon_row_label(row), v, -1, tip);
}
static void isTemp(id m, const char *name, int c, const char *tip) {
	char t[24];
	if (c == MON_NA || c <= 0 || c > 150) return;
	int f = mon_pref_get_int("MenuTempUnit", 0, 1, 0);
	snprintf(t, sizeof(t), "%d\xC2\xB0%s", f ? c * 9 / 5 + 32 : c, f ? "F" : "");
	isKV(m, name, t, -1, tip);
}
static void isMHz(id m, const char *name, int mhz, const char *tip) {
	char t[24];
	if (mhz == MON_NA || mhz <= 0) return;
	snprintf(t, sizeof(t), "%d MHz", mhz);
	isKV(m, name, t, -1, tip);
}

/* ---- the sections ---- */
/* istat8b (deep pass 16 Dec): plain rows in place of "Turbo · slowed: 19 s · 0 s" and "Fan level · sensor: 4 · 88°" */
static void isDur(int s, char *o, size_t n) {
	if (s < 120) snprintf(o, n, "%d s", s);
	else if (s < 7200) snprintf(o, n, "%d min", (s + 30) / 60);
	else snprintf(o, n, "%d h %d min", s / 3600, s % 3600 / 60);
}
/* r1: held back right now: shown in every view. Outside Debug View by the main menu's own test (slowedMhz) */
static int isSlowed(id m) {
	char t[48];
	int cap = isDbg ? mon_speed_cap(&gR, 0) : slowedMhz();
	if (cap == MON_NA || cap <= 0) return 0;
	int h = (cap + 50) / 100;
	snprintf(t, sizeof(t), "now up to %d.%d GHz", h / 10, h % 10);
	isKV(m, "Slowed to cool down", t, -1, "The processor is hot, so its speed is limited. Check the air vents are clear.");
	return 1;
}
static void isTurbo(id m) {
	char t[48];
	int ida = gR.ida_s[0] == MON_NA && gR.ida_s[1] == MON_NA ? MON_NA :
		(gR.ida_s[0] == MON_NA ? 0 : gR.ida_s[0]) + (gR.ida_s[1] == MON_NA ? 0 : gR.ida_s[1]);
	int thr = gR.tcc_s == MON_NA && gR.prochot_s == MON_NA ? MON_NA :
		(gR.tcc_s == MON_NA ? 0 : gR.tcc_s) + (gR.prochot_s == MON_NA ? 0 : gR.prochot_s);
	if (gR.throttle_s != MON_NA) thr = (thr == MON_NA ? 0 : thr) + gR.throttle_s;
	if (isDbg && ida != MON_NA) {
		isDur(ida, t, sizeof(t));
		isKV(m, "Time above rated speed", t, -1, "How long the processor has run in Turbo.");
	}
	if (!isSlowed(m) && isDbg && thr != MON_NA) {   /* r1: a total, not a state: Debug View only */
		isDur(thr, t, sizeof(t));
		isKV(m, "Slowed to cool down", t, -1, "How long the processor has been slowed because of heat, in total.");
	}
}
static void isFanLevel(id m) {
	char t[48];
	if (gR.fan_held == MON_NA) return;
	if (gR.fan_menu != MON_NA && gR.fan_menu > 0) snprintf(t, sizeof(t), "%d of 4 (minimum %d)", gR.fan_held, gR.fan_menu);
	else snprintf(t, sizeof(t), "%d of 4", gR.fan_held);
	isKV(m, "Fan level", t, -1, "The fan\xE2\x80\x99s speed step right now, out of 4.");
}
static MonSysInfo isSi;                            /* ui7l: the processor and graphics names, read once */
static void isSiRead(void) {
	static int isSiOk;
	if (!isSiOk) { memset(&isSi, 0, sizeof(isSi)); mon_sysinfo(&isSi); isSiOk = 1; }
}
static void isCpu(id m, int mid) {
	char a[48], b[48], t[96];
	/* per core */
	int n = 0, pc[MON_MAXCPU + 1];                 /* ui7l: + the average */
	const char *nm[MON_MAXCPU + 1];
	static char cnb[MON_MAXCPU][12], hnb[MON_MAXCPU][16];   /* ui7m-c: names for every CPU (was 8) */
	static const char *cn[MON_MAXCPU], *hn[MON_MAXCPU];
	if (!cn[0])
		for (int k = 0; k < MON_MAXCPU; k++) {
			snprintf(cnb[k], sizeof(cnb[k]), "Core %d", k + 1);
			snprintf(hnb[k], sizeof(hnb[k]), "Core %d HT", k + 1);
			cn[k] = cnb[k]; hn[k] = hnb[k];
		}
	isSiRead();
	if (isSi.cpu[0]) isKV(m, "Processor", isSi.cpu, -1, "The model of the processor.");
	int raw[MON_MAXCPU], nr = 0;
	if (rdHaveS && rdS.ncpu > 0 && rdS.cpu_pct[0] != MON_NA)
		for (; nr < rdS.ncpu && nr < MON_MAXCPU; nr++) raw[nr] = rdS.cpu_pct[nr];
	else
		for (; nr < 2 && gR.cpu_busy_pm[nr] != MON_NA && gR.cpu_busy_pm[nr] >= 0; nr++) raw[nr] = gR.cpu_busy_pm[nr] / 10;
	int phys = 0;
	size_t pl = sizeof(phys);
	if (sysctlbyname("hw.physicalcpu", &phys, &pl, 0, 0) != 0) phys = 0;
	int ht = phys > 0 && nr == 2 * phys && nr <= MON_MAXCPU;
	if (nr > 1) {               /* the average first, with its own bar */
		int sum = 0, k = 0;
		for (int i = 0; i < nr; i++)
			if (raw[i] >= 0) { sum += raw[i]; k++; }
		if (k) { nm[n] = "All cores"; pc[n++] = sum / k; }   /* r1: "Average" is the row over time */
	}
	if (ht) {                                      /* main cores (2k), then their second threads (2k + 1) */
		for (int k = 0; k < phys && n <= MON_MAXCPU; k++) if (raw[2 * k] >= 0) { nm[n] = cn[k]; pc[n++] = raw[2 * k]; }   /* r1: no bar without a value */
		for (int k = 0; k < phys && n <= MON_MAXCPU; k++) if (raw[2 * k + 1] >= 0) { nm[n] = hn[k]; pc[n++] = raw[2 * k + 1]; }
	} else
		for (int k = 0; k < nr && n <= MON_MAXCPU; k++) if (raw[k] >= 0) { nm[n] = cn[k]; pc[n++] = raw[k]; }
	const char *ct = ht ? "How busy each core is. HT is a core\xE2\x80\x99s second thread." : "How busy each core is.";
	if (n > 0 && !isClassic())
		isPic(m, isBars(nm, pc, n), n * IS_BH + 2, ct);
	else
		for (int i = 0; i < n; i++) { snprintf(t, sizeof(t), "%d %%", pc[i]); isKV(m, nm[i], t, -1, ct); }
	if (isDbg && rdHaveS && rdS.load100[0] >= 0) {
		snprintf(t, sizeof(t), "%d.%02d \xC2\xB7 %d.%02d \xC2\xB7 %d.%02d", rdS.load100[0] / 100, rdS.load100[0] % 100, rdS.load100[1] / 100,
			rdS.load100[1] % 100, rdS.load100[2] / 100, rdS.load100[2] % 100);
		isKV(m, "Load average", t, -1, "Tasks waiting to run, averaged over 1, 5 and 15 minutes.");
	}
	if (rdHaveS && rdS.uptime_s > 0) {
		mon_duration(rdS.uptime_s, a, sizeof(a));
		isKV(m, "Up for", a, -1, "Time since the last restart.");
	}
	if (mid != RD_CPU_CLOCK) isRowOf(m, R_CPU_CLOCK, "The processor\xE2\x80\x99s speed right now and how busy it is.");
	isTurbo(m);
	if (mid == RD_CPU_CLOCK) {
		isMHz(m, "Core 1 speed", gR.cpu_mhz[0], "This core\xE2\x80\x99s speed right now.");
		isMHz(m, "Core 2 speed", gR.cpu_mhz[1], "This core\xE2\x80\x99s speed right now.");
		isMHz(m, "Fastest seen", gR.cpu_mhz_max[0] > gR.cpu_mhz_max[1] ? gR.cpu_mhz_max[0] : gR.cpu_mhz_max[1],
			"The highest speed either core has reached.");
		if (gR.cpu_nominal_khz != MON_NA && gR.cpu_nominal_khz > 0) isMHz(m, "Rated speed", gR.cpu_nominal_khz / 1000, "The speed the processor is sold as.");
		if (gR.speed_cap != MON_NA && gR.speed_cap > 0) isMHz(m, "Limited to", gR.speed_cap,
			"The processor may go no faster than this until it cools.");
	}
	/* graphics (iStat shows it in the CPU menu); menumerge1: not under the temperatures, which list it: the menu fits 800 points */
	if (mid == RD_CPU_CLOCK && rdHaveS && (rdS.gpu_pct != MON_NA || rdS.vram_used >= 0)) {
		isHeader(m, "Graphics", MON_ICON_GPU);
		if (isSi.gpu[0]) isKV(m, "Card", isSi.gpu, -1, "The model of the graphics card.");   /* ui7l: the graphics card's name */
		if (rdS.gpu_pct != MON_NA) { snprintf(t, sizeof(t), "%d %%", rdS.gpu_pct); isKV(m, "Busy", t, -1, "How hard the graphics card is working."); }
		if (rdS.vram_used >= 0) {
			mon_bytes(rdS.vram_used, a, sizeof(a));
			if (rdS.vram_free >= 0) {
				mon_bytes(rdS.vram_used + rdS.vram_free, b, sizeof(b));
				snprintf(t, sizeof(t), "%s of %s", a, b);
			} else
				snprintf(t, sizeof(t), "%s", a);
			isKV(m, "Video memory", t, -1, "Graphics memory in use, out of the total.");
		}
		isTemp(m, "Temperature", gR.gpu_t != MON_NA ? gR.gpu_t : gR.ec_gpu_t, "How hot the graphics card is.");
	}
	if (mid != RD_CPU_TEMP) isProcs(m, 0);
}
static int isTempOk(int c) { return c != MON_NA && c > 0 && c <= 150; }   /* isTemp shows it */
static void isSensors(id m, int mid) {
	char v[96];
	int gt = gR.gpu_t != MON_NA ? gR.gpu_t : gR.ec_gpu_t;
	int bt = gR.bat_present > 0 && gR.bat_temp_c100 != MON_NA && gR.bat_temp_c100 > 0 ? gR.bat_temp_c100 / 100 : MON_NA;
	isHeader(m, "Temperatures", MON_ICON_TEMP);
	isTemp(m, "Processor core 1", gR.cpu_t[0], "How hot this core of the processor is.");
	isTemp(m, "Processor core 2", gR.cpu_t[1], "How hot this core of the processor is.");
	isTemp(m, "Near the processor", gR.ec_t, "A sensor on the board beside the processor.");
	isTemp(m, "Graphics", gt, "How hot the graphics card is.");
	if (mid == RD_CPU_TEMP && rdHaveS && rdS.gpu_pct != MON_NA) {   /* menumerge1 */
		snprintf(v, sizeof(v), "%d %%", rdS.gpu_pct);
		isKV(m, "Graphics busy", v, -1, "How hard the graphics card is working.");
	}
	isTemp(m, "Chipset", gR.mch_t, "How hot the main board\xE2\x80\x99s controller chip is.");
	isTemp(m, "Battery", bt, "How hot the battery is.");
	if (gL.loaded) {                               /* HP / Lenovo (LaptopSMC): temp-cpu gpu ext local battery charger chipset */
		/* r1: a second reading of a part listed above is for Debug View; where it is the only one it takes the plain name */
		static const char *const hn[7] = {"Processor", "Graphics", "Outside", "Inside the case", "Battery", "Charger", "Chipset"};
		static const char *const ht[7] = {"How hot the processor is.", "How hot the graphics card is.",
			"A temperature sensor built into the laptop.", "A temperature sensor built into the laptop.",
			"How hot the battery is.", "A temperature sensor built into the laptop.",
			"How hot the main board\xE2\x80\x99s controller chip is."};
		const int twin[7] = {isTempOk(gR.cpu_t[0]) || isTempOk(gR.cpu_t[1]), isTempOk(gt), 0, 0, isTempOk(bt), 0, isTempOk(gR.mch_t)};
		for (int i = 0; i < 7; i++) {
			if (!twin[i]) { isTemp(m, hn[i], gL.temp[i], ht[i]); continue; }
			if (!isDbg) continue;
			snprintf(v, sizeof(v), "%s (firmware)", hn[i]);
			isTemp(m, v, gL.temp[i], "The same part, as the laptop\xE2\x80\x99s own firmware reads it.");
		}
	}
	if (gR.fan_rpm != MON_NA && gR.fan_rpm >= 0) {
		if (mid == RD_CPU_TEMP) {                  /* menumerge1: one row in the long menu; the fan's level is in its own */
			snprintf(v, sizeof(v), "%d rpm", gR.fan_rpm);
			isKV(m, "Fan", v, -1, "How fast the fan is spinning.");
		} else if (mid != RD_FAN) {              /* istat8b: the Fan menu's own header and Now say it */
			isHeader(m, "Fan", MON_ICON_FAN);
			char t[32];
			snprintf(t, sizeof(t), "%d rpm", gR.fan_rpm);
			isKV(m, "Speed", t, -1, "How fast the fan is spinning.");
		}
		if (mid != RD_CPU_TEMP) isFanLevel(m);     /* the EC sensor is "Near the processor" above */
	}
	if (mid == RD_CPU_TEMP) {                      /* menumerge1: isCpu has the clock and the slowed row */
		if (!isDbg) return;
		isRowOf(m, R_CPU_VOLT, "The voltage the processor is asking for.");
		if (gR.throttle[0]) isKV(m, "Speed limit", gR.throttle, -1, "SMC5920G\xE2\x80\x99s own speed-limit status.");
		return;
	}
	/* r1: the header only with a row under it; the voltage, the graphics clocks and the driver's text in Debug View */
	int any = isRowHas(R_CPU_CLOCK, v, sizeof(v)) || (isDbg ? isRowHas(R_CPU_VOLT, v, sizeof(v)) ||
		isRowHas(R_GPU_CLOCK, v, sizeof(v)) || gR.throttle[0] : slowedMhz() > 0);
	if (!any) return;
	isHeader(m, isDbg ? "Clocks & Power" : "Processor", isDbg ? MON_ICON_POWER : MON_ICON_CPU);
	isRowOf(m, R_CPU_CLOCK, "The processor\xE2\x80\x99s speed right now and how busy it is.");
	if (!isDbg) { isSlowed(m); return; }
	isRowOf(m, R_CPU_VOLT, "The voltage the processor is asking for.");
	isRowOf(m, R_GPU_CLOCK, "Graphics core, shader and memory clocks.");
	if (gR.throttle[0]) isKV(m, "Speed", gR.throttle, -1, "SMC5920G\xE2\x80\x99s own speed-limit status.");
}
static void isBattery(id m, int mid) {
	char a[48], b[48], t[96];
	RdVal bv;
	rdValue(RD_BATTERY, &bv);
	if (mid == RD_BATTERY && !isClassic())
		isPic(m, isBigBattery(bv.ok ? bv.pct : -1, gR.bat_charging > 0), 30, 0);
	const char *stip = "Whether the battery is charging, and the time left when known.";
	if (gR.bat_present > 0) {
		const char *st = gR.bat_full > 0 ? "Fully charged" : gR.bat_charging > 0 ? "Charging" : gR.bat_ac > 0 ? "Not charging" :
			"On battery";
		if (gR.bat_time != MON_NA && gR.bat_time > 0 && gR.bat_time < 6000 && gR.bat_full <= 0) {
			snprintf(t, sizeof(t), "%s, %d:%02d %s", st, gR.bat_time / 60, gR.bat_time % 60,
				gR.bat_charging > 0 ? "to full" : "left");
			isKV(m, "State", t, -1, stip);
		} else
			isKV(m, "State", st, -1, stip);
		if (gR.bat_max > 0 && gR.bat_design > 0) {
			snprintf(t, sizeof(t), "%d %%", gR.bat_max * 100 / gR.bat_design);
			isKV(m, "Health", t, -1, "How much the battery holds now, compared with when it was new.");
			if (isDbg) {
				snprintf(t, sizeof(t), "%d of %d mAh", gR.bat_cur > 0 ? gR.bat_cur : 0, gR.bat_max);
				isKV(m, "Capacity", t, -1, "Charge now and when full, in milliamp-hours.");   /* menumerge1: Charge is the row above */
			}
		}
		if (gR.bat_cycles != MON_NA && gR.bat_cycles >= 0) { snprintf(t, sizeof(t), "%d", gR.bat_cycles); isKV(m, "Cycles", t, -1, "How many full charges the battery has been through."); }
		RdVal pw;
		rdValue(RD_POWER, &pw);
		if (pw.ok && mid != RD_BATTERY) {          /* menumerge1: isStats2 has it */
			snprintf(t, sizeof(t), "%d.%d W %s", pw.raw / 10, pw.raw % 10, gR.bat_ma < 0 ? "out" : "in");
			isKV(m, "Power", t, -1, "Power going into or out of the battery right now.");
		}
		if (isDbg && gR.bat_mv != MON_NA && gR.bat_mv > 0) { snprintf(t, sizeof(t), "%d.%02d V", gR.bat_mv / 1000, gR.bat_mv % 1000 / 10); isKV(m, "Voltage", t, -1, "The battery\xE2\x80\x99s voltage right now."); }
		isTemp(m, "Temperature", gR.bat_temp_c100 != MON_NA && gR.bat_temp_c100 > 0 ? gR.bat_temp_c100 / 100 : MON_NA,
			"How hot the battery is.");
		if (gR.bat_maker[0] || gR.bat_name[0]) {
			snprintf(t, sizeof(t), "%s%s%s", gR.bat_maker, gR.bat_maker[0] && gR.bat_name[0] ? " " : "", gR.bat_name);
			isKV(m, "Made by", t, -1, "The battery\xE2\x80\x99s maker and model.");
		}
	} else
		isKV(m, "State", "No battery", -1, stip);
	/* Bluetooth batteries (iStat 7 shows AirPods and the like): the AirPods the app talks to */
	PodsState ps;
	pods_get(&ps);
	if ((ps.link == 2 || ps.link == 5) && (ps.batt[0] >= 0 || ps.batt[1] >= 0 || ps.batt[2] >= 0)) {
		isHeader(m, ps.name[0] ? ps.name : "AirPods", MON_ICON_PODS);
		static const char *const pn[3] = {"Left", "Right", "Case"};
		for (int i = 0; i < 3; i++) {
			if (ps.batt[i] < 0) continue;
			snprintf(a, sizeof(a), "%d %%%s", ps.batt[i], ps.chg[i] == 1 ? ", charging" : "");
			isKV(m, pn[i], a, -1, "Charge of each AirPod and of the case.");
		}
	}
	(void)b;
}
static void isMemory(id m) {
	char a[48], b[48], t[96];
	if (!rdHaveS || rdS.mem_total <= 0) return;
	long long part[4] = {rdS.mem_wired, rdS.mem_active, rdS.mem_compressed > 0 ? rdS.mem_compressed : 0, rdS.mem_inactive};
	if (!isClassic()) isPic(m, isMemBar(part, rdS.mem_total), 16, 0);
	mon_bytes(rdS.mem_used, a, sizeof(a));
	mon_bytes(rdS.mem_total, b, sizeof(b));
	snprintf(t, sizeof(t), "%s of %s", a, b);
	isKV(m, "In use", t, -1, "Memory being used, out of what is installed.");
	static const char *const pn[4] = {"System", "Apps", "Compressed", "Cached"};
	static const char *const pt[4] = {"Memory the system itself needs and can\xE2\x80\x99t give up.", "Memory used by open apps.",
		"Memory squeezed smaller to make room.", "Recently used files kept ready; given back when needed."};
	for (int i = 0; i < 4; i++) {
		if (i == 2 && part[2] <= 0) continue;
		mon_bytes(part[i], a, sizeof(a));
		isKV(m, pn[i], a, i, pt[i]);
	}
	mon_bytes(rdS.mem_free, a, sizeof(a));
	isKV(m, "Free", a, 4, "Memory nothing is using.");
	int lvl = 0;
	size_t l = sizeof(lvl);
	if (darwinMajor() >= 13 && sysctlbyname("kern.memorystatus_vm_pressure_level", &lvl, &l, 0, 0) == 0 && lvl > 0)
		isKV(m, "Pressure", lvl >= 4 ? "High" : lvl >= 2 ? "Rising" : "Normal", -1,
			"How hard the system has to work to find free memory.");
	if (rdS.swap_total > 0 || rdS.swap_used > 0) {
		mon_bytes(rdS.swap_used, a, sizeof(a));
		mon_bytes(rdS.swap_total, b, sizeof(b));
		snprintf(t, sizeof(t), "%s of %s", a, b);
		isKV(m, "Swap used", t, -1, "Disk space standing in for memory when memory runs short.");
	}
	isProcs(m, 1);
}
extern void *dlopen(const char *path, int mode);
static double isWifiRate(const char *bsd) {           /* ui7m-c: CoreWLAN's transmit rate, Mbit/s; 0 = no answer */
	static int tried;
	if (!tried) {
		tried = 1;
		dlopen("/System/Library/Frameworks/CoreWLAN.framework/CoreWLAN", 1);   /* 10.6+; absent before: no rate shown */
	}
	id ifc = 0, cl = C("CWWiFiClient");                  /* 10.10+ */
	if (cl) {
		id c = m0(cl, "sharedWiFiClient");               /* sel-ok: CWWiFiClient exists (10.10+) */
		ifc = c ? m1(c, "interfaceWithName:", ns(bsd)) : 0;   /* sel-ok: CWWiFiClient -interfaceWithName: 10.10 */
	} else if ((cl = C("CWInterface")) && ((BOOL (*)(id, SEL, SEL))objc_msgSend)(cl, S("respondsToSelector:"), S("interfaceWithName:")))
		ifc = m1(cl, "interfaceWithName:", ns(bsd));     /* sel-ok: guarded; +[CWInterface interfaceWithName:] 10.6 */
	if (!ifc)
		return 0;
	if (((BOOL (*)(id, SEL, SEL))objc_msgSend)(ifc, S("respondsToSelector:"), S("transmitRate")))
		return ((double (*)(id, SEL))MSG_FP)(ifc, S("transmitRate"));   /* sel-ok: guarded; 10.7+ */
	if (((BOOL (*)(id, SEL, SEL))objc_msgSend)(ifc, S("respondsToSelector:"), S("txRate"))) {
		id n = m0(ifc, "txRate");                        /* sel-ok: guarded; 10.6 NSNumber */
		return n ? ((double (*)(id, SEL))MSG_FP)(n, S("doubleValue")) : 0;
	}
	return 0;
}
static void isSpeed(int mbit, char *t, size_t n) {    /* ui7m-c: 2500 -> 2.5 Gbit/s, not 2 */
	if (mbit >= 1000 && mbit % 1000)
		snprintf(t, n, "%d.%d Gbit/s", mbit / 1000, (mbit % 1000 + 50) / 100 > 9 ? 9 : (mbit % 1000 + 50) / 100);
	else if (mbit >= 1000)
		snprintf(t, n, "%d Gbit/s", mbit / 1000);
	else
		snprintf(t, n, "%d Mbit/s", mbit);
}
static void isNetwork(id m) {
	char a[48], b[48], t[96];
	int rx, tx;
	isNetRates(&rx, &tx);
	mon_rate(rx, a, sizeof(a));
	isKV(m, "Download", a, 1, "Data coming in right now.");
	mon_rate(tx, a, sizeof(a));
	isKV(m, "Upload", a, 0, "Data going out right now.");
	int prx = rx > 0 ? rx : 0, ptx = tx > 0 ? tx : 0;   /* r1: the rates shown above count too */
	for (int i = 0; i < isNn; i++) {
		int k = (isNp - isNn + i + RD_HIST) % RD_HIST;
		if (isNRx[k] > prx) prx = isNRx[k];
		if (isNTx[k] > ptx) ptx = isNTx[k];
	}
	mon_rate(prx, a, sizeof(a));
	mon_rate(ptx, b, sizeof(b));
	snprintf(t, sizeof(t), "%s / %s", a, b);
	isKV(m, "Peak down / up", t, -1, "The fastest download and upload of the last 4 minutes.");
	for (int i = 0; rdHaveS && i < rdS.nnet; i++) {
		MonNet *n = &rdS.net[i];
		if (n->link != 1) continue;
		int two = 0;                                   /* r1: the device name in Debug View, or to tell two of a kind apart */
		for (int k = 0; k < rdS.nnet; k++)
			if (k != i && rdS.net[k].link == 1 && !rdS.net[k].wifi == !n->wifi && (n->wifi || !rdS.net[k].tbolt == !n->tbolt)) two = 1;
		const char *kind = n->wifi ? wifiText("Wi-Fi") : n->tbolt ? "Thunderbolt" : "Ethernet";
		if (isDbg || two) snprintf(t, sizeof(t), "%s (%s)", kind, n->name);
		else snprintf(t, sizeof(t), "%s", kind);
		isHeader(m, t, n->wifi ? MON_ICON_WIFI : MON_ICON_NET);
		if (n->ip[0]) isKV(m, "Address", n->ip, -1, "This computer\xE2\x80\x99s address on the local network.");
		if (isDbg && n->mac[0]) isKV(m, "Hardware address", n->mac, -1, "The network adapter\xE2\x80\x99s fixed MAC address.");
		if (n->wifi) {                                 /* ui7m-c: the driver's IOLinkSpeed is not the Wi-Fi rate */
			double r = isWifiRate(n->name);
			if (r > 0.5) {
				isSpeed((int)(r + 0.5), t, sizeof(t));
				isKV(m, wifiText("Wi-Fi speed"), t, -1, "The speed the wireless connection is using now.");
			}
		} else if (n->mbit > 0) {
			isSpeed(n->mbit, t, sizeof(t));
			isKV(m, "Connection speed", t, -1, "The speed the cable connection runs at.");
		}
		mon_bytes((long long)n->rx, a, sizeof(a));
		mon_bytes((long long)n->tx, b, sizeof(b));
		snprintf(t, sizeof(t), "%s / %s", a, b);
		isKV(m, "Down / up since start-up", t, -1, "Data received and sent since the computer started.");
	}
	is9Uses(m, 1);                                 /* istat9 */
}
/* local volumes (df -kl, as Disk Utility counts them) with a used bar each */
static void isVolumes(id m) {
	const char *f = isResult(2);                   /* ui7m-c5: the worker's last df */
	if (!f) return;
	char line[512], t[96], a[48], b[48];
	int first = 1, n = 0;
	const char *nm[6];
	int pc[6];
	static char names[6][40];
	char val[6][64];
	while (n < 6 && isGets(line, sizeof(line), &f)) {
		if (first) { first = 0; continue; }
		long long tot = 0, used = 0, avail = 0;
		int pct = 0, off = 0;
		char dev[128];
		size_t l = strlen(line);
		if (l && line[l - 1] == '\n') line[l - 1] = 0;
		if (sscanf(line, "%127s %lld %lld %lld %d%%%n", dev, &tot, &used, &avail, &pct, &off) < 5 || strncmp(dev, "/dev/", 5))
			continue;
		char *p = line + off;
		long long x1, x2;
		int p2, o2 = 0;
		while (*p == ' ') p++;
		if (sscanf(p, "%lld %lld %d%%%n", &x1, &x2, &p2, &o2) == 3 && o2) p += o2;   /* 10.6+: inode columns */
		while (*p == ' ') p++;
		if (strcmp(p, "/") && strncmp(p, "/Volumes/", 9)) continue;   /* not /System/Volumes/..., /private/var/vm */
		const char *base = strcmp(p, "/") ? p + 9 : 0;
		if (!base) {                               /* the startup disk's own name */
			id dn = ((id (*)(id, SEL, id))objc_msgSend)(m0(C("NSFileManager"), "defaultManager"), S("displayNameAtPath:"), ns("/"));
			const char *s = dn ? ((const char *(*)(id, SEL))objc_msgSend)(dn, S("UTF8String")) : 0;
			base = s && *s ? s : "Startup disk";
		}
		snprintf(names[n], sizeof(names[n]), "%s", base);
		nm[n] = names[n];
		pc[n] = pct;
		mon_bytes(avail * 1024, a, sizeof(a));
		mon_bytes(tot * 1024, b, sizeof(b));
		snprintf(val[n], sizeof(val[n]), "%s free of %s", a, b);
		n++;
	}
	if (!n) return;
	isHeader(m, "Disks", MON_ICON_DISK);
	const char *dt = "Free space on this disk, out of its size.";
	for (int i = 0; i < n; i++) {
		isKV(m, nm[i], val[i], -1, dt);
		if (!isClassic()) {
			const char *one[1] = {"Used"};
			isPic(m, isBars(one, &pc[i], 1), IS_BH + 2, dt);
		}
	}
	(void)t;
}

/* ---- the graphics card: load, memory, clocks and the apps using it (gpumenu1, the owner, 31 Dec 2026; shared with the XPS) ---- */
static void isGraphics(id m) {
	char a[48], b[48], t[96];
	const char *nm[2];
	int pc[2], n = 0;
	long long total = rdHaveS && rdS.vram_used >= 0 && rdS.vram_free >= 0 ? rdS.vram_used + rdS.vram_free : 0;
	if (rdHaveS && rdS.gpu_pct != MON_NA) { nm[n] = "Busy"; pc[n++] = rdS.gpu_pct; }
	if (total > 0) { nm[n] = "Memory"; pc[n++] = (int)(rdS.vram_used * 100 / total); }
	isSiRead();
	if (isSi.gpu[0]) isKV(m, "Card", isSi.gpu, -1, "The model of the graphics card.");
	if (n && !isClassic()) isPic(m, isBars(nm, pc, n), n * IS_BH + 2, "How busy the graphics card is and how full its memory.");
	if (rdHaveS && rdS.vram_used >= 0) {
		mon_bytes(rdS.vram_used, a, sizeof(a));
		if (total > 0) { mon_bytes(total, b, sizeof(b)); snprintf(t, sizeof(t), "%s of %s", a, b); }
		else snprintf(t, sizeof(t), "%s", a);
		isKV(m, "Memory in use", t, -1, "The graphics card\xE2\x80\x99s memory in use.");
	}
	isRowOf(m, R_GPU_CLOCK, "Graphics core, shader and memory clocks.");
	static const char tip[] = "The apps using the graphics card most.";
	const GpuaAns *g = gpuaNow();
	if (!isUpd) isGpuKind = g ? g->kind : -1;
	if (g && g->kind == GPUA_NONE) {
		isKV(m, "Apps using it", "Not known", -1, "This version\xE2\x80\x99s graphics driver doesn\xE2\x80\x99t tell.");
		return;
	}
	isHeader(m, g && g->kind == GPUA_NAMES ? "Apps Using Graphics" : "Most Graphics Use", MON_ICON_GPU);
	for (int i = 0; i < GPUA_TOP; i++) {           /* five rows always: the menu keeps its size */
		if (!g || !g->ready || i >= g->n) {
			isProcRow(m, i ? "" : !g || !g->ready ? "Measuring\xE2\x80\xA6" : "Nothing right now", "", tip);
			continue;
		}
		if (g->top[i].v10 < 0) t[0] = 0;
		else snprintf(t, sizeof(t), "%d.%d %%", g->top[i].v10 / 10, g->top[i].v10 % 10);
		isProcRow(m, g->top[i].name, t, tip);
	}
	if (g && g->kind == GPUA_NAMES)
		isKV(m, "Use per app", "Not known", -1, "The graphics driver names the apps but doesn\xE2\x80\x99t measure them.");
}
/* ---- one reading's menu ---- */
static void isLine(id m) {                            /* a separator, unless the menu already ends with one */
	long n = mGetLong(m, "numberOfItems");
	if (n > 0 && !riB(((id (*)(id, SEL, long))objc_msgSend)(m, S("itemAtIndex:"), n - 1), "isSeparatorItem"))
		addSeparator(m);
}
static id isAct(id m, const char *title, const char *act, long tag, const char *tip) {   /* r1: a command with its help tag */
	id it = addItem(m, title, act, tag);
	m1(it, "setToolTip:", ns(tip));
	return it;
}
static void isSysInfo(id m) {                         /* ui7l: the hardware report; r1: System Profiler is its name on 10.4 to 10.6 */
	isAct(m, darwinMajor() < 11 ? "Open System Profiler" : "Open System Information", "riApp:", 2,
		"A full report of this computer\xE2\x80\x99s hardware.");
}
static void isCoolMenu(id m) {                        /* ui7m: SMC5920G's cool mode, as in the pane; the 8730G can't switch it off */
	static const int cv[5] = {0, 88, 85, 80, 75};
	static const char *const cn[5] = {"Off", "From 88" "\xC2\xB0", "From 85" "\xC2\xB0", "From 80" "\xC2\xB0", "From 75" "\xC2\xB0"};
	if (na(gR.cool) || (!gIs8730 && (!gFanParent || (!AW_CLASSIC && riB(gFanParent, "isHidden")))))
		return;
	isLine(m);
	id h = addItem(m, "Cool Mode", 0, 0);
	mBool(h, "setEnabled:", 0);
	for (int i = gIs8730; i < 5; i++) {
		id it = isAct(m, cn[i], "riCoolMode:", gIs8730 && i == 1 ? 0 : cv[i], !i ? "No extra limit on the processor\xE2\x80\x99s speed." :
			"Limits the processor\xE2\x80\x99s speed from this temperature up, to keep it cooler.");   /* the 8730G starts at 88 by itself: 0 = the driver's own limits */
		mLong(it, "setState:", gR.cool == cv[i] || (gIs8730 && i == 1 && gR.cool <= 0));
		if (!AW_CLASSIC)
			mLong(it, "setIndentationLevel:", 1);
	}
}
static void isFill(int mid, int upd) {
	id m = riMenu[mid];
	isUpd = upd && !isClassic();
	isSlotN = 0;
	isSlotOk = 1;
	if (!isUpd) {
		memset(isSlotKey, 0, sizeof(isSlotKey));   /* istat9g: no row of an earlier filling is found again */
		isDbg = debugView();                       /* r1: read once per fill, so an open menu keeps its rows */
		if (((BOOL (*)(id, SEL, SEL))objc_msgSend)(m, S("respondsToSelector:"), S("removeAllItems")))
			m0(m, "removeAllItems");               /* 10.6+ */
		else
			for (long i = mGetLong(m, "numberOfItems") - 1; i >= 0; i--)
				mLong(m, "removeItemAtIndex:", i);
	}
	static const int icon[RD_N] = {MON_ICON_CPU, MON_ICON_CPU, MON_ICON_CPU, MON_ICON_GPU, MON_ICON_FAN, MON_ICON_BATTERY,
		MON_ICON_POWER, MON_ICON_MEMORY, MON_ICON_NET, MON_ICON_DISK, MON_ICON_SUN, MON_ICON_GPU};
	isHeader(m, riName[mid], icon[mid]);
	if (mid == RD_WEATHER) {                       /* istat9: no history to draw */
		is9WeatherRows(m);
		if (isUpd) {                               /* istat9g: as for the other menus below */
			if ((!isSlotOk || isSlotN != isSlotTot) && isSlotTot < IS_MAXSLOT)
				isFill(mid, 0);
			return;
		}
		isSlotTot = isSlotN;
		addSeparator(m);
		is9Actions(m);
		addSeparator(m);
		isAct(m, "Hide This Reading", "riHide:", mid, "Takes this reading out of the menu bar. Readings Options brings it back.");
		isAct(m, "Readings Options\xE2\x80\xA6", "riOptions:", 0, "Choose which readings show in the menu bar, and how.");
		return;
	}
	if (rdHn[mid] >= 3 || (mid == RD_NETWORK && isNn >= 3))
		isPic(m, isGraph(mid, mid == RD_NETWORK ? 76 : 64), mid == RD_NETWORK ? 76 : 64, 0);
	if (isHrN[mid] >= 15)                          /* r1: from a quarter of the hour on, not a nearly empty strip */
		isPic(m, isHourGraph(mid, 30), 30, 0);
	if (isTwo(mid))
		isStats2(m, mid);
	else if (mid != RD_NETWORK && mid != RD_MEMORY)
		isStats(m, mid);
	switch (mid) {
	case RD_CPU_LOAD: case RD_CPU_CLOCK: isCpu(m, mid); break;
	case RD_CPU_TEMP:                              /* menumerge1: cores, then the temperatures, then the busiest programs */
		isCpu(m, mid);
		isSensors(m, mid);
		isProcs(m, 0);
		break;
	case RD_GPU_TEMP: isGraphics(m); break;        /* gpumenu1 */
	case RD_FAN: isSensors(m, mid); break;
	case RD_BATTERY: case RD_POWER: isBattery(m, mid); break;
	case RD_MEMORY: isMemory(m); break;
	case RD_NETWORK: isNetwork(m); break;
	case RD_DISK: isVolumes(m); is9Uses(m, 0); is9HealthRows(m); break;   /* istat9 */
	}
	if (isUpd) {                                   /* the actions stay as they are */
		if ((!isSlotOk || isSlotN != isSlotTot) && isSlotTot < IS_MAXSLOT)
			isFill(mid, 0);                        /* r1: a row came or went: made anew, or the rest would stand still */
		return;
	}
	isSlotTot = isSlotN;
	addSeparator(m);
	switch (mid) {
	case RD_CPU_TEMP: case RD_CPU_LOAD: case RD_CPU_CLOCK: case RD_GPU_TEMP: case RD_MEMORY:
		if (mid == RD_CPU_TEMP && gIs8730 && !na(gR.cool)) {   /* its fan reading can be missing */
			isCoolMenu(m);
			isAct(m, darwinMajor() >= 22 ? "Cooling Settings\xE2\x80\xA6" : "Cooling Preferences\xE2\x80\xA6", "riCool:", 0, "Opens the Power & Cooling page of the settings pane.");
			addSeparator(m);
		}
		isAct(m, "Open Activity Monitor", "riApp:", 0, "Shows every app and how much processor and memory it uses.");
		isSysInfo(m);
		break;
	case RD_DISK:
		isAct(m, "Open Disk Utility", "riApp:", 1, "Check, repair or erase disks.");
		break;
	case RD_NETWORK:
		isAct(m, darwinMajor() >= 22 ? "Network Settings\xE2\x80\xA6" : darwinMajor() >= 20 ? "Network Preferences\xE2\x80\xA6" :
			"Open Network Preferences\xE2\x80\xA6", "riPane:", 1,
			"Choose a network and see the connection\xE2\x80\x99s details.");
		break;
	case RD_BATTERY: case RD_POWER:
		isAct(m, darwinMajor() >= 22 ? "Battery Settings\xE2\x80\xA6" : darwinMajor() >= 20 ? "Battery Preferences\xE2\x80\xA6" :
			"Open Energy Saver Preferences\xE2\x80\xA6", "riPane:", 0, "The system\xE2\x80\x99s own battery and sleep options.");
		break;
	case RD_FAN:                                   /* the main menu's fan choices (as before) */
		if (gFanParent && (AW_CLASSIC || !riB(gFanParent, "isHidden"))) {
			id h = addItem(m, "Minimum Fan Speed", 0, 0);
			mBool(h, "setEnabled:", 0);
			for (int l = 0; l < 5; l++)
				if (gFan[l] && (AW_CLASSIC || !riB(gFan[l], "isHidden"))) {
					id it = isAct(m, "", "fan:", mGetLong(gFan[l], "tag"), l ? "The fan never runs slower than this level." :
						"The fan speed is chosen automatically.");
					m1(it, "setTitle:", m0(gFan[l], "title"));
					mLong(it, "setState:", mGetLong(gFan[l], "state"));
					mBool(it, "setEnabled:", riB(gFan[l], "isEnabled"));
					if (!AW_CLASSIC)
						mLong(it, "setIndentationLevel:", 1);
				}
		}
		isCoolMenu(m);
		isLine(m);
		isAct(m, darwinMajor() >= 22 ? "Cooling Settings\xE2\x80\xA6" : "Cooling Preferences\xE2\x80\xA6", "riCool:", 0, "Opens the Power & Cooling page of the settings pane.");   /* ui7l: the pane's Power & Cooling page */
		isSysInfo(m);                              /* ui7m: fans and sensors in the hardware report */
		break;
	}
	addSeparator(m);
	isAct(m, "Hide This Reading", "riHide:", mid, "Takes this reading out of the menu bar. Readings Options brings it back.");
	isAct(m, "Readings Options\xE2\x80\xA6", "riOptions:", 0, "Choose which readings show in the menu bar, and how.");
}

/* ---- the Keep Awake cup as its own menu bar item (MenuSeparateItems): the system spaces it from the e like any
   other item, and clicking it opens the Keep Awake choices (copies of the main menu's, same actions and tags) ---- */
static void isCupFill(void) {
	id m = isCupMenu;
	if (((BOOL (*)(id, SEL, SEL))objc_msgSend)(m, S("respondsToSelector:"), S("removeAllItems")))
		m0(m, "removeAllItems");
	else
		for (long i = mGetLong(m, "numberOfItems") - 1; i >= 0; i--)
			mLong(m, "removeItemAtIndex:", i);
	id src = gAwItem ? m0(gAwItem, "submenu") : 0;
	long n = src ? mGetLong(src, "numberOfItems") : 0;
	if (darwinMajor() >= 23) uiCtlMenuHeader(m, "Keep Awake");   /* r1: the system's own section header on 14+ */
	else addHeader(m, "Keep Awake", MON_ICON_POWER);
	for (long i = 0; i < n; i++) {
		id s = ((id (*)(id, SEL, long))objc_msgSend)(src, S("itemAtIndex:"), i);
		if (riB(s, "isSeparatorItem")) { addSeparator(m); continue; }   /* sel-ok: NSMenuItem isSeparatorItem 10.0 */
		if (!AW_CLASSIC && riB(s, "isHidden")) continue;
		SEL act = ((SEL (*)(id, SEL))objc_msgSend)(s, S("action"));   /* sel-ok: NSMenuItem action 10.0 */
		id it = addItem(m, "", 0, mGetLong(s, "tag"));
		m1(it, "setTitle:", m0(s, "title"));
		if (act) {
			((void (*)(id, SEL, SEL))objc_msgSend)(it, S("setAction:"), act);
			m1(it, "setTarget:", gTarget);
		}
		mLong(it, "setState:", mGetLong(s, "state"));
		mBool(it, "setEnabled:", riB(s, "isEnabled"));
		id tip = m0(s, "toolTip");                 /* sel-ok: NSMenuItem toolTip 10.0 (setToolTip: is used on 10.4 already) */
		if (tip) m1(it, "setToolTip:", tip);
	}
}
static void isCupDrop(void) {
	if (!isCupItem) return;
	m1(m0(C("NSStatusBar"), "systemStatusBar"), "removeStatusItem:", isCupItem);
	m0(isCupItem, "release");
	m0(isCupMenu, "release");
	isCupItem = isCupMenu = 0;
}
/* from rdApply: show = the cup should be its own item now; returns 1 when it is (the icon image then leaves it out) */
static int isCupApply(int show, int colour) {
	if (!show) { isCupDrop(); return 0; }
	if (!isCupItem) {
		id si = mFloat(m0(C("NSStatusBar"), "systemStatusBar"), "statusItemWithLength:", -1.0);
		m0(si, "retain");
		if (!((BOOL (*)(id, SEL, SEL))objc_msgSend)(si, S("respondsToSelector:"), S("button")))
			mBool(si, "setHighlightMode:", 1);
		mBool(si, "setEnabled:", 1);
		if (((BOOL (*)(id, SEL, SEL))objc_msgSend)(si, S("respondsToSelector:"), S("setAutosaveName:")))
			m1(si, "setAutosaveName:", ns("AspireSMC.awake"));
		id m = newMenu("Keep Awake");
		addItem(m, "Keep Awake", 0, 0);            /* never empty before isCupFill */
		m1(m, "setDelegate:", gTarget);
		m1(si, "setMenu:", m);
		isCupItem = si;
		isCupMenu = m;
		if (((BOOL (*)(id, SEL, SEL))objc_msgSend)(si, S("respondsToSelector:"), S("setToolTip:")))
			m1(si, "setToolTip:", ns("Keep Awake is on: no automatic sleep. Click to change it."));
	}
	int dark = rdBarDark(isCupItem), tmpl = !colour && flat(), pill = darwinMajor() >= 20;
	id img, alt = 0;
	RdItem none[1];
	id sf = tmpl && pill ? uiThSymbol("cup.and.saucer", 0, 0, -1, "Keep Awake") : 0;   /* r1: the system's cup on 11+ */
	if (sf)
		img = m0(sf, "retain");
	else if (tmpl)
		img = rdImage(0, none, 0, 1, 0, grey(0.0));
	else {
		img = rdImage(0, none, 0, 1, 0, dark ? grey(1.0) : grey(flat() || darwinMajor() == 8 ? 0.0 : 0.13));
		if (!pill) alt = rdImage(0, none, 0, 1, 0, grey(1.0));
	}
	if (tmpl) mBool(img, "setTemplate:", 1);
	m1(isCupItem, "setImage:", img);
	m1(isCupItem, "setAlternateImage:", alt);
	m0(img, "release");
	if (alt) m0(alt, "release");
	return 1;
}

/* ---- open / live / close ---- */
static int pbMenuEvent(id menu, SEL sel);   /* podsbar1 */
static void pbMenuClosed(id menu);
static int isMenuMid(id menu) {
	if (menu && menu == isCupMenu) return RD_N;
	for (int i = 0; i < RD_N; i++)
		if (riMenu[i] && riMenu[i] == menu) return i;
	return -1;
}
/* from aMenuWillOpen (menuNeedsUpdate: and menuWillOpen:): 1 when it was one of these menus */
static int isMenuEvent(id menu, SEL sel) {
	if (pbMenuEvent(menu, sel)) return 1;
	int mid = isMenuMid(menu);
	if (mid < 0) return 0;
	if (sel == S("menuWillOpen:")) {               /* 10.5+: already filled by menuNeedsUpdate:; now live */
		isOpen = mid;
		return 1;
	}
	if (mid == RD_N) isCupFill();
	else {
		isKick(mid);                               /* ui7m-c5 */
		isFill(mid, 0);
	}
	return 1;
}
static void isMenuClosed(id menu) {
	pbMenuClosed(menu);
	if (isMenuMid(menu) >= 0) isOpen = -1;
}
/* from tick(), every 2 s while a reading's menu is open (the app's refresh() samples every 5 s meanwhile) */
static void isLive(void) {
	if (isOpen < 0 || isOpen >= RD_N || !riMenu[isOpen]) return;
	if (rdHaveS) mon_stats(&rdS);                  /* fresh per-core, memory and network numbers for the open menu */
	isKick(isOpen);                                /* ui7m-c5 */
	isFill(isOpen, 1);
}
