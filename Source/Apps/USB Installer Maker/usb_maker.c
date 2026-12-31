/*
 * USB Installer Maker.app (AspireSMC 2.8, 21 Nov 2026) - one window in front of make-installer-usb.command, made like
 * Install Acer EFI (on request): the same cards, status line,
 * progress bar and output box, the same one administrator password, the same blue-gauge laptop family icon (amber,
 * with a USB stick). It replaces the 19 Nov bash + osascript dialogs.
 *
 * Choices, all from the script's own list (EFI5920G_LIST=1, as the user, nothing written): the release (10.4 - 26),
 * where its installer comes from (an Install app / DVD image / installer image found on this Mac, Apple's full
 * installer, Apple's recovery image, or a file chosen here) and the stick (external disks only). Make Stick... asks
 * once (everything on the stick is erased), then runs the script's batch mode as root through "do shell script ... with
 * administrator privileges" in the background: EFI5920G_BATCH=1 + _REL / _SRC / _DISK / _CONFIRM, and
 * EFI5920G_PROGRESS for "P <percent> <step>" and, while downloading, "D <bytes> <total> <file>" lines; a 0.25 s timer
 * reads them and the output. The downloads and the log are given back to the user afterwards (the run is root).
 *
 * 3.0.3 (3 Dec, 1529x A-USB-1): a stick plugged in or taken out shows up by itself (watchVolumes), and after a good run
 * the stick's EFI partition is kept out of Spotlight and fseventsd (espq in makePressed).
 *
 * Plain C on the Objective-C runtime like the pane and Install Acer EFI (no SDK): clang 18 + ld64.lld, hand-written
 * .tbd stubs, -platform_version macos 10.6, LC_UNIXTHREAD (../menubar/mkthread.py). Mac OS X 10.6 and later, x86_64;
 * on 10.4 / 10.5 make-installer-usb.command in Terminal does the same.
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
typedef float CGFloat;                         /* 27 Nov: the i386 slice (Mac OS X 10.4 / 10.5) */
#endif
typedef struct { CGFloat x, y; } NSPoint;
typedef struct { CGFloat width, height; } NSSize;
typedef struct { NSPoint origin; NSSize size; } NSRect;
extern void NSBeep(void);
extern id objc_getClass(const char *name);
extern SEL sel_registerName(const char *name);
extern id objc_msgSend(id self, SEL op, ...);
#ifdef __i386__
/* 27 Nov (on request): 10.4 has no objc_allocateClassPair & co.
   (weak: NULL there); ../menubar/mon_objc1.h makes the classes the 10.4 way, as the 32-bit menu bar app does */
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
extern unsigned getuid(void);
extern unsigned getgid(void);
extern int getpid(void);
extern int atoi(const char *s);
extern long long atoll(const char *s);
extern char *strchr(const char *s, int c);
extern char *strrchr(const char *s, int c);
extern void *dlsym(void *handle, const char *name);
#if defined(__arm64__) || defined(__aarch64__)
/* 2.8.4 (on request): the arm64 slice for Apple silicon - no _stret there, NSRect
   comes back in registers through objc_msgSend */
#define GET_RECT(dst, obj, sel) (*(dst) = ((NSRect (*)(id, SEL))objc_msgSend)((obj), S(sel)))
#else
extern void objc_msgSend_stret(void);
/* 27 Nov (1529e): typed as returning NSRect, so the compiler knows the method pops the hidden struct pointer on i386
   (ret $4). The old void (*)(NSRect *, id, SEL) cast left the stack 4 bytes off after each call, and the next
   uncached objc_msgSend (movdqa) crashed the i386 slice at launch: 10.11 crash report, EXC_I386_GPFLT in alloc. */
#define GET_RECT(dst, obj, sel) (*(dst) = ((NSRect (*)(id, SEL))objc_msgSend_stret)((obj), S(sel)))
#endif
extern void *dlopen(const char *path, int mode);
extern char *getenv(const char *name);
#include "../menubar/mon_notify.h"                /* 2.9.8: Growl / Notification Center notices */
#include "../menubar/mon_names.h"                 /* 3.0: "this Hackintosh" / "this Mac" (owner: never "this Mac" on a hackintosh) */
#include "../common/ui_native.h"            /* acer-mac-ui-design: controls fit their text on every OS */
#include "ui_controls.h"                  /* ctl7f: big main button (11+), compact metrics (26) */
#include "../common/ui_tahoe.h"                 /* acer-tahoe1: Tahoe helpers, all runtime-gated */
#include "../common/ui_switch.h"         /* dump1: uiToggle (NSSwitch 10.15+, a check box before) */
#include "../common/ask7j.h"            /* ui7j: "@@ASK" questions from make-installer-usb.command */
static char gAskEnv[120], gAskUsed[120], gAskQ[300];   /* ui7j: Yes for the next run, what this run had, the question */
static int gAskRerun;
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
static void mDouble(id o, const char *s, double v) { ((void (*)(id, SEL, double))objc_msgSend)(o, S(s), v); }
static id mFloat(id o, const char *s, CGFloat v) { return ((id (*)(id, SEL, CGFloat))objc_msgSend)(o, S(s), v); }
static void mSel(id o, const char *s, SEL v) { ((void (*)(id, SEL, SEL))objc_msgSend)(o, S(s), v); }
static NSRect R(CGFloat x, CGFloat y, CGFloat w, CGFloat h) { NSRect r = {{x, y}, {w, h}}; return r; }
static id ns(const char *u) {
	id s = ((id (*)(id, SEL, const char *))objc_msgSend)(C("NSString"), S("stringWithUTF8String:"), u ? u : "");
	return s ? s : m0(C("NSString"), "string");
}
static const char *utf8(id s) { return s ? ((const char *(*)(id, SEL))objc_msgSend)(s, S("UTF8String")) : ""; }
static id font(CGFloat size, int bold) { return mFloat(C("NSFont"), bold ? "boldSystemFontOfSize:" : "systemFontOfSize:", size); }
static id white(CGFloat w, CGFloat a) {
	return ((id (*)(id, SEL, CGFloat, CGFloat))objc_msgSend)(C("NSColor"), S("colorWithCalibratedWhite:alpha:"), w, a);
}
/* 2.8.4 (on request): on 10.14+ (NSColor controlAccentColor exists) the text greys
   are the system's label colours, which follow Light / Dark (Info.plist NSRequiresAquaSystemAppearance NO lets the
   10.6-SDK Intel slice follow it; the arm64 slice is linked on a newer SDK). 10.6 - 10.13: the greys as before. */
static int darkAware(void) {
	static int d = -1;
	if (d < 0)
		d = ((BOOL (*)(id, SEL, SEL))objc_msgSend)(C("NSColor"), S("respondsToSelector:"), S("controlAccentColor")) ? 1 : 0;   /* sel-os: 10.14 */
	return d;
}
static id sysColor(const char *name) { return m0(C("NSColor"), name); }
static id grey(CGFloat w) {
	if (darkAware())
		return sysColor(w <= 0.2 ? "labelColor" : "secondaryLabelColor");
	return white(w, 1.0);
}

/* 3.0.1 (26 Nov, evening): the quit-on-close method gets a compiled class's type encoding (no ZKSwizzle mismatch
   line at every start on the owner's 10.6 laptop); the summary line said 2.9.4. */
/* 3.0 (on request, like Install Acer EFI): wider than tall like Install Acer EFI (was
   620 x 700 with the output in the window); the output is in its own window, Window > Show Log (Command-L) */
#define W 740
#define H 612                                    /* ui7j (A10): 20 pt between sections, status 8 / bar 12 / buttons */
#define LX 36
#define LW 120
#define CX (LX + LW)
#define CW (W - CX - 36)

static id gWin, gView, gTarget;
static id gRel, gRelInfo, gSrcP, gSrcInfo, gDisk, gDiskInfo, gRescan, gStatus, gBar, gText, gMake, gLogB, gInfo;
static id gLogWin, gLogItem;                   /* 3.0: the log window and its Window menu item */
/* r1 (owner, 24 Dec 2026: the expert choices behind one button): Basic is the default and is enough to make a stick.
   gAdv is 1 in the Advanced view and 0 in Basic; it is kept in this app's own preferences under InstallerAdvanced (0 or
   missing = Basic), read in build() and written by advPressed:. Advanced alone shows the BIOS / picker-input pop-up, the
   Startup row with the setup pop-up, the device rows and their line, the hardware dump switch, the Options menu, Window >
   Open Log File in Console, the header's source line, the distro item of System and the installer's path.
   Hidden is never switched off: every one of them keeps its setting and is sent as before, so a stick made in Basic is
   the stick the defaults make. A choice changed in Advanced stays in force in Basic; the window then says so (advChanged). */
static int gAdv;
static id gAdvB, gAdvItem, gOptItem, gConItem;
static int advPref(int set, int v) {           /* NSUserDefaults, as Show Unavailable Options is kept (ui_anim.h) */
	id d = m0(C("NSUserDefaults"), "standardUserDefaults");
	if (!d)
		return 0;
	if (set)
		((void (*)(id, SEL, BOOL, id))objc_msgSend)(d, S("setBool:forKey:"), (BOOL)(v != 0), ns("InstallerAdvanced"));
	return set ? v : ((BOOL (*)(id, SEL, id))objc_msgSend)(d, S("boolForKey:"), ns("InstallerAdvanced")) != 0;
}
/* 2.9.2 (owner: the USB maker's dropdowns): the laptop the stick is for and its start-up build, from install-efi.command's
   own lists (EFI5920G_LIST=laptops / info); they go to the script as EFI5920G_LAPTOP / EFI5920G_BUILD */
#define UI_DUMP_SWITCH 1
static id gDumpT;                              /* dump1: Hardware Dump at Every Start */
static id gLapP, gBuildP, gSideP;              /* 2.9.4: gSideP = BIOS (5920 / 5920G) or picker-input variant (others) */
static id gMaker, gEra;                        /* 3.0.2: Maker > era > model, as in Install Acer EFI */
static id gQP, gQAdd, gQDel, gQInfo;           /* 3.0.2: the installers that go on the stick */
static CGFloat gLapY;
#define MAXL 192                               /* 3.0.2: + the MORE-LAPTOPS models (M lines), as Install Acer EFI */
static struct { char id[48], name[64], hint[200], vst[200], maker[16], era[40]; int more, year; } gLp[MAXL];
static int gNLp, gHaveRel;
static int gOrd[MAXL], gNOrd, gLapMap[MAXL], gNLap;   /* 3.0.2: gLp indexes in the picker's order / in the model popup */
static char gDet[24], gWantLap[24];
static int gWantBuild = -1;
static char gDir[1024], gScript[1200];

/* ---- what the script lists (EFI5920G_LIST=1): REL|id|name|download|recovery, SRC|id|path|label, DISK|id|desc ---- */
#define MAXR 24
#define MAXS 48
#define MAXD 16
static struct { char id[12], name[64], grp[24]; int dl, rec; } gR[MAXR];   /* 3.0.2: grp = GRP line */
static struct { char id[12], path[1024], label[200]; } gS[MAXS];
static struct { char id[16], desc[200]; int fit; char title[300]; } gD[MAXD];   /* r1: title = its item in the pop-up (fillDisks), for the Erase question */
#define MAXSD 8                                /* sd7h: the SD cards the list found (SD|disk|kind|size) */
static struct { char disk[16], kind[12], size[24]; } gSd[MAXSD];
static int gNSd;
static void sdAddMissing(void);
static void sdTitleD(int d, char *t, size_t n);
static void sdIconsD(void);
#define SD_SH \
	"sdm=$(/usr/sbin/ioreg -w0 -l -p IOService 2>/dev/null | /usr/bin/awk '/\\+-o / { i = index($0, \"+-o \"" \
	"); c = $0; sub(/.*<class /, \"\", c); sub(/[, >].*/, \"\", c); n = substr($0, i + 4); sub(/  *<class.*/," \
	" \"\", n); for (k in cl) if (k + 0 >= i) { delete cl[k]; delete nm[k] } cl[i] = c; nm[i] = n; d = i; n" \
	"ext } /\"BSD Name\" = \"disk[0-9]*\"/ { b = $0; sub(/.*\"BSD Name\" = \"/, \"\", b); sub(/\".*/, \"\", b); if (b" \
	" !~ /^disk[0-9]+$/) next; t = \"\"; u = \"\"; for (k in cl) if (k + 0 <= d) { if (cl[k] ~ /IOSDHCIBlockD" \
	"evice|VoodooSDHC/) t = \"sdhci\"; else if (cl[k] ~ /AppleSDXC/ && t == \"\") t = \"apple\"; else if (cl[k]" \
	" ~ /RealtekSDXC|RealtekCardReader|Sinetek_rtsx|SDDisk/ && t == \"\") t = \"realtek\"; if (cl[k] ~ /^IOUS" \
	"B(Host)?Device$/ && nm[k] ~ /Card Reader|SD|MMC|Multi-Card/) u = \"usb\" } if (t == \"\") t = u; if (t !" \
	"= \"\") print b, t }'); for d in $(/usr/sbin/diskutil list 2>/dev/null | /usr/bin/sed -n 's;^/dev/\\(di" \
	"sk[0-9][0-9]*\\).*;\\1;p'); do i=$(/usr/sbin/diskutil info \"$d\" 2>/dev/null); k=$(echo \"$sdm\" | /usr/b" \
	"in/awk -v d=\"$d\" '$1 == d { print $2; exit }'); case \"$(echo \"$i\" | /usr/bin/sed -n 's/^ *Protocol: " \
	"*//p' | /usr/bin/head -1)\" in \"Secure Digital\"|SD) if [ -z \"$k\" ]; then case \"$(echo \"$i\" | /usr/bin" \
	"/sed -n 's/^ *Internal: *//p' | /usr/bin/head -1)\" in Yes*) k=builtin;; *) k=usb;; esac; fi;; *) [ -" \
	"n \"$k\" ] || continue;; esac; s=$(echo \"$i\" | /usr/bin/sed -n -e 's/^ *Disk Size: *\\([0-9.,]* [KMGT]*" \
	"B\\).*/\\1/p' -e 's/^ *Total Size: *\\([0-9.,]* [KMGT]*B\\).*/\\1/p' | /usr/bin/head -1); printf 'SD|%s|%" \
	"s|%s\\n' \"$d\" \"$k\" \"$s\"; done; "
   /* 3.0.2: fit = most installers it holds (FIT) */
static int gNR, gNS, gND;
static char gOwn[1024];                        /* a file chosen with "Choose a File..." (for the current release) */
static char gOwnRel[12];
/* the source pop-up's items: kind 0 = a path (gSrcPath), 1 download, 2 recovery, 3 choose a file */
static int gSrcKind[MAXS + 5], gNSrc;
static char gSrcPath[MAXS + 5][1024];

/* 3.0: real Mac or hackintosh, for "this Mac" / "this Hackintosh": Apple silicon is a Mac; on Intel the EFI folder's
   own Extras/machine-kind.sh answers (as in Install Acer EFI), else OpenCore's NVRAM version says a hackintosh */
static int gNm = -1;
static int gRootWait;                          /* async root: see rootLaunch() */
static int gProbe;                             /* async: kindThread is looking for a run still going */
static int gDiskQ, gDiskAns;                   /* async: diskThread asked / its answer is in gDiskRes */
static int machineKind(const char *dir);
static const char *thisName(int lower) { return mon_this(gNm >= 0 ? gNm : MON_NM_HACK, lower); }

static void shq(const char *in, char *out, size_t n) {
	size_t o = 0;
	if (n < 3)
		return;
	out[o++] = '\'';
	for (; *in && o + 6 < n; in++) {
		if (*in == '\'') {
			out[o++] = '\''; out[o++] = '\\'; out[o++] = '\''; out[o++] = '\'';
		} else
			out[o++] = *in;
	}
	out[o++] = '\'';
	out[o] = 0;
}

/* review 5, item 15: the script the root shell runs comes from the source folder, which is the user's unzipped download
   by design, so it is not required to be root's. Right before it runs, the root shell checks it (ls -ldn, the same on
   BSD ls 10.4 - 26 and in /bin/sh = bash 2.05 / 3.2 or dash): a plain file, not a link, else it prints why, in plain
   words, and nothing runs (exit 1). A group or other write bit is cleared (chmod go-w) and checked again; when it is
   still set, the disk cannot store modes (FAT, exFAT or NTFS: every file is rwxrwxrwx there), so the script is run as
   found and one plain log line says so. The script gets only
   PATH, HOME, USER, LOGNAME, LANG / LC_ALL (when set) and the EFI5920G_* values on its command line: env -i, so nothing
   else of this app's environment (BASH_ENV, TMPDIR and the like) reaches a root shell script. */
#define SAFE_SCRIPT(f, name) "S5920=" f " && case $(/bin/ls -ldn \"$S5920\" 2>/dev/null) in -*) ;; *) echo \"" name \
	" was not run, and nothing was changed: it is a link or not a plain file. Download a fresh copy and try again.\"; " \
	"false;; esac && case $(/bin/ls -ldn \"$S5920\") in -????[!w]??[!w]*) ;; *) /bin/chmod go-w \"$S5920\" 2>/dev/null; " \
	"case $(/bin/ls -ldn \"$S5920\") in -????[!w]??[!w]*) ;; *) echo \"Note: " name " is on a FAT or exFAT disk, which " \
	"cannot lock files, so it was run as found.\";; esac;; esac && "
static const char *rootEnv(const char *home) {
	static char b[4000];
	char q[700];
	const char *u = getenv("USER");
	shq(home, q, sizeof(q));
	int k = snprintf(b, sizeof(b), "/usr/bin/env -i PATH=/usr/bin:/bin:/usr/sbin:/sbin HOME=%s", q);
	if (u && u[0]) {
		shq(u, q, sizeof(q));
		k += snprintf(b + k, sizeof(b) - k, " USER=%s LOGNAME=%s", q, q);
	}
	static const char *const lc[2] = {"LANG", "LC_ALL"};
	for (int i = 0; i < 2; i++) {
		const char *v = getenv(lc[i]);
		if (v && v[0]) {
			shq(v, q, sizeof(q));
			k += snprintf(b + k, sizeof(b) - k, " %s=%s", lc[i], q);   /* at most 3530 bytes in all */
		}
	}
	return b;
}
static void chomp(char *s) {
	size_t l = strlen(s);
	while (l && (s[l - 1] == '\n' || s[l - 1] == '\r'))
		s[--l] = 0;
}
static int splitBar(char *line, char **f, int max) {   /* |-separated fields, in place */
	int n = 0;
	chomp(line);
	f[n++] = line;
	for (char *p = line; *p && n < max; p++)
		if (*p == '|') {
			*p = 0;
			f[n++] = p + 1;
		}
	return n;
}
/* the script's list, made by a background shell (it looks through Downloads, the home folder and every mounted volume
   for installers: seconds) - the 0.25 s timer picks the file up when it is complete, the window never stalls */
static int gListing;
static char gListFile[256];
/* one private folder (0700) for this run of the app: the root jobs' output and progress and the lists read back live here,
   never under a name in /tmp that another account could make first. "" while it could not be made. */
#include "../common/run_dir.h"
static char gRunDir[48];
static const char *runDir(void) {
	extern char *mkdtemp(char *path);
	if (gRunDir[0] && !runDirOk(gRunDir))          /* c7b I1: macOS cleared it: a new one, never the old name again */
		gRunDir[0] = 0;
	if (!gRunDir[0]) {
		snprintf(gRunDir, sizeof(gRunDir), "/tmp/acer-root-%u-usb-XXXXXX", getuid());
		if (!mkdtemp(gRunDir))
			gRunDir[0] = 0;
	}
	return gRunDir[0] ? gRunDir : "/var/empty";    /* nobody can write there; runRoot refuses */
}
static void runClean(void);
extern int system(const char *cmd);
extern int unlink(const char *path);
extern int rmdir(const char *path);
extern char *mkdtemp(char *path);
extern size_t confstr(int name, char *buf, size_t len);
static void listDone(void);
static char gListDir[256];
/* B4 (review 3, 9 Dec): the list goes into a folder only this user can open, made by mkdtemp in the user's own temporary
   folder (confstr _CS_DARWIN_USER_TEMP_DIR = 65537, 10.5+; /tmp on 10.4), and the folder is removed once it is read */
static int listDir(void) {
	char tmp[200];
	size_t l = confstr(65537, tmp, sizeof(tmp));
	if (l > 1 && l <= sizeof(tmp)) {
		snprintf(gListDir, sizeof(gListDir), "%s%sacer-usb-list.XXXXXX", tmp, tmp[l - 2] == '/' ? "" : "/");
		if (mkdtemp(gListDir))
			return 0;
	}
	snprintf(gListDir, sizeof(gListDir), "/tmp/acer-usb-list.XXXXXX");
	if (mkdtemp(gListDir))
		return 0;
	gListDir[0] = 0;
	return -1;
}
#include "../common/bg_sys7m.h"               /* ui7m-c5: launchers start on a worker thread */
static void listStart(void) {
	char q[1300], qf[300];
	static char cmd[8000];                         /* sd7h: + the SD cards */
	if (listDir() != 0) {                          /* no list: the window says nothing was found, never stays busy */
		gListFile[0] = 0;
		gListing = 1;
		listDone();
		return;
	}
	snprintf(gListFile, sizeof(gListFile), "%s/list", gListDir);
	shq(gScript, q, sizeof(q));
	shq(gListFile, qf, sizeof(qf));
	char qd[1300];
	shq(gDir, qd, sizeof(qd));
	snprintf(cmd, sizeof(cmd), "( /usr/bin/env EFI5920G_LIST=1 EFI5920G_USBLOG=/dev/null /bin/bash %s > %s.part 2>/dev/null; "
		"( cd %s && for w in laptops info; do /usr/bin/env EFI5920G_LIST=$w /bin/bash ./install-efi.command; done ) >> %s.part "
		"2>/dev/null; { %s} >> %s.part 2>/dev/null; mv %s.part %s ) > /dev/null 2>&1 < /dev/null &", q, qf, qd, qf, SD_SH, qf, qf, qf);
	gListing = 1;
	bgSys(cmd);                                     /* ui7m-c5: the shell starts on a worker thread */
}
static int lapById(const char *id) { for (int i = 0; i < gNLp; i++) if (!strcmp(gLp[i].id, id)) return i; return -1; }
/* devslots7e (devopts-1 / devopts-2, 10 Dec 2026): each laptop's device choices, as in Install Acer EFI. O lines (laptop
   id, slot, slot title, option, label, default 1/0, support "first-last:kind:words;..." in Darwin majors) and X lines
   (slot, option found in this machine) come from install-efi.command's laptops list (tab-separated) and again from
   make-installer-usb.command's list mode (O|...|, X|...|): each is kept once. One pop-up per slot, in the contract's
   order, below Startup; a pick that differs from what the script does with the variable unset goes to
   make-installer-usb.command as EFI5920G_PRESET_DEVICES="wifi=bcm4311 bt=none" (it reaches install-efi unchanged).
   No O lines (an older script): the window is as before. */
#define MAXDO 4000                                 /* vtd7i: was 2400 (+ the vtd rows) */
#define MAXSLOT 10                                 /* vtd7i: was 8 (devtitle7h; + reader, vtd) */
#define MAXSOPT 40
static struct { char lap[48], slot[16], title[40], opt[24], label[100], sup[512]; int def; } gDo[MAXDO];   /* vtd7i: support up to 511 (vtd "on" with held-off ranges) */   /* devtitle7h: any slot, its own title */   /* devslots7f: support up to 255 (the real lines: 197) */
static int gNDo;
static struct { char slot[16], opt[24]; } gDx[16];
static int gNDx;
static int gDevL = -2, gDevR = -2, gNSlot, gSlotN[MAXSLOT], gSlotIdx[MAXSLOT][MAXSOPT], gSlotBase[MAXSLOT], gSlotLast = -1;
static id gSlotLab[MAXSLOT], gSlotPop[MAXSLOT], gDevLine, gUsbBox, gUsbQL, gUsbSL;
static void devO(char **f) {                       /* id slot title option label default support */
	for (int i = 0; i < gNDo; i++)
		if (!strcmp(gDo[i].lap, f[0]) && !strcmp(gDo[i].slot, f[1]) && !strcmp(gDo[i].opt, f[3]))
			return;
	if (gNDo >= MAXDO)
		return;
	snprintf(gDo[gNDo].lap, sizeof(gDo[0].lap), "%s", f[0]);
	snprintf(gDo[gNDo].slot, sizeof(gDo[0].slot), "%s", f[1]);
	snprintf(gDo[gNDo].title, sizeof(gDo[0].title), "%s", f[2]);
	snprintf(gDo[gNDo].opt, sizeof(gDo[0].opt), "%s", f[3]);
	snprintf(gDo[gNDo].label, sizeof(gDo[0].label), "%s", f[4]);
	gDo[gNDo].def = f[5][0] == '1';
	snprintf(gDo[gNDo].sup, sizeof(gDo[0].sup), "%s", f[6]);
	gNDo++;
}
static void devX(const char *slot, const char *opt) {
	for (int i = 0; i < gNDx; i++)
		if (!strcmp(gDx[i].slot, slot))
			return;
	if (gNDx >= 16)
		return;
	snprintf(gDx[gNDx].slot, sizeof(gDx[0].slot), "%s", slot);
	snprintf(gDx[gNDx].opt, sizeof(gDx[0].opt), "%s", opt);
	gNDx++;
}
static int devLine1(char *line) {                  /* 1: an O or X line (either separator), kept */
	char sep = line[1], *t[9];
	if ((line[0] != 'O' && line[0] != 'X') || (sep != '\t' && sep != '|'))
		return 0;
	int k = 0;
	chomp(line);
	t[k++] = line;
	for (char *c = line; *c && k < 9; c++)
		if (*c == sep) {
			*c = 0;
			t[k++] = c + 1;
		}
	if (line[0] == 'O' && k >= 8)
		devO(t + 1);
	else if (line[0] == 'X' && k == 3)
		devX(t[1], t[2]);
	return 1;
}
static void listAll(void) {
	char line[2048], *f[6];
	gNR = gNS = gND = 0;
	gNSd = 0;                                      /* sd7h */
	gNLp = gHaveRel = gNOrd = 0;
	gDet[0] = 0;
	gNDo = gNDx = 0;                               /* devslots7e */
	gDevL = -2;
	FILE *p = fopen(gListFile, "r");
	if (!p)
		return;
	while (fgets(line, sizeof(line), p)) {
		if (devLine1(line))                        /* devslots7e: O / X */
			continue;
		if ((line[0] == 'L' || line[0] == 'D' || line[0] == 'B' || line[0] == 'M' || line[0] == 'P') &&
		    (line[1] == '\t' || line[1] == '\n' || !line[1])) {
			char *t[9];                                /* install-efi.command's lists are tab-separated */
			int k = 0;
			chomp(line);
			t[k++] = line;
			for (char *c = line; *c && k < 9; c++)
				if (*c == '\t') {
					*c = 0;
					t[k++] = c + 1;
				}
			if (line[0] == 'L' && k >= 5 && gNLp < MAXL) {
				memset(&gLp[gNLp], 0, sizeof(gLp[0]));
				snprintf(gLp[gNLp].id, sizeof(gLp[0].id), "%s", t[1]);
				snprintf(gLp[gNLp].name, sizeof(gLp[0].name), "%s", t[2]);
				snprintf(gLp[gNLp].hint, sizeof(gLp[0].hint), "%s", t[4]);
				snprintf(gLp[gNLp].vst, sizeof(gLp[0].vst), "%s", k >= 7 ? t[6] : "");
				gNLp++;
			} else if (line[0] == 'M' && k >= 7 && gNLp < MAXL) {   /* 3.0.2: id, maker, era, name, Mac model, LaptopSMC */
				memset(&gLp[gNLp], 0, sizeof(gLp[0]));
				snprintf(gLp[gNLp].id, sizeof(gLp[0].id), "%s", t[1]);
				snprintf(gLp[gNLp].maker, sizeof(gLp[0].maker), "%s", t[2]);
				snprintf(gLp[gNLp].era, sizeof(gLp[0].era), "%s", t[3]);
				snprintf(gLp[gNLp].name, sizeof(gLp[0].name), "%s", t[4]);
				gLp[gNLp].more = 1;
				gNLp++;
			} else if (line[0] == 'P' && k >= 6 && gNOrd < MAXL) {  /* 3.0.2: maker, era, id, name, L / M, hint, year */
				int q = lapById(t[3]);
				if (q >= 0) {
					snprintf(gLp[q].maker, sizeof(gLp[0].maker), "%s", t[1]);
					snprintf(gLp[q].era, sizeof(gLp[0].era), "%s", t[2]);
					if (gLp[q].more && k >= 7)
						snprintf(gLp[q].hint, sizeof(gLp[0].hint), "%s", t[6]);
					gLp[q].year = k >= 8 ? atoi(t[7]) : 0;
					gOrd[gNOrd++] = q;
				}
			} else if (line[0] == 'D' && k >= 2)
				snprintf(gDet, sizeof(gDet), "%s", t[1]);
			else if (line[0] == 'B')
				gHaveRel = 1;
			continue;
		}
		int n = splitBar(line, f, 6);
		if (!strcmp(f[0], "REL") && n >= 5 && gNR < MAXR) {
			snprintf(gR[gNR].id, sizeof(gR[gNR].id), "%s", f[1]);
			snprintf(gR[gNR].name, sizeof(gR[gNR].name), "%s", f[2]);
			gR[gNR].dl = !strcmp(f[3], "download");
			gR[gNR].rec = !strcmp(f[4], "recovery");
			gR[gNR].grp[0] = 0;
			gNR++;
		} else if (!strcmp(f[0], "GRP") && n >= 3) {   /* 3.0.2: releases with the same value share a stick */
			for (int i = 0; i < gNR; i++)
				if (!strcmp(gR[i].id, f[1]))
					snprintf(gR[i].grp, sizeof(gR[0].grp), "%s", f[2]);
		} else if (!strcmp(f[0], "SRC") && n >= 4 && gNS < MAXS && !strstr(f[2], "/expanded-") && strncmp(f[2], "expanded-", 9)) {   /* ui7j */
			snprintf(gS[gNS].id, sizeof(gS[gNS].id), "%s", f[1]);
			snprintf(gS[gNS].path, sizeof(gS[gNS].path), "%s", f[2]);
			snprintf(gS[gNS].label, sizeof(gS[gNS].label), "%s", f[3]);
			gNS++;
		} else if (!strcmp(f[0], "SD") && n >= 3 && gNSd < MAXSD && !strncmp(f[1], "disk", 4)) {   /* sd7h */
			snprintf(gSd[gNSd].disk, sizeof(gSd[0].disk), "%s", f[1]);
			snprintf(gSd[gNSd].kind, sizeof(gSd[0].kind), "%s", f[2]);
			snprintf(gSd[gNSd].size, sizeof(gSd[0].size), "%s", n >= 4 ? f[3] : "");
			gNSd++;
		} else if (!strcmp(f[0], "DISK") && n >= 3 && gND < MAXD) {
			snprintf(gD[gND].id, sizeof(gD[gND].id), "%s", f[1]);
			snprintf(gD[gND].desc, sizeof(gD[gND].desc), "%s", f[2]);
			gD[gND].fit = -1;
			gND++;
		} else if (!strcmp(f[0], "FIT") && n >= 3 && gND > 0 && gD[gND - 1].fit < 0)   /* 3.0.2: follows its DISK line */
			gD[gND - 1].fit = atoi(f[2]);
	}
	if (!gNOrd)                                    /* an older install-efi.command: no P lines */
		for (int i = 0; i < gNLp && gNOrd < MAXL; i++) {
			if (!gLp[i].maker[0]) {
				const char *sp = strchr(gLp[i].name, ' ');
				snprintf(gLp[i].maker, sizeof(gLp[0].maker), "%.*s", sp ? (int)(sp - gLp[i].name) : 15, gLp[i].name);
			}
			gOrd[gNOrd++] = i;
		}
	sdAddMissing();                                /* sd7h */
	fclose(p);
	unlink(gListFile);
	if (gListDir[0])
		rmdir(gListDir);              /* B4 */
	gListDir[0] = 0;
}

/* ---- views (the Install Acer EFI look) ---- */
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
/* UI round 2: an info line that stays one line; a longer text is shortened with an ellipsis (4 at the end, 5 in the
   middle: a path keeps its file name). NSCell's setLineBreakMode: is there from 10.4. */
static void oneLine(id t, long mode) {
	id c = m0(t, "cell");
	mBool(c, "setWraps:", 0);
	mLong(c, "setLineBreakMode:", mode);
}
/* UI round 2: NSPopUpButton's addItemWithTitle: removes an older item with the same title, and the lists behind the
   pop-ups are read by item index. Each item goes in under a title no other item has and is named afterwards, so two
   installers or disks with the same words both stay. */
static void addItem(id p, const char *title) {
	char tmp[24];
	snprintf(tmp, sizeof(tmp), "\x01%ld", mGetLong(p, "numberOfItems"));
	m1(p, "addItemWithTitle:", ns(tmp));
	m1(m0(p, "lastItem"), "setTitle:", ns(title));
	m0(p, "synchronizeTitleAndSelectedItem");
}
#if defined(__arm64__) || defined(__aarch64__)
#define UI_RIGHT 2L
#else
#define UI_RIGHT 1L
#endif
/* acer-mac-ui-design: form labels end with a colon and are right-aligned against their controls */
static id rowLabel(CGFloat y, const char *text) {
	char b[96];
	snprintf(b, sizeof(b), "%s:", text);
	id t = label(R(LX, y + 4, LW - 8, 17), b, 13.0, 0, grey(0.0));   /* ui7j: form labels in the body font */
	((void (*)(id, SEL, long))objc_msgSend)(t, S("setAlignment:"), UI_RIGHT);
	return t;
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
static id popup(NSRect r, const char *action) {
	id p = ((id (*)(id, SEL, NSRect, BOOL))objc_msgSend)(m0(C("NSPopUpButton"), "alloc"), S("initWithFrame:pullsDown:"), r, 0);
	m1(p, "setFont:", font(12.0, 0));
	m1(p, "setTarget:", gTarget);
	mSel(p, "setAction:", S(action));
	m1(gView, "addSubview:", p);
	m0(p, "release");
	return p;
}
static void card(CGFloat y, CGFloat h, const char *title) {
	label(R(20, y - 4, W - 40, 18), title, 13.0, 1, grey(0.0));   /* ui7j (A9, A10): bold 13, 6 pt above its box */
	id b = mRect(m0(C("NSBox"), "alloc"), "initWithFrame:", R(20, y + 20, W - 40, h));
	gUsbBox = b;                                   /* devslots7e: the last one (What) grows with the device rows */
	if (!((BOOL (*)(id, SEL, SEL))objc_msgSend)(b, S("respondsToSelector:"), S("setFillColor:"))) {   /* sel-os: 10.5 (the custom NSBox) */
		mLong(b, "setTitlePosition:", 0);          /* 27 Nov: 10.4 has no custom box: a plain grouped box */
		((void (*)(id, SEL, id, long, id))objc_msgSend)(gView, S("addSubview:positioned:relativeTo:"), b, -1L, (id)0);
		m0(b, "release");
		return;
	}
	mLong(b, "setBoxType:", 4);
	mLong(b, "setTitlePosition:", 0);
	mLong(b, "setBorderType:", 1);
	mFloat(b, "setCornerRadius:", 6.0);
	mFloat(b, "setBorderWidth:", 1.0);
	m1(b, "setBorderColor:", darkAware() ? sysColor("separatorColor") : white(0.0, 0.13));
	m1(b, "setFillColor:", darkAware() ? mFloat(sysColor("controlBackgroundColor"), "colorWithAlphaComponent:", 0.5) : white(1.0, 0.50));
	uiThCard(b);                                   /* acer-tahoe2: 12 pt on 26, 10 on 11-15, no hairline on 26 */
	((void (*)(id, SEL, id, long, id))objc_msgSend)(gView, S("addSubview:positioned:relativeTo:"), b, -1L, (id)0);
	m0(b, "release");
}
/* 27 Nov: scrollToEndOfDocument: is 10.6+; 10.4 / 10.5 scroll to the end of the text instead */
static void scrollEnd(id tv) {
	typedef struct { unsigned long location, length; } NSRange;
	if (((BOOL (*)(id, SEL, SEL))objc_msgSend)(tv, S("respondsToSelector:"), S("scrollToEndOfDocument:")))
		m1(tv, "scrollToEndOfDocument:", (id)0);
	else
		((void (*)(id, SEL, NSRange))objc_msgSend)(tv, S("scrollRangeToVisible:"),
			(NSRange){(unsigned long)mGetLong(m0(tv, "textStorage"), "length"), 0});
}
static void setText(id f, const char *t) { m1(f, "setStringValue:", ns(t)); }
static int gNote;                              /* UI round 2: the status line holds a remark about the last click */
static int gListed;                            /* UI round 2: the script's list was read at least once */
static int gSayLow;                                /* c8: two lines high (4 rows of device pop-ups): all of it in the tooltip */
static CGFloat devWidth(const char *t, id fnt);
static void sayTip(void) {                         /* r1: also when it is longer than its three lines */
	id t = m0(gStatus, "stringValue");
	m1(gStatus, "setToolTip:", gSayLow || (t && devWidth(utf8(t), font(13.0, 0)) > (W - 40) * 2.7) ? t : (id)0);
}
static void say(const char *t) {
	setText(gStatus, t);
	sayTip();
	gNote = 0;
}
static void note(const char *t) { say(t); gNote = 1; }
static id gTextAttrs;
static id textAttrs(void) {
	if (!gTextAttrs) {
		id keys[2] = {ns("NSFont"), ns("NSColor")};
		id vals[2] = {mFloat(C("NSFont"), "userFixedPitchFontOfSize:", 11.0), grey(0.10)};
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
static int gBusy, gRunning, gStopping, gQuitOK;
static void bar(double pct, int busy) {
	mBool(gBar, "setHidden:", !busy && pct <= 0 && !gRunning);   /* r1: no empty bar at rest, as Install Acer EFI */
	mBool(gBar, "setIndeterminate:", busy);
	if (busy)
		m1(gBar, "startAnimation:", (id)0);
	else {
		m1(gBar, "stopAnimation:", (id)0);
		mDouble(gBar, "setDoubleValue:", pct);
	}
}

/* ---- the choices ---- */
static int selIndex(id p) { return (int)mGetLong(p, "indexOfSelectedItem"); }
static int curR(void) { int i = selIndex(gRel); return i >= 0 && i < gNR ? i : -1; }
static int curD(void) { int i = selIndex(gDisk); return i >= 0 && i < gND ? i : -1; }
static int curSrc(void) { int i = selIndex(gSrcP); return i >= 0 && i < gNSrc && gSrcKind[i] != 4 ? i : -1; }   /* r1: 4 = the separator */
static int gQuitStop;                          /* c9e: quit when the run that is being stopped has ended */
static const char *base(const char *p) { const char *s = strrchr(p, '/'); return s && s[1] ? s + 1 : p; }

static void addSrc(int kind, const char *path, const char *title) {
	if (gNSrc >= MAXS + 5)
		return;
	gSrcKind[gNSrc] = kind;
	snprintf(gSrcPath[gNSrc], sizeof(gSrcPath[0]), "%s", path ? path : "");
	addItem(gSrcP, title);
	gNSrc++;
}
static void addSrcLine(void) {                     /* r1: a separator before Choose; kind 4, which nothing can pick */
	if (!gNSrc || gNSrc >= MAXS + 4)
		return;
	gSrcKind[gNSrc] = 4;
	gSrcPath[gNSrc++][0] = 0;
	m1(m0(gSrcP, "menu"), "addItem:", m0(C("NSMenuItem"), "separatorItem"));
}
static int macPlain(void);
static int gSrcMac;                            /* 3.0.6: the sources were filled for Mac (No OpenCore) */
/* distro1 (23 Dec): System's last item, a Hackintosh distro image written with its own boot loader, no OpenCore
   (distro-usb.sh beside make-installer-usb.command; contract in build/distro-usb/NOTES.md). It is after every release, so
   curR() is -1 while it is chosen. gDi: the images, in the order of the Installer From pop-up; each verdict is for one
   laptop (lap). The engine reads sizes from diskutil as 10.6 and later print them, so 10.4 / 10.5 do not show the item. */
#define DIS_DARWIN 10
#define MAXDI 32
static struct { char path[1024], label[120], title[260], verdict[8], reason[300], lap[48], all[900]; int apple; } gDi[MAXDI];
static int gNDi, gDisAt = -1;
static int gDisJob, gDisWant, gDisListed, gDisVol;   /* 1 the list, 2 one image; a list is due; one was read; a disk came or went */
static char gDisSel[1024], gDisOwn[1024], gDisFile[256], gDisJobPath[1024], gDisJobLap[48];
static int curLap(void);
static int distro(void) { return gDisAt >= 0 && selIndex(gRel) == gDisAt; }
/* r1: the item is in System in Advanced only (gDisHave: the engine is in the folder and this system can run it). In
   Basic it stays while it is the one chosen, so nothing is reset, and goes once a release is picked; gDisAt is -1 while
   the item is not there. The releases are items 0 .. gNR - 1 either way. */
#define DIS_ITEM "Hackintosh Distro (Its Own Boot Loader)"
static int gDisHave;
static void disItemSync(void) {
	int want = gDisHave && gNR > 0 && (gAdv || distro());
	if (want == (gDisAt >= 0) || !gListed)
		return;
	if (want) {
		addItem(gRel, DIS_ITEM);                   /* after every release; the release chosen stays chosen */
		gDisAt = gNR;
		return;
	}
	int sel = selIndex(gRel);                      /* a release: distro() is 0 here */
	m0(gRel, "removeAllItems");
	for (int i = 0; i < gNR; i++)
		addItem(gRel, gR[i].name);
	gDisAt = -1;
	if (sel >= 0 && sel < gNR)
		mLong(gRel, "selectItemAtIndex:", sel);
}
static int disCur(void) {                      /* the image chosen, -1 none */
	int i = distro() ? curSrc() : -1;
	return i >= 0 && i < gNDi && gSrcKind[i] == 0 ? i : -1;
}
static void disFill(void) {
	int sel = 0;
	for (int i = 0; i < gNDi; i++) {
		addSrc(0, gDi[i].path, gDi[i].title);
		if (!strcmp(gDi[i].path, gDisSel))
			sel = i;
	}
	addSrcLine();
	addSrc(3, 0, "Choose a Distro Image\xE2\x80\xA6");
	mLong(gSrcP, "selectItemAtIndex:", sel);
	snprintf(gDisSel, sizeof(gDisSel), "%s", gNDi ? gDi[sel].path : "");
}
static void disHide(id v, int h) {             /* hidden by the window itself, which "Show Unavailable Options" respects */
	if (v) {
		mBool(v, "setHidden:", h);                 /* sel-ok: views only, NSView has it from 10.3 */
		uiAvailCodeHidden(v, h);
	}
}
static void fillSources(void) {
	int r = curR();
	char t[300];
	m0(gSrcP, "removeAllItems");
	gNSrc = 0;
	gSrcMac = macPlain();
	if (r < 0) {
		if (distro())                              /* distro1 */
			disFill();
		return;
	}
	int def = -1;
	if (gOwn[0] && !strcmp(gOwnRel, gR[r].id)) {
		snprintf(t, sizeof(t), "%s", base(gOwn));   /* ui7i A8 */
		def = gNSrc;
		addSrc(0, gOwn, t);
	}
	for (int i = 0; i < gNS; i++)
		if (!strcmp(gS[i].id, gR[r].id)) {
			snprintf(t, sizeof(t), "%s", gS[i].label);
			if (def < 0) def = gNSrc;
			addSrc(0, gS[i].path, t);
		}
	if (gR[r].dl) {
		if (def < 0) def = gNSrc;
		addSrc(1, "download", "Full Installer from Apple");
	}
	if (gR[r].rec && !gSrcMac) {                 /* 3.0.6: the script refuses it for a Mac */
		if (def < 0) def = gNSrc;
		addSrc(2, "recovery", "Recovery Image from Apple");
	}
	addSrcLine();
	addSrc(3, 0, "Choose a File\xE2\x80\xA6");
	mLong(gSrcP, "selectItemAtIndex:", def >= 0 ? def : 0);
}
/* 3.0.6: the mode changed: the sources again, the one chosen kept when it is still there (the recovery image is not in
   Mac mode: then the first installer, as for a new system). What was chosen when Mac mode came on (gNNSrc*) comes back
   when it goes off, the recovery image too, if the system is still the same */
static int gNNSrcK = -1;
static char gNNSrcPath[1024], gNNSrcRel[16];
static void srcModeFill(void) {
	if (gSrcMac == macPlain())
		return;
	int s = curSrc(), k = s >= 0 ? gSrcKind[s] : -1, on = !gSrcMac, r = curR();
	char p[1024];
	snprintf(p, sizeof(p), "%s", s >= 0 ? gSrcPath[s] : "");
	if (on) {
		gNNSrcK = k;
		snprintf(gNNSrcPath, sizeof(gNNSrcPath), "%s", p);
		snprintf(gNNSrcRel, sizeof(gNNSrcRel), "%s", r >= 0 ? gR[r].id : "");
	}
	fillSources();
	int sel = -1;
	for (int i = 0; !on && r >= 0 && !strcmp(gNNSrcRel, gR[r].id) && gNNSrcK >= 0 && gNNSrcK != 3 && i < gNSrc && sel < 0; i++)
		if (gSrcKind[i] == gNNSrcK && !strcmp(gSrcPath[i], gNNSrcPath))
			sel = i;
	for (int i = 0; k >= 0 && k != 3 && i < gNSrc && sel < 0; i++)
		if (gSrcKind[i] == k && !strcmp(gSrcPath[i], p))
			sel = i;
	if (sel >= 0)
		mLong(gSrcP, "selectItemAtIndex:", sel);
}
static int curLap(void) { int i = selIndex(gLapP); return i >= 0 && i < gNLap ? gLapMap[i] : -1; }
/* 3.0.2 (on request): Maker > era > model, the makers and eras
   in the picker's order (gOrd), as in Install Acer EFI; the laptop is kept over a Rescan, first time = this laptop, else
   the 5920G */
static char gMkKey[32][16], gEraKey[24][40];
static int gNMk, gNEra;
static const char *curMaker(void) { int i = selIndex(gMaker); return i >= 0 && i < gNMk ? gMkKey[i] : ""; }
static int detL(void) { return gDet[0] ? lapById(gDet) : -1; }
/* 3.0.6 (on request): the Laptop pop-up's last
   item, after every maker (no other index moves): a plain Apple installer, nothing of OpenCore on the stick. A real
   Mac gets it chosen first; a choice made is kept over a Rescan */
static int gMacIdx = -1, gWantMac = -1;
static int macPlain(void) { return gMacIdx >= 0 && selIndex(gMaker) == gMacIdx; }
#define HINT_MAC "A plain Apple installer for a real Mac. Pick a system that Mac can run."
#define HINT_CHOOSE "Choose the stick, the system and where its installer comes from, then click Make Stick."
/* 3.0.6: while Mac (No OpenCore) is chosen, the era, Model, BIOS and Startup pop-ups show one "Not Needed" item, as in
   Install Acer EFI. What they showed is kept here (the laptop by its id) and comes back when a maker is chosen again;
   nothing reads the laptop, build or BIOS choice while gNN is set */
static int gNN, gNNSm, gNNSideM = -1, gNNSide = -1, gNNBuild = -1;
static char gNNLap[24];
static void fillModels(int want) {
	const char *mk = curMaker();
	int e = selIndex(gEra), sel = 0;
	m0(gLapP, "removeAllItems");
	gNLap = 0;
	for (int i = 0; i < gNOrd; i++) {
		int l = gOrd[i];
		if (strcmp(gLp[l].maker, mk) || (e >= 0 && e < gNEra && strcmp(gLp[l].era, gEraKey[e])))
			continue;
		char b[120];
		snprintf(b, sizeof(b), "%s%s", gLp[l].name, l == detL() ? " (This Laptop)" : "");   /* shots7f I04: one space */
		addItem(gLapP, b);
		if (l == want)
			sel = gNLap;
		gLapMap[gNLap++] = l;
	}
	if (!gNLap)
		addItem(gLapP, "Acer Aspire 5920G");
	mLong(gLapP, "selectItemAtIndex:", sel);
}
static void fillEras(int want) {
	const char *mk = curMaker();
	int d = detL(), sel = 0, di = -1;
	char dt[100] = "";
	m0(gEra, "removeAllItems");
	gNEra = 0;
	for (int i = 0; i < gNOrd && gNEra < 24; i++) {
		int l = gOrd[i], k;
		if (strcmp(gLp[l].maker, mk))
			continue;
		for (k = 0; k < gNEra && strcmp(gEraKey[k], gLp[l].era); k++) ;
		if (k < gNEra)
			continue;
		snprintf(gEraKey[gNEra], sizeof(gEraKey[0]), "%s", gLp[l].era);
		int y0 = 9999, y1 = 0, n = 0;              /* "2018 (Kaby Lake R)", "2019–2020 (Comet Lake)" */
		for (int j = 0; j < gNOrd; j++) {
			int q = gOrd[j];
			if (!strcmp(gLp[q].maker, mk) && !strcmp(gLp[q].era, gLp[l].era) && gLp[q].year) {
				if (gLp[q].year < y0) y0 = gLp[q].year;
				if (gLp[q].year > y1) y1 = gLp[q].year;
				n++;
			}
		}
		char b[100];
		if (n && y0 != y1) snprintf(b, sizeof(b), "%d\xE2\x80\x93%d (%s)", y0, y1, gLp[l].era);   /* r1: the years first */
		else if (n) snprintf(b, sizeof(b), "%d (%s)", y0, gLp[l].era);
		else snprintf(b, sizeof(b), "%s", gLp[l].era[0] ? gLp[l].era : "All Models");
		int me = d >= 0 && !strcmp(gLp[d].maker, mk) && !strcmp(gLp[d].era, gLp[l].era);
		if (me) {                                  /* shots7f I04: " (This Laptop)" only while its model is not shown */
			di = gNEra;
			snprintf(dt, sizeof(dt), "%s (This Laptop)", b);
		}
		addItem(gEra, b);
		if (want >= 0 ? !strcmp(gLp[want].era, gLp[l].era) && !strcmp(gLp[want].maker, mk) : me)
			sel = gNEra;
		gNEra++;
	}
	mLong(gEra, "selectItemAtIndex:", sel);
	if (di >= 0 && di != sel)
		m1(((id (*)(id, SEL, long))objc_msgSend)(gEra, S("itemAtIndex:"), di), "setTitle:", ns(dt));
	fillModels(want);
}
static void fillMakers(void) {
	int d = detL();
	m0(gMaker, "removeAllItems");
	gNMk = 0;
	for (int i = 0; i < gNOrd && gNMk < 32; i++) {
		int l = gOrd[i], k;
		for (k = 0; k < gNMk && strcmp(gMkKey[k], gLp[l].maker); k++) ;
		if (k < gNMk)
			continue;
		char b[48];
		snprintf(gMkKey[gNMk++], sizeof(gMkKey[0]), "%s", gLp[l].maker);
		snprintf(b, sizeof(b), "%s%s", gLp[l].maker, d >= 0 && !strcmp(gLp[d].maker, gLp[l].maker) ? " (This Laptop)" : "");
		addItem(gMaker, b);
	}
	if (!gNMk)
		addItem(gMaker, "Acer");
	{
		char b[64];
		int me = gNm == MON_NM_MAC;
		snprintf(b, sizeof(b), "%s", me ? "This Mac (Plain Installer)" : "Real Mac (Plain Installer)");   /* shots7f I04; r1: no driver name */
		gMacIdx = gNMk ? gNMk : 1;
		if (me) {                                 /* on a real Mac only: room for the longer title (Install Acer EFI's widths) */
			((void (*)(id, SEL, NSRect))objc_msgSend)(gMaker, S("setFrame:"), R(CX, gLapY - 30, 240, 26));
			((void (*)(id, SEL, NSRect))objc_msgSend)(gEra, S("setFrame:"), R(CX + 246, gLapY - 30, CW - 246, 26));
		}
		addItem(gMaker, b);
	}
}
static void selectLap(int l) {                 /* maker, era and model of laptop l */
	int k = 0;
	if (l >= 0)
		for (k = 0; k < gNMk && strcmp(gMkKey[k], gLp[l].maker); k++) ;
	mLong(gMaker, "selectItemAtIndex:", k < gNMk ? k : 0);
	fillEras(l);
}
static void buildItems(void) {
	m0(gBuildP, "removeAllItems");
	addItem(gBuildP, "Troubleshooting");
	if (gHaveRel)
		addItem(gBuildP, "Everyday");
}
static void nnSet(void);
static void fillFor(void) {
	fillMakers();
	int l = gWantLap[0] ? lapById(gWantLap) : -1;
	if (l < 0) l = detL();
	if (l < 0) l = lapById("a5920g");
	if (l < 0 && gNOrd) l = gOrd[0];
	selectLap(l);
	if (gWantMac < 0 ? gNm == MON_NM_MAC : gWantMac)
		mLong(gMaker, "selectItemAtIndex:", gMacIdx);
	buildItems();
	mLong(gBuildP, "selectItemAtIndex:", gWantBuild > 0 && gWantBuild <= (gHaveRel ? 1 : 0) ? gWantBuild : 0);
	nnSet();                                       /* 3.0.6: a Rescan in Mac mode: the items again */
}
static void diskTitle7j(char *t, size_t n, const char *id) {   /* ui7j (A7): "disk1  31.4 GB  Cruzer Blade" -> "Cruzer Blade (31.4 GB)" */
	char a[300], o[300];
	size_t k = 0;
	for (const char *p = t; *p && k + 1 < sizeof(a); p++)   /* one space at a time */
		if (*p != ' ' || (k && a[k - 1] != ' '))
			a[k++] = *p;
	while (k && a[k - 1] == ' ')
		k--;
	a[k] = 0;
	char *s = a;
	size_t il = strlen(id);
	if (il && !strncmp(s, id, il) && s[il] == ' ')
		s += il + 1;
	else if (il && !strncmp(s, id, il) && s[il] == ':' && s[il + 1] == ' ')
		s += il + 2;                               /* r1 */
	char *u1 = strchr(s, ' ');                     /* "<number> <unit> <name>" */
	if (s[0] >= '0' && s[0] <= '9' && u1 && (!strncmp(u1 + 1, "GB ", 3) || !strncmp(u1 + 1, "TB ", 3) || !strncmp(u1 + 1, "MB ", 3))) {
		char *name = u1 + 4, *tail = strstr(name, " (");
		int nl = tail ? (int)(tail - name) : (int)strlen(name);
		snprintf(o, sizeof(o), "%.*s (%.*s)%s", nl, name, (int)(u1 + 3 - s), s, tail ? tail : "");
	} else
		snprintf(o, sizeof(o), "%s", s);
	k = 0;
	int open = 0;
	t[0] = 0;
	for (const char *p = o; *p && k + 4 < n; p++)  /* r1: curly quotes */
		if (*p == '"')
			k += (size_t)snprintf(t + k, n - k, "%s", (open = !open) ? "\xE2\x80\x9C" : "\xE2\x80\x9D");
		else {
			t[k++] = *p;
			t[k] = 0;
		}
}
static void fillDisks(void) {
	char want[16] = "";
	int d = curD();
	if (d >= 0)
		snprintf(want, sizeof(want), "%s", gD[d].id);
	m0(gDisk, "removeAllItems");
	for (int i = 0; i < gND; i++) {              /* shots7f U03: "SanDisk SanDisk 3.2 Gen1 Media" -> "SanDisk 3.2 Gen1" */
		char t[sizeof(gD[0].desc)], w0[64] = "";
		size_t k = 0;
		int wi = 0;
		for (const char *p = gD[i].desc; *p && k + 1 < sizeof(t); ) {
			const char *e = p;
			while (*e && *e != ' ' && *e != ',')
				e++;
			size_t wl = (size_t)(e - p);
			if (!wl) {
				if (*p == ',')
					wi = 0;
				t[k++] = *p++;
				continue;
			}
			int media = wl == 5 && !strncmp(p, "Media", 5) && (!*e || *e == ',' || (e[0] == ' ' && e[1] == '('));
			int again = wi && strlen(w0) == wl && !strncmp(p, w0, wl);   /* the maker said twice */
			snprintf(w0, sizeof(w0), "%.*s", (int)(wl < sizeof(w0) ? wl : sizeof(w0) - 1), p);
			wi = 1;
			if (media || again) {                  /* the word goes, with the space before it */
				if (k && t[k - 1] == ' ')
					k--;
				p = e;
				continue;
			}
			for (; p < e && k + 1 < sizeof(t); p++)
				t[k++] = *p;
			p = e;
		}
		t[k] = 0;
		diskTitle7j(t, sizeof(t), gD[i].id);       /* ui7j (A7) */
		sdTitleD(i, t, sizeof(t));                 /* sd7h */
		snprintf(gD[i].title, sizeof(gD[0].title), "%s", t);   /* r1 */
	}
	for (int i = 0; i < gND; i++) {
		int twin = 0;                              /* revc10b: two alike also show their disk */
		for (int j = 0; j < gND; j++)
			twin |= j != i && !strcmp(gD[j].title, gD[i].title);
		char t[330];
		snprintf(t, sizeof(t), twin ? "%s (%s)" : "%s", gD[i].title, gD[i].id);
		addItem(gDisk, t);
		{
			id it = ((id (*)(id, SEL, long))objc_msgSend)(gDisk, S("itemAtIndex:"), (long)i);
			if (it && ((BOOL (*)(id, SEL, SEL))objc_msgSend)(it, S("respondsToSelector:"), S("setToolTip:")))   /* 10.5+ */
				m1(it, "setToolTip:", gAdv ? ns(gD[i].id) : (id)0);   /* r1 */
		}
	}
	if (!gND && gListed)
		addItem(gDisk, "None Found");
	sdIconsD();                                    /* sd7h */
	for (int i = 0; i < gND; i++)
		if (!strcmp(gD[i].id, want))
			mLong(gDisk, "selectItemAtIndex:", i);
}
static int sideMode(int l) {                   /* 1 BIOS, 2 picker-input variants, 0 none */
	if (l < 0) return 0;
	if (!strncmp(gLp[l].id, "a5920", 5)) return 1;
	return strstr(gLp[l].vst, "input-kbd") ? 2 : 0;
}
static int gSideM = -1;                        /* the kind gSideP's items are for */
static void sideItems(int m) {
	if (m != gSideM) {
		m0(gSideP, "removeAllItems");
		if (m == 1) {
			addItem(gSideP, "BIOS: Automatic");
			addItem(gSideP, "BIOS: Modded 1.3813");
			addItem(gSideP, "BIOS: Stock 1.3813");
			m1(gSideP, "setToolTip:", ns("Automatic works with both BIOS versions. Modded or Stock: only the fixes for that BIOS "
				"stay on."));
		} else if (m == 2) {
			addItem(gSideP, "Picker Input: Standard");
			addItem(gSideP, "Keyboard Driver Only");
			addItem(gSideP, "Keyboard Before Pad");
			m1(gSideP, "setToolTip:", ns("Only if the keyboard does not work in the startup picker: try the other two settings."));
		}
		gSideM = m;
	}
}
static void sideFill(void) {
	int m = gNN ? gNNSm : sideMode(curLap());
	if (!gNN)
		sideItems(m);
	if (distro())                                  /* distro1: a BIOS or picker choice is OpenCore's */
		m = 0;
	if (gNN || !gAdv)                              /* r2: nor for a Mac; r1: Advanced only; its choice stays and is sent (makePressed) */
		m = 0;
	mBool(gSideP, "setHidden:", m == 0);
	uiAvailCodeHidden(gSideP, m == 0);             /* r1: always, so Show Unavailable Options cannot bring it back in Basic */
	((void (*)(id, SEL, NSRect))objc_msgSend)(gLapP, S("setFrame:"), R(CX, gLapY, m ? CW - 186 : CW, 26));
}
/* 3.0.6: the four pop-ups follow the Laptop pop-up: Mac mode keeps what they show (read before the item hides it)
   and shows "Not Needed"; a maker chosen again puts it back: the same era and model when it is the same maker (else
   that maker's as when it is picked), the Startup and BIOS choices as they were */
static id gLapLab, gMacLine;                       /* r2: the Model label, and Mac mode's line in its row */
static void nnSet(void) {
	id pp[] = {gEra, gLapP, gSideP, gBuildP};
	int on = macPlain();
	if (on && !gNN) {
		int l = curLap();
		snprintf(gNNLap, sizeof(gNNLap), "%s", l >= 0 ? gLp[l].id : "");
		gNNSm = sideMode(l);
		gNNSideM = gSideM;
		gNNSide = selIndex(gSideP);
		gNNBuild = selIndex(gBuildP);
		gNN = 1;
	} else if (!on && gNN) {
		int l = gNNLap[0] ? lapById(gNNLap) : -1, d = detL();
		gNN = 0;
		fillEras(l >= 0 && !strcmp(gLp[l].maker, curMaker()) ? l : d >= 0 && !strcmp(gLp[d].maker, curMaker()) ? d : -1);
		buildItems();
		mLong(gBuildP, "selectItemAtIndex:", gNNBuild > 0 && gNNBuild < mGetLong(gBuildP, "numberOfItems") ? gNNBuild : 0);
		gSideM = -1;
		if (gNNSideM >= 0) {
			sideItems(gNNSideM);
			if (gNNSide >= 0 && gNNSide < mGetLong(gSideP, "numberOfItems"))
				mLong(gSideP, "selectItemAtIndex:", gNNSide);
		}
	}
	for (int i = 0; gNN && i < 4; i++) {
		m0(pp[i], "removeAllItems");   /* sel-ok: pp[] holds NSPopUpButtons (10.0); only NSMenu removeAllItems is 10.6 */
		addItem(pp[i], "Not Needed");
	}
	if (gMacLine) {                                /* r2: no empty Model row for a Mac: a line says what is made instead */
		disHide(gLapLab, gNN);
		disHide(gLapP, gNN);
		disHide(gEra, gNN);
		mBool(gMacLine, "setHidden:", !gNN);
	}
}
static void refresh(void);
/* 3.0.2 (on request): the installers that go on the stick. Empty = the release and installer chosen above (as
   before). make-installer-usb.command's batch mode takes them as EFI5920G_BATCH_REL (comma list) and EFI5920G_BATCH_SRC
   ("|" list, the same order), and refuses what one stick's EFI cannot start: 10.4 and 10.5 each on a stick of their own,
   10.6 - 10.11 together, 10.12 and later together (group_tree). FIT says how many fit a disk at the least size each. */
#define MAXQ 8
static struct { char id[12], name[64], src[1024], what[200]; } gQ[MAXQ];
static int gNQ;
static int relGroup(const char *id) {
	if (!strncmp(id, "10.", 3)) {
		int m = atoi(id + 3);
		return m <= 4 ? 0 : m == 5 ? 1 : m <= 11 ? 2 : 3;
	}
	return 3;
}
static const char *relGrp(const char *id) {    /* the script's own class (GRP), else -1 */
	for (int i = 0; i < gNR; i++)
		if (!strcmp(gR[i].id, id))
			return gR[i].grp[0] ? gR[i].grp : 0;
	return 0;
}
static int sameStick(const char *a, const char *b) {
	const char *ga = relGrp(a), *gb = relGrp(b);
	return ga && gb ? !strcmp(ga, gb) : relGroup(a) == relGroup(b);
}
static const char *groupWords(int g) {
	return g == 0 ? "Tiger (10.4) needs a stick of its own" : g == 1 ? "Leopard (10.5) needs a stick of its own" :
		g == 2 ? "Snow Leopard to El Capitan (10.6 - 10.11) share a stick" : "Sierra (10.12) and later share a stick";
}
static void srcWhat(int s, char *out, size_t n) {
	snprintf(out, n, "%s", gSrcKind[s] == 1 ? "Apple download" : gSrcKind[s] == 2 ? "Apple recovery image" : base(gSrcPath[s]));
}
static void fillQueue(void) {
	m0(gQP, "removeAllItems");
	if (!gNQ)
		addItem(gQP, "Only the System Chosen Above");
	for (int i = 0; i < gNQ; i++) {
		char b[300];
		snprintf(b, sizeof(b), "%d. %s", i + 1, gQ[i].name);
		addItem(gQP, b);
	}
	if (gNQ)
		mLong(gQP, "selectItemAtIndex:", gNQ - 1);
}
static const char *hintText(void) {
	return gND ? (macPlain() && !distro() ? HINT_MAC : HINT_CHOOSE) :
		"";                                        /* r1: the line under the pop-up says what to do */
}
static void hint(void) {                       /* a new choice: the remark about the last one is out of date */
	if (!gBusy && !gRunning && gDisJob != 1)
		bar(0, 0);                                 /* r1: and the full bar of the last stick */
	if (gNote && !gBusy)
		say(hintText());
}
static void queueAdd(id self, SEL _c, id sender) {
	int r = curR(), s = curSrc(), d = curD();
	char m[400];
	if (r < 0 || s < 0 || gSrcKind[s] == 3) {
		note("Choose the system and where its installer comes from first, then click Add.");
		NSBeep();
		return;
	}
	for (int i = 0; i < gNQ; i++)
		if (!strcmp(gQ[i].id, gR[r].id)) {
			snprintf(m, sizeof(m), "%s is on the list already (a stick takes one installer of each system).", gR[r].name);
			note(m);
			NSBeep();
			return;
		}
	if (gNQ && !macPlain() && !sameStick(gQ[0].id, gR[r].id)) {
		if (relGrp(gR[r].id))
			snprintf(m, sizeof(m), "%s and %s cannot share a stick. Make a second stick for %s.", gR[r].name, gQ[0].name,
				gR[r].name);
		else
			snprintf(m, sizeof(m), "%s cannot go on this stick: %s, and %s. Make a second stick for %s.", gR[r].name,
				groupWords(relGroup(gR[r].id)), groupWords(relGroup(gQ[0].id)), gR[r].name);
		note(m);
		NSBeep();
		return;
	}
	if (strchr(gSrcPath[s], '|')) {
		note("That installer\xE2\x80\x99s file name has a | in it, which a stick with several installers cannot take. Rename it and "
			"click Rescan.");
		NSBeep();
		return;
	}
	if (gNQ >= MAXQ || (d >= 0 && gD[d].fit >= 0 && gNQ + 1 > gD[d].fit)) {
		if (gNQ >= MAXQ)
			snprintf(m, sizeof(m), "A stick takes up to %d installers.", MAXQ);
		else
			snprintf(m, sizeof(m), "This stick holds at most %d installer%s: pick a bigger stick, or remove one.", gD[d].fit,
				gD[d].fit == 1 ? "" : "s");            /* r1: no disk number */
		note(m);
		NSBeep();
		return;
	}
	snprintf(gQ[gNQ].id, sizeof(gQ[0].id), "%s", gR[r].id);
	snprintf(gQ[gNQ].name, sizeof(gQ[0].name), "%s", gR[r].name);
	snprintf(gQ[gNQ].src, sizeof(gQ[0].src), "%s", gSrcPath[s]);
	srcWhat(s, gQ[gNQ].what, sizeof(gQ[0].what));
	gNQ++;
	fillQueue();
	refresh();
	snprintf(m, sizeof(m), "%s added: %d installer%s on the list. Choose another system and click Add, or click Make "
		"Stick.", gR[r].name, gNQ, gNQ == 1 ? "" : "s");
	note(m);
}
static void queueDel(id self, SEL _c, id sender) {
	int i = selIndex(gQP);
	if (i < 0 || i >= gNQ)
		return;
	for (; i + 1 < gNQ; i++)
		gQ[i] = gQ[i + 1];
	gNQ--;
	fillQueue();
	hint();
	refresh();
}
static void queuePicked(id self, SEL _c, id sender) { hint(); refresh(); }
/* devslots7e: the slots in two columns of label + pop-up (small) below Startup, then one line with the words of the
   slot picked last (or of the first pick with no driver) for the system picked above. The window grows by what they
   need, at most 56 pt (to 638, Install Acer EFI's height, which fits 1280 x 800); for more, the On the Stick line and
   then the Installer From line give their words to their pop-ups' tooltips, and three rows are 23 pt apart. */
#define DEV_PW 206                                 /* ui7j (A5): regular pop-ups, a wider second label column */
#define DEV_RL 124
enum { UV_SRCI, UV_QL, UV_QP, UV_QADD, UV_QDEL, UV_QI, UV_SL, UV_BUILD, UV_SIDE0, UV_BOX, UV_STATUS, UV_BAR, UV_DUMP, UV_DUMPL, UV_LOG, UV_MAKE, UV_N };
static id gUv[UV_N];
static NSRect gUvBase[UV_N];
static int slotRank(const char *s) {
	static const char *const o[8] = {"wifi", "bt", "lan", "wwan", "tv", "cpu", "airpods", "featureunlock"};   /* devtitle7h */
	for (int i = 0; i < 8; i++)
		if (!strcmp(o[i], s))
			return i;
	return 8;                                      /* any other slot: after these, in the order the lines give */
}
/* the support field at Darwin d: 1 native, 2 ours, 3 oclp, 4 none (no driver), 0 outside every range; the words in w */
static int devAt(const char *sup, int d, char *w, size_t n) {
	const char *p = sup;
	if (n)
		w[0] = 0;
	while (*p) {
		const char *e = strchr(p, ';');
		if (!e)
			e = p + strlen(p);
		int a = atoi(p), b = a;
		const char *q = p;
		while (q < e && *q >= '0' && *q <= '9')
			q++;
		if (q < e && *q == '-') {
			b = atoi(++q);
			while (q < e && *q >= '0' && *q <= '9')
				q++;
		}
		if (q < e && *q == ':' && d >= a && d <= b) {
			const char *k = ++q, *c = q;
			while (c < e && *c != ':')
				c++;
			if (c < e)
				snprintf(w, n, "%.*s", (int)(e - c - 1), c + 1);
			return !strncmp(k, "native", 6) ? 1 : !strncmp(k, "ours", 4) ? 2 : !strncmp(k, "oclp", 4) ? 3 :
				!strncmp(k, "none", 4) ? 4 : 2;
		}
		p = *e ? e + 1 : e;
	}
	return 0;
}
static int devVerD(const char *s) {                 /* "10.6" -> 10, "11" -> 20, "26" -> 25 */
	if (!strncmp(s, "10.", 3))
		return 4 + atoi(s + 3);
	int m = atoi(s);
	return m >= 26 ? m - 1 : m >= 11 ? m + 9 : 0;
}
static void devVer(int d, char *b, size_t n) {      /* 10 -> "10.6", 25 -> "26" */
	if (d <= 19) snprintf(b, n, "10.%d", d - 4);
	else snprintf(b, n, "%d", d <= 24 ? d - 9 : d + 1);
}
static void devSys(int d, char *b, size_t n) {
	char v[8];
	devVer(d, v, sizeof(v));
	snprintf(b, n, "%s %s", d <= 11 ? "Mac OS X" : d <= 15 ? "OS X" : "macOS", v);
}
static CGFloat devWidth(const char *t, id fnt) {    /* NSString sizeWithAttributes: (10.0+), NSSize in registers */
	id k[1] = {ns("NSFont")}, v[1] = {fnt};
	id d = ((id (*)(id, SEL, const id *, const id *, unsigned long))objc_msgSend)(C("NSDictionary"),
		S("dictionaryWithObjects:forKeys:count:"), v, k, 1UL);
	NSSize z = ((NSSize (*)(id, SEL, id))objc_msgSend)(ns(t), S("sizeWithAttributes:"), d);
	return z.width;
}
/* a label that is wider than the pop-up loses its words in brackets, then words from the end, and ends in an ellipsis;
   the whole label is in the tooltips */
static void devFit(id p, const char *t, char *out, size_t n) {
	NSRect fr;
	GET_RECT(&fr, p, "frame");
	CGFloat room = fr.size.width - 40;
	id fnt = font(12.0, 0);                        /* r1: popup()'s own */
	snprintf(out, n, "%s", t);
	if (devWidth(out, fnt) <= room)
		return;
	char *b = strstr(out, " (");
	if (b)
		*b = 0;
	for (;;) {
		size_t l = strlen(out);
		while (l && (out[l - 1] == ' ' || out[l - 1] == '/' || out[l - 1] == ',' || out[l - 1] == '-' || out[l - 1] == ':'))
			out[--l] = 0;
		char tmp[200];
		snprintf(tmp, sizeof(tmp), "%s\xE2\x80\xA6", out);
		if (!l || devWidth(tmp, fnt) <= room) {
			snprintf(out, n, "%s", tmp);
			return;
		}
		char *sp = strrchr(out, ' ');
		if (sp)
			*sp = 0;
		else
			out[l - 1] = 0;
	}
}
/* devslots7f: the support line on one line. Words that do not fit are cut at a word, with an ellipsis; the whole line is
   then the line's tooltip (and it is in the slot pop-up's tooltip already) */
static void devCut(id v, const char *t) {
	NSRect fr;
	GET_RECT(&fr, v, "frame");
	CGFloat room = fr.size.width - 6;
	id fnt = font(11.0, 0);                        /* the font devBuild gives the line */
	char out[1400], tmp[1404];
	snprintf(out, sizeof(out), "%s", t);
	if (devWidth(out, fnt) <= room) {
		setText(v, out);
		m1(v, "setToolTip:", (id)0);
		return;
	}
	for (;;) {
		size_t l = strlen(out);
		while (l && (out[l - 1] == ' ' || out[l - 1] == '/' || out[l - 1] == ',' || out[l - 1] == '-' || out[l - 1] == ':' ||
			out[l - 1] == '(' || out[l - 1] == ';' || out[l - 1] == '.'))
			out[--l] = 0;
		snprintf(tmp, sizeof(tmp), "%s\xE2\x80\xA6", out);
		if (!l || devWidth(tmp, fnt) <= room)
			break;
		char *sp = strrchr(out, ' ');
		if (sp)
			*sp = 0;
		else
			out[l - 1] = 0;
	}
	setText(v, tmp);
	m1(v, "setToolTip:", ns(t));
}
static void devGrey(id p, id it, const char *t) {   /* no driver for this system: grey, still pickable (10.3+) */
	if (!it || !((BOOL (*)(id, SEL, SEL))objc_msgSend)(it, S("respondsToSelector:"), S("setAttributedTitle:")))
		return;
	(void)p;
	id k[2] = {ns("NSFont"), ns("NSColor")}, v[2] = {font(11.0, 0), m0(C("NSColor"), "disabledControlTextColor")};   /* the slot pop-ups' 11 pt */
	id d = ((id (*)(id, SEL, const id *, const id *, unsigned long))objc_msgSend)(C("NSDictionary"),
		S("dictionaryWithObjects:forKeys:count:"), v, k, 2UL);
	id as = m2(m0(C("NSAttributedString"), "alloc"), "initWithString:attributes:", ns(t), d);
	m1(it, "setAttributedTitle:", as);
	m0(as, "release");
}
static const char *devAir(const char *t) { static char b[1400]; return mon_wifi_text(t, b, sizeof(b), 0); }
static int devPick(int s) {
	int k = s < gNSlot ? selIndex(gSlotPop[s]) : -1;
	return k >= 0 && k < gSlotN[s] ? gSlotIdx[s][k] : -1;
}
static int devDarwin(void) {                       /* the system picked above (10.4 = 8 ... 26 = 25), else macOS 26 */
	int r = curR(), d = r >= 0 ? devVerD(gR[r].id) : 0;
	return d >= 8 && d <= 25 ? d : 25;
}
/* r1: Basic has no device rows. Its one line, where the Startup row is in Advanced, is there only for what the person
   must know: 1 a part as chosen will not work on the system picked, 2 a choice only Advanced shows is changed */
static int gBasLine;
static int advChanged(void);
static int slotWorks7j(int s);
static int devBadS(int s, int d) {                 /* slot s as picked: nothing for Darwin d, or no driver there */
	char w[200];
	int i = devPick(s), kind = i >= 0 ? devAt(gDo[i].sup, d, w, sizeof(w)) : 1;
	return kind == 0 || kind == 4;
}
static int devBadFirst(void) {                     /* the first such slot, -1 none */
	int d = devDarwin();
	for (int s = 0; s < gNSlot; s++)
		if (devBadS(s, d))
			return s;
	return -1;
}
static size_t devAlso(char *b, size_t k, size_t n, int skip, int d) {   /* " Also not working there: Bluetooth, TV Tuner." */
	int nn = 0;
	for (int s = 0; s < gNSlot && k < n; s++) {
		int j = devPick(s);
		if (s == skip || j < 0 || !devBadS(s, d))
			continue;
		k += (size_t)snprintf(b + k, n - k, "%s%s", nn++ ? ", " : " Also not working there: ", gDo[j].title);
	}
	if (nn && k < n)
		k += (size_t)snprintf(b + k, n - k, ".");
	return k < n ? k : n - 1;
}
static void devLine(void) {
	if (!gDevLine)
		return;
	int d = devDarwin(), show = gSlotLast;
	char sys[40], w[200], tip[600], b[400];
	devSys(d, sys, sizeof(sys));
	for (int s = 0; s < gNSlot; s++) {
		int i = devPick(s);
		if (i < 0)
			continue;
		int kind = devAt(gDo[i].sup, d, w, sizeof(w));
		snprintf(tip, sizeof(tip), "%s\nOn %s: %s.", gDo[i].label, sys, kind ? w : "not for this system");
		m1(gSlotPop[s], "setToolTip:", ns(devAir(tip)));
		if (show < 0 && (kind == 0 || kind == 4))
			show = s;
	}
	b[0] = 0;
	if (!gAdv) {                                   /* r1: Basic: plain words, and only while there is something to act on */
		int bad = gBasLine == 1 ? devBadFirst() : -1;
		if (bad >= 0) {
			int other = slotWorks7j(bad);              /* another choice of that part works on this system */
			size_t k = (size_t)snprintf(b, sizeof(b), "%s will not work on %s %s.", gDo[devPick(bad)].title, sys,
				other ? "as it is set" : "on this model");
			k = devAlso(b, k, sizeof(b), bad, d);
			if (other)
				snprintf(b + k, sizeof(b) - k, " Click Advanced for the other choices.");
		} else if (gBasLine == 2)
			snprintf(b, sizeof(b), "Choices changed in Advanced still apply to this stick. Click Advanced to see them.");
		devCut(gDevLine, devAir(b));
		return;
	}
	if (!gNSlot)
		return;
	if (show < 0 || show >= gNSlot)
		show = 0;
	int i = devPick(show);
	if (i >= 0) {
		int kind = devAt(gDo[i].sup, d, w, sizeof(w));
		size_t k = kind ? (size_t)snprintf(b, sizeof(b), "%s on %s: %s.", gDo[i].title, sys, w) :   /* ui7j (A6) */
			(size_t)snprintf(b, sizeof(b), "%s will not work on %s %s.", gDo[i].title, sys,   /* r1: was "Nothing for ... works" */
				slotWorks7j(show) ? "with this choice" : "on this model");
		devAlso(b, k < sizeof(b) ? k : sizeof(b) - 1, sizeof(b), show, d);
	}
	devCut(gDevLine, devAir(b));
}
/* on request. No row for a switch that does nothing on the system picked, nor for
   the old fan way (a test choice). Without a row its first, standard choice is what goes on; the pane still offers them. */
static int devIdle(const char *slot, const char *lap) {
	char w[8];
	int d = devDarwin();
	if (!strcmp(slot, "smcfan"))
		return 1;
	if (strcmp(slot, "airpods") && strcmp(slot, "featureunlock"))
		return 0;
	for (int i = 0; i < gNDo; i++)
		if (!strcmp(gDo[i].lap, lap) && !strcmp(gDo[i].slot, slot) && !strcmp(gDo[i].opt, "on") && devAt(gDo[i].sup, d, w, sizeof(w)))
			return 0;
	return 1;
}
/* the pop-ups of laptop l (another laptop: the card found in this machine when it is the laptop detected, else the
   default; the same laptop, another system: the picks stay, the marks and words follow) */
static void devFill(int l) {
	char ws[MAXSLOT][16], wo[MAXSLOT][24];
	int nw = 0, same = l == gDevL;
	for (int s = 0; same && s < gNSlot; s++) {
		int i = devPick(s);
		if (i >= 0) {
			snprintf(ws[nw], sizeof(ws[0]), "%s", gDo[i].slot);
			snprintf(wo[nw++], sizeof(wo[0]), "%s", gDo[i].opt);
		}
	}
	if (!same)
		gSlotLast = -1;
	gDevL = l;
	gNSlot = 0;
	for (int i = 0; l >= 0 && i < gNDo; i++) {
		if (strcmp(gDo[i].lap, gLp[l].id) || devIdle(gDo[i].slot, gLp[l].id))
			continue;
		int s = 0;
		while (s < gNSlot && strcmp(gDo[gSlotIdx[s][0]].slot, gDo[i].slot))
			s++;
		if (s == gNSlot) {
			if (gNSlot == MAXSLOT)
				continue;
			gSlotN[gNSlot++] = 0;
		}
		if (gSlotN[s] < MAXSOPT)
			gSlotIdx[s][gSlotN[s]++] = i;
	}
	for (int a = 1; a < gNSlot; a++)               /* the contract's order */
		for (int c = a; c > 0 && slotRank(gDo[gSlotIdx[c][0]].slot) < slotRank(gDo[gSlotIdx[c - 1][0]].slot); c--) {
			int tn = gSlotN[c], ti[MAXSOPT];
			gSlotN[c] = gSlotN[c - 1];
			gSlotN[c - 1] = tn;
			memcpy(ti, gSlotIdx[c], sizeof(ti));
			memcpy(gSlotIdx[c], gSlotIdx[c - 1], sizeof(ti));
			memcpy(gSlotIdx[c - 1], ti, sizeof(ti));
		}
	int d = devDarwin(), det = l >= 0 && gDet[0] && !strcmp(gDet, gLp[l].id);
	char sys[40];
	devSys(d, sys, sizeof(sys));
	for (int s = 0; s < MAXSLOT; s++) {
		mBool(gSlotPop[s], "setHidden:", s >= gNSlot || !gAdv);   /* r1: the rows are Advanced's; the picks are kept and sent */
		mBool(gSlotLab[s], "setHidden:", s >= gNSlot || !gAdv);
		if (s >= gNSlot)
			continue;
		id p = gSlotPop[s];
		const char *slot = gDo[gSlotIdx[s][0]].slot;
		char t[200], lab[200], w[200], tip[600];
		snprintf(t, sizeof(t), "%s", gDo[gSlotIdx[s][0]].title);
		if (strlen(t) > 18 && strstr(t, " ("))         /* vtd7i: "VT-d (Intel DMA Remapping)" fits as "VT-d:" */
			*strstr(t, " (") = 0;
		snprintf(t + strlen(t), sizeof(t) - strlen(t), ":");
		setText(gSlotLab[s], devAir(t));
		m1(gSlotLab[s], "setToolTip:", strlen(gDo[gSlotIdx[s][0]].title) + 1 > strlen(t) ?   /* vtd7i: the whole title; r1: when it was cut */
			ns(gDo[gSlotIdx[s][0]].title) : (id)0);
		m0(p, "removeAllItems");
		int base = -1, sel = -1;
		for (int k = 0; k < gSlotN[s]; k++) {
			int i = gSlotIdx[s][k];
			int here = 0;                              /* wifi34: this one is in the laptop */
			for (int x = 0; det && x < gNDx; x++)
				here |= !strcmp(gDx[x].slot, slot) && !strcmp(gDx[x].opt, gDo[i].opt);
			snprintf(lab, sizeof(lab), "%s%s", here ? "Auto: " : "", devAir(gDo[i].label));
			devFit(p, lab, t, sizeof(t));
			addItem(p, t);
			id it = ((id (*)(id, SEL, long))objc_msgSend)(p, S("itemAtIndex:"), k);
			int kind = devAt(gDo[i].sup, d, w, sizeof(w));
			(void)devGrey;                          /* ui7l devopts-5: grey nothing out; the tooltip says what works */
			if (it && ((BOOL (*)(id, SEL, SEL))objc_msgSend)(it, S("respondsToSelector:"), S("setToolTip:"))) {   /* 10.5+ */
				snprintf(tip, sizeof(tip), "%s\nOn %s: %s.", lab, sys, kind ? w : "not for this system");
				m1(it, "setToolTip:", ns(devAir(tip)));
			}
			if (gDo[i].def && base < 0)
				base = k;
			if (here)
				sel = k;
		}
		if (sel >= 0)
			base = sel;
		else if (det && !strcmp(gDo[gSlotIdx[s][0]].opt, "auto"))   /* wifi34: nothing found here: any card, as install-efi does */
			base = 0;
		if (base < 0)
			base = 0;
		gSlotBase[s] = base;
		int keep = -1;
		for (int x = 0; x < nw; x++)
			if (!strcmp(ws[x], slot))
				for (int k = 0; k < gSlotN[s]; k++)
					if (!strcmp(wo[x], gDo[gSlotIdx[s][k]].opt))
						keep = k;
		mLong(p, "selectItemAtIndex:", keep >= 0 ? keep : base);
	}
}
static const char *devEnv(void) {                  /* the slots changed from what the script does with it unset */
	static char b[400];
	char v[300] = "", q[340];
	b[0] = 0;
	if (macPlain() || curLap() < 0 || curLap() != gDevL)
		return b;
	int any = 0;                                   /* wifi34: the list sent is the whole list: with one change, all that are not the first option go */
	for (int s = 0; s < gNSlot; s++)
		any |= devPick(s) >= 0 && selIndex(gSlotPop[s]) != gSlotBase[s];
	for (int s = 0; any && s < gNSlot; s++) {
		int i = devPick(s), k0 = selIndex(gSlotPop[s]);
		if (i >= 0 && (k0 != gSlotBase[s] || k0 > 0)) {
			size_t k = strlen(v);
			snprintf(v + k, sizeof(v) - k, "%s%s=%s", k ? " " : "", gDo[i].slot, gDo[i].opt);
		}
	}
	if (v[0]) {
		shq(v, q, sizeof(q));
		snprintf(b, sizeof(b), " EFI5920G_PRESET_DEVICES=%s", q);
	}
	return b;
}
static void devLog(char *out, size_t n) {          /* the log header: the device picks that are sent */
	if (!devEnv()[0] || n < 2)
		return;
	size_t k = (size_t)snprintf(out, n, " | devices:");
	for (int s = 0; s < gNSlot && k < n; s++) {
		int i = devPick(s);
		if (i >= 0 && selIndex(gSlotPop[s]) != gSlotBase[s])
			k += (size_t)snprintf(out + k, n - k, " %s: %s;", gDo[i].title, gDo[i].label);
	}
	if (k < n && out[k - 1] == ';')
		out[k - 1] = 0;
}
static void devY(int i, CGFloat dy) {
	NSRect fr;
	GET_RECT(&fr, gUv[i], "frame");
	fr.origin.y = gUvBase[i].origin.y + dy;
	mRect(gUv[i], "setFrame:", fr);
}
static NSRect visible(void);
static int gDevInScroll;                           /* set where the view goes into the small-screen scroll view */
static void devGrow(CGFloat g) {                   /* the window (or, in a scroll view on a small screen, its contents) */
	static CGFloat now;
	if (g == now)
		return;
	CGFloat dg = g - now;
	now = g;
	NSRect vr;
	GET_RECT(&vr, gView, "frame");
	vr.size.height = H + g;
	mRect(gView, "setFrame:", vr);
	if (!gDevInScroll) {                           /* on a small screen the view is in a scroll view: it grows inside it */
		NSRect fr, vf = visible();
		GET_RECT(&fr, gWin, "frame");
		fr.origin.y -= dg;
		fr.size.height += dg;
		if (vf.size.height > 0 && fr.origin.y < vf.origin.y)
			fr.origin.y = vf.origin.y;
		((void (*)(id, SEL, NSRect, BOOL))objc_msgSend)(gWin, S("setFrame:display:"), fr, 1);
	}
}
static int gDevHideQ, gDevHideS;
static void devLayout(void) {
	static int was = -99, wasDis, sHid;
	int dis = distro();                            /* distro1: no On the Stick, Startup or device rows */
	int bas = !dis && !gAdv;                       /* r1: Basic: no Startup or device rows, and one line while gBasLine is set */
	int k = dis || bas ? 0 : (gNSlot + 1) / 2;
	int key = dis ? -1 : bas ? -2 - (gBasLine != 0) : k;   /* r1: the view is part of what is laid out */
	if (key == was || !gDevLine)
		return;
	int back = wasDis && !dis;                     /* distro1 */
	was = key;
	wasDis = dis;
	CGFloat pitch = k < 3 ? 30 : k == 3 ? 29 : 26, need = k ? 4 + pitch * k + 18 : dis ? -78 : bas ? (gBasLine ? -12 : -30) : 0;   /* ui7j (A5): regular pop-ups, 30 pt rows; c8: closer from 3 rows on; r1: Basic closes the Startup row up */
	gDevHideQ = need > 56;                         /* the On the Stick line, then the Installer From line, give way */
	gDevHideS = need > 72;
	CGFloat up = (gDevHideQ ? 16 : 0) + (gDevHideS ? 16 : 0), grow = need - up;
	for (int i = UV_QL; i <= UV_QI; i++)
		devY(i, gDevHideS ? -16 : 0);
	devY(UV_SL, -up);
	devY(UV_BUILD, -up);
	if (gUv[UV_SIDE0])
		devY(UV_SIDE0, -up);
	mBool(gSrcInfo, "setHidden:", gDevHideS);
	mBool(gQInfo, "setHidden:", gDevHideQ || dis);
	for (int i = UV_QL; (dis || back) && i <= UV_BUILD; i++)   /* distro1 */
		if (i != UV_QI)
			disHide(gUv[i], dis);
	if (!dis && (bas || sHid)) {                   /* r1: the Startup row is Advanced's; its pop-up keeps its choice */
		disHide(gUv[UV_SL], bas);
		disHide(gUv[UV_BUILD], bas);
	}
	sHid = bas;
	CGFloat y0 = gUvBase[UV_BUILD].origin.y - up + 26 + 4;
	for (int s = 0; s < MAXSLOT; s++) {
		CGFloat py = y0 + pitch * (s / 2);
		if (s % 2) {
			mRect(gSlotLab[s], "setFrame:", R(CX + CW - DEV_PW - 6 - DEV_RL, py + 5, DEV_RL - 2, 17));
			mRect(gSlotPop[s], "setFrame:", R(CX + CW - DEV_PW, py, DEV_PW, 26));
		} else {
			mRect(gSlotLab[s], "setFrame:", R(LX - 12, py + 5, LW + 4, 17));
			mRect(gSlotPop[s], "setFrame:", R(CX, py, DEV_PW, 26));
		}
	}
	mRect(gDevLine, "setFrame:", bas ? R(CX + 2, gUvBase[UV_BUILD].origin.y + 2, CW - 2, 16) :   /* r1: where the Startup row was */
		R(CX + 2, y0 + pitch * k + 2, CW - 2, 16));
	mBool(gDevLine, "setHidden:", bas ? !gBasLine : !k);
	if (gUv[UV_BOX]) {
		NSRect c = gUvBase[UV_BOX];
		c.size.height += grow;
		mRect(gUv[UV_BOX], "setFrame:", c);
	}
	CGFloat low = k > 3 ? 16 : 0;                  /* c8: 1280 x 800, above the Dock */
	NSRect st = gUvBase[UV_STATUS];
	st.origin.y += grow;
	st.size.height -= low;
	mRect(gStatus, "setFrame:", st);
	gSayLow = low > 0;
	sayTip();
	for (int i = UV_BAR; i <= UV_MAKE; i++)
		devY(i, grow - low);
	devGrow(grow - low);
}
static void devTips(void) {                        /* a line given up: its words in its pop-up's tooltip */
	int s = curSrc();
	char pt[1100];
	pt[0] = 0;
	if (!gAdv && !distro() && s >= 0 && gSrcKind[s] == 0)   /* r1: Basic shows no path under Installer From; it is here */
		snprintf(pt, sizeof(pt), "Uses the installer at %s.", gSrcPath[s]);
	m1(gSrcP, "setToolTip:", pt[0] ? ns(pt) : gDevHideS ? m0(gSrcInfo, "stringValue") :
		ns("Where the installer comes from: one found here, Apple\xE2\x80\x99s download, or a file you choose."));
	m1(gQP, "setToolTip:", gDevHideQ ? m0(gQInfo, "stringValue") : ns("The installers going on the stick. Empty: only the system chosen above."));
}
static int slotWorks7j(int s) {                    /* ui7j (A6): any choice of slot s works on the system picked */
	char w[200];
	int d = devDarwin();
	for (int k = 0; k < gSlotN[s]; k++) {
		int kind = devAt(gDo[gSlotIdx[s][k]].sup, d, w, sizeof(w));
		if (kind != 0 && kind != 4)
			return 1;
	}
	return 0;
}
static void devBas(void) {                         /* r1: what Basic's line is for (gBasLine), then the rows and the words */
	gBasLine = gAdv || distro() ? 0 : devBadFirst() >= 0 ? 1 : advChanged() ? 2 : 0;
	devLayout();
	devLine();
}
static void usbDev(void) {                         /* refresh(): the laptop's slots (none in Mac mode), enabled, laid out */
	int l = macPlain() ? -1 : curLap(), r = curR();
	if (!gDevLine)
		return;
	if (l != gDevL || r != gDevR) {
		devFill(l);
		gDevR = r;
	}
	static int hid;                                /* distro1: hidden, the picks kept for when a release is chosen again */
	int dis = distro() || !gAdv;                   /* r1: and in Basic, the same way (the picks are kept and sent) */
	for (int s = 0; (dis || hid) && s < gNSlot; s++) {
		disHide(gSlotPop[s], dis);
		disHide(gSlotLab[s], dis);
	}
	for (int s = gNSlot; hid && !dis && s < MAXSLOT; s++)
		uiAvailCodeHidden(gSlotPop[s], 0);
	hid = dis;
	for (int s = 0; s < gNSlot; s++)
		mBool(gSlotPop[s], "setEnabled:", !gBusy && mGetLong(gSlotPop[s], "numberOfItems") > 1 && slotWorks7j(s));   /* ui7j (A6) */
	devBas();
}
static void slotPicked(id self, SEL _c, id sender) {   /* one slot at a time: the others keep their picks */
	for (int s = 0; s < gNSlot; s++)
		if (gSlotPop[s] == sender)
			gSlotLast = s;
	devBas();
}
static void devBuild(void) {                       /* the pop-ups (hidden until a laptop with O lines is picked) */
	for (int s = 0; s < MAXSLOT; s++) {
		gSlotLab[s] = label(R(LX - 12, 0, LW + 4, 17), "", 13.0, 0, grey(0.0));   /* ui7j (A5): as the other form labels */
		((void (*)(id, SEL, long))objc_msgSend)(gSlotLab[s], S("setAlignment:"), UI_RIGHT);
		gSlotPop[s] = popup(R(CX, 0, DEV_PW, 26), "slotPicked:");   /* ui7j (A5): the window's one control size */
		mBool(gSlotLab[s], "setHidden:", 1);
		mBool(gSlotPop[s], "setHidden:", 1);
	}
	gDevLine = label(R(CX + 2, 0, CW - 2, 16), "", 11.0, 0, uiSecondaryColor());
	id c = m0(gDevLine, "cell");
	mBool(c, "setWraps:", 0);
	mLong(c, "setLineBreakMode:", 4);              /* one line, an ellipsis at the end (NSCell, 10.4+) */
	mBool(gDevLine, "setHidden:", 1);
	id v[UV_N] = {gSrcInfo, gUsbQL, gQP, gQAdd, gQDel, gQInfo, gUsbSL, gBuildP, 0, gUsbBox, gStatus, gBar, gDumpT, uiToggleLabel(gDumpT), gLogB, gMake};
	for (int i = 0; i < UV_N; i++)
		if ((gUv[i] = v[i]))
			GET_RECT(&gUvBase[i], gUv[i], "frame");
}
/* ---- sd7h (sweep1/sd/SD-CARD-SPEC.md sections 2-5, owner 10 Dec 2026; section 3 as corrected by sd-boot-2/FINDINGS.md,
   16 Dec 2026): SD cards as targets ----
   The list (listStart) also prints SD|<disk>|<kind>|<size> for each whole disk that is an SD card (diskutil Protocol
   "Secure Digital" / "SD", ioreg parent classes, USB card readers: see Install Acer EFI's sd7h). A card is a normal target
   (one the script did not list is added), titled "SD Card (<size>)" or "SD Card · <name> (<size>)" with the SdCard icon; it gets the installer, as a
   stick does. The 5920G and every BIOS-only laptop cannot start from the built-in card slot, so there is no start-up
   switch here: on a card in a built-in reader, for such a laptop, the info line says the laptop starts from its disk,
   which then shows the card (Install Acer EFI's "Show SD cards in the startup picker" puts that setup on the disk). */
static int sdOfD(int d) {
	for (int i = 0; d >= 0 && i < gNSd; i++)
		if (!strcmp(gSd[i].disk, gD[d].id))
			return i;
	return -1;
}
static int sdNoteD(int d) {                        /* a card in a built-in reader, for a BIOS laptop of this folder */
	int c = sdOfD(d), l = curLap();
	return c >= 0 && !macPlain() && l >= 0 && !gLp[l].more && strcmp(gSd[c].kind, "usb");
}
/* sdword1: the words "USB stick" and "stick" in a message about this disk, when it is an SD card (in place: only shorter) */
static char *sdWords(const char *disk, char *t) {
	int c = 0;
	for (int i = 0; i < gNSd; i++)
		c |= !strcmp(gSd[i].disk, disk);
	for (char *q = t; c && (q = strstr(q, "stick")) != 0; q++) {
		char *a = q >= t + 4 && !strncmp(q - 4, "USB ", 4) ? q - 4 : q;
		const char *w = a == q ? "card" : "SD card";
		size_t k = strlen(w), old = (size_t)(q + 5 - a);
		memcpy(a, w, k);
		for (char *x = a + k, *y = a + old; (*x++ = *y++) != 0;)
			;
		q = a + k - 1;
	}
	return t;
}
static void sdAddMissing(void) {                   /* listAll: a card the script did not list is a target too */
	for (int i = 0; i < gNSd && gND < MAXD; i++) {
		int have = 0;
		for (int d = 0; d < gND; d++)
			if (!strcmp(gD[d].id, gSd[i].disk))
				have = 1;
		if (have)
			continue;
		snprintf(gD[gND].id, sizeof(gD[0].id), "%s", gSd[i].disk);
		snprintf(gD[gND].desc, sizeof(gD[0].desc), "%s", gSd[i].size[0] ? gSd[i].size : "SD card");
		gD[gND].fit = -1;
		gND++;
	}
}
static void sdTitleD(int d, char *t, size_t n) {
	int c = sdOfD(d);
	char o[300];
	if (c < 0)
		return;
	if (!strcmp(t, gSd[c].size) || !strcmp(t, "SD card"))   /* r1: the size once (sdAddMissing's own words) */
		snprintf(o, sizeof(o), gSd[c].size[0] ? "SD Card (%s)" : "SD Card%s", gSd[c].size);
	else
		snprintf(o, sizeof(o), "SD Card \xC2\xB7 %s", t);
	snprintf(t, n, "%s", o);
}
static void sdIconsD(void) {
	static id img;
	static int tried;
	if (!tried) {
		tried = 1;
		id p = m1(m0(m0(C("NSBundle"), "mainBundle"), "resourcePath"), "stringByAppendingPathComponent:", ns("SdCard.icns"));
		img = m1(m0(C("NSImage"), "alloc"), "initWithContentsOfFile:", p);
		if (img)
			((void (*)(id, SEL, NSSize))objc_msgSend)(img, S("setSize:"), (NSSize){16, 16});
	}
	for (int i = 0; img && i < gND && i < (int)mGetLong(gDisk, "numberOfItems"); i++)
		if (sdOfD(i) >= 0)
			m1(((id (*)(id, SEL, long))objc_msgSend)(gDisk, S("itemAtIndex:"), i), "setImage:", img);
}
static void sdRefreshD(void) {                     /* refresh(): the card's line, when the stick's usual line is shown */
	int d = curD();
	if (d < 0 || !sdNoteD(d) || strstr(gD[d].desc, "(write-protected)") || strstr(gD[d].desc, "(4K sectors"))
		return;
	setText(gDiskInfo, distro() ? "The laptop cannot start a distro from its own card slot. Use a USB stick." :   /* distro1 */
		"Erased first. To start from it, turn on \xE2\x80\x9CShow SD cards in the startup picker\xE2\x80\x9D in Install Acer EFI.");
}
/* ---- cfall7h (altconfigs README-laptop-catalogs, owner 10 Dec 2026): the stick's installer setup, per laptop ----
   install-efi.command EFI5920G_LIST=configs EFI5920G_PRESET_LAPTOP=<id> EFI5920G_PRESET_BUILD=<build> lists that laptop's
   setups (LAPTOPS/<id>/CATALOG.tsv; the 5920G's own alt-configs for a5920g): C path kind model group name purpose
   darwin_min darwin_max. A background shell writes the list (asked again when the laptop or the Startup build changes);
   tick: reads it, no new timer. Of the rows of kind "installer", the ones whose darwin span meets the systems going on
   the stick are offered; when more than one fits, a pop-up beside Startup picks it. The one used goes to
   make-installer-usb.command as EFI5920G_PRESET_CONFIG=<field 1, as listed>. Mac (No OpenCore): none. */
#define MAXUC 24
static struct { char path[120], name[100], purpose[200]; int dmin, dmax, fit; } gUc[MAXUC];
static int gNUc, gUcLoading, gUcFit[MAXUC], gNUcFit;
static char gUcFile[256], gUcKey[80], gUcLap[48], gUcPick[120];
#define MAXULP 8                                  /* lp7l: the laptop's root-patch setups (installed kinds) */
static int gUlpMin[MAXULP], gUlpMax[MAXULP], gNUlp, gLpNoCarry, gLpNoKdk;
static id gLpCarryItem, gLpKdkItem, gVerItem;
static int gVerify;                                /* stick18: EFI5920G_VERIFY=1: asr reads every installer back */
static id gUcP;
static int ucMine(const char *p) {                 /* the laptop's own rows (the script falls back to the 5920G list) */
	char pre[64];
	if (!gUcLap[0] || !strcmp(gUcLap, "a5920g"))
		return strncmp(p, "LAPTOPS/", 8) != 0;
	snprintf(pre, sizeof(pre), "LAPTOPS/%s/", gUcLap);
	return !strncmp(p, pre, strlen(pre));
}
static void ucAsync(const char *lap, const char *build) {
	static int n;
	static char cmd[3000];
	char q[1300], qf[300], ql[80];
	if (gUcLoading)
		unlink(gUcFile);
	snprintf(gUcFile, sizeof(gUcFile), "%s/cfg-%d", runDir(), ++n);
	snprintf(gUcLap, sizeof(gUcLap), "%s", lap);
	shq(gDir, q, sizeof(q));
	shq(gUcFile, qf, sizeof(qf));
	shq(lap, ql, sizeof(ql));
	snprintf(cmd, sizeof(cmd), "( cd %s && { grep -q PRESET_CONFIG ./install-efi.command 2>/dev/null && /usr/bin/env "
		"EFI5920G_LIST=configs EFI5920G_PRESET_LAPTOP=%s EFI5920G_PRESET_BUILD=%s /bin/bash ./install-efi.command 2>/dev/null; } "
		"> %s.part; mv %s.part %s ) > /dev/null 2>&1 < /dev/null &", q, ql, build, qf, qf, qf);
	gUcLoading = 1;
	gNUc = 0;
	bgSys(cmd);                                     /* ui7m-c5: the shell starts on a worker thread */
}
static void ucShow(void);
static void ucDone(void) {
	FILE *f = fopen(gUcFile, "r");
	char line[1100], *fl[10];
	gUcLoading = 0;
	gNUc = 0;
	gNUlp = 0;
	while (f && fgets(line, sizeof(line), f)) {
		chomp(line);
		int nf = 0;
		for (char *p = line; nf < 10; ) {          /* tab-separated */
			fl[nf++] = p;
			char *t = strchr(p, '\t');
			if (!t)
				break;
			*t = 0;
			p = t + 1;
		}
		if (nf >= 9 && !strcmp(fl[0], "C") && strcmp(fl[2], "installer") && gNUlp < MAXULP && ucMine(fl[1]) &&   /* lp7l */
		    (strstr(fl[1], "rootpatch") || (nf >= 10 && fl[9][0] && strncmp(fl[9], "none", 4) && strncmp(fl[9], "-", 1)))) {
			gUlpMin[gNUlp] = atoi(fl[7]);
			gUlpMax[gNUlp++] = atoi(fl[8]) ? atoi(fl[8]) : 99;
		}
		if (nf < 9 || strcmp(fl[0], "C") || strcmp(fl[2], "installer") || gNUc >= MAXUC || !fl[1][0] || fl[1][0] == '/' ||
		    strstr(fl[1], "..") || strlen(fl[1]) >= sizeof(gUc[0].path) || !ucMine(fl[1]))
			continue;
		snprintf(gUc[gNUc].path, sizeof(gUc[0].path), "%s", fl[1]);
		snprintf(gUc[gNUc].name, sizeof(gUc[0].name), "%s", fl[5]);
		snprintf(gUc[gNUc].purpose, sizeof(gUc[0].purpose), "%s", fl[6]);
		gUc[gNUc].dmin = atoi(fl[7]);
		gUc[gNUc].dmax = atoi(fl[8]) ? atoi(fl[8]) : 99;
		gNUc++;
	}
	if (f)
		fclose(f);
	unlink(gUcFile);
	ucShow();
}
static void ucSpan(int *lo, int *hi) {             /* the systems going on the stick: the list, else the one picked */
	int r = curR();
	*lo = 99;
	*hi = 0;
	for (int i = 0; i < gNQ; i++) {
		int d = devVerD(gQ[i].id);
		if (d && d < *lo) *lo = d;
		if (d > *hi) *hi = d;
	}
	if (!gNQ && r >= 0)
		*lo = *hi = devVerD(gR[r].id);
	if (*lo > *hi) {
		*lo = 8;
		*hi = 25;
	}
}
static void ucBuildWidth(int narrow) {
	NSRect fr;
	GET_RECT(&fr, gBuildP, "frame");
	fr.size.width = narrow ? 200 : CW;             /* r1: split where the Laptop row is */
	mRect(gBuildP, "setFrame:", fr);
	if (narrow) {
		fr.origin.x = CX + 206;
		fr.size.width = CW - 206;
		mRect(gUcP, "setFrame:", fr);
	}
}
/* lp7l: 8.2. 1 when the stick carries the root-patch files: a macOS 11+ going on it that the laptop has a root-patch
   setup for, and the patch files in this folder (the full READY zip) */
static int lpCarryApplies(void) {
	char a[1300], b[1300];
	int lo, hi;
	if (macPlain() || distro() || gUcLoading || !gNUlp)
		return 0;
	snprintf(a, sizeof(a), "%s/Extras/legacypatch/legacypatch", gDir);
	snprintf(b, sizeof(b), "%s/Extras/OCLP/LegacyPatch-Payloads.dmg", gDir);
	if (access(a, 0) || access(b, 0))
		return 0;
	ucSpan(&lo, &hi);
	if (lo < 20)
		lo = 20;
	for (int i = 0; i < gNUlp; i++)
		if (gUlpMax[i] >= lo && gUlpMin[i] <= hi && hi >= 20)
			return 1;
	return 0;
}
static int lpKdkApplies(void) {                    /* a KDK only matters for 13 and later (Darwin 22) */
	int lo, hi;
	ucSpan(&lo, &hi);
	return lpCarryApplies() && hi >= 22;
}
static void lpMenuSync(void) {
	int on = lpCarryApplies();
	if (gVerItem) {                                /* stick18 */
		mBool(gVerItem, "setEnabled:", gAdv && !distro());
		mLong(gVerItem, "setState:", gVerify);
	}
	if (gLpCarryItem) {
		mBool(gLpCarryItem, "setEnabled:", on && gAdv);   /* r1: gAdv: for 10.4, where the menu still shows in Basic */
		mLong(gLpCarryItem, "setState:", on && !gLpNoCarry);
	}
	if (gLpKdkItem) {
		mBool(gLpKdkItem, "setEnabled:", gAdv && on && !gLpNoCarry && lpKdkApplies());
		mLong(gLpKdkItem, "setState:", on && !gLpNoCarry && lpKdkApplies() && !gLpNoKdk);
	}
}
static void lpCarryPicked(id self, SEL _c, id sender) {
	if (sender == gVerItem && gVerItem) {          /* stick18 */
		gVerify = !gVerify;
		lpMenuSync();
		say(gVerify ? "Each installer is read back and checked after it is written: 3 to 4 more minutes each." :
			"Installers are not read back after writing.");
		return;
	}
	if (sender == gLpKdkItem)
		gLpNoKdk = !gLpNoKdk;
	else
		gLpNoCarry = !gLpNoCarry;
	lpMenuSync();
	say(lpCarryApplies() && !gLpNoCarry ? "The stick carries the root-patch files: the installer on it offers root patches "
		"after macOS is installed." : "The stick carries no root-patch files.");
}
static void ucShow(void) {                         /* the rows that fit, and the pop-up when there is a choice */
	lpMenuSync();                                  /* lp7l */
	int lo, hi, keep = -1;
	ucSpan(&lo, &hi);
	gNUcFit = 0;
	for (int i = 0; i < gNUc; i++)
		if (gUc[i].dmax >= lo && gUc[i].dmin <= hi)
			gUcFit[gNUcFit++] = i;
	if (gUcPick[0] && gNUcFit > 1)                 /* the one picked before, while it still fits */
		for (int k = 0; k < gNUcFit; k++)
			if (!strcmp(gUc[gUcFit[k]].path, gUcPick))
				keep = k;
	int show = gNUcFit > 1 && !macPlain() && !distro() && !gUcLoading;
	if (show) {
		m0(gUcP, "removeAllItems");
		for (int k = 0; k < gNUcFit; k++)
			addItem(gUcP, gUc[gUcFit[k]].name);
		mLong(gUcP, "selectItemAtIndex:", keep >= 0 ? keep : 0);
	}
	mBool(gUcP, "setHidden:", !(show && gAdv));    /* r1: shown in Advanced only; its items are kept filled (ucPath reads them) */
	ucBuildWidth(show && gAdv);
	if (show) {
		int k = selIndex(gUcP);
		char b[400];
		k = k >= 0 && k < gNUcFit ? gUcFit[k] : gUcFit[0];
		snprintf(b, sizeof(b), "The setup the stick starts with: %s File: %s.", gUc[k].purpose, gUc[k].path);
		m1(gUcP, "setToolTip:", ns(b));
	}
	mBool(gUcP, "setEnabled:", !gBusy);
	if (!gAdv)                                     /* r1: the setups came in: Basic's line may be due, or over */
		devBas();
}
static const char *ucPath(void) {                  /* the setup used: the pick, or the only one that fits; "" none */
	if (macPlain() || gUcLoading || !gNUcFit)
		return "";
	int k = gNUcFit > 1 ? selIndex(gUcP) : 0;
	return gUc[gUcFit[k >= 0 && k < gNUcFit ? k : 0]].path;
}
/* r1: 1 while a choice that only Advanced shows differs from a new window's, for the stick as it would be made now.
   Basic then says so, in the window (devBas) and in the Erase question; nothing is reset. A plain Mac stick and a distro
   read none of them (makePressed). */
static int advChanged(void) {
	if (macPlain() || distro())
		return 0;
	if (sideMode(curLap()) && selIndex(gSideP) > 0)    /* BIOS, or the picker's input */
		return 1;
	if (selIndex(gBuildP) > 0)                     /* Startup: Everyday */
		return 1;
	if (!gUcLoading && gNUcFit > 1 && selIndex(gUcP) > 0)   /* another setup */
		return 1;
	if (devEnv()[0] || uiToggleOn(gDumpT) || gVerify)   /* a device row; the hardware dump; stick18 */
		return 1;
	return lpCarryApplies() && (gLpNoCarry || (lpKdkApplies() && gLpNoKdk));   /* Options */
}
static const char *ucName(void) {
	const char *p = ucPath();
	for (int i = 0; p[0] && i < gNUc; i++)
		if (!strcmp(gUc[i].path, p))
			return gUc[i].name;
	return "";
}
static void ucRefresh(void) {                      /* refresh(): ask again when the laptop or the build changed */
	int l = curLap(), rel = gHaveRel && selIndex(gBuildP) == 1;
	char key[80];
	if (distro())                                  /* distro1: Options > the root-patch files go off */
		lpMenuSync();
	if (macPlain() || distro() || l < 0 || !gDir[0]) {
		gNUc = gNUcFit = 0;
		gUcKey[0] = 0;
		mBool(gUcP, "setHidden:", 1);
		ucBuildWidth(0);
		return;
	}
	snprintf(key, sizeof(key), "%s|%s", gLp[l].id, rel ? "release" : "debug");
	if (strcmp(key, gUcKey)) {
		snprintf(gUcKey, sizeof(gUcKey), "%s", key);
		ucAsync(gLp[l].id, rel ? "release" : "debug");
	}
	ucShow();
}
static void ucPicked(id self, SEL _c, id sender) {
	int k = selIndex(gUcP);
	if (k >= 0 && k < gNUcFit)
		snprintf(gUcPick, sizeof(gUcPick), "%s", gUc[gUcFit[k]].path);
	ucShow();
}
/* ---- distro1: what the engine says about the images ----
   EFI5920G_LIST=distros (DIMG lines) attaches every image it finds, so it runs when the item is first chosen and after the
   Rescan button; EFI5920G_DISTRO_INFO=<image> (DINFO, DGATE, DVERDICT, DERR) for a file chosen here, another laptop, or a
   verdict whose reasons are all needed. A background shell writes the answer, tick: reads it, never two at once (both
   attach images). Quitting leaves the shell to detach its image; it then removes its own file. */
static const char *disLap(void) { return curLap() >= 0 ? gLp[curLap()].id : "a5920g"; }
static const char *disLapName(void) { return curLap() >= 0 ? gLp[curLap()].name : "Acer Aspire 5920G"; }
static int disU8(const char *t) { return ((id (*)(id, SEL, const char *))objc_msgSend)(C("NSString"), S("stringWithUTF8String:"), t) != 0; }
static void disText(const char *in, char *out, size_t n, int why) {   /* the script's words, or a disk's: bounded, one line, no | */
	size_t o = 0;
	for (; *in && o + 4 < n; in++) {
		if (*in == '\'')
			o += (size_t)snprintf(out + o, n - o, "\xE2\x80\x99");
		else if ((unsigned char)*in >= 0x20 && *in != 0x7F)
			out[o++] = *in == '|' ? '/' : *in;
	}
	out[o] = 0;
	if (why && o) {                                /* a sentence of its own in the window; r1: any first word but iATKOS, iPC */
		size_t e = 0, up = 0;
		for (; out[e] && out[e] != ' '; e++)
			up |= out[e] >= 'A' && out[e] <= 'Z';
		if (!up && out[0] >= 'a' && out[0] <= 'z')
			out[0] -= 32;
		if (o + 1 < n && !strchr(".!?:", out[o - 1])) {
			out[o] = '.';
			out[o + 1] = 0;
		}
	}
	if (!disU8(out))                               /* not UTF-8, or cut inside a letter */
		for (char *p = out; *p; p++)
			if ((unsigned char)*p >= 0x80)
				*p = '?';
}
static void disLabel(int i, const char *t) {   /* the engine has no name for an image it cannot mount: the file's own */
	disText(t, gDi[i].label, sizeof(gDi[0].label), 0);
	if (!gDi[i].label[0])
		disText(base(gDi[i].path), gDi[i].label, sizeof(gDi[0].label), 0);
}
static int disNeed(int i) {                    /* no verdict for this laptop yet, or not every reason */
	return !gDi[i].verdict[0] || strcmp(gDi[i].lap, disLap()) ||
		((!strcmp(gDi[i].verdict, "warn") || !strcmp(gDi[i].verdict, "no")) && !gDi[i].all[0]);
}
static void disTitle(int i, const char *rel, const char *ld) {
	char a[60], b[80];
	disText(rel, a, sizeof(a), 0);
	disText(ld, b, sizeof(b), 0);
	int r = a[0] && strcmp(a, "?") && strcmp(a, "unknown"), l = b[0] && strcmp(b, "none");
	snprintf(gDi[i].title, sizeof(gDi[0].title), "%s%s%s%s%s", gDi[i].label, r ? ", " : "", r ? a : "", l ? ", " : "", l ? b : "");
}
static int disFind(const char *path) { for (int i = 0; i < gNDi; i++) if (!strcmp(gDi[i].path, path)) return i; return -1; }
static int disNew(const char *path) {
	int i = gNDi < MAXDI ? gNDi++ : MAXDI - 1;
	memset(&gDi[i], 0, sizeof(gDi[0]));
	snprintf(gDi[i].path, sizeof(gDi[0].path), "%s", path);
	return i;
}
static void disStatus(void) {
	int look = distro() && gDisJob == 1;
	bar(0, look);
	say(look ? "Looking for distro images\xE2\x80\xA6" : hintText());
}
static void disStart(void) {                   /* refresh(): what is due next */
	static int n;
	static char cmd[6000];
	char q[1300], qp[4200], qf[300], ql[80];
	int i = disCur();
	if (gDisJob || gBusy || gRunning || !distro() || macPlain() || !(gDisWant || (i >= 0 && disNeed(i))))
		return;
	gDisJob = gDisWant ? 1 : 2;
	snprintf(gDisJobPath, sizeof(gDisJobPath), "%s", gDisWant ? "" : gDi[i].path);
	snprintf(gDisJobLap, sizeof(gDisJobLap), "%s", disLap());
	snprintf(gDisFile, sizeof(gDisFile), "%s/distro-%d", runDir(), ++n);
	shq(gScript, q, sizeof(q));
	shq(gDisJobPath, qp, sizeof(qp));
	shq(gDisJobLap, ql, sizeof(ql));
	shq(gDisFile, qf, sizeof(qf));
	int cn = snprintf(cmd, sizeof(cmd), "( /usr/bin/env %s%s EFI5920G_LAPTOP=%s EFI5920G_USBLOG=/dev/null /bin/bash %s > %s.part 2>/dev/null; "
		"mv %s.part %s; kill -0 %d 2>/dev/null || { rm -f %s; rmdir '%s'; } ) > /dev/null 2>&1 < /dev/null &",
		gDisWant ? "EFI5920G_LIST=distros" : "EFI5920G_DISTRO_INFO=", gDisWant ? "" : qp, ql, q, qf, qf, qf, getpid(), qf, runDir());
	int list = gDisWant;
	gDisWant = 0;
	if (!gRunDir[0] || cn < 0 || (size_t)cn >= sizeof(cmd) || !bgSys(cmd)) {
		gDisJob = 0;
		if (!list) {
			snprintf(gDi[i].verdict, sizeof(gDi[0].verdict), "derr");
			snprintf(gDi[i].reason, sizeof(gDi[0].reason), "This image could not be checked.");
			snprintf(gDi[i].lap, sizeof(gDi[0].lap), "%s", gDisJobLap);
		}
		return;
	}
	if (list)
		disStatus();
}
static const char *const kDisV[4] = {"ok", "warn", "no", "never"};
static int disV(const char *v) { for (int i = 0; i < 4; i++) if (!strcmp(kDisV[i], v)) return i; return -1; }
static void disReadList(FILE *f) {             /* DIMG|path|label|release|loader|method|MB|verdict|reason */
	char line[4096], *t[10];
	int o = gDisOwn[0] ? disFind(gDisOwn) : -1;
	if (o > 0)
		gDi[0] = gDi[o];
	gNDi = o >= 0;                                 /* the file chosen here stays, and is checked again */
	gDi[0].verdict[0] = 0;
	while (f && fgets(line, sizeof(line), f)) {
		int whole = strchr(line, '\n') != 0;
		if (!whole) {                              /* longer than any real line: left out */
			while (fgets(line, sizeof(line), f) && !strchr(line, '\n')) ;
			continue;
		}
		if (splitBar(line, t, 10) != 9 || strcmp(t[0], "DIMG") || t[1][0] != '/' || strlen(t[1]) >= sizeof(gDi[0].path) ||
		    disV(t[7]) < 0 || !disU8(t[1]) || disFind(t[1]) >= 0 || gNDi >= MAXDI)
			continue;                              /* (a | in a name shifts the fields: left out too) */
		int i = disNew(t[1]);
		disLabel(i, t[2]);
		disTitle(i, t[3], t[4]);
		snprintf(gDi[i].verdict, sizeof(gDi[0].verdict), "%s", t[7]);
		disText(t[8], gDi[i].reason, sizeof(gDi[0].reason), 1);
		snprintf(gDi[i].lap, sizeof(gDi[0].lap), "%s", gDisJobLap);
	}
}
static void disReadOne(FILE *f, int i) {
	char line[4096], *t[3], rel[60] = "", ld[80] = "", why[4][300], err[300] = "";
	int v = -1;
	why[0][0] = why[1][0] = why[2][0] = why[3][0] = gDi[i].all[0] = 0;
	gDi[i].apple = 0;
	while (f && fgets(line, sizeof(line), f)) {
		int n = splitBar(line, t, 3), g = n >= 2 ? disV(t[1]) : -1;
		if (n == 3 && !strcmp(t[0], "DINFO")) {
			if (!strcmp(t[1], "label"))
				disLabel(i, t[2]);
			else if (!strcmp(t[1], "release"))
				snprintf(rel, sizeof(rel), "%s", t[2]);
			else if (!strcmp(t[1], "loader"))
				snprintf(ld, sizeof(ld), "%s", t[2]);
			else if (!strcmp(t[1], "method"))
				gDi[i].apple = !strncmp(t[2], "retail", 6);
		} else if (n == 3 && !strcmp(t[0], "DGATE") && g >= 0) {
			char w[300];
			size_t k = strlen(gDi[i].all);
			disText(t[2], w, sizeof(w), 1);
			if (!why[g][0])
				snprintf(why[g], sizeof(why[0]), "%s", w);
			if (g && k + strlen(w) + 8 < sizeof(gDi[0].all))   /* a whole reason or none */
				snprintf(gDi[i].all + k, sizeof(gDi[0].all) - k, "%s\xE2\x80\xA2 %s", k ? "\n" : "", w);
		} else if (n == 2 && !strcmp(t[0], "DVERDICT"))
			v = g;
		else if (n >= 2 && !strcmp(t[0], "DERR"))
			disText(t[1], err, sizeof(err), 1);
	}
	if (v >= 0 && !err[0]) {
		disTitle(i, rel, ld);
		snprintf(gDi[i].reason, sizeof(gDi[0].reason), "%s", gDi[i].apple ?   /* the engine names a Terminal item */
			"This is Apple\xE2\x80\x99s own installer. Choose its release in System instead." : why[v]);
		if (!gDi[i].all[0])
			snprintf(gDi[i].all, sizeof(gDi[0].all), "\xE2\x80\xA2 %s", why[v][0] ? why[v] : "No reason was given.");
	} else
		snprintf(gDi[i].reason, sizeof(gDi[0].reason), "%s", err[0] ? err : "This image could not be read.");
	snprintf(gDi[i].verdict, sizeof(gDi[0].verdict), "%s", v >= 0 && !err[0] ? kDisV[v] : "derr");
	snprintf(gDi[i].lap, sizeof(gDi[0].lap), "%s", gDisJobLap);
}
static double gDoneAt;
static void disDone(void) {                    /* tick: the answer is in */
	FILE *f = fopen(gDisFile, "r");
	int job = gDisJob, i = job == 2 ? disFind(gDisJobPath) : -1;
	if (job == 1) {
		disReadList(f);
		gDisListed = 1;
	} else if (i >= 0)
		disReadOne(f, i);
	if (f)
		fclose(f);
	unlink(gDisFile);
	gDisFile[0] = 0;
	gDisJob = 0;
	gDoneAt = CFAbsoluteTimeGetCurrent();          /* its own mounts start no Rescan */
	if (distro())
		fillSources();
	if (job == 1 && !gBusy && !gRunning)
		disStatus();
	refresh();
	if (gDisVol) {                                 /* a stick came or went meanwhile */
		gDisVol = 0;
		((void (*)(id, SEL, SEL, id, double))objc_msgSend)(gTarget, S("performSelector:withObject:afterDelay:"), S("autoRescan:"),
			(id)0, 3.5);
	}
}
static const char *disInfo(int i) {            /* the line under Installer From */
	static char ok[120];
	snprintf(ok, sizeof(ok), "This image works on the %s.", disLapName());
	return macPlain() ? "A distro is for PCs. Pick the laptop the stick is for." :
		i < 0 ? gDisListed && !gDisJob && !gNDi ? "No distro image was found. Choose one: iso, dmg, cdr, img, raw, hfs or toast." :
		"An image of the distro\xE2\x80\x99s disc: iso, dmg, cdr, img, raw, hfs or toast." :
		disNeed(i) ? "Checking this image\xE2\x80\xA6" : !strcmp(gDi[i].verdict, "ok") ? ok : gDi[i].reason;
}
static void refresh(void) {
	int r = curR(), s = curSrc(), d = curD();
	sideFill();
	usbDev();                                      /* devslots7e */
	ucRefresh();                                   /* cfall7h: the stick's installer setup */
	disStart();                                    /* distro1 */
	if (gMacLine)
		mBool(gMacLine, "setHidden:", !gNN || distro());   /* r2: a distro has its own line about the laptop */
	if (r >= 0) {
		const char *id = gR[r].id;
		if (macPlain())
			setText(gRelInfo, !strcmp(id, "10.4") || !strcmp(id, "10.5") ?
				"Apple sold this system on DVD only. Use an install DVD for Intel Macs, or a disk image of it." :
				!strcmp(id, "10.6") ? "Apple sold this system on DVD only. Use the install DVD, or a disk image of it." :
				gR[r].dl ? "Apple\xE2\x80\x99s full installer can be downloaded here." : "Use an installer you have.");
		else
		setText(gRelInfo, !strcmp(id, "10.4") || !strcmp(id, "10.5") || !strcmp(id, "10.6") ?
			"Apple sold this system on DVD only. Use the install DVD, or a disk image of it." :
			gR[r].dl ? "Apple\xE2\x80\x99s full installer can be downloaded here." :
			"Use an installer you have, or Apple\xE2\x80\x99s recovery image.");
	}
	if (s >= 0) {
		char wb[120];                              /* airport7d */
		const char *t = gSrcKind[s] == 1 ? ui_ctlDarwin() < 9 ? "Saved in your Documents folder and checked. A stopped download carries on." :
			"Saved in your Downloads folder and checked. A stopped download carries on." :
			gSrcKind[s] == 2 ? mon_wifi_text("About 500 MB. The stick then installs over the network (Ethernet or Wi-Fi).", wb,
				sizeof(wb), 0) :
			gSrcKind[s] == 3 ? "An install DVD image, InstallESD.dmg, InstallMacOSX.dmg, InstallAssistant.pkg or an Install app." :
			gAdv ? gSrcPath[s] : "";                   /* r1: the path is Advanced's; Basic has it in the pop-up's tooltip (devTips) */
		setText(gSrcInfo, t);
	} else
		setText(gSrcInfo, "");
	if (gDisHave) {                                /* distro1; r1: also while Basic has taken the item out of System */
		int dis = distro();
		if (dis) {
			setText(gRelInfo, "One distro per stick. It starts with its own boot loader, without OpenCore.");
			setText(gSrcInfo, disInfo(disCur()));
		}
		mLong(m0(gSrcInfo, "cell"), "setLineBreakMode:", dis ? 4 : 5);
		m1(gSrcInfo, "setToolTip:", dis ? ns(disInfo(disCur())) : (id)0);
	}
	int bad = d >= 0 && (strstr(gD[d].desc, "(write-protected)") || (strstr(gD[d].desc, "(4K sectors") && !macPlain()));
	setText(gDiskInfo, d >= 0 && strstr(gD[d].desc, "(write-protected)") ?
			"This one is write-protected (an SD card\xE2\x80\x99s lock switch?). Unlock it and click Rescan." :
		d >= 0 && strstr(gD[d].desc, "(4K sectors") ?
			macPlain() ? (gAdv ? "A Mac may not start from this stick (it has 4096-byte sectors). Another one is safer." :   /* r1: the reason is Advanced's */
				"A Mac may not start from this stick. Another one is safer.") :
			gAdv ? "The laptop cannot start from this stick (it has 4096-byte sectors). Pick another one." :
				"The laptop cannot start from this stick. Pick another one." :
		gND ? "Everything on it will be erased (you confirm first). 8 GB or more; a USB 2 stick is fine." :
		gListed ? "Plug in a USB stick or SD card of 8 GB or more. It appears here by itself." : "");
	mBool(gRel, "setEnabled:", !gBusy && gNR > 0);
	mBool(gSrcP, "setEnabled:", !gBusy && (r >= 0 || distro()));
	mBool(gDisk, "setEnabled:", !gBusy && gND > 0);
	mBool(gRescan, "setEnabled:", !gBusy);
	mBool(gLapP, "setEnabled:", !gBusy && gNLap > 0 && !macPlain());
	mBool(gMaker, "setEnabled:", !gBusy && (gNMk > 1 || gMacIdx > 0));
	mBool(gEra, "setEnabled:", !gBusy && gNEra > 1 && !macPlain());
	mBool(gQP, "setEnabled:", !gBusy && gNQ > 0);
	mBool(gQAdd, "setEnabled:", !gBusy && r >= 0 && s >= 0 && gSrcKind[s] != 3);
	mBool(gQDel, "setEnabled:", !gBusy && gNQ > 0);
	{
		char b[300];
		int over = !distro() && gNQ && d >= 0 && gD[d].fit >= 0 && gNQ > gD[d].fit;
		if (over)
			snprintf(b, sizeof(b), "This stick holds at most %d of these: pick a bigger stick, or remove one.", gD[d].fit);   /* r1: no disk number */
		else if (gNQ) {
			int qi = selIndex(gQP);
			if (qi < 0 || qi >= gNQ)
				qi = gNQ - 1;
			snprintf(b, sizeof(b), "Installer %d of %d: %s.%s", qi + 1, gNQ, gQ[qi].what, gBusy || gNQ >= MAXQ ||
				(d >= 0 && gD[d].fit >= 0 && gNQ >= gD[d].fit) ? "" : " Click Add for one more.");
		} else if (!gListed || gBusy)              /* nothing to add yet, or Add is off while a stick is made */
			b[0] = 0;
		else
			snprintf(b, sizeof(b), "To put several installers on one stick, choose each system and click Add.");
		setText(gQInfo, b);
		if (over)
			bad = 1;
	}
	mBool(gBuildP, "setEnabled:", !gBusy && !macPlain());
	uiToggleEnable(gDumpT, !gBusy);
	uiToggleHide(gDumpT, !gAdv || macPlain() || distro());  /* dump1: OpenCore runs it; a plain Mac or distro stick has none; r1: Advanced only, its setting stays */
	mBool(gSideP, "setEnabled:", !gBusy && !macPlain());
	if (gNN)
		m1(gLapP, "setToolTip:", ns("Not needed for a real Mac: it starts macOS by itself."));
	else if (curLap() >= 0)
		m1(gLapP, "setToolTip:", ns(gAdv && gLp[curLap()].hint[0] ? gLp[curLap()].hint :   /* r1: chips and card names are Advanced's */
			"The exact model the stick is for."));
	/* 2.8.3: while a stick is written the button is Stop (no Return key on it then) */
	m1(gMake, "setTitle:", ns(gRunning ? "Stop\xE2\x80\xA6" : "Make Stick\xE2\x80\xA6"));
	uiFit(gMake);
	m1(gMake, "setToolTip:", ns(gRunning ? "Stops writing. The stick must then be made again." :
		"Erases the stick and makes the installer on it. Asks first."));
	m1(gMake, "setKeyEquivalent:", ns(gRunning ? "" : "\r"));
	mBool(gMake, "setEnabled:", gRunning ? !gStopping && !gRootWait : !gRootWait && (!gBusy && d >= 0 && !bad &&
		(distro() ? disCur() >= 0 && !gDisJob && !macPlain() && !disNeed(disCur()) :   /* distro1 */
		gNQ > 0 || (r >= 0 && s >= 0 && gSrcKind[s] != 3))));
	if (gDevLine)                                  /* devslots7e */
		devTips();
	sdRefreshD();                                  /* sd7h: a card's line */
	uiAvailWindowSync(gWin ? m0(gWin, "contentView") : 0, gBusy || gRunning);   /* ui7i */
}

/* ---- running make-installer-usb.command as root ---- */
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
static void rootAbandon(id self, SEL _c, id note) {   /* applicationWillTerminate: quitting while osascript runs */
	char p[64];
	runClean();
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
static const char *rootWhy(void) {
	static char w[260];
	snprintf(w, sizeof(w), "Could not start as administrator%s%s", gRootErr[0] ? ": " : ".", gRootErr);
	return w;
}
static int runRoot(const char *cmd) {          /* async root: 0 started (tick: / rootPoll tells how it ended), -1 not */
	return rootLaunch(cmd);
}

static int runRootDir(const char *cmd) {       /* c7c: one that writes in the run folder: root checks it too */
	static char g[64000];
	return runDirOk(gRunDir) && runDirRoot(gRunDir, cmd, g, sizeof(g)) ? runRoot(g) : -1;
}

static int gSeq, gExit = -999;
static char gProg[256], gOut[256], gRun[64000], gRunRel[400], gRunDisk[16], gRunDesc[200];
static void runClean(void) {                   /* quitting: the folder goes, unless a root job still writes in it */
	char p[80];
	if (!gRunDir[0] || gRunning || gRootWait)
		return;
	if (runDirOk(gRunDir)) {                       /* c7b I3: with whatever is left in it; the name is mkdtemp's own */
		snprintf(p, sizeof(p), "/bin/rm -rf '%s'", gRunDir);
		system(p);
	}
	gRunDir[0] = 0;
}
static long gProgOff, gOutOff;
static double gPct;

static void readNew(const char *path, long *off, void (*line)(char *)) {
	FILE *f = fopen(path, "r");
	if (!f)
		return;
	char b[1200];
	long pos = 0;
	while (fgets(b, sizeof(b), f)) {
		long l = (long)strlen(b);
		if (pos >= *off && l && b[l - 1] == '\n') {
			line(b);
			*off = pos + l;
		}
		pos += l;
	}
	fclose(f);
}
static void progLine(char *l) {
	char s[400];
	chomp(l);
	if (!strncmp(l, "EXIT ", 5)) {
		gExit = atoi(l + 5);
		return;
	}
	if (l[0] == 'P' && l[1] == ' ') {
		int pct = atoi(l + 2);
		const char *t = l + 2;
		while (*t && *t != ' ') t++;
		while (*t == ' ') t++;
		gPct = pct;
		bar(pct, 0);
		snprintf(s, sizeof(s), "%s\xE2\x80\xA6", t);
		say(s);
	} else if (l[0] == 'D' && l[1] == ' ') {    /* D <bytes> <total> <file> */
		char *p = l + 2;
		long long b = atoll(p);
		while (*p && *p != ' ') p++;
		while (*p == ' ') p++;
		long long t = atoll(p);
		while (*p && *p != ' ') p++;
		while (*p == ' ') p++;
		if (t > 0) {
			double f = (double)b / (double)t;
			if (f > 1.0) f = 1.0;
			bar(4.0 + 56.0 * f, 0);
			snprintf(s, sizeof(s), "Downloading %s: %lld of %lld MB (%d %%)\xE2\x80\xA6", p, b / 1000000, t / 1000000, (int)(f * 100));
		} else
			snprintf(s, sizeof(s), "Downloading %s: %lld MB so far\xE2\x80\xA6", p, b / 1000000);
		say(s);
	}
}
static void outLine(char *l) {
	char c[1200];
	size_t o = 0;
	for (const char *p = l; *p && o + 2 < sizeof(c); p++) {
		if (*p == 0x1B) {
			p++;
			if (*p == '[') { p++; while (*p && !((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z'))) p++; }
			if (!*p) break;
			continue;
		}
		if (*p == '\r')
			continue;
		if (p[0] == '.' && p[1] == '.' && p[2] == '.' && o + 4 < sizeof(c)) {   /* shots7f U01: "..." as "\xE2\x80\xA6" */
			c[o++] = '\xE2', c[o++] = '\x80', c[o++] = '\xA6';
			p += 2;
			continue;
		}
		c[o++] = *p;
	}
	c[o] = 0;
	size_t r = strlen(gRun);
	snprintf(gRun + r, sizeof(gRun) - r, "%s", c);   /* the run's own record keeps every line */
	{                                              /* shots7f U01: the menu answers ("[What do you want to do? -> 1]") stay out of the window */
		const char *a = c;
		while (*a == ' ')
			a++;
		const char *e = strstr(a, " -> ");
		if (*a == '[' && e && strchr(e, ']'))
			return;
	}
	textAdd(c);
}
static void rescanPressed(id self, SEL _c, id sender);

/* 3.0 (on request): the output of every stick in its own window, Window > Show Log
   (Command-L), as Install Acer EFI and the macOS Installer's Window > Installer Log. It opens by itself when a stick
   fails; the text is kept while the window is closed. Window > Open Log File in Console opens the saved log. */
static NSRect visible(void);
static void logPlace(void) {
	NSRect fr, vf = visible();
	GET_RECT(&fr, gWin, "frame");
	CGFloat lw = 600, lh = 420;
	CGFloat x = fr.origin.x + fr.size.width + 10, top = fr.origin.y + fr.size.height;
	if (vf.size.width > 0 && x + lw > vf.origin.x + vf.size.width) {   /* shots7f U01: no room on the right: left, below, then over */
		if (fr.origin.x - 10 - lw >= vf.origin.x)
			x = fr.origin.x - 10 - lw;
		else if (fr.origin.y - 10 - lh >= vf.origin.y)
			x = fr.origin.x, top = fr.origin.y - 10;
		else
			x = fr.origin.x + 40, top -= 60;
	}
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
static void toggleLog(id self, SEL _c, id sender) {
	logShow(!((BOOL (*)(id, SEL))objc_msgSend)(gLogWin, S("isVisible")));
}
static void windowWillClose(id self, SEL _c, id note) {
	id w = m0(note, "object");
	if (w == gLogWin) {
		if (gLogItem)
			m1(gLogItem, "setTitle:", ns("Show Log"));
		if (gLogB)
			m1(gLogB, "setTitle:", ns("Show Log"));
	} else if (w == gWin) {                        /* the main window closing ends the app, as before */
		if (gLogWin)
			m1(gLogWin, "orderOut:", (id)0);
		m1(m0(C("NSApplication"), "sharedApplication"), "terminate:", (id)0);
	}
}
static void logBuild(void) {
	gLogWin = ((id (*)(id, SEL, NSRect, unsigned long, unsigned long, BOOL))objc_msgSend)(m0(C("NSWindow"), "alloc"),
		S("initWithContentRect:styleMask:backing:defer:"), R(0, 0, 600, 420), 1 | 2 | 4 | 8, 2, 1);   /* + resizable */
	m1(gLogWin, "setTitle:", ns("USB Installer Maker Log"));
	uiThNoTabs(gLogWin);                           /* acer-tahoe1 */
	mBool(gLogWin, "setReleasedWhenClosed:", 0);
	m1(gLogWin, "setDelegate:", gTarget);
	((void (*)(id, SEL, NSSize))objc_msgSend)(gLogWin, S("setMinSize:"), (NSSize){360, 200});
	id sv = mRect(m0(C("NSScrollView"), "alloc"), "initWithFrame:", R(0, 0, 600, 420));
	mBool(sv, "setHasVerticalScroller:", 1);
	mLong(sv, "setBorderType:", 0);
	mLong(sv, "setAutoresizingMask:", 2 | 16);     /* width and height follow the window */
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
/* 2.9.8 (on request): a stick that finishes (or
   stops) while this window is in the background says so in a notice too - Growl when it runs, else Notification Center */
static void notice(int ok, const char *title, const char *body) {
	static const char *const kinds[] = {"Stick ready", "Stick not finished", 0};
	if (!nt_appActive())
		nt_post("USB Installer Maker", kinds, ok ? "Stick ready" : "Stick not finished", 0, title, body);
}
static size_t strcspn7j(const char *s) { size_t n = 0; while (s[n] && s[n] != '\n' && s[n] != '\r') n++; return n; }
static double gDoneAt;                         /* 3.0.3: when the last run ended (finished) */
static int gSlept;                             /* B3 (review 3): the Mac slept (or woke) while this run wrote */
/* stick18: the script's own line, before it copies this package to Extra Data: from here on the stick works */
#define STICK_MADE "The stick itself is finished."
static void finished(int rc) {
	char b[1000];
	gDoneAt = CFAbsoluteTimeGetCurrent();
	gRunning = 0;
	gBusy = 0;
	const char *er = strstr(gRun, "\nERROR: ");
	{                                              /* ui7j: the script stopped at a yes / no question (@@ASK) */
		char aq[300], ae[120], m[520], used[120];
		snprintf(used, sizeof(used), "%s", gAskUsed);
		gAskUsed[0] = 0;
		if (!gStopping && ask7jFind(gRun, aq, sizeof(aq), ae, sizeof(ae))) {
			bar(0, 0);
			if (ae[0] && strcmp(ae, used)) {
				snprintf(gAskQ, sizeof(gAskQ), "%s", aq);
				snprintf(gAskEnv, sizeof(gAskEnv), "%s", ae);
				say("Waiting for your answer.");
				refresh();
				ask7jSheet(gWin, gTarget, aq, "Continue makes the same stick again with that answer. Cancel leaves the stick as it is.");
				return;
			}
			if (ae[0])
				snprintf(m, sizeof(m), "The stick was not finished: the same question came back after you clicked Continue. The log window has the details.");
			else
				snprintf(m, sizeof(m), "The stick was not finished: it stopped at a question (%s). The log window has the details.", aq);
			say(sdWords(gRunDisk, m));
			logShow(1);
			refresh();
			return;
		}
	}
	if (rc == 0 && !er) {
		bar(100, 0);
		int mac = strstr(gRun, "| laptop: Mac (no OpenCore) | ") != 0;   /* 3.0.6 */
		if (mac && strstr(gRun, "STICK READY: ") && strstr(gRun, "is unmounted"))
			snprintf(b, sizeof(b), "Done: the %s stick is ready and safe to pull out. Plug it into the Mac. Hold Option while "
				"the Mac starts and choose the installer.", gRunRel);   /* r1: no disk number in the Done texts (the log has it) */
		else if (mac)
			snprintf(b, sizeof(b), "Done: the %s stick is ready. Eject it in the Finder, then plug it into the Mac. Hold Option "
				"while the Mac starts and choose the installer.", gRunRel);
		else if (strstr(gRun, "STICK READY: ") && (strstr(gRun, "is unmounted") ||
			strstr(gRun, " with its own boot loader. Pull it out")))   /* distro1 */
			snprintf(b, sizeof(b), "Done: the %s stick is ready and safe to pull out. Plug it into the laptop and start from it "
				"(on an Acer: F12 at the logo).", gRunRel);
		else
			snprintf(b, sizeof(b), "Done: the %s stick is ready. Eject it in the Finder, then start the laptop from it (on an "
				"Acer: F12 at the logo).", gRunRel);
		{                                          /* c8: the engine's own lines */
			size_t bk = strlen(b);
			if (strstr(gRun, "Disk image added: "))
				snprintf(b + bk, sizeof(b) - bk, " The disk image is on Extra Data.");
			else if (strstr(gRun, "Disk image not added: "))
				snprintf(b + bk, sizeof(b) - bk, " Disk image not added (see log).");
		}
		if (!mac && strstr(gRun, " + hardware dump at every start")) {   /* dump1 */
			size_t bk = strlen(b);
			snprintf(b + bk, sizeof(b) - bk, "%s", strstr(gRun, "Hardware dump: ") ?   /* install-efi's line once it is in the config */
				" Each start saves a hardware dump to LAPTOP-DUMP on the stick\xE2\x80\x99s EFI partition." :
				" The hardware dump was not added: this laptop\xE2\x80\x99s EFI does not have it yet.");
		}
	} else if (gStopping) {
		bar(0, 0);
		snprintf(b, sizeof(b), "%s", strstr(gRun, STICK_MADE) ?   /* stick18 */
			"Stopped. The stick is ready; only the extra copy of this package on Extra Data was left out. Eject it in the Finder before you pull it out." :
			"Stopped. The stick cannot be used until it is made again; the downloads are kept.");   /* r1: no disk number */
	} else {
		char why[300] = "";
		if (er) {
			snprintf(why, sizeof(why), "%s", er + 8);
			char *nl = strchr(why, '\n');
			if (nl) *nl = 0;
		}
		{                                          /* ui7j: hdiutil's own words, when the log has them */
			const char *h = 0, *p = gRun;
			while ((p = strstr(p, "hdiutil: ")) != 0) {
				if (p == gRun || p[-1] == '\n')
					h = p;
				p += 9;
			}
			if (h && gAdv) {                       /* r1: a tool's own words are Advanced's; the log window has them in every view */
				size_t k = strlen(why), hl = strcspn7j(h + 9);
				snprintf(why + k, sizeof(why) - k, "%shdiutil said \xE2\x80\x9C%.*s\xE2\x80\x9D", k ? "; " : "", (int)(hl > 160 ? 160 : hl), h + 9);
			}
		}
		{                                          /* ui7i K2: the reason here, not "see above" */
			char *sa = strstr(why, " (see above)");
			if (sa) *sa = 0;
		}
		if (!why[0] && rc > 128 && rc < 160 && gAdv)   /* ui7i M3: the maker was ended by a signal ("Killed: 9") */
			snprintf(why, sizeof(why), "the run was stopped (signal %d; the log says which step and why)", rc - 128);   /* ui7k */
		else if (!why[0] && rc > 128 && rc < 160)  /* r1: Basic: no signal number */
			snprintf(why, sizeof(why), "the run was stopped (the log says which step and why)");
		bar(0, 0);                                 /* ui7i A4: no bar left at a few per cent */
		if (strstr(gRun, STICK_MADE))              /* stick18 */
			snprintf(b, sizeof(b), "The stick is ready; only the extra copy of this package on Extra Data was left out%s%s. Eject it in the "
				"Finder before you pull it out.", why[0] ? ": " : "", why);
		else
			snprintf(b, sizeof(b), "The stick was not finished%s%s. Click Make Stick to try again (the downloads are kept). The "
				"log window has the details.", why[0] ? ": " : "", why);
	}
	if (gSlept && !gStopping) {                    /* B3: no assertion is held (nothing keeps the laptop awake) */
		char s[300];
		snprintf(s, sizeof(s), "%s went to sleep during the write; if the stick does not start, make it again with the lid "
			"open and the charger in.", thisName(0));
		size_t k = strlen(b);
		snprintf(b + k, sizeof(b) - k, " %s", s);
		char t[320];
		snprintf(t, sizeof(t), "\n%s\n", s);
		textAdd(t);
		const char *home = getenv("HOME");
		char lf[1100];
		snprintf(lf, sizeof(lf), "%s/Library/Logs/5920G-make-installer-usb.log", home ? home : "/tmp");
		FILE *f = fopen(lf, "a");
		if (f) {
			fputs(t, f);
			fclose(f);
		}
	}
	gSlept = 0;
	sdWords(gRunDisk, b);
	if (!gStopping) {                              /* Stop was pressed here: no notice */
		char nt[40];
		snprintf(nt, sizeof(nt), "%s", rc == 0 && !er ? "USB stick ready" : "USB stick not finished");
		notice(rc == 0 && !er, sdWords(gRunDisk, nt), b);
	}
	if (!(rc == 0 && !er) && !gStopping)           /* 3.0: a stick that failed opens the log at the reason */
		logShow(1);
	gStopping = 0;
	say(b);
	refresh();
	if (gQuitStop) {
		gQuitOK = 1;
		m1(m0(C("NSApplication"), "sharedApplication"), "terminate:", (id)0);
		return;
	}
	if (gNR == 0 && !gListing)             /* a run taken over at launch: the lists were never read */
		rescanPressed(gTarget, 0, 0);
}
static void listDone(void);
/* 3.0.3 (A-USB-1, 1529x): a stick plugged in or taken out shows up by itself. NSWorkspace's mount / unmount
   notifications (10.4 and later) start a Rescan 1.5 s later (one for a burst of them), never while a list or a run is
   going or within 3 s of a run ending (its own mounts and unmounts of the stick); the 0.25 s tick: timer stays. */
static int autoOK(void) {
	return !gBusy && !gRunning && !gListing && !gDisJob && CFAbsoluteTimeGetCurrent() - gDoneAt >= 3.0;
}
static void autoRescan(id self, SEL _c, id arg) {
	if (gDisJob)                                   /* distro1: once it is done */
		gDisVol = 1;
	if (autoOK())
		rescanPressed(self, 0, 0);
}
static void volChanged(id self, SEL _c, id note) {
	/* distro1: the images being checked are mounted in a temporary folder, a stick in /Volumes */
	if (gDisJob && !strncmp(utf8(m1(m0(note, "userInfo"), "objectForKey:", ns("NSDevicePath"))), "/Volumes/", 9))
		gDisVol = 1;
	if (!autoOK())
		return;
	((void (*)(id, SEL, id, SEL, id))objc_msgSend)(C("NSObject"), S("cancelPreviousPerformRequestsWithTarget:selector:object:"),
		self, S("autoRescan:"), (id)0);
	((void (*)(id, SEL, SEL, id, double))objc_msgSend)(self, S("performSelector:withObject:afterDelay:"), S("autoRescan:"),
		(id)0, 1.5);
}
static void sleptNote(id self, SEL _c, id note) {   /* B3: NSWorkspace will-sleep / did-wake (10.4+) */
	if (gRunning)
		gSlept = 1;
}
static void watchVolumes(void) {
	id nc = m0(m0(C("NSWorkspace"), "sharedWorkspace"), "notificationCenter");
	static const char *const nm[] = {"NSWorkspaceDidMountNotification", "NSWorkspaceDidUnmountNotification"};
	for (int i = 0; i < 2; i++)
		((void (*)(id, SEL, id, SEL, id, id))objc_msgSend)(nc, S("addObserver:selector:name:object:"), gTarget,
			S("volChanged:"), m0(ns(nm[i]), "retain"), (id)0);
	static const char *const sl[] = {"NSWorkspaceWillSleepNotification", "NSWorkspaceDidWakeNotification"};
	for (int i = 0; i < 2; i++)
		((void (*)(id, SEL, id, SEL, id, id))objc_msgSend)(nc, S("addObserver:selector:name:object:"), gTarget,
			S("sleptNote:"), m0(ns(sl[i]), "retain"), (id)0);
}
static void tick(id self, SEL _c, id timer) {
	if (gListing && gNm >= 0 && access(gListFile, 0) == 0)   /* async: fillFor needs the machine kind */
		listDone();
	if (gUcLoading && access(gUcFile, 0) == 0)      /* cfall7h: the laptop's setups are in */
		ucDone();
	if (gDisJob && access(gDisFile, 0) == 0)       /* distro1 */
		disDone();
	int rr = rootPoll(0, 0);                       /* async root: the password dialog was answered */
	if (rr != -999 && !gRunning) {                 /* a Stop whose run ended while its password dialog was up: the end's words stay */
		refresh();
		return;
	}
	if (rr == 0) {                                 /* the password was given: Stop goes on again */
		say(gStopping ? "Stopping\xE2\x80\xA6" : "Starting\xE2\x80\xA6");
		refresh();
	} else if (rr != -999 && rr != 0) {
		if (gStopping) {
			gStopping = gQuitStop = 0;
			say(rr == -128 ? "Not stopped: no password was given. The stick is still being written." :
				"Not stopped: could not run as administrator. The stick is still being written.");
		} else {                                   /* Make Stick: back to where it was before */
			gRunning = 0;
			gBusy = 0;
			bar(0, 0);
			say(rr == -128 ? "Not started: no password was given." : rootWhy());
		}
		refresh();
		return;
	}
	if (!gRunning)
		return;
	readNew(gOut, &gOutOff, outLine);
	readNew(gProg, &gProgOff, progLine);
	if (gExit != -999) {
		readNew(gOut, &gOutOff, outLine);
		int rc = gExit;
		gExit = -999;
		finished(rc);
	}
}

/* ---- buttons ---- */
static void relPicked(id self, SEL _c, id sender) {
	static int was;
	disItemSync();                                 /* r1: Basic: a release was picked, the distro item goes */
	int dis = distro();
	if (dis && !gDisListed && gDisJob != 1)        /* distro1: the first time, and after a Rescan */
		gDisWant = 1;
	fillSources();
	hint();
	refresh();
	if (dis != was)
		disStatus();
	was = dis;
}
static void disChoose(const char *p) {         /* distro1: the file chosen in the open panel */
	static const char *const ext[7] = {"iso", "dmg", "cdr", "img", "raw", "hfs", "toast"};
	const char *e = strrchr(base(p), '.'), *no = 0;
	char x[8] = "";
	for (int i = 0; e && e[i + 1] && i < 7; i++)
		x[i] = e[i + 1] >= 'A' && e[i + 1] <= 'Z' ? e[i + 1] + 32 : e[i + 1], x[i + 1] = 0;
	int ok = 0;
	for (int i = 0; i < 7; i++)
		ok |= !strcmp(x, ext[i]);
	if (!ok)
		no = "That is not a disk image. Choose an iso, dmg, cdr, img, raw, hfs or toast file.";
	else if (strchr(p, '|') || strchr(p, '\n') || strchr(p, '\r') || strlen(p) >= sizeof(gDisOwn))
		no = "That image\xE2\x80\x99s name has a | or a line break in it, or is too long. Rename it and choose it again.";
	else {
		snprintf(gDisOwn, sizeof(gDisOwn), "%s", p);
		snprintf(gDisSel, sizeof(gDisSel), "%s", p);
		int i = disFind(p);
		if (i < 0) {
			i = disNew(p);
			disLabel(i, "");
			snprintf(gDi[i].title, sizeof(gDi[0].title), "%s", gDi[i].label);
		} else
			gDi[i].verdict[0] = 0;                 /* the file may be another one now */
	}
	fillSources();
	refresh();
	if (no) {
		note(no);
		NSBeep();
	}
}
static void diskPicked(id self, SEL _c, id sender) { hint(); refresh(); }
static void srcPicked(id self, SEL _c, id sender) {
	int s = curSrc(), r = curR();
	if (gSrcMac)                                    /* 3.0.6: picked in Mac mode: kept when it goes off */
		gNNSrcK = -1;
	if (disCur() >= 0)                              /* distro1 */
		snprintf(gDisSel, sizeof(gDisSel), "%s", gSrcPath[s]);
	if (s >= 0 && gSrcKind[s] == 3 && (r >= 0 || distro())) {      /* Choose a File... */
		id op = m0(C("NSOpenPanel"), "openPanel");
		mBool(op, "setCanChooseFiles:", 1);
		mBool(op, "setCanChooseDirectories:", !distro());     /* a mounted DVD / installer volume, or an Install app */
		mBool(op, "setTreatsFilePackagesAsDirectories:", 0);
		char msg[200];
		if (distro())
			snprintf(msg, sizeof(msg), "An image of the distro\xE2\x80\x99s disc: iso, dmg, cdr, img, raw, hfs or toast");
		else
		snprintf(msg, sizeof(msg), "%s: an install DVD image, InstallESD.dmg, InstallMacOSX.dmg, InstallAssistant.pkg or an "
			"Install app", gR[r].name);
		m1(op, "setMessage:", ns(msg));
		if (mGetLong(op, "runModal") == 1) {
			id u = m0(m0(op, "URLs"), "lastObject");
			const char *p = u ? utf8(m0(u, "path")) : "";
			if (p[0] && distro()) {
				hint();
				disChoose(p);
				return;
			}
			if (p[0]) {
				snprintf(gOwn, sizeof(gOwn), "%s", p);
				snprintf(gOwnRel, sizeof(gOwnRel), "%s", gR[r].id);
			}
		}
		fillSources();
	}
	hint();
	refresh();
}
static char gWantRel[12];
static void rescanPressed(id self, SEL _c, id sender) {
	if (gListing || gRunning || gProbe || gDiskQ)
		return;
	int r = curR();
	snprintf(gWantRel, sizeof(gWantRel), "%s", r >= 0 ? gR[r].id : distro() ? "distro" : "");
	if (sender) {                                  /* distro1: the button also looks for the images again */
		gDisListed = 0;
		gDisWant = distro();
	}
	char m[160];
	snprintf(m, sizeof(m), "Looking for installers on %s and for USB sticks\xE2\x80\xA6", thisName(1));
	say(m);
	gBusy = 1;
	refresh();
	bar(0, 1);
	listStart();
}
static void listDone(void) {
	char rel[12];
	snprintf(rel, sizeof(rel), "%s", gWantRel);
	gListing = 0;
	gBusy = 0;
	bar(0, 0);
	listAll();
	gListed = 1;
	m0(gRel, "removeAllItems");
	for (int i = 0; i < gNR; i++)
		addItem(gRel, gR[i].name);
	{                                              /* distro1: the last item, when the engine is in the folder */
		char dp[1200];
		snprintf(dp, sizeof(dp), "%s/distro-usb.sh", gDir);
		gDisHave = gNR && ui_ctlDarwin() >= DIS_DARWIN && access(dp, 0) == 0;
		gDisAt = gDisHave && (gAdv || !strcmp(rel, "distro")) ? gNR : -1;   /* r1: Advanced, or it was the one chosen */
		if (gDisAt >= 0)
			addItem(gRel, DIS_ITEM);
		if (!strcmp(rel, "distro")) {
			rel[0] = 0;
			if (gDisAt >= 0) {
				mLong(gRel, "selectItemAtIndex:", gDisAt);
				snprintf(rel, sizeof(rel), "distro");
			}
		}
	}
	for (int i = 0; i < gNR; i++)
		if (!strcmp(gR[i].id, rel[0] ? rel : "10.6"))
			mLong(gRel, "selectItemAtIndex:", i);
	fillSources();
	fillDisks();
	fillFor();
	srcModeFill();                                 /* 3.0.6: fillFor may have chosen the Mac item */
	fillQueue();
	refresh();
	say(hintText());
	if (distro())                                  /* distro1: "Looking for distro images" when that runs again */
		disStatus();
}
static void forPicked(id self, SEL _c, id sender);
static void makerPicked(id self, SEL _c, id sender) {
	int d = detL();
	gWantMac = macPlain();
	srcModeFill();
	if (!gWantMac && !gNN)
		fillEras(d >= 0 && !strcmp(gLp[d].maker, curMaker()) ? d : -1);
	nnSet();
	forPicked(self, _c, sender);
	if (!gBusy && !gNote && gND) {
		const char *t = utf8(m0(gStatus, "stringValue"));
		if (!strcmp(t, HINT_MAC) || !strcmp(t, HINT_CHOOSE))
			say(hintText());
	}
}
static void eraPicked(id self, SEL _c, id sender) {
	fillModels(detL());
	forPicked(self, _c, sender);
}
static void forPicked(id self, SEL _c, id sender) {
	int l = gNN ? -1 : curLap();
	if (l >= 0)
		snprintf(gWantLap, sizeof(gWantLap), "%s", gLp[l].id);
	if (!gNN)
		gWantBuild = selIndex(gBuildP);
	hint();
	refresh();
}
static void consoleLog(id self, SEL _c, id sender) {
	const char *home = getenv("HOME");
	char p[1100];
	snprintf(p, sizeof(p), "%s/Library/Logs/5920G-make-installer-usb.log", home ? home : "");
	if (access(p, 0) != 0) {
		if (gBusy)
			NSBeep();
		else
			note("No log file yet (it is written while a stick is made).");
		return;
	}
	((BOOL (*)(id, SEL, id, id))objc_msgSend)(m0(C("NSWorkspace"), "sharedWorkspace"), S("openFile:withApplication:"),
		ns(p), ns("Console"));
}
/* 2.8.1 (an old log: "its installer (/Volumes/OS X Base System) is on disk2 itself, which this would erase"): the disk a
   source path lives on ("disk2" for /Volumes/OS X Base System on disk2s2), "" when it is not on a disk */
static void diskOf(const char *path, char *out, size_t n) {
	char q[1300], cmd[1400], b[200];
	out[0] = 0;
	shq(path, q, sizeof(q));
	snprintf(cmd, sizeof(cmd), "/bin/df -P %s 2>/dev/null | /usr/bin/tail -n 1", q);
	FILE *f = popen(cmd, "r");
	if (!f)
		return;
	if (fgets(b, sizeof(b), f) && !strncmp(b, "/dev/disk", 9)) {
		char *e = b + 5;
		int i = 4;
		while (e[i] >= '0' && e[i] <= '9')
			i++;
		e[i] = 0;
		snprintf(out, n, "%s", e);
	}
	pclose(f);
}
/* async (on request): diskOf (df -P) of Make Stick's installers, off the main thread */
static char gDiskRes[MAXQ * 40];
static void diskThread(id self, SEL _c, id arg) {
	id pool = m0(m0(C("NSAutoreleasePool"), "alloc"), "init");
	char res[MAXQ * 40] = "", sd[32];
	const char *s = utf8(arg);
	for (int i = 0; i < MAXQ && *s; i++) {
		const char *e = strchr(s, '\n');
		char p[1100];
		snprintf(p, sizeof(p), "%.*s", e ? (int)(e - s) : (int)strlen(s), s);
		sd[0] = 0;
		if (p[0] == '/')
			diskOf(p, sd, sizeof(sd));
		size_t k = strlen(res);
		snprintf(res + k, sizeof(res) - k, "%s\n", sd);
		s = e ? e + 1 : s + strlen(s);
	}
	((void (*)(id, SEL, SEL, id, BOOL))objc_msgSend)(self, S("performSelectorOnMainThread:withObject:waitUntilDone:"),
		S("diskDone:"), ns(res), 0);
	m0(pool, "release");
}
static void makePressed(id self, SEL _c, id sender);
static void diskDone(id self, SEL _c, id res) {
	snprintf(gDiskRes, sizeof(gDiskRes), "%s", utf8(res));
	gDiskQ = 0;
	gBusy = 0;
	bar(0, 0);
	say("");
	refresh();
	gDiskAns = 1;
	makePressed(gTarget, 0, 0);                    /* on from where it asked, with the answer */
	gDiskAns = 0;
}
static void diskAns(int i, char *out, size_t n) {
	const char *s = gDiskRes;
	for (; i > 0 && s; i--)
		if ((s = strchr(s, '\n')))
			s++;
	const char *e = s ? strchr(s, '\n') : 0;
	snprintf(out, n, "%.*s", s && e ? (int)(e - s) : 0, s ? s : "");
}
static void stopRun(int ask);
/* UI round 3: the version in the log header comes from the running app's Info.plist (it was typed in and went stale) */
static const char *appVer(void) {
	id v = m1(m0(C("NSBundle"), "mainBundle"), "objectForInfoDictionaryKey:", ns("CFBundleShortVersionString"));
	const char *s = v ? utf8(v) : 0;
	return s && s[0] ? s : "?";
}
static void rs9Go(void) {                      /* as Install Acer EFI's restartNow() */
	id as = m1(m0(C("NSAppleScript"), "alloc"), "initWithSource:",
		ns("tell application \"loginwindow\" to \xC2\xAB" "event aevtrrst\xC2\xBB"));
	id r = ((id (*)(id, SEL, id *))objc_msgSend)(as, S("executeAndReturnError:"), (id *)0);
	m0(as, "release");
	if (!r)
		say("Could not restart from here. Choose Restart\xE2\x80\xA6 from the Apple menu.");
}
#define RS9_GO rs9Go()
#include "../common/restart9.h"
static void makePressed(id self, SEL _c, id sender) {
	if (gRunning) {
		stopRun(1);
		return;
	}
	int r = curR(), s = curSrc(), d = curD();
	if (d < 0)
		return;
	if (!gDiskAns && rs9Stop())                    /* restart9 */
		return;
	int di = disCur(), nQ = distro() ? 0 : gNQ;    /* distro1: one image, the list of installers waits */
	const char *dv = di >= 0 ? gDi[di].verdict : "";
	int dwarn = !strcmp(dv, "warn"), dno = !strcmp(dv, "no");
	if (distro() && (di < 0 || gDisJob || macPlain() || disNeed(di)))
		return;
	if (di >= 0 && (!strcmp(dv, "never") || !strcmp(dv, "derr"))) {
		char m[400], w[700];
		if (dv[0] == 'd')
			snprintf(m, sizeof(m), "This image cannot be used");
		else if (gDi[di].apple)
			snprintf(m, sizeof(m), "This image is not a Hackintosh distro");
		else
			snprintf(m, sizeof(m), "%s cannot make a working stick for the %s", gDi[di].label, disLapName());
		snprintf(w, sizeof(w), "%s\n\nNothing was written.%s", gDi[di].reason, gDi[di].apple ? "" : " Choose another image or laptop.");
		id al = m0(m0(C("NSAlert"), "alloc"), "init");
		m1(al, "setMessageText:", ns(m));
		m1(al, "setInformativeText:", ns(w));
		m1(al, "addButtonWithTitle:", ns("OK"));
		ask7jEsc(al);
		ask7jRun(al, gWin, gTarget);               /* r2: a sheet */
		m0(al, "release");
		return;
	}
	/* 3.0.2: the list, or (empty list) the release and installer chosen above */
	int nq = nQ ? nQ : 1;
	const char *qid[MAXQ], *qname[MAXQ], *qsrcp[MAXQ];
	char qwhat[MAXQ][200];
	if (di >= 0) {                                 /* distro1 */
		qid[0] = ""; qname[0] = gDi[di].label; qsrcp[0] = gDi[di].path;
		snprintf(qwhat[0], sizeof(qwhat[0]), "%s", base(gDi[di].path));
	} else if (nQ)
		for (int i = 0; i < nQ; i++) {
			qid[i] = gQ[i].id; qname[i] = gQ[i].name; qsrcp[i] = gQ[i].src;
			snprintf(qwhat[i], sizeof(qwhat[0]), "%s", gQ[i].src[0] == '/' ? gQ[i].src : gQ[i].what);
		}
	else {
		if (r < 0 || s < 0 || gSrcKind[s] == 3)
			return;
		qid[0] = gR[r].id; qname[0] = gR[r].name; qsrcp[0] = gSrcPath[s];
		snprintf(qwhat[0], sizeof(qwhat[0]), "%s", gSrcKind[s] == 1 ? "downloaded from Apple" : gSrcKind[s] == 2 ?
			"Apple\xE2\x80\x99s recovery image (network install)" : gSrcPath[s]);
	}
	if (gDiskQ)
		return;
	if (!gDiskAns) {                               /* async: the disks of the installers first (diskThread) */
		static char paths[MAXQ * 1100];
		int any = 0, nl = 0;
		paths[0] = 0;
		for (int i = 0; i < nq; i++) {
			size_t k = strlen(paths);
			snprintf(paths + k, sizeof(paths) - k, "%s\n", qsrcp[i][0] == '/' ? qsrcp[i] : "-");
			any |= qsrcp[i][0] == '/';
			nl |= strchr(qsrcp[i], '\n') != 0;
		}
		if (any && !nl) {                          /* (a name with a line break in it: asked here, as before) */
			gDiskQ = 1;
			gBusy = 1;
			say(di >= 0 ? "Checking where the image is\xE2\x80\xA6" : "Checking where the installers are\xE2\x80\xA6");
			refresh();
			bar(0, 1);
			((void (*)(id, SEL, SEL, id, id))objc_msgSend)(C("NSThread"), S("detachNewThreadSelector:toTarget:withObject:"),
				S("diskThread:"), gTarget, ns(paths));
			return;
		}
	}
	for (int i = 0; i < nq; i++)
		if (qsrcp[i][0] == '/') {
			char sd[32];
			if (gDiskAns)
				diskAns(i, sd, sizeof(sd));
			else
				diskOf(qsrcp[i], sd, sizeof(sd));
			if (sd[0] && !strcmp(sd, gD[d].id)) {
				char m[400];
				snprintf(m, sizeof(m), "That %s is on the stick you picked, which would be erased. Copy it to %s first, or pick "
					"another stick.", di >= 0 ? "image" : "installer", thisName(1));   /* distro1 */
				note(m);
				NSBeep();
				return;
			}
		}
	for (int i = 0; i < nQ; i++)                  /* 3.0.6: a list made with the other Laptop choice */
		if (macPlain() ? !strcmp(gQ[i].src, "recovery") : i && !sameStick(gQ[0].id, gQ[i].id)) {
			char m[400];
			if (macPlain())
				snprintf(m, sizeof(m), "%s is on the list with Apple\xE2\x80\x99s recovery image, which a Mac cannot use. Remove it, then add it with another installer.", gQ[i].name);
			else
				snprintf(m, sizeof(m), "%s and %s cannot share a stick for a laptop. Remove %s from the list, or make a second "
					"stick.", gQ[i].name, gQ[0].name, gQ[i].name);   /* r1: no driver name */
			note(m);
			NSBeep();
			return;
		}
	if (nQ && gD[d].fit >= 0 && nQ > gD[d].fit) {
		NSBeep();
		return;
	}
	char names[400] = "", msg[1100], inf[6000], list[5000] = "";
	char dt[340];                                  /* r1: the stick as its pop-up names it. revc10b: and always its disk, two sticks can be alike */
	if (gD[d].title[0]) snprintf(dt, sizeof(dt), "\xE2\x80\x9C%s\xE2\x80\x9D (%s)", gD[d].title, gD[d].id);
	else snprintf(dt, sizeof(dt), "\xE2\x80\x9C%s\xE2\x80\x9D", gD[d].id);
	for (int i = 0; i < nq; i++) {
		size_t k = strlen(names), z = strlen(list);
		snprintf(names + k, sizeof(names) - k, "%s%s", i ? " + " : "", qname[i]);
		snprintf(list + z, sizeof(list) - z, "%s%s: %s", i ? "\n" : "", qname[i], gAdv ? qwhat[i] : base(qwhat[i]));   /* r1: Basic: no folders (the log has them) */
	}
	if (nq > 1)
		snprintf(msg, sizeof(msg), "Erase %s and put %d installers on it?", dt, nq);
	else
		snprintf(msg, sizeof(msg), "Erase %s and make %s %s installer stick?", dt, !strncmp(names, "OS X", 4) ? "an" : "a", names);
	snprintf(inf, sizeof(inf), "%s%s%s\n\nEverything on it will be erased. This can take an hour%s: leave the stick in, and keep %s "
		"plugged in and awake.", gAdv ? gD[d].desc : "", gAdv ? "\n\n" : "", list, nq > 1 ? " for each" : "", thisName(1));
	if (lpCarryApplies() && !gLpNoCarry) {         /* lp7l: contract 8.2 space line */
		size_t k = strlen(inf);
		int kdk = lpKdkApplies() && !gLpNoKdk;         /* r1: plain words; the menu is named where it is shown */
		snprintf(inf + k, sizeof(inf) - k, "\n\nIt also carries the files that keep older parts of the laptop working on macOS 11 "
			"and later: about %s more%s.%s", kdk ? "1.5 GB" : "0.5 GB",
			kdk && gAdv ? " (with the Kernel Debug Kit, when one is found here)" : "",
			gAdv ? " Options \xE2\x80\xBA Carry Root-Patch Files switches that off." : "");
	}
	if (!gAdv && advChanged()) {                   /* r1: hidden is not switched off: say what Basic does not show */
		size_t k = strlen(inf);
		snprintf(inf + k, sizeof(inf) - k, "\n\nChoices changed in Advanced still apply to this stick.");
	}
	if (di >= 0) {                                 /* distro1: the same question, with what the laptop check found */
		if (dno)
			snprintf(msg, sizeof(msg), "%s will not run properly on the %s. Erase %s and make the stick anyway?", names, disLapName(), dt);
		else
			snprintf(msg, sizeof(msg), "Erase %s and make a stick from %s?", dt, names);
		snprintf(inf, sizeof(inf), "%s%s%s%s%s%s\n\nEverything on it will be erased. The stick starts with the distro\xE2\x80\x99s own "
			"boot loader, without OpenCore. This can take an hour: leave the stick in, and keep %s plugged in and awake.", dwarn ? "This distro has gaps on the laptop:\n" : "",
			dwarn || dno ? gDi[di].all : "", dwarn || dno ? "\n\n" : "", gAdv ? gD[d].desc : "", gAdv ? "\n\n" : "", list, thisName(1));
	}
	id al = m0(m0(C("NSAlert"), "alloc"), "init");
	mLong(al, "setAlertStyle:", 2);                /* critical */
	m1(al, "setMessageText:", ns(sdWords(gD[d].id, msg)));
	m1(al, "setInformativeText:", ns(sdWords(gD[d].id, inf)));
	m1(al, "addButtonWithTitle:", ns("Cancel"));
	uiThDestructive(m1(al, "addButtonWithTitle:", ns(dno ? "Make It Anyway" : "Erase and Make")));   /* acer-tahoe2: 11+ */
	int go = gAskRerun && !strcmp(gD[d].id, gRunDisk) && !strcmp(gD[d].desc, gRunDesc);   /* ui7j: Yes to the maker's question was the go-ahead; revc10b: for that disk only */
	long a = go ? 1001 : ask7jRun(al, gWin, gTarget);   /* r2: a sheet */
	m0(al, "release");
	gAskRerun = 0;
	if (a != 1001) {
		note("Cancelled: nothing was written.");
		gAskEnv[0] = 0;
		return;
	}
	const char *home = getenv("HOME");
	char q1[300], q2[300], qs[1300], qh[700], qc[800], ql[800], qd[40], qdd[500], cache[900], logf[900];
	static char rels[200], srcs[MAXQ * 1030], qr[260], qsrc[MAXQ * 1100], qwhich[MAXQ * 1100 + 400], qsafe[12000], cmd[26000];
	rels[0] = srcs[0] = 0;
	for (int i = 0; i < nq; i++) {
		size_t k = strlen(rels), z = strlen(srcs);
		snprintf(rels + k, sizeof(rels) - k, "%s%s", i ? "," : "", qid[i]);
		snprintf(srcs + z, sizeof(srcs) - z, "%s%s", i ? "|" : "", qsrcp[i]);
	}
	gSeq++;
	snprintf(gProg, sizeof(gProg), "%s/%d.progress", runDir(), gSeq);
	snprintf(gOut, sizeof(gOut), "%s/%d.out", runDir(), gSeq);
	snprintf(cache, sizeof(cache), "%s/%s/5920G-macOS-installers", home ? home : "/tmp",
		ui_ctlDarwin() < 9 ? "Documents" : "Downloads");   /* 10.4 has no Downloads folder */
	snprintf(logf, sizeof(logf), "%s/Library/Logs/5920G-make-installer-usb.log", home ? home : "/tmp");
	shq(gProg, q1, sizeof(q1));
	shq(gOut, q2, sizeof(q2));
	shq(gScript, qs, sizeof(qs));
	shq(home ? home : "/tmp", qh, sizeof(qh));
	shq(cache, qc, sizeof(qc));
	shq(logf, ql, sizeof(ql));
	shq(rels, qr, sizeof(qr));
	shq(srcs, qsrc, sizeof(qsrc));
	if (di >= 0)                                   /* distro1 */
		snprintf(qwhich, sizeof(qwhich), "EFI5920G_DISTRO_IMG=%s", qsrc);
	else
		snprintf(qwhich, sizeof(qwhich), "EFI5920G_BATCH_REL=%s EFI5920G_BATCH_SRC=%s", qr, qsrc);
	shq(gD[d].id, qd, sizeof(qd));
	shq(gD[d].desc, qdd, sizeof(qdd));
	/* 3.0.3 (A-USB-1, 1529x): after a good run, the stick's EFI partition (s1, partition type EFI, MS-DOS FAT) gets
	   .metadata_never_index and .fseventsd/no_log and loses .Spotlight-V100, so a Mac it is plugged into does not index or
	   journal it. Mounted for this (and unmounted again) only when the script left it unmounted; anything else: skipped. */
	char espq[1400] = "";
	{
		const char *id = gD[d].id;
		int okid = di < 0 && !strncmp(id, "disk", 4) && id[4];   /* distro1: a distro's own EFI partition stays as it is */
		for (const char *p = id + 4; okid && *p; p++)
			if (*p < '0' || *p > '9') okid = 0;
		if (okid)
			snprintf(espq, sizeof(espq), "if [ $rc = 0 ]; then p=/dev/%ss1; i=$(/usr/sbin/diskutil info $p 2>/dev/null); "
				"m=; t=; if echo \"$i\" | grep -q 'Partition Type: *EFI' && echo \"$i\" | grep -q 'MS-DOS'; then "
				"m=$(echo \"$i\" | sed -n 's/^ *Mount Point: *//p'); "
				"if [ -z \"$m\" ] || [ ! -d \"$m\" ] || [ \"$m\" = / ]; then m=; "
				"if ! /sbin/mount | grep -q \"^$p on \"; then t=$(mktemp -d /tmp/acer-esp.XXXXXX) && "
				"/sbin/mount -t msdos $p \"$t\" && m=$t; fi; fi; "
				"if [ -n \"$m\" ]; then touch \"$m/.metadata_never_index\"; mkdir -p \"$m/.fseventsd\" && "
				"touch \"$m/.fseventsd/no_log\"; rm -rf \"$m/.Spotlight-V100\"; "
				"echo \"EFI partition $p: Spotlight and fseventsd turned off there\"; fi; "
				"if [ -n \"$t\" ]; then [ \"$m\" = \"$t\" ] && { /sbin/umount \"$t\" || "
				"/usr/sbin/diskutil unmount force $p; } >/dev/null 2>&1; rmdir \"$t\" 2>/dev/null; fi; fi; fi;", id);
	}
	/* the downloads and the log go back to the user afterwards (this run is root) */
	static char ch[7000], qch[14200];              /* 2.8.1: the window's choices, first line of the output and saved log */
	int mac = macPlain();                          /* 3.0.6: reads no laptop, Startup or BIOS choice */
	int lp = mac ? -1 : curLap(), rel = !mac && gHaveRel && selIndex(gBuildP) == 1;
	char qlap[60], forenv[760], inst[5000] = "";   /* devslots7e: + the devices */
	shq(lp >= 0 ? gLp[lp].id : "a5920g", qlap, sizeof(qlap));
	int dump = !mac && di < 0 && uiToggleOn(gDumpT);   /* dump1: with either Startup choice */
	int sm = sideMode(lp), si = mac ? 0 : selIndex(gSideP);
	snprintf(forenv, sizeof(forenv), "EFI5920G_LAPTOP=%s EFI5920G_BUILD=%s%s%s", qlap, rel ? "release" : "debug",
		dump ? " EFI5920G_AUTODUMP=1" : "",
		sm == 1 && si == 1 ? " EFI5920G_BIOS=mod" : sm == 1 && si == 2 ? " EFI5920G_BIOS=stock" :
		sm == 2 && si == 1 ? " EFI5920G_PRESET_VARIANT=input-kbd-only" : sm == 2 && si == 2 ? " EFI5920G_PRESET_VARIANT=input-kbd-first" : "");
	if (gAskEnv[0]) {                              /* ui7j: Yes to the maker's question, for this run */
		size_t fk = strlen(forenv);
		snprintf(forenv + fk, sizeof(forenv) - fk, " %s", gAskEnv);
	}
	snprintf(gAskUsed, sizeof(gAskUsed), "%s", gAskEnv);
	gAskEnv[0] = 0;
	if (mac)
		snprintf(forenv, sizeof(forenv), "EFI5920G_NO_OPENCORE=1%s%s", gAskUsed[0] ? " " : "", gAskUsed);
	else if (di >= 0)                              /* distro1: what the question above allowed, nothing of OpenCore's */
		snprintf(forenv, sizeof(forenv), "EFI5920G_LAPTOP=%s%s%s%s", qlap, dwarn ? " EFI5920G_DISTRO_ACCEPT=1" :
			dno ? " EFI5920G_DISTRO_FORCE=1" : "", gAskUsed[0] ? " " : "", gAskUsed);
	else {                                         /* devslots7e: in its environment, unchanged to install-efi */
		size_t fk = strlen(forenv);
		snprintf(forenv + fk, sizeof(forenv) - fk, "%s", devEnv());
		if (ucPath()[0]) {                         /* cfall7h: field 1 of the list, unchanged */
			char qc[300];
			shq(ucPath(), qc, sizeof(qc));
			fk = strlen(forenv);
			snprintf(forenv + fk, sizeof(forenv) - fk, " EFI5920G_PRESET_CONFIG=%s", qc);
		}
	}
	if (di < 0) {                                  /* ui7j: debug or release copies of the apps on the stick */
		size_t fk = strlen(forenv);
		snprintf(forenv + fk, sizeof(forenv) - fk, " EFI5920G_APP_FLAVOUR=%s%s%s", rel || mac ? "release" : "debug",
			ACER_VERBOSE_ENV, gVerify ? " EFI5920G_VERIFY=1" : "");   /* stick18 */
	}
	if (!mac && lpCarryApplies() && !gLpNoCarry) { /* lp7l: contract 8.2 */
		size_t fk = strlen(forenv);
		snprintf(forenv + fk, sizeof(forenv) - fk, " EFI5920G_CARRY_LP=1 EFI5920G_CARRY_KDK=%d", lpKdkApplies() && !gLpNoKdk);
	}
	for (int i = 0; i < nq; i++) {
		size_t k = strlen(inst);
		snprintf(inst + k, sizeof(inst) - k, "%s%s", i ? "; " : "", !strcmp(qsrcp[i], "download") ? "Apple download" :
			!strcmp(qsrcp[i], "recovery") ? "Apple recovery image" : qsrcp[i]);
	}
	snprintf(ch, sizeof(ch), "USB Installer Maker %s - %s | installer: %s | stick: %s (%s) | laptop: %s | startup: %s", appVer(), names,
		inst, gD[d].id, gD[d].desc,
		mac ? "Mac (no OpenCore)" : lp >= 0 ? gLp[lp].name : "Acer Aspire 5920G",
		mac ? "none" : di >= 0 ? "the boot loader of the distro" : rel ? dump ? "Everyday (Release) + hardware dump at every start" : "Everyday (Release)" :
		dump ? "Troubleshooting (Debug) + hardware dump at every start" : "Troubleshooting (Debug)");
	if (!mac && di < 0) {                          /* devslots7e */
		size_t ck = strlen(ch);
		devLog(ch + ck, sizeof(ch) - ck);
		ck = strlen(ch);
		if (ucPath()[0])                           /* cfall7h */
			snprintf(ch + ck, sizeof(ch) - ck, " | installer setup: %s (%s)", ucName(), ucPath());
		ck = strlen(ch);
		if (lpCarryApplies() && !gLpNoCarry)       /* lp7l */
			snprintf(ch + ck, sizeof(ch) - ck, " | root-patch files: carried%s", lpKdkApplies() && !gLpNoKdk ? " + Kernel Debug Kit" : "");
	}
	shq(ch, qch, sizeof(qch));
	int sn = 0;                                    /* distro1: root also runs the engine, and it runs install-efi.command */
	qsafe[0] = 0;
	if (di >= 0) {
		char p[1200], a[4900], b[4900];
		snprintf(p, sizeof(p), "%s/distro-usb.sh", gDir);
		shq(p, a, sizeof(a));
		snprintf(p, sizeof(p), "%s/install-efi.command", gDir);
		shq(p, b, sizeof(b));
		sn = snprintf(qsafe, sizeof(qsafe), SAFE_SCRIPT("%s", "distro-usb.sh"), a);
		if (access(p, 0) == 0 && sn > 0 && (size_t)sn < sizeof(qsafe))
			sn += snprintf(qsafe + sn, sizeof(qsafe) - sn, SAFE_SCRIPT("%s", "install-efi.command"), b);
	}
	int cn = snprintf(cmd, sizeof(cmd), "rm -f %s %s; ( echo %s; echo; %s" SAFE_SCRIPT("%s", "make-installer-usb.command")
		"%s SUDO_UID=%u SUDO_GID=%u EFI5920G_CACHE=%s EFI5920G_USBLOG=%s "
		"EFI5920G_PLAIN=1 EFI5920G_BATCH=1 %s EFI5920G_BATCH_DISK=%s "
		"EFI5920G_BATCH_CONFIRM=%s EFI5920G_BATCH_DISKDESC=%s EFI5920G_PROGRESS=%s %s /bin/bash %s; rc=$?; %s chown -R %u:%u %s %s 2>/dev/null; "
		"mkdir -p /Library/Logs/Acer5920G && cp %s \"/Library/Logs/Acer5920G/usb-installer-maker-$(date +%%Y%%m%%d-%%H%%M%%S).txt\"; "
		"ls -t /Library/Logs/Acer5920G/usb-installer-maker-* 2>/dev/null | tail -n +6 | while read f; do rm -f \"$f\"; done; "
		"echo \"EXIT $rc\" >> %s ) > %s 2>&1 < /dev/null &", q1, q2, qch, qsafe, qs, rootEnv(home ? home : "/tmp"), getuid(), getgid(), qc, ql, qwhich, qd, qd, qdd, q1, forenv, qs, espq,
		getuid(), getgid(), qc, ql, q2, q1, q2);
	if (cn < 0 || (size_t)cn >= sizeof(cmd) || sn < 0 || (size_t)sn >= sizeof(qsafe)) {    /* 3.0.3: never run a command cut short (as root) */
		say("Not started: the choices are too long. Pick fewer installers or a shorter folder name.");
		return;
	}
	gProgOff = gOutOff = 0;
	gExit = -999;
	gRun[0] = 0;
	gPct = 0;
	snprintf(gRunRel, sizeof(gRunRel), "%s", names);
	snprintf(gRunDisk, sizeof(gRunDisk), "%s", gD[d].id);
	snprintf(gRunDesc, sizeof(gRunDesc), "%s", gD[d].desc);
	gBusy = 1;
	refresh();
	textSet("");
	bar(0, 1);
	say("Starting (enter your password when asked)\xE2\x80\xA6");
	int rr = runRootDir(cmd);                      /* no private folder for its output: it is not started */
	if (rr != 0) {
		gBusy = 0;
		bar(0, 0);
		say(rr == -128 ? "Not started: no password was given." : rootWhy());
		refresh();
		return;
	}
	gRunning = 1;
	gSlept = 0;
	refresh();
}
static void askEnded(id self, SEL _c, id alert, long code, void *ctx) {   /* ui7j: the @@ASK sheet's answer */
	if (ask7jRunEnd(code, ctx))                    /* r2: a question ask7jRun() waits for */
		return;
	ask7jClose(alert);
	if (code != 1001) {
		char m[420];
		gAskEnv[0] = 0;
		snprintf(m, sizeof(m), "The stick was not finished: you cancelled at \xE2\x80\x9C%s\xE2\x80\x9D.", gAskQ);
		say(sdWords(gRunDisk, m));
		return;
	}
	gAskRerun = 1;                                 /* the erase question was answered for this stick already */
	makePressed(self, 0, 0);
	gAskRerun = 0;
}
static BOOL yes(id self, SEL _c) { return 1; }
static BOOL termAfterClose(id self, SEL _c, id app) { return 1; }

/* 2.8.3 (21 Nov 04:24 screenshots): the script runs as root in the background, so closing the window used to leave it
   writing while the next Make Stick wrote the same stick. Now: Stop while it runs, a question when the window is closed
   or the app quit, and a run still going is taken over (shown) when the app is opened again. */
static void stopRun(int ask) {
	if (!gRunning || gStopping)
		return;
	if (ask) {
		id al = m0(m0(C("NSAlert"), "alloc"), "init");
		char t1[40] = "Stop writing the stick?", t2[130] = "The stick cannot be used until it is made again. The downloads are kept.";
		if (strstr(gRun, STICK_MADE)) {            /* stick18 */
			snprintf(t1, sizeof(t1), "Stop the extra copy?");
			snprintf(t2, sizeof(t2), "The stick is ready. Only the copy of this package on Extra Data is left out.");
		}
		m1(al, "setMessageText:", ns(sdWords(gRunDisk, t1)));
		m1(al, "setInformativeText:", ns(sdWords(gRunDisk, t2)));
		m1(al, "addButtonWithTitle:", ns(strstr(gRun, STICK_MADE) ? "Keep Copying" : "Keep Writing"));
		m1(al, "addButtonWithTitle:", ns("Stop"));
		ask7jEsc(al);
		long a = ask7jRun(al, gWin, gTarget);      /* r2: a sheet */
		m0(al, "release");
		if (a != 1001)
			return;
	}
	const char *home = getenv("HOME");
	char qs[1300], ql[800], logf[900], cmd[9000];
	snprintf(logf, sizeof(logf), "%s/Library/Logs/5920G-make-installer-usb.log", home ? home : "/tmp");
	shq(gScript, qs, sizeof(qs));
	shq(logf, ql, sizeof(ql));
	int cn = snprintf(cmd, sizeof(cmd), SAFE_SCRIPT("%s", "make-installer-usb.command") "%s EFI5920G_STOP=1 EFI5920G_USBLOG=%s "
		"/bin/bash %s < /dev/null 2>&1 | /usr/bin/tail -n 5", qs, rootEnv(home ? home : "/tmp"), ql, qs);
	if (cn < 0 || (size_t)cn >= sizeof(cmd))      /* review 5: never run a command cut short (as root) */
		return;
	say("Stopping (enter your password when asked)\xE2\x80\xA6");
	gStopping = 1;
	refresh();
	m0(gWin, "displayIfNeeded");
	if (runRoot(cmd) != 0) {
		gStopping = 0;
		say("Not stopped: could not run as administrator. The stick is still being written.");
		refresh();
		return;
	}
	refresh();                                     /* async root: Stop stays off until the password dialog is answered */
}
static int quitQuestion(void) {             /* 1: go ahead (closing / quitting), 0: stay */
	if (!gRunning || gQuitOK || (gRootWait && !gStopping))
		return 1;
	id al = m0(m0(C("NSAlert"), "alloc"), "init");
	char t1[40] = "The stick is still being written", t2[200] = "Quitting does not stop it: it goes on in the background, and USB "
		"Installer Maker shows it again when you open it. Do not pull the stick out or start another stick meanwhile.";
	m1(al, "setMessageText:", ns(sdWords(gRunDisk, t1)));
	m1(al, "setInformativeText:", ns(sdWords(gRunDisk, t2)));
	m1(al, "addButtonWithTitle:", ns("Don\xE2\x80\x99t Quit"));
	m1(al, "addButtonWithTitle:", ns("Stop and Quit"));
	m1(al, "addButtonWithTitle:", ns("Quit and Keep Writing"));
	ask7jEsc(al);
	long a = mGetLong(al, "runModal");
	m0(al, "release");
	if (a == 1000)
		return 0;
	if (a == 1001) {
		stopRun(0);
		gQuitStop = gStopping;
		return 0;
	}
	gQuitOK = 1;
	return 1;
}
static BOOL winShouldClose(id self, SEL _c, id w) { return w == gLogWin ? 1 : quitQuestion(); }   /* 3.0: the log just closes */
static unsigned long appShouldTerminate(id self, SEL _c, id app) { return quitQuestion() ? 1 : 0; }

extern FILE *fopen(const char *path, const char *mode);
extern int fclose(FILE *f);
/* async (on request): the machine kind and a run still going, found off the main thread */
static int takeOverProbe(char *prog);
static int takeOverShow(const char *prog);
static void kindThread(id self, SEL _c, id arg) {
	id pool = m0(m0(C("NSAutoreleasePool"), "alloc"), "init");
	char prog[300] = "", b[400];
	int k = machineKind(gDir);
	if (arg && !takeOverProbe(prog))
		prog[0] = 0;
	snprintf(b, sizeof(b), "%d %s", k, prog);
	((void (*)(id, SEL, SEL, id, BOOL))objc_msgSend)(self, S("performSelectorOnMainThread:withObject:waitUntilDone:"),
		S("kindDone:"), ns(b), 0);
	m0(pool, "release");
}
static void kindDone(id self, SEL _c, id res) {
	const char *s = utf8(res), *p = strchr(s, ' ');
	gNm = atoi(s);
	if (!gProbe)
		return;
	gProbe = 0;
	gBusy = 0;
	bar(0, 0);
	if (!(p && p[1] && takeOverShow(p + 1)))
		rescanPressed(gTarget, 0, 0);
}
/* a run an earlier window started and that is still going: found by takeOverProbe (in kindThread, no UI; prog: 300
   bytes), shown by takeOverShow (main thread) */
static int takeOverProbe(char *prog) {
	char cmd[300], b[1200];
	prog[0] = 0;
	snprintf(cmd, sizeof(cmd), "/bin/ls -t /tmp/acer-root-%u-usb-*/*.progress 2>/dev/null | while read f; do "
		"[ -O \"${f%%/*}\" ] && { echo \"$f\"; break; }; done", getuid());
	FILE *f = popen(cmd, "r");
	if (!f)
		return 0;
	if (fgets(prog, 300, f))
		chomp(prog);
	pclose(f);
	if (!prog[0])
		return 0;
	f = fopen(prog, "r");
	if (!f)
		return 0;
	int done = 0;
	while (fgets(b, sizeof(b), f))
		if (!strncmp(b, "EXIT ", 5))
			done = 1;
	fclose(f);
	if (done)
		return 0;
	int alive = 0;
	f = popen("/bin/ps -axww -o user=,command= 2>/dev/null", "r");
	if (f) {
		while (fgets(b, sizeof(b), f))
			if (!strncmp(b, "root", 4) && strstr(b, "bash") && strstr(b, "make-installer-usb.command") && !strstr(b, "sh -c"))
				alive = 1;
		pclose(f);
	}
	return alive;
}
static int takeOverShow(const char *prog) {
	char b[1200];
	FILE *f;
	snprintf(gProg, sizeof(gProg), "%s", prog);
	snprintf(gOut, sizeof(gOut), "%.*s.out", (int)(strlen(prog) - 9), prog);
	gRunRel[0] = gRunDisk[0] = 0;
	f = fopen(gOut, "r");
	if (f) {                                  /* "USB Installer Maker 3.0.x - <release> | installer: ... | stick: diskN (...)" */
		if (fgets(b, sizeof(b), f)) {
			char *a = strstr(b, " - "), *e = a ? strstr(a, " | ") : 0, *k = strstr(b, "| stick: ");
			if (a && e)
				snprintf(gRunRel, sizeof(gRunRel), "%.*s", (int)(e - a - 3), a + 3);
			if (k) {
				k += 9;
				int i = 0;
				while (k[i] && k[i] != ' ' && i < 15) i++;
				snprintf(gRunDisk, sizeof(gRunDisk), "%.*s", i, k);
			}
		}
		fclose(f);
	}
	if (!gRunRel[0]) snprintf(gRunRel, sizeof(gRunRel), "installer");
	if (!gRunDisk[0]) snprintf(gRunDisk, sizeof(gRunDisk), "the stick");
	gProgOff = gOutOff = 0;
	gExit = -999;
	gRun[0] = 0;
	gPct = 0;
	gBusy = 1;
	gRunning = 1;
	gSlept = 0;
	textSet("");
	bar(0, 0);
	char m[300];
	snprintf(m, sizeof(m), "Still writing the %s stick that an earlier window started\xE2\x80\xA6", gRunRel);   /* r1: no disk number */
	say(sdWords(gRunDisk, m));
	refresh();
	return 1;
}

static id menuItem(id menu, const char *title, const char *action, const char *key) {
	id it = m0(C("NSMenuItem"), "alloc");
	it = ((id (*)(id, SEL, id, SEL, id))objc_msgSend)(it, S("initWithTitle:action:keyEquivalent:"), ns(title), S(action), ns(key));
	m1(menu, "addItem:", it);
	m0(it, "release");
	return it;
}
/* r1: the Basic / Advanced view (gAdv, at the top of the file). A menu item that is Advanced's is hidden on 10.5 and
   later; 10.4 cannot hide one: there it is dimmed (a menu dims an item that has no action; Options' own: lpMenuSync) */
static void advMenuItem(id it, const char *action, int show) {
	if (!it)
		return;
	if (((BOOL (*)(id, SEL, SEL))objc_msgSend)(it, S("respondsToSelector:"), S("setHidden:")))   /* sel-os: 10.5 */
		mBool(it, "setHidden:", !show);            /* sel-ok: guarded above; NSMenuItem setHidden: 10.5 */
	else if (action)
		((void (*)(id, SEL, SEL))objc_msgSend)(it, S("setAction:"), show ? S(action) : (SEL)0);
}
static void menuTip(id it, const char *t) {        /* r1: a menu item's tooltip (10.5+, as the pop-ups' items) */
	if (it && ((BOOL (*)(id, SEL, SEL))objc_msgSend)(it, S("respondsToSelector:"), S("setToolTip:")))
		m1(it, "setToolTip:", ns(t));
}
static void advShow(void) {                        /* the button, the menu items and the header's line follow gAdv */
	if (gAdvB) {
		m1(gAdvB, "setTitle:", ns(gAdv ? "Basic" : "Advanced"));
		m1(gAdvB, "setToolTip:", ns(gAdv ? "Hides the expert choices. What they are set to still applies." :
			"Shows the expert choices: devices, startup mode, BIOS and troubleshooting."));
	}
	if (gInfo)
		mBool(gInfo, "setHidden:", !gAdv);
	if (gAdvItem)
		mLong(gAdvItem, "setState:", gAdv);
	advMenuItem(gOptItem, 0, gAdv);
	advMenuItem(gConItem, "consoleLog:", gAdv);
	lpMenuSync();
}
static void advPressed(id self, SEL _c, id sender) {   /* the header's button and Window > Show Advanced Options */
	if (m0(m0(C("NSApplication"), "sharedApplication"), "modalWindow")) {
		NSBeep();                                  /* a question hangs from the window that would change its height */
		return;
	}
	gAdv = !gAdv;
	advPref(1, gAdv);                              /* written on each change */
	advShow();
	disItemSync();                                 /* System's distro item */
	if (gListed)
		fillDisks();                               /* the disk numbers in the items' tooltips; the stick stays chosen */
	refresh();                                     /* the rows close up or open; no choice is touched */
}
static void mainMenu(id app) {
	id bar0 = m1(m0(C("NSMenu"), "alloc"), "initWithTitle:", ns(""));
	id appItem = menuItem(bar0, "", "noop:", "");
	id am = m1(m0(C("NSMenu"), "alloc"), "initWithTitle:", ns("USB Installer Maker"));
	menuItem(am, "About USB Installer Maker", "orderFrontStandardAboutPanel:", "");
	m1(am, "addItem:", m0(C("NSMenuItem"), "separatorItem"));
	menuItem(am, "Hide USB Installer Maker", "hide:", "h");
	((void (*)(id, SEL, unsigned long))objc_msgSend)(menuItem(am, "Hide Others", "hideOtherApplications:", "h"),
		S("setKeyEquivalentModifierMask:"), (1UL << 19) | (1UL << 20));   /* Option-Command-H */
	menuItem(am, "Show All", "unhideAllApplications:", "");
	m1(am, "addItem:", m0(C("NSMenuItem"), "separatorItem"));
	menuItem(am, "Quit USB Installer Maker", "terminate:", "q");
	m1(appItem, "setSubmenu:", am);
	m0(am, "release");
	id editItem = menuItem(bar0, "Edit", "noop:", "");
	id em = m1(m0(C("NSMenu"), "alloc"), "initWithTitle:", ns("Edit"));
	menuItem(em, "Copy", "copy:", "c");
	menuItem(em, "Select All", "selectAll:", "a");
	m1(editItem, "setSubmenu:", em);
	m0(em, "release");
	{                                              /* lp7l: Options > the root-patch files (contract 8.2) */
		id optItem = menuItem(bar0, "Options", "noop:", "");
		id om = m1(m0(C("NSMenu"), "alloc"), "initWithTitle:", ns("Options"));
		mBool(om, "setAutoenablesItems:", 0);
		gLpCarryItem = menuItem(om, "Carry Root-Patch Files", "lpCarryPicked:", "");
		m1(gLpCarryItem, "setTarget:", gTarget);
		menuTip(gLpCarryItem, "Puts the root-patch files on the stick (about 0.5 GB), for macOS 11 and later.");
		gLpKdkItem = menuItem(om, "Carry the Kernel Debug Kit", "lpCarryPicked:", "");
		m1(gLpKdkItem, "setTarget:", gTarget);
		menuTip(gLpKdkItem, "Also carries the Kernel Debug Kit if one is found here: about 1 GB, for macOS 13 and later.");
		gVerItem = menuItem(om, "Check the Stick After Writing", "lpCarryPicked:", "");   /* stick18 */
		m1(gVerItem, "setTarget:", gTarget);
		menuTip(gVerItem, "Reads every installer back after it is written. Takes 3 to 4 more minutes for each one.");
		m1(optItem, "setSubmenu:", om);
		m0(om, "release");
		lpMenuSync();
		gOptItem = optItem;                        /* r1: Advanced's (advShow) */
	}
	id winItem = menuItem(bar0, "Window", "noop:", "");   /* 3.0: Show Log, as Install Acer EFI */
	id wm = m1(m0(C("NSMenu"), "alloc"), "initWithTitle:", ns("Window"));
	menuItem(wm, "Close", "performClose:", "w");
	menuItem(wm, "Minimize", "performMiniaturize:", "m");
	m1(wm, "addItem:", m0(C("NSMenuItem"), "separatorItem"));
	gLogItem = menuItem(wm, "Show Log", "toggleLog:", "l");
	m1(wm, "addItem:", m0(C("NSMenuItem"), "separatorItem"));   /* ui7i */
	id av = menuItem(wm, "Show Unavailable Options", "availPicked:", "");
	mLong(av, "setState:", uiAvailShowAll());
	menuTip(av, "Also shows the choices that cannot be used right now, dimmed.");
	gAdvItem = menuItem(wm, "Show Advanced Options", "advPressed:", "");   /* r1: the header button's choice, ticked */
	m1(gAdvItem, "setTarget:", gTarget);
	menuTip(gAdvItem, "Shows the expert choices in the window. Not needed for a normal stick.");
	m1(gLogItem, "setTarget:", gTarget);
	gConItem = menuItem(wm, "Open Log File in Console", "consoleLog:", "");   /* r1: Advanced's (advShow) */
	m1(gConItem, "setTarget:", gTarget);
	m1(wm, "addItem:", m0(C("NSMenuItem"), "separatorItem"));
	menuItem(wm, "Bring All to Front", "arrangeInFront:", "");
	m1(winItem, "setSubmenu:", wm);
	m1(app, "setWindowsMenu:", wm);
	m0(wm, "release");
	advShow();
	m1(app, "setMainMenu:", bar0);
#ifdef __i386__
	/* 27 Nov: without a nib, 10.4 / 10.5 take the application menu only from setAppleMenu: (still there, unlisted, later) */
	{
		id first = ((id (*)(id, SEL, long))objc_msgSend)(bar0, S("itemAtIndex:"), 0L);
		if (first && ((BOOL (*)(id, SEL, SEL))objc_msgSend)(app, S("respondsToSelector:"), S("setAppleMenu:")))
			m1(app, "setAppleMenu:", m0(first, "submenu"));
	}
#endif
	m0(bar0, "release");
}

/* 10.12+: App Translocation (see Install Acer EFI) */
static void untranslocate(const char *bp, char *out, size_t n) {
	snprintf(out, n, "%s", bp);
	if (!strstr(bp, "/AppTranslocation/"))
		return;
	void *sec = dlopen("/System/Library/Frameworks/Security.framework/Security", 1);
	CFTypeRef (*orig)(CFTypeRef, void *) = sec ? (CFTypeRef (*)(CFTypeRef, void *))dlsym(sec, "SecTranslocateCreateOriginalPathForURL") : 0;
	CFTypeRef (*mk)(void *, const unsigned char *, long, unsigned char) =
		(CFTypeRef (*)(void *, const unsigned char *, long, unsigned char))dlsym((void *)-2, "CFURLCreateFromFileSystemRepresentation");
	unsigned char (*get)(CFTypeRef, unsigned char, unsigned char *, long) =
		(unsigned char (*)(CFTypeRef, unsigned char, unsigned char *, long))dlsym((void *)-2, "CFURLGetFileSystemRepresentation");
	if (!orig || !mk || !get)
		return;
	CFTypeRef u = mk(0, (const unsigned char *)bp, (long)strlen(bp), 1);
	CFTypeRef o = u ? orig(u, 0) : 0;
	char b[1024];
	if (o && get(o, 1, (unsigned char *)b, sizeof(b)))
		snprintf(out, n, "%s", b);
	if (o) CFRelease(o);
	if (u) CFRelease(u);
}
/* realdir1: opened through a link (the shortcuts at the top of the disk image): p becomes where the app really is */
static void realDir(char *p, size_t n) {
	int (*op)(const char *, int, ...) = (int (*)(const char *, int, ...))dlsym((void *)-2, "open");   /* sym-ok: POSIX, 10.0 */
	int (*fc)(int, int, ...) = (int (*)(int, int, ...))dlsym((void *)-2, "fcntl");   /* sym-ok: POSIX, 10.0 */
	int (*cl)(int) = (int (*)(int))dlsym((void *)-2, "close");   /* sym-ok: POSIX, 10.0 */
	char b[1024] = "";
	int fd = op && fc && cl ? op(p, 0) : -1;
	if (fd < 0)
		return;
	if (fc(fd, 50 /* F_GETPATH */, b) == 0 && b[0] == '/')
		snprintf(p, n, "%s", b);
	cl(fd);
}

/* 2.8.4 (on request): from 10.15 macOS asks before an app reads
   Desktop, Documents, Downloads, removable or network volumes, and a refusal reads as "not there". Opening a file
   of the folder here (as the user) is what brings up the question, attributed to this app, before the root script
   needs the same folder; EPERM = refused (System Settings > Privacy & Security > Files and Folders). */
extern int *__error(void);
static char gBlocked[1100];
static int blockedByPrivacy(const char *file, const char *dir) {
	FILE *f = fopen(file, "r");
	if (f) {
		fclose(f);
		return 0;
	}
	if (*__error() == 1) {                         /* EPERM: the privacy check said no (ENOENT: simply not there) */
		snprintf(gBlocked, sizeof(gBlocked), "%s", dir);
		return 1;
	}
	return 0;
}
/* 2.9.2 (owner: the apps also run from /Applications): where the EFI folder was the last time one of the two apps
   found it (shared preference org.acer5920g.installer > SourcePath), and a copy inside the app (Resources/EFI-Installer) */
static void srcPref(char *out, size_t n, const char *set) {
	CFStringRef k = CFStringCreateWithCString(0, "SourcePath", kCFStringEncodingUTF8);
	CFStringRef a = CFStringCreateWithCString(0, "org.acer5920g.installer", kCFStringEncodingUTF8);
	if (out && n)
		out[0] = 0;
	if (k && a && set) {
		CFStringRef v = CFStringCreateWithCString(0, set, kCFStringEncodingUTF8);
		if (v) {
			CFPreferencesSetAppValue(k, v, a);
			CFPreferencesAppSynchronize(a);
			CFRelease(v);
		}
	} else if (k && a && out) {
		CFTypeRef v = CFPreferencesCopyAppValue(k, a);
		if (v && CFGetTypeID(v) == CFStringGetTypeID() && !CFStringGetCString((CFStringRef)v, out, (CFIndex)n, kCFStringEncodingUTF8))
			out[0] = 0;
		if (v) CFRelease(v);
	}
	if (k) CFRelease(k);
	if (a) CFRelease(a);
}
static int findScript(void) {
	char bp[1024], dir[1024], cand[5][1100];
	untranslocate(utf8(m0(m0(C("NSBundle"), "mainBundle"), "bundlePath")), bp, sizeof(bp));
	realDir(bp, sizeof(bp));
	snprintf(dir, sizeof(dir), "%s", bp);
	char *sl = strrchr(dir, '/');
	if (sl) *sl = 0;
	snprintf(cand[0], sizeof(cand[0]), "%s", dir);                     /* the top of the unzipped EFI folder */
	snprintf(cand[1], sizeof(cand[1]), "%s/..", dir);                  /* its Extras folder (before 2.8) */
	srcPref(cand[2], sizeof(cand[2]), 0);                              /* 2.9.2: where it was found last time */
	snprintf(cand[3], sizeof(cand[3]), "/Library/Application Support/Acer5920G/EFI-Installer");
	snprintf(cand[4], sizeof(cand[4]), "%s/Contents/Resources/EFI-Installer", bp);
	for (int i = 0; i < 5; i++) {
		char a[1200], b[1200];
		if (!cand[i][0])
			continue;
		snprintf(a, sizeof(a), "%s/make-installer-usb.command", cand[i]);
		snprintf(b, sizeof(b), "%s/install-efi.command", cand[i]);
		if (blockedByPrivacy(a, cand[i]))
			continue;
		if (access(a, 0) == 0 && access(b, 0) == 0) {
			snprintf(gDir, sizeof(gDir), "%s", cand[i]);
			snprintf(gScript, sizeof(gScript), "%s", a);
			if (i < 2)
				srcPref(0, 0, gDir);
			return 1;
		}
	}
	return 0;
}
/* 26 Nov: the type encoding a compiled class gets, so a SIMBL plug-in that swizzles this method (ZKSwizzle) finds
   the same one and logs nothing ("expected c@:@, got c24@0:8@16" at every start before) */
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
	Class f = newClass((Class)C("NSView"), "AcerUsbFlip");
	if (f) {
		addMethod(f, S("isFlipped"), (IMP)yes, "c@:");
		doneClass(f);
	}
	Class c = newClass((Class)C("NSObject"), "AcerUsbTarget");
	static const struct { const char *sel; IMP imp; } m[] = {
		{"relPicked:", (IMP)relPicked}, {"srcPicked:", (IMP)srcPicked}, {"diskPicked:", (IMP)diskPicked},
		{"rescanPressed:", (IMP)rescanPressed}, {"makePressed:", (IMP)makePressed}, {"consoleLog:", (IMP)consoleLog},
		{"availPicked:", (IMP)availPicked}, {"toggleLog:", (IMP)toggleLog}, {"windowWillClose:", (IMP)windowWillClose},
		{"tick:", (IMP)tick}, {"applicationWillTerminate:", (IMP)rootAbandon}, {"kindThread:", (IMP)kindThread}, {"kindDone:", (IMP)kindDone}, {"diskThread:", (IMP)diskThread}, {"diskDone:", (IMP)diskDone}, {"noop:", (IMP)diskPicked}, {"forPicked:", (IMP)forPicked},
		{"makerPicked:", (IMP)makerPicked}, {"eraPicked:", (IMP)eraPicked}, {"queueAdd:", (IMP)queueAdd},
		{"queueDel:", (IMP)queueDel}, {"queuePicked:", (IMP)queuePicked}, {"slotPicked:", (IMP)slotPicked}, {"ucPicked:", (IMP)ucPicked}, {"lpCarryPicked:", (IMP)lpCarryPicked},   /* lp7l */   /* cfall7h */
		{"autoRescan:", (IMP)autoRescan}, {"volChanged:", (IMP)volChanged}, {"bgSysWork:", (IMP)bgSysWork}, {"bgSysRootWork:", (IMP)bgSysRootWork}, {"sleptNote:", (IMP)sleptNote},
		{"advPressed:", (IMP)advPressed},              /* r1: Basic / Advanced */
	};
	for (size_t i = 0; i < sizeof(m) / sizeof(m[0]); i++)
		addMethod(c, S(m[i].sel), m[i].imp, "v@:@");
	addMethod(c, S("applicationShouldTerminateAfterLastWindowClosed:"), (IMP)termAfterClose, TERM_ENC);
	addMethod(c, S("windowShouldClose:"), (IMP)winShouldClose, "c@:@");
	addMethod(c, S("askEnded:returnCode:contextInfo:"), (IMP)askEnded, "v@:@l^v");   /* ui7j */
	addMethod(c, S("applicationShouldTerminate:"), (IMP)appShouldTerminate, NSUINT_ENC "@:@");
	doneClass(c);
	gTarget = m0(m0(C("AcerUsbTarget"), "alloc"), "init");
	gAdv = advPref(0, 0);                          /* r1: read at launch; 0 or missing = Basic */
	gWin = ((id (*)(id, SEL, NSRect, unsigned long, unsigned long, BOOL))objc_msgSend)(m0(C("NSWindow"), "alloc"),
		S("initWithContentRect:styleMask:backing:defer:"), R(0, 0, W, H), 1 | 2 | 4, 2, 0);
	m1(gWin, "setTitle:", ns("USB Installer Maker"));
	uiThNoTabs(gWin);                              /* acer-tahoe1 */
	m1(gWin, "setDelegate:", gTarget);
	gView = mRect(m0(C("AcerUsbFlip"), "alloc"), "initWithFrame:", R(0, 0, W, H));
	m1(gWin, "setContentView:", gView);
	m0(gView, "release");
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
	label(R(100, 14, W - 120, 24), "Make an installer USB stick", 18.0, 1, 0);
	label(R(100, 40, W - 120, 32), "Mac OS X 10.4 to macOS 26 \xC2\xB7 Nothing is written before you confirm."   /* ui7i A9 */, 11.0, 0, uiSecondaryColor());
	gInfo = label(R(100, 74, W - 120 - 114, 28), "", 11.0, 0, uiSecondaryColor());   /* r1: Advanced's; its right end is the button's */
	/* r1: Basic / Advanced, at the top right of the header: the window's control size, the cards' right edge. The header
	   never moves, so it is not in gUv[]; it is always there and always on */
	gAdvB = button(R(W - 16 - 110, 68, 110, 32), "Advanced", "advPressed:");
	uiAvailNever(gAdvB);
	advShow();

	/* UI round 2: Where before What, and in What the laptop first, as in Install Acer EFI */
	CGFloat y = 106;
	card(y, 56, "Stick or Card");
	y += 28;
	rowLabel(y, "USB or SD Card");                 /* sd7h */
	gDisk = popup(R(CX, y, CW - 90, 26), "diskPicked:");
	uiAvailNever(gDisk);                           /* r1: with no stick the row stays and says so */
	m1(gDisk, "setToolTip:", ns("The stick or card that becomes the installer. Everything on it is erased."));
	gRescan = button(R(W - 36 - 87, y - 3, 90, 32), "Rescan", "rescanPressed:");   /* Install Acer EFI's frame */
	m1(gRescan, "setToolTip:", ns("Looks again for sticks, cards and installers, for example after a download."));
	gDiskInfo = label(R(CX + 2, y + 28, CW, 16), "", 11.0, 0, uiSecondaryColor());
	oneLine(gDiskInfo, 4);

	y = 206;                                      /* ui7j (A10): 20 pt under Where; 3.0.2: + the installers on the stick and Maker > era > model */
	card(y, 246, "Installer");
	y += 28;                                       /* 2.9.2: who the stick is for */
	rowLabel(y, "Laptop");
	gMaker = popup(R(CX, y, 200, 26), "makerPicked:");
	m1(gMaker, "setToolTip:", ns("Who made the laptop the stick is for. The last item is for a real Mac."));
	gEra = popup(R(CX + 206, y, CW - 206, 26), "eraPicked:");
	m1(gEra, "setToolTip:", ns("The processor generation and the years of that maker\xE2\x80\x99s models."));
	y += 30;
	gLapLab = rowLabel(y, "Model");
	gMacLine = label(R(CX + 2, y + 5, CW - 2, 16), "Makes Apple\xE2\x80\x99s own installer, for real Macs only.", 11.0, 0, uiSecondaryColor());
	mBool(gMacLine, "setHidden:", 1);
	gLapY = y;
	gLapP = popup(R(CX, y, CW, 26), "forPicked:");
	m1(gLapP, "setToolTip:", ns("The exact model the stick is for."));
	gSideP = popup(R(CX + CW - 180, y, 180, 26), "forPicked:");
	mBool(gSideP, "setHidden:", 1);
	y += 30;
	rowLabel(y, "System");
	gRel = popup(R(CX, y, CW, 26), "relPicked:");
	m1(gRel, "setToolTip:", ns("The version of macOS the stick installs."));
	gRelInfo = label(R(CX + 2, y + 28, CW, 16), "", 11.0, 0, uiSecondaryColor());
	oneLine(gRelInfo, 4);
	y += 48;
	rowLabel(y, "Installer From");
	gSrcP = popup(R(CX, y, CW, 26), "srcPicked:");
	gSrcInfo = label(R(CX + 2, y + 28, CW, 16), "", 11.0, 0, uiSecondaryColor());
	oneLine(gSrcInfo, 5);                          /* a long path keeps its start and the file name */
	y += 48;
	gUsbQL = rowLabel(y, "On the Stick");          /* devslots7e: it moves up when the device rows need the room */
	gQP = popup(R(CX, y, CW - 182, 26), "queuePicked:");      /* Add and Remove: Rescan's size, Remove in its column */
	gQAdd = button(R(W - 36 - 179, y - 3, 90, 32), "Add", "queueAdd:");
	m1(gQAdd, "setToolTip:", ns("Adds the system chosen above to the list, so one stick holds several installers."));
	gQDel = button(R(W - 36 - 87, y - 3, 90, 32), "Remove", "queueDel:");
	m1(gQDel, "setToolTip:", ns("Takes the installer shown on the left off the list."));
	gQInfo = label(R(CX + 2, y + 28, CW, 16), "", 11.0, 0, uiSecondaryColor());
	oneLine(gQInfo, 4);
	y += 48;
	gUsbSL = rowLabel(y, "Startup");               /* devslots7e */
	gBuildP = popup(R(CX, y, CW, 26), "forPicked:");
	m1(gBuildP, "setToolTip:", ns("Troubleshooting shows startup text and keeps a log on the stick. Everyday starts quietly."));
	gUcP = popup(R(CX + 206, y, CW - 206, 26), "ucPicked:");   /* cfall7h: beside Startup when the laptop has several installer setups */
	mBool(gUcP, "setHidden:", 1);

	y = 482;                                       /* ui7j (A10); three lines: the longest messages carry a folder or a reason */
	gStatus = label(R(20, y, W - 40, 50), "", 13.0, 0, grey(0.0));   /* ui7j: the body font */
	{   /* a text longer than that ends in an ellipsis (10.5 and later; 10.4 clips it) */
		id sc = m0(gStatus, "cell");
		if (((BOOL (*)(id, SEL, SEL))objc_msgSend)(sc, S("respondsToSelector:"), S("setTruncatesLastVisibleLine:")))
			mBool(sc, "setTruncatesLastVisibleLine:", 1);
	}
	gBar = mRect(m0(C("NSProgressIndicator"), "alloc"), "initWithFrame:", R(20, y + 50 + 8, W - 40, 20));   /* ui7j (A10) */
	mLong(gBar, "setStyle:", 0);
	mBool(gBar, "setIndeterminate:", 0);
	mDouble(gBar, "setMinValue:", 0.0);
	mDouble(gBar, "setMaxValue:", 100.0);
	mBool(gBar, "setHidden:", 1);                  /* r1: bar() shows it */
	m1(gView, "addSubview:", gBar);
	m0(gBar, "release");
	logBuild();                                    /* 3.0: the output is in its own window */

	gLogB = button(R(16, H - 44, 110, 32), "Show Log", "toggleLog:");
	m1(gLogB, "setToolTip:", ns("Shows every step of making the stick in its own window."));
	gDumpT = uiToggle(gView, R(W - 16 - 124 - 16 - 290, H - 40, 290, 24), "Save a hardware dump at every start", gTarget, S("forPicked:"), 0);   /* r1: a switch's label is a sentence */
	uiToggleTip(gDumpT, "For troubleshooting: every start from the stick saves a report of the laptop\xE2\x80\x99s parts.");
	gMake = button(R(W - 16 - 124, H - 44, 124, 32), "Make Stick\xE2\x80\xA6", "makePressed:");
	/* tahoe2 no uiCtlBigButton: Make is a Regular default button like its neighbours */
	uiAvailNever(gMake);                           /* ui7i */
	uiAvailNever(gLogB);
	m1(gMake, "setKeyEquivalent:", ns("\r"));
	devBuild();                                    /* devslots7e */
}

/* the window fits the screen's visible area (the Dock): see Install Acer EFI */
static NSRect visible(void) {
	NSRect vf = {{0, 0}, {0, 0}};
	id scr = m0(C("NSScreen"), "mainScreen");
	if (scr)
		GET_RECT(&vf, scr, "visibleFrame");
	return vf;
}
static void fitScreen(void) {
	NSRect vf = visible();
	(void)vf;                                      /* 582 high fits every screen but the smallest: fitSmall() */
}
/* UI round 2, design pass 3: 582 high; a screen with less room scrolls the window's contents instead */
static void fitSmall(void) {
	NSRect vf = visible();
	if (vf.size.height <= 0 || vf.size.height >= H + 26)
		return;
	CGFloat h = vf.size.height - 26;
	id sv = mRect(m0(C("NSScrollView"), "alloc"), "initWithFrame:", R(0, 0, W + 16, h));
	mBool(sv, "setHasVerticalScroller:", 1);
	mLong(sv, "setBorderType:", 0);
	m0(gView, "retain");
	m1(gWin, "setContentView:", sv);
	m1(sv, "setDocumentView:", gView);
	gDevInScroll = 1;                              /* devslots7e */
	m0(gView, "release");
	m0(sv, "release");
	((void (*)(id, SEL, NSSize))objc_msgSend)(gWin, S("setContentSize:"), (NSSize){W + 16, h});
}
static void placeWindow(void) {
	m0(gWin, "center");
	NSRect vf = visible(), fr;
	GET_RECT(&fr, gWin, "frame");
	if (vf.size.height > 0 && fr.origin.y < vf.origin.y) {
		NSPoint tl = {fr.origin.x, vf.origin.y + vf.size.height};
		((void (*)(id, SEL, NSPoint))objc_msgSend)(gWin, S("setFrameTopLeftPoint:"), tl);
	}
}

/* 3.0: what to call the computer this runs on. Apple silicon and real Macs are "this Mac"; a machine that booted
   through OpenCore is a Hackintosh (Extras/machine-kind.sh names laptops), never "this Mac" (owner, 26 Nov). */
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

int main(int argc, char **argv) {
	id pool = m0(m0(C("NSAutoreleasePool"), "alloc"), "init");
	id app = m0(C("NSApplication"), "sharedApplication");
	int have = findScript();
	fitScreen();
	build();
	fitSmall();
	devLayout();                                   /* r1: Basic is laid out (its rows closed up) before the window shows */
	fillQueue();
	mainMenu(app);
	m1(app, "setDelegate:", gTarget);
	placeWindow();
	uiCtlCompact(gView);                           /* ctl7f: 26 keeps the 1280x800 fit */
	uiThClipTree(gView);                           /* acer-tahoe1: sdk 26 stamp: keep pre-14 clipping */
	uiFitTree(gView);
	((void (*)(id, SEL, id))objc_msgSend)(gWin, S("makeKeyAndOrderFront:"), (id)0);
	mBool(app, "activateIgnoringOtherApps:", 1);
	if (!have && gBlocked[0]) {
		char m[1400];
		snprintf(m, sizeof(m), "macOS does not let this app read %s. Allow USB Installer Maker in System Settings > Privacy & Security > Files and Folders, then open the app again.", gBlocked);
		say(m);
		gBusy = 1;
		refresh();
	} else if (!have) {
		say("This app\xE2\x80\x99s own files were not found. Keep it in the EFI-5920G-READY folder or disk image, or install the extras once "
			"(Install Acer EFI > Extras).");
		gBusy = 1;
		refresh();
	} else {
		char m[160];
		snprintf(m, sizeof(m), "Using the copy installed on %s.", thisName(1));
		setText(gInfo, strstr(gDir, "/Library/Application Support/") ? m : "Using the files in the EFI folder.");
		gProbe = 1;                                /* async: kindDone shows a run still going, or looks */
		gBusy = 1;
		say("Looking for installers and USB sticks\xE2\x80\xA6");
		refresh();
		bar(0, 1);
	}
	((void (*)(id, SEL, SEL, id, id))objc_msgSend)(C("NSThread"), S("detachNewThreadSelector:toTarget:withObject:"),
		S("kindThread:"), gTarget, gProbe ? gTarget : (id)0);   /* any object: also look for a run still going */
	id t = ((id (*)(id, SEL, double, id, SEL, id, BOOL))objc_msgSend)(C("NSTimer"),
		S("scheduledTimerWithTimeInterval:target:selector:userInfo:repeats:"), 0.25, gTarget, S("tick:"), (id)0, 1);
	(void)t;
	watchVolumes();
	m0(pool, "drain");
	m0(app, "run");
	return 0;
}
