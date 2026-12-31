/* pane_wfh.inc (wfh7): the Extra patches row of System > Tools: what the menu bar app's fortnightly check found (WFH_TXT; the
   pane runs nothing), and the one button that helps: Extra Apps & Tools, or the updater when Apple's update comes first */
static id gWfhV[3];
static WfhSum gWfhS;
static int wfhHere(void) {                         /* made on this system (another OS X since: it doesn't count) */
	int maj = 0, min = 0;
	char o[16];
	osVer(&maj, &min);
	snprintf(o, sizeof(o), "%d.%d", maj, min);
	size_t n = strlen(o);
	return maj == 10 && min >= 6 && min <= 9 && wfhRead(&gWfhS) && !strncmp(gWfhS.os, o, n) && (!gWfhS.os[n] || gWfhS.os[n] == '.');
}
static void wfhShow(void) {
	char t[300], full[420];
	int have = 0;
	for (int m = 0; m < 3; m++)
		have |= gWfhV[m] != 0;
	if (!have)
		return;
	if (!wfhHere())
		memset(&gWfhS, 0, sizeof(gWfhS));
	if (!gWfhS.v)
		snprintf(t, sizeof(t), "Not checked yet");
	else if (gWfhS.upd)
		snprintf(t, sizeof(t), "%d update%s", gWfhS.upd, gWfhS.upd == 1 ? "" : "s");
	else if (gWfhS.wait)
		snprintf(t, sizeof(t), "%d waiting", gWfhS.wait);
	else
		snprintf(t, sizeof(t), "Up to date");
	wfhText(&gWfhS, 0, full, sizeof(full));
	if (!full[0])
		snprintf(full, sizeof(full), "%s", !gWfhS.v ? "Not checked yet: Open\xE2\x80\xA6 checks now. The menu bar app looks every two weeks." :
			gWfhS.miss ? "What is installed is up to date. Extra Apps & Tools has more." : "Everything is up to date.");
	for (int m = 0; m < 3; m++)
		if (gWfhV[m]) {
			setStr(gWfhV[m], "setStringValue:", t);
			setStr(gWfhV[m], "setToolTip:", full);
		}
}
static void wfhOpen(id self, SEL _cmd, id sender) {
	wfhShow();
	if (!gWfhS.upd && gWfhS.wait && !gWfhS.again)
		swUpdateTerm();                            /* Apple's update first; the updater adds what waited after it */
	else
		xApps(self, _cmd, sender);
}
static CGFloat wfhRow(id v, CGFloat x, CGFloat y) {
	int maj = 0, min = 0;
	osVer(&maj, &min);
	if (gPreview || maj != 10 || min < 6 || min > 9 || access(WFH_DIR "/wfh-check.sh", 0) != 0)
		return y;
	label(v, R(x - 2, y + 4, 100, 17), "Extra patches", 12.0, 0, uiSecondaryColor(), 0);
	gWfhV[gU - gUIs] = keep(label(v, R(x + 98, y + 4, COL_W - 98 - 72, 17), "", 12.0, 0, uiTextColor(), 1));
	id b = button(v, R(x + COL_W + (flatBtns() ? 0 : 4) - 68, y, 68, 24), "Open\xE2\x80\xA6", "wfhOpen:", 0);
	setStr(b, "setToolTip:", "Opens Extra Apps & Tools, or the updater when an Apple update must go in first.");
	wfhShow();
	return y + 27;
}
