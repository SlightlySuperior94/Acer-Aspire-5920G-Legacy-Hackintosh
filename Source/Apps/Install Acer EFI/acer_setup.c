/* Acer Setup.app 1.0.3 (25 Dec 2026): the window on a system that finishes an install made from another one.
   Contract: build/setup-window-1/CONTRACT.md. The extras script copies the app to that system, starts it at login
   and writes PROGRESS as root; this app only reads that file, once a second, and never asks for a password. No window until a
   run ("S") is in the file; without one it quits after a minute. The result comes once per run and user (preference Shown).
   Nothing here keeps the laptop awake or holds up a log out. Intel only: i386 (10.4, 10.5) + x86_64 (10.6 and later).
   The helpers up to envClean() are log_collector.c's own. */
#include "../menubar/mon_sys.h"

typedef struct objc_object *id;
typedef struct objc_selector *SEL;
typedef struct objc_class *Class;
typedef signed char BOOL;
typedef id (*IMP)(id, SEL, ...);
#ifdef __LP64__
typedef double CGFloat;
#else
typedef float CGFloat;                         /* the i386 slice (Mac OS X 10.4 / 10.5) */
#endif
typedef struct { CGFloat x, y; } NSPoint;
typedef struct { CGFloat width, height; } NSSize;
typedef struct { NSPoint origin; NSSize size; } NSRect;
extern void NSBeep(void);
extern id objc_getClass(const char *name);
extern SEL sel_registerName(const char *name);
extern id objc_msgSend(id self, SEL op, ...);
#ifdef __i386__
/* 10.4 has no objc_allocateClassPair & co. (weak: NULL there); ../menubar/mon_objc1.h makes the classes the 10.4 way */
extern Class objc_allocateClassPair(Class superclass, const char *name, size_t extraBytes) __attribute__((weak_import));
extern void objc_registerClassPair(Class cls) __attribute__((weak_import));
extern BOOL class_addMethod(Class cls, SEL name, IMP imp, const char *types) __attribute__((weak_import));
#include "../menubar/mon_objc1.h"
static Class newClass(Class s, const char *n) {
	return objc_allocateClassPair ? objc_allocateClassPair(s, n, 0) : (Class)mon_objc1_class((void *)s, n);
}
static void addMethod(Class c, SEL s, IMP i, const char *t) {
	if (objc_allocateClassPair)
		class_addMethod(c, s, i, t);
	else
		mon_objc1_method((void *)c, (void *)s, (void *)i, t);
}
static void doneClass(Class c) { if (objc_allocateClassPair) objc_registerClassPair(c); }
#define NSUINT_ENC "I"
#else
extern Class objc_allocateClassPair(Class superclass, const char *name, size_t extraBytes);
extern void objc_registerClassPair(Class cls);
extern BOOL class_addMethod(Class cls, SEL name, IMP imp, const char *types);
#define newClass(s, n) objc_allocateClassPair(s, n, 0)
#define addMethod(c, s, i, t) class_addMethod(c, s, i, t)
#define doneClass(c) objc_registerClassPair(c)
#define NSUINT_ENC "Q"
#endif
extern int pclose(FILE *f);
extern char *fgets(char *s, int n, FILE *f);
extern FILE *fopen(const char *path, const char *mode);
extern int fclose(FILE *f);
extern unsigned getuid(void);
extern unsigned getgid(void);
extern int getpid(void);
extern int atoi(const char *s);
extern char *strchr(const char *s, int c);
extern char *strrchr(const char *s, int c);
extern void *dlsym(void *handle, const char *name);
extern void *dlopen(const char *path, int mode);
extern char *getenv(const char *name);
extern int unlink(const char *path);
extern int *__error(void);
#if defined(__arm64__) || defined(__aarch64__)
/* arm64: no _stret, NSRect comes back in registers through objc_msgSend */
#define GET_RECT(dst, obj, sel) (*(dst) = ((NSRect (*)(id, SEL))objc_msgSend)((obj), S(sel)))
#else
extern void objc_msgSend_stret(void);
/* typed as returning NSRect, so on i386 the compiler knows the method pops the hidden struct pointer (ret $4) */
#define GET_RECT(dst, obj, sel) (*(dst) = ((NSRect (*)(id, SEL))objc_msgSend_stret)((obj), S(sel)))
#endif
#include "../common/ui_native.h"            /* acer-mac-ui-design: controls fit their text on every OS */
#include "ui_controls.h"                  /* ctl7f: big main button (11+), compact metrics (26) */
#include "../common/ui_tahoe.h"                 /* acer-tahoe1: Tahoe helpers, all runtime-gated */

static SEL S(const char *n) { return sel_registerName(n); }
static id C(const char *n) { return objc_getClass(n); }
static id m0(id o, const char *s) { return ((id (*)(id, SEL))objc_msgSend)(o, S(s)); }
static id m1(id o, const char *s, id a) { return ((id (*)(id, SEL, id))objc_msgSend)(o, S(s), a); }
static id m2(id o, const char *s, id a, id b) { return ((id (*)(id, SEL, id, id))objc_msgSend)(o, S(s), a, b); }
static id mRect(id o, const char *s, NSRect r) { return ((id (*)(id, SEL, NSRect))objc_msgSend)(o, S(s), r); }
static void mBool(id o, const char *s, BOOL b) { ((void (*)(id, SEL, BOOL))objc_msgSend)(o, S(s), b); }
static void mLong(id o, const char *s, long v) { ((void (*)(id, SEL, long))objc_msgSend)(o, S(s), v); }
static void mDouble(id o, const char *s, double v) { ((void (*)(id, SEL, double))objc_msgSend)(o, S(s), v); }
static id mFloat(id o, const char *s, CGFloat v) { return ((id (*)(id, SEL, CGFloat))objc_msgSend)(o, S(s), v); }
static void mSel(id o, const char *s, SEL v) { ((void (*)(id, SEL, SEL))objc_msgSend)(o, S(s), v); }
static BOOL responds(id o, const char *sel) { return ((BOOL (*)(id, SEL, SEL))objc_msgSend)(o, S("respondsToSelector:"), S(sel)); }
static NSRect R(CGFloat x, CGFloat y, CGFloat w, CGFloat h) { NSRect r = {{x, y}, {w, h}}; return r; }
static id ns(const char *u) {
	id s = ((id (*)(id, SEL, const char *))objc_msgSend)(C("NSString"), S("stringWithUTF8String:"), u ? u : "");
	if (!s && u)                                   /* not UTF-8 (a cut line, an odd byte): Latin-1 takes any byte */
		s = ((id (*)(id, SEL, const char *, unsigned long))objc_msgSend)(C("NSString"), S("stringWithCString:encoding:"), u, 5UL);
	return s ? s : m0(C("NSString"), "string");
}
/* acer-esc1: Escape does what Done/Close does (an invisible twin button holds the second key equivalent) */
static void escTwin(id view, id b) {
	if (!view || !b)
		return;
	id t = mRect(m0(C("NSButton"), "alloc"), "initWithFrame:", R(0, 0, 0, 0));
	mBool(t, "setTransparent:", 1);
	mBool(t, "setRefusesFirstResponder:", 1);
	m1(t, "setTarget:", m0(b, "target"));
	((void (*)(id, SEL, SEL))objc_msgSend)(t, S("setAction:"), ((SEL (*)(id, SEL))objc_msgSend)(b, S("action")));
	m1(t, "setKeyEquivalent:", ns("\x1b"));
	m1(view, "addSubview:", t);
	m0(t, "release");
}
static id font(CGFloat size, int bold) { return mFloat(C("NSFont"), bold ? "boldSystemFontOfSize:" : "systemFontOfSize:", size); }
static id white(CGFloat w, CGFloat a) {
	return ((id (*)(id, SEL, CGFloat, CGFloat))objc_msgSend)(C("NSColor"), S("colorWithCalibratedWhite:alpha:"), w, a);
}
/* 10.14+ (NSColor controlAccentColor exists): the system's label colours, which follow Light / Dark; before: greys */
static int darkAware(void) {
	static int d = -1;
	if (d < 0)
		d = responds(C("NSColor"), "controlAccentColor") ? 1 : 0;   /* sel-os: 10.14 */
	return d;
}
static id grey(CGFloat w) {
	if (darkAware())
		return m0(C("NSColor"), w <= 0.2 ? "labelColor" : "secondaryLabelColor");
	return white(w, 1.0);
}

static id gWin, gView, gTarget;
static id label(NSRect r, const char *text, CGFloat size, int bold, id color) {
	id t = mRect(m0(C("NSTextField"), "alloc"), "initWithFrame:", r);
	m1(t, "setStringValue:", ns(text));
	mBool(t, "setBezeled:", 0);
	mBool(t, "setDrawsBackground:", 0);
	mBool(t, "setEditable:", 0);
	mBool(t, "setSelectable:", 0);
	m1(t, "setFont:", font(size, bold));
	m1(t, "setTextColor:", color ? color : grey(0.0));
	mBool(m0(t, "cell"), "setWraps:", 1);
	m1(gView, "addSubview:", t);
	m0(t, "release");
	return t;
}
static void lastLineEllipsis(id t) {           /* wrapped text longer than its frame ends in an ellipsis (10.5+) */
	id c = m0(t, "cell");
	if (responds(c, "setTruncatesLastVisibleLine:"))
		mBool(c, "setTruncatesLastVisibleLine:", 1);
}
static id button(NSRect r, const char *title, const char *action) {
	id b = mRect(m0(C("NSButton"), "alloc"), "initWithFrame:", r);
	m1(b, "setTitle:", ns(title));
	m1(b, "setFont:", font(13.0, 0));
	mLong(b, "setBezelStyle:", 1);
	m1(b, "setTarget:", gTarget);
	mSel(b, "setAction:", S(action));
	m1(gView, "addSubview:", b);
	m0(b, "release");
	return b;
}
static void envClean(char **envp) {
	static const char *const bad[] = { "BASH_ENV=", "ENV=", "SHELLOPTS=", "BASHOPTS=", "PS4=", "IFS=", "CDPATH=",
		"GLOBIGNORE=", "BASH_XTRACEFD=", "GREP_OPTIONS=", "ZDOTDIR=", "FPATH=", "BASH_FUNC_", "DYLD_", "LD_", 0 };
	for (; envp && *envp; envp++) {
		char *e = *envp, *v = strchr(e, '=');
		int b = v && v[1] == '(';
		for (int i = 0; v && !b && bad[i]; i++)
			b = !strncmp(e, bad[i], strlen(bad[i]));
		if (b) {                                   /* "NAME=..." has room for "_=" */
			e[0] = '_'; e[1] = '='; e[2] = 0;
		}
	}
}

#define W 500
#define H 200                                  /* with a list of what did not finish or was left out: HL */
#define HL 340
#ifndef PROGRESS
#define PROGRESS "/Library/Application Support/Acer5920G/setup-window/progress.txt"
#endif
#define DOMAIN "org.acer5920g.setup"
#define QUIET 60                               /* seconds without a new line before the scripts are looked for */

/* ---- the file ---- */
static struct {
	char id[80], text[400], end[600], bad[3000], left[3000];
	int pid[8], npid;                          /* W: the scripts at work, newest 8 */
	int pct, busy, kind;                       /* kind: 0 still at work, 1 restart, 2 log out, 3 close */
	unsigned sum;                              /* changes with every new line */
	struct { char id[24], name[128], why[160]; int st; } it[96];   /* N, T: the pieces of work, in order */
	int nit;
} gP;
enum { IT_WAIT, IT_WORK, IT_OK, IT_SKIP, IT_FAIL };
static int item(const char *t, const char **rest) {   /* "<id> rest": the piece with this id, -1 = none */
	const char *e = strchr(t, ' ');
	size_t n = e ? (size_t)(e - t) : strlen(t);
	*rest = e ? e + 1 : "";
	for (int i = 0; i < gP.nit; i++)
		if (strlen(gP.it[i].id) == n && !strncmp(gP.it[i].id, t, n))
			return i;
	return -1;
}
static void put(char *d, size_t n, const char *t) { snprintf(d, n, "%s", t); }
static void addLine(char *d, size_t n, const char *t) {   /* whole lines only */
	size_t u = strlen(d);
	if (u + strlen(t) + 8 < n)
		snprintf(d + u, n - u, "\xE2\x80\xA2 %s\n", t);
}
static void take(char *l) {
	if (l[0] && l[1] != ' ')
		return;
	const char *t = l[0] ? l + 2 : l;
	unsigned sum = gP.sum;
	if (l[0] == 'S' && t[0]) {
		memset(&gP, 0, sizeof(gP));
		gP.sum = sum;
		gP.busy = 1;
		put(gP.id, sizeof(gP.id), t);
	} else if (!gP.id[0] || gP.kind)
		return;
	else if (l[0] == 'P') {
		int v = atoi(t);
		while (*t >= '0' && *t <= '9') t++;
		while (*t == ' ') t++;
		if (v > 100) v = 100;
		if (v > gP.pct) gP.pct = v;
		gP.busy = 0;
		put(gP.text, sizeof(gP.text), t);
	} else if (l[0] == 'W') {
		if (atoi(t) > 1)
			gP.pid[gP.npid < 8 ? gP.npid++ : 7] = atoi(t);
	} else if (l[0] == 'I') {
		gP.busy = 1;
		put(gP.text, sizeof(gP.text), t);
	} else if (l[0] == 'N') {                      /* N <id> <name>: a piece of work, still waiting */
		const char *r;
		if (item(t, &r) < 0 && r[0] && r - t <= 24 && gP.nit < 96) {
			snprintf(gP.it[gP.nit].id, sizeof(gP.it[0].id), "%.*s", (int)(r - t - 1), t);
			put(gP.it[gP.nit++].name, sizeof(gP.it[0].name), r);
		}
	} else if (l[0] == 'T') {                      /* T <id> <work, ok, skip or fail> [reason] */
		const char *r, *x;
		int i = item(t, &r);
		if (i >= 0) {
			x = strchr(r, ' ');
			gP.it[i].st = !strncmp(r, "work", 4) ? IT_WORK : !strncmp(r, "ok", 2) ? IT_OK : !strncmp(r, "skip", 4) ? IT_SKIP :
				!strncmp(r, "fail", 4) ? IT_FAIL : IT_WAIT;
			put(gP.it[i].why, sizeof(gP.it[0].why), x ? x + 1 : "");
		}
	} else if (l[0] == 'F')
		addLine(gP.bad, sizeof(gP.bad), t);
	else if (l[0] == 'M')
		addLine(gP.left, sizeof(gP.left), t);
	else if (l[0] == 'E') {
		const char *x = strchr(t, ' ');
		gP.kind = !strncmp(t, "restart", 7) ? 1 : !strncmp(t, "logout", 6) ? 2 : 3;
		put(gP.end, sizeof(gP.end), x ? x + 1 : "");
	}
}
static void readFile(void) {
	char l[1200];
	int part = 0;                              /* the rest of a line that was too long */
	FILE *f = fopen(PROGRESS, "r");
	memset(&gP, 0, sizeof(gP));
	if (!f)
		return;
	while (fgets(l, sizeof(l), f)) {
		size_t n = strlen(l);
		int whole = n && l[n - 1] == '\n';
		if (whole) {
			l[n - 1] = 0;
			if (n > 1 && l[n - 2] == '\r') l[n - 2] = 0;
		}
		if (!part && (whole || n == sizeof(l) - 1)) {   /* a last line without its end is still being written */
			for (const char *p = l; *p; p++) gP.sum = gP.sum * 31 + (unsigned char)*p;
			gP.sum = gP.sum * 31 + 10;
			take(l);
		}
		part = !whole;
	}
	fclose(f);
}

/* ---- the preference: the run whose result this user has answered ---- */
static char gId[80];                           /* the run on the screen; stays when the file is taken away */
static CFStringRef cfs(const char *t) { return CFStringCreateWithCString(0, t, kCFStringEncodingUTF8); }
static int answered(int set) {
	CFStringRef k = cfs("Shown"), a = cfs(DOMAIN), v = cfs(gId);
	int r = 0;
	if (k && a && v) {
		if (set) {
			CFPreferencesSetAppValue(k, v, a);
			CFPreferencesAppSynchronize(a);
		} else {
			char was[80] = "";
			CFTypeRef o = CFPreferencesCopyAppValue(k, a);
			r = o && CFGetTypeID(o) == CFStringGetTypeID() && CFStringGetCString((CFStringRef)o, was, sizeof(was), kCFStringEncodingUTF8) && !strcmp(was, gId);
			if (o) CFRelease(o);
		}
	}
	if (k) CFRelease(k);
	if (a) CFRelease(a);
	if (v) CFRelease(v);
	return r;
}

/* ---- are the scripts ("W <pid>") still there? KERN_PROC_PID: asking about root's processes needs no rights ---- */
extern int sysctl(int *name, unsigned n, void *old, size_t *oldLen, void *new, size_t newLen);
static int working(void) {                     /* also yes when no script gave its number */
	for (int i = 0; i < gP.npid; i++) {
		int q[4] = {1, 14, 1, gP.pid[i]};      /* CTL_KERN, KERN_PROC, KERN_PROC_PID */
		char b[1024];                          /* struct kinfo_proc: 492 bytes on i386, 648 on x86_64 */
		size_t n = sizeof(b);
		if (sysctl(q, 4, b, &n, 0, 0) != 0 || n > 0)
			return 1;
	}
	return !gP.npid;
}

/* ---- the window ---- */
enum { ST_WAIT, ST_WORK, ST_DONE, ST_STOPPED };
static int gState, gHidden, gQuiet, gKind;     /* gQuiet: seconds since the last new line (counted, the clock can jump) */
static unsigned gSum;
static id gHead, gSub, gBar, gText, gMain, gLater, gList, gListV;
static void words(id f, const char *t) {
	m1(f, "setStringValue:", ns(t));
	m1(f, "setToolTip:", t[0] ? ns(t) : 0);
}
static void place(id v, NSRect r) { ((void (*)(id, SEL, NSRect))objc_msgSend)(v, S("setFrame:"), r); }
static void height(CGFloat h) {                /* the top edge stays where it is */
	NSRect f, c;
	GET_RECT(&f, gWin, "frame");
	GET_RECT(&c, gView, "frame");
	CGFloat d = h - c.size.height;
	if (d != 0) {
		f.origin.y -= d;
		f.size.height += d;
		((void (*)(id, SEL, NSRect, BOOL))objc_msgSend)(gWin, S("setFrame:display:"), f, 1);
	}
	place(gMain, R(W - 16 - 110, h - 44, 110, 32));
	place(gLater, R(W - 16 - 110 - 100, h - 44, 100, 32));
}
static void front(void) {                      /* LSUIElement: no Dock icon, also not at logins with nothing to say */
	id app = m0(C("NSApplication"), "sharedApplication");
	gHidden = 0;
	((void (*)(id, SEL, id))objc_msgSend)(gWin, S("makeKeyAndOrderFront:"), (id)0);
	mBool(app, "activateIgnoringOtherApps:", 1);
}
static void listText(const char *t, long at) {  /* at: the byte to keep in view, 0 = the top */
	id keys[2] = {ns("NSFont"), ns("NSColor")}, vals[2] = {font(11.0, 0), grey(0.0)};
	id a = ((id (*)(id, SEL, const id *, const id *, unsigned long))objc_msgSend)(C("NSDictionary"),
		S("dictionaryWithObjects:forKeys:count:"), vals, keys, 2UL);
	id as = m2(m0(C("NSAttributedString"), "alloc"), "initWithString:attributes:", ns(t), a);
	m1(m0(gListV, "textStorage"), "setAttributedString:", as);
	m0(as, "release");
	char b[16000];
	snprintf(b, sizeof(b), "%.*s", (int)at, t);
	struct { unsigned long at, n; } r = {(unsigned long)((long (*)(id, SEL))objc_msgSend)(ns(b), S("length")), 0};
	((void (*)(id, SEL, __typeof__(r)))objc_msgSend)(gListV, S("scrollRangeToVisible:"), r);
}
static long steps(char *t, size_t n) {          /* every piece with its state; answers where the one at work is */
	static const char *const mark[] = {"\xE2\x97\x8B", "\xE2\x96\xB8", "\xE2\x9C\x93", "\xE2\x80\x93", "\xE2\x9C\x97"};
	static const char *const word[] = {"waiting", "working\xE2\x80\xA6", "done", "skipped", "failed"};
	size_t u = 0;
	long at = 0;
	t[0] = 0;
	for (int i = 0; i < gP.nit && u + 340 < n; i++) {
		int k = gP.it[i].st;
		if (gP.kind && k < IT_OK) k = IT_SKIP;     /* the run is over and it was never done */
		snprintf(t + u, n - u, "%s  %s: %s%s%s\n", mark[k], gP.it[i].name, word[k], gP.it[i].why[0] ? ", " : "", gP.it[i].why);
		u += strlen(t + u);
		if (k == IT_WORK) at = (long)u;
	}
	return at;
}
static int failed(void) {
	for (int i = 0; i < gP.nit; i++)
		if (gP.it[i].st == IT_FAIL) return 1;
	return 0;
}
static int spins = -1;                         /* the bar: -1 nothing yet, 1 turning, 0 filling */
static unsigned told;                          /* gP.sum of what the window shows */
static void showWork(void) {
	static unsigned drawn;
	static char t[15000];
	if (gState != ST_WORK) {
		int was = gState;
		told = 0;
		gState = ST_WORK;
		words(gHead, "Finishing the installation");
		words(gSub, "What you chose on the other system is being set up here.");
		mBool(gBar, "setHidden:", 0);
		mBool(gList, "setHidden:", 1);
		place(gText, R(20, 118, W - 40, 34));
		height(H);
		m1(gMain, "setTitle:", ns("Hide"));
		m1(gMain, "setKeyEquivalent:", ns(""));
		m1(gMain, "setToolTip:", ns("The work goes on. This window comes back when it is done."));
		mBool(gLater, "setHidden:", 1);
		if (was == ST_WAIT)
			front();
	}
	if (gP.nit && (drawn != gP.sum || !drawn)) {
		drawn = gP.sum;
		long at = steps(t, sizeof(t));
		height(HL);
		mBool(gList, "setHidden:", 0);
		listText(t, at);
	}
	if (told == gP.sum && told)                    /* nothing new: leave the bar's own animation and the hover text alone */
		return;
	told = gP.sum;
	words(gText, gP.text[0] ? gP.text : "Getting ready\xE2\x80\xA6");
	if (spins != gP.busy) {
		spins = gP.busy;
		if (!spins) m1(gBar, "stopAnimation:", (id)0);
		mBool(gBar, "setIndeterminate:", spins);
		if (spins) m1(gBar, "startAnimation:", (id)0);
	}
	if (!spins)
		mDouble(gBar, "setDoubleValue:", gP.pct);
}
static void showEnd(int stopped) {
	static char t[21000];
	int part = failed(), bad = gP.bad[0] != 0 || part, list = bad || gP.left[0] || gP.nit;
	gState = stopped ? ST_STOPPED : ST_DONE;
	gKind = stopped ? 1 : gP.kind;
	m1(gBar, "stopAnimation:", (id)0);
	spins = -1;
	mBool(gBar, "setHidden:", 1);
	words(gHead, stopped ? "The setup did not finish" : bad ? "Done, except for some parts" : "The setup is done");
	words(gSub, stopped ? "Nothing more is running." : bad ? "What did not finish is listed below." : gP.nit ? "Everything it did is listed below." : gP.left[0] ? "What was left out is listed below." : "What you chose on the other system is set up here.");
	words(gText, stopped ? "The setup stopped before its end. It is tried again at the next start." : gP.end[0] ? gP.end :
		gKind == 1 ? "Restart to finish." : gKind == 2 ? "Log out and in to finish." : "You can close this window.");
	place(gText, R(20, 92, W - 40, 52));
	steps(t, sizeof(t) - 6100);                /* F lines name the same pieces: only when no piece says so */
	size_t u = strlen(t);
	int f = gP.bad[0] && !part;
	snprintf(t + u, sizeof(t) - u, "%s%s%s%s%s%s", u && (f || gP.left[0]) ? "\n" : "", f ? "Didn\xE2\x80\x99t finish\n" : "", f ? gP.bad : "",
		f && gP.left[0] ? "\n" : "", gP.left[0] ? "Left out\n" : "", gP.left);
	if (list)
		listText(t, 0);
	height(list ? HL : H);
	mBool(gList, "setHidden:", !list);
	m1(gMain, "setTitle:", ns(gKind == 1 ? "Restart" : gKind == 2 ? "Log Out" : "Close"));
	m1(gMain, "setKeyEquivalent:", ns("\r"));
	m1(gMain, "setToolTip:", ns(gKind == 1 ? "Asks your open programs to close, then restarts." : gKind == 2 ? "Asks your open programs to close, then logs out." : "Closes this window."));
	mBool(gLater, "setHidden:", gKind == 3);
	front();
}
static void leave(void) {
	if (gState == ST_DONE)                         /* after a stop the same run can still end: tell that then */
		answered(1);
	m1(m0(C("NSApplication"), "sharedApplication"), "terminate:", (id)0);
}
static void hideIt(void) {
	gHidden = 1;
	m1(gWin, "orderOut:", (id)0);
}
static void later(id self, SEL _c, id sender) {   /* Later, and Escape: while it works Escape hides */
	if (gState == ST_WORK) hideIt();
	else leave();
}
static void mainPressed(id self, SEL _c, id sender) {
	if (gState == ST_WORK) {
		hideIt();
		return;
	}
	if (gKind == 3) {
		leave();
		return;
	}
	if (gState == ST_DONE)
		answered(1);
	/* the system's own question comes now; open documents can still stop it */
	id as = m1(m0(C("NSAppleScript"), "alloc"), "initWithSource:", ns(gKind == 1 ?
		"tell application \"loginwindow\" to \xC2\xAB" "event aevtrrst\xC2\xBB" : "tell application \"loginwindow\" to \xC2\xAB" "event aevtlogo\xC2\xBB"));
	id r = ((id (*)(id, SEL, id *))objc_msgSend)(as, S("executeAndReturnError:"), (id *)0);
	m0(as, "release");
	if (!r)
		words(gText, gKind == 1 ? "Could not restart from here. Choose Restart\xE2\x80\xA6 from the Apple menu." :
			"Could not log out from here. Choose Log Out from the Apple menu.");
}
static BOOL shouldClose(id self, SEL _c, id w) {
	later(self, _c, 0);
	return 0;
}
static void tick(id self, SEL _c, id timer) {
	readFile();
	if (gP.sum != gSum) {
		gSum = gP.sum;
		gQuiet = 0;
	} else
		gQuiet++;
	if (!gP.id[0]) {
		if (gQuiet >= QUIET && (gState == ST_WAIT || gState == ST_WORK))   /* no run, or its file was taken away */
			m1(m0(C("NSApplication"), "sharedApplication"), "terminate:", (id)0);
		return;
	}
	if (gState == ST_DONE && gP.kind && !strcmp(gId, gP.id))
		return;
	put(gId, sizeof(gId), gP.id);
	if (gP.kind) {
		if (answered(0))                           /* told before */
			m1(m0(C("NSApplication"), "sharedApplication"), "terminate:", (id)0);
		else
			showEnd(0);
		return;
	}
	if (!gP.npid && gQuiet >= 1800)                /* no script gave its number and nothing new came for 30 minutes */
		m1(m0(C("NSApplication"), "sharedApplication"), "terminate:", (id)0);
	if (gState == ST_STOPPED && gQuiet)
		return;
	showWork();
	if (gQuiet >= QUIET && !working())
		showEnd(1);
}
static id menuItem(id menu, const char *title, const char *action, const char *key) {
	id it = m0(C("NSMenuItem"), "alloc");
	it = ((id (*)(id, SEL, id, SEL, id))objc_msgSend)(it, S("initWithTitle:action:keyEquivalent:"), ns(title), S(action), ns(key));
	m1(menu, "addItem:", it);
	m0(it, "release");
	return it;
}
static void mainMenu(id app) {
	id bar0 = m1(m0(C("NSMenu"), "alloc"), "initWithTitle:", ns(""));
	id appItem = menuItem(bar0, "", "noop:", "");
	id am = m1(m0(C("NSMenu"), "alloc"), "initWithTitle:", ns("Acer Setup"));
	menuItem(am, "About Acer Setup", "orderFrontStandardAboutPanel:", "");
	m1(am, "addItem:", m0(C("NSMenuItem"), "separatorItem"));
	menuItem(am, "Hide Acer Setup", "hide:", "h");
	((void (*)(id, SEL, unsigned long))objc_msgSend)(menuItem(am, "Hide Others", "hideOtherApplications:", "h"),
		S("setKeyEquivalentModifierMask:"), (1UL << 19) | (1UL << 20));   /* Option-Command-H */
	menuItem(am, "Show All", "unhideAllApplications:", "");
	m1(am, "addItem:", m0(C("NSMenuItem"), "separatorItem"));
	menuItem(am, "Quit Acer Setup", "terminate:", "q");
	m1(appItem, "setSubmenu:", am);
	m0(am, "release");
	id editItem = menuItem(bar0, "Edit", "noop:", "");
	id em = m1(m0(C("NSMenu"), "alloc"), "initWithTitle:", ns("Edit"));
	menuItem(em, "Copy", "copy:", "c");
	menuItem(em, "Select All", "selectAll:", "a");
	m1(editItem, "setSubmenu:", em);
	m0(em, "release");
	id winItem = menuItem(bar0, "Window", "noop:", "");
	id wm = m1(m0(C("NSMenu"), "alloc"), "initWithTitle:", ns("Window"));
	menuItem(wm, "Minimize", "performMiniaturize:", "m");
	menuItem(wm, "Close", "performClose:", "w");
	m1(wm, "addItem:", m0(C("NSMenuItem"), "separatorItem"));
	menuItem(wm, "Bring All to Front", "arrangeInFront:", "");
	m1(winItem, "setSubmenu:", wm);
	m1(app, "setWindowsMenu:", wm);
	m0(wm, "release");
	m1(app, "setMainMenu:", bar0);
#ifdef __i386__
	/* without a nib, 10.4 / 10.5 take the application menu only from setAppleMenu: */
	{
		id first = ((id (*)(id, SEL, long))objc_msgSend)(bar0, S("itemAtIndex:"), 0L);
		if (first && responds(app, "setAppleMenu:"))
			m1(app, "setAppleMenu:", m0(first, "submenu"));
	}
#endif
	m0(bar0, "release");
}
static BOOL yes(id self, SEL _c) { return 1; }
static void build(void) {
	Class f = newClass((Class)C("NSView"), "AcerSetupFlip");
	if (f) {
		addMethod(f, S("isFlipped"), (IMP)yes, "c@:");
		doneClass(f);
	}
	Class c = newClass((Class)C("NSObject"), "AcerSetupTarget");
	addMethod(c, S("tick:"), (IMP)tick, "v@:@");
	addMethod(c, S("later:"), (IMP)later, "v@:@");
	addMethod(c, S("mainPressed:"), (IMP)mainPressed, "v@:@");
	addMethod(c, S("windowShouldClose:"), (IMP)shouldClose, "c@:@");
	doneClass(c);
	gTarget = m0(m0(C("AcerSetupTarget"), "alloc"), "init");
	gWin = ((id (*)(id, SEL, NSRect, unsigned long, unsigned long, BOOL))objc_msgSend)(m0(C("NSWindow"), "alloc"),
		S("initWithContentRect:styleMask:backing:defer:"), R(0, 0, W, H), 1 | 2, 2, 0);
	mBool(gWin, "setReleasedWhenClosed:", 0);
	m1(gWin, "setTitle:", ns("Acer Setup"));
	uiThNoTabs(gWin);
	m1(gWin, "setDelegate:", gTarget);
	gView = mRect(m0(C("AcerSetupFlip"), "alloc"), "initWithFrame:", R(0, 0, W, H));
	m1(gWin, "setContentView:", gView);
	m0(gView, "release");
	id img = uiThAppPicture();
	if (img) {
		id iv = mRect(m0(C("NSImageView"), "alloc"), "initWithFrame:", R(20, 14, 64, 64));
		m1(iv, "setImage:", img);
		mLong(iv, "setImageScaling:", C("NSAnimationContext") ? 3 : 0);
		m1(gView, "addSubview:", iv);
		m0(iv, "release");
		m0(img, "release");
	}
	gHead = label(R(100, 14, W - 120, 24), "", 18.0, 1, 0);
	gSub = label(R(100, 40, W - 120, 30), "", 11.0, 0, grey(0.30));
	lastLineEllipsis(gSub);
	gBar = mRect(m0(C("NSProgressIndicator"), "alloc"), "initWithFrame:", R(20, 92, W - 40, 20));
	mLong(gBar, "setStyle:", 0);
	mDouble(gBar, "setMinValue:", 0.0);
	mDouble(gBar, "setMaxValue:", 100.0);
	m1(gView, "addSubview:", gBar);
	m0(gBar, "release");
	gText = label(R(20, 118, W - 40, 34), "", 13.0, 0, grey(0.15));
	lastLineEllipsis(gText);
	gList = mRect(m0(C("NSScrollView"), "alloc"), "initWithFrame:", R(20, 150, W - 40, HL - 150 - 60));
	mBool(gList, "setHasVerticalScroller:", 1);
	mLong(gList, "setBorderType:", 2);
	gListV = mRect(m0(C("NSTextView"), "alloc"), "initWithFrame:", R(0, 0, W - 60, HL - 150 - 60));
	mBool(gListV, "setEditable:", 0);
	((void (*)(id, SEL, NSSize))objc_msgSend)(gListV, S("setTextContainerInset:"), (NSSize){4, 6});
	mLong(gListV, "setAutoresizingMask:", 2);
	mBool(gListV, "setVerticallyResizable:", 1);
	mBool(gListV, "setHorizontallyResizable:", 0);
	((void (*)(id, SEL, NSSize))objc_msgSend)(gListV, S("setMaxSize:"), (NSSize){1e7, 1e7});
	mBool(m0(gListV, "textContainer"), "setWidthTracksTextView:", 1);
	m1(gList, "setDocumentView:", gListV);
	m0(gListV, "release");
	mBool(gList, "setHidden:", 1);
	m1(gView, "addSubview:", gList);
	m0(gList, "release");
	gLater = button(R(W - 16 - 110 - 100, H - 44, 100, 32), "Later", "later:");
	escTwin(gView, gLater);
	gMain = button(R(W - 16 - 110, H - 44, 110, 32), "Hide", "mainPressed:");
}
int main(int argc, char **argv, char **envp) {
	envClean(envp);
	id pool = m0(m0(C("NSAutoreleasePool"), "alloc"), "init");
	id app = m0(C("NSApplication"), "sharedApplication");
	mainMenu(app);
	build();
	m0(gWin, "center");
	uiCtlCompact(gView);
	uiThClipTree(gView);
	uiFitTree(gView);
	((id (*)(id, SEL, double, id, SEL, id, BOOL))objc_msgSend)(C("NSTimer"),
		S("scheduledTimerWithTimeInterval:target:selector:userInfo:repeats:"), 1.0, gTarget, S("tick:"), (id)0, 1);
	tick(0, 0, 0);
	m0(pool, "drain");
	m0(app, "run");
	return 0;
}
