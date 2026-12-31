/* mon_ddc.inc - external monitors and TVs in the AspireSMC menu (ddc1, 17 Dec 2026; ../common/ddc_core.c does the bus).
   Owner 17 Dec: "external display brightness with the main brightness slider", full DDC/CI control.
   - Under the built-in Brightness row: one row per external screen (its name, then a slider between the two suns), and
     a "<screen> Sound & Input" item whose submenu has Volume, Mute, Contrast and the screen's inputs. Built at every
     menu open from what ddc_core knows; nothing is shown without an external screen.
   - Sync (pref DDCSync, on by default): the built-in brightness, however it changed (the keys, this menu, the pane, Control
     Center), is sent to every external screen. Read every 0.5 s only while an external screen is there.
   - A screen that does not take DDC (many TVs, DisplayLink, some docks): dimmed in software (gamma), pref DDCSoftDim
     0 never / 1 automatically (default) / 2 always. The menu app owns the gamma (macOS resets it when the process that
     set it quits): the pane's level reaches it through the pref DDCSoftPct.<vendor>.<model>.<serial>.
   - Sleep and wake: no bus traffic from "going to sleep" until 6 s after power-on, then the screens are looked for again
     (framebuffer only: no HID, no USB). Not in a background login session (fus1).
   10.4 (gClassic, menus without views): plain items with the level; the pane has the sliders.
   Included after the action functions of mon_app.c; ddcInit() just before powerInit() (after the fus1 observers), ddcMenu() from aMenuWillOpen,
   ddcTick() from tick, ddcPower(0 / 1) from pwrCb, ddcScreens(0 / 1) from aScreensSlept / aScreensWoke, ddcQuit() from aQuit. */
#include "../common/ddc_core.h"

#define DDC_IT_MAX 48
static id gDdcIt[DDC_IT_MAX];                      /* the items this file put in the menu (removed at the next open) */
static int gDdcItN, gDdcOn, gDdcLastB = -1, gDdcGen = -1;
static volatile int gDdcPrefDirty = 1;             /* v7: set by prefsPosted (the pane wrote); read once at launch */
static double gDdcHold;                            /* a slider is being dragged here: the tick does not move it */

/* v10 (S5): one owner of the bus hold, as in the pane: each reason has its bit, the bus is free when none is left */
enum { DDC_OFF_DISPLAY = 1, DDC_OFF_SLEEP = 2, DDC_OFF_USER = 4 };
static int gDdcOff, gDdcWaitMs;
static double gDdcSyncAt;                          /* the built-in brightness is not read before this (a wake, no panel) */
static double gDdcSaveAt;                          /* sync moved the screens: their software levels are saved then */
static int ddcPrefNew(const char *k, int v);
static void ddcLog(const char *line) { syslog(5, "AspireSMC: %s", line); }
static void ddcKey(const DdcScreen *s, char *k, int n) {
	snprintf(k, (size_t)n, "DDCSoftPct.%u.%u.%u", (unsigned)s->vendor, (unsigned)s->model, (unsigned)s->serial);
}
/* CGDisplayRegisterReconfigurationCallback (10.3+): a screen plugged, unplugged, mirrored or woken */
static void ddcReconf(uint32_t display, uint32_t flags, void *info) {
	if (gDdcOn && !(flags & 1) && !gDdcOff)                  /* after the change; asleep or switched out: ddcOffSet rescans later */
		ddc_rescan(2500);
}
/* rev1222: the ms left of the 6 s after a wake this app did not see (it was started since) */
static int ddcWakeLeft(void) {
	struct { long s; int us; int pad; } wt = {0, 0, 0};
	size_t n = sizeof wt;
	if (sysctlbyname("kern.waketime", &wt, &n, 0, 0) != 0 || wt.s <= 0)
		return 0;
	double since = CFAbsoluteTimeGetCurrent() - ((double)wt.s + wt.us / 1e6 - 978307200.0);
	return since >= 0 && since < 6.0 ? (int)((6.0 - since) * 1000.0) : 0;
}
static double gDdcQuiet;                           /* no bus traffic before this time (6 s after a wake) */
static void ddcInit(void) {
	if (gDdcOn || !mon_pref_get_int("DDCOn", 0, 1, 1))
		return;
	if (gFusBg) {                                  /* v8 (review N1): a background session starts held, no bus traffic */
		gDdcOff |= DDC_OFF_USER;
		ddc_pause(-1);
		ddc_soft_hold(1);
	}
	int left = ddcWakeLeft();
	double q = (gDdcQuiet - CFAbsoluteTimeGetCurrent()) * 1000.0;   /* c7c: a wake of the screens alone */
	if (q > left && q <= 6000) left = (int)q;
	if (left > 0) {
		gDdcSyncAt = CFAbsoluteTimeGetCurrent() + left / 1000.0;
		if (gFusBg)
			gDdcWaitMs = left;                 /* held already: counts when this user is back */
		else
			ddc_pause(left);
	} else if (!gFusBg)
		ddc_pause(0);                              /* c7b: held since ddcSwitchOff */
	if (ddc_start(ddcLog) != 0) {
		syslog(5, "AspireSMC: DDC: not available on this system");
		return;
	}
	gDdcOn = 1;
	ddc_set_softdim(mon_pref_get_int("DDCSoftDim", 0, 2, 1));
	int (*reg)(void (*)(uint32_t, uint32_t, void *), void *) =
		(int (*)(void (*)(uint32_t, uint32_t, void *), void *))dlsym((void *)-2, "CGDisplayRegisterReconfigurationCallback");
	static int watching;                           /* c7b: once, also when switched off and on */
	if (reg && !watching)                          /* sym-ok: 10.3+, NULL-checked */
		watching = reg(ddcReconf, 0) == 0;
}
static void ddcOffSet(int bit, int on, int waitMs) {
	static int slept;                              /* c7c: ddcMenu() says "lit" at every opening: only after a sleep */
	int was = gDdcOff, woke = bit == DDC_OFF_DISPLAY && !on && slept;
	if (bit == DDC_OFF_DISPLAY) slept = on;
	if (!gDdcOn) {                                 /* switched off: remembered for ddcInit */
		if (woke) gDdcQuiet = CFAbsoluteTimeGetCurrent() + waitMs / 1000.0;
		return;
	}
	gDdcOff = on ? was | bit : was & ~bit;
	if (!on && (was & bit) && waitMs > gDdcWaitMs) gDdcWaitMs = waitMs;
	if (gDdcOff && !was) {
		ddc_soft_hold(1);                          /* the saved gamma back, never a dimmed screen left */
		ddc_pause(-1);                             /* held, not a clock (review F4) */
	}
	if (!gDdcOff && was) {
		double now = CFAbsoluteTimeGetCurrent(), left = (gDdcQuiet - now) * 1000.0;
		if (left > gDdcWaitMs && left <= 6000) gDdcWaitMs = (int)left;   /* a user switch never cuts the wait after a wake */
		gDdcQuiet = now + gDdcWaitMs / 1000.0;
		ddc_soft_hold(0);
		ddc_pause(gDdcWaitMs);
		ddc_rescan(gDdcWaitMs);
		gDdcSyncAt = gDdcQuiet;   /* a panel still lighting up is not a change */
		gDdcWaitMs = 0;
	}
}
static void ddcSoftSave(void) {                    /* v10 (S4): the levels in use, for the next launch or replug */
	gDdcSaveAt = 0;
	for (int i = 0; i < ddc_count(); i++) {
		DdcScreen s;
		char k[64];
		if (!ddc_is_soft(i) || ddc_get(i, &s) != 0) continue;
		ddcKey(&s, k, sizeof k);
		mon_pref_set_int(k, s.softpct);
		ddcPrefNew(k, s.softpct);                  /* our own level: not "new from the pane" */
	}
}
static void ddcQuit(void) {
	if (!gDdcOn) return;
	if (gDdcSaveAt) ddcSoftSave();
	ddc_restore();
	ddc_stop();
}
/* c7b (M2 / P2): the pane's "Control external screens" went off: gamma back, no bus traffic, the menu's rows go at its
   next open. ddcInit() starts it again. */
static uint32_t gDdcHad[DDC_MAXS];                 /* the screens whose saved software level was applied */
static void ddcSwitchOff(void) {
	ddcQuit();
	ddc_pause(-1);
	gDdcOn = 0;
	gDdcLastB = -1;
	memset(gDdcHad, 0, sizeof gDdcHad);
}
/* fus1 (from aFusResign / aFusBecome, and at start in a background session): a background session leaves the screens
   to the user at the screen: its gamma back, no bus traffic, no sync (XPS parity ddc1x) */
static void ddcFus(int bg) { ddcOffSet(DDC_OFF_USER, bg, 1500); }
static void ddcPower(int on) {
	ddcOffSet(DDC_OFF_SLEEP, !on, 6000);           /* the framebuffers train their links first */
	if (on) ddcOffSet(DDC_OFF_DISPLAY, 0, 6000);   /* never left held by a missed screens-wake notification (as B2) */
}
static void ddcScreens(int lit) { ddcOffSet(DDC_OFF_DISPLAY, !lit, 6000); }   /* aScreensSlept / aScreensWoke (10.6+) */

/* ---- menu actions ---- */
static double gDdcTouch;                           /* v10 (S3): the last slider action: no new rows for 10 s after it */
static void ddcHeld(void) { gDdcTouch = CFAbsoluteTimeGetCurrent(); gDdcHold = gDdcTouch + 2.0; }
/* v9 (R8): a control's tag stands for its display, not for a place in the list. v11 (P3): one slot per display id, never
   used for another one before the next menu open, so a control kept from older rows still means its own screen */
#define DDC_SLOTS 64
static uint32_t gDdcRowId[DDC_SLOTS];
static int ddcSlotOf(uint32_t id) {                /* 0xFF (no display) when the table is full */
	for (int k = 0; k < DDC_SLOTS; k++) {
		if (!gDdcRowId[k]) gDdcRowId[k] = id;
		if (gDdcRowId[k] == id) return k;
	}
	return 0xFF;
}
static int ddcRowIdx(long tag) {                  /* its place now, -1 (ignored by ddc_get / ddc_set) when it is gone */
	int k = (int)(tag & 0xFF);
	return k < DDC_SLOTS && gDdcRowId[k] ? ddc_index_of(gDdcRowId[k]) : -1;
}
static int ddcIdx(id sender) { return ddcRowIdx(mGetLong(sender, "tag")); }   /* sel-ok: sender is an NSSlider (ddcSlider) or an NSMenuItem (ddcNewItem); -tag is NSControl/NSMenuItem 10.0 */
static void aDdcBright(id self, SEL _c, id sender) {
	int i = ddcIdx(sender), v = (int)(mGetDouble(sender, "doubleValue") + 0.5);   /* sel-ok: sender is the NSSlider made in ddcSlider (NSControl 10.0) */
	DdcScreen s;
	ddcHeld();
	if (ddc_get(i, &s) != 0) return;
	int max = s.v[DDC_BRIGHT].max > 0 ? s.v[DDC_BRIGHT].max : 100;
	ddc_set(i, DDC_BRIGHT, (v * max + 50) / 100);
	if (ddc_is_soft(i)) {                          /* the pane shows the same level (v6: the core's rule) */
		double t = CFAbsoluteTimeGetCurrent();     /* c7b M5: saved once by ddcSoftSave, when the worker has it */
		gDdcSaveAt = (t < gDdcSyncAt ? gDdcSyncAt : t) + 2.0;
	}
}
static void ddcSlot(id sender, int slot) {
	int i = ddcIdx(sender), v = (int)(mGetDouble(sender, "doubleValue") + 0.5);   /* sel-ok: sender is the NSSlider made in ddcSlider (NSControl 10.0) */
	DdcScreen s;
	ddcHeld();
	if (ddc_get(i, &s) != 0) return;
	int max = s.v[slot].max > 0 ? s.v[slot].max : 100;
	ddc_set(i, slot, (v * max + 50) / 100);
}
static void aDdcVol(id self, SEL _c, id sender) { ddcSlot(sender, DDC_VOLUME); }
static void aDdcCon(id self, SEL _c, id sender) { ddcSlot(sender, DDC_CONTRAST); }
/* mute1: the volume to 0 and back (MonitorControl's way): a TV may take VCP 0x8D and ignore it. The volume to go back to
   is a pref, by screen, so the menu app and the pane can undo each other's mute; 25 when there is none */
static void ddcMuteSet(int i, const DdcScreen *s, int on) {
	char k[64];
	int vol = s->v[DDC_VOLUME].cur;
	snprintf(k, sizeof k, "DDCMuteVol.%u.%u.%u", (unsigned)s->vendor, (unsigned)s->model, (unsigned)s->serial);
	if (on) {
		if (vol > 0) mon_pref_set_int(k, vol);
		ddc_set(i, DDC_VOLUME, 0);
		return;
	}
	if (s->v[DDC_MUTE].cur == 1) ddc_set(i, DDC_MUTE, 2);   /* muted by its own command */
	if (vol <= 0) ddc_set(i, DDC_VOLUME, mon_pref_get_int(k, 1, 65535, 25));
}
static void aDdcMute(id self, SEL _c, id sender) {
	int i = ddcIdx(sender);
	DdcScreen s;
	if (ddc_get(i, &s) == 0) ddcMuteSet(i, &s, s.v[DDC_VOLUME].cur != 0);
}
static void aDdcInput(id self, SEL _c, id sender) {
	long t = mGetLong(sender, "tag");
	ddc_set(ddcRowIdx(t), DDC_INPUT, (int)(t >> 8) & 0xFF);
}

/* ---- the rows ---- */
static id ddcNewItem(const char *title, const char *action, long tag) {
	id it = m0(C("NSMenuItem"), "alloc");
	it = ((id (*)(id, SEL, id, SEL, id))objc_msgSend)(it, S("initWithTitle:action:keyEquivalent:"), ns(title),
		action ? S(action) : (SEL)0, ns(""));
	if (action)
		m1(it, "setTarget:", gTarget);
	mLong(it, "setTag:", tag);
	return it;                                     /* +1: the caller inserts and releases */
}
static void ddcPut(id menu, id it, long *at) {     /* into the main menu at *at, remembered for removal */
	((void (*)(id, SEL, id, long))objc_msgSend)(menu, S("insertItem:atIndex:"), it, (*at)++);
	if (gDdcItN < DDC_IT_MAX)
		gDdcIt[gDdcItN++] = it;
	m0(it, "release");
}
static id ddcSlider(id v, NSRect r, const char *action, int tag, double val, const char *ax) {
	id sl = mRect(m0(C("NSSlider"), "alloc"), "initWithFrame:", r);
	m2(m0(sl, "cell"), "accessibilitySetOverrideValue:forAttribute:", ns(ax), ns("AXDescription"));
	mDouble(sl, "setMinValue:", 0.0);
	mDouble(sl, "setMaxValue:", 100.0);
	mDouble(sl, "setDoubleValue:", val);
	mBool(sl, "setContinuous:", 1);
	m1(sl, "setTarget:", gTarget);
	mSel(sl, "setAction:", S(action));
	mLong(sl, "setTag:", tag);
	mLong(sl, "setAutoresizingMask:", 2);
	m1(v, "addSubview:", sl);
	m0(sl, "release");
	return sl;
}
static int ddcPct(const DdcVal *v) {
	int max = v->max > 0 ? v->max : 100, c = v->cur < 0 ? max / 2 : v->cur;
	return (c * 100 + max / 2) / max;
}
/* a named slider row in a view item: the name over the slider, suns (brightness) or the bare slider */
static id ddcRowView(const char *name, const char *action, int tag, int pct, int suns, const char *ax, const char *tip, id *ctl) {
	CGFloat h = LBL_H + 32;                        /* osgeo1 metrics: the name, then the slider row */
	id v = mRect(m0(C("NSView"), "alloc"), "initWithFrame:", R(0, 0, ROW_W, h));
	mLong(v, "setAutoresizingMask:", 2);
	label(v, R(INSET_L - 2, 30, ROW_W - INSET_L - INSET_R, LBL_H), name, mFloat(C("NSFont"), "systemFontOfSize:", FONT_SZ), tgrey(0.0), 0);
	if (suns) {
		sun(v, INSET_L - 3, 15.0, 14.0, 4);
		*ctl = ddcSlider(v, R(INSET_L + 17, 4, ROW_W - INSET_L - 17 - INSET_R - 27, 22), action, tag, pct, ax);
		sun(v, ROW_W - INSET_R - 21, 15.0, 21.0, 1);
	} else
		*ctl = ddcSlider(v, R(INSET_L - 2, 4, ROW_W - INSET_L - INSET_R + 2, 22), action, tag, pct, ax);
	m1(v, "setToolTip:", ns(tip));
	m1(*ctl, "setToolTip:", ns(tip));
	return v;                                      /* +1 */
}
/* v10 (S3): the controls of each row. While the menu is open they are updated where they are; the rows are made again
   only when the screens or what they offer changed, 10 s after the last slider action at the earliest. Items taken out of an open menu
   stay alive until the next open, so a slider the user still holds is never freed under the mouse */
static struct { id line, bright, vol, con, mute, in[16]; int slot; } gDdcCtl[DDC_MAXS];
static unsigned gDdcSig;
static id gDdcOld[DDC_IT_MAX];
static int gDdcOldN;
static int ddcHas(const DdcScreen *s, int slot) { return s->v[slot].listed != 0 && (s->v[slot].known || !s->answers); }
static int ddcMuted(const DdcScreen *s) {
	return s->v[DDC_VOLUME].cur == 0;
}
static int ddcLevel(const DdcScreen *s) { return s->soft ? s->softpct : ddcPct(&s->v[DDC_BRIGHT]); }
static unsigned ddcSig(void) {
	int n = ddc_count();
	unsigned h = 2166136261u + (unsigned)n;
	for (int i = 0; i < n && i < DDC_MAXS; i++) {
		DdcScreen s;
		if (ddc_get(i, &s) != 0) continue;
		h = (h ^ s.id) * 16777619u;
		h = (h ^ (unsigned)(ddcHas(&s, DDC_VOLUME) | ddcHas(&s, DDC_CONTRAST) << 1 | (s.via == DDC_VIA_NONE) << 2)) * 16777619u;
		for (const char *c = s.name; *c; c++) h = (h ^ (unsigned char)*c) * 16777619u;
		for (int k = 0; k < s.ninputs; k++) h = (h ^ (unsigned)(s.inputs[k] + 256)) * 16777619u;
	}
	return h;
}
static void ddcRowsUpdate(void) {
	gDdcGen = ddc_generation();
	for (int i = 0; i < DDC_MAXS; i++) {
		DdcScreen s;
		if ((!gDdcCtl[i].bright && !gDdcCtl[i].line) || ddc_get(ddcRowIdx(gDdcCtl[i].slot), &s) != 0) continue;
#ifdef __i386__
		if (gClassic) {
			char t[120];
			snprintf(t, sizeof t, "%s: %d %%", s.name, ddcLevel(&s));
			m1(gDdcCtl[i].line, "setTitle:", ns(t));
			continue;
		}
#endif
		mDouble(gDdcCtl[i].bright, "setDoubleValue:", ddcLevel(&s));
		if (gDdcCtl[i].vol) mDouble(gDdcCtl[i].vol, "setDoubleValue:", ddcPct(&s.v[DDC_VOLUME]));
		if (gDdcCtl[i].con) mDouble(gDdcCtl[i].con, "setDoubleValue:", ddcPct(&s.v[DDC_CONTRAST]));
		if (gDdcCtl[i].mute) mLong(gDdcCtl[i].mute, "setState:", ddcMuted(&s));   /* sel-ok: NSMenuItem 10.0 */
		for (int k = 0; k < 16 && k < s.ninputs; k++)
			if (gDdcCtl[i].in[k]) mLong(gDdcCtl[i].in[k], "setState:", (s.v[DDC_INPUT].cur & 0xFF) == s.inputs[k]);   /* sel-ok: NSMenuItem 10.0 */
	}
}
/* r1: with an external screen in the menu the built-in slider has a name too, over it as in ddcRowView */
static void ddcOwnName(int on) {
	static id nm;
	static int was;
	id v = gBright ? m0(gBright, "superview") : 0;
	if (!v || on == was)
		return;
	was = on;
	if (!nm)
		nm = label(v, R(INSET_L - 2, 32, ROW_W - INSET_L - INSET_R, LBL_H), "Built-in Display",
			mFloat(C("NSFont"), "systemFontOfSize:", FONT_SZ), tgrey(0.0), 0);
	mBool(nm, "setHidden:", !on);
	((void (*)(id, SEL, NSRect))objc_msgSend)(v, S("setFrame:"), R(0, 0, ROW_W, on ? LBL_H + 34 : BRIGHT_H));
}
static void ddcRows(void) {
	id menu = gMenu;
	for (int k = 0; k < gDdcItN; k++) {
		if (gOpen && gDdcOldN < DDC_IT_MAX) gDdcOld[gDdcOldN++] = m0(gDdcIt[k], "retain");
		m1(menu, "removeItem:", gDdcIt[k]);
	}
	gDdcItN = 0;
	memset(gDdcCtl, 0, sizeof gDdcCtl);
	gDdcGen = ddc_generation();
	gDdcSig = ddcSig();
	int n = !gDdcOn || gFusBg || !mon_pref_get_int("DDCMenu", 0, 1, 1) ? 0 : ddc_count();
	ddcOwnName(n > 0);
	if (n <= 0) return;
	id after = gBrightWhy ? gBrightWhy : gBrightIt;
	if (!after) return;
	long at = ((long (*)(id, SEL, id))objc_msgSend)(menu, S("indexOfItem:"), after) + 1;
	for (int i = 0; i < n && i < DDC_MAXS; i++) {
		DdcScreen s;
		char t[120];
		if (ddc_get(i, &s) != 0) continue;
		int tag = gDdcCtl[i].slot = ddcSlotOf(s.id);
		int b = ddcLevel(&s);
#ifdef __i386__
		if (gClassic) {                            /* 10.4: no views in menus */
			snprintf(t, sizeof t, "%s: %d %%", s.name, b);
			id it = ddcNewItem(t, 0, 0);
			mBool(it, "setEnabled:", 0);
			m1(it, "setToolTip:", ns("This screen\xE2\x80\x99s brightness."));
			ddcPut(menu, it, &at);
			gDdcCtl[i].line = it;
			continue;
		}
#endif
		id it = ddcNewItem("", 0, 0);
		id itv = ddcRowView(s.name, "ddcBright:", tag, b, 1, "Brightness", "How bright this screen is.", &gDdcCtl[i].bright);
		m1(it, "setView:", itv);
		m0(itv, "release");
		ddcPut(menu, it, &at);
		int vol = ddcHas(&s, DDC_VOLUME), con = ddcHas(&s, DDC_CONTRAST);
		if (s.via == DDC_VIA_NONE || (!vol && !con && s.ninputs == 0))
			continue;                              /* software dimming only: nothing else to offer */
		snprintf(t, sizeof t, "%s Sound & Input", s.name);
		id sub = newMenu(t), si = ddcNewItem(t, 0, 0);
		m1(si, "setToolTip:", ns("Settings kept inside the screen itself."));
		if (vol) {
			id vi = ddcNewItem("", 0, 0);
			id viv = ddcRowView("Volume", "ddcVol:", tag, ddcPct(&s.v[DDC_VOLUME]), 0, "Volume",
				"How loud the screen\xE2\x80\x99s own speakers play.", &gDdcCtl[i].vol);
			m1(vi, "setView:", viv);
			m0(viv, "release");
			m1(sub, "addItem:", vi); m0(vi, "release");
			id mu = ddcNewItem("Mute", "ddcMute:", tag);
			mLong(mu, "setState:", ddcMuted(&s));
			m1(mu, "setToolTip:", ns("Silences the screen\xE2\x80\x99s own speakers."));
			gDdcCtl[i].mute = mu;
			m1(sub, "addItem:", mu); m0(mu, "release");
		}
		if (con) {
			id ci = ddcNewItem("", 0, 0);
			id civ = ddcRowView("Contrast", "ddcCon:", tag, ddcPct(&s.v[DDC_CONTRAST]), 0, "Contrast",
				"The difference between light and dark on this screen.", &gDdcCtl[i].con);
			m1(ci, "setView:", civ);
			m0(civ, "release");
			m1(sub, "addItem:", ci); m0(ci, "release");
		}
		if (s.ninputs) {
			if (vol || con) m1(sub, "addItem:", m0(C("NSMenuItem"), "separatorItem"));
			id hd = ddcNewItem("Input", 0, 0);
			mBool(hd, "setEnabled:", 0);
			m1(sub, "addItem:", hd); m0(hd, "release");
			for (int k = 0; k < s.ninputs; k++) {
				char nb[32];
				id ii = ddcNewItem(ddc_input_name(s.inputs[k], nb, sizeof nb), "ddcInput:", (long)s.inputs[k] << 8 | tag);
				mLong(ii, "setState:", (s.v[DDC_INPUT].cur & 0xFF) == s.inputs[k]);
				m1(ii, "setToolTip:", ns("Shows the device plugged into this socket of the screen."));
				if (k < 16) gDdcCtl[i].in[k] = ii;
				m1(sub, "addItem:", ii); m0(ii, "release");
			}
		}
		m1(si, "setSubmenu:", sub);
		m0(sub, "release");
		ddcPut(menu, si, &at);
	}
}
/* the menu opens: read the screens once (their own buttons may have changed them), the rows now, again when read */
static void ddcMenuRows(void) {                    /* v11 (P8): from menuNeedsUpdate:, the place to add and remove items */
	while (gDdcOldN) m0(gDdcOld[--gDdcOldN], "release");
	memset(gDdcRowId, 0, sizeof gDdcRowId);
	ddcRows();
}
static void ddcMenu(void) {
	gDdcTouch = 0;
	ddcScreens(1);                                 /* a menu was opened: the screens are lit */
	if (gDdcOn && !gFusBg && ddc_count()) { ddc_refresh(); ddc_soft_reapply(); }
	if (darwinMajor() < 9) ddcMenuRows();          /* 10.4: the one call is menuNeedsUpdate: itself */
}
/* the last DDCSoftPct level seen per screen: a level is taken once, when it changes (or first seen at launch) */
static int ddcPrefNew(const char *k, int v) {
	static struct { char k[48]; int v; } seen[16];
	static int n;
	int i = 0;
	while (i < n && strcmp(seen[i].k, k)) i++;
	if (i < n) {
		if (seen[i].v == v) return 0;
		seen[i].v = v;
		return 1;
	}
	if (n < 16) { snprintf(seen[n].k, sizeof seen[n].k, "%s", k); seen[n++].v = v; }
	return 1;
}
/* v10 (S4): the saved levels of software-dimmed screens. One that was just plugged in, or just turned out to need
   software dimming, takes its level; the others only a level the pane changed (review F2: sync is not undone) */
static void ddcSoftPrefs(void) {
	uint32_t now[DDC_MAXS] = {0};
	for (int i = 0; i < ddc_count() && i < DDC_MAXS; i++) {
		DdcScreen s;
		char k[64];
		int old = 0;
		if (ddc_get(i, &s) != 0 || !ddc_is_soft(i)) continue;
		now[i] = s.id;
		for (int j = 0; j < DDC_MAXS; j++) if (gDdcHad[j] == s.id) old = 1;
		ddcKey(&s, k, sizeof k);
		int want = mon_pref_get_int(k, 0, 100, -1);
		if (want >= 0 && (ddcPrefNew(k, want) || !old))
			ddc_set(i, DDC_BRIGHT, (want * (s.v[DDC_BRIGHT].max > 0 ? s.v[DDC_BRIGHT].max : 100) + 50) / 100);
	}
	memcpy(gDdcHad, now, sizeof gDdcHad);
}
/* v11 (A10-1): is the built-in screen on? With its lid closed mon_read_bright falls back to the main display, which is then
   the external one. Before 10.12 a panel may not be marked built in and there is no such fallback: a lone screen there
   never follows itself (c7b M1) */
static int ddcBuiltIn(void) {
	static int32_t (*list)(uint32_t, uint32_t *, uint32_t *);
	static uint32_t (*isIn)(uint32_t);
	uint32_t ids[16], n = 0;
	if (!list) list = (int32_t (*)(uint32_t, uint32_t *, uint32_t *))dlsym((void *)-2, "CGGetOnlineDisplayList");
	if (!isIn) isIn = (uint32_t (*)(uint32_t))dlsym((void *)-2, "CGDisplayIsBuiltin");
	if (!list || !isIn || list(16, ids, &n) != 0) return 1;
	if (darwinMajor() < 16) return n > 1;
	for (uint32_t i = 0; i < n && i < 16; i++) if (isIn(ids[i])) return 1;
	return 0;
}
/* every 0.5 s (tick) */
static void ddcTick(void) {
	static int softGen = -1;
	if (!gDdcOn && gDdcPrefDirty) {                /* c7b: the pane wrote: switched on? */
		gDdcPrefDirty = 0;
		ddcInit();
		gDdcPrefDirty = gDdcOn;                    /* its other choices are read below */
	}
	if (!gDdcOn || gDdcOff) return;                /* asleep or switched out: ddcOffSet paused everything */
	if (gDdcPrefDirty && !mon_pref_get_int("DDCOn", 0, 1, 1)) {
		gDdcPrefDirty = 0;
		ddcSwitchOff();
		return;
	}
	double t = CFAbsoluteTimeGetCurrent();
	int dirty = gDdcPrefDirty, g = ddc_generation();
	if (gDdcSyncAt > t + 16.0) gDdcSyncAt = t;     /* v11c: the clock was set back */
	if (dirty && gDdcSaveAt)                       /* v11c (V11B-1): not over a level the pane just wrote, before the worker has it */
		gDdcSaveAt = (t < gDdcSyncAt ? gDdcSyncAt : t) + 2.0;
	if (dirty) {                                   /* v7: only after the pane's org.acer5920g.monitor.prefs post (no poll) */
		gDdcPrefDirty = 0;
		ddc_set_softdim(mon_pref_get_int("DDCSoftDim", 0, 2, 1));   /* the pane's "Dim in software" choice */
	}
	if (dirty || g != softGen) {                   /* also when screens came, went or were read */
		softGen = g;
		ddcSoftPrefs();
		if (dirty) ddc_soft_reapply();             /* System Preferences quitting resets the gamma it touched */
	}
	if (gOpen && ddc_generation() != gDdcGen && t >= gDdcHold) {   /* read while the menu is open */
		if (ddcSig() == gDdcSig) ddcRowsUpdate();
		else if (t >= gDdcTouch + 10.0 && gDdcOldN + gDdcItN <= DDC_IT_MAX) ddcRows();
	}
	static unsigned ids;                           /* v11 (A10-3): other screens, or sync off: the next reading is only the base */
	unsigned now = 0;
	int n = ddc_count(), sync = n && mon_pref_get_int("DDCSync", 0, 1, 1);
	for (int i = 0; i < n; i++) {
		DdcScreen s;
		if (ddc_get(i, &s) == 0) now += (s.id + 1u) * 2654435761u;
	}
	if (now != ids || !sync) gDdcLastB = -1;
	ids = now;
	if (!n) return;
	if (sync && t >= gBrightHold && t >= gDdcSyncAt) {
		int in = ddcBuiltIn(), b = in ? mon_read_bright() : MON_NA;   /* v10 (S1): mon_read_quick never reads it */
		if (!in) gDdcLastB = -1;
		if (na(b))
			gDdcSyncAt = t + 5.0;                  /* no built-in screen, or its lid is closed: not asked twice a second */
		else if (b != gDdcLastB) {
			if (gDdcLastB >= 0) {                  /* not at launch: the screens keep their own level until a change */
				ddc_set_bright_all(b);
				gDdcSaveAt = t + 2.0;
			}
			gDdcLastB = b;
		}
	}
	if (gDdcSaveAt && (t >= gDdcSaveAt || gDdcSaveAt > t + 16.0)) ddcSoftSave();   /* v11c (R8-5): or the clock was set back */
}
/* the built-in slider of this menu: the external screens at once (the tick would follow 0.5 s later) */
static void ddcFollow(int percent) {
	if (gDdcOn && !gDdcOff && mon_pref_get_int("DDCSync", 0, 1, 1) && ddc_count() && ddcBuiltIn()) {   /* c7b M1 */
		double now = CFAbsoluteTimeGetCurrent();
		percent = mon_bright_round(percent);       /* v11 (A10-2): as it will read back, so the tick sends nothing more */
		ddc_set_bright_all(percent);
		gDdcLastB = percent;
		gDdcSaveAt = (now < gDdcSyncAt ? gDdcSyncAt : now) + 2.0;   /* v11 (P4): once the worker could apply it */
	}
}
