/* mon_wfh.inc (wfh7): Wowfunhappy patches: once every 14 days (on request; the first time two minutes after the app starts), wfh-check.sh looks on a
   worker thread (it only reads) and leaves its answer in WFH_TXT for the pane; news gets one notice. 10.6 to 10.9 only,
   and only where the Extras are installed. No timer of its own: refresh() asks. */
static double gWfhNext;
static int gWfhBusy;
static void wfhBg(id self, SEL _c, id arg) {
	id pool = m0(m0(C("NSAutoreleasePool"), "alloc"), "init");
	FILE *f = popen("cd '" WFH_DIR "' && f=\"$HOME/" WFH_TXT "\" && /bin/bash ./wfh-check.sh > \"$f.part\" 2>/dev/null && /bin/mv -f \"$f.part\" \"$f\"", "r");
	if (f)
		pclose(f);
	((void (*)(id, SEL, SEL, id, BOOL))objc_msgSend)(self, S("performSelectorOnMainThread:withObject:waitUntilDone:"),
		S("wfhBgDone:"), (id)0, 0);
	m0(pool, "release");
}
static void wfhBgDone(id self, SEL _c, id arg) {      /* main thread */
	WfhSum s;
	char t[300], was[300];
	gWfhBusy = 0;
	if (!wfhRead(&s))
		return;
	wfhText(&s, 1, t, sizeof(t));
	mon_pref_get_str("WfhTold", was, sizeof(was));
	if (!strcmp(t, was))                           /* the same news is told once */
		return;
	mon_pref_set_str("WfhTold", t);
	if (!t[0])
		return;
	if (!s.upd && s.again)                         /* only a restart is missing: the text says so */
		snprintf(was, sizeof(was), "%s", t);
	else
		snprintf(was, sizeof(was), "%s Open %s in System Preferences > %s > System.", t,
			s.upd ? "Extra Apps & Tools" : "Software Update", mon_tier_name(gTier));
	mon_notice("Extra patches", "Extra patches", was);
}
static void wfhTick(void) {
	extern long time(long *t);
	double now = CFAbsoluteTimeGetCurrent();
	int d = darwinMajor();
	if (d < 10 || d > 13 || gWfhBusy || gFusBg || !gTarget)
		return;
	if (!gWfhNext)
		gWfhNext = now + 120.0;
	if (now < gWfhNext)
		return;
	gWfhNext = now + 21600.0;                      /* four times a day: only the date is looked at */
	int day = (int)(time(0) / 86400), was = mon_pref_get_int("WfhDay", 0, 1000000, 0);
	if (day >= was && day - was < 14)
		return;
	if (access(WFH_DIR "/wfh-check.sh", 0) != 0)
		return;
	mon_pref_set_int("WfhDay", day);
	gWfhBusy = 1;
	((void (*)(id, SEL, SEL, id, id))objc_msgSend)(C("NSThread"), S("detachNewThreadSelector:toTarget:withObject:"),
		S("wfhBg:"), gTarget, (id)0);
}
