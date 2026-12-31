/* wfh7.h (23 Dec 2026, on request): reads what Extras/wfh-check.sh says (the format is in its header). The script decides;
   the menu bar app, the pane and Install Acer EFI only show it. The menu bar app and Install Acer EFI leave the answer in
   WFH_TXT; the pane reads that file and runs nothing. */
#ifndef WFH7_H
#define WFH7_H
#define WFH_DIR "/Library/Application Support/Acer5920G/EFI-Installer/Extras"
#define WFH_TXT "Library/Caches/AspireSMC-wfh.txt"  /* in the user's home */
typedef struct {
	int v;                                         /* 1 = a whole answer in the format known here */
	int upd, wait, waitOwn, miss, again;           /* updates and repairs; waiting; of those, installed; not installed; a restart comes first */
	char os[16], first[80];                        /* the system it was made on; what comes first: "Security Update 2016-004" */
} WfhSum;
/* one line, in place: 1 = an item; f[0..10] = id group state installed newest waits-id waits-name KB restart offline name */
static int wfhItem(char *l, char **f) {
	if (strncmp(l, "WFH:item=", 9))
		return 0;
	char *e = strchr(l, '\n');
	if (e)
		*e = 0;
	f[0] = l + 9;
	for (int i = 1; i < 11; i++) {
		char *b = strchr(f[i - 1], '|');
		if (!b)
			return 0;
		*b = 0;
		f[i] = b + 1;
	}
	return 1;
}
__attribute__((unused)) static void wfhAdd(WfhSum *s, char *l) {
	char *f[11];
	if (!strncmp(l, "WFH:v=1|os=", 11)) {
		s->v = 1;
		snprintf(s->os, sizeof(s->os), "%s", l + 11);
		char *b = strchr(s->os, '|');
		if (b)
			*b = 0;
	} else if (!wfhItem(l, f))
		return;
	else if (!strcmp(f[2], "update") || !strcmp(f[2], "broken"))
		s->upd++;
	else if (!strcmp(f[2], "hold")) {
		if (!s->wait++) {
			snprintf(s->first, sizeof(s->first), "%s", f[6]);
			s->again = !strcmp(f[5], "restart");
		}
		s->waitOwn += f[3][0] != 0;
	} else if (!strcmp(f[2], "missing"))
		s->miss++;
}
__attribute__((unused)) static int wfhRead(WfhSum *s) {   /* the saved answer; 0 = none */
	const char *h = getenv("HOME");
	char p[700], l[900];
	memset(s, 0, sizeof(*s));
	snprintf(p, sizeof(p), "%s/" WFH_TXT, h ? h : "");
	FILE *f = h ? fopen(p, "r") : 0;
	if (!f)
		return 0;
	while (fgets(l, sizeof(l), f))
		wfhAdd(s, l);
	fclose(f);
	return s->v == 1;
}
/* "2 updates are ready. 3 wait for Security Update 2016-004." own: only what is installed (a notice doesn't nag) */
__attribute__((unused)) static void wfhText(const WfhSum *s, int own, char *o, size_t n) {
	int w = own ? s->waitOwn : s->wait;
	char u[60] = "", h[180] = "";
	if (s->upd)
		snprintf(u, sizeof(u), "%d update%s ready.", s->upd, s->upd == 1 ? " is" : "s are");
	if (w)
		snprintf(h, sizeof(h), "%s%d wait%s for %s.", s->upd ? " " : "", w, w == 1 ? "s" : "", s->again || !s->first[0] ? "a restart" : s->first);
	snprintf(o, n, "%s%s", u, h);
}
#endif
