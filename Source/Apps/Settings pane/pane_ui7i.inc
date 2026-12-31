/* pane_ui7i.inc (ui7i, 16 Dec 2026): ../common/ui_anim.h in the pane. #included just before buildMode().
   - Owner rule (16 Dec): a control that cannot be used here (its hardware, feature or OS is missing, or it is off for
     now) is hidden, its label with it, and the rows of its card close up; "Show unavailable options" (bottom right,
     saved as PaneShowUnavailable) shows them again, dimmed, with the reason as the help tag. Debug view keeps every
     reading row.
   - Rows of a reading with nothing to show (no temperature, a battery that reports only a percentage, no throttling)
     are hidden the same way outside Debug view.
   - Stacked switch / check box rows get the running OS's pitch (check boxes 24, switches 28, 30 on 26+) where the tab has room.
   - Hiding is at once, showing fades in, the rows slide (NSAnimationContext 10.5+, NSViewAnimation 10.4); nothing
     moves with Reduce motion on. Tabs and sheets switch as the OS does. Work is done on the pane's 2 s refresh (no
     timer of its own, nothing while the pane is hidden). */
static int ui7iIsCard(id v) { id c = m0(v, "class"); return c == C("Acer5920GCard") || c == C("Acer5920GCardHi"); }
#define UI7I_CV 24
static id gUi7iCv[3][UI7I_CV];
static int gUi7iCvN[3], gUi7iFirst[3] = {1, 1, 1};
static int gUi7iDirty;
static id gUi7iAllSw, gUi7iStart;
static void ui7iAddCv(int m, id cv) {
	if (m >= 0 && m < 3 && gUi7iCvN[m] < UI7I_CV)
		gUi7iCv[m][gUi7iCvN[m]++] = cv;
	gUi7iDirty = 1;
}
static void ui7iTrack(id ctl, id lbl) {
	if (!ctl || !gUi7iOn)
		return;
	uiAvailTrack(ctl, lbl, "Can\xE2\x80\x99t be used here, or not right now.");
}
static void ui7iRowLbl(id ctl, id lbl) {
	if (gUi7iOn && uiAvailIsTracked(ctl))
		uiAvailTrack(ctl, lbl, 0);
}
static BOOL ui7iBool(id o, const char *s, BOOL b) {
	int i;
	if (s[0] != 's' || (i = ui_avFind(o)) < 0)
		return b;
	if (!strcmp(s, "setHidden:")) {
		ui_av[i].code = b != 0;
		return (BOOL)(b || (!ui_av[i].usable && !uiAvailShowAll()));
	}
	if (!strcmp(s, "setEnabled:") && ui_av[i].usable != (b != 0)) {
		ui_av[i].usable = b != 0;
		gUi7iDirty = 1;
	}
	return b;
}
/* a reading row with no reading (outside Debug view): hidden like an unavailable control */
static void ui7iValRow(int v, const char *b) {
	static const int kHide[] = {V_TURBO, V_MULT, V_VOLT, V_THROT, V_PLIMIT, V_CPUT, V_GPUT, V_GPUCLK, V_T_CORES, V_T_PROX,
		V_T_GPU, V_T_MISC, V_BATHEALTH, V_BATCAP, V_BATPOW, V_BATTEMP, V_BATPACK, V_SWAP, V_MEMCOMP, V_FANEC, V_FANWIN, V_WAKES, V_BATSTATE, V_PSRC};
	int k, mi = (int)(gU - gUIs);
	for (k = 0; k < (int)(sizeof(kHide) / sizeof(kHide[0])); k++)
		if (kHide[k] == v)
			break;
	if (k == (int)(sizeof(kHide) / sizeof(kHide[0])) || DBG || !gValue[v])
		return;
	int has = b[0] && strcmp(b, DASH) != 0;
	int i = ui_avFind(gValue[v]);
	if (i < 0) {
		if (has)
			return;
		uiAvailTrack(gValue[v], gNameL[mi][v], "Nothing to read here.");
		i = ui_avFind(gValue[v]);
		if (i < 0)
			return;
		ui_av[i].usable = 1;
	}
	if (ui_av[i].usable != has) {
		ui_av[i].usable = has;
		gUi7iDirty = 1;
	}
}
static void ui7iReflowMode(int m, int anim) {
	if (m == 1) {
		if (gCont[1]) uiReflow(gCont[1], ui7iIsCard, anim);
		return;
	}
	for (int k = 0; k < gUi7iCvN[m]; k++)
		uiReflow(gUi7iCv[m][k], ui7iIsCard, anim);
}
static void ui7iRefreshEnd(void) {
	int m = gMode;
	if (!gUi7iDirty || m < 0 || m > 2 || !gCont[m])
		return;
	gUi7iDirty = 0;
	int anim = !gUi7iFirst[m] && paneSeen(), ch = 0;
	if (m == 1)
		ch = uiAvailApply(gCont[1], anim);
	else
		for (int k = 0; k < gUi7iCvN[m]; k++)
			ch |= uiAvailApply(gUi7iCv[m][k], anim);
	if (ch || gUi7iFirst[m])
		ui7iReflowMode(m, anim);
	gUi7iFirst[m] = 0;
}
static void ui7iSheet(id page) {                   /* the Menu Bar App sheet's pages: the same, on sheetSync */
	if (!page)
		return;
	if (uiAvailApply(page, 1))
		uiReflow(page, ui7iIsCard, 1);
}
static void ui7iTearDown(void) {                   /* pvTearDown: the views go, so do their entries */
	for (int m = 0; m < 3; m++) {
		for (int k = 0; k < gUi7iCvN[m]; k++) {
			id cv = gUi7iCv[m][k];
			uiAvailForget(cv);
			int j = 0;                             /* B4: the switch table forgets them too (it filled up after a */
			for (int i = 0; i < gPswN; i++) {      /* few previews, and later rows fell back to check boxes) */
				if (((BOOL (*)(id, SEL, id))objc_msgSend)(gPsw[i].sw, S("isDescendantOf:"), cv)) {
					CFRelease(gPsw[i].sw);
					CFRelease(gPsw[i].label);
					continue;
				}
				gPsw[j++] = gPsw[i];
			}
			gPswN = j;
		}
		if (gCont[m]) {
			uiAvailForget(gCont[m]);
			int j = 0;
			for (int i = 0; i < gPswN; i++) {
				if (((BOOL (*)(id, SEL, id))objc_msgSend)(gPsw[i].sw, S("isDescendantOf:"), gCont[m])) {
					CFRelease(gPsw[i].sw);
					CFRelease(gPsw[i].label);
					continue;
				}
				gPsw[j++] = gPsw[i];
			}
			gPswN = j;
		}
		gUi7iCvN[m] = 0;
		gUi7iFirst[m] = 1;
	}
	uiReflowForgetAll();                           /* frames of the old views (ui7k: released) */
	ui_rfTglN = 0;
	gUi7iDirty = 1;
}
static void ui7iAll(id self, SEL _cmd, id sender) {   /* "Show unavailable options" */
	int on = mGetLong(sender, "state") != 0;
	uiAvailSetShowAll(on);
	for (int i = 0; i < ui_avN; i++)
		ui_av[i].tip = 0;
	gUi7iDirty = 1;
	ui7iRefreshEnd();
	note(on ? "Options that cannot be used here are shown dimmed." : "Options that cannot be used here are hidden.");
}
static void ui7iFooter(id view) {                  /* bottom right, beside the status line */
	CGFloat w = 210, x = PANE_W - 16 - w;          /* r1: the right edge of the header's controls */
	gUi7iAllSw = check(view, R(x, PANE_H - 33, w, 18), "Show unavailable options", "ui7iAll:", 0);
	if (!pswUse()) {                               /* r1: a check box is only as wide as its title: to the right edge too */
		NSRect f = uiFrame(gUi7iAllSw);
		f.origin.x = x = PANE_W - 16 - f.size.width;
		mRect(gUi7iAllSw, "setFrame:", f);
	}
	uiAvailForget(gUi7iAllSw);
	mLong(gUi7iAllSw, "setState:", uiAvailShowAll());
	setStr(gUi7iAllSw, "setToolTip:", "Also shows the settings that can\xE2\x80\x99t be used here, dimmed.");
	if (gNote) {
		NSRect r = uiFrame(gNote);
		r.size.width = x - 12 - r.origin.x;
		mRect(gNote, "setFrame:", r);
	}
}
/* B7: the Menu Bar App sheet starts the app itself */
static void ui7iStartApp(id self, SEL _cmd, id sender) {
	int maj = 0, min = 0;
	osVer(&maj, &min);
	if (openWindowApp(appPath("/Applications/AspireSMC.app", "AspireSMC.app"), "Acer5920GMonitor", maj, min))
		note("The menu bar app is starting.");
	else
		note("The menu bar app could not be started: AspireSMC is not in Applications.");
}
