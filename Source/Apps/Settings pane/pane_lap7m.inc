/* pane_lap7m.inc (ui-round 7m-b, 17 Dec 2026): Power & Cooling's third page on a ThinkSMC / EnvySMC laptop (approved
   mockup: ThinkSMC cooling). UI-CONTRACT-thinksmc1.md: fan-curve (up to 8 pairs: temperature 20-84 C rising, level 1-7 or
   0x40 = full speed), fan-curve-on, fan-curve-temp, fan-count / fan-rpm-2, fan-max(-ok), lap-mode / skin-protect,
   safe-mode (every write control hidden), posture-ok / posture / tablet-input-on. Each control only where its key is.
   Fan stop (level 0, fan-stop-ok) is not offered: the contract wants a confirm sheet for it first. */
#define LF_PTS 8
static const int kLfTemp[14] = {20, 25, 30, 35, 40, 45, 50, 55, 60, 65, 70, 75, 80, 84};
static const char *const kLfTempS[14] = {"20 \xC2\xB0""C", "25 \xC2\xB0""C", "30 \xC2\xB0""C", "35 \xC2\xB0""C", "40 \xC2\xB0""C",
	"45 \xC2\xB0""C", "50 \xC2\xB0""C", "55 \xC2\xB0""C", "60 \xC2\xB0""C", "65 \xC2\xB0""C", "70 \xC2\xB0""C", "75 \xC2\xB0""C",
	"80 \xC2\xB0""C", "84 \xC2\xB0""C"};
static const char *const kLfLvl[8] = {"Level 1", "Level 2", "Level 3", "Level 4", "Level 5", "Level 6", "Level 7", "Full Speed"};
static unsigned char gLfCur[2 * LF_PTS];          /* the curve being edited: temperature, level pairs */
static int gLfN;
static id gLfT[3][LF_PTS], gLfL[3][LF_PTS], gLfMode[3], gLfKeep[3], gLfV[3][4], gLfAdd[3], gLfDel[3], gLfNote[3], gLfAp[3];
static CGFloat gLfY0[3];                          /* where the first point row is: the buttons follow the last shown row */
static int lfHasFan(const MonLaptop *l) { return l->loaded && (l->curve_ok || l->max_ok || l->fan_n == 2); }
static int lfHasPosture(const MonLaptop *l) { return l->loaded && l->posture_ok; }
static int lfHas(void) {
	MonLaptop l;
	lsmcRead(&l);
	return lfHasFan(&l) || lfHasPosture(&l);
}
static const char *lfPageName(void) {
	MonLaptop l;
	lsmcRead(&l);
	return lfHasFan(&l) && lfHasPosture(&l) ? "Fan & Posture" : lfHasFan(&l) ? "Fan" : "Posture";
}
static int lfAbs(int x) { return x < 0 ? -x : x; }
static int lfSame(const unsigned char *a, const unsigned char *b, int n) {
	for (int i = 0; i < n; i++)
		if (a[i] != b[i])
			return 0;
	return 1;
}
static int lfTempIdx(int t) {
	int best = 0;
	for (int i = 0; i < 14; i++)
		if (lfAbs(kLfTemp[i] - t) < lfAbs(kLfTemp[best] - t))
			best = i;
	return best;
}
static int lfLvlIdx(int lv) { return lv >= 0x40 ? 7 : lv < 1 ? 0 : lv > 7 ? 6 : lv - 1; }
/* "45:1,55:2,..." (FanCurve, what the menu bar app applies at login) */
static void lfFmt(const unsigned char *c, int n, char *b, size_t bn) {
	b[0] = 0;
	for (int i = 0; i < n; i++) {
		size_t k = strlen(b);
		snprintf(b + k, bn - k, "%s%d:%d", i ? "," : "", c[2 * i], c[2 * i + 1]);
	}
}
static void lfLoad(const MonLaptop *l) {
	static const unsigned char def[10] = {45, 1, 55, 2, 65, 3, 72, 5, 80, 7};
	char s[96];
	if (l->curve_n > 0) {
		memcpy(gLfCur, l->curve, sizeof(gLfCur));
		gLfN = l->curve_n;
	} else if (mon_pref_get_str("FanCurve", s, sizeof(s)) == 0 && (gLfN = mon_lsmc_curve_parse(s, gLfCur)) > 0) {
	} else {
		memcpy(gLfCur, def, sizeof(def));
		gLfN = 5;
	}
}
static void lfSync(int m) {                         /* the rows from gLfCur; rows past the count hidden */
	for (int i = 0; i < LF_PTS; i++) {
		if (!gLfT[m][i])
			continue;
		mBool(gLfT[m][i], "setHidden:", i >= gLfN);
		mBool(gLfL[m][i], "setHidden:", i >= gLfN);
		if (i < gLfN) {
			mLong(gLfT[m][i], "selectItemAtIndex:", lfTempIdx(gLfCur[2 * i]));
			mLong(gLfL[m][i], "selectItemAtIndex:", lfLvlIdx(gLfCur[2 * i + 1]));
		}
	}
	if (!gLfT[m][0])                                  /* r1: no curve rows in this view (Debug has them): nothing to place */
		return;
	CGFloat yb = gLfY0[m] + gLfN * 24;
	origin(gLfAdd[m], COL_L - 6, yb + 2);   /* sel-ok: NSView setFrameOrigin: is 10.0 */
	origin(gLfDel[m], COL_L + 100, yb + 2);   /* sel-ok: NSView setFrameOrigin: is 10.0 */
	origin(gLfAp[m], COL_L + 222, yb + 2);   /* sel-ok: NSView setFrameOrigin: is 10.0 */
	origin(gLfKeep[m], COL_L - 2, yb + 37);   /* sel-ok: NSView setFrameOrigin: is 10.0 */
	if (gLfAdd[m]) mBool(gLfAdd[m], "setEnabled:", gLfN < LF_PTS);
	if (gLfDel[m]) mBool(gLfDel[m], "setEnabled:", gLfN > 1);
}
static void lfRefresh(const MonLaptop *l) {
	int m = (int)(gU - gUIs);
	char b[96];
	if (gLfMode[m])
		mLong(gLfMode[m], "selectItemAtIndex:", l->max_ok && l->fan_max == 1 ? (l->curve_ok ? 2 : 1) : l->curve_ok && l->curve_on == 1 ? 1 : 0);
	if (gU->lapTab && strcmp(l->kind, "HP"))
		mLong(gU->lapTab, "setState:", l->tab_off == 1);   /* sel-ok: a check box (Lenovo posture card) */
	if (gLfKeep[m])
		mLong(gLfKeep[m], "setState:", mon_pref_get_int("FanModeRestore", 0, 1, 0) == 1);
	if (gLfV[m][0]) {
		snprintf(b, sizeof(b), na(l->fan_rpm) ? DASH : l->fan_rpm ? "%d rpm" : "Stopped", l->fan_rpm);
		setStr(gLfV[m][0], "setStringValue:", b);
	}
	if (gLfV[m][1]) {
		snprintf(b, sizeof(b), na(l->fan_rpm2) ? DASH : l->fan_rpm2 ? "%d rpm" : "Stopped", l->fan_rpm2);
		setStr(gLfV[m][1], "setStringValue:", b);
	}
	if (gLfV[m][2]) {
		snprintf(b, sizeof(b), na(l->curve_temp) ? DASH : "%d \xC2\xB0""C", l->curve_temp);
		setStr(gLfV[m][2], "setStringValue:", b);
	}
	if (gLfV[m][3]) {
		static const char *const ps[6] = {DASH, "Laptop", "Flat", "Tablet", "Stand", "Tent"};
		setStr(gLfV[m][3], "setStringValue:", l->posture >= 1 && l->posture <= 5 ? ps[l->posture] : DASH);
	}
	if (gLfNote[m])
		setStr(gLfNote[m], "setStringValue:", l->safe ? "Fan settings can\xE2\x80\x99t be changed right now (safe mode)." :
			l->lap_mode ? "Performance reduced: the laptop is on a lap (lap mode)." :
			l->skin ? "Performance reduced: skin temperature protection is on." :
			l->curve_ok ? "The laptop runs the fan itself unless your curve is on." : "The laptop runs the fan itself.");
}
static void tabLapFan(id v) {
	int m = (int)(gU - gUIs);
	MonLaptop l;
	lsmcRead(&l);
	lfLoad(&l);
	for (int i = 0; i < LF_PTS; i++)
		gLfT[m][i] = gLfL[m][i] = 0;
	gLfMode[m] = gLfKeep[m] = gLfAdd[m] = gLfDel[m] = gLfNote[m] = gLfAp[m] = 0;
	for (int i = 0; i < 4; i++)
		gLfV[m][i] = 0;
	CGFloat y, yr;
	int col = COL_L;
	if (lfHasFan(&l)) {
		y = section(v, COL_L, 6, "Fan Control", PI_GAUGE);
		if (!l.safe && (l.curve_ok || l.max_ok)) {
			const char *md[3] = {"Automatic", "My Curve", "Full Speed"};
			int n = l.max_ok ? 3 : 2;
			if (!l.curve_ok)                              /* fan-max alone: Automatic or Full Speed */
				md[1] = "Full Speed", n = 2;
			gLfMode[m] = keep(popupRow(v, COL_L, y, "Fan", md, n, "lfMode:", l.curve_ok ? 0 : 1));
			setStr(gLfMode[m], "setToolTip:", l.max_ok ? "Automatic lets the laptop decide. Full Speed cools most and is loud." :
				"Automatic lets the laptop decide. My Curve uses your own fan curve.");
			y += 30;
		}
		if (!l.safe && l.curve_ok) {
			/* r1 (the owner, 23 Dec 2026): the curve editor is Debug. My Curve in the pop-up above works in every view: it
			   sends the curve as lfLoad read it. The Restore switch then sits right under the pop-up. */
			if (DBG) {
				label(v, R(COL_L - 2, y + 2, COL_W, 16), "From this temperature, run the fan at:", 11.0, 0, uiSecondaryColor(), 0);
				y += 20;
				gLfY0[m] = y;
				for (int i = 0; i < LF_PTS; i++, y += 24) {
					gLfT[m][i] = keep(popup(v, R(COL_L - 4, y, 100, 22), (const char **)kLfTempS, 14, "lfPt:", i));
					gLfL[m][i] = keep(popup(v, R(COL_L + 100, y, COL_W - 98, 22), (const char **)kLfLvl, 8, "lfPt:", 100 + i));
					setStr(gLfT[m][i], "setToolTip:", "The temperature from which this row\xE2\x80\x99s fan level applies.");
					setStr(gLfL[m][i], "setToolTip:", "How fast the fan runs from this row\xE2\x80\x99s temperature up.");
				}
				gLfAdd[m] = keep(button(v, R(COL_L - 6, y + 2, 110, 28), "Add Point", "lfAdd:", 0));
				setStr(gLfAdd[m], "setToolTip:", "Adds a row 5 \xC2\xB0" "C above the last one.");
				gLfDel[m] = keep(button(v, R(COL_L + 100, y + 2, 126, 28), "Remove Point", "lfDel:", 0));
				setStr(gLfDel[m], "setToolTip:", "Removes the last row.");
				gLfAp[m] = keep(button(v, R(COL_L + 222, y + 2, COL_W - 216, 28), "Apply", "lfApply:", 0));
				setStr(gLfAp[m], "setToolTip:", "Starts using this curve now. Each row must be hotter than the one above.");
				y += 34;
			} else
				gLfY0[m] = y;
			gLfKeep[m] = keep(check(v, R(COL_L - 2, y + 3, COL_W, 18), "Restore my fan mode at start-up", "lfKeep:", 0));
			setStr(gLfKeep[m], "setToolTip:", "Sets this fan mode again after each start. Needs the menu bar app running.");
			y += 24;
			lfSync(m);
		}
		endCard(v, y + 4);
		yr = section(v, COL_R, 6, "Fans", MON_ICON_FAN);
		yr = rowAt(v, COL_R, yr, l.fan_n == 2 ? "Fan 1" : "Fan", &gLfV[m][0], 104);
		setStr(gLfV[m][0], "setToolTip:", l.fan_n == 2 ? "How fast the first fan is turning now." : "How fast the fan is turning now.");
		if (l.fan_n == 2) {
			yr = rowAt(v, COL_R, yr, "Fan 2", &gLfV[m][1], 104);
			setStr(gLfV[m][1], "setToolTip:", "How fast the second fan is turning now.");
		}
		if (l.curve_ok) {
			yr = rowAt(v, COL_R, yr, "Temperature", &gLfV[m][2], 104);
			setStr(gLfV[m][2], "setToolTip:", "The temperature the fan curve goes by.");
		}
		gLfNote[m] = keep(wrapped(v, R(COL_R - 2, yr + 4, COL_W + 4, 30), ""));
		yr += 28;
		if (DBG) {                                     /* r1: where the curve is kept is for Debug; the Restore switch's tooltip says the rest */
			wrapped(v, R(COL_R - 2, yr + 4, COL_W + 4, 44), "The curve lives in the firmware until the next restart. With \xE2\x80\x9CRestore my fan mode at start-up\xE2\x80\x9D on, the menu bar app sends it again.");
			yr += 48;
		}
		endCard(v, yr);
		yr += 10;
		col = COL_R;
	} else
		yr = 6;
	if (lfHasPosture(&l)) {
		y = section(v, col, yr, "Posture", PI_LAPTOP);
		y = rowAt(v, col, y, "Now", &gLfV[m][3], 104);
		setStr(gLfV[m][3], "setToolTip:", "How the laptop is folded right now.");
		if (l.tab_ok && strcmp(l.kind, "HP") && !l.safe) {   /* the HP page has its own */
			gU->lapTab = check(v, R(col - 2, y + 4, COL_W, 22), "Turn off the keyboard and trackpad in tablet mode", "hxTab:", 0);
			setStr(gU->lapTab, "setToolTip:", "Stops stray key presses and touches while the screen is folded back.");
			y += 30;
		}
		wrapped(v, R(col - 2, y + 4, COL_W + 4, 30), "Laptop, flat, tablet, stand or tent, as the hinge reports it.");
		y += 34;
		endCard(v, y);
	}
	lfRefresh(&l);
}
/* ---- actions */
static void lfPt(id self, SEL _cmd, id sender) {
	if (!responds(sender, "indexOfSelectedItem"))
		return;
	int tag = (int)mGetLong(sender, "tag"), k = (int)mGetLong(sender, "indexOfSelectedItem"), i = tag % 100;
	if (i < 0 || i >= gLfN || k < 0)
		return;
	if (tag >= 100)
		gLfCur[2 * i + 1] = k >= 7 ? 0x40 : (unsigned char)(k + 1);
	else if (k < 14)
		gLfCur[2 * i] = (unsigned char)kLfTemp[k];
}
static void lfAdd(id self, SEL _cmd, id sender) {
	if (gLfN >= LF_PTS)
		return;
	int t = gLfN ? gLfCur[2 * gLfN - 2] + 5 : 45, lv = gLfN ? gLfCur[2 * gLfN - 1] : 1;
	gLfCur[2 * gLfN] = (unsigned char)(t > 84 ? 84 : t);
	gLfCur[2 * gLfN + 1] = (unsigned char)(lv >= 0x40 ? 0x40 : lv < 7 ? lv + 1 : 7);
	gLfN++;
	lfSync((int)(gU - gUIs));
}
static void lfDel(id self, SEL _cmd, id sender) {
	if (gLfN > 1)
		gLfN--;
	lfSync((int)(gU - gUIs));
}
static int lfSend(char *why, size_t wn) {          /* the curve, then on; read back (the driver confirms each write) */
	for (int i = 1; i < gLfN; i++)
		if (gLfCur[2 * i] <= gLfCur[2 * i - 2]) {
			snprintf(why, wn, "Each point needs a higher temperature than the one above it.");
			return 1;
		}
	int kr = mon_lsmc_set_curve(gLfCur, gLfN);
	if (kr == 0)
		kr = mon_lsmc_set_bool("fan-curve-on", 1);
	MonLaptop c;
	mon_lsmc_read(&c);
	if (kr == 0 && (c.curve_on != 1 || c.curve_n != gLfN || !lfSame(c.curve, gLfCur, 2 * gLfN)))
		kr = -2;                                   /* the firmware kept something else: show it, keep nothing */
	return kr;
}
static void lfSaved(int mode) {
	char s[96];
	lfFmt(gLfCur, gLfN, s, sizeof(s));
	mon_pref_set_str("FanCurve", s);
	mon_pref_set_int("FanModeSaved", mode);
}
static void lfApply(id self, SEL _cmd, id sender) {
	char why[120] = "", t[120];
	if (gPreview) {
		note("Fan curve: a preview changes nothing.");
		return;
	}
	int kr = lfSend(why, sizeof(why));
	if (why[0]) {
		note(why);
		return;
	}
	if (kr == 0)
		lfSaved(1);
	snprintf(t, sizeof(t), "Fan curve on, %d point%s.", gLfN, gLfN == 1 ? "" : "s");
	resultAct(kr, t, "The fan curve");
	refresh(self, 0, 0);
}
static void lfMode(id self, SEL _cmd, id sender) {
	if (!responds(sender, "indexOfSelectedItem") || gPreview)
		return;
	MonLaptop l;
	mon_lsmc_read(&l);
	int k = (int)mGetLong(sender, "indexOfSelectedItem"), kr = 0;
	char why[120] = "";
	int full = l.curve_ok ? k == 2 : k == 1, curve = l.curve_ok && k == 1;
	if (l.max_ok && !full && l.fan_max == 1)
		kr = mon_lsmc_set_bool("fan-max", 0);
	if (kr == 0 && full)
		kr = mon_lsmc_set_bool("fan-max", 1);
	else if (kr == 0 && curve)
		kr = lfSend(why, sizeof(why));
	else if (kr == 0 && l.curve_on == 1)
		kr = mon_lsmc_set_bool("fan-curve-on", 0);   /* back to the firmware's own */
	if (why[0]) {
		note(why);
		refresh(self, 0, 0);
		return;
	}
	if (kr == 0)
		lfSaved(full ? 2 : curve ? 1 : 0);
	resultAct(kr, full ? "Fan: full speed." : curve ? "Fan: your curve." : "Fan: automatic (the firmware\xE2\x80\x99s own).", "The fan mode");
	refresh(self, 0, 0);
}
static void lfKeep(id self, SEL _cmd, id sender) {
	if (!responds(sender, "state"))
		return;
	mon_pref_set_int("FanModeRestore", mGetLong(sender, "state") ? 1 : 0);
	note(mGetLong(sender, "state") ? "The menu bar app sets your fan mode again at start-up." :
		"At start-up the fan is the firmware\xE2\x80\x99s again.");
}
