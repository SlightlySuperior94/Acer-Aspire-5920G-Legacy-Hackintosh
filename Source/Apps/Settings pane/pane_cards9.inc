/* c9 (on request, "even if it swaps drivers it should be doable"): every choice of this laptop's devices.txt (installed
   with the EFI files) is a pop-up, or a switch when it is off / on. A pick goes straight into the startup disk's config
   through vtdSwitch (devopt.awk, as root); a card whose drivers are not on that EFI opens Install Acer EFI as before. */
#define CD_SLOTS 14
#define CD_OPTS 26
typedef struct { char o[24], label[110], sup[300]; int none; } CdOpt;   /* sup: what works on this macOS; none: nothing does */
typedef struct { char slot[16], title[40]; int n, now; CdOpt o[CD_OPTS]; } CdSlot;
static CdSlot gCd[CD_SLOTS];
static int gCdIn, gCdN, gCdNew;                             /* gCdNew: something waits for a restart */
static id gCdCtl[3][CD_SLOTS], gCdRb[3];
static int cdTog(const CdSlot *s) { return s->n == 2 && !strcmp(s->o[0].o, "off") && !strcmp(s->o[1].o, "on"); }
static long cdBoot(void) {                           /* when this start began: a pick made since is newer than NVRAM's list */
	struct { long s, u; } t = {0, 0};
	size_t n = sizeof(t);
	return sysctlbyname("kern.boottime", &t, &n, 0, 0) == 0 ? t.s : 0;
}
static void cdNow(const char *list) {                /* "slot=opt slot=opt" */
	for (int i = 0; i < gCdN; i++) {
		size_t k = strlen(gCd[i].slot);
		for (const char *p = list; (p = strstr(p, gCd[i].slot)) != 0; p += k)
			if ((p == list || p[-1] == ' ') && p[k] == '=')
				for (int j = 0; j < gCd[i].n; j++) {
					size_t e = strlen(gCd[i].o[j].o);
					if (!strncmp(p + k + 1, gCd[i].o[j].o, e) && (!p[k + 1 + e] || p[k + 1 + e] == ' '))
						gCd[i].now = j;
				}
	}
}
static void cdCurl(char *t, size_t n) {              /* the files have plain apostrophes */
	for (char *p = t; (p = strchr(p, '\'')) != 0 && strlen(t) + 3 <= n; p += 3) {
		char rest[300];
		snprintf(rest, sizeof(rest), "%s", p + 1);
		snprintf(p, n - (size_t)(p - t), "\xE2\x80\x99%s", rest);
	}
}
static void cdSup(CdOpt *o, const char *s) {         /* "8-15:native:words;16-25:ours:words": the part for this macOS */
	int d = liveDarwin(), a, b;
	while (s && *s) {
		if (sscanf(s, "%d-%d:", &a, &b) == 2 && d >= a && d <= b) {
			const char *k = strchr(s, ':') + 1, *w = strchr(k, ':');
			o->none = !strncmp(k, "none:", 5);
			if (w) sscanf(w + 1, "%299[^;\n]", o->sup), cdCurl(o->sup, sizeof(o->sup));
			return;
		}
		if ((s = strchr(s, ';'))) s++;
	}
}
static void cdList(const char *file) {
	static char line[4096];
	FILE *f = fopen(file, "r");
	while (f && fgets(line, sizeof(line), f)) {
		char *c[8] = {line};
		int n = 1;
		for (char *p = line; *p && n < 8; p++)
			if (*p == '\t') *p = 0, c[n++] = p + 1;
		if (n < 8 || strcmp(c[0], gSys.lap) || !strcmp(c[1], "vtd"))   /* VT-d has its own card */
			continue;
		CdSlot *s = gCd;
		while (s < gCd + gCdN && strcmp(s->slot, c[1])) s++;
		if (s == gCd + CD_SLOTS || s->n == CD_OPTS || strlen(c[1]) >= sizeof(s->slot) || strlen(c[3]) >= sizeof(s->o[0].o))
			continue;
		if (s == gCd + gCdN) {
			gCdN++;
			snprintf(s->slot, sizeof(s->slot), "%s", c[1]);
			snprintf(s->title, sizeof(s->title), "%s", c[2]);
			s->now = -1;
		}
		CdOpt *o = &s->o[s->n++];
		snprintf(o->o, sizeof(o->o), "%s", c[3]);
		snprintf(o->label, sizeof(o->label), "%s", c[4]);
		cdCurl(o->label, sizeof(o->label));
		cdSup(o, c[7]);
	}
	if (f) fclose(f);
}
static int cdRead(void) {                            /* once; 0 = no direct change here: the old page */
	char d[600] = "", p[700] = "";
	if (!gVtdRead)
		vtdRead();                                   /* finds devopt.awk */
	if (gCdIn)
		return gCdN;
	if (gPreview || gSys.tier == MON_TIER_VINTAGE || xpsHere() || !gSys.lap[0] || !gVtdAwk[0])
		return 0;
	mon_nvram_str("acer5920g-devices", d, sizeof(d));
	if (!d[0])
		return 0;
	gCdIn = 1;
	cdList(VTD_DIR "LAPTOPS/devices.txt");
	if (!gCdN)
		cdList(VTD_DIR "MORE-LAPTOPS/devices.txt");
	cdNow(d);
	if (mon_pref_get_str("CardPicks", p, sizeof(p)) == 0) {
		long t = atoi(p) - cdBoot();
		if (t > -120 && t < 120 && strchr(p, ' ')) {
			cdNow(strchr(p, ' ') + 1);
			gCdNew = 1;
		}
	}
	int n = 0;
	for (int i = 0; i < gCdN; i++) {                 /* only choices this EFI knows and that change something */
		int act = 0;
		for (int j = 0; j < gCd[i].n; j++)
			act |= !strstr(gCd[i].o[j].sup, "nothing to change");
		if (gCd[i].now >= 0 && gCd[i].n > 1 && act)
			gCd[n++] = gCd[i];
	}
	return gCdN = n;
}
static int cdSafe(const char *p) {                   /* a list for the root command: "wifi=bcm4311 bt=auto" */
	for (; *p; p++)
		if (!strchr("abcdefghijklmnopqrstuvwxyz0123456789=.- ", *p))
			return 0;
	return 1;
}
static void cdLists(char *nv, size_t nn, char *old, size_t on) {
	char *p, l[700] = "";
	mon_nvram_str("acer5920g-devices", nv, nn);
	if (mon_pref_get_str("CardPicks", l, sizeof(l)) == 0 && (p = strchr(l, ' ')) != 0)
		snprintf(old, on, "%s", p + 1);
	if (!cdSafe(nv)) nv[0] = 0;
	if (!cdSafe(old)) old[0] = 0;
}
static void cdSave(const char *list) {               /* " wifi=bcm4311 bt=auto": the whole list, as the EFI has it now */
	char t[700], *e;
	while (*list == ' ') list++;
	snprintf(t, sizeof(t), "%ld %.600s", cdBoot(), list);
	if ((e = strchr(t, '\r')) != 0 || (e = strchr(t, '\n')) != 0) *e = 0;   /* osascript turns \n into \r */
	mon_pref_set_str("CardPicks", t);
	cdNow(t);
	gCdNew = 1;
}
/* r1 (the owner, 23 Dec 2026): outside Debug the tooltips are one plain sentence; Debug keeps the data file's words. */
static const char *cdTip(const CdSlot *s, int dbg) {
	if (cdTog(s)) {
		if (!s->o[1].sup[0])                         /* the file has no words for this release: the choice is not for it */
			return "Not for this version of Mac OS X.";
		if (dbg)
			return s->o[1].sup;
		if (!strcmp(s->slot, "airpods"))
			return "For AirPods that connect but stay silent. Works after a restart.";
		if (!strcmp(s->slot, "featureunlock"))
			return "Lets Night Shift work on this laptop. Works after a restart.";
		return "Works after a restart.";
	}
	const CdOpt *o = &s->o[s->now >= 0 && s->now < s->n ? s->now : 0];
	if (dbg)
		return o->sup[0] ? o->sup : o->label;
	if (o->none)
		return "This card has no driver for this system.";
	if (!strcmp(s->slot, "smcfan"))
		return "How the fan is set. Fast (Standard) is the normal choice.";
	return "The card fitted in this laptop. After swapping it, pick the new one here.";
}
static void cdSync(void) {
	for (int m = 0; m < 3; m++) {
		for (int i = 0; i < gCdN; i++) {
			id c = gCdCtl[m][i];
			CdSlot *s = &gCd[i];
			if (!c)
				continue;
			if (cdTog(s))
				mLong(c, "setState:", s->now);       /* sel-ok: check()'s NSSwitch (10.15) or check box (10.0) */
			else {
				mLong(c, "selectItemAtIndex:", s->now);   /* sel-ok: a pop-up here */
				setStr(c, "setToolTip:", cdTip(s, m == 2));
			}
		}
		hide(gCdRb[m], !gCdNew);
	}
}
static void cdPick(id self, SEL _cmd, id sender) {
	int i = (int)mGetLong(sender, "tag");
	if (i < 0 || i >= gCdN)
		return;
	CdSlot *s = &gCd[i];
	int k = (int)mGetLong(sender, cdTog(s) ? "state" : "indexOfSelectedItem");   /* sel-ok: check()'s switch, or the pop-up */
	char pick[48], m[700];
	if (k < 0 || k >= s->n || (k == s->now && !gCdNew))   /* after a pick the EFI may have been installed again: write it anyway */
		return;
	snprintf(pick, sizeof(pick), "%s=%s", s->slot, s->o[k].o);
	int r = vtdSwitch(pick, s->title, m, sizeof(m));
	if (r == 0) {
		s->now = k;                                  /* the other choices: cdSave has read them from the EFI */
		snprintf(m, sizeof(m), "%s: %s is set in the startup disk\xE2\x80\x99s EFI and works after a restart.%s%s", s->title, s->o[k].label, s->o[k].none ? " On this macOS: " : "",
			s->o[k].none ? s->o[k].sup : "");
	} else if (r == 6) {
		long g = -1;                                 /* a pick with no slot there opens it without one */
		for (int j = 0; j < 8; j++)
			if (!strcmp(kCdSlot[j][0], s->slot)) g = j;
		int maj = 0, min = 0;
		cdSlotPref(g);
		osVer(&maj, &min);
		snprintf(m, sizeof(m), openWindowApp(appPath(EFI_APP, "Install Acer EFI.app"), "InstallAcerEFI", maj, min) ? "The EFI on the startup disk doesn\xE2\x80\x99t have the drivers for this. Install Acer EFI opened: pick it there, then Install." :
			"The EFI on the startup disk doesn\xE2\x80\x99t have the drivers for this. Pick it in Install Acer EFI.");
	}
	cdSync();
	done(m);
}
static int cdGpu(void) {                             /* this laptop's graphics card can be swapped: Install Acer EFI has the list */
	char line[600];
	size_t k = strlen(gSys.lap);
	int r = 0;
	FILE *f = fopen(VTD_DIR "LAPTOPS/gpu-cards/fit.txt", "r");
	while (f && !r && fgets(line, sizeof(line), f))
		r = !strncmp(line, gSys.lap, k) && line[k] == '|';
	if (f) fclose(f);
	return r;
}
static void tabCards(id v) {
	int m = (int)(gU - gUIs);
	if (m < 0 || m > 2 || !cdRead()) {
		tabCardsOld(v);
		return;
	}
	CGFloat y = section(v, COL_L, 6, "Cards", MON_ICON_PLUG);
	for (int pass = 0; pass < 2; pass++) {           /* the cards, then the switches */
		for (int i = 0; i < gCdN; i++) {
			CdSlot *s = &gCd[i];
			if (cdTog(s) != pass)
				continue;
			/* r1: Fan Writes is a fallback for testing the fan driver: Debug. Hiding is not switching off: the row
			   stays in every view while the old way is the one chosen, and leaving it out writes nothing. */
			if (!DBG && !strcmp(s->slot, "smcfan") && s->now >= 0 && !strcmp(s->o[s->now].o, "auto")) {
				gCdCtl[m][i] = 0;
				continue;
			}
			if (pass) {
				gCdCtl[m][i] = check(v, R(COL_R - 2, y + 2, COL_W, 18), s->title, "cdPick:", i);
				setStr(gCdCtl[m][i], "setToolTip:", cdTip(s, DBG));
				y += 24;
				continue;
			}
			label(v, R(COL_L - 2, y, COL_W, 17), s->title, 12.0, 0, uiTextColor(), 0);
			id p = popup(v, R(COL_L - 4, y + 17, COL_W + 8, 24), 0, 0, "cdPick:", i);
			for (int j = 0; j < s->n; j++)
				setStr(p, "addItemWithTitle:", s->o[j].label);
			gCdCtl[m][i] = p;
			y += 48;
		}
		endCard(v, y + 2);
		if (!pass)
			y = section(v, COL_R, 6, "Options", PI_WRENCH);
	}
	id w = wrapped(v, R(COL_R, y + 6, COL_W, 90), "Swapped a card? Pick the new one here. It works after a restart.");
	y += 6 + wrapFit(w) + 6;
	gCdRb[m] = keep(button(v, R(COL_R - 4, y, 96, 24), "Restart", "vtdRst:", 0));
	setStr(gCdRb[m], "setToolTip:", "Restarts this laptop, so the change takes effect.");
	if (cdGpu())
		setStr(button(v, R(COL_R + 100, y, COL_W - 98, 24), "Graphics Card\xE2\x80\xA6", "cdChange:", 6), "setToolTip:",
			"Opens Install Acer EFI at the graphics card pop-up.");
	cdSync();
}
