/* gpuclk1 (on request): Graphics speed, Normal / 5 % / 10 % faster, under the Graphics card's
   temperature. The program is build/gpu-research-1's gpuclk; its contract: a root file "on" holds the percentage, "state" says
   what it does, "froze" = the laptop hung with it on and it went back to normal. No program installed: no row. */
#define GCK_DIR "/Library/Application Support/Acer5920G/gpuclk/"
static const char kGckSh[] =
	"D=\"/Library/Application Support/Acer5920G/gpuclk\"; umask 022\n"
	"[ -f \"$D/gpuclk\" ] && [ ! -L \"$D\" ] || { echo \"The graphics speed program is not installed.\"; exit 0; }\n"
	"case \"$1\" in\n"
	"\t0) rm -f \"$D/on\" && [ ! -e \"$D/on\" ] && echo GPUCLK:ok ;;\n"
	"\t5|10) rm -f \"$D/froze\" && echo \"$1\" > \"$D/on.new\" && mv -f \"$D/on.new\" \"$D/on\" && [ \"$(cat \"$D/on\")\" = \"$1\" ] && echo GPUCLK:ok ;;\n"
	"esac\n"
	"exit 0\n";
static const char *d7ShCmd(const char *sh, const char *args);
static int efiRoot(const char *cmd, char *out, size_t n);
static void note(const char *t);
static int liveDarwin(void);
static id gGck[3], gGckT[3];
static int gckHere(void) {
	int d = paneDarwin(), a = 0, b = 0;
	char r[32] = "";
	if (d < 11 || d > 17 || !smcRows() || (!strstr(gSys.gpu, "8600M G") && !strstr(gSys.gpu, "9600M GT")))
		return 0;
	if (gPreview)
		return 1;
	if (d == 11 && (mon_osrelease(r, sizeof(r)) || sscanf(r, "%d.%d", &a, &b) != 2 || b < 4))   /* from 10.7.5 */
		return 0;
	return gpuTempHere() && access(GCK_DIR "gpuclk", 0) == 0;
}
static int gckLine(const char *name, char *b, size_t n) {
	FILE *f = gPreview ? 0 : fopen(name, "r");
	b[0] = 0;
	if (!f)
		return 0;
	if (!fgets(b, (int)n, f)) b[0] = 0;
	fclose(f);
	size_t k = strlen(b);
	while (k && (b[k - 1] == '\n' || b[k - 1] == '\r')) b[--k] = 0;
	return 1;
}
static void gckShow(void) {                        /* at build, after a pick and with each refresh of the page */
	int m = (int)(gU - gUIs);
	char b[24], s[200] = "", t[220];
	if (m < 0 || m > 2 || !gGck[m])
		return;
	int froze = gckLine(GCK_DIR "froze", b, sizeof(b));
	int on = !froze && gckLine(GCK_DIR "on", b, sizeof(b)) ? atoi(b) : 0;
	if (on || froze)
		gckLine(GCK_DIR "state", s, sizeof(s));
	char *e = DBG ? 0 : strstr(s, " (error");      /* the driver's number is Debug view's */
	if (e) *e = 0;
	if (s[0] >= 'a' && s[0] <= 'z') s[0] = (char)(s[0] - 32);
	snprintf(t, sizeof(t), "%s%s", s[0] ? s : on ? "Starts in about 2 minutes" : "The speed the card was made for", s[0] ? "" : ".");
	mLong(gGck[m], "selectItemAtIndex:", on >= 10 ? 2 : on > 0 ? 1 : 0);
	setStr(gGckT[m], "setStringValue:", t);
}
static void gckPick(id self, SEL _cmd, id sender) {
	static const char *const arg[3] = {"gpuclk 0", "gpuclk 5", "gpuclk 10"};
	char out[400];
	long i = mGetLong(sender, "indexOfSelectedItem");   /* sel-ok: only the Graphics speed pop-up sends gckPick: */
	if (gPreview)
		note("Preview: the graphics speed was not changed.");
	else if (i >= 0 && i < 3) {
		const char *cmd = d7ShCmd(kGckSh, arg[i]);
		int r = cmd ? efiRoot(cmd, out, sizeof(out)) : -1;
		note(r == -128 ? "Graphics speed not changed: no password was given." :
			r || !strstr(out, "GPUCLK:ok") ? (!r && strstr(out, "not installed") ? "Graphics speed not changed: its program is not installed." : "The graphics speed could not be changed.") :
			i ? "Faster graphics is on. It starts in about 2 minutes and goes back to normal when the chip gets hot." : "The graphics chip is back at its normal speed.");
	}
	gckShow();
}
static CGFloat gckRow(id v, CGFloat y) {
	static const char *it[3] = {"Normal", "5 % faster", "10 % faster"};
	int m = (int)(gU - gUIs);
	if (m < 0 || m > 2)
		return y;
	gGck[m] = gGckT[m] = 0;
	if (!gckHere())
		return y;
	gGck[m] = keep(popupRow(v, COL_R, y, "Graphics speed", it, 3, "gckPick:", 0));
	setStr(gGck[m], "setToolTip:", "Runs the graphics chip a little faster than it was made for. It goes back to normal at 80 \xC2\xB0" "C, during sleep and after a freeze.");
	gGckT[m] = keep(wrapped(v, R(COL_R - 2, y + 27, COL_W + 4, 26), ""));
	gckShow();
	return y + 54;
}
