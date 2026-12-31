/*
 * Collect Logs.app (1.0.0, 9 Dec 2026) - a small window in front of the collect-*.command log collectors, made like
 * Install Acer EFI and USB Installer Maker (on request).
 *
 * The window: a header (icon, title, subtitle), the choices (what to collect, where the file goes, Quick, Include
 * other installed systems), a progress bar with the current step under it, Show Log on the left and Collect on the
 * right (Stop while it runs, Show in Finder afterwards, with Collect Again beside it). What the collector prints goes
 * to its own log window (Window > Show Log, Command-L), as in the two installer apps.
 *
 * The collector contract (agreed with the script owner; the scripts live on the Mac, not in this tree):
 *   /Library/Application Support/Acer5920G/EFI-Installer/<name>.command, else this app's Resources/<name>.command
 *   (the four user kinds only: All Logs and Boot Logs run the installed copy alone, and only when no one but root can
 *   change it or a folder above it; the root shell checks that right before it starts the collector).
 *   It prints "@@STEP n/total plain words" before each step and "@@DONE <path>" or "@@FAIL <reason>" at the end;
 *   every other line is log text. EFI5920G_GUI=1: no prompts (a guided test prints each instruction as a step).
 *   Options: EFI5920G_LOG_QUICK=1 (boot logs, performance, Wi-Fi & Bluetooth, All Logs), EFI5920G_LOG_INCLUDE_OTHER=1
 *   or =0 (boot logs and All Logs only, always passed for those two; the scripts' default is 1),
 *   EFI5920G_LOG_DEST=<folder>. A plain "N s left" line is a countdown: shown under the step until the next @@ line.
 *   All Logs also prints "performance report: <path>" (its @@DONE is the boot-logs zip).
 *   An older collector without @@ lines still works: the bar runs without a percentage, the last line it printed is
 *   the current step, and its exit status says whether it worked.
 * All Logs and Boot Logs run as root ("do shell script ... with administrator privileges", as USB Installer Maker):
 * the root shell makes a private folder with mktemp -d (root's, 711: the user can open the files in it but not list,
 * add or swap them), starts the collector in the background with its output in that folder (out and exit belong to
 * the user, 600: no other account can read them) and writes its pid and exit status there; a 0.25 s timer reads them
 * while (and only while) a collection runs. Stop kills the collector and everything it started, by that pid, through
 * a second root shell. The other four kinds run as the user (they open the Trackpad pane and read the user's
 * preferences): the same command through /bin/sh without a password, the folder the user's (700), the collector in a
 * process group of its own (set -m), and Stop ends that group as the user.
 * This app never reads or adds log text of its own: the log window shows what the collector printed, nothing else.
 *
 * The pane preselects the kind: it writes Kind (0 - 5) into this app's preferences (org.acer5920g.collectlogs, both the
 * Intel and the Apple silicon copy) before it opens the app; "-kind N" on the command line does the same.
 *
 * Plain C on the Objective-C runtime like the other apps (no SDK): clang 18 + ld64.lld, hand-written .tbd stubs.
 * Intel app = i386 (../l32/buildapps32.sh, Mac OS X 10.4 / 10.5) + x86_64 (10.6 - 26); "Apple Silicon/" = arm64.
 * Nothing keeps the computer awake: no power assertions, and no timer unless a collection is running.
 */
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
extern FILE *popen(const char *cmd, const char *mode);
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
#include "../menubar/mon_notify.h"                /* Growl / Notification Center, only while the window is in the back */
#include "../menubar/mon_names.h"                 /* "this laptop" / "this Hackintosh" / "this PC"; a real Mac: "this Mac" */
#include "../common/ui_native.h"            /* acer-mac-ui-design: controls fit their text on every OS */
#include "ui_controls.h"                  /* ctl7f: big main button (11+), compact metrics (26) */
#include "../common/ui_tahoe.h"                 /* acer-tahoe1: Tahoe helpers, all runtime-gated */
#include "../common/ask7j.h"               /* logs18: sheets */
#include "../common/flavour7j.h"         /* ui7j: release or debug copy (-DACER_DEBUG=1, flavour/build_debug.sh) */
#include "../common/ui_anim.h"            /* ui7i: Window > Show Unavailable Options, rows that close up, native transitions */

static SEL S(const char *n) { return sel_registerName(n); }
static id C(const char *n) { return objc_getClass(n); }
static id m0(id o, const char *s) { return ((id (*)(id, SEL))objc_msgSend)(o, S(s)); }
static id m1(id o, const char *s, id a) { return ((id (*)(id, SEL, id))objc_msgSend)(o, S(s), a); }
static id m2(id o, const char *s, id a, id b) { return ((id (*)(id, SEL, id, id))objc_msgSend)(o, S(s), a, b); }
static id mRect(id o, const char *s, NSRect r) { return ((id (*)(id, SEL, NSRect))objc_msgSend)(o, S(s), r); }
static void mBool(id o, const char *s, BOOL b) { ((void (*)(id, SEL, BOOL))objc_msgSend)(o, S(s), b); }
static void mLong(id o, const char *s, long v) { ((void (*)(id, SEL, long))objc_msgSend)(o, S(s), v); }
static long mGetLong(id o, const char *s) { return ((long (*)(id, SEL))objc_msgSend)(o, S(s)); }
static BOOL mGetBool(id o, const char *s) { return ((BOOL (*)(id, SEL))objc_msgSend)(o, S(s)); }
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
static const char *utf8(id s) { return s ? ((const char *(*)(id, SEL))objc_msgSend)(s, S("UTF8String")) : ""; }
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

/* ---- the window: the two installer apps' header, margins and button frames, in a small window ---- */
#define W 500
#define H 292                                  /* + the small line under the step (countdown, a second file) */
#if defined(__arm64__) || defined(__aarch64__)
#define UI_RIGHT 2L                            /* NSRightTextAlignment, as in USB Installer Maker */
#else
#define UI_RIGHT 1L
#endif
#define COL2 286                               /* the second column: Save to, Include other installed systems */

static id gWin, gView, gTarget, gLogWin, gLogItem, gText;
static id gKindP, gKindInfo, gDestP, gQuick, gOther, gBar, gStep, gNote, gLogB, gGo, gAgain, gSub;
static id gCombo;                              /* ctl7f: 13+: NSComboButton in place of Collect while idle; 0 below */
static id gTimer;

/* ---- the kinds: the first six as in the pane (it passes their numbers), then VacuumTube (logs18) ---- */
#define NKIND 7
#define MAXK 10                                /* CLKinds */
static const char *kKind[MAXK] = {"All Logs", "Boot Logs", "Performance", "Wi-Fi & Bluetooth", "Media Keys Test",
	"Trackpad Test", "VacuumTube Logs"};
static const char *kScript[MAXK] = {"collect-all-logs", "collect-boot-logs", "collect-perf", "collect-radio-diag",
	"collect-mediakeys-test", "collect-trackpad-test", "collect-boot-logs"};
static const char *gOnly[MAXK] = {0, 0, 0, 0, 0, 0, "vacuumtube"};   /* logs18: EFI5920G_LOG_ONLY, a-z; CLKinds: Only */
static const char *kSays[MAXK] = {
	"Everything: up to 15 minutes. It asks for an administrator password.",
	"What happened while starting up. It asks for an administrator password.",
	"The performance report: 5 to 10 minutes.",
	"The Wi-Fi and Bluetooth state: radios, switches and pairing.",
	"Tests the lit media keys and scroll button. Follow the steps shown here.",
	"Tests the trackpad. The trackpad settings open; follow the steps shown here.",
	"VacuumTube\xE2\x80\x99s log, crashes, settings and playback, without video names."};
/* clplist7f: kinds from Info.plist CLKinds (gCust), else the six above */
static int gNK = NKIND, gCust, gQ[MAXK], gO[MAXK], gRt[MAXK];
static const char *gTip[MAXK];
static int quickApplies(int k) { return gCust ? k >= 0 && k < gNK && gQ[k] : k >= 0 && k <= 3; }          /* the guided tests wait for the user: nothing to skip */
static int otherApplies(int k) { return gCust ? k >= 0 && k < gNK && gO[k] : k == 0 || k == 1; }          /* only the boot logs exist per installed system */
static int asRoot(int k) { return gCust ? k >= 0 && k < gNK && gRt[k] : k == 0 || k == 1 || k == 6; }               /* dmesg, unmounted EFI partitions; the rest: the user */
static const char *const kQuickTip[4] = {
	"Leaves out the slowest checks and long lists. Finishes sooner, with a little less detail.",
	"Leaves out the long hardware and driver lists. Finishes sooner, with a little less detail.",
	"Leaves out the waiting, the idle check and the last part. Finishes sooner, less detail.",
	"Leaves out the full hardware report. Finishes sooner, with a little less detail."};
static int darwinMajor(void) {                 /* kern.osrelease: 8 = 10.4 ... 22 = macOS 13 */
	char r[32] = "";
	return mon_osrelease(r, sizeof(r)) == 0 ? atoi(r) : 0;   /* shots7f D (tiger-sysctl): uname() on 10.4 */
}
static void kindSays(int k, char *out, size_t n) {
	snprintf(out, n, "%s", kSays[k] && kSays[k][0] ? kSays[k] : "Gathers the logs for a bug report into one file.");
}

static const char *gSupport = "/Library/Application Support/Acer5920G/EFI-Installer";   /* clplist7f: CLSupportFolder */
static const char *gPermDomain = "org.acer5920g.monitor";   /* clpermdom: CLPermDomain */
static const char *gPrefDomain = "org.acer5920g.collectlogs";                          /* clplist7f: CLPrefDomain */
#define SUPPORT gSupport
#define PREF_DOMAIN gPrefDomain   /* both copies (Intel and Apple silicon) read the same domain */

/* real Mac or not, for "this Mac" / "this laptop": Apple silicon is a Mac; on Intel the EFI folder's own
   Extras/machine-kind.sh answers when it is installed, else OpenCore's NVRAM version says a hackintosh */
static int gNm = -1;
static const char *thisName(int lower) { return mon_this(gNm >= 0 ? gNm : MON_NM_HACK, lower); }
/* r1: a real Mac has no lit media keys: kind 4 is not in its pop-up. The kind numbers stay (the pane passes them), so
   the pop-up's row is not always the kind */
static int kindShown(int k) { return gCust || !(k == 4 && gNm == MON_NM_MAC); }
static int kindRow(int k) { return k - (k > 4 && !kindShown(4)); }
static int rowKind(int r) { return r + (r >= 4 && !kindShown(4)); }

static int shq(const char *in, char *out, size_t n) {   /* 0, or -1: it did not fit (never hand root a cut path) */
	size_t o = 0;
	if (n < 3) {
		if (n)
			out[0] = 0;
		return -1;
	}
	out[o++] = '\'';
	for (; *in && o + 6 < n; in++) {
		if (*in == '\'') {
			out[o++] = '\''; out[o++] = '\\'; out[o++] = '\''; out[o++] = '\'';
		} else
			out[o++] = *in;
	}
	out[o++] = '\'';
	out[o] = 0;
	return *in ? -1 : 0;
}
static void chomp(char *s) {
	size_t l = strlen(s);
	while (l && (s[l - 1] == '\n' || s[l - 1] == '\r'))
		s[--l] = 0;
}
static void utf8End(char *s) {                 /* a copy cut short in the middle of a character: without that end */
	size_t l = strlen(s), i = l;
	while (i && ((unsigned char)s[i - 1] & 0xC0) == 0x80)
		i--;
	if (!i)
		return;
	unsigned char c = (unsigned char)s[i - 1];
	size_t need = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
	if (l - (i - 1) < need)
		s[i - 1] = 0;
}
static const char *base(const char *p) { const char *s = strrchr(p, '/'); return s && s[1] ? s + 1 : p; }

/* ---- this app's preferences (Kind, Quick, IncludeOther, SaveTo) ---- */
static CFStringRef cfs(const char *s) { return CFStringCreateWithCString(0, s, kCFStringEncodingUTF8); }
static int prefInt(const char *key, int lo, int hi, int def) {
	CFStringRef k = cfs(key), a = cfs(PREF_DOMAIN);
	int v = def;
	if (k && a) {
		CFTypeRef n = CFPreferencesCopyAppValue(k, a);
		int x;
		if (n && CFGetTypeID(n) == CFNumberGetTypeID() && CFNumberGetValue((CFNumberRef)n, kCFNumberSInt32Type, &x) &&
		    x >= lo && x <= hi)
			v = x;
		if (n) CFRelease(n);
	}
	if (k) CFRelease(k);
	if (a) CFRelease(a);
	return v;
}
static void prefSetInt(const char *key, int v) {
	CFStringRef k = cfs(key), a = cfs(PREF_DOMAIN);
	CFNumberRef n = CFNumberCreate(0, kCFNumberSInt32Type, &v);
	if (k && a && n) {
		CFPreferencesSetAppValue(k, n, a);
		CFPreferencesAppSynchronize(a);
	}
	if (n) CFRelease(n);
	if (k) CFRelease(k);
	if (a) CFRelease(a);
}
static void prefStr(const char *key, char *out, size_t n) {
	CFStringRef k = cfs(key), a = cfs(PREF_DOMAIN);
	out[0] = 0;
	if (k && a) {
		CFTypeRef v = CFPreferencesCopyAppValue(k, a);
		if (v && CFGetTypeID(v) == CFStringGetTypeID() && !CFStringGetCString((CFStringRef)v, out, (CFIndex)n, kCFStringEncodingUTF8))
			out[0] = 0;
		if (v) CFRelease(v);
	}
	if (k) CFRelease(k);
	if (a) CFRelease(a);
}
static void prefSetStr(const char *key, const char *s) {
	CFStringRef k = cfs(key), a = cfs(PREF_DOMAIN), v = cfs(s);
	if (k && a && v) {
		CFPreferencesSetAppValue(k, v, a);
		CFPreferencesAppSynchronize(a);
	}
	if (v) CFRelease(v);
	if (k) CFRelease(k);
	if (a) CFRelease(a);
}
static void prefReload(void) {                 /* another process (the pane) may have written Kind */
	CFStringRef a = cfs(PREF_DOMAIN);
	if (a) {
		CFPreferencesAppSynchronize(a);
		CFRelease(a);
	}
}

/* ---- where each collector is: the installed copy first, then (user kinds only) the one inside this app ---- */
static int gOwn;                               /* c7d: root runs a checked copy of the app's own files (cpall) */
static int ownKind(int k);
static char gInstSrc[1200];                    /* clselfinst7f: the app's own copy the root shell installs first */
static int sameFile(const char *a, const char *b) {   /* 1 when both read the same, byte for byte */
	FILE *f = fopen(a, "r"), *g = fopen(b, "r");
	int same = f && g;
	char x[4096], y[4096];
	while (same) {                                 /* line by line (fgets: the stubs have no fread); scripts hold no NUL */
		char *i = fgets(x, sizeof(x), f), *j = fgets(y, sizeof(y), g);
		if (!i || !j) {
			same = !i && !j;
			break;
		}
		same = !strcmp(x, y);
	}
	if (f) fclose(f);
	if (g) fclose(g);
	return same;
}
static int scriptFor(int k, char *out, size_t n) {
	char p[1200];
	out[0] = 0;
	gInstSrc[0] = 0;
	gOwn = 0;
	if (k < 0 || k >= gNK)
		return 0;
	snprintf(p, sizeof(p), "%s/%s.command", SUPPORT, kScript[k]);
	char q[1200];                                  /* root kinds never run the app's copy: the root shell installs it */
	snprintf(q, sizeof(q), "%s/%s.command", utf8(m0(m0(C("NSBundle"), "mainBundle"), "resourcePath")), kScript[k]);
	int hp = access(p, 0) == 0, hq = access(q, 0) == 0;
	if (hq && (!asRoot(k) || (gOwn = ownKind(k)) == 1)) {   /* no password: always the app's own, it fits the app */
		gOwn = asRoot(k);
		snprintf(out, n, "%s", q);
		return 1;
	}
	if (gOwn < 0) {                                /* a listed kind root never installs from the app: the installed set or none */
		gOwn = 0;
		snprintf(out, n, "%s", p);
		return hp;
	}
	if (hp && !(asRoot(k) && hq && !sameFile(p, q))) {   /* a different copy in the app (a newer build) is installed */
		snprintf(out, n, "%s", p);
		return 1;
	}
	if (!hq)
		return 0;
	if (asRoot(k)) {
		snprintf(gInstSrc, sizeof(gInstSrc), "%s", q);
		snprintf(out, n, "%s", p);                 /* the installed path: chk checks it after the install */
		return 1;
	}
	snprintf(out, n, "%s", q);
	return 1;
}
/* Root kinds: $f (the installed collector) is run as root only when no one but root can change it or a folder above
   it. ls -ldn (BSD ls on 10.4 - 26, GNU ls in the Linux test): owner 0; the file a regular file, not group or other
   writable; each folder up to / a folder, not group or other writable unless sticky (an entry root owns cannot then be
   renamed or removed); a link anywhere fails. An ACL (+ or @ after the mode) that allows any kind of change: refused.
   The pipe ends in ( ): exit leaves only that subshell in every /bin/sh (zsh runs a last { } in the shell itself).
   chk prints why not (missing, file, dir <folder>) and fails. It runs as the user first, to say so before the
   password, and again in the root shell right before the collector starts: that is the check that counts. */
#define SAFE_SH "ck() { [ \"$1\" = / ] && [ -n \"$RFU\" ] && rfq && return 0; ck0 \"$1\" \"$2\" \"$3\"; }; " \
	/* rootfix1: RFU is set only in the user check; the root shell clears it (see rfFns) */ \
	"ck0() { /bin/ls -ldn \"$1\" 2>/dev/null | ( read m n u r || exit 2; [ \"$u\" = 0 ] || exit 1; " \
	"case \"$m\" in $2|$3) ;; *) exit 1;; esac; case \"$m\" in \?\?\?\?\?\?\?\?\?\?[+@]*) /bin/ls -lde \"$1\" 2>/dev/null | " \
	"/usr/bin/grep -Eq '^ *[0-9]+: .* allow .*(write|append|add_|delete|chown|security)' && exit 1;; esac; exit 0 ); }; " \
	"chk() { ck \"$f\" '-\?\?\?\?-\?\?-*' '-\?\?\?\?-\?\?-*'; case $? in 0) ;; 2) echo missing; return 1;; *) echo file; return 1;; " \
	"esac; p=$f; while [ \"$p\" != / ]; do p=${p%/*}; [ -n \"$p\" ] || p=/; ck \"$p\" 'd\?\?\?\?-\?\?-*' 'd\?\?\?\?\?\?\?\?[tT]*' || " \
	"{ echo \"dir $p\"; return 1; }; done; }; "
/* leo7b (10.5.8 screenshot: All Logs "Not started: the folder Application Support can be changed without an administrator
   password"): Leopard ships /Library/Application Support root:admin drwxrwxr-x, so chk fails there for every root kind,
   and any administrator could swap the folders below it. On Darwin 9 only, and only when chk's answer is that one folder
   and it is exactly root, group admin (80), drwxrwxr-x, no ACL (lk), with the collector and every other folder up to /
   still passing ck (lax), the root shell does not run the collector where it is: it copies the collector and the files
   it runs (the list below) into a fresh root-only folder (mktemp -d, 700, inside the run's root folder), checks every
   copy's md5 against this list, runs the copy, and removes the folder when the run ends (trap in the waiting shell).
   No other folder or OS is loosened and nothing is chmod-ed. The list is built in: collector_md5.h, made by the builder
   from the collectors that ship (mkcollectormd5.sh); without it (or when it does not name this kind's collector) lax
   always fails and 10.5 stays "Not started" as before. The user's check before the password does the same (hv: md5 of
   the installed files) to say "does not match" before asking. */
#if defined(__has_include)
#if __has_include("collector_md5.h")
#include "collector_md5.h"
#endif
#endif
#ifndef COLLECTOR_MD5
#define COLLECTOR_MD5 {0, 0}
#endif
static const char *const kMd5[][2] = { COLLECTOR_MD5 };
static int md5Ok(const char *rel, const char *h) {   /* a plain relative name and 32 lowercase hex digits */
	if (!rel || !h || !rel[0] || rel[0] == '/' || strstr(rel, "..") || strlen(rel) > 200 || strlen(h) != 32)
		return 0;
	for (const char *p = rel; *p; p++)
		if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') || *p == '.' || *p == '-' ||
			*p == '_' || *p == '/'))
			return 0;
	for (const char *p = h; *p; p++)
		if (!((*p >= '0' && *p <= '9') || (*p >= 'a' && *p <= 'f')))
			return 0;
	return 1;
}
/* c7d (opened from the disk image, or beside an older or half-installed set): 1 when the app holds every file of the list
   and the installed set is not the same one; -1 a kind of the list, but not so; 0 not in the list. All Logs runs its neighbours, so one file alone is never enough. Root then
   copies the app's files into its own 700 folder, checks each copy's md5 and runs that copy: nothing is installed. */
static int ownKind(int k) {
	char name[120], a[1200], b[1200];
	const char *res = utf8(m0(m0(C("NSBundle"), "mainBundle"), "resourcePath"));
	int have = 0, same = 1, all = 1;
	snprintf(name, sizeof(name), "%s.command", kScript[k]);
	for (int i = 0; i < (int)(sizeof(kMd5) / sizeof(kMd5[0])); i++) {
		if (!kMd5[i][0])
			continue;
		if (!strcmp(kMd5[i][0], name))
			have = 1;
		snprintf(a, sizeof(a), "%s/%s", res, kMd5[i][0]);
		snprintf(b, sizeof(b), "%s/%s", SUPPORT, kMd5[i][0]);
		all = all && access(a, 0) == 0;
		same = same && access(b, 0) == 0 && sameFile(a, b);
	}
	return !have ? 0 : all && !same ? 1 : -1;
}
#define LAX_NO "lax() { return 1; }; "
/* the shell functions lk, lax, hv (user check) and cpall (root: copy, verify, f = the copy) for kind k, after SAFE_SH */
static void laxFns(int k, char *o, size_t n) {
	char name[120];
	int nm = (int)(sizeof(kMd5) / sizeof(kMd5[0])), have = 0, len;
	snprintf(name, sizeof(name), "%s.command", kScript[k]);
	for (int i = 0; i < nm; i++) {
		if (!kMd5[i][0])
			continue;
		if (!md5Ok(kMd5[i][0], kMd5[i][1])) {
			snprintf(o, n, LAX_NO);
			return;
		}
		if (!strcmp(kMd5[i][0], name))
			have = 1;
	}
	if (!have || !asRoot(k)) {
		snprintf(o, n, LAX_NO);
		return;
	}
	len = snprintf(o, n, "lk() { /bin/ls -ldn \"$1\" 2>/dev/null | ( read m n u g r || exit 1; [ \"$u\" = 0 ] && [ \"$g\" = 80 ] || "
		"exit 1; case \"$m\" in drwxrwxr-x) exit 0;; drwxrwxr-x@) /bin/ls -lde \"$1\" 2>/dev/null | "
		"/usr/bin/grep -Eq '^ *[0-9]+: ' && exit 1; exit 0;; esac; exit 1 ); }; "
		"lax() { [ \"$w\" = \"dir /Library/Application Support\" ] || "
		"return 1; lk \"/Library/Application Support\" || return 1; ck \"$f\" '-\?\?\?\?-\?\?-*' '-\?\?\?\?-\?\?-*' || return 1; "
		"p=$f; while [ \"$p\" != / ]; do p=${p%%/*}; [ -n \"$p\" ] || p=/; [ \"$p\" = \"/Library/Application Support\" ] || "
		"ck \"$p\" 'd\?\?\?\?-\?\?-*' 'd\?\?\?\?\?\?\?\?[tT]*' || return 1; done; }; "
		"hc() { [ \"$(/sbin/md5 -q \"$h/$1\" 2>/dev/null)\" = \"$2\" ]; }; "
		"cpv() { case \"$1\" in */*) /bin/mkdir -p \"$t/${1%%/*}\" || return 1;; esac; /bin/cp \"$h/$1\" \"$t/$1\" 2>/dev/null && "
		"[ \"$(/sbin/md5 -q \"$t/$1\" 2>/dev/null)\" = \"$2\" ]; }; "
		"hv() { h=${f%%/*}; :");
	for (int i = 0; i < nm && len > 0 && (size_t)len < n; i++)
		if (kMd5[i][0])
			len += snprintf(o + len, n - len, " && hc '%s' '%s'", kMd5[i][0], kMd5[i][1]);
	if (len > 0 && (size_t)len < n)
		len += snprintf(o + len, n - len, " || { w=hash; return 1; }; }; cpall() { h=${f%%/*}; "
			"t=$(/usr/bin/mktemp -d \"$d/c.XXXXXXXX\") && /bin/chmod 700 \"$t\" && t=$t/a/b && /bin/mkdir -p \"$t\"");
	/* c7e: a/b, because the collectors look for neighbours up to two folders above themselves: that must not be /tmp */
	for (int i = 0; i < nm && len > 0 && (size_t)len < n; i++)
		if (kMd5[i][0])
			len += snprintf(o + len, n - len, " && cpv '%s' '%s'", kMd5[i][0], kMd5[i][1]);
	if (len > 0 && (size_t)len < n)
		len += snprintf(o + len, n - len, " && f=\"$t/%s\" && { /usr/bin/find \"$t\" -type f "
			"-exec /usr/bin/xattr -d com.apple.quarantine {} ';' > /dev/null 2>&1; :; }; }; ", name);
	if (len <= 0 || (size_t)len >= n)                  /* never a list cut short */
		snprintf(o, n, LAX_NO);
}
/* rootfix1 (17 Dec 2026, 10.9.5: "the folder / can be changed without an administrator password"): 10.4 - 10.10 ship /
   as root:admin drwxrwxr-t (1775, what Repair Permissions restores); third-party packages often reset it to drwxrwxr-x.
   RFU= first: the root shell never takes RFU from the environment. rfq: / is root's, no ACL (+), not sticky. rf (root
   only, after the password, only when / fails ck0): restore root:admin 1775 on / and log it; chk runs after it and only
   that answer counts. Darwin 15+ (SIP): rfq and rf always fail, nothing changes. */
static void rfFns(char *o, size_t n) {
	int dm = darwinMajor();
	if (dm < 8 || dm > 14) {
		snprintf(o, n, "RFU=; rfq() { return 1; }; rf() { return 1; }; ");
		return;
	}
	snprintf(o, n, "RFU=; rfq() { /bin/ls -ldn / 2>/dev/null | ( read m n u r || exit 1; [ \"$u\" = 0 ] || exit 1; "
		"case \"$m\" in d\?\?\?\?\?\?\?\?[x-]|d\?\?\?\?\?\?\?\?[x-]@) exit 0;; esac; exit 1 ); }; "
		"rf() { ck0 / 'd\?\?\?\?-\?\?-*' 'd\?\?\?\?\?\?\?\?[tT]*' && return 0; rfq || return 1; rfo=$(/bin/ls -ldn / 2>/dev/null); "
		"/usr/bin/chgrp 80 / && /bin/chmod 1775 / || return 1; /bin/mkdir -p /Library/Logs/Acer5920G 2>/dev/null && "
		"[ ! -h /Library/Logs/Acer5920G ] && [ ! -h /Library/Logs/Acer5920G/root-folder-repair.log ] && echo \"$(/bin/date) Collect Logs: / set back to Apple's root:admin drwxrwxr-t (it was: $rfo)\" >> "
		"/Library/Logs/Acer5920G/root-folder-repair.log 2>/dev/null; return 0; }; ");
}
static int runUser(const char *cmd, char *out, size_t n);
/* The root shell ("do shell script ... with administrator privileges") gets this process's environment, which any
   process of this user can set (launchctl setenv, ~/.MacOSX/environment.plist). What /bin/sh or a tool in the root
   command would take as code or as a changed meaning is blanked in place ("_="), first thing in main: a function in a
   variable (BASH_FUNC_*, or a value "() {": Shellshock in 10.4's bash 2.05b), BASH_ENV, ENV, SHELLOPTS (+ PS4),
   GREP_OPTIONS (the ACL check), DYLD_* and the like. The collector itself runs under env -i with only what it is given. */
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
static void unsafeSay(const char *why, int k, char *m, size_t n) {   /* chk's answer, in words */
	if (!strncmp(why, "dir ", 4))
		snprintf(m, n, "Not started: the folder %s can be changed without a password. Choose another kind, and mention this in "
			"the bug report.", base(why + 4));
	else if (!strcmp(why, "hash") && gOwn)
		snprintf(m, n, "Not started: the %s collector in this copy of Collect Logs is damaged. Use a new copy of the app.",
			kKind[k]);
	else if (!strcmp(why, "hash"))               /* leo7b: the 10.5 copy did not match the list built into the app */
		snprintf(m, n, "Not started: the installed %s files do not match this copy of Collect Logs. Open Collect Logs from "
			"the new EFI download.", kKind[k]);
	else if (!strcmp(why, "install"))            /* clselfinst7f */
		snprintf(m, n, "Not started: %s could not be set up on %s. Try again, or choose another kind.", kKind[k], thisName(1));
	else if (!strcmp(why, "missing"))
		snprintf(m, n, "Not started: %s is not installed on %s. Open Collect Logs from the new EFI download.", kKind[k],
			thisName(1));
	else
		snprintf(m, n, "Not started: the %s collector can be changed without a password. Choose another kind, and mention this "
			"in the bug report.", kKind[k]);
}
static int unsafe(const char *script, int k, char *m, size_t n) {   /* as the user: 1 and m when chk says no */
	char qs[1300], cmd[9000], r[300], lx[5000], rq[1000];
	if (shq(script, qs, sizeof(qs)))
		return 0;
	laxFns(k, lx, sizeof(lx));                     /* leo7b: 10.5's Application Support (see LAX above) */
	rfFns(rq, sizeof(rq));                         /* rootfix1: / lost its sticky bit (10.4 - 10.10): root mends it */
	/* leo7b: SAFE_SH as an argument, not in the format: the % of its ${p%/...} is not a conversion (BSD printf drops it) */
	snprintf(cmd, sizeof(cmd), "f=%s; %s%s%sRFU=1; w=$(chk) || { lax && hv; } || { echo \"UNSAFE $w\"; exit 0; }; echo OK", qs,
		SAFE_SH, lx, rq);
	if (runUser(cmd, r, sizeof(r)) != 0)
		return 0;                                  /* it did not run: the root shell's own check still counts */
	chomp(r);
	if (strncmp(r, "UNSAFE ", 7))
		return 0;
	unsafeSay(r + 7, k, m, n);
	return 1;
}
static int anyScript(void) {
	char p[1200];
	for (int k = 0; k < gNK; k++)
		if (scriptFor(k, p, sizeof(p)))
			return 1;
	return 0;
}

/* ---- views ---- */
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
static void oneLine(id t, long mode) {         /* one line, a longer text ends in an ellipsis (NSCell, 10.4+) */
	id c = m0(t, "cell");
	mBool(c, "setWraps:", 0);
	mLong(c, "setLineBreakMode:", mode);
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
static id checkbox(NSRect r, const char *title, const char *action) {   /* a small check box (secondary options) */
	id b = mRect(m0(C("NSButton"), "alloc"), "initWithFrame:", r);
	mLong(b, "setButtonType:", 3);             /* NSSwitchButton */
	m1(b, "setTitle:", ns(title));
	mLong(m0(b, "cell"), "setControlSize:", 1);   /* NSSmallControlSize */
	m1(b, "setFont:", font(11.0, 0));
	m1(b, "setTarget:", gTarget);
	mSel(b, "setAction:", S(action));
	m1(gView, "addSubview:", b);
	m0(b, "release");
	return b;
}
static id popup(NSRect r, const char *action) {
	id p = ((id (*)(id, SEL, NSRect, BOOL))objc_msgSend)(m0(C("NSPopUpButton"), "alloc"), S("initWithFrame:pullsDown:"), r, 0);
	m1(p, "setFont:", font(13.0, 0));
	m1(p, "setTarget:", gTarget);
	mSel(p, "setAction:", S(action));
	m1(gView, "addSubview:", p);
	m0(p, "release");
	return p;
}
static void addItem(id p, const char *title) {  /* an item under a title no other has, named afterwards (no dedupe) */
	char tmp[24];
	snprintf(tmp, sizeof(tmp), "\x01%ld", mGetLong(p, "numberOfItems"));
	m1(p, "addItemWithTitle:", ns(tmp));
	m1(m0(p, "lastItem"), "setTitle:", ns(title));
}
static void scrollEnd(id tv) {                 /* scrollToEndOfDocument: is 10.6+ */
	typedef struct { unsigned long location, length; } NSRange;
	if (responds(tv, "scrollToEndOfDocument:"))
		m1(tv, "scrollToEndOfDocument:", (id)0);
	else
		((void (*)(id, SEL, NSRange))objc_msgSend)(tv, S("scrollRangeToVisible:"),
			(NSRange){(unsigned long)mGetLong(m0(tv, "textStorage"), "length"), 0});
}
static void setText(id f, const char *t) { m1(f, "setStringValue:", ns(t)); }
static void sayTip(id f, const char *t) {      /* r1: the whole text as the tooltip too: the line can be cut */
	setText(f, t);
	m1(f, "setToolTip:", t[0] ? ns(t) : 0);
}
static void say(const char *t) { sayTip(gStep, t); }
static void note(const char *t) { sayTip(gNote, t); }   /* the small line under the step */
/* "@@NOTE <text>": up to three lines under the small line, from when it comes until the next collection. The window grows
   downwards for it and shrinks again, so without one nothing looks different */
#define INFO_H 50
static id gInfo;
static int gInfoOn;
static void down(id v, CGFloat d) {
	NSRect f;
	if (!v)
		return;
	GET_RECT(&f, v, "frame");
	f.origin.y += d;
	((void (*)(id, SEL, NSRect))objc_msgSend)(v, S("setFrame:"), f);
}
static void info(const char *t) {
	int on = t[0] != 0;
	NSRect f;
	if (on && !gInfo) {
		GET_RECT(&f, gNote, "frame");
		gInfo = label(R(f.origin.x, f.origin.y + f.size.height + 4, f.size.width, INFO_H - 6), "", 11.0, 0, grey(0.42));
		lastLineEllipsis(gInfo);
	}
	if (on) {
		setText(gInfo, t);
		m1(gInfo, "setToolTip:", ns(t));
	}
	if (on == gInfoOn)
		return;
	gInfoOn = on;
	CGFloat d = on ? INFO_H : -INFO_H;
	mBool(gInfo, "setHidden:", !on);
	GET_RECT(&f, gWin, "frame");                   /* the top edge stays where it is */
	f.origin.y -= d;
	f.size.height += d;
	((void (*)(id, SEL, NSRect, BOOL))objc_msgSend)(gWin, S("setFrame:display:"), f, 1);
	down(gLogB, d);
	down(gAgain, d);
	down(gGo, d);
	                                               /* gCombo stays hidden while there is one (refresh) */
}
static id gTextAttrs;
static id textAttrs(void) {
	if (!gTextAttrs) {
		id keys[2] = {ns("NSFont"), ns("NSColor")};
		id vals[2] = {mFloat(C("NSFont"), "userFixedPitchFontOfSize:", 10.0), grey(0.10)};
		gTextAttrs = ((id (*)(id, SEL, const id *, const id *, unsigned long))objc_msgSend)(C("NSDictionary"),
			S("dictionaryWithObjects:forKeys:count:"), vals, keys, 2UL);
		m0(gTextAttrs, "retain");
	}
	return gTextAttrs;
}
static void textSet(const char *t) {
	id as = m2(m0(C("NSAttributedString"), "alloc"), "initWithString:attributes:", ns(t), textAttrs());
	m1(m0(gText, "textStorage"), "setAttributedString:", as);
	m0(as, "release");
}
static void textAdd(const char *t) {
	id as = m2(m0(C("NSAttributedString"), "alloc"), "initWithString:attributes:", ns(t), textAttrs());
	m1(m0(gText, "textStorage"), "appendAttributedString:", as);
	m0(as, "release");
	scrollEnd(gText);
}
static void bar(double pct, int busy) {
	mBool(gBar, "setHidden:", !busy && pct <= 0);   /* r1: no empty bar at rest, as Install Acer EFI */
	mBool(gBar, "setIndeterminate:", busy);
	if (busy)
		m1(gBar, "startAnimation:", (id)0);
	else {
		m1(gBar, "stopAnimation:", (id)0);
		mDouble(gBar, "setDoubleValue:", pct);
	}
}

/* ---- the choices ---- */
enum { ST_IDLE, ST_RUN, ST_DONE, ST_FAIL };
static int gState, gStopping, gKind;
static int gRootWait, gRootFor;               /* async root (rootLaunch): gRootFor 1 the start, 2 Stop is waiting */
static char gDest[1024], gDesktop[1024];        /* ui7m-c3: gDesktop is the default folder: ~/Downloads (else the Desktop) */
static int gDefDl;                              /* ui7m-c3: the default folder is Downloads */
static int gDestCustom;                        /* the Save To pop-up's first item is gDest (not the Desktop) */
static int selIndex(id p) { return (int)mGetLong(p, "indexOfSelectedItem"); }
static int isDesktop(const char *p) { return !strcmp(p, gDesktop); }
static void folderWords(const char *p, char *out, size_t n) {   /* "on the Desktop", "in Bug Reports" */
	if (isDesktop(p))
		snprintf(out, n, gDefDl == 2 ? "in Shared" : gDefDl ? "in Downloads" : "on the Desktop");
	else
		snprintf(out, n, "in %s", base(p));
}
static void fillDest(void) {                   /* [chosen folder,] Desktop, -, Other... */
	m0(gDestP, "removeAllItems");
	gDestCustom = !isDesktop(gDest);
	if (gDestCustom)
		addItem(gDestP, base(gDest));
	addItem(gDestP, gDefDl == 2 ? "Shared" : gDefDl ? "Downloads" : "Desktop");
	m1(m0(gDestP, "menu"), "addItem:", m0(C("NSMenuItem"), "separatorItem"));
	addItem(gDestP, "Other\xE2\x80\xA6");
	mLong(gDestP, "selectItemAtIndex:", 0);
	char t[1100];
	snprintf(t, sizeof(t), "Where the file goes: %s", gDest);
	m1(gDestP, "setToolTip:", ns(gDestCustom || gDefDl == 2 ? t : gDefDl ? "Where the file goes. Downloads is the default: the Desktop can be in iCloud." :
		"Where the file goes. The Desktop is the easiest place to find it."));
}
static void hintIdle(void);
static void setKind(int k);
static int gKindPending;                       /* the pane asked for a kind while a collection ran: taken when it ends */
static void refresh(void) {
	char p[1200];
	if (gKindPending && gState != ST_RUN) {
		gKindPending = 0;
		prefReload();
		setKind(prefInt("Kind", 0, gNK - 1, gKind));
	}
	int run = gState == ST_RUN, k = gKind, have = scriptFor(k, p, sizeof(p));
	{
		char says[300];
		kindSays(k, says, sizeof(says));
		setText(gKindInfo, says);
	}
	mLong(gQuick, "setState:", quickApplies(k) ? prefInt("Quick", 0, 1, 0) : 0);   /* a box that does not apply: unticked */
	mLong(gOther, "setState:", otherApplies(k) ? prefInt("IncludeOther", 0, 1, 1) : 0);   /* the scripts' default: on */
	mBool(gKindP, "setEnabled:", !run);
	mBool(gDestP, "setEnabled:", !run);
	mBool(gQuick, "setEnabled:", !run && quickApplies(k));
	mBool(gOther, "setEnabled:", !run && otherApplies(k));
	m1(gQuick, "setToolTip:", ns(quickApplies(k) ? (gCust ? gTip[k] : kQuickTip[k]) : "Not for the guided tests: they wait for you, so there is "
		"nothing to skip."));
	{
		char t[300];
		if (otherApplies(k))
			snprintf(t, sizeof(t), "Also gathers the logs of the other Mac OS X / macOS systems installed on %s\xE2\x80\x99s disks.",
				thisName(1));
		else
			snprintf(t, sizeof(t), "Only for All Logs and Boot Logs: the other kinds look at the system that is running now.");
		m1(gOther, "setToolTip:", ns(t));
	}
	const char *gt = run ? "Stop" : gState == ST_DONE ? "Show in Finder" : "Collect";
	m1(gGo, "setTitle:", ns(gt));
	uiFit(gGo);
	m1(gGo, "setKeyEquivalent:", ns(run ? "" : "\r"));   /* Return never stops a collection */
	mBool(gGo, "setEnabled:", run ? !gStopping && !gRootWait : !gRootWait && (gState == ST_DONE || have));
	m1(gGo, "setToolTip:", ns(run ? "Stops the collection. Nothing more is gathered." : gState == ST_DONE ? "Shows the "
		"collected file in the Finder, ready to attach to a bug report." : asRoot(k) ? "Puts the chosen logs into one file. Asks for an administrator password. Nothing is sent." :
		"Puts the chosen logs into one file. No password needed. Nothing is sent anywhere."));
	mBool(gAgain, "setHidden:", gState != ST_DONE);
	if (gCombo) {                                  /* ctl7f: idle: the combo button collects; Stop / Show in Finder: gGo */
		int idle = !run && gState != ST_DONE && !gInfoOn;   /* with a note on screen: the plain button, which moved down */
		mBool(gCombo, "setHidden:", !idle);           /* sel-ok: NSComboButton (13+, made only there) is an NSControl: NSView setHidden: 10.3 */
		mBool(gGo, "setHidden:", idle);
		mBool(gCombo, "setEnabled:", !gRootWait && have);   /* sel-ok: NSComboButton is an NSControl (setEnabled: 10.0) */
		m1(gCombo, "setToolTip:", m0(gGo, "toolTip"));   /* sel-ok: NSComboButton is an NSView (setToolTip: 10.0) */
	}
	uiAvailWindowSync(gWin ? m0(gWin, "contentView") : 0, run);   /* ui7i */
}
static void hintIdle(void) {
	char p[1200], m[1400];
	char w[200] = "";                              /* ui7m-c: where it looked: in the tooltip, never cut off on screen */
	if (!anyScript()) {
		snprintf(m, sizeof(m), "This copy of Collect Logs is missing its log collectors. Open Collect Logs from the "
			"new EFI download.");
		snprintf(w, sizeof(w), "Looked in the installed support folder and inside this app.");
	} else if (!scriptFor(gKind, p, sizeof(p))) {
		snprintf(m, sizeof(m), "%s is not in this copy of Collect Logs. Choose another kind, or open Collect Logs from "
			"the new EFI download.", kKind[gKind]);
		snprintf(w, sizeof(w), "Looked for %s in the installed support folder%s.", kKind[gKind], asRoot(gKind) ? "" :
			" and inside this app");
	} else
		snprintf(m, sizeof(m), "Nothing is sent anywhere.");
	say(m);
	if (w[0])
		m1(gStep, "setToolTip:", ns(w));
}
static void toIdle(void) {                     /* a choice changed after a collection: ready for the next one */
	if (gState == ST_RUN)
		return;
	bar(0, 0);
	gState = ST_IDLE;
	hintIdle();
	note("");
	info("");
	refresh();
}
static void setKind(int k) {
	gKind = k >= 0 && k < gNK && kindShown(k) ? k : 0;
	mLong(gKindP, "selectItemAtIndex:", kindRow(gKind));
}
static void kindPicked(id self, SEL _c, id sender) {
	int k = rowKind(selIndex(gKindP));
	if (k < 0 || k >= gNK)
		return;
	gKind = k;
	prefSetInt("Kind", k);
	toIdle();
}
static void optPicked(id self, SEL _c, id sender) {   /* a box that does not apply keeps the choice saved for later */
	if (quickApplies(gKind))
		prefSetInt("Quick", (int)mGetLong(gQuick, "state") == 1);
	if (otherApplies(gKind))
		prefSetInt("IncludeOther", (int)mGetLong(gOther, "state") == 1);
	toIdle();
}
static void destPicked(id self, SEL _c, id sender) {
	long i = selIndex(gDestP), n = mGetLong(gDestP, "numberOfItems");
	if (i == n - 1) {                              /* Other... */
		id op = m0(C("NSOpenPanel"), "openPanel");
		mBool(op, "setCanChooseFiles:", 0);
		mBool(op, "setCanChooseDirectories:", 1);
		mBool(op, "setCanCreateDirectories:", 1);
		mBool(op, "setAllowsMultipleSelection:", 0);
		m1(op, "setPrompt:", ns("Choose"));
		m1(op, "setMessage:", ns("Choose the folder the collected file goes to."));
		if (mGetLong(op, "runModal") == 1) {
			id u = m0(m0(op, "URLs"), "lastObject");
			const char *p = u ? utf8(m0(u, "path")) : "";
			if (p[0] && strlen(p) < sizeof(gDest) - 64) {
				snprintf(gDest, sizeof(gDest), "%s", p);
				prefSetStr("SaveTo", gDest);
			}
		}
	} else if (gDestCustom && i == 1) {           /* the default folder (ui7m-c3: Downloads) */
		snprintf(gDest, sizeof(gDest), "%s", gDesktop);
		prefSetStr("SaveTo", "");
	} else
		return;                                    /* the folder that was chosen already */
	fillDest();
	toIdle();
}

/* ---- running the collector as root ---- */
/* async root (on request; a 10.10 spin report): NSAppleScript's "do shell script ... with
   administrator privileges" held the main run loop for as long as the password dialog was up, and NSAppleScript is not
   safe off the main thread on 10.4 / 10.5. Now /usr/bin/osascript (10.4+) runs the same AppleScript as a background
   process: rootLaunch writes the source to s.applescript in a private mkdtemp folder (0700) and a background shell
   (ROOT_SH) runs osascript on that file; the tick: timer calls rootPoll, which tells how it ended: 0, -128 (User
   canceled: "(-128)" in osascript's stderr) or -1. While it waits, the window stays usable and nothing new starts.
   The source is ASCII only (rootSource): Tiger's osascript (AppleScript 1.10) reads a text script file in the primary
   encoding (MacRoman) and converts its arguments to it too, so UTF-8 in either would be mangled (AppleScript 2.0 /
   10.5 release notes: "osascript(1) and osacompile(1) now correctly handle text scripts encoded as UTF-8"). A command
   with bytes over 0x7F runs as  eval "$(printf '<the command, those bytes as \ooo>')"  so the shell itself puts the
   very same bytes back, on every OS X, whatever AppleScript does with text.
   The folder: the shell writes osascript's result (o), stderr (err) and exit status (rc), then makes the folder g. The
   app reads only once g is there. When the app quit meanwhile (Stop and Quit while the password dialog is up),
   rootAbandon (applicationWillTerminate:) made g first, so the shell's mkdir fails and the shell removes the whole
   folder itself; the password dialog stays and osascript still does its job. HUP / TERM to the shell: the same,
   without rc (= failed). (No kill() / atexit(): the hand-written libSystem stubs and the 10.4 i386 link list have
   neither.) */
#ifndef ROOT_OSA
#define ROOT_OSA "/usr/bin/osascript"
#endif
/* rootterm1 (24 Dec 2026, 8730G on 10.9.5: "Unapproved caller. SecurityAgent may only be invoked by Apple software."): the
   password dialog can be refused by the system itself. The root command first makes the folder ran (a folder: mkdir as root follows no link). When osascript failed, ran
   is not there and it was no Cancel (-128), nothing has run: the shell opens run.command in Terminal, where sudo asks for the
   password (sudo needs no SecurityAgent) and runs the very same command. run.command then writes rc and makes g, as the shell
   does. Folder up = run.command is running; without it for a minute the shell gives up. File t = Terminal was opened (rootPoll says so once), file n = go to Terminal at once (it was refused before). */
#define ROOT_SH "( trap '/bin/mkdir @/g 2>/dev/null || /bin/rm -rf @; exit 1' HUP TERM; r=1; " \
	"if [ ! -f @/n ]; then " ROOT_OSA " @/s.applescript > @/o 2> @/err; r=$?; fi; " \
	"if [ $r != 0 ] && [ ! -d @/ran ] && [ ! -d @/g ] && ! /usr/bin/grep '(-128)' @/err > /dev/null 2>&1; then " \
	"/bin/chmod 700 @/run.command; if " ROOT_OPEN " -a Terminal @/run.command > /dev/null 2>&1; then : > @/t; i=0; " \
	"while [ ! -d @/up ] && [ ! -d @/g ] && [ $i -lt " ROOT_WAIT " ]; do i=$((i+1)); sleep 1; done; [ -d @/up ] && exit 0; " \
	"echo 'the Terminal window did not start' >> @/err; fi; fi; " \
	"echo $r > @/rc; /bin/mkdir @/g 2>/dev/null || /bin/rm -rf @ ) < /dev/null > /dev/null 2>&1 &"
#ifndef ROOT_OPEN
#define ROOT_OPEN "/usr/bin/open"
#endif
#ifndef ROOT_WAIT
#define ROOT_WAIT "60"
#endif
#ifndef ROOT_SUDO
#define ROOT_SUDO "/usr/bin/sudo"
#endif
/* the Terminal window: closing it or Control-C at the question = Cancel; a refused password says so. Once it is accepted, closing
   the window or Control-C changes nothing: the job runs and its result counts. TERM is caught, not ignored: an ignored signal would
   stay ignored in the job, which ends its own helpers with TERM. The command is read before the question, so what root runs can't
   be swapped while it waits; the braces make the shell read all of this file first. g there = the app was quit or gave up:
   nothing is done. sudo -k: no password-free time left behind */
#define ROOT_TERM "#!/bin/sh\n{\n" \
	"D=@\nr=\nw='(-128)'\n" \
	"fin() { trap '' 0 1 2 15; [ -n \"$r\" ] || { r=1; echo \"$w\" >> $D/err; }; echo $r > $D/rc; /bin/mkdir $D/g 2>/dev/null || /bin/rm -rf $D; }\n" \
	"gone() { [ -d $D ] && [ ! -d $D/g ] && return; trap '' 0 1 2 15; " ROOT_SUDO " -k; [ -f $D/rc ] || /bin/rm -rf $D\n" \
	"echo; echo 'The Acer tool was closed or no longer waits, so nothing was done. You can close this window.'; exit 1; }\n" \
	"/bin/mkdir $D/up 2>/dev/null\ngone\n" \
	"trap fin 0\ntrap 'exit 1' 1 2 15\ncd /\nclear\nc=$(/bin/cat $D/cmd.sh)\n" \
	"echo 'Mac OS X did not show its password box, so the Acer tool asks here instead.'\n" \
	"echo 'Type your login password and press Return. It is not shown while you type.'\n" \
	"echo 'To cancel, press Control-C.'\necho\n" \
	ROOT_SUDO " -k\n" ROOT_SUDO " -v || { w='the password was refused, or this account is not an administrator'; exit 1; }\n" \
	"trap '' 1 2\ntrap : 15\ngone\n" \
	ROOT_SUDO " /bin/sh -c \"$c\" < /dev/null > $D/o 2> $D/err\nr=$?\n" ROOT_SUDO " -k\n" \
	"echo\necho 'Thank you. The Acer tool carries on in its own window. You can close this one.'\nexit\n}\n"
/* what the password dialog's root shell has: no sudo names, its PATH; HUP ignored, so closing Terminal cannot stop the job */
#define ROOT_CMD "unset SUDO_USER SUDO_COMMAND SUDO_UID SUDO_GID\nPATH=/usr/bin:/bin:/usr/sbin:/sbin\nexport PATH\ntrap '' 1\n"
extern int system(const char *cmd);
extern int unlink(const char *path);
extern int rmdir(const char *path);
extern char *mkdtemp(char *path);
static int gRootWait;                          /* 1 while osascript (the password dialog) runs */
static char gRootDir[48];
static int gRootTerm, gRootTold;               /* rootterm1: the dialog was refused in this run of the app; said for this one */
static char gRootErr[200];                     /* rootterm1: osascript's reason, for the message */
static void rootClean(void) {
	static const char *f[] = {"s.applescript", "o", "err", "rc", "t", "n", "cmd.sh", "run.command"};
	char p[64];
	for (int i = 0; i < (int)(sizeof(f) / sizeof(f[0])); i++) {
		snprintf(p, sizeof(p), "%s/%s", gRootDir, f[i]);
		unlink(p);
	}
	snprintf(p, sizeof(p), "%s/ran", gRootDir);
	rmdir(p);
	snprintf(p, sizeof(p), "%s/up", gRootDir);
	rmdir(p);
	snprintf(p, sizeof(p), "%s/g", gRootDir);
	rmdir(p);
	rmdir(gRootDir);
}
static int rootDone(void) {
	char p[64];
	snprintf(p, sizeof(p), "%s/g", gRootDir);
	return access(p, 0) == 0;
}
#include "../common/bg_sys7m.h"               /* ui7m-c5: launchers start on a worker thread */
static void rootAbandon(id self, SEL _c, id note) {   /* applicationWillTerminate: quitting while osascript runs */
	char p[64];
	if (!gRootWait)
		return;
	if (!gBgRootStarted) {                         /* ui7m-c5: the worker never started the shell: nobody else removes it */
		rootClean();
		gRootWait = 0;
		return;
	}
	snprintf(p, sizeof(p), "%s/g", gRootDir);
	if (mkdir(p, 0700) != 0)                       /* the shell is done: the folder is the app's to remove */
		rootClean();
	gRootWait = 0;                                 /* else the shell removes it once osascript is done */
}
/* "do shell script "<cmd>" with administrator privileges", ASCII only (see above). 0, or -1 when it does not fit in n:
   never a command cut short */
static int rootSource(const char *cmd, char *src, size_t n) {
	size_t o = 0;
	int hi = 0;
	for (const unsigned char *p = (const unsigned char *)cmd; *p; p++)
		hi |= *p >= 0x80;
	if (hi && cmd[0] == '-')                       /* (printf would take it for an option; no command starts so) */
		return -1;
#define ROOT_PUT(c) do { if (o + 40 >= n) return -1; src[o++] = (c); } while (0)
#define ROOT_AS(c) do { char c_ = (c); if (c_ == '"' || c_ == '\\') ROOT_PUT('\\'); ROOT_PUT(c_); } while (0)
	for (const char *p = "do shell script \""; *p; p++)
		ROOT_PUT(*p);
	if (hi)
		for (const char *p = "eval \"$(printf '"; *p; p++)
			ROOT_AS(*p);
	for (const unsigned char *p = (const unsigned char *)cmd; *p; p++) {
		if (!hi)
			ROOT_AS(*p);
		else if (*p >= 0x80) {                       /* printf's \ooo: the byte itself */
			ROOT_AS('\\');
			ROOT_AS('0' + (*p >> 6));
			ROOT_AS('0' + ((*p >> 3) & 7));
			ROOT_AS('0' + (*p & 7));
		} else if (*p == '\\' || *p == '%') {        /* printf's own: \\ and %% */
			ROOT_AS(*p);
			ROOT_AS(*p);
		} else if (*p == '\'') {                     /* out of the single quotes and back */
			for (const char *q = "'\\''"; *q; q++)
				ROOT_AS(*q);
		} else
			ROOT_AS(*p);
	}
	if (hi)
		for (const char *p = "')\""; *p; p++)
			ROOT_AS(*p);
	for (const char *p = "\" with administrator privileges"; *p; p++)
		ROOT_PUT(*p);
	src[o] = 0;
#undef ROOT_AS
#undef ROOT_PUT
	return 0;
}
/* rootterm1: text t (@ = the folder) and then more (as it is) into file name of the folder; 1 = written */
static int rootPut(const char *name, const char *t, const char *more) {
	char p[64];
	snprintf(p, sizeof(p), "%s/%s", gRootDir, name);
	FILE *f = fopen(p, "w");
	if (!f)
		return 0;
	int bad = 0;
	char o[2] = {0, 0};
	for (; *t; t++) {
		o[0] = *t;
		bad |= fputs(*t == '@' ? gRootDir : o, f) < 0;
	}
	if (more)
		bad |= fputs(more, f) < 0;
	return fclose(f) == 0 && !bad;
}
static int rootLaunch(const char *cmd) {       /* 0 started (rootPoll tells how it ended), -1 not started */
	static char src[300000], c[130600];
	char p[64], sh[3600];
	gRootErr[0] = 0;
	if (gRootWait)
		return -1;
	snprintf(gRootDir, sizeof(gRootDir), "/tmp/acer-root-%u-XXXXXX", getuid());
	if (!mkdtemp(gRootDir))
		return -1;
	int cn = snprintf(c, sizeof(c), "/bin/mkdir %s/ran; %s", gRootDir, cmd);       /* rootterm1: never a command cut short */
	if (cn < 0 || cn >= (int)sizeof(c) || rootSource(c, src, sizeof(src)) != 0 || !rootPut("cmd.sh", ROOT_CMD, c) ||
		!rootPut("run.command", ROOT_TERM, 0) || (gRootTerm && !rootPut("n", "", 0))) {
		rootClean();
		return -1;
	}
	gRootTold = 0;
	snprintf(p, sizeof(p), "%s/s.applescript", gRootDir);
	FILE *f = fopen(p, "w");
	if (!f) {
		rootClean();
		return -1;
	}
	int bad = fputs(src, f) < 0;
	if (fclose(f) != 0 || bad) {
		rootClean();
		return -1;
	}
	size_t o = 0;                                  /* ROOT_SH with @ = the folder (letters, digits, - and / only) */
	for (const char *t = ROOT_SH; *t && o + sizeof(gRootDir) + 2 < sizeof(sh); t++)
		if (*t == '@')
			o += (size_t)snprintf(sh + o, sizeof(sh) - o, "%s", gRootDir);
		else
			sh[o++] = *t;
	sh[o] = 0;
	if (!bgSysRoot(sh, gRootDir)) {              /* ui7m-c5: the shell starts on a worker thread (it only starts the job) */
		rootClean();
		return -1;
	}
	gRootWait = 1;
	return 0;
}
/* -999: nothing to report yet; else how the root run ended: 0, -128 or -1. out (may be 0): osascript's result, the
   first line of what the command printed */
static int rootPoll(char *out, size_t n) {
	char p[64], b[600];
	if (out && n)
		out[0] = 0;
	if (!gRootWait)
		return -999;
	if (!gRootTold) {                              /* rootterm1 */
		snprintf(p, sizeof(p), "%s/t", gRootDir);
		if (access(p, 0) == 0) {
			gRootTold = 1;
			say("Mac OS X did not show its password box. Type your password in the Terminal window that just opened.");
		}
	}
	if (!rootDone())
		return -999;
	int rc = 1;
	gRootErr[0] = 0;
	snprintf(p, sizeof(p), "%s/rc", gRootDir);
	FILE *f = fopen(p, "r");
	if (f) {
		rc = fgets(b, sizeof(b), f) && b[0] >= '0' && b[0] <= '9' ? atoi(b) : 1;
		fclose(f);
	}
	int e = rc == 0 ? 0 : -1;
	gRootTerm = gRootTold && !e;                   /* rootterm1: Terminal at once next time, only when it worked */
	snprintf(p, sizeof(p), "%s/err", gRootDir);
	if (e && (f = fopen(p, "r"))) {
		while (fgets(b, sizeof(b), f)) {
			if (strstr(b, "(-128)"))
				e = -128;
			for (char *c = b; *c; c++)
				if (*c == '\r' || *c == '\n')
					*c = 0;
			const char *q = strstr(b, "execution error: "), *u = b;
			while (*u > 0)                         /* only plain ASCII: a character cut in two would blank the whole sentence */
				u++;
			if (*u)
				gRootErr[0] = 0;
			else if (b[0])
				snprintf(gRootErr, sizeof(gRootErr), "%.180s", q ? q + 17 : b);
		}
		fclose(f);
	}
	snprintf(p, sizeof(p), "%s/o", gRootDir);
	if (!e && out && n && (f = fopen(p, "r"))) {
		if (!fgets(out, (int)n, f))
			out[0] = 0;
		fclose(f);
	}
	rootClean();
	gRootWait = 0;
	mBool(m0(C("NSApplication"), "sharedApplication"), "activateIgnoringOtherApps:", 1);   /* back from the password dialog */
	if (gWin)
		m1(gWin, "makeKeyAndOrderFront:", (id)0);
	return e;
}
/* "do shell script ... with administrator privileges" (as USB Installer Maker); what the command prints comes back
   in out (the private folder's path). 0 started, -128 cancelled (no password), -1 failed */
static int runRoot(const char *cmd) {          /* async root: 0 started (tick: / rootPoll tells how it ended), -1 not */
	return rootLaunch(cmd);
}
/* the same command as the user, through /bin/sh (popen), no password: what it prints comes back in out.
   0 it ran and ended with status 0, -1 otherwise */
static int runUser(const char *cmd, char *out, size_t n) {
	char b[512];
	if (out && n)
		out[0] = 0;
	FILE *f = popen(cmd, "r");
	if (!f)
		return -1;
	if (fgets(b, sizeof(b), f) && out && n)
		snprintf(out, n, "%s", b);
	while (fgets(b, sizeof(b), f))
		;
	return pclose(f) == 0 ? 0 : -1;
}

static char gDir[256], gPrevDir[2][256], gOutF[300], gExitF[300];   /* gPrevDir: [1] root's, [0] the user's */
static long gOutOff;
static int gModern, gStep1, gStepN;            /* gModern: the collector printed an @@ line */
static double gPct;
static char gDone[1100], gFail[400], gLast[400], gRunScript[1200], gPerf[1100];
static int gRunKind, gRunRoot;                 /* gRunRoot: this collection runs as root (All Logs, Boot Logs) */

static void scrub(const char *l, char *c, size_t n) {   /* terminal colour codes and carriage returns out */
	size_t o = 0;
	for (const char *p = l; *p && o + 2 < n; p++) {
		if (*p == 0x1B) {
			p++;
			if (*p == '[') { p++; while (*p && !((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z'))) p++; }
			if (!*p) break;
			continue;
		}
		if (*p == '\r' || *p == '\n')
			continue;
		c[o++] = *p;
	}
	c[o] = 0;
}
static const char *skipSp(const char *p) { while (*p == ' ' || *p == '\t') p++; return p; }
static void takePath(const char *p, char *out, size_t n) {   /* an absolute path that fits whole, else "" */
	p = skipSp(p);
	out[0] = 0;
	if (p[0] == '/' && strlen(p) < n)
		snprintf(out, n, "%s", p);
}
static int secondsLeft(const char *l) {        /* "N s left" (digits, leading spaces allowed): N, else -1 */
	const char *p = skipSp(l);
	int v = 0;
	if (*p < '0' || *p > '9')
		return -1;
	for (; *p >= '0' && *p <= '9'; p++)
		if ((v = v * 10 + (*p - '0')) > 99999)
			return -1;                             /* not a real countdown: a plain line, never a number cut short */
	if (strncmp(p, " s left", 7))
		return -1;
	for (p += 7; *p == ' ' || *p == '\t'; p++) ;
	return *p ? -1 : v;
}
static char gStepT[400];                       /* r1: the text of the last @@STEP */
static int stepEcho(const char *l) {           /* the collector's own copy of that line: "[Collecting ]text[ (a of b)][...]" */
	const char *p = skipSp(l);
	size_t n = strlen(gStepT);
	if (!n)
		return 0;
	if (strncmp(p, gStepT, n) && !strncmp(p, "Collecting ", 11))
		p += 11;
	if (strncmp(p, gStepT, n))
		return 0;
	p += n;
	if (p[0] == ' ' && p[1] == '(' && p[2] >= '0' && p[2] <= '9') {
		for (p += 2; *p >= '0' && *p <= '9'; p++) ;
		if (strncmp(p, " of ", 4) || p[4] < '0' || p[4] > '9')
			return 0;
		for (p += 4; *p >= '0' && *p <= '9'; p++) ;
		if (*p++ != ')')
			return 0;
	}
	if (!strncmp(p, "\xE2\x80\xA6", 3) || !strncmp(p, "...", 3))
		p += 3;
	return !*skipSp(p);
}
static void sayCurly(const char *t) {          /* the step on screen: it's -> the curly apostrophe (the log keeps the script's) */
	char o[2400];
	size_t n = 0;
	for (const char *p = t; *p && n + 4 < sizeof(o); p++)
		if (*p == '\'' && p > t && ((p[-1] | 32) >= 'a' && (p[-1] | 32) <= 'z') && ((p[1] | 32) >= 'a' && (p[1] | 32) <= 'z')) {
			memcpy(o + n, "\xE2\x80\x99", 3);
			n += 3;
		} else
			o[n++] = *p;
	o[n] = 0;
	say(o);
}
/* logs18: "@@ASK <id> <seconds> <text>": the collector (root) goes on by itself after that many seconds, or at once when
   it finds <id>.go in gAskDir; that folder and the empty file are this user's, root only looks whether the file is there.
   A sheet of its own (no modal loop): the log window works on, and Stop is one of its buttons. "@@ASKEND": closed. */
static char gAskDir[64], gAskId[24];
static id gAskAl;
static void askClose(void) {
	id al = gAskAl;
	gAskAl = 0;
	if (!al)
		return;
	id w = m0(al, "window");
	m1(m0(C("NSApplication"), "sharedApplication"), "endSheet:", w);
	m1(w, "orderOut:", (id)0);
	m0(al, "release");
}
static void askFile(const char *what, int make) {
	char p[128];
	snprintf(p, sizeof(p), "%s/%s.%s", gAskDir, gAskId, what);
	if (!make) {
		unlink(p);
		return;
	}
	FILE *f = fopen(p, "w");
	if (f)
		fclose(f);
}
static void askDirGone(void) {                 /* the run is over */
	askClose();
	if (!gAskDir[0])
		return;
	if (gAskId[0]) {
		askFile("go", 0);
		askFile("wait", 0);
	}
	rmdir(gAskDir);
	gAskDir[0] = gAskId[0] = 0;
}
static void askShow(const char *l) {
	size_t n = 0;
	l = skipSp(l);
	while (l[n] >= 'a' && l[n] <= 'z' && n + 1 < sizeof(gAskId))
		n++;
	if (!gAskDir[0] || gAskAl || gStopping || !n || l[n] != ' ')
		return;
	if (gAskId[0]) {                               /* asked before: the old answer goes */
		askFile("go", 0);
		askFile("wait", 0);
	}
	snprintf(gAskId, sizeof(gAskId), "%.*s", (int)n, l);
	const char *t = skipSp(l + n);
	int sec = atoi(t);
	while (*t >= '0' && *t <= '9')
		t++;
	char b[700];
	snprintf(b, sizeof(b), "%s%sIt goes on by itself in %d seconds at the latest.", skipSp(t), *skipSp(t) ? "\n\n" : "", sec);
	id al = m0(m0(C("NSAlert"), "alloc"), "init");
	m1(al, "setMessageText:", ns("Continue without waiting any longer?"));
	m1(al, "setInformativeText:", ns(b));
	m1(al, "addButtonWithTitle:", ns("Keep Waiting"));     /* 1000: Return and Escape */
	m1(al, "addButtonWithTitle:", ns("Continue Now"));     /* 1001 */
	m1(al, "addButtonWithTitle:", ns("Stop"));             /* 1002 */
	ask7jEsc(al);
	id sb = ((id (*)(id, SEL, unsigned long))objc_msgSend)(m0(al, "buttons"), S("objectAtIndex:"), 2UL);
	m1(sb, "setTarget:", gTarget);                         /* Stop does what the window's Stop button does */
	((void (*)(id, SEL, SEL))objc_msgSend)(sb, S("setAction:"), S("askStop:"));
	gAskAl = al;
	((void (*)(id, SEL, id, id, SEL, void *))objc_msgSend)(al, S("beginSheetModalForWindow:modalDelegate:didEndSelector:contextInfo:"),
		gWin, gTarget, S("askEnded:returnCode:contextInfo:"), (void *)0);
}
static void stopRun(void);
static void askStop(id self, SEL _c, id sender) { stopRun(); }   /* closes the question first (askClose) */
static void askEnded(id self, SEL _c, id al, long code, void *ctx) {
	if (ask7jRunEnd(code, ctx) || al != gAskAl)    /* the question before a start; closed by askClose */
		return;
	askClose();
	if (code == 1001 || code == 1000)
		askFile(code == 1001 ? "go" : "wait", 1);
}
static int gPerfAns;                           /* All Logs: 1 with the performance test, 0 without */
static int askPerf(void) {                     /* 1 go on, 0 Cancel */
	char b[400];
	snprintf(b, sizeof(b), "It\xE2\x80\x99s mildly annoying and takes a bit: 5 to 10 minutes. The fan gets loud, and %s "
		"should be left alone until it\xE2\x80\x99s done. It shows how fast the processor and the graphics really are.", thisName(1));
	id al = m0(m0(C("NSAlert"), "alloc"), "init");
	m1(al, "setMessageText:", ns("Include the performance test?"));
	m1(al, "setInformativeText:", ns(b));
	m1(al, "addButtonWithTitle:", ns("Include"));          /* 1000 */
	m1(al, "addButtonWithTitle:", ns("Cancel"));           /* 1001, Escape */
	m1(al, "addButtonWithTitle:", ns("Skip"));             /* 1002 */
	long a = ask7jRun(al, gWin, gTarget);
	m0(al, "release");
	gPerfAns = a == 1000;
	return a == 1000 || a == 1002;
}
static void runLine(char *raw) {               /* one line the collector printed */
	char l[2100], m[2300];
	scrub(raw, l, sizeof(l));
	if (!strncmp(l, "@@STEP", 6) && (l[6] == ' ' || l[6] == '\t' || !l[6])) {
		const char *p = skipSp(l + 6), *t;
		int a = atoi(p), b = 0;
		for (t = p; *t >= '0' && *t <= '9'; t++) ;
		if (*t == '/') {
			b = atoi(t + 1);
			for (t++; *t >= '0' && *t <= '9'; t++) ;
		}
		t = skipSp(t);
		gModern = 1;
		gStep1 = a;
		gStepN = b;
		note("");                                  /* a countdown belongs to the step before */
		if (b > 0 && a > 0) {
			gPct = 100.0 * (a - 1) / b;
			if (gPct < 2) gPct = 2;
			if (gPct > 100) gPct = 100;
			bar(gPct, 0);
			snprintf(m, sizeof(m), "Step %d of %d: %s", a > b ? b : a, b, *t ? t : "working");
		} else {
			bar(0, 1);
			snprintf(m, sizeof(m), "%s", *t ? t : "Working\xE2\x80\xA6");
		}
		snprintf(gStepT, sizeof(gStepT), "%s", t);
		sayCurly(m);
		if (b > 0 && a > 0)                        /* the log window: the same words, set apart */
			snprintf(m, sizeof(m), "\n== Step %d of %d: %s\n", a, b, t);
		else
			snprintf(m, sizeof(m), "\n== %s\n", t);
		textAdd(m);
		return;
	}
	if (!strncmp(l, "@@DONE", 6)) {
		gModern = 1;
		note("");
		takePath(l + 6, gDone, sizeof(gDone));
		snprintf(m, sizeof(m), "\n== Saved: %s\n", skipSp(l + 6));
		textAdd(m);
		return;
	}
	if (!strncmp(l, "@@FAIL", 6)) {
		gModern = 1;
		note("");
		snprintf(gFail, sizeof(gFail), "%s", skipSp(l + 6));
		utf8End(gFail);
		snprintf(m, sizeof(m), "\n== Not finished: %s\n", gFail);
		textAdd(m);
		return;
	}
	if (!strncmp(l, "@@NOTE ", 7)) {               /* information, not a failure; its plain line is the log's */
		gModern = 1;
		info(skipSp(l + 6));
		return;
	}
	if (!strncmp(l, "@@ASK ", 6)) {                /* logs18 */
		askShow(l + 6);
		return;
	}
	if (!strncmp(l, "@@ASKEND", 8)) {
		askClose();
		return;
	}
	if (l[0] == '@' && l[1] == '@')                /* a marker this version does not know: not log text */
		return;
	if (stepEcho(l))
		return;
	snprintf(m, sizeof(m), "%s\n", l);
	textAdd(m);
	const char *t = skipSp(l);
	int left = secondsLeft(l);
	if (left >= 0) {                               /* a countdown: under the step, not the step itself */
		snprintf(m, sizeof(m), left == 1 ? "1 second left" : "%d seconds left", left);
		note(m);
		return;
	}
	if (gRunKind == 0 && !strncmp(t, "performance report:", 19))   /* All Logs: the second file */
		takePath(t + 19, gPerf, sizeof(gPerf));
	if (!gModern && *t) {                          /* an older collector: its last line is what it is doing */
		snprintf(gLast, sizeof(gLast), "%s", t);
		utf8End(gLast);
		say(gLast);
	}
}
static void readNew(const char *path, long *off, void (*line)(char *), int flush) {
	FILE *f = fopen(path, "r");
	if (!f)
		return;
	char b[2048];
	long pos = 0;
	while (fgets(b, sizeof(b), f)) {
		long l = (long)strlen(b);
		if (pos >= *off && l && (b[l - 1] == '\n' || flush || l == (long)sizeof(b) - 1)) {
			line(b);
			*off = pos + l;
		}
		pos += l;
	}
	fclose(f);
}

static NSRect visible(void);
static void logPlace(void) {
	NSRect fr, vf = visible();
	GET_RECT(&fr, gWin, "frame");
	CGFloat lw = 600;
	CGFloat x = fr.origin.x + fr.size.width + 10, top = fr.origin.y + fr.size.height;
	if (vf.size.width > 0 && x + lw > vf.origin.x + vf.size.width)   /* no room on the right: over the window, lower */
		x = fr.origin.x + 40, top -= 60;
	((void (*)(id, SEL, NSPoint))objc_msgSend)(gLogWin, S("setFrameTopLeftPoint:"), (NSPoint){x, top});
}
static void logShow(int on) {
	static int placed;
	if (!gLogWin)
		return;
	if (on) {
		if (!placed) {
			logPlace();
			placed = 1;
		}
		m1(gLogWin, "orderFront:", (id)0);
		scrollEnd(gText);
	} else
		m1(gLogWin, "orderOut:", (id)0);
	if (gLogItem)
		m1(gLogItem, "setTitle:", ns(on ? "Hide Log" : "Show Log"));
	if (gLogB)
		m1(gLogB, "setTitle:", ns(on ? "Hide Log" : "Show Log"));
}
static void toggleLog(id self, SEL _c, id sender) { logShow(!mGetBool(gLogWin, "isVisible")); }
static void windowWillClose(id self, SEL _c, id note) {
	id w = m0(note, "object");
	if (w == gLogWin) {
		if (gLogItem)
			m1(gLogItem, "setTitle:", ns("Show Log"));
		if (gLogB)
			m1(gLogB, "setTitle:", ns("Show Log"));
	} else if (w == gWin) {                        /* the main window closing ends the app */
		if (gLogWin)
			m1(gLogWin, "orderOut:", (id)0);
		m1(m0(C("NSApplication"), "sharedApplication"), "terminate:", (id)0);
	}
}
static void logBuild(void) {
	gLogWin = ((id (*)(id, SEL, NSRect, unsigned long, unsigned long, BOOL))objc_msgSend)(m0(C("NSWindow"), "alloc"),
		S("initWithContentRect:styleMask:backing:defer:"), R(0, 0, 600, 420), 1 | 2 | 4 | 8, 2, 1);   /* + resizable */
	m1(gLogWin, "setTitle:", ns("Collection Log"));
	uiThNoTabs(gLogWin);                           /* acer-tahoe1 */
	mBool(gLogWin, "setReleasedWhenClosed:", 0);
	m1(gLogWin, "setDelegate:", gTarget);
	((void (*)(id, SEL, NSSize))objc_msgSend)(gLogWin, S("setMinSize:"), (NSSize){360, 200});
	id sv = mRect(m0(C("NSScrollView"), "alloc"), "initWithFrame:", R(0, 0, 600, 420));
	mBool(sv, "setHasVerticalScroller:", 1);
	mLong(sv, "setBorderType:", 0);
	mLong(sv, "setAutoresizingMask:", 2 | 16);
	gText = mRect(m0(C("NSTextView"), "alloc"), "initWithFrame:", R(0, 0, 600, 420));
	mBool(gText, "setEditable:", 0);
	mBool(gText, "setRichText:", 0);
	m1(gText, "setFont:", mFloat(C("NSFont"), "userFixedPitchFontOfSize:", 11.0));
	((void (*)(id, SEL, NSSize))objc_msgSend)(gText, S("setTextContainerInset:"), (NSSize){6, 6});
	mLong(gText, "setAutoresizingMask:", 2);
	mBool(gText, "setVerticallyResizable:", 1);
	mBool(gText, "setHorizontallyResizable:", 0);
	((void (*)(id, SEL, NSSize))objc_msgSend)(gText, S("setMaxSize:"), (NSSize){1e7, 1e7});
	mBool(m0(gText, "textContainer"), "setWidthTracksTextView:", 1);
	m1(sv, "setDocumentView:", gText);
	m0(gText, "release");
	m1(gLogWin, "setContentView:", sv);
	m0(sv, "release");
}
/* a collection that ends while this window is in the background says so in a notice (Growl, else Notification
   Center); in front, the window's own line says it. No beep. */
static void notice(int ok, const char *body) {
	static const char *const kinds[] = {"Logs collected", "Logs not collected", 0};
	if (!nt_appActive())
		nt_post("Collect Logs", kinds, ok ? "Logs collected" : "Logs not collected", 0,
			ok ? "Logs collected" : "Logs not collected", body);
}
static void timerStop(void) {
	if (gTimer) {
		m0(gTimer, "invalidate");
		m0(gTimer, "release");
		gTimer = 0;
	}
}
/* lp7h (UI contract 6): with the root collectors (All Logs, Boot Logs), the root patch state in a file of its own beside
   theirs: LegacyPatch.log, the OCLP-format marker, legacypatch status --json, csrutil status, kmutil showloaded (11+),
   bless --info /, the APFS snapshots, the KDKs, AMFIPass, the Moraea / Amy keys. All of it reads as the user; it runs in
   the background, so this window never waits for it. 1 when started. */
static int lpReport(const char *dir) {
	char c[4000];
	if (darwinMajor() < 13 || !dir[0] || dir[0] != '/' || strchr(dir, '\'') || strlen(dir) > 900)
		return 0;
	snprintf(c, sizeof(c), "( cd / || exit; E=; for e in '/Library/Application Support/LegacyPatch/legacypatch' "
		"'/Library/PreferencePanes/AspireSMC.prefPane/Contents/Resources/LegacyPatch.bundle/Contents/MacOS/legacypatch' "
		"\"$HOME/Library/PreferencePanes/AspireSMC.prefPane/Contents/Resources/LegacyPatch.bundle/Contents/MacOS/legacypatch\"; do "
		"[ -x \"$e\" ] && { E=$e; break; }; done; "
		"echo '== legacypatch status --json'; if [ -n \"$E\" ]; then D=\"${E%%/*}\"; [ -f \"$D/lpdata.txt\" ] || D=\"${D%%/*}/Resources\"; \"$E\" status --json --data \"$D/lpdata.txt\"; else echo 'no engine found'; fi; "
		"echo; echo '== LegacyPatch.log (last 400 lines)'; /usr/bin/tail -n 400 /Library/Logs/LegacyPatch.log; "
		"echo; echo '== legacypatchd last-auto.txt'; /bin/cat '/Library/Application Support/LegacyPatch/last-auto.txt'; "
		"echo; echo '== marker'; /bin/cat /System/Library/CoreServices/OpenCore-Legacy-Patcher.plist; "
		"echo; echo '== csrutil status'; [ -x /usr/bin/csrutil ] && /usr/bin/csrutil status; "
		"echo; echo '== kmutil showloaded --list-only'; [ -x /usr/bin/kmutil ] && /usr/bin/kmutil showloaded --list-only; "
		"echo; echo '== bless --info /'; /usr/sbin/bless --info /; "
		"echo; echo '== diskutil apfs listSnapshots /'; /usr/sbin/diskutil apfs listSnapshots /; "
		"echo; echo '== /Library/Developer/KDKs'; /bin/ls -l /Library/Developer/KDKs; "
		"echo; echo '== AMFIPass'; /usr/sbin/kextstat 2>/dev/null | /usr/bin/grep -i amfipass || echo 'AMFIPass not loaded'; "
		"echo; echo '== Moraea / Amy keys (defaults read -g)'; /usr/bin/defaults read -g | /usr/bin/grep -E 'Moraea|Amy\\.' "
		") > '%s/LegacyPatch-report-'$(/bin/date +%%Y%%m%%d-%%H%%M%%S).txt 2>&1 < /dev/null &", dir);
	return bgSys(c);                              /* ui7m-c5 */
}
static void finished(int rc) {
	char b[1600], fw[300];
	askDirGone();                                  /* logs18 */
	if (!gRootWait)                                /* async: a Stop's password dialog still up: tick: goes on */
		timerStop();
	gState = ST_FAIL;
	note("");
	folderWords(gDest, fw, sizeof(fw));
	if (gStopping && !(gDone[0] && rc == 0)) {    /* (it finished just as Stop was clicked: that counts as done) */
		bar(0, 0);
		snprintf(b, sizeof(b), "Stopped before the end. Click Collect to start again.");
	} else if (gFail[0]) {
		bar(0, 0);
		snprintf(b, sizeof(b), "Not finished: %s The log window has the details.", gFail);
		size_t l = strlen(gFail);                  /* "reason." or "reason: details" both read as a sentence */
		if (l && gFail[l - 1] != '.' && gFail[l - 1] != '!' && gFail[l - 1] != '?')
			snprintf(b, sizeof(b), "Not finished: %s. The log window has the details.", gFail);
	} else if (gDone[0]) {
		gState = ST_DONE;
		bar(100, 0);
		char dw[1100];
		snprintf(dw, sizeof(dw), "%s", gDone);
		char *sl = strrchr(dw, '/');
		if (sl && sl != dw)
			*sl = 0;                                   /* the folder the collector saved in */
		folderWords(dw, fw, sizeof(fw));
		snprintf(b, sizeof(b), "Done: %s is %s. Click Show in Finder and attach it to the bug report.", base(gDone), fw);
		int lp = gRunRoot && lpReport(dw);          /* lp7h */
		if (lp)
			note("The patch report (LegacyPatch-report) is in the same folder: attach it too.");
		if (gPerf[0] && strcmp(gPerf, gDone)) {    /* All Logs: the performance report is a file of its own */
			char pw[1100], pf[300], t[1500];
			snprintf(pw, sizeof(pw), "%s", gPerf);
			char *ps = strrchr(pw, '/');
			if (ps && ps != pw)
				*ps = 0;
			folderWords(pw, pf, sizeof(pf));
			snprintf(t, sizeof(t), lp ? "The performance report is %s too: %s (and LegacyPatch-report)" :
				"The performance report is %s too: %s", pf, base(gPerf));
			note(t);
		}
	} else if (rc == 0) {
		gState = ST_DONE;
		bar(100, 0);
		if (gModern)
			snprintf(b, sizeof(b), "Done: the file is %s. Click Show in Finder and attach it to the bug report.", fw);
		else                                       /* an older collector: it saves to the Desktop and does not say the name */
			snprintf(b, sizeof(b), "Done: the file is on the Desktop. Attach it to the bug report.");
	} else {
		bar(0, 0);
		snprintf(b, sizeof(b), "\n== Stopped with error %d\n", rc);
		textAdd(b);
		snprintf(b, sizeof(b), "Not finished: collecting stopped early. The log window has the details.");
	}
	if (!gStopping)
		notice(gState == ST_DONE, b);
	if (gState == ST_FAIL && !gStopping)
		logShow(1);
	gStopping = 0;
	say(b);
	refresh();
}
static double gStopAt;
static void startDone(int rr, char *dir);
static void stopDone(int rr);
static void tick(id self, SEL _c, id timer) {
	char rb[400];
	int rr = rootPoll(rb, sizeof(rb));             /* async root: the password dialog was answered */
	if (rr != -999) {
		int w = gRootFor;
		gRootFor = 0;
		if (w == 1)
			startDone(rr, rb);
		else if (w == 2)
			stopDone(rr);
		return;
	}
	if (gState != ST_RUN || gRootFor == 1)         /* (the start: nothing to read before the password) */
		return;
	readNew(gOutF, &gOutOff, runLine, 0);
	if (gStopping && !gRootWait && CFAbsoluteTimeGetCurrent() - gStopAt > 20.0) {   /* the waiting root shell is gone too (log out?) */
		finished(143);
		return;
	}
	FILE *f = fopen(gExitF, "r");
	if (f) {
		char b[64] = "";
		int rc = -1;
		if (fgets(b, sizeof(b), f) && !strncmp(b, "EXIT ", 5))
			rc = atoi(b + 5);
		fclose(f);
		if (rc < 0 && !strstr(b, "\n"))           /* not written to the end yet: next tick */
			return;
		readNew(gOutF, &gOutOff, runLine, 1);
		finished(rc);
	}
}
static void timerStart(void) {
	timerStop();
	gTimer = ((id (*)(id, SEL, double, id, SEL, id, BOOL))objc_msgSend)(C("NSTimer"),
		S("scheduledTimerWithTimeInterval:target:selector:userInfo:repeats:"), 0.25, gTarget, S("tick:"), (id)0, 1);
	m0(gTimer, "retain");
}
/* the app checks, as the user, that it may write to the folder: from 10.15 this is what brings up macOS's question
   for Desktop / Documents / Downloads, attributed to Collect Logs, before the root collector writes there */
/* perm7h: what saving to the Desktop found, for the Permissions window (shared preferences of the tools) */
static void permDesk(int s) {
	const char *h = getenv("HOME");
	char d[1100];
	snprintf(d, sizeof(d), "%s/Desktop", h ? h : "");
	int dl = 0;
	if (h && strcmp(gDest, d)) {                   /* ui7m-c3: and Downloads */
		snprintf(d, sizeof(d), "%s/Downloads", h);
		dl = 1;
	}
	if (!h || strcmp(gDest, d) || darwinMajor() < 19)
		return;
	CFStringRef k = cfs(dl ? "PermState_downloads" : "PermState_desktop"), a = cfs(gPermDomain);   /* clpermdom */
	CFNumberRef v = CFNumberCreate(0, kCFNumberSInt32Type, &s);
	if (k && a && v) {
		CFPreferencesSetAppValue(k, v, a);
		CFPreferencesAppSynchronize(a);
	}
	if (v) CFRelease(v);
	if (k) CFRelease(k);
	if (a) CFRelease(a);
}
static int destProblem(char *m, size_t n) {
	char p[1200], fw[300];
	folderWords(gDest, fw, sizeof(fw));
	snprintf(p, sizeof(p), "%s/.collect-logs-check-%d", gDest, getpid());
	FILE *f = fopen(p, "w");
	if (f) {
		fclose(f);
		unlink(p);
		permDesk(1);                               /* perm7h */
		return 0;
	}
	int e = *__error();
	if (e == 1) {                                  /* EPERM: the privacy check said no (10.15+) */
		permDesk(2);                               /* perm7h */
		snprintf(m, n, "macOS is not letting Collect Logs save %s. Allow it under Files and Folders (now open), or choose another "
			"Save To folder.", fw);
		id u = m1(C("NSURL"), "URLWithString:", ns(darwinMajor() >= 26 ?   /* as7g: macOS 27's own link */
			"x-apple.systempreferences:com.apple.settings.PrivacySecurity.extension?Privacy_FilesAndFolders" :
			"x-apple.systempreferences:com.apple.preference.security?Privacy_FilesAndFolders"));
		if (u)
			m1(m0(C("NSWorkspace"), "sharedWorkspace"), "openURL:", u);
	}
	else if (e == 2)
		snprintf(m, n, "The folder for the file is not there any more (%s). Choose another one in the Save To menu.", gDest);
	else
		snprintf(m, n, "Collect Logs cannot save files %s. Choose another folder in the Save To menu.", fw);
	return 1;
}
static void stopRun(void);
static void collectPressed(id self, SEL _c, id sender) {
	if (gState == ST_RUN) {
		stopRun();
		return;
	}
	if (gState == ST_DONE) {                       /* Show in Finder */
		id ws = m0(C("NSWorkspace"), "sharedWorkspace");
		const char *p = gDone[0] && access(gDone, 0) == 0 ? gDone : 0;
		const char *h = getenv("HOME");
		char d[1100];
		snprintf(d, sizeof(d), gModern || !h ? "%s" : "%s/Desktop", gModern || !h ? gDest : h);   /* r1: an older collector saves there */
		if (p)
			((BOOL (*)(id, SEL, id, id))objc_msgSend)(ws, S("selectFile:inFileViewerRootedAtPath:"), ns(p), ns(""));
		else
			((BOOL (*)(id, SEL, id))objc_msgSend)(ws, S("openFile:"), ns(d));
		return;
	}
	int k = gKind;
	char script[1200], m[600];
	if (!scriptFor(k, script, sizeof(script))) {
		hintIdle();
		NSBeep();
		return;
	}
	int root = asRoot(k);
	if (root && !gInstSrc[0] && !gOwn && unsafe(script, k, m, sizeof(m))) { /* before the password: nothing runs as root */
		say(m);
		NSBeep();
		return;
	}
	if (destProblem(m, sizeof(m))) {
		say(m);
		NSBeep();
		return;
	}
	if (k == 0 && !gCust && !askPerf())            /* logs18 */
		return;
	int quick = quickApplies(k) && mGetLong(gQuick, "state") == 1;
	int other = otherApplies(k) && mGetLong(gOther, "state") == 1;
	const char *home = getenv("HOME"), *user = getenv("USER");
	char qs[1300], qh[1100], qu[200], qd[1100], qp[300], ids[160];
	static char cmd[20000], safe[11000];   /* logs18: + the tests files */   /* rootfix1: + rfFns */
	if (root) {                                    /* leo7b: SAFE_SH and, on 10.5, the copy-and-verify functions */
		char qi[1300];
		safe[0] = 0;
		if (gInstSrc[0] && !shq(gInstSrc, qi, sizeof(qi)))   /* clselfinst7f: install the app's copy, then chk as usual */
			snprintf(safe, sizeof(safe), "s=%s; D=${f%%/*}; /bin/mkdir -p \"$D\" && /usr/sbin/chown root:wheel \"$D\" && "
				"/bin/chmod 755 \"$D\" && /bin/cp \"$s\" \"$f.new.$$\" && /usr/sbin/chown root:wheel \"$f.new.$$\" && "
				"/bin/chmod 755 \"$f.new.$$\" && /bin/mv -f \"$f.new.$$\" \"$f\" || { echo \"UNSAFE install\"; exit 0; }; ", qi);
		snprintf(safe + strlen(safe), sizeof(safe) - strlen(safe), "%s", SAFE_SH);
		laxFns(k, safe + strlen(safe), sizeof(safe) - strlen(safe));
		rfFns(safe + strlen(safe), sizeof(safe) - strlen(safe));   /* rootfix1 */
	} else
		safe[0] = 0;
	int qbad = shq(script, qs, sizeof(qs)) | shq(home ? home : "/var/root", qh, sizeof(qh)) |
		shq(user ? user : "", qu, sizeof(qu)) | shq(gDest, qd, sizeof(qd)) | shq(gPrevDir[root], qp, sizeof(qp));
	/* a private folder (mktemp -d) for the collector's output, pid and exit status; the folder of the collection before
	   (of the same kind of run) is removed first. root: the folder is root's (711), out and exit are made first and given to
	   the user (600), so only this user can read them, and root writes to them. The user: the folder is the user's (700),
	   out and exit 600, and the collector gets a process group of its own (set -m) for Stop. The collector runs in the
	   background with its output in out; the waiting shell's own messages go nowhere (no text the collector did not print);
	   this shell prints the folder and ends. root: right before the collector starts, chk (SAFE_SH) must pass, else the
	   folder goes and the shell prints "UNSAFE <why>" instead; after it only root can change the collector or a folder
	   above it, so it is run where it is (its own folder, $0, stays as installed), under env -i: only PATH, HOME, USER,
	   LOGNAME, SUDO_* and the EFI5920G_* options, nothing else of this user's environment. */
	if (root)
		snprintf(ids, sizeof(ids), "/usr/sbin/chown %u \"$d/out\" \"$d/exit\" && ", getuid());
	else
		ids[0] = 0;
	askDirGone();                                  /* logs18: a new folder for this run (700, this user's) */
	snprintf(gAskDir, sizeof(gAskDir), "/tmp/acer-ask.XXXXXXXX");
	if (!mkdtemp(gAskDir))
		gAskDir[0] = 0;
	int cn = snprintf(cmd, sizeof(cmd), "umask 022; f=%s; %scase %s in /tmp/acer-logs.*) /bin/rm -rf %s 2>/dev/null;; esac; "
		"d=$(/usr/bin/mktemp -d /tmp/acer-logs.XXXXXXXX) || exit 1; /bin/chmod %s \"$d\" && : > \"$d/out\" && "
		": > \"$d/exit\" && %s/bin/chmod 600 \"$d/out\" \"$d/exit\" || exit 1; %s"
		"( %s/usr/bin/env %sHOME=%s USER=%s", qs, safe, qp, qp, root ? "711" : "700", ids,
		root && gOwn ? "c=1; t= h=; cpall || { /bin/rm -rf \"$d\"; echo \"UNSAFE hash\"; exit 0; }; " :
		root ? "c= t= h=; RFU=; rf; w=$(chk) || { lax && c=1; } || { /bin/rm -rf \"$d\"; echo \"UNSAFE $w\"; exit 0; }; "
		"[ -z \"$c\" ] || cpall || { /bin/rm -rf \"$d\"; echo \"UNSAFE hash\"; exit 0; }; " : "",
		root ? "trap '[ -z \"$t\" ] || /bin/rm -rf \"${t%/a/b}\"' 0; " : "set -m; ",
		root ? "-i PATH=/usr/bin:/bin:/usr/sbin:/sbin " : "", qh, qu);
	if (root && cn > 0 && (size_t)cn < sizeof(cmd))
		cn += snprintf(cmd + cn, sizeof(cmd) - cn, " LOGNAME=%s SUDO_USER=%s SUDO_UID=%u SUDO_GID=%u", qu, qu, getuid(), getgid());
	if (cn > 0 && (size_t)cn < sizeof(cmd))
		cn += snprintf(cmd + cn, sizeof(cmd) - cn, " EFI5920G_GUI=1%s%s%s%s%s%s EFI5920G_LOG_DEST=%s /bin/bash \"$f\" < /dev/null >> "
			"\"$d/out\" 2>&1 & echo $! > \"$d/pid\"; wait $!; echo \"EXIT $?\" > \"$d/exit\" ) > /dev/null 2>&1 < /dev/null & "
			"echo \"$d\"", quick ? " EFI5920G_LOG_QUICK=1" : "", !otherApplies(k) ? "" : other ?
			" EFI5920G_LOG_INCLUDE_OTHER=1" : " EFI5920G_LOG_INCLUDE_OTHER=0",
			gOnly[k] ? " EFI5920G_LOG_ONLY=" : k || gCust ? "" : gPerfAns ? " EFI5920G_LOG_PERF=1" : " EFI5920G_LOG_PERF=0", gOnly[k] ? gOnly[k] : "",
			gAskDir[0] ? " EFI5920G_LOG_ASK=" : "", gAskDir, qd);   /* logs18 */
	if (qbad || cn < 0 || (size_t)cn >= sizeof(cmd)) {   /* never run a command cut short */
		askDirGone();
		say("Not started: the folder name is too long. Choose another folder in the Save To menu.");
		return;
	}
	gState = ST_RUN;
	gStopping = gModern = gStep1 = gStepN = 0;
	gDone[0] = gFail[0] = gLast[0] = gPerf[0] = gStepT[0] = 0;
	gPct = 0;
	gOutOff = 0;
	gRunKind = k;
	gRunRoot = root;
	snprintf(gRunScript, sizeof(gRunScript), "%s", script);
	refresh();
	bar(0, 1);
	note("");
	info("");
	say(root ? "Starting (enter your password when asked)\xE2\x80\xA6" : "Starting\xE2\x80\xA6");
	m0(gWin, "displayIfNeeded");
	char dir[300] = "";
	gOutF[0] = gExitF[0] = 0;
	if (root) {                                    /* async root: startDone once the password dialog is answered */
		if (runRoot(cmd) != 0) {
			startDone(-1, dir);
			return;
		}
		gRootFor = 1;
		refresh();                                 /* Stop off until the password dialog is answered */
		timerStart();
		return;
	}
	startDone(runUser(cmd, dir, sizeof(dir)), dir);
}
static void startDone(int rr, char *dir) {     /* how the start went; dir: what the starting shell printed */
	int root = gRunRoot, k = gRunKind;
	char m[600], why[260];
	chomp(dir);
	snprintf(why, sizeof(why), "Could not start as administrator%s%s", gRootErr[0] ? ": " : ".", gRootErr);
	if (rr != 0 || !strncmp(dir, "UNSAFE ", 7))
		askDirGone();                              /* logs18 */
	if (rr == 0 && root && !strncmp(dir, "UNSAFE ", 7)) {   /* the root shell's own check said no: nothing ran */
		gState = ST_IDLE;
		timerStop();
		bar(0, 0);
		unsafeSay(dir + 7, k, m, sizeof(m));
		say(m);
		refresh();
		return;
	}
	if (rr == 0 && (strncmp(dir, "/tmp/acer-logs.", 15) || strchr(dir, '\'') || strchr(dir, '"') || strstr(dir, "..")))
		rr = -1;
	if (rr != 0) {
		gState = ST_IDLE;
		timerStop();
		bar(0, 0);
		say(rr == -128 ? "Not started: no password was given." : root ? why :
			"Could not start. Click Collect to try again.");
		refresh();
		return;
	}
	textSet("");                                   /* the log window: this collection's output only */
	snprintf(gDir, sizeof(gDir), "%s", dir);
	snprintf(gPrevDir[root], sizeof(gPrevDir[root]), "%s", dir);
	snprintf(gOutF, sizeof(gOutF), "%s/out", gDir);
	snprintf(gExitF, sizeof(gExitF), "%s/exit", gDir);
	say("Starting\xE2\x80\xA6");
	refresh();
	timerStart();
}
/* Stop: the collector (by the pid the starting shell wrote) and everything it started, stopped first so nothing new
   starts, then ended; the waiting shell then writes the exit status and the timer finishes the run. As root: a second
   root shell. As the user: no password; when the collector leads its own process group (set -m worked), that group gets
   SIGTERM (no SIGSTOP: with job control the waiting shell would take a stop for the end), else the same walk as root's */
static void stopRun(void) {
	if (gState != ST_RUN || gStopping || gRootWait)   /* (async: one root call at a time) */
		return;
	askClose();                                    /* logs18 */
	char qd[400], cmd[1800];
	const char *walk = "k() { kill -STOP \"$1\" 2>/dev/null; for c in $(/bin/ps -axo pid=,ppid= | /usr/bin/awk -v q=\"$1\" "
		"'$2 == q {print $1}'); do k \"$c\"; done; kill -TERM \"$1\" 2>/dev/null; kill -CONT \"$1\" 2>/dev/null; }; ";
	shq(gDir, qd, sizeof(qd));
	if (gRunRoot)
		snprintf(cmd, sizeof(cmd), "p=$(/bin/cat %s/pid 2>/dev/null); case \"$p\" in ''|*[!0-9]*) exit 0;; esac; %sk \"$p\"; "
			"exit 0", qd, walk);
	else
		snprintf(cmd, sizeof(cmd), "p=$(/bin/cat %s/pid 2>/dev/null); case \"$p\" in ''|*[!0-9]*) exit 0;; esac; "
			"g=$(/bin/ps -o pgid= -p \"$p\" 2>/dev/null | /usr/bin/tr -d ' '); if [ \"$g\" = \"$p\" ]; then "
			"kill -s TERM -- -\"$p\" 2>/dev/null; kill -s CONT -- -\"$p\" 2>/dev/null; else %sk \"$p\"; fi; exit 0", qd, walk);
	gStopping = 1;
	gStopAt = CFAbsoluteTimeGetCurrent();
	say(gRunRoot ? "Stopping (enter your password if asked)\xE2\x80\xA6" : "Stopping\xE2\x80\xA6");
	refresh();
	m0(gWin, "displayIfNeeded");
	if (gRunRoot) {                                /* async root: stopDone once the password dialog is answered */
		if (runRoot(cmd) != 0)
			stopDone(-1);
		else
			gRootFor = 2;
		return;
	}
	stopDone(runUser(cmd, 0, 0));
}
static void stopDone(int rr) {
	if (gState != ST_RUN) {                        /* it ended while the password dialog was up */
		timerStop();
		refresh();                                 /* (Collect was off while the dialog was up) */
		return;
	}
	if (rr != 0) {
		gStopping = 0;
		say(gRunRoot ? "Not stopped: no password was given. The collection goes on." :
			"Could not stop it. The collection goes on; click Stop to try again.");
		refresh();
		return;
	}
	gStopAt = CFAbsoluteTimeGetCurrent();          /* from when the password was given */
	say("Stopping\xE2\x80\xA6");
}
static void againPressed(id self, SEL _c, id sender) { toIdle(); }
static void comboPicked(id self, SEL _c, id sender) {   /* ctl7f: click: the chosen kind; the arrow's menu: that kind */
	int k = uiCtlComboKind(gCombo, sender);
	if (ui_isKind(sender, "NSMenuItem") && k >= 0 && k < gNK && k != gKind) {
		setKind(k);
		prefSetInt("Kind", k);
		toIdle();
	}
	collectPressed(self, _c, sender);
}
static BOOL yes(id self, SEL _c) { return 1; }
static BOOL termAfterClose(id self, SEL _c, id app) { return 1; }
static BOOL winShouldClose(id self, SEL _c, id w) {
	if (w == gLogWin || gState != ST_RUN)
		return 1;
	NSBeep();                                      /* the window stays while a collection runs: Stop first */
	return 0;
}
static unsigned long appShouldTerminate(id self, SEL _c, id app) {
	if (gState != ST_RUN || gRootFor == 1)         /* async: the start's password dialog stays, osascript's */
		return 1;
	id al = m0(m0(C("NSAlert"), "alloc"), "init");
	m1(al, "setMessageText:", ns("Stop collecting and quit?"));
	m1(al, "setInformativeText:", ns("The collection is not finished. Quitting stops it, and nothing more is gathered."));
	m1(al, "addButtonWithTitle:", ns("Don\xE2\x80\x99t Quit"));
	m1(al, "addButtonWithTitle:", ns("Stop and Quit"));
	{   /* acer-esc1: Escape = Don\xE2\x80\x99t Quit, as Return */
		id bs = m0(al, "buttons"), aw = m0(al, "window");
		if (bs && aw && mGetLong(bs, "count") > 0)
			escTwin(m0(aw, "contentView"), ((id (*)(id, SEL, unsigned long))objc_msgSend)(bs, S("objectAtIndex:"), 0UL));
	}
	long a = mGetLong(al, "runModal");
	m0(al, "release");
	if (a != 1001)
		return 0;
	stopRun();
	return gStopping ? 1 : 0;                      /* no password for Stop: stay */
}
/* the pane writes Kind before it opens this app; when the app was open already it only comes to the front */
static void becameActive(id self, SEL _c, id note) {
	if (gState == ST_RUN) {
		gKindPending = 1;                          /* read Kind again when the collection ends */
		return;
	}
	prefReload();
	int k = prefInt("Kind", 0, gNK - 1, gKind);
	if (!kindShown(k))
		k = 0;
	if (k != gKind) {
		setKind(k);
		toIdle();
	}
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
	id am = m1(m0(C("NSMenu"), "alloc"), "initWithTitle:", ns("Collect Logs"));
	menuItem(am, "About Collect Logs", "orderFrontStandardAboutPanel:", "");
	m1(am, "addItem:", m0(C("NSMenuItem"), "separatorItem"));
	menuItem(am, "Hide Collect Logs", "hide:", "h");
	((void (*)(id, SEL, unsigned long))objc_msgSend)(menuItem(am, "Hide Others", "hideOtherApplications:", "h"),
		S("setKeyEquivalentModifierMask:"), (1UL << 19) | (1UL << 20));   /* Option-Command-H */
	menuItem(am, "Show All", "unhideAllApplications:", "");
	m1(am, "addItem:", m0(C("NSMenuItem"), "separatorItem"));
	menuItem(am, "Quit Collect Logs", "terminate:", "q");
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
	gLogItem = menuItem(wm, "Show Log", "toggleLog:", "l");
	m1(gLogItem, "setToolTip:", ns("Opens or closes the window with every line of the collection."));
	m1(wm, "addItem:", m0(C("NSMenuItem"), "separatorItem"));   /* ui7i */
	id av = menuItem(wm, "Show Unavailable Options", "availPicked:", "");
	mLong(av, "setState:", uiAvailShowAll());
	m1(av, "setToolTip:", ns("Also shows, dimmed, the options that do not apply to the chosen kind."));
	m1(gLogItem, "setTarget:", gTarget);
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

/* the type encoding a compiled class gets (a SIMBL plug-in that swizzles it finds the same one) */
#if defined(__arm64__)
#define TERM_ENC "B24@0:8@16"
#elif defined(__LP64__)
#define TERM_ENC "c24@0:8@16"
#else
#define TERM_ENC "c12@0:4@8"
#endif

/* ui7i (owner, 16 Dec: hide and show inactive pop-ups and buttons): Window > Show Unavailable Options */
static void availPicked(id self, SEL _c, id sender) { uiAvailMenuPicked(gWin ? m0(gWin, "contentView") : 0, sender); }
static void build(void) {
	static char kw[2][80];                         /* airport7d: "AirPort & Bluetooth" on 10.4 - 10.6 */
	if (!gCust) {                                  /* clplist7f: only the Acer's Wi-Fi & Bluetooth kind */
		kKind[3] = mon_wifi_text(kKind[3], kw[0], sizeof(kw[0]), darwinMajor());
		kSays[3] = mon_wifi_text(kSays[3], kw[1], sizeof(kw[1]), darwinMajor());
	}
	Class f = newClass((Class)C("NSView"), "AcerLogsFlip");
	if (f) {
		addMethod(f, S("isFlipped"), (IMP)yes, "c@:");
		doneClass(f);
	}
	Class c = newClass((Class)C("NSObject"), "AcerLogsTarget");
	static const struct { const char *sel; IMP imp; } m[] = {
		{"kindPicked:", (IMP)kindPicked}, {"optPicked:", (IMP)optPicked}, {"destPicked:", (IMP)destPicked},
		{"collectPressed:", (IMP)collectPressed}, {"bgSysWork:", (IMP)bgSysWork}, {"bgSysRootWork:", (IMP)bgSysRootWork}, {"comboPicked:", (IMP)comboPicked}, {"againPressed:", (IMP)againPressed}, {"availPicked:", (IMP)availPicked}, {"toggleLog:", (IMP)toggleLog},
		{"windowWillClose:", (IMP)windowWillClose}, {"tick:", (IMP)tick}, {"applicationWillTerminate:", (IMP)rootAbandon}, {"noop:", (IMP)optPicked},
		{"applicationDidBecomeActive:", (IMP)becameActive},
	};
	for (size_t i = 0; i < sizeof(m) / sizeof(m[0]); i++)
		addMethod(c, S(m[i].sel), m[i].imp, "v@:@");
	addMethod(c, S("applicationShouldTerminateAfterLastWindowClosed:"), (IMP)termAfterClose, TERM_ENC);
	addMethod(c, S("windowShouldClose:"), (IMP)winShouldClose, "c@:@");
	addMethod(c, S("askStop:"), (IMP)askStop, "v@:@");
	addMethod(c, S("askEnded:returnCode:contextInfo:"), (IMP)askEnded, "v@:@l^v");   /* logs18 */
	addMethod(c, S("applicationShouldTerminate:"), (IMP)appShouldTerminate, NSUINT_ENC "@:@");
	doneClass(c);
	gTarget = m0(m0(C("AcerLogsTarget"), "alloc"), "init");
	gWin = ((id (*)(id, SEL, NSRect, unsigned long, unsigned long, BOOL))objc_msgSend)(m0(C("NSWindow"), "alloc"),
		S("initWithContentRect:styleMask:backing:defer:"), R(0, 0, W, H), 1 | 2 | 4, 2, 0);
	m1(gWin, "setTitle:", ns("Collect Logs"));
	uiThNoTabs(gWin);                              /* acer-tahoe1 */
	m1(gWin, "setDelegate:", gTarget);
	gView = mRect(m0(C("AcerLogsFlip"), "alloc"), "initWithFrame:", R(0, 0, W, H));
	m1(gWin, "setContentView:", gView);
	m0(gView, "release");

	/* the header: the app's icon, the title and what it does, in the two installer apps' frames */
	id ipath = m1(m0(m0(C("NSBundle"), "mainBundle"), "resourcePath"), "stringByAppendingPathComponent:", ns("AppIcon.icns"));
	id img = m1(m0(C("NSImage"), "alloc"), "initWithContentsOfFile:", ipath);
	if (img) {
		id iv = mRect(m0(C("NSImageView"), "alloc"), "initWithFrame:", R(20, 14, 64, 64));
		m1(iv, "setImage:", img);
		mLong(iv, "setImageScaling:", C("NSAnimationContext") ? 3 : 0);
		m1(gView, "addSubview:", iv);
		m0(iv, "release");
		m0(img, "release");
	}
	label(R(100, 14, W - 120, 24), "Collect logs for a bug report", 18.0, 1, 0);
	{
		char t[200];
		snprintf(t, sizeof(t), "Puts %s\xE2\x80\x99s logs in one file, ready to attach.", thisName(1));
		gSub = label(R(100, 40, W - 120, 16), t, 11.0, 0, grey(0.30));
		oneLine(gSub, 4);
	}

	/* the choices: what, where, and the two options; a line under them says what the kind gathers */
	mLong(label(R(20, 86, 54, 17), "Collect:", 13.0, 0, grey(0.0)), "setAlignment:", UI_RIGHT);
	gKindP = popup(R(76, 82, 196, 26), "kindPicked:");
	for (int i = 0; i < gNK; i++)
		if (kindShown(i))
			addItem(gKindP, kKind[i]);
	m1(gKindP, "setToolTip:", ns(gNK == 1 ? "What this collects." :
		"What to collect. All Logs is the one to send when you are not sure."));
	if (gNK == 1)                                  /* clplist7f: one kind: nothing to choose */
		mBool(gKindP, "setEnabled:", 0);
	mLong(label(R(COL2 - 8, 86, 60, 17), "Save To:", 13.0, 0, grey(0.0)), "setAlignment:", UI_RIGHT);
	gDestP = popup(R(COL2 + 54, 82, W - 20 - COL2 - 54 + 3, 26), "destPicked:");
	gKindInfo = label(R(78, 109, W - 98, 28), "", 11.0, 0, grey(0.42));
	lastLineEllipsis(gKindInfo);
	gQuick = checkbox(R(78, 142, COL2 - 78 - 8, 18), "Quick (skip the slow parts)", "optPicked:");
	gOther = checkbox(R(COL2, 142, W - 20 - COL2, 18), "Include other installed systems", "optPicked:");

	/* progress: the bar, and under it what is being done (a guided test's instruction: regular size, two lines) */
	gBar = mRect(m0(C("NSProgressIndicator"), "alloc"), "initWithFrame:", R(20, 170, W - 40, 20));
	mLong(gBar, "setStyle:", 0);
	mBool(gBar, "setIndeterminate:", 0);
	mDouble(gBar, "setMinValue:", 0.0);
	mDouble(gBar, "setMaxValue:", 100.0);
	m1(gView, "addSubview:", gBar);
	m0(gBar, "release");
	gStep = label(R(20, 194, W - 40, 34), "", 13.0, 0, grey(0.15));
	lastLineEllipsis(gStep);
	gNote = label(R(20, 230, W - 40, 14), "", 11.0, 0, grey(0.42));   /* "12 seconds left", or the second file */
	oneLine(gNote, 5);                         /* a long file name loses its middle */
	logBuild();

	gLogB = button(R(16, H - 44, 110, 32), "Show Log", "toggleLog:");
	m1(gLogB, "setToolTip:", ns("What the collector does, line by line, in its own window (Window > Show Log, Command-L)."));
	gAgain = button(R(W - 16 - 124 - 132, H - 44, 132, 32), "Collect Again", "againPressed:");
	m1(gAgain, "setToolTip:", ns("Back to the choices, for another collection."));
	mBool(gAgain, "setHidden:", 1);
	gGo = button(R(W - 16 - 124, H - 44, 124, 32), "Collect", "collectPressed:");
	uiAvailNever(gGo);                             /* ui7i */
	uiAvailNever(gAgain);
	uiAvailNever(gLogB);
	m1(gGo, "setKeyEquivalent:", ns("\r"));
	if (C("NSComboButton") && ui_responds(C("NSComboButton"), "comboButtonWithTitle:menu:target:action:") && gNK > 1) {   /* ctl-ok: 13+ test only; uiCtlComboButton builds it */
		/* ctl7f: 13+: one split button: click collects the kind chosen above, the arrow collects another kind */
		id cm = m1(m0(C("NSMenu"), "alloc"), "initWithTitle:", ns("Collect"));
		for (int i = 0; i < gNK; i++)
			if (kindShown(i)) {
				id ki = menuItem(cm, kKind[i], "comboPicked:", "");
				mLong(ki, "setTag:", i);
				m1(ki, "setToolTip:", ns("Collects this kind right away."));
			}
		gCombo = uiCtlComboButton(gView, R(W - 16 - 124, H - 44, 124, 32), "Collect", cm, gTarget, S("comboPicked:"));
		m0(cm, "release");
		mBool(gGo, "setHidden:", gCombo != 0);
	}
}

static NSRect visible(void) {
	NSRect vf = {{0, 0}, {0, 0}};
	id scr = m0(C("NSScreen"), "mainScreen");
	if (scr)
		GET_RECT(&vf, scr, "visibleFrame");
	return vf;
}

static int machineKind(const char *dir) {
#if defined(__arm64__) || defined(__aarch64__)
	(void)dir;
	return MON_NM_MAC;
#else
	char cmd[1400], out[64] = "";
	FILE *f;
	snprintf(cmd, sizeof cmd, "cd '%s' 2>/dev/null && ( TOP=.; . ./Extras/machine-kind.sh; printf '%%s' \"$MACHINE\" ) 2>/dev/null", dir);
	if ((f = popen(cmd, "r"))) {
		if (!fgets(out, sizeof out, f)) out[0] = 0;
		pclose(f);
	}
	if (!strcmp(out, "mac")) return MON_NM_MAC;
	if (out[0]) return MON_NM_LAPTOP;
	out[0] = 0;
	if ((f = popen("/usr/sbin/nvram 4D1FDA02-38C7-4A6A-9CC6-4BCCA8B30102:opencore-version 2>/dev/null", "r"))) {
		if (!fgets(out, sizeof out, f)) out[0] = 0;
		pclose(f);
	}
	return out[0] ? MON_NM_HACK : MON_NM_MAC;
#endif
}

/* clplist7f: the kinds, support folder and preferences domain from this app's Info.plist (the XPS copy); every value
   checked for type, so a broken key leaves the built-in Acer table in place */
static const char *infoStr(id d, const char *key) {   /* ui7m-c: a copy that lives as long as the app */
	static char pool[24576];
	static size_t used;
	id v = d ? m1(d, "objectForKey:", ns(key)) : 0;
	if (!v || !((BOOL (*)(id, SEL, id))objc_msgSend)(v, S("isKindOfClass:"), C("NSString")))
		return 0;
	const char *u = utf8(v);
	size_t n = strlen(u) + 1;
	if (used + n > sizeof(pool))
		return 0;                                  /* never a pointer the pool drain frees: the built-in value stays */
	for (size_t i = 0; i < n; i++)
		pool[used + i] = u[i];
	used += n;
	return pool + used - n;
}
static int infoBool(id d, const char *key) {
	id v = d ? m1(d, "objectForKey:", ns(key)) : 0;
	return v && ((BOOL (*)(id, SEL, id))objc_msgSend)(v, S("isKindOfClass:"), C("NSNumber")) && mGetBool(v, "boolValue");
}
static void clLoad(void) {
	id info = m0(m0(C("NSBundle"), "mainBundle"), "infoDictionary");
	const char *v;
	if ((v = infoStr(info, "CLSupportFolder")) && v[0] == '/') gSupport = v;
	if ((v = infoStr(info, "CLPrefDomain")) && v[0]) gPrefDomain = v;
	if ((v = infoStr(info, "CLPermDomain")) && v[0]) gPermDomain = v;   /* clpermdom */
	id a = info ? m1(info, "objectForKey:", ns("CLKinds")) : 0;
	if (!a || !((BOOL (*)(id, SEL, id))objc_msgSend)(a, S("isKindOfClass:"), C("NSArray")))
		return;
	long n = mGetLong(a, "count");
	int got = 0;
	for (long i = 0; i < n && got < MAXK; i++) {
		id d = ((id (*)(id, SEL, unsigned long))objc_msgSend)(a, S("objectAtIndex:"), (unsigned long)i);
		if (!d || !((BOOL (*)(id, SEL, id))objc_msgSend)(d, S("isKindOfClass:"), C("NSDictionary")))
			continue;
		const char *t = infoStr(d, "Title"), *sc = infoStr(d, "Script");
		if (!t || !t[0] || !sc || !sc[0] || strchr(sc, '/'))
			continue;
		kKind[got] = t;
		kScript[got] = sc;
		kSays[got] = (v = infoStr(d, "Says")) ? v : "";
		gTip[got] = (v = infoStr(d, "QuickTip")) ? v : "Skips the slow parts. It finishes sooner with a little less detail.";
		gRt[got] = infoBool(d, "Root");
		gQ[got] = infoBool(d, "Quick");
		gO[got] = infoBool(d, "Other");
		gOnly[got] = infoStr(d, "Only");           /* logs18 */
		for (v = gOnly[got]; v && *v; v++)
			if (*v < 'a' || *v > 'z')
				{ gOnly[got] = 0; break; }         /* it goes on a command line: a to z or nothing */
		got++;
	}
	if (got) {
		gNK = got;
		gCust = 1;
	}
}

int main(int argc, char **argv, char **envp) {
	envClean(envp);                                /* before anything reads or passes it on */
	id pool = m0(m0(C("NSAutoreleasePool"), "alloc"), "init");
	id app = m0(C("NSApplication"), "sharedApplication");
	clLoad();                                      /* clplist7f */
	gNm = machineKind(SUPPORT);
	const char *home = getenv("HOME");
	snprintf(gDesktop, sizeof(gDesktop), darwinMajor() < 9 ? "/Users/Shared" : "%s/Downloads", home ? home : "");   /* ui7m-c3: Downloads, made when missing */
	gDefDl = home && (access(gDesktop, 0) == 0 || mkdir(gDesktop, 0755) == 0) ? darwinMajor() < 9 ? 2 : 1 : 0;   /* 2 = /Users/Shared: 10.4 has no Downloads folder */
	if (!gDefDl)
		snprintf(gDesktop, sizeof(gDesktop), "%s/Desktop", home ? home : "");
	prefStr("SaveTo", gDest, sizeof(gDest));
	if (!gDest[0] || gDest[0] != '/' || access(gDest, 0) != 0)   /* a folder that is gone: the Desktop again */
		snprintf(gDest, sizeof(gDest), "%s", gDesktop);
	int k = prefInt("Kind", 0, gNK - 1, 0);
	for (int i = 1; i + 1 < argc; i++)             /* "-kind N" when started directly (Launch Services adds -psn_...) */
		if (!strcmp(argv[i], "-kind") && argv[i + 1][0] >= '0' && argv[i + 1][0] < '0' + gNK && !argv[i + 1][1]) {
			k = argv[i + 1][0] - '0';
			prefSetInt("Kind", k);
		}
	build();
	setKind(k);
	prefSetInt("Quick", 0);                        /* logs18: never ticked from an earlier run */
	mLong(gQuick, "setState:", 0);
	mLong(gOther, "setState:", prefInt("IncludeOther", 0, 1, 1));
	fillDest();
	mainMenu(app);
	m1(app, "setDelegate:", gTarget);
	bar(0, 0);
	gState = ST_IDLE;
	hintIdle();
	refresh();
	m0(gWin, "center");
	uiCtlCompact(gView);                           /* ctl7f: 26 keeps the 1280x800 fit */
	uiThClipTree(gView);                           /* acer-tahoe1: sdk 26 stamp: keep pre-14 clipping */
	uiFitTree(gView);
	((void (*)(id, SEL, id))objc_msgSend)(gWin, S("makeKeyAndOrderFront:"), (id)0);
	mBool(app, "activateIgnoringOtherApps:", 1);
	m0(pool, "drain");
	m0(app, "run");
	return 0;
}
