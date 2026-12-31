/* pane_lp.inc (lp7h, UI-CONTRACT-legacypatch.md v1, md5 2de990dd): the Patches tab. #included by Acer5920GPane.c just
   before buildMode(), so every pane helper (label, wrapped, button, check, rowAt, section, endCard, note, done, shQuote,
   shSource, optClick, openWindowApp, appPath, ieAskOther, swUpdateApp, openUrlStr) is already defined.
   - macOS 11 - 26: "Graphics Acceleration" (contract section 1): the machine, macOS + build, patched or not, one row
     per detected patch set (switch = include; native sets say "Works without patching"), the requirement lines from
     `validate` with Fix... for KDK / Metallib / SIP / AMFI / Secure Boot, Patch... / Revert... (confirm sheet, then a
     progress sheet fed by the engine's LP:installing= lines, then Restart), Downloads..., Extra Patches... (OCLP-Mod),
     Appearance... (non-Metal, section 3), Show Log, Option-click Patch / Revert = Preview commands (dry-run), and the
     legacypatchd options (AutoRepatch, RemoveUnusedKDKs, TeraScale2Accel).
   - 10.14 - 10.15: "Root patching on this macOS is a developer-only option." and an Option-click Unlock (--unofficial).
   - 10.9: Mavericks Forever (section 4): a card with the count and the Mavericks Forever... sheet from `mf list`.
   - elsewhere (10.4 - 10.8, 10.10 - 10.13, a preview, the Apple silicon pane): no tab. macOS 27 and a pane whose
     engine is missing or does not start: the reason in place of the controls.
   The engine (bin/legacypatch 0.3.0, md5 e56ac287, x86_64, 10.9+) and its data travel in the Intel pane's
   Resources/LegacyPatch.bundle (its own Info.plist: LSMinimumSystemVersion 10.9.0, so the symbol gate checks it at 10.9). Reads run as the user; root actions copy the engine into a root-only mktemp folder, check the
   three md5s pinned below and run it through "do shell script ... with administrator privileges" (shSource), on a
   thread; its output file is read by the pane's existing 2 s refresh (no new timer, nothing while the pane is hidden).
   Nothing patches before the user presses Patch and confirms. User-scope Mavericks Forever items and the appearance
   keys run as the logged-in user, never as root. No power assertions. */
#if !defined(__arm64__) && !defined(__aarch64__)
#define LP_MD5_ENGINE "8429e0cf1e10fa435ff15ec24e039c8e"     /* lp049: 0.4.9 sh starter */
#define LP_MD5_ENGINE64 "e5669457a43e792a17e0fdb56b6c2248"   /* lp049: 0.4.9 engine, legacypatch.x86_64 beside it */
#define LP_MD5_DATA "1bfb6a851dda981866691446d9e7abd9"
#define LP_MD5_MF "278a606d9c736592c14f8aa48f59b101"
#define LP_PREFS "/Library/Preferences/org.aspire5920g.legacypatch"
#define LP_LOG "/Library/Logs/LegacyPatch.log"
#define LP_MARKER "/System/Library/CoreServices/OpenCore-Legacy-Patcher.plist"
#define LP_NSET 6
#define LP_NCHK 9
#define LP_NMF 40
#define LP_NDL 8
enum { LPK_NONE, LPK_PATCH, LPK_REVERT, LPK_MF, LPK_PREF, LPK_DEL, LPK_NVWEB, LPK_FIX, LPK_KIT };   /* nvweb: the Web Driver switch (pane_nv.inc) */
static void nvRunLine(const char *l);
static void nvRunDone(int nopw);
static void fxLine(char *l);                     /* c19: System Fixes (pane_fix.inc), kind LPK_FIX */
static void fxRunDone(int good, int nopw);
static int fxCmd(char *c, size_t n);
static int fxBegan(int ok);
static void fxBack(void);
enum { LPS_CONFIRM, LPS_RUN, LPS_OK, LPS_FAIL };

static const char *const kLpChk[LP_NCHK][2] = {{"check_host_os", "macOS version"}, {"check_sip", "System Integrity Protection"},
	{"check_filevault", "FileVault"}, {"check_securebootmodel", "Apple Secure Boot"}, {"check_amfi", "App signing checks (AMFI)"},
	{"check_kdk", "Kernel Debug Kit"}, {"check_metallib", "Metal library"}, {"check_dirty_root", "System volume"},
	{"check_payloads", "Patch files"}};
static const char *const kLpMod[4][2] = {{"Mod.LegacyLaunchpad", "Legacy Launchpad"}, {"Mod.LegacyUSBHOST", "Legacy USB host patch"},
	{"Mod.KeyboardBacklight", "Keyboard backlight"}, {"Mod.CPUMissingAVX", "Processor without AVX"}};
static const char *const kLpLook[6][2] = {{"Moraea_DarkMenuBar", "Dark menu bar"}, {"Moraea_BlurBeta", "Blurred backgrounds (beta)"},
	{"Amy.MenuBar2Beta", "New menu bar (beta)"}, {"Moraea_RimBetaDisabled", "Turn off window rims (beta)"},
	{"Moraea_ColorWidgetDisabled", "Plain desktop widget colours"}, {"Moraea.EnableSpinHack", "Beach-ball fix"}};
static const char *const kLpPref[3][2] = {{"AutoRepatch", "Re-patch after macOS updates"},
	{"RemoveUnusedKDKs", "Remove unused Kernel Debug Kits"}, {"TeraScale2Accel", "TeraScale 2 acceleration"}};

static struct { char cls[40]; int native, kdk, metallib; } gLpSet[16];
static int gLpNSet, gLpSetOn[16], gLpEng, gLpPatched, gLpReady, gLpNone, gLpRootCfg, gLpAvx2 = 1, gLpUnlocked, gLpLoaded;
static int gLpChkHas[LP_NCHK], gLpChkOk[LP_NCHK], gLpAdd, gLpPref[3] = {2, 1, 1};   /* ui7l: [0] = AutoRepatch 0/1/2 */
static char gLpChkWhy[LP_NCHK][200], gLpModel[64], gLpOs[32], gLpBuild[32], gLpVer[24], gLpOclp[24], gLpBy[96], gLpWhen[64];
static char gLpRes[1024], gLpWhy[300];
static struct { char id[40], scope[8], state[260], label[200]; } gLpMf[LP_NMF];
static int gLpNMf;
static struct { char cls[40], why[200]; } gLpSkip[LP_NSET];   /* LP:skip=: sets that already work without root patches */
static int gLpNSkip;
static int lpSkipBlock(long k) {                 /* ui7m-b2 (engine 0.4.2): a set that would break the Wi-Fi in use */
	return k >= 0 && k < gLpNSkip && strstr(gLpSkip[k].why, "breaks with this patch") != 0;
}
static char gLpFrc[LP_NSET][40];                   /* skipped sets the user forced (Option-click): --add at the next Patch */
static int gLpNFrc;
static int gLpBusy, gLpBusyKind, gLpLines;
static char gLpKitErr[200], gLpKit[600];                          /* c24: the Kernel Debug Kit found or downloaded: Patch installs it first */
static int lpCan(void);
static void lpGoShow(void);
static void lpKitLine(const char *l);
static volatile int gLpBgBusy, gLpThen;           /* ui7m-c5: lpLoad runs on a worker thread; the page shows Reading… */

typedef struct {
	id item, gate, gateT, gateBtn, body, model, os, state, setSw[LP_NSET], setL[LP_NSET], skipB[LP_NSET], rootL, chk[LP_NCHK], fix[LP_NCHK];
	id patch, revert, look, extra, opt[3], eng, mfCount, mfBody, dl, log;
} LpUI;
static LpUI gLp[3];
static CGFloat gLpChkY;                            /* r1: the first Requirements line */
static int gLpFail;                                /* r1: the last run failed: Show Log shows in every view */

#ifndef LP_TMP
#define LP_TMP "/tmp"                         /* the click harness points it at its own folder */
#endif
static int lpDarwin(void) { return liveDarwin(); }
static void ui7kOpenPatches(void);                /* ui7k: in Acer5920GPane.c, after settingsOpen */
static int ui7kPatchesShown(void);
static int lpXps(void) {                           /* ui7m-c5 (XPS parity): the XPS 15 9550 (XPSSMC) needs no root patches */
	static int k = -1;
	if (k < 0) {
		io_object_t x = IOServiceGetMatchingService(0, (CFDictionaryRef)IOServiceMatching("XPSSMC"));
		k = x != 0;
		if (x)
			IOObjectRelease(x);
	}
	return k;
}
static int lpWanted(void) {
	static int all = -1;                           /* the sheet's pages are built once: keep the first answer */
	int d = lpDarwin();
	if (all < 0)
		all = !lpXps() || uiAvailShowAll();
	return !gPreview && (d == 13 || d >= 18) && all;
}
static void lpLabelSet(id o, const char *t) { if (o) setStr(o, "setStringValue:", t); }

/* ---- the engine, as the user ---- */
static int lpPaths(void) {
	char p[1000];
	id rp = gSelf ? m0(m0(gSelf, "bundle"), "resourcePath") : 0;
	gLpRes[0] = 0;
	if (!rp || !CFStringGetCString((CFStringRef)rp, p, sizeof(p), kCFStringEncodingUTF8))
		return 0;
	snprintf(gLpRes, sizeof(gLpRes), "%s/LegacyPatch.bundle/Contents", p);
	return 1;
}
static int lpIdOk(const char *s) {                 /* an item id from `mf list`: letters, digits, . and - only */
	if (!s || !s[0] || strlen(s) > 38)
		return 0;
	for (const char *p = s; *p; p++)
		if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') || *p == '.' || *p == '-'))
			return 0;
	return 1;
}
/* args: fixed words and checked ids only; output (LP: lines) into out. 1 when the engine answered */
static int lpRun(const char *args, char *out, size_t n) {
	char e[1100], d[1100], cmd[3000], l[600];
	char pe[1100], pd[1100];
	size_t o = 0;
	out[0] = 0;
	if (!gLpRes[0] && !lpPaths())
		return 0;
	snprintf(pe, sizeof(pe), "%s/MacOS/legacypatch", gLpRes);
	snprintf(pd, sizeof(pd), "%s/Resources/lpdata.txt", gLpRes);
	if (!shQuote(e, sizeof(e), pe) || !shQuote(d, sizeof(d), pd))
		return 0;
	snprintf(cmd, sizeof(cmd), "cd / && %s %s --data %s%s 2>&1", e, args, d, gLpUnlocked ? " --unofficial" : "");
	FILE *f = popen(cmd, "r");
	if (!f)
		return 0;
	while (fgets(l, sizeof(l), f))
		if (o + strlen(l) + 1 < n) {
			memcpy(out + o, l, strlen(l));
			o += strlen(l);
		}
	out[o] = 0;
	pclose(f);
	return strstr(out, "LP:") != 0;
}
static int lpVal(const char *out, const char *key, char *v, size_t n) {   /* the value of LP:key= (first line) */
	char k[64];
	snprintf(k, sizeof(k), "LP:%s=", key);
	for (const char *p = out; p && *p;) {
		if (!strncmp(p, k, strlen(k))) {
			const char *s = p + strlen(k), *e = strchr(s, '\n');
			size_t L = e ? (size_t)(e - s) : strlen(s);
			if (L >= n)
				L = n - 1;
			memcpy(v, s, L);
			v[L] = 0;
			return 1;
		}
		p = strchr(p, '\n');
		if (p)
			p++;
	}
	v[0] = 0;
	return 0;
}
static void lpThisFix(char *s, size_t n) {          /* "this Mac" in an engine label: the pane's own name for it */
	static const char ph[] = {'t', 'h', 'i', 's', ' ', 'M', 'a', 'c', 0};
	char *p = strstr(s, ph), b[300];
	if (!p)
		return;
	*p = 0;
	snprintf(b, sizeof(b), "%s%s%s", s, thisName(1), p + 8);
	snprintf(s, n, "%s", b);
}
static void lpMfRead(void) {
	static char out[16000];
	gLpNMf = 0;
	if (!lpRun("mf list", out, sizeof(out)))
		return;
	for (char *p = out; p && *p && gLpNMf < LP_NMF;) {
		char *e = strchr(p, '\n');
		if (e)
			*e = 0;
		if (!strncmp(p, "LP:mf=", 6)) {
			char *f[4] = {p + 6, 0, 0, 0};
			for (int i = 1; i < 4; i++) {
				f[i] = f[i - 1] ? strchr(f[i - 1], '|') : 0;
				if (f[i])
					*f[i]++ = 0;
			}
			if (f[3] && lpIdOk(f[0])) {
				snprintf(gLpMf[gLpNMf].id, sizeof(gLpMf[0].id), "%s", f[0]);
				snprintf(gLpMf[gLpNMf].scope, sizeof(gLpMf[0].scope), "%s", f[1]);
				snprintf(gLpMf[gLpNMf].state, sizeof(gLpMf[0].state), "%s", f[2]);
				snprintf(gLpMf[gLpNMf].label, sizeof(gLpMf[0].label), "%s", f[3]);
				lpThisFix(gLpMf[gLpNMf].label, sizeof(gLpMf[0].label));
				lpThisFix(gLpMf[gLpNMf].state, sizeof(gLpMf[0].state));
				gLpNMf++;
			}
		}
		p = e ? e + 1 : 0;
	}
}
static void lpMarker(void) {                       /* "Patched with ... on ..." from the OCLP-format marker */
	char l[400], key[80] = "";
	gLpBy[0] = gLpWhen[0] = 0;
	FILE *f = fopen(LP_MARKER, "r");
	if (!f)
		return;
	while (fgets(l, sizeof(l), f)) {
		char *k = strstr(l, "<key>"), *s = strstr(l, "<string>");
		if (k)
			sscanf(k + 5, "%79[^<]", key);
		else if (s && (!strcmp(key, "Patched By") || (!strcmp(key, "OpenCore Legacy Patcher") && !gLpBy[0])))
			sscanf(s + 8, "%95[^<]", gLpBy);
		else if (s && !strcmp(key, "Time Patched"))
			sscanf(s + 8, "%63[^<]", gLpWhen);
	}
	fclose(f);
	if (!strncmp(gLpBy, "v", 1)) {                 /* OCLP's own marker: "v3.0.0" */
		char b[96];
		snprintf(b, sizeof(b), "OpenCore Legacy Patcher %s", gLpBy);
		snprintf(gLpBy, sizeof(gLpBy), "%s", b);
	}
}
static void lpPrefsRead(void) {
	char l[200];
	FILE *f = popen("/usr/bin/defaults read " LP_PREFS " 2>/dev/null", "r");
	gLpPref[0] = 2;                                /* ui7l: AutoRepatch Ask (engine 0.4.0 default) */
	gLpPref[1] = gLpPref[2] = 1;                   /* the engine's defaults: on */
	if (!f)
		return;
	while (fgets(l, sizeof(l), f))
		for (int i = 0; i < 3; i++) {
			char *p = strstr(l, kLpPref[i][0]);
			if (p && (p = strchr(p, '=')))
				gLpPref[i] = i == 0 ? (atoi(p + 1) >= 0 && atoi(p + 1) <= 2 ? atoi(p + 1) : 2) : atoi(p + 1) != 0;
		}
	pclose(f);
}
static void lpLoad(void) {
	static char out[16000];
	char v[300];
	if (!lpWanted())
		return;
	gLpLoaded = 1;
	gLpEng = 0;
	gLpWhy[0] = 0;
	if (lpXps()) {                                 /* ui7m-c5: shown only with Show Unavailable Options on */
		gLpEng = -1;
		snprintf(gLpWhy, sizeof(gLpWhy), "This laptop\xE2\x80\x99s hardware works without root patches.");
		return;
	}
	if (!lpPaths() || (snprintf(v, sizeof(v), "%s/MacOS/legacypatch", gLpRes), access(v, 1) != 0)) {
		gLpEng = -1;
		snprintf(gLpWhy, sizeof(gLpWhy), "The patch engine is missing from the pane. Install AspireSMC again.");
		return;
	}
	if (lpDarwin() == 13) {
		lpMfRead();
		gLpEng = gLpNMf ? 1 : -2;
		if (!gLpNMf)
			snprintf(gLpWhy, sizeof(gLpWhy), "The patches can\xE2\x80\x99t be checked right now. Install AspireSMC again; if this stays, send the logs from Collect Logs.");
		return;
	}
	char fa[300] = "";                             /* forced sets: the engine plans and checks them as asked */
	for (int k = 0; k < gLpNFrc; k++)
		if (lpIdOk(gLpFrc[k]))
			snprintf(fa + strlen(fa), sizeof(fa) - strlen(fa), "%s%s", fa[0] ? "," : " --add ", gLpFrc[k]);
	snprintf(v, sizeof(v), "status%s", fa);
	if (!lpRun(v, out, sizeof(out)) || !lpVal(out, "engine", gLpVer, sizeof(gLpVer))) {
		gLpEng = -2;
		snprintf(gLpWhy, sizeof(gLpWhy), "The patches can\xE2\x80\x99t be checked right now. Install AspireSMC again; if this stays, send the logs from Collect Logs.");
		return;
	}
	gLpEng = 1;
	lpVal(out, "oclp", gLpOclp, sizeof(gLpOclp));
	lpVal(out, "model", gLpModel, sizeof(gLpModel));
	lpVal(out, "os", gLpOs, sizeof(gLpOs));
	lpVal(out, "build", gLpBuild, sizeof(gLpBuild));
	lpVal(out, "patched", v, sizeof(v));
	gLpPatched = atoi(v) != 0;
	lpVal(out, "avx2", v, sizeof(v));
	gLpAvx2 = v[0] ? atoi(v) != 0 : 1;
	int was = gLpNSet;
	char old[16][40];
	for (int i = 0; i < was && i < 16; i++)
		snprintf(old[i], 40, "%s", gLpSet[i].cls);
	gLpNSet = gLpNSkip = 0;
	for (char *p = out; p && *p; p = strchr(p, '\n'), p = p ? p + 1 : 0)   /* LP:skip=Class|reason (rootless first) */
		if (!strncmp(p, "LP:skip=", 8) && gLpNSkip < LP_NSET) {
			char c[40] = "";
			sscanf(p + 8, "%39[^|\n]", c);
			const char *w = strchr(p + 8, '|'), *e = w ? strchr(w, '\n') : 0;
			if (!lpIdOk(c))
				continue;
			snprintf(gLpSkip[gLpNSkip].cls, sizeof(gLpSkip[0].cls), "%s", c);
			snprintf(gLpSkip[gLpNSkip].why, sizeof(gLpSkip[0].why), "%.*s", w ? (int)(e ? e - w - 1 : (long)strlen(w + 1)) : 0, w ? w + 1 : "");
			lpThisFix(gLpSkip[gLpNSkip].why, sizeof(gLpSkip[0].why));
			gLpNSkip++;
		}
	for (char *p = out; p && *p && gLpNSet < 16;) {   /* LP:set=Class|data|native=N|items=N|kdk=N|metallib=N|sip=0x.. */
		if (!strncmp(p, "LP:set=", 7)) {
			char c[40] = "", *q;
			sscanf(p + 7, "%39[^|\n]", c);
			if (c[0]) {
				int k = gLpNSet++, keepOn = -1;
				snprintf(gLpSet[k].cls, sizeof(gLpSet[k].cls), "%s", c);
				gLpSet[k].native = (q = strstr(p, "native=")) && atoi(q + 7);
				gLpSet[k].kdk = (q = strstr(p, "kdk=")) && atoi(q + 4);
				gLpSet[k].metallib = (q = strstr(p, "metallib=")) && atoi(q + 9);
				for (int i = 0; i < was && i < 16; i++)
					if (!strcmp(old[i], c))
						keepOn = gLpSetOn[i];   /* kept below by position */
				gLpSetOn[k] = keepOn >= 0 ? keepOn : 1;
			}
		}
		p = strchr(p, '\n');
		if (p)
			p++;
	}
	lpPrefsRead();
	for (int i = 0; i < gLpNSet; i++)              /* TeraScale2Accel off = --skip AMDTeraScale2 (contract 1) */
		if (!strcmp(gLpSet[i].cls, "AMDTeraScale2") && !gLpPref[2])
			gLpSetOn[i] = 0;
	snprintf(v, sizeof(v), "validate%s", fa);
	lpRun(v, out, sizeof(out));
	for (int i = 0; i < LP_NCHK; i++) {
		gLpChkHas[i] = lpVal(out, kLpChk[i][0], v, sizeof(v));
		gLpChkOk[i] = !strncmp(v, "ok", 2);
		snprintf(gLpChkWhy[i], sizeof(gLpChkWhy[i]), "%s", !strncmp(v, "fail:", 5) ? v + 5 : "");
		lpThisFix(gLpChkWhy[i], sizeof(gLpChkWhy[i]));
	}
	lpVal(out, "ready", v, sizeof(v));
	gLpReady = atoi(v) == 1;
	gLpNone = lpVal(out, "needs_patching", v, sizeof(v)) && !strcmp(v, "0");   /* lp046: then no check lines come */
	gLpRootCfg = gLpNone || (gLpChkHas[1] && gLpChkOk[1]);     /* contract 0: check_sip=ok means a root-patch config is booted */
	lpMarker();
	if (gLpChkHas[0] && !gLpChkOk[0] && lpDarwin() >= 20)
		snprintf(gLpWhy, sizeof(gLpWhy), "%s%s.", "Root patching isn\xE2\x80\x99t available here: ", gLpChkWhy[0]);
}

/* ---- what the tab shows ---- */
static int lpHasSet(const char *c) {
	for (int i = 0; i < gLpNSet; i++)
		if (!strcmp(gLpSet[i].cls, c))
			return 1;
	return 0;
}
static int lpForced(const char *c) {
	for (int i = 0; i < gLpNFrc; i++)
		if (!strcmp(gLpFrc[i], c))
			return 1;
	return 0;
}
static int lpNonMetal(void) {
	static const char *nm[] = {"NvidiaTesla", "AMDTeraScale1", "AMDTeraScale2", "IntelGMAX3100", "IntelIronLake", "IntelSandyBridge", 0};
	for (int i = 0; nm[i]; i++)
		if (lpHasSet(nm[i]))
			return 1;
	return 0;
}
static int lpModApplies(int k) {
	int d = lpDarwin();
	return k == 0 || k == 1 ? d == 25 : k == 2 ? d >= 20 : !gLpAvx2;
}
static const char *lpNice(const char *c) {         /* r1: a patch set in plain words; Debug keeps the engine's name */
	if (gMode == 2)
		return c;
	if (!strcmp(c, "NvidiaTesla")) return "NVIDIA graphics";
	if (!strcmp(c, "AMDTeraScale1") || !strcmp(c, "AMDTeraScale2")) return "AMD Radeon graphics";
	if (!strcmp(c, "IntelGMAX3100") || !strcmp(c, "IntelIronLake") || !strcmp(c, "IntelSandyBridge")) return "Intel graphics";
	if (!strcmp(c, "ModernAudio")) return "Sound";
	if (!strcmp(c, "LegacyWireless")) return "Wi-Fi";
	return c;
}
/* r1: Requirements outside Debug: only what failed, in plain words, from the top; Debug lists every check */
static void lpChkPlain(LpUI *u) {
	char b[300];
	int n = 0, sip = 0, dl = 0, hack = cap(MON_CAP_HACK) != 0;
	for (int i = 0; i < LP_NCHK; i++) {
		int isSip = i == 1 || i == 3 || i == 4, isDl = i == 5 || i == 6;
		int show = gLpChkHas[i] && !gLpChkOk[i] && !(isSip && sip) && !(isDl && dl);
		hide(u->chk[i], !show);
		hide(u->fix[i], !(show && (isDl || (isSip && hack))));
		if (!show)
			continue;
		sip |= isSip;
		dl |= isDl;
		if (isSip)
			snprintf(b, sizeof(b), "%s", hack ? "macOS\xE2\x80\x99s protection must be relaxed first: press Fix\xE2\x80\xA6." :
				"macOS\xE2\x80\x99s protection must be relaxed first.");
		else if (isDl)
			snprintf(b, sizeof(b), "%s", "One Apple download is missing: press Fix\xE2\x80\xA6.");
		else
			snprintf(b, sizeof(b), "%s%s%s", kLpChk[i][1], gLpChkWhy[i][0] ? ": " : " is not ready.", gLpChkWhy[i]);
		lpLabelSet(u->chk[i], b);
		setStr(u->chk[i], "setToolTip:", b);
		mRect(u->chk[i], "setFrame:", R(COL_R - 2, gLpChkY + n * 31, COL_W - 58, 30));
		if (u->fix[0]) {                           /* fix[0] never shows and never moves: the place of the first button */
			NSRect f = uiFrame(u->fix[0]);
			origin(u->fix[i], f.origin.x, f.origin.y + n * 31);   /* sel-ok: NSView setFrameOrigin: is 10.0 */
		}
		n++;
	}
	if (!n && (gLpNone || (gLpReady && gLpRootCfg))) {
		const char *t = gLpNone ? "Nothing to patch here." : "Ready to patch.";
		lpLabelSet(u->chk[0], t);
		setStr(u->chk[0], "setToolTip:", t);
		mRect(u->chk[0], "setFrame:", R(COL_R - 2, gLpChkY, COL_W - 58, 30));
		hide(u->chk[0], 0);
	}
}
/* r1: Downloads, Extra Patches and Show Log are Debug's. Extra Patches stays while one is chosen, Show Log after a run
   that failed. Outside Debug the buttons that show close up after Patch and Revert. */
static void lpActs(LpUI *u, int dbg) {
	id b[4] = {u->dl, u->extra, u->look, u->log};
	int on[4] = {dbg, dbg || gLpAdd, gLpPatched && lpNonMetal(), dbg || gLpFail}, k = 2;
	if (!u->patch)
		return;
	NSRect p = uiFrame(u->patch);
	CGFloat dx = gridR(COL_R, COL_W, 1, 0, 24).origin.x - gridR(COL_R, COL_W, 0, 0, 24).origin.x;
	for (int i = 0; i < 4; i++) {
		int s = dbg ? 2 + i : k;
		hide(b[i], !on[i]);
		if (!on[i])
			continue;
		k++;
		origin(b[i], p.origin.x + (s % 2) * dx, p.origin.y + (s / 2) * 27);   /* sel-ok: NSView setFrameOrigin: is 10.0 */
	}
}
static int lpGated(void) {                         /* 1: the reason or the developer line instead of the controls */
	int d = lpDarwin();
	return gLpBgBusy || gLpEng != 1 || gLpWhy[0] || ((d == 18 || d == 19) && !gLpUnlocked);
}
static void lpShowOne(LpUI *u) {
	char b[400];
	int d = lpDarwin(), g = lpGated(), dbg = gMode == 2;   /* r1: the page is built once: the view is asked here */
	if (!u->gate)
		return;
	hide(u->gate, !g);
	hide(u->body, g);
	if (g) {
		const char *t = gLpBgBusy || !gLpLoaded ? "Reading\xE2\x80\xA6" : gLpWhy[0] ? gLpWhy :
			!dbg ? "Patches aren\xE2\x80\x99t offered on this macOS." :
			"Root patching on this macOS is a developer-only option. Hold Option and click Unlock to use it anyway.";
		lpLabelSet(u->gateT, t);
		hide(u->gateBtn, !dbg || !(d == 18 || d == 19) || gLpBgBusy || gLpWhy[0]);
		return;
	}
	if (d == 13) {
		int a = 0, n = 0;
		for (int i = 0; i < gLpNMf; i++)
			if (strcmp(gLpMf[i].scope, "state")) {
				n++;
				a += !strcmp(gLpMf[i].state, "applied");
			}
		snprintf(b, sizeof(b), "%d of %d", a, n);
		lpLabelSet(u->mfCount, b);
		return;
	}
	lpLabelSet(u->model, gLpModel[0] ? gLpModel : DASH);
	snprintf(b, sizeof(b), "%s (%s)", gLpOs, gLpBuild);
	lpLabelSet(u->os, b);
	if (gLpPatched && gLpBy[0])
		snprintf(b, sizeof(b), "Patched with %s%s%s", gLpBy, gLpWhen[0] ? " on " : "", gLpWhen);
	else
		snprintf(b, sizeof(b), "%s", gLpPatched ? "Patched" : gLpNone ? "Nothing to patch" : "Not patched");
	lpLabelSet(u->state, b);
	if (u->state)
		setStr(u->state, "setToolTip:", b);
	for (int i = 0; i < LP_NSET; i++) {
		int on = i < gLpNSet, nat = on && gLpSet[i].native, k = i - gLpNSet;
		hide(u->setSw[i], !on || nat);
		hide(u->setL[i], !nat);
		hide(u->skipB[i], on || k >= gLpNSkip);
		if (!on && k < gLpNSkip && u->skipB[i]) {   /* contract 1: "already working" (rootless first), Option-click forces it */
			if (lpSkipBlock(k))                    /* ui7m-b2: the engine's words, no force */
				snprintf(b, sizeof(b), "%s: not offered here", lpNice(gLpSkip[k].cls));
			else
				snprintf(b, sizeof(b), "\xE2\x9C\x93 %s: already working", lpNice(gLpSkip[k].cls));
			setStr(u->skipB[i], "setTitle:", b);
			if (lpSkipBlock(k))
				snprintf(b, sizeof(b), "%s", gLpSkip[k].why);
			else if (!dbg)
				snprintf(b, sizeof(b), "Already works without a patch.");
			else
				snprintf(b, sizeof(b), "%s%sHold Option and click to patch it anyway.", gLpSkip[k].why, gLpSkip[k].why[0] ? ". " : "");
			setStr(u->skipB[i], "setToolTip:", b);
			mBool(u->skipB[i], "setEnabled:", !gLpBusy);
		}
		if (!on)
			continue;
		if (nat) {
			snprintf(b, sizeof(b), "%s " DASH " works without patching", lpNice(gLpSet[i].cls));
			lpLabelSet(u->setL[i], b);
			continue;
		}
		snprintf(b, sizeof(b), "%s%s%s%s", lpNice(gLpSet[i].cls), dbg && lpForced(gLpSet[i].cls) ? " (forced)" : "", dbg && gLpSet[i].kdk ? MID "needs KDK" : "",
			dbg && gLpSet[i].metallib ? MID "needs Metallib" : "");
		setStr(u->setSw[i], "setTitle:", b);   /* sel-ok: check()'s NSSwitch (10.15: pswM1 re-titles its NSTextField label) or NSButton check box (10.0) */
		mLong(u->setSw[i], "setState:", gLpSetOn[i]);
		mBool(u->setSw[i], "setEnabled:", gLpRootCfg && !gLpBusy);
	}
	hide(u->rootL, gLpRootCfg);
	for (int i = 0; i < LP_NCHK; i++) {            /* r1: outside Debug a line may need two rows */
		id cl = m0(u->chk[i], "cell");
		mLong(cl, "setLineBreakMode:", 0);
		mBool(cl, "setWraps:", !dbg);
		if (dbg)
			mLong(cl, "setLineBreakMode:", 4);     /* NSLineBreakByTruncatingTail, as label() makes it */
	}
	if (!dbg)
		lpChkPlain(u);
	for (int i = 0; dbg && i < LP_NCHK; i++) {
		mRect(u->chk[i], "setFrame:", R(COL_R - 2, gLpChkY + i * ROW, COL_W - 58, 17));
		if (i && u->fix[0]) {
			NSRect f = uiFrame(u->fix[0]);
			origin(u->fix[i], f.origin.x, f.origin.y + i * ROW);   /* sel-ok: NSView setFrameOrigin: is 10.0 */
		}
		hide(u->chk[i], !gLpChkHas[i]);
		if (gLpChkHas[i]) {
			snprintf(b, sizeof(b), "%s %s%s%s", gLpChkOk[i] ? "\xE2\x9C\x93" : "\xE2\x9C\x97", kLpChk[i][1],
				gLpChkOk[i] ? "" : ": ", gLpChkOk[i] ? "" : gLpChkWhy[i]);
			lpLabelSet(u->chk[i], b);
			setStr(u->chk[i], "setToolTip:", b);
		}
		int fx = (i == 5 || i == 6 || ((i == 1 || i == 3 || i == 4) && cap(MON_CAP_HACK)));
		hide(u->fix[i], !(gLpChkHas[i] && !gLpChkOk[i] && fx));
	}
	mBool(u->patch, "setEnabled:", lpCan() && !gLpBusy);
	mBool(u->revert, "setEnabled:", gLpPatched && !gLpBusy);
	lpActs(u, dbg);
	mBool(u->extra, "setEnabled:", gLpRootCfg);
	mLong(u->opt[0], "selectItemAtIndex:", gLpPref[0] == 2 ? 0 : gLpPref[0] == 1 ? 1 : 2);   /* ui7l */
	mBool(u->opt[0], "setEnabled:", !gLpBusy);   /* sel-ok: opt[0] is popupRow()'s NSPopUpButton (NSControl -setEnabled: 10.0) */
	for (int i = 1; i < 3; i++) {
		mLong(u->opt[i], "setState:", gLpPref[i]);   /* sel-ok: opt[1], opt[2] are check()'s NSSwitch (10.15) or NSButton (10.0) */
		mBool(u->opt[i], "setEnabled:", !gLpBusy);   /* sel-ok: as above (NSControl -setEnabled: 10.0) */
	}
	hide(u->opt[1], !dbg && gLpPref[1]);           /* r1: Debug's, but a choice that is not the usual one stays in view */
	hide(u->opt[2], !lpHasSet("AMDTeraScale2") || (!dbg && gLpPref[2]));
	if (u->eng) {
		snprintf(b, sizeof(b), "legacypatch %s" MID "OCLP %s data", gLpVer, gLpOclp);
		lpLabelSet(u->eng, b);
	}
}
static void lpShow(void) {
	for (int m = 0; m < 3; m++)
		lpShowOne(&gLp[m]);
	lpGoShow();                                    /* c24 */
}

/* ---- the tab ---- */
static void lpBuild(id v) {
	LpUI *u = &gLp[gU - gUIs];
	int d = lpDarwin();
	CGFloat y;
	/* the gate: reason / developer-only line, in place of the controls */
	u->gate = keep(flipView(R(0, 0, CONT_W, CONT_H)));
	m1(v, "addSubview:", u->gate);
	m0(u->gate, "release");
	y = section(u->gate, COL_L, 6, d == 13 ? "Mavericks Forever" : "Graphics Acceleration", d == 13 ? PI_LAYERS : MON_ICON_GPU);
	gCardW = CONT_W - 2 * COL_L;
	u->gateT = keep(wrapped(u->gate, R(COL_L, y, CONT_W - 2 * COL_L, 44), "Reading\xE2\x80\xA6"));
	m1(u->gateT, "setFont:", mFloat(C("NSFont"), "systemFontOfSize:", 12.0));
	m1(u->gateT, "setTextColor:", uiTextColor());
	u->gateBtn = keep(button(u->gate, R(COL_L - 4, y + 48, 110, 24), "Unlock", "lpUnlock:", 0));
	setStr(u->gateBtn, "setToolTip:", "Hold Option and click to allow patching on this macOS. Not supported.");
	endCard(u->gate, y + 76);
	u->body = keep(flipView(R(0, 0, CONT_W, CONT_H)));
	m1(v, "addSubview:", u->body);
	m0(u->body, "release");
	hide(u->body, 1);
	v = u->body;
	if (d == 13) {                                 /* contract 4: Mavericks Forever */
		y = section(v, COL_L, 6, "Mavericks Forever", PI_LAYERS);
		id w = wrapped(v, R(COL_L, y, COL_W, 70), "Fixes and extras that keep OS X 10.9 Mavericks useful. Each can be switched off again.");
		y += wrapFit(w) + 6;
		y = rowAtTip(v, COL_L, y, "Applied", &u->mfCount, 90, "How many Mavericks Forever items are switched on.");
		setStr(button(v, R(COL_L - 4, y + 2, 170, 24), "Mavericks Forever\xE2\x80\xA6", "lpMfOpen:", 0), "setToolTip:",
			"Choose which fixes and extras are switched on.");
		y += 32;
		w = wrapped(v, R(COL_L, y, COL_W, 30), "Mavericks Forever is by Wowfunhappy.");
		y += wrapFit(w);
		endCard(v, y + 4);
		return;                                    /* r1: "Already handled elsewhere" stands in the Mavericks Forever sheet */
	}
	y = section(v, COL_L, 6, "Graphics Acceleration", MON_ICON_GPU);
	y = rowAtTip(v, COL_L, y, "Model", &u->model, 70, "The model the patches are chosen for.");
	y = rowAtTip(v, COL_L, y, osWord(), &u->os, 70, "The macOS version the patches must match.");
	y = rowAt(v, COL_L, y, "State", &u->state, 70);
	label(v, R(COL_L - 2, y + 2, COL_W, 15), "Patches this laptop needs:", 10.0, 0, uiSecondaryColor(), 0);
	y += 19;
	for (int i = 0; i < LP_NSET; i++) {
		u->setSw[i] = check(v, R(COL_L - 2, y, COL_W, 18), "\xE2\x80\x94", "lpSet:", i);
		setStr(u->setSw[i], "setToolTip:", "On: this patch goes in the next time you press Patch.");
		hide(u->setSw[i], 1);
		u->setL[i] = keep(label(v, R(COL_L - 2, y + 1, COL_W, 16), "", 11.0, 0, uiSecondaryColor(), 0));
		u->skipB[i] = keep(button(v, R(COL_L - 2, y, COL_W, 18), "\xE2\x9C\x93", "lpSkipLine:", i));   /* a plain line */
		mBool(u->skipB[i], "setBordered:", 0);
		mLong(u->skipB[i], "setAlignment:", 0);    /* NSLeftTextAlignment */
		hide(u->skipB[i], 1);
		y += ROW;
	}
	u->rootL = keep(wrapped(v, R(COL_L, y, COL_W, 28), "First install the graphics setup: open Install Acer EFI and choose Graphics Acceleration\xE2\x80\xA6."));
	y += 28;
	endCard(v, y);
	y = section(v, COL_L, y + 10, "Options", PI_SLIDERS);
	{                                              /* ui7l: contract 4.2, three choices */
		static const char *au[3] = {"Ask Me First", "Automatically", "Leave Alone"};
		u->opt[0] = popupRow(v, COL_L, y, "After updates", au, 3, "lpAuto:", 0);
		y += ROW + 6;
	}
	for (int i = 1; i < 3; i++) {
		u->opt[i] = check(v, R(COL_L - 2, y, COL_W, 18), kLpPref[i][1], "lpOpt:", i);
		y += ROW;
	}
	setStr(u->opt[0], "setToolTip:", "What to do when a macOS update removes the patches: ask, put them back, or leave them off.");
	setStr(u->opt[1], "setToolTip:", "Frees disk space: deletes patch downloads made for other macOS versions.");
	setStr(u->opt[2], "setToolTip:", "Off: the Radeon HD 5000/6000 graphics patch is left out; the screen works, but slowly.");
	endCard(v, y);
	y = section(v, COL_R, 6, "Requirements", PI_GAUGE);
	gLpChkY = y;
	for (int i = 0; i < LP_NCHK; i++) {
		u->chk[i] = keep(label(v, R(COL_R - 2, y, COL_W - 58, 17), "", 11.0, 0, uiTextColor(), 0));
		u->fix[i] = keep(button(v, R(COL_R + COL_W - 54, y - 2, 56, 20), "Fix\xE2\x80\xA6", "lpFix:", i));
		setStr(u->fix[i], "setToolTip:", i == 5 || i == 6 ? "Shows the download this patch needs and where to get it." :
			"Opens Install Acer EFI to pick a setup that allows the patches.");
		hide(u->fix[i], 1);
		y += ROW;
	}
	endCard(v, y);
	y = section(v, COL_R, y + 10, "Actions", PI_WRENCH);
	{
		static const char *t[6] = {"Patch\xE2\x80\xA6", "Revert\xE2\x80\xA6", "Downloads\xE2\x80\xA6", "Extra Patches\xE2\x80\xA6",
			"Appearance\xE2\x80\xA6", "Show Log"};
		static const char *a[6] = {"lpPatch:", "lpRevert:", "lpDownloads:", "lpExtras:", "lpLook:", "lpLog:"};
		static const char *tip[6] = {"Adds the patches this laptop\xE2\x80\x99s hardware needs to macOS, then asks for a restart.", "Takes the patches off and puts macOS back as Apple made it.",
			"The extra Apple files some patches need: see, get or delete them.", "Optional extra patches, all off unless you switch one on.",
			"Look options for older graphics, such as a dark menu bar.", "Opens the root patch log."};
		id b[6];
		for (int i = 0; i < 6; i++) {
			b[i] = button(v, gridR(COL_R, COL_W, i, y + (i / 2) * 27, 24), t[i], a[i], 0);
			setStr(b[i], "setToolTip:", tip[i]);
		}
		u->patch = keep(b[0]);
		u->revert = keep(b[1]);
		u->dl = keep(b[2]);
		u->extra = keep(b[3]);
		u->look = keep(b[4]);
		u->log = keep(b[5]);
		y += 3 * 27;
	}
	endCard(v, y);
	id w = wrapped(v, R(COL_R, y + 12, COL_W, 40), "Built on OpenCore Legacy Patcher and related projects.");
	y += 12 + wrapFit(w);
	if (DBG)
		u->eng = keep(label(v, R(COL_R - 2, y + 2, COL_W, 15), "", 10.0, 0, uiSecondaryColor(), 0));
}
static void lpAddTab(id tabs, int own) {
	if (1)                                         /* ui7k (the owner, 1530i notes): Patches is a page of Settings now */
		return;
	if (own || !lpWanted())
		return;
	CFStringRef ident = CFStringCreateWithCString(0, "Patches", kCFStringEncodingUTF8);
	id item = m1(m0(C("NSTabViewItem"), "alloc"), "initWithIdentifier:", (id)ident);
	if (ident) CFRelease(ident);
	setStr(item, "setLabel:", "Patches");
	id cv = flipView(R(0, 0, CONT_W, CONT_H));
	lpBuild(cv);
	m1(item, "setView:", cv);
	m0(cv, "release");
	m1(tabs, "addTabViewItem:", item);
	gLp[gU - gUIs].item = keep(item);
	m0(item, "release");
	lpShowOne(&gLp[gU - gUIs]);
}
/* ui7m-c5 (check_open_main2): the engine is read on a worker thread; lpLoadDone shows it (then: a note after) */
static void lpLoadBg(id self, SEL _cmd, id arg) {
	id pool = m0(m0(C("NSAutoreleasePool"), "alloc"), "init");
	lpLoad();
	((void (*)(id, SEL, SEL, id, BOOL))objc_msgSend)(gSelf, S("performSelectorOnMainThread:withObject:waitUntilDone:"),
		S("lpLoadDone:"), (id)0, 0);
	m0(pool, "release");
}
static void lpLoadDone(id self, SEL _cmd, id arg) {
	int t = gLpThen;
	gLpThen = 0;
	gLpBgBusy = 0;
	lpShow();
	if (t == 1)
		done("Added as a patch row: it goes in the next time you press Patch (you still confirm first). Switch the row off to leave it out again.");
}
static void lpLoadAsync(int then) {
	if (gLpBgBusy || gLpBusy)
		return;
	gLpBgBusy = 1;
	gLpThen = then;
	((void (*)(id, SEL, SEL, id, id))objc_msgSend)(C("NSThread"), S("detachNewThreadSelector:toTarget:withObject:"),
		S("lpLoadBg:"), gSelf, (id)0);
	lpShow();
}
static void lpLoadLater(id self, SEL _cmd, id arg) {
	if (!gLpBusy)
		lpLoadAsync(0);
	lpShow();
}
static void lpTabSeen(id tabs, id item) {          /* the tab view's delegate: read the engine each time the tab shows */
	for (int m = 0; m < 3; m++)
		if (item && gLp[m].item == item) {
			if (!gLpBusy)                          /* ui7m-c: after the pane is open, not inside its build */
				((void (*)(id, SEL, SEL, id, double))objc_msgSend)(gSelf, S("performSelector:withObject:afterDelay:"),
					S("lpLoadLater:"), (id)0, 0.0);
			lpShow();
		}
}
static int lpOpenCheck(void) {                     /* the menu app's notice: PaneOpen = "patches" opens this tab */
	char s[32];
	if (mon_pref_get_str("PaneOpen", s, sizeof(s)) != 0 || strcmp(s, "patches"))
		return 0;
	mon_pref_set_str("PaneOpen", "");
	if (!lpWanted())
		return 0;
	ui7kOpenPatches();                             /* ui7k: Settings, on its Patches page */
	return 1;
}
static void lpPaneShown(void) {                    /* the pane shows again: the tab, when it is the one in front, reads again */
	if (lpOpenCheck())
		return;
	if (ui7kPatchesShown())                        /* ui7k: Settings is open on Patches */
		lpTabSeen(0, gLp[0].item);
}

/* ---- sheets ---- */
static id gLpShown;
static id lpPanel(CGFloat W, CGFloat H, const char *title, id *content, int head) {
	id v = flipView(R(0, 0, W, H));
	uiCtlCompact(v);                               /* r1 (pane-new#3) */
	id p = ((id (*)(id, SEL, NSRect, unsigned long, unsigned long, BOOL))objc_msgSend)(m0(C("NSPanel"), "alloc"),
		S("initWithContentRect:styleMask:backing:defer:"), R(0, 0, W, H), 1UL, 2UL, 1);
	mBool(p, "setReleasedWhenClosed:", 0);
	setStr(p, "setTitle:", title);
	m1(p, "setContentView:", v);
	m0(v, "release");
	if (head)
		label(v, R(20, 16, W - 40, 18), title, 13.0, 1, uiTextColor(), 0);
	*content = v;
	return keep(p);
}
static void lpSheetClose(void) {
	if (!gLpShown)
		return;
	id s = gLpShown;
	gLpShown = 0;
	m1(m0(C("NSApplication"), "sharedApplication"), "endSheet:", s);
	m1(s, "orderOut:", (id)0);
}
static void lpSheetOpen(id p) {
	id win = gMain ? m0(gMain, "window") : 0;
	lpSheetClose();
	gLpShown = p;
	if (win)
		((void (*)(id, SEL, id, id, id, SEL, void *))objc_msgSend)(m0(C("NSApplication"), "sharedApplication"),
			S("beginSheet:modalForWindow:modalDelegate:didEndSelector:contextInfo:"), p, win, (id)0, (SEL)0, (void *)0);
	else {
		m0(p, "center");
		m1(p, "makeKeyAndOrderFront:", (id)0);
	}
}

/* the run sheet: confirm, then progress, then the result (Patch, Revert, Delete) */
static id gLpRunP, gLpRunBody, gLpRunBar, gLpRunStat, gLpRunNo, gLpRunGo, gLpRunTitle;
static int gLpRunKind, gLpRunState;
static char gLpDelPath[600];
static void lpRunBuild(void) {
	const CGFloat W = 480, H = 260;
	id v;
	if (gLpRunP)
		return;
	gLpRunP = lpPanel(W, H, "Graphics Acceleration", &v, 0);
	gLpRunTitle = keep(label(v, R(20, 16, W - 40, 18), "", 13.0, 1, uiTextColor(), 0));
	gLpRunBody = keep(wrapped(v, R(20, 42, W - 40, 90), ""));
	m1(gLpRunBody, "setFont:", mFloat(C("NSFont"), "systemFontOfSize:", 11.0));
	m1(gLpRunBody, "setTextColor:", uiTextColor());
	gLpRunBar = keep(mRect(m0(C("NSProgressIndicator"), "alloc"), "initWithFrame:", R(20, 140, W - 40, 20)));
	mLong(gLpRunBar, "setStyle:", 0);
	m1(v, "addSubview:", gLpRunBar);
	gLpRunStat = keep(wrapped(v, R(20, 166, W - 40, 44), ""));
	gLpRunNo = keep(button(v, R(W - 250, H - 40, 100, 28), "Cancel", "lpRunNo:", 0));   /* ui7k: room for Patch Anyway */
	setStr(gLpRunNo, "setKeyEquivalent:", "\x1b");
	setStr(gLpRunNo, "setToolTip:", "Closes this sheet without doing anything more.");
	gLpRunGo = keep(button(v, R(W - 140, H - 40, 120, 28), "Patch", "lpRunGo:", 0));
	setStr(gLpRunGo, "setKeyEquivalent:", "\r");
}
static void lpRunSet(int st, const char *title, const char *body, const char *go, const char *no) {
	gLpRunState = st;
	setStr(gLpRunNo, "setKeyEquivalent:", "\x1b");   /* ui7k: the usual keys (the Patch confirm swaps them after) */
	setStr(gLpRunGo, "setKeyEquivalent:", "\r");
	if (title)
		lpLabelSet(gLpRunTitle, title);
	if (body)
		lpLabelSet(gLpRunBody, body);
	hide(gLpRunBar, st != LPS_RUN);
	mBool(gLpRunBar, "setIndeterminate:", 1);
	if (st == LPS_RUN)
		m1(gLpRunBar, "startAnimation:", (id)0);
	else
		m1(gLpRunBar, "stopAnimation:", (id)0);
	hide(gLpRunGo, !go);
	if (go)
		setStr(gLpRunGo, "setTitle:", go);
	setStr(gLpRunGo, "setToolTip:", st == LPS_OK ? "Restarts the laptop now to finish." :
		gLpRunKind == LPK_REVERT ? "Takes the patches off. Asks for your administrator password." :
		gLpRunKind == LPK_DEL ? "Deletes this download. Asks for your administrator password." :
		"Starts patching. Asks for your administrator password.");
	setStr(gLpRunNo, "setTitle:", no);
	mBool(gLpRunNo, "setEnabled:", st != LPS_RUN);   /* a patch is not stopped half way */
	if (st != LPS_RUN)
		lpLabelSet(gLpRunStat, "");
}
static void lpSkipAdd(char *a, size_t n) {         /* --skip (rows switched off) and --add (extra patches) */
	char s[400] = "", ad[200] = "";
	for (int i = 0; i < gLpNSet; i++)
		if (!gLpSet[i].native && !gLpSetOn[i] && lpIdOk(gLpSet[i].cls))
			snprintf(s + strlen(s), sizeof(s) - strlen(s), "%s%s", s[0] ? "," : "", gLpSet[i].cls);
	for (int k = 0; k < gLpNFrc; k++)               /* "already working" sets forced with Option-click */
		if (lpIdOk(gLpFrc[k]))
			snprintf(ad + strlen(ad), sizeof(ad) - strlen(ad), "%s%s", ad[0] ? "," : "", gLpFrc[k]);
	for (int k = 0; k < 4; k++)
		if ((gLpAdd >> k & 1) && lpModApplies(k))
			snprintf(ad + strlen(ad), sizeof(ad) - strlen(ad), "%s%s", ad[0] ? "," : "", kLpMod[k][0]);
	if (s[0])
		snprintf(a + strlen(a), n - strlen(a), " --skip %s", s);
	if (ad[0])
		snprintf(a + strlen(a), n - strlen(a), " --add %s", ad);
}

/* ---- the root side ---- */
static char gLpDir[200], gLpCmd[4600], gLpResult[300], gLpErr[300], gLpTell[300], gLpStep[200], gLpMfId[40];
static void lpLine(char *l) {
	char *e = strchr(l, '\n');
	if (e)
		*e = 0;
	if (gLpBusyKind == LPK_NVWEB) {
		nvRunLine(l);
		return;
	}
	if (gLpBusyKind == LPK_FIX) {
		fxLine(l);
		return;
	}
	if (gLpBusyKind == LPK_KIT) {                  /* c24 */
		lpKitLine(l);
		return;
	}
	if (!strncmp(l, "LP:installing=", 14)) {
		if (gMode == 2)                            /* r1: the engine's set and data version: Debug */
			snprintf(gLpStep, sizeof(gLpStep), "Installing %.150s\xE2\x80\xA6", l + 14);
		else
			snprintf(gLpStep, sizeof(gLpStep), "%s", "Installing the patches\xE2\x80\xA6");
		if (gLpRunStat && gLpBusyKind == LPK_PATCH)
			lpLabelSet(gLpRunStat, gLpStep);
	} else if (!strncmp(l, "LP:result=", 10))
		snprintf(gLpResult, sizeof(gLpResult), "%s", l + 10);
	else if (gLpBusyKind == LPK_PATCH && (!strncmp(l, "LP:note=", 8) || !strncmp(l, "LP:warn=", 8)) && l[8] && !gLpTell[0]) {   /* c25: what is left to do, or what was left out, as a sentence */
		char t[260];
		snprintf(t, sizeof(t), "%s", l + 8);
		if (t[0] >= 'a' && t[0] <= 'z') t[0] -= 32;
		size_t n = strlen(t);
		snprintf(gLpTell, sizeof(gLpTell), " %s%s%s", t, n && t[n - 1] == '.' ? "" : ".", strstr(t, "restart") ? "" : " Restart to finish.");
	} else if (!strncmp(l, "KDK:result=fail:", 16))   /* c24 */
		snprintf(gLpErr, sizeof(gLpErr), "the Kernel Debug Kit was not installed (%.200s).", l + 16);
	else if (!strncmp(l, "LP:error=", 9) || (!strncmp(l, "LP:check_", 9) && strstr(l, "=fail:")))
		snprintf(gLpErr, sizeof(gLpErr), "%s", strchr(l, '=') + 1);
}
static void lpReadOut(int all) {                   /* the root side's output file: the lines not read yet */
	char p[260], l[1400];
	int k = 0;
	snprintf(p, sizeof(p), "%s/o", gLpDir);
	FILE *f = gLpDir[0] ? fopen(p, "r") : 0;
	if (!f)
		return;
	while (fgets(l, sizeof(l), f)) {
		if (!all && !strchr(l, '\n'))
			break;                                 /* a line still being written */
		if (k++ >= gLpLines) {
			gLpLines++;
			lpLine(l);
		}
	}
	fclose(f);
}
static void lpRefresh(void) {                      /* the pane's own 2 s refresh: only while a root action runs */
	if (gLpBusy)
		lpReadOut(0);
}
static void lpPost(const char *l) {
	CFStringRef s = CFStringCreateWithCString(0, l, kCFStringEncodingUTF8);
	if (!s)
		return;
	((void (*)(id, SEL, SEL, id, BOOL))objc_msgSend)(gSelf, S("performSelectorOnMainThread:withObject:waitUntilDone:"),
		S("lpDone:"), (id)s, 1);
	CFRelease(s);
}
static void lpThread(id self, SEL _cmd, id arg) {
	id pool = m0(m0(C("NSAutoreleasePool"), "alloc"), "init");
	char line[200], rc[200] = "@@RC -1";
	FILE *f = gLpCmd[0] ? popen(gLpCmd, "r") : 0;
	if (f) {
		while (fgets(line, sizeof(line), f))
			if (!strncmp(line, "@@RC ", 5))
				snprintf(rc, sizeof(rc), "%s", line);
		pclose(f);
	}
	{                                              /* ui7m-c5: the clean-up and the re-read here; lpDoneM only shows them */
		char e[300], c[300];
		int r = !strncmp(rc, "@@RC ", 5) ? atoi(rc + 5) : -1, nopw = 0;
		snprintf(c, sizeof(c), "%s/err", gLpDir);
		FILE *g = gLpDir[0] ? fopen(c, "r") : 0;
		if (g) {
			while (fgets(e, sizeof(e), g))
				nopw |= strstr(e, "(-128)") != 0;
			fclose(g);
		}
		gLpBgBusy = 1;
		if (gLpBusyKind == LPK_REVERT && r == 0 && !nopw) {   /* contract 3: Revert also clears the user's own appearance keys */
			char o[2000];
			lpRun("clean-user-defaults", o, sizeof(o));
		}
		if (gLpBusyKind != LPK_NVWEB && gLpBusyKind != LPK_FIX)
			lpLoad();
	}
	lpPost(rc);
	m0(pool, "release");
}
static int lpTmpDir(void) {                        /* a new folder only this user can use: gLpDir */
	char p[260];
	gLpDir[0] = 0;
	for (int i = 0; i < 20 && !gLpDir[0]; i++) {
		snprintf(p, sizeof(p), "%s/aspire-lp-%u-%d-%d", LP_TMP, getuid(), getpid(), i);
		if (mkdir(p, 0700) == 0)
			snprintf(gLpDir, sizeof(gLpDir), "%s", p);
	}
	return gLpDir[0] != 0;
}
/* eargs: engine words (fixed words and checked ids); plain: a fixed root command instead. 1 when started */
static int lpRoot(int kind, const char *eargs, const char *plain) {
	char q[3][1200], cmd[6400], kit[1000] = "";
	int n;
	if (gLpBusy || gLpBgBusy) {                    /* ui7m-c5: or the engine is still being read */
		note(gLpBusy ? "A root patch action is still running." : "Still reading the patch engine. Try again in a moment.");
		return 0;
	}
	if (eargs) {
		char a[1100];
		snprintf(a, sizeof(a), "%s/MacOS/legacypatch", gLpRes);
		if (!shQuote(q[0], sizeof(q[0]), a))
			return 0;
		snprintf(a, sizeof(a), "%s/Resources/lpdata.txt", gLpRes);
		if (!shQuote(q[1], sizeof(q[1]), a))
			return 0;
		snprintf(a, sizeof(a), "%s/Resources/mfdata.txt", gLpRes);
		if (!shQuote(q[2], sizeof(q[2]), a))
			return 0;
		if (kind == LPK_PATCH && gLpKit[0]) {      /* c24: the kit first, in the same run (the script checks Apple's signature) */
			char f[700];
			if (!shQuote(f, sizeof(f), gLpKit))
				return 0;
			snprintf(kit, sizeof(kit), "echo 'LP:installing=the Kernel Debug Kit'; /bin/bash '/Library/Application Support/LegacyPatch/kdk-local.command' install %s && ", f);
		}
	}
	if (!lpTmpDir())
		return 0;
	/* set -C: the output file is made new (O_EXCL), so nothing put in the folder can redirect root's writes */
	if (eargs)
		n = snprintf(cmd, sizeof(cmd), "set -C; cd / && t=$(/usr/bin/mktemp -d /tmp/aspire-lp-pin.XXXXXXXX) && /bin/chmod 700 \"$t\" && "
			"/bin/cp %s %s.x86_64 %s %s \"$t/\" && [ \"$(/sbin/md5 -q \"$t/legacypatch\")\" = " LP_MD5_ENGINE " ] && "
			"[ \"$(/sbin/md5 -q \"$t/legacypatch.x86_64\")\" = " LP_MD5_ENGINE64 " ] && "
			"[ \"$(/sbin/md5 -q \"$t/lpdata.txt\")\" = " LP_MD5_DATA " ] && [ \"$(/sbin/md5 -q \"$t/mfdata.txt\")\" = " LP_MD5_MF " ] || "
			"{ [ -n \"$t\" ] && /bin/rm -rf \"$t\"; echo 'LP:error=the patch engine in the pane is not the one that came with it "
			"(changed or damaged). Install AspireSMC again.' > '%s/o'; exit 1; }; /bin/chmod 755 \"$t/legacypatch\" \"$t/legacypatch.x86_64\"; "
			"{ %s\"$t/legacypatch\" %s --data \"$t/lpdata.txt\"%s; } > '%s/o' 2>&1; rc=$?; /bin/rm -rf \"$t\"; exit $rc",
			q[0], q[0], q[1], q[2], gLpDir, kit, eargs, gLpUnlocked ? " --unofficial" : "", gLpDir);   /* lp043: q[0] twice */
	else
		n = snprintf(cmd, sizeof(cmd), "set -C; cd / && %s > '%s/o' 2>&1", plain, gLpDir);
	int ok = n > 0 && (size_t)n < sizeof(cmd) && rtPrep(gLpDir, cmd) && rtFill(gLpCmd, sizeof(gLpCmd), "cd /; " RT_SH "; printf '\\100\\100RC %s\\n' \"$r\"", gLpDir);
	if (!ok) {
		snprintf(cmd, sizeof(cmd), "/bin/rm -rf '%s'", gLpDir);
		system(cmd);
		gLpDir[0] = 0;
		return 0;
	}
	gLpBusy = 1;
	gLpBusyKind = kind;
	gLpLines = 0;
	gLpResult[0] = gLpErr[0] = gLpTell[0] = gLpStep[0] = 0;
	lpShow();
	((void (*)(id, SEL, SEL, id, id))objc_msgSend)(C("NSThread"), S("detachNewThreadSelector:toTarget:withObject:"),
		S("lpThread:"), gSelf, (id)0);
	return 1;
}
static void lpMfShow(void);
static void lpDoneM(id self, SEL _cmd, id str) {   /* osascript is done (the root side too) */
	char b[200] = "", e[300] = "", c[300], m[600];
	int rc = -1, nopw = 0;
	if (!gLpBusy)
		return;
	if (str && CFStringGetCString((CFStringRef)str, b, sizeof(b), kCFStringEncodingUTF8) && !strncmp(b, "@@RC ", 5))
		rc = atoi(b + 5);
	lpReadOut(1);
	snprintf(c, sizeof(c), "%s/err", gLpDir);
	FILE *f = fopen(c, "r");
	if (f) {
		while (fgets(e, sizeof(e), f))
			nopw |= strstr(e, "(-128)") != 0;
		fclose(f);
	}
	c5RmTmp(gLpDir);                               /* ui7m-c5: lpThread already cleaned up and read the engine again */
	gLpDir[0] = 0;
	gLpBusy = 0;
	gLpBgBusy = 0;
	int k = gLpBusyKind, good = rc == 0 && !nopw;
	(void)c;
	if (k == LPK_PATCH && good && gLpKit[0]) {     /* c24: the kit is installed: our own download goes */
		if (strstr(gLpKit, "/Library/Caches/AspireSMC-kit/"))
			unlink(gLpKit);
		gLpKit[0] = 0;
	}
	if (k != LPK_NVWEB && k != LPK_FIX && k != LPK_KIT)
		gLpFail = !good && !nopw;                  /* r1 */
	lpShow();
	if (k == LPK_NVWEB) {
		nvRunDone(nopw);
		return;
	}
	if (k == LPK_FIX) {
		fxRunDone(good, nopw);
		return;
	}
	if (k == LPK_KIT) {                            /* c24 */
		done(gLpKit[0] ? "The Kernel Debug Kit is here. Press Patch\xE2\x80\xA6 in OCLP Root Patches." : gLpKitErr[0] ? gLpKitErr : "The Kernel Debug Kit could not be fetched.");
		lpGoShow();
		return;
	}
	if (k == LPK_MF) {
		lpMfShow();
		snprintf(m, sizeof(m), nopw ? "Nothing was changed: no password was given." : good ? "Done." : "That didn\xE2\x80\x99t work: %s",
			gLpErr[0] ? gLpErr : gLpResult[0] ? gLpResult : "see the log.");
		done(m);
		return;
	}
	if (k == LPK_PREF) {
		done(nopw ? "Nothing was changed: no password was given." : good ? "The setting was saved." : "The setting could not be saved.");
		return;
	}
	if (nopw)
		snprintf(m, sizeof(m), "Nothing was changed: no password was given.");
	else if (!good)
		snprintf(m, sizeof(m), "That didn\xE2\x80\x99t finish: %s The log has the details.", gLpErr[0] ? gLpErr : gLpResult[0] ? gLpResult : "the engine stopped.");
	else if (k == LPK_DEL)
		snprintf(m, sizeof(m), "Deleted.");
	else
		snprintf(m, sizeof(m), "%s%s", k == LPK_PATCH ? "The root patches are on." : "The root patches are off.", k == LPK_PATCH && gLpTell[0] ? gLpTell : " Restart to finish.");
	done(m);
	if (gLpShown == gLpRunP) {
		int restart = good && (k == LPK_PATCH || k == LPK_REVERT);
		lpRunSet(good ? LPS_OK : LPS_FAIL, good ? "Done" : nopw ? "Not started" : "Not finished", m, restart ? "Restart" : 0,
			restart ? "Later" : "Close");
	}
}
static void lpRestart(void) {
	CFStringRef s = CFStringCreateWithCString(0, "tell application \"loginwindow\" to \xC2\xAB" "event aevtrrst\xC2\xBB", kCFStringEncodingUTF8);
	id as = s ? m1(m0(C("NSAppleScript"), "alloc"), "initWithSource:", (id)s) : 0;
	if (s) CFRelease(s);
	id err = 0;
	if (as) {
		((id (*)(id, SEL, id *))objc_msgSend)(as, S("executeAndReturnError:"), &err);
		m0(as, "release");
	}
}

/* ---- actions ---- */
static void lpTextSheet(const char *title, const char *text);
static void lpPreview(int revert) {
	static char out[60000];
	char a[600] = "";
	snprintf(a, sizeof(a), "%s", revert ? "dry-unpatch" : "dry-run");
	if (!revert)
		lpSkipAdd(a, sizeof(a));
	if (!lpRun(a, out, sizeof(out))) {
		done("The patch engine could not be started.");
		return;
	}
	lpTextSheet(revert ? "Preview: Revert" : "Preview: Patch", out);
}
static void lpPatch(id self, SEL _cmd, id sender) {
	char b[700], s[400] = "";
	if (optClick()) {
		lpPreview(0);
		return;
	}
	if (gLpBusy || !lpCan()) {
		done(gLpBusy ? "A root patch action is still running." : !gLpRootCfg ? "First install the graphics setup: open Install Acer EFI and choose Graphics Acceleration\xE2\x80\xA6." :
			gLpNone ? "There is nothing to patch here." : "Not ready yet: see Requirements.");
		return;
	}
	for (int i = 0; i < gLpNSet; i++)
		if (!gLpSet[i].native && gLpSetOn[i])
			snprintf(s + strlen(s), sizeof(s) - strlen(s), "%s%s", s[0] ? ", " : "", gLpSet[i].cls);
	if (!s[0]) {
		done("Nothing to patch: every patch row is switched off.");
		return;
	}
	snprintf(b, sizeof(b), "%s%s%s%s",             /* ui7k: contract \xC2\xA79; r1: the sets' names are Debug's */
		"This changes macOS so this laptop\xE2\x80\x99s hardware works. It hasn\xE2\x80\x99t been boot-tested on this model yet. "
		"It takes a few minutes, asks for your password and needs to restart. Revert undoes it.",
		gMode == 2 ? " Adds: " : "", gMode == 2 ? s : "", gMode == 2 ? "." : "");
	lpRunBuild();
	gLpRunKind = LPK_PATCH;
	lpRunSet(LPS_CONFIRM, "Patch the system volume?", b, "Patch Anyway", "Cancel");
	setStr(gLpRunGo, "setKeyEquivalent:", "");     /* ui7k: Cancel is the default here */
	setStr(gLpRunNo, "setKeyEquivalent:", "\r");
	lpSheetOpen(gLpRunP);
}
static void lpRevert(id self, SEL _cmd, id sender) {
	if (optClick()) {
		lpPreview(1);
		return;
	}
	if (gLpBusy || !gLpPatched)
		return;
	lpRunBuild();
	gLpRunKind = LPK_REVERT;
	lpRunSet(LPS_CONFIRM, "Take the root patches off?", "This puts macOS back as Apple made it and resets the Appearance choices. It asks for your password and needs a restart.",
		"Revert", "Cancel");
	lpSheetOpen(gLpRunP);
}
static void lpDownloads(id self, SEL _cmd, id sender);
static void lpRunGo(id self, SEL _cmd, id sender) {
	if (gLpRunState == LPS_OK) {
		lpSheetClose();
		lpRestart();
		return;
	}
	if (gLpRunState != LPS_CONFIRM || gLpBusy)
		return;
	char a[700] = "", c[700], q[640];
	int ok = 0;
	if (gLpRunKind == LPK_PATCH) {
		snprintf(a, sizeof(a), "patch --yes");
		lpSkipAdd(a, sizeof(a));
		ok = lpRoot(LPK_PATCH, a, 0);
	} else if (gLpRunKind == LPK_REVERT)
		ok = lpRoot(LPK_REVERT, "unpatch --yes", 0);
	else if (gLpRunKind == LPK_DEL && shQuote(q, sizeof(q), gLpDelPath)) {
		snprintf(c, sizeof(c), "/bin/rm -rf %s", q);
		ok = lpRoot(LPK_DEL, 0, c);
	} else if (gLpRunKind == LPK_FIX) {
		char f[3600];
		ok = fxCmd(f, sizeof(f)) && lpRoot(LPK_FIX, 0, f);
		if (fxBegan(ok))                        /* Clear: its own sheet shows the rest */
			return;
	}
	if (!ok) {
		lpRunSet(LPS_FAIL, "Not started", "It could not be started.", 0, "Close");
		return;
	}
	lpRunSet(LPS_RUN, 0, 0, 0, "Cancel");
	lpLabelSet(gLpRunStat, "Your administrator password is needed\xE2\x80\xA6");
}
static void lpRunNo(id self, SEL _cmd, id sender) {
	if (gLpRunState == LPS_RUN)
		return;
	lpSheetClose();
	if (gLpRunKind == LPK_FIX)
		fxBack();
	if (gLpRunState == LPS_CONFIRM)
		note(gLpRunKind == LPK_DEL ? "Nothing was deleted." : "Nothing was changed.");
}
static void lpLog(id self, SEL _cmd, id sender) {
	if (access(LP_LOG, 0) != 0 || !efiOpen(LP_LOG))
		done("There is no root patch log yet.");
}
static void lpFix(id self, SEL _cmd, id sender) {
	long k = sender ? mGetLong(sender, "tag") : 1;
	if (k == 5 || k == 6) {
		lpDownloads(self, _cmd, sender);
		return;
	}
	int maj = 0, min = 0;
	osVer(&maj, &min);
	lpAskInst(1);                                  /* c24: the app picks the patches itself */
	if (openWindowApp(appPath(EFI_APP, "Install Acer EFI.app"), "InstallAcerEFI", maj, min))
		done("Install Acer EFI opened with the patches picked. Click Install there.");
	else {
		lpAskInst(0);
		done("Install Acer EFI is not on this disk yet: open it from the EFI download.");
	}
}
static void lpUnforce(const char *c);
static void lpSet(id self, SEL _cmd, id sender) {
	long i = mGetLong(sender, "tag");
	if (i >= 0 && i < gLpNSet) {
		gLpSetOn[i] = mGetLong(sender, "state") != 0;   /* sel-ok: sender is check()'s NSSwitch (10.15) or NSButton (10.0): -state */
		if (!gLpSetOn[i] && lpForced(gLpSet[i].cls))
			lpUnforce(gLpSet[i].cls);              /* a forced set switched off goes back to "already working" */
	}
}
static void lpOpt(id self, SEL _cmd, id sender) {
	long i = mGetLong(sender, "tag");
	char c[300];
	if (i < 0 || i > 2)
		return;
	int on = mGetLong(sender, "state") != 0;   /* sel-ok: sender is check()'s NSSwitch (10.15) or NSButton (10.0): -state */
	snprintf(c, sizeof(c), "/usr/bin/defaults write " LP_PREFS " %s -bool %s && /bin/chmod 644 " LP_PREFS ".plist", kLpPref[i][0],
		on ? "YES" : "NO");
	if (!lpRoot(LPK_PREF, 0, c)) {
		mLong(sender, "setState:", !on);
		return;
	}
	gLpPref[i] = on;
	if (i == 2)
		for (int k = 0; k < gLpNSet; k++)
			if (!strcmp(gLpSet[k].cls, "AMDTeraScale2"))
				gLpSetOn[k] = on;
	note("Your administrator password is needed to save the setting.");
}
static void lpAuto(id self, SEL _cmd, id sender) {   /* ui7l: AutoRepatch 2 / 1 / 0 */
	if (!sender || !responds(sender, "indexOfSelectedItem"))   /* click gate: a direct call with a plain button */
		return;
	long k = mGetLong(sender, "indexOfSelectedItem");
	int v = k == 0 ? 2 : k == 1 ? 1 : 0, was = gLpPref[0];
	char c[300];
	snprintf(c, sizeof(c), "/usr/bin/defaults write " LP_PREFS " AutoRepatch -int %d && /bin/chmod 644 " LP_PREFS ".plist", v);
	if (!lpRoot(LPK_PREF, 0, c)) {
		mLong(sender, "selectItemAtIndex:", was == 2 ? 0 : was == 1 ? 1 : 2);
		return;
	}
	gLpPref[0] = v;
	note("Your administrator password is needed to save the setting.");
}
static void lpSkipLine(id self, SEL _cmd, id sender) {   /* an "already working" line: Option-click forces the set */
	long k = mGetLong(sender, "tag") - gLpNSet;
	if (k < 0 || k >= gLpNSkip || gLpBusy)
		return;
	if (lpSkipBlock(k)) {
		note(gLpSkip[k].why);
		return;
	}
	if (!optClick()) {
		note(gMode != 2 ? "Already working without patches." : "Already working without root patches. Hold Option and click to patch it anyway.");
		return;
	}
	if (gLpNFrc >= LP_NSET || lpForced(gLpSkip[k].cls))
		return;
	snprintf(gLpFrc[gLpNFrc++], sizeof(gLpFrc[0]), "%s", gLpSkip[k].cls);
	lpLoadAsync(1);                                /* the engine plans it now (and may need more, see Requirements); ui7m-c5 */
}
static void lpUnforce(const char *c) {
	if (gLpBgBusy)                                 /* ui7m-c5: the worker reads the list */
		return;
	for (int i = 0; i < gLpNFrc; i++)
		if (!strcmp(gLpFrc[i], c)) {
			for (int k = i; k + 1 < gLpNFrc; k++)
				snprintf(gLpFrc[k], sizeof(gLpFrc[k]), "%s", gLpFrc[k + 1]);
			gLpNFrc--;
			lpLoad();
			lpShow();
			return;
		}
}
static void lpUnlock(id self, SEL _cmd, id sender) {
	if (!optClick()) {
		note("Hold Option while you click Unlock.");
		return;
	}
	if (gLpBgBusy)                                 /* ui7m-c5 */
		return;
	gLpUnlocked = 1;
	lpLoad();
	lpShow();
	done("Root patching unlocked for this session (developer-only on this macOS).");
}

/* the text sheet (Preview commands): a selectable wrapped text field in a scroll view */
static id gLpTxP, gLpTxS, gLpTxT;
static void lpTextSheet(const char *title, const char *text) {
	const CGFloat W = 600, H = 440;
	if (!gLpTxP) {
		id v;
		gLpTxP = lpPanel(W, H, "Preview", &v, 0);
		gLpTxT = keep(label(v, R(20, 16, W - 40, 18), "", 13.0, 1, uiTextColor(), 0));
		label(v, R(20, 38, W - 40, 15), "Only shown: nothing was changed. These are the commands it would run.", 10.0, 0, uiSecondaryColor(), 0);
		gLpTxS = keep(mRect(m0(C("NSScrollView"), "alloc"), "initWithFrame:", R(20, 60, W - 40, H - 112)));
		mBool(gLpTxS, "setHasVerticalScroller:", 1);
		mLong(gLpTxS, "setBorderType:", 2);        /* NSBezelBorder */
		m1(v, "addSubview:", gLpTxS);
		m0(gLpTxS, "release");
		id b = button(v, R(W - 120, H - 40, 100, 28), "Close", "lpSheetDone:", 0);
		setStr(b, "setToolTip:", "Closes the preview. Nothing was changed.");
		setStr(b, "setKeyEquivalent:", "\r");
		escTwin(v, b);   /* acer-esc1 */
	}
	lpLabelSet(gLpTxT, title);
	id doc = flipView(R(0, 0, W - 58, 100));
	id f = wrapped(doc, R(6, 6, W - 70, 100), text);
	mBool(f, "setSelectable:", 1);
	m1(f, "setTextColor:", uiTextColor());
	CGFloat h = wrapFit(f) + 12;
	((void (*)(id, SEL, NSSize))objc_msgSend)(doc, S("setFrameSize:"), (NSSize){W - 58, h > H - 116 ? h : H - 116});   /* sel-ok: a flipped NSView: setFrameSize: 10.0 */
	m1(gLpTxS, "setDocumentView:", doc);
	m0(doc, "release");
	lpSheetOpen(gLpTxP);
}
static void lpSheetDone(id self, SEL _cmd, id sender) { lpSheetClose(); }

/* Downloads...: KDKs and Metal libraries on this disk (contract 1) */
static id gLpDlP, gLpDlL[LP_NDL], gLpDlB[LP_NDL], gLpDlNone;
static char gLpDlPath[LP_NDL][600];
static int lpDlName(const char *s) {               /* a folder entry name: no slash, not hidden */
	if (!s[0] || s[0] == '.' || strchr(s, '/') || strlen(s) > 200)
		return 0;
	for (const unsigned char *p = (const unsigned char *)s; *p; p++)
		if (*p < 0x20)
			return 0;
	return 1;
}
static void lpDlFill(void) {
	static const char *dirs[2] = {"/Library/Developer/KDKs", "/Library/Application Support/Dortania/MetallibSupportPkg"};
	char l[400], c[300], b[400];
	int n = 0;
	for (int d = 0; d < 2; d++) {
		snprintf(c, sizeof(c), "cd '%s' 2>/dev/null && /usr/bin/du -sk -- * 2>/dev/null", dirs[d]);
		FILE *f = popen(c, "r");
		while (f && fgets(l, sizeof(l), f)) {
			char *t = strchr(l, '\t'), *e = strchr(l, '\n');
			if (e)
				*e = 0;
			if (!t || !lpDlName(t + 1) || n >= LP_NDL)
				continue;
			long kb = atoi(l);
			snprintf(gLpDlPath[n], sizeof(gLpDlPath[n]), "%s/%s", dirs[d], t + 1);
			snprintf(b, sizeof(b), "%s %s" MID "%.1f GB", d ? "Metal library" : "Kernel Debug Kit", t + 1, kb / 1048576.0);
			lpLabelSet(gLpDlL[n], b);
			setStr(gLpDlL[n], "setToolTip:", gLpDlPath[n]);
			n++;
		}
		if (f)
			pclose(f);
	}
	for (int i = 0; i < LP_NDL; i++) {
		hide(gLpDlL[i], i >= n);
		hide(gLpDlB[i], i >= n);
	}
	hide(gLpDlNone, n > 0);
}
static void lpDownloads(id self, SEL _cmd, id sender) {
	const CGFloat W = 500, H = 400;
	if (!gLpDlP) {
		id v;
		gLpDlP = lpPanel(W, H, "Downloads", &v, 1);
		id w = wrapped(v, R(20, 40, W - 40, 44), "Apple files some patches need. Only the one for this macOS version is needed.");
		wrapFit(w);
		gLpDlNone = keep(label(v, R(20, 96, W - 40, 17), "None on this disk.", 11.0, 0, uiSecondaryColor(), 0));
		for (int i = 0; i < LP_NDL; i++) {
			gLpDlL[i] = keep(label(v, R(20, 96 + i * 26, W - 130, 17), "", 11.0, 0, uiTextColor(), 0));
			gLpDlB[i] = keep(button(v, R(W - 104, 92 + i * 26, 84, 22), "Delete\xE2\x80\xA6", "lpDlDel:", i));
			setStr(gLpDlB[i], "setToolTip:", "Deletes this download from the disk, after asking.");
		}
		id g = button(v, R(16, H - 40, 150, 28), "Get Kernel Debug Kit\xE2\x80\xA6", "lpDlGet:", 0);
		setStr(g, "setToolTip:", "Opens the Kernel Debug Kit download page, or installs one found on a disk here.");
		NSRect gf = uiFrame(g);                    /* r1: the longer title grows the first button: the second follows it */
		CGFloat gx = gf.origin.x + gf.size.width + 4;
		g = button(v, R(gx > 170 ? gx : 170, H - 40, 150, 28), "Get Metal Library\xE2\x80\xA6", "lpDlGet:", 1);
		setStr(g, "setToolTip:", "Opens the Metal library download page in your browser.");
		id b = button(v, R(W - 120, H - 40, 100, 28), "Close", "lpSheetDone:", 0);
		setStr(b, "setToolTip:", "Closes this list.");
		setStr(b, "setKeyEquivalent:", "\r");
		escTwin(v, b);   /* acer-esc1 */
	}
	lpDlFill();
	lpSheetOpen(gLpDlP);
}
#define LP_KDKL "/Library/Application Support/LegacyPatch/kdk-local.command"
static void lpDlGet(id self, SEL _cmd, id sender) {   /* opt-in: the Dortania release page (never SimpleHacAPI) */
	long k = mGetLong(sender, "tag");
	if (k == 0 && !gLpBusy && access(LP_KDKL, 0) == 0) {   /* ui7l: a KDK on a disk here first (OFFLINE-SOURCES.md) */
		char l[1300] = "", path[1100] = "", name[160] = "";
		FILE *f = popen("/bin/bash '" LP_KDKL "' find 2>/dev/null", "r");
		while (f && fgets(l, sizeof(l), f))
			if (!strncmp(l, "KDK:file=", 9) && strncmp(l + 9, "none", 4)) {
				char *e = l + 9, *bar;
				for (char *z = e; *z; z++)
					if (*z == '\n' || *z == '\r')
						*z = 0;
				if ((bar = strrchr(e, '|'))) {
					*bar = 0;
					snprintf(name, sizeof(name), "%s", bar + 1);
				}
				snprintf(path, sizeof(path), "%s", e);
			}
		if (f)
			pclose(f);
		if (path[0] == '/') {
			char disk[200] = "this disk", t[400], q[1200], c[1500];
			if (!strncmp(path, "/Volumes/", 9)) {
				const char *a = path + 9, *b = strchr(a, '/');
				snprintf(disk, sizeof(disk), "%.*s", (int)(b ? b - a : (long)strlen(a)), a);
			}
			id al = m0(m0(C("NSAlert"), "alloc"), "init");
			snprintf(t, sizeof(t), "Install %s from %s?", name[0] ? name : "the Kernel Debug Kit", disk);
			setStr(al, "setMessageText:", t);
			setStr(al, "setInformativeText:", "It is already on this disk, so nothing is downloaded. It asks for your password.");
			setStr(al, "addButtonWithTitle:", "Install");
			setStr(al, "addButtonWithTitle:", "Cancel");
			setStr(al, "addButtonWithTitle:", "Download Page\xE2\x80\xA6");
			long a = mGetLong(al, "runModal");
			m0(al, "release");
			if (a == 1001)
				return;
			if (a == 1000) {
				if (shQuote(q, sizeof(q), path)) {
					snprintf(c, sizeof(c), "/bin/bash '" LP_KDKL "' install %s", q);
					if (lpRoot(LPK_PREF, 0, c))
						note("Installing the Kernel Debug Kit\xE2\x80\xA6");
				}
				return;
			}
		}
	}
	if (!openUrlStr(k ? "https://github.com/dortania/MetallibSupportPkg/releases" : "https://github.com/dortania/KdkSupportPkg/releases"))
		note("The download page could not be opened.");
	else
		note(k ? "The Metal library downloads opened in your browser." : "The Kernel Debug Kit downloads opened in your browser.");
}
static void lpDlDel(id self, SEL _cmd, id sender) {
	long i = mGetLong(sender, "tag");
	char b[800];
	if (i < 0 || i >= LP_NDL || !gLpDlPath[i][0] || gLpBusy)
		return;
	snprintf(gLpDelPath, sizeof(gLpDelPath), "%s", gLpDlPath[i]);
	snprintf(b, sizeof(b), "This deletes %s. Download it again if a patch needs it. It asks for your administrator password.", gLpDelPath);
	lpRunBuild();
	gLpRunKind = LPK_DEL;
	lpRunSet(LPS_CONFIRM, "Delete this download?", b, "Delete", "Cancel");
	lpSheetOpen(gLpRunP);
}

/* ---- c24: OCLP Root Patches\xE2\x80\xA6 (System > Tools, Debug view; the owner, 30 Dec): the whole job in one window, one button for the next step:
   Install Acer EFI for the setup and the patch files, the Kernel Debug Kit, Patch, Restart. The Patches page's own actions do the work. ---- */
static const char kLpKitSh[] =
	"PP=$PPID; e() { echo \"KIT:error=$1\"; exit 1; }\n"
	"r=$(/bin/bash '/Library/Application Support/LegacyPatch/kdk-local.command' find 2>/dev/null | /usr/bin/sed -n 's/^KDK:file=//p'); case $r in /*) echo \"KIT:file=$r\"; exit 0;; esac\n"
	"D=\"$HOME/Library/Caches/AspireSMC-kit\"; /bin/mkdir -p \"$D\" && cd \"$D\" || e \"The folder for the download could not be made.\"\n"
	"/usr/bin/curl -fsSL --connect-timeout 20 -m 180 --retry 2 -o \"$T/l\" https://dortania.github.io/KdkSupportPkg/manifest.json || e \"The list of kits could not be read. Check the internet connection, then try again.\"\n"
	"set -- $(/usr/bin/perl -e 'use JSON::PP;my($f,$o,$b)=@ARGV;local $/;open F,$f;my $j=decode_json(<F>);sub v{my@a=split/[.]/,$_[0];$a[0]*1e6+($a[1]||0)*1e3+($a[2]||0)}my$x;for(@$j){if($_->{build}eq$b){$x=$_;last}my$v=v($_->{version});next if$_->{build}=~/[a-z]$/||int($v/1e6)!=int(v($o)/1e6)||$v>v($o);$x=$_ if!$x||$v>v($x->{version})}print join\" \",@$x{qw(build version fileSize sha256sum url)}if$x&&\"$x->{build}$x->{version}\"=~/^[\\w.]+$/&&$x->{fileSize}=~/^\\d+$/&&$x->{sha256sum}=~/^[0-9a-f]{64}$/&&$x->{url}=~m{^https://github[.]com/dortania/KdkSupportPkg/releases/download/[\\w.%+/-]+$}' \"$T/l\" \"$O\" \"$B\")\n"
	"[ $# = 5 ] || e \"There is no Kernel Debug Kit for this macOS yet. Try again in a few days.\"\n"
	"f=\"Kernel_Debug_Kit_$2_build_$1.dmg\"; p=\"$f.part\"; z() { /usr/bin/stat -f %z \"$p\" || echo 0; }\n"
	"/usr/bin/find . -maxdepth 1 -name 'Kernel_Debug_Kit*' ! -name \"$f*\" -delete\n"
	"[ $(/bin/df -k . | /usr/bin/awk 'NR==2{print $4}') -gt $(($3 / 256)) ] || e \"Free up $(($3 / 250000000 + 1)) GB on the startup disk first.\"\n"
	"if [ ! -f \"$f\" ]; then if [ $(z) != $3 ]; then\n"
	"/usr/bin/curl -fsL --connect-timeout 30 --retry 5 -C - -o \"$p\" \"$5\" & c=$!\n"
	"( while /bin/sleep 2; do if [ -f \"$T/stop\" ] || ! kill -0 $PP; then kill $c; exit; fi; echo \"KIT:mb=$(($(z) / 1000000)) $(($3 / 1000000))\"; done ) & w=$!\n"
	"wait $c; r=$?; kill $w; [ -f \"$T/stop\" ] && e \"Stopped. What is already here is kept.\"\n"
	"[ $r = 0 ] || e \"The download was cut off. Press Get Kit to go on from there.\"; fi\n"
	"echo KIT:check=1; [ \"$(/usr/bin/shasum -a 256 \"$p\" | /usr/bin/cut -c1-64)\" = $4 ] || { /bin/rm -f \"$p\"; e \"The download was damaged. Press Get Kit to try again.\"; }\n"
	"/bin/mv \"$p\" \"$f\"; fi; echo \"KIT:file=$D/$f|KDK_$2_$1.kdk\"\n";
enum { LPG_WAIT, LPG_NO, LPG_SETUP, LPG_KIT, LPG_LOAD, LPG_METAL, LPG_PATCH, LPG_RESTART, LPG_ON, LPG_OS };
static id gLpGoP, gLpGoL[4], gLpGoBar, gLpGoStat, gLpGoB, gLpGoBtn;
static int gLpKitChk, gLpKitMB, gLpKitOf;
static int lpGoWanted(void) { int d = lpDarwin(); return cap(MON_CAP_HACK) && d >= 20 && d <= 25 && lpWanted(); }
static int lpBad(int i) { return gLpChkHas[i] && !gLpChkOk[i]; }
static int lpKitOnly(void) {                       /* the kit is here and nothing else is missing: Patch installs it first */
	for (int i = 0; i < LP_NCHK; i++)
		if (i != 5 && lpBad(i))
			return 0;
	return gLpKit[0] && lpBad(5);
}
static int lpCan(void) { return gLpRootCfg && !gLpNone && (gLpReady || lpKitOnly()); }
static int lpGoStep(void) {
	if (gLpBusy && gLpBusyKind == LPK_KIT) return LPG_LOAD;
	if (gLpBgBusy || gLpBusy || !gLpLoaded) return LPG_WAIT;
	if (!gLpPatched && lpBad(0) && strstr(gLpChkWhy[0], "update macOS")) return LPG_OS;   /* lp048: its files are for a newer point release */
	if (gLpEng != 1 || gLpWhy[0]) return LPG_NO;
	if (gLpPatched) return gLpRunKind == LPK_PATCH && gLpRunState == LPS_OK ? LPG_RESTART : LPG_ON;
	if (gLpNone || lpBad(0) || lpBad(2) || lpBad(7)) return LPG_NO;
	if (!gLpRootCfg || lpBad(1) || lpBad(3) || lpBad(4) || lpBad(8)) return LPG_SETUP;
	if (lpBad(5) && !gLpKit[0]) return LPG_KIT;
	if (lpBad(6)) return LPG_METAL;
	return lpCan() ? LPG_PATCH : LPG_NO;
}
static void lpGoShow(void) {
	static const char *const go[] = {"Check Again", "Check Again", "Set Up\xE2\x80\xA6", "Get Kit", "Stop", "Get Library\xE2\x80\xA6", "Patch\xE2\x80\xA6", "Restart", "Revert\xE2\x80\xA6", "Software Update\xE2\x80\xA6"};
	char b[500], s[200] = "";
	if (gLpGoBtn)                                  /* only where a patch is needed or on, once that is known */
		hide(gLpGoBtn, gLpLoaded && gLpNone && !gLpPatched);
	if (!gLpGoP)
		return;
	int k = lpGoStep(), on = gLpPatched, read = k != LPG_WAIT && gLpEng == 1, setup = read && (on || (k >= LPG_KIT && k <= LPG_PATCH));
	int kit = setup && (on || !lpBad(5) || gLpKit[0]), needKit = lpBad(5) || gLpKit[0];
	for (int i = 0; i < gLpNSet; i++)
		if (!gLpSet[i].native && gLpSetOn[i] && strlen(s) < 150)
			snprintf(s + strlen(s), sizeof(s) - strlen(s), "%s%s", s[0] ? ", " : "", lpNice(gLpSet[i].cls));
	int ok[4] = {setup, kit, on, on && k != LPG_RESTART};
	const char *nm[4] = {"EFI setup and patch files", setup && !needKit ? "Kernel Debug Kit: nothing to get" : "Kernel Debug Kit from Apple", s[0] ? s : "Patches", "Restart"};
	for (int i = 0; i < 4; i++) {
		snprintf(b, sizeof(b), "%s  %s%s", ok[i] ? "\xE2\x9C\x93" : "\xE2\x97\x8B", i == 2 && s[0] ? "Patches: " : "", nm[i]);
		lpLabelSet(gLpGoL[i], b);
		setStr(gLpGoL[i], "setToolTip:", b);
		m1(gLpGoL[i], "setTextColor:", ok[i] ? uiTextColor() : uiSecondaryColor());
	}
	b[0] = 0;
	if (k == LPG_WAIT) snprintf(b, sizeof(b), "Checking what this laptop needs\xE2\x80\xA6");
	else if (k == LPG_OS) {                        /* "the graphics patch is made for macOS 26.7, this is 26.3.2 - update macOS first" */
		snprintf(b, sizeof(b), "%s", gLpChkWhy[0]);
		if (b[0] >= 'a' && b[0] <= 'z') b[0] -= 32;
		char *d = strstr(b, " - ");
		if (d) snprintf(d, sizeof(b) - (size_t)(d - b), "%s", ". Update macOS first, then come back here.");
	} else if (k == LPG_NO) {
		int i = lpBad(0) ? 0 : lpBad(2) ? 2 : lpBad(7) ? 7 : -1;
		if (gLpWhy[0]) snprintf(b, sizeof(b), "%s", gLpWhy);
		else if (gLpNone) snprintf(b, sizeof(b), "This laptop\xE2\x80\x99s hardware works without patches on this macOS.");
		else if (i >= 0) snprintf(b, sizeof(b), "%s: %s", kLpChk[i][1], gLpChkWhy[i]);
		else snprintf(b, sizeof(b), "Not ready yet. All Options\xE2\x80\xA6 lists what is missing.");
	} else if (k == LPG_SETUP) snprintf(b, sizeof(b), "Set Up opens Install Acer EFI. After Install and a restart the patches go on. Come back here if something is still missing.");
	else if (k == LPG_KIT) snprintf(b, sizeof(b), "%s", gLpKitErr[0] ? gLpKitErr : "Get Kit looks on this disk first, then downloads about 1 GB.");
	else if (k == LPG_LOAD) {
		if (gLpKitChk) snprintf(b, sizeof(b), "Checking the download\xE2\x80\xA6");
		else if (gLpKitOf > 0) snprintf(b, sizeof(b), "Downloading the Kernel Debug Kit: %d of %d MB", gLpKitMB, gLpKitOf);
		else snprintf(b, sizeof(b), "Looking for the Kernel Debug Kit\xE2\x80\xA6");
	} else if (k == LPG_METAL) snprintf(b, sizeof(b), "This laptop\xE2\x80\x99s graphics also need a Metal library.");
	else if (k == LPG_PATCH) snprintf(b, sizeof(b), "Everything is here. Patch asks for your password.");
	else if (k == LPG_RESTART) snprintf(b, sizeof(b), "%s", gLpTell[0] ? gLpTell + 1 : "Restart to finish.");
	else snprintf(b, sizeof(b), "The patches are on. Revert takes them off again.");
	lpLabelSet(gLpGoStat, b);
	int bar = k == LPG_LOAD || k == LPG_WAIT, len = k == LPG_LOAD && gLpKitOf > 0 && !gLpKitChk;
	hide(gLpGoBar, !bar);
	mBool(gLpGoBar, "setIndeterminate:", !len);
	if (len) {
		mDouble(gLpGoBar, "setMaxValue:", (double)gLpKitOf);
		mDouble(gLpGoBar, "setDoubleValue:", (double)gLpKitMB);
	}
	m1(gLpGoBar, bar && !len && gLpShown == gLpGoP ? "startAnimation:" : "stopAnimation:", (id)0);
	setStr(gLpGoB, "setTitle:", go[k]);
	mBool(gLpGoB, "setEnabled:", k != LPG_WAIT);
}
static void lpKitLine(const char *l) {
	if (!strncmp(l, "KIT:mb=", 7))
		sscanf(l + 7, "%d %d", &gLpKitMB, &gLpKitOf);
	else if (!strcmp(l, "KIT:check=1"))
		gLpKitChk = 1;
	else if (!strncmp(l, "KIT:error=", 10))
		snprintf(gLpKitErr, sizeof(gLpKitErr), "%s", l + 10);
	else if (!strncmp(l, "KIT:file=/", 10)) {
		snprintf(gLpKit, sizeof(gLpKit), "%s", l + 9);
		char *bar = strrchr(gLpKit, '|');
		if (bar)
			*bar = 0;
	}
	lpGoShow();
}
static void lpKitGet(void) {                       /* as the user, on lpThread; its lines come through lpReadOut() */
	char os[40] = "", bd[40] = "";
	if (gLpBusy || gLpBgBusy || !lpIdOk(gLpBuild) || !lpIdOk(gLpOs) || !lpTmpDir())
		return;
	snprintf(os, sizeof(os), "%s", gLpOs);
	snprintf(bd, sizeof(bd), "%s", gLpBuild);
	int n = snprintf(gLpCmd, sizeof(gLpCmd), "T='%s'; O=%s; B=%s; ( %s ) > \"$T/o\" 2> /dev/null < /dev/null; printf '\\100\\100RC %%s\\n' $?", gLpDir, os, bd, kLpKitSh);
	if (n < 0 || (size_t)n >= sizeof(gLpCmd))
		return;
	gLpBusy = 1;
	gLpBusyKind = LPK_KIT;
	gLpLines = gLpKitChk = gLpKitMB = gLpKitOf = 0;
	gLpKitErr[0] = 0;
	((void (*)(id, SEL, SEL, id, id))objc_msgSend)(C("NSThread"), S("detachNewThreadSelector:toTarget:withObject:"), S("lpThread:"), gSelf, (id)0);
	lpShow();
}
static void lpGo(id self, SEL _cmd, id sender) {   /* the one button: the next step */
	char p[260];
	FILE *f;
	switch (lpGoStep()) {
	case LPG_WAIT: return;
	case LPG_NO: lpLoadAsync(0); return;
	case LPG_OS: lpSheetClose(); swUpdate(self, _cmd, 0); return;
	case LPG_SETUP: lpFix(self, _cmd, 0); lpSheetClose(); return;
	case LPG_KIT: lpKitGet(); return;
	case LPG_LOAD:
		snprintf(p, sizeof(p), "%s/stop", gLpDir);
		if (gLpDir[0] && (f = fopen(p, "w")))
			fclose(f);
		return;
	case LPG_METAL: lpDownloads(self, _cmd, sender); return;
	case LPG_PATCH: lpPatch(self, _cmd, sender); return;
	case LPG_RESTART: lpSheetClose(); lpRestart(); return;
	case LPG_ON: lpRevert(self, _cmd, sender); return;
	}
}
static void lpGoAll(id self, SEL _cmd, id sender) {
	lpSheetClose();
	ui7kOpenPatches();
}
static void lpGoOpen(id self, SEL _cmd, id sender) {
	const CGFloat W = 480, H = 290;
	if (!gLpGoP) {
		id v;
		gLpGoP = lpPanel(W, H, "OCLP Root Patches", &v, 1);
		wrapped(v, R(20, 38, W - 40, 32), "Old graphics, Wi-Fi and Bluetooth only work on this macOS once it is patched. This gets what is missing and patches.");
		for (int i = 0; i < 4; i++)
			gLpGoL[i] = keep(label(v, R(20, 80 + i * 22, W - 40, 17), "", 12.0, 0, uiTextColor(), 0));
		gLpGoBar = keep(mRect(m0(C("NSProgressIndicator"), "alloc"), "initWithFrame:", R(20, 172, W - 40, 20)));
		mLong(gLpGoBar, "setStyle:", 0);
		m1(v, "addSubview:", gLpGoBar);
		gLpGoStat = keep(wrapped(v, R(20, 196, W - 40, 44), ""));
		setStr(button(v, R(16, H - 40, 120, 28), "All Options\xE2\x80\xA6", "lpGoAll:", 0), "setToolTip:", "Opens the Patches page of Settings.");
		id c = button(v, R(W - 270, H - 40, 100, 28), "Close", "lpSheetDone:", 0);
		setStr(c, "setToolTip:", "Closes this window. A download goes on.");
		setStr(c, "setKeyEquivalent:", "\x1b");
		gLpGoB = keep(button(v, R(W - 166, H - 40, 146, 28), "Check Again", "lpGo:", 0));
		setStr(gLpGoB, "setToolTip:", "Does the next step.");
		setStr(gLpGoB, "setKeyEquivalent:", "\r");
	}
	lpSheetOpen(gLpGoP);
	lpLoadAsync(0);
	lpGoShow();
}

/* Extra Patches... (OCLP-Mod) and Appearance... (non-Metal, contract 3) */
static id gLpExP, gLpExSw[4], gLpExLp, gLpExHda, gLpLkP, gLpLkSw[6];
static void lpExtras(id self, SEL _cmd, id sender) {
	const CGFloat W = 460, H = 280;
	if (!gLpExP) {
		id v;
		gLpExP = lpPanel(W, H, "Extra Patches (OCLP-Mod)", &v, 1);
		wrapped(v, R(20, 40, W - 40, 30), "Off by default. What is switched on here is added the next time you press Patch.");
		static const char *const tip[4] = {"Brings the old Launchpad back on macOS 26. Added at the next Patch.",
			"Adds OCLP-Mod\xE2\x80\x99s older USB host support at the next Patch.", "Adds OCLP-Mod\xE2\x80\x99s keyboard backlight patch at the next Patch.",
			"Adds OCLP-Mod\xE2\x80\x99s patch for older processors at the next Patch."};
		for (int k = 0; k < 4; k++) {
			gLpExSw[k] = check(v, R(20, 76 + k * 26, W - 40, 18), kLpMod[k][1], "lpExSw:", k);
			setStr(gLpExSw[k], "setToolTip:", tip[k]);
		}
		gLpExLp = keep(label(v, R(40, 180, W - 60, 15), "Launchpad version: 26.0 Beta 4", 10.0, 0, uiSecondaryColor(), 0));
		gLpExHda = keep(label(v, R(20, 200, W - 40, 15), "Legacy HDA sound: the ModernAudio row\xE2\x80\x99s own switch.", 10.0, 0,
			uiSecondaryColor(), 0));
		id b = button(v, R(W - 120, H - 40, 100, 28), "Done", "lpSheetDone:", 0);
		setStr(b, "setToolTip:", "Closes this sheet. Your choices wait for the next Patch.");
		setStr(b, "setKeyEquivalent:", "\r");
		escTwin(v, b);   /* acer-esc1 */
	}
	for (int k = 0; k < 4; k++) {
		hide(gLpExSw[k], !lpModApplies(k));
		mLong(gLpExSw[k], "setState:", gLpAdd >> k & 1);
	}
	hide(gLpExLp, !lpModApplies(0));
	hide(gLpExHda, !lpHasSet("ModernAudio") || lpDarwin() != 25);
	lpSheetOpen(gLpExP);
}
static void lpExSw(id self, SEL _cmd, id sender) {
	long k = mGetLong(sender, "tag");
	if (k < 0 || k > 3)
		return;
	if (mGetLong(sender, "state"))   /* sel-ok: sender is check()'s NSSwitch (10.15) or NSButton (10.0): -state */
		gLpAdd |= 1 << k;
	else
		gLpAdd &= ~(1 << k);
}
static int lpLookRead(const char *key) {
	char c[200], l[64] = "";
	snprintf(c, sizeof(c), "/usr/bin/defaults read -g %s 2>/dev/null", key);
	FILE *f = popen(c, "r");
	if (f) {
		if (!fgets(l, sizeof(l), f))
			l[0] = 0;
		pclose(f);
	}
	return atoi(l) != 0;
}
static void lpLook(id self, SEL _cmd, id sender) {
	const CGFloat W = 420, H = 290;
	if (!gLpLkP) {
		id v;
		gLpLkP = lpPanel(W, H, "Appearance (non-Metal)", &v, 1);
		static const char *const tip[6] = {"Makes the menu bar dark, with light text.",
			"Blurs what lies behind menus and sidebars. Can make the laptop slower.",
			"Draws the menu bar the newer way. Switch it off if the menu bar looks wrong.",
			"Removes the thin light edge drawn around windows.", "Changes how desktop widgets are coloured on older graphics.",
			"Makes the spinning wait pointer show properly. Uses a little more processor."};
		for (int k = 0; k < 6; k++) {
			gLpLkSw[k] = check(v, R(20, 46 + k * 26, W - 40, 18), kLpLook[k][1], "lpLookSw:", k);
			setStr(gLpLkSw[k], "setToolTip:", tip[k]);
		}
		label(v, R(20, 206, W - 40, 15), "Log out and back in to apply.", 10.0, 0, uiSecondaryColor(), 0);
		id b = button(v, R(W - 120, H - 40, 100, 28), "Done", "lpSheetDone:", 0);
		setStr(b, "setToolTip:", "Closes this sheet. Log out and back in to see the changes.");
		setStr(b, "setKeyEquivalent:", "\r");
		escTwin(v, b);   /* acer-esc1 */
	}
	for (int k = 0; k < 6; k++)
		mLong(gLpLkSw[k], "setState:", lpLookRead(kLpLook[k][0]));
	lpSheetOpen(gLpLkP);
}
static void lpLookSw(id self, SEL _cmd, id sender) {   /* the user's own global domain, as the user (never root) */
	long k = mGetLong(sender, "tag");
	char c[200];
	if (k < 0 || k > 5)
		return;
	snprintf(c, sizeof(c), "/usr/bin/defaults write -g %s -bool %s", kLpLook[k][0],
		mGetLong(sender, "state") ? "YES" : "NO");   /* sel-ok: sender is check()'s NSSwitch (10.15) or NSButton (10.0): -state */
	if (system(c) != 0)
		note("The setting could not be saved.");
}

/* Mavericks Forever... (contract 4) */
static id gLpMfP, gLpMfSw[LP_NMF], gLpMfL[LP_NMF], gLpMfSt[LP_NMF], gLpMfB[LP_NMF], gLpMfStat;
static int gLpMfRows;
static const char *lpMfGroup(const char *id) {
	if (!strncmp(id, "secupd", 6)) return "Updates";
	if (!strcmp(id, "font-cves") || !strcmp(id, "security-cve") || !strcmp(id, "font-contours")) return "Security fixes";
	if (!strncmp(id, "remove-", 7)) return "Clean-up";
	if (!strcmp(id, "sl.new-users")) return "Snow Leopard feel";
	if (!strncmp(id, "sl.", 3)) return "Snow Leopard feel";
	if (!strncmp(id, "media-keys", 10)) return "Media keys";
	return "System";
}
static void lpMfShow(void) {
	char b[400];
	for (int i = 0; i < gLpMfRows; i++) {
		int have = i < gLpNMf, st = have && !strcmp(gLpMf[i].scope, "state"), act = have && !strcmp(gLpMf[i].id, "sl.reset-dock");
		int ap = have && !strcmp(gLpMf[i].state, "applied"), na = have && !strcmp(gLpMf[i].state, "not applied");
		if (!have)
			continue;
		if (gLpMfSw[i]) {
			mLong(gLpMfSw[i], "setState:", ap);
			mBool(gLpMfSw[i], "setEnabled:", (ap || na) && !gLpBusy);
		}
		if (gLpMfB[i])                             /* ui7m-c5 */
			mBool(gLpMfB[i], "setEnabled:", !gLpBusy && !gLpBgBusy);
		const char *extra = !strcmp(gLpMf[i].id, "gatekeeper-off") ? " Lets any app open without a check." :
			!strcmp(gLpMf[i].id, "wallpapers") ? " Needs internet." : "";
		snprintf(b, sizeof(b), "%s%s%s", st ? (ap || !strcmp(gLpMf[i].state, "installed") ? "Installed." : "Not installed.") :
			act ? "" : gLpMf[i].state, st || act ? "" : ".", extra);
		lpLabelSet(gLpMfSt[i], b);
		setStr(gLpMfSt[i], "setToolTip:", b);
	}
	lpLabelSet(gLpMfStat, gLpBusy ? "Your administrator password is needed\xE2\x80\xA6" : "");
	for (int m = 0; m < 3; m++)
		lpShowOne(&gLp[m]);
}
static void lpMfOpen(id self, SEL _cmd, id sender) {
	const CGFloat W = 600, H = 540;
	lpMfRead();
	if (!gLpMfP) {
		id v;
		gLpMfP = lpPanel(W, H, "Mavericks Forever", &v, 1);
		wrapped(v, R(20, 38, W - 40, 30), "On applies an item; off puts the original back. Some ask for your password.");
		id sc = mRect(m0(C("NSScrollView"), "alloc"), "initWithFrame:", R(20, 72, W - 40, H - 72 - 52));
		mBool(sc, "setHasVerticalScroller:", 1);
		mLong(sc, "setBorderType:", 2);
		CGFloat y = 8, dh = 0;
		const char *grp = "";
		for (int i = 0; i < gLpNMf; i++)
			dh += 40 + (strcmp(lpMfGroup(gLpMf[i].id), i ? lpMfGroup(gLpMf[i - 1].id) : "") ? 26 : 0);
		dh += 70;
		id dv = flipView(R(0, 0, W - 58, dh));
		gLpMfRows = gLpNMf;
		for (int i = 0; i < gLpNMf; i++) {
			const char *g = lpMfGroup(gLpMf[i].id);
			if (strcmp(g, grp)) {
				grp = g;
				label(dv, R(10, y + 4, W - 80, 17), g, 12.0, 1, uiTextColor(), 0);
				y += 26;
			}
			int st = !strcmp(gLpMf[i].scope, "state"), act = !strcmp(gLpMf[i].id, "sl.reset-dock");
			if (st || act) {
				gLpMfL[i] = keep(label(dv, R(14, y, W - 260, 17), gLpMf[i].label, 11.0, 0, uiTextColor(), 0));
				gLpMfB[i] = keep(button(dv, R(W - 250, y - 3, 180, 22), st ? "Legacy Software Update\xE2\x80\xA6" : "Reset Dock",
					"lpMfAct:", i));
				setStr(gLpMfB[i], "setToolTip:", st ? "Opens Legacy Software Update, which installs this update." :
					"Puts the Dock back to the way it first came, at once.");
			} else {
				gLpMfSw[i] = check(dv, R(14, y, W - 90, 18), gLpMf[i].label, "lpMfSw:", i);
				setStr(gLpMfSw[i], "setToolTip:", "On applies this item; off puts the original back.");
			}
			gLpMfSt[i] = keep(label(dv, R(34, y + 19, W - 110, 14), "", 10.0, 0, uiSecondaryColor(), 0));
			y += 40;
		}
		label(dv, R(10, y + 4, W - 80, 17), "Already handled elsewhere", 12.0, 1, uiTextColor(), 0);
		label(dv, R(14, y + 28, W - 90, 14), "Kernel queue panic fix: an OpenCore kernel patch. TRIM: OpenCore\xE2\x80\x99s ThirdPartyDrives.",
			10.0, 0, uiSecondaryColor(), 0);
		m1(sc, "setDocumentView:", dv);
		m0(dv, "release");
		m1(v, "addSubview:", sc);
		m0(sc, "release");
		gLpMfStat = keep(label(v, R(20, H - 36, W - 160, 17), "", 11.0, 0, uiSecondaryColor(), 0));
		id b = button(v, R(W - 120, H - 40, 100, 28), "Done", "lpSheetDone:", 0);
		setStr(b, "setToolTip:", "Closes this list.");
		setStr(b, "setKeyEquivalent:", "\r");
		escTwin(v, b);   /* acer-esc1 */
	}
	lpMfShow();
	lpSheetOpen(gLpMfP);
}
static void lpMfRun(int i, const char *act) {
	char a[120], out[4000];
	if (i < 0 || i >= gLpNMf || !lpIdOk(gLpMf[i].id))
		return;
	snprintf(a, sizeof(a), "mf %s %s", gLpMf[i].id, act);
	if (!strcmp(gLpMf[i].scope, "root")) {         /* through the authorized helper */
		if (lpRoot(LPK_MF, a, 0))
			lpMfShow();
		return;
	}
	lpRun(a, out, sizeof(out));                    /* user items: as the logged-in user, never root */
	char r[300];
	lpVal(out, "error", r, sizeof(r));
	lpMfRead();
	lpMfShow();
	done(r[0] ? "That didn\xE2\x80\x99t work: see the item\xE2\x80\x99s line." : "Done. Some changes show after you log out and back in.");
}
static void lpMfSw(id self, SEL _cmd, id sender) {
	long i = mGetLong(sender, "tag");
	if (i < 0 || i >= gLpNMf || gLpBusy)
		return;
	lpMfRun((int)i, mGetLong(sender, "state") ? "apply" : "undo");   /* sel-ok: sender is check()'s NSSwitch (10.15) or NSButton (10.0): -state */
}
static void lpMfAct(id self, SEL _cmd, id sender) {
	long i = mGetLong(sender, "tag");
	if (i < 0 || i >= gLpNMf || gLpBusy || gLpBgBusy)   /* ui7m-c5: not while a run or a read is going */
		return;
	if (!strcmp(gLpMf[i].scope, "state")) {       /* Security Update 2016-004: Legacy Software Update installs it */
		lpSheetClose();
		if (!swUpdateApp())
			done("Legacy Software Update could not be opened.");
		return;
	}
	lpMfRun((int)i, "apply");                      /* Reset Dock: an action, not a switch */
}

static void lpUnselect(void) {                     /* the pane goes away: its sheets close (a running action finishes) */
	if (gLpShown && !(gLpShown == gLpRunP && gLpRunState == LPS_RUN))
		lpSheetClose();
}
static void lpRegister(Class c) {
	static const struct { const char *sel; IMP imp; } m[] = {
		{"lpUnlock:", (IMP)lpUnlock}, {"lpSkipLine:", (IMP)lpSkipLine}, {"lpSet:", (IMP)lpSet}, {"lpOpt:", (IMP)lpOpt}, {"lpAuto:", (IMP)lpAuto}, {"lpFix:", (IMP)lpFix},
		{"lpPatch:", (IMP)lpPatch}, {"lpRevert:", (IMP)lpRevert}, {"lpDownloads:", (IMP)lpDownloads}, {"lpExtras:", (IMP)lpExtras},
		{"lpLook:", (IMP)lpLook}, {"lpLoadLater:", (IMP)lpLoadLater}, {"lpLog:", (IMP)lpLog}, {"lpRunGo:", (IMP)lpRunGo}, {"lpRunNo:", (IMP)lpRunNo},
		{"lpSheetDone:", (IMP)lpSheetDone}, {"lpDlGet:", (IMP)lpDlGet}, {"lpDlDel:", (IMP)lpDlDel}, {"lpExSw:", (IMP)lpExSw},
		{"lpLookSw:", (IMP)lpLookSw}, {"lpMfOpen:", (IMP)lpMfOpen}, {"lpMfSw:", (IMP)lpMfSw}, {"lpMfAct:", (IMP)lpMfAct},
		{"lpGoOpen:", (IMP)lpGoOpen}, {"lpGo:", (IMP)lpGo}, {"lpGoAll:", (IMP)lpGoAll},   /* c24 */
		{"lpThread:", (IMP)lpThread}, {"lpDone:", (IMP)lpDoneM}, {"lpLoadBg:", (IMP)lpLoadBg}, {"lpLoadDone:", (IMP)lpLoadDone}};
	for (size_t i = 0; i < sizeof(m) / sizeof(m[0]); i++)
		addMethod(c, S(m[i].sel), m[i].imp, "v@:@");
}
#else   /* the Apple silicon pane: real Macs need no OCLP patches, so no Patches tab */
static void lpAddTab(id tabs, int own) {}
typedef struct { id item; } LpUI;   /* ui7k: what the Settings page needs from the Intel half */
static LpUI gLp[3];
static int lpWanted(void) { return 0; }
static int lpGoWanted(void) { return 0; }
static id gLpGoBtn;
static void lpBuild(id v) { (void)v; }
static void lpShowOne(LpUI *u) { (void)u; }
static void lpTabSeen(id tabs, id item) {}
static void lpPaneShown(void) {}
static void lpRefresh(void) {}
static void lpUnselect(void) {}
static void lpRegister(Class c) {}
#endif
