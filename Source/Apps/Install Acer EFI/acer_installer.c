/*
 * Install Acer EFI.app (AspireSMC 2.7, 21 Nov 2026) - one window in front of install-efi.command, as the XPS side's
 * installer (on request).
 *
 * The window has every choice the Terminal installer's Quick install asks for, as pop-ups: the partition (an EFI or
 * FAT32 partition: this laptop's disk or a USB stick), which Mac OS X starts from it (every release / tree of the EFI
 * zip, 10.4 - 26), installed system or installer, the laptop model, the Mac model, Debug or Release, and the boot code.
 * Check shows what Install would do (nothing written); Install does the same check, asks once in a sheet with the
 * summary, then installs; Back Up saves that partition's EFI to ~/5920G-EFI-backups. Progress bar, step line and the
 * installer's own output in a text box.
 * 2.8: the extras go in from here too, as the XPS installer does: "Then install the extras on this Mac" runs
 * Extras/install-acer-extras.command in the same root run right after a good install (one password), and Extras...
 * picks which ones (menu bar app + login, pane, this installer and the tools, sleep settings + NVRAM, laptop fixes) and
 * can install them on their own. The app sits at the top of EFI-5920G-READY.zip (one double-click after unzipping);
 * an app quarantined and moved by App Translocation (10.12+) still finds the folder it was unzipped into.
 *
 * install-efi.command does all the work (its preset run, 21 Nov): EFI5920G_LIST=targets|releases|laptops|info for the
 * pop-ups (as the user, nothing mounted), then EFI5920G_GUI=1 + EFI5920G_PRESET_* (+ EFI5920G_PLAN_ONLY=1 for the
 * check, EFI5920G_PRESET_YES=<disk> once confirmed here, EFI5920G_PRESET_BACKUP=1 for Back Up) as root through
 * "do shell script ... with administrator privileges" (OS X asks for the password itself and keeps it for a few
 * minutes, so check + install is one prompt). The run is in the background; it writes "P <percent> <step>" lines and
 * finally "EXIT <code>" to a progress file and its output to a second file; a 0.25 s timer here reads both.
 *
 * 2.9.9.11 (3 Dec, 1529z): the newest copy of the scripts by their build stamp (findSource), never an older remembered
 * or installed one over the copy beside the app, "Use the newer files" when another copy is or looks newer; no 5920G in
 * place of a laptop that was not recognised (nothing is preselected, "This Laptop wasn't recognised"), "Detected X, you
 * picked Y" before installing for another laptop, the installer start-up never on an internal disk, and the confirm
 * dialog names the laptop and says whether the disk is internal.
 *
 * 2.9.9.10 (3 Dec, 1529x A-USB-1): a stick plugged in or taken out shows up by itself (NSWorkspace mount / unmount
 * notifications, a Rescan 1.5 s later; see watchVolumes). Everything else as 2.9.9.9.
 *
 * 2.9.9.9 (3 Dec, on request): "Every other system too (N found)", with "Then install the extras" only; on by default
 * once Extras/install-acer-extras.command carries EFI5920G_TARGET_CONTRACT=2 (until then only when ticked), and a tick
 * taken off counts for that opening only (deploy1; before, it stayed off). A 10.15+ system's Data volume is the one of its own APFS volume group (never
 * another system's, never the running one's); a real system left out (locked, read-only, no data volume) fails the run;
 * systems that are not mounted are found too (diskutil, no root) and mounted, checked and unmounted by
 * the root run; up to 32 systems; each gets its own version, build and users (EFI5920G_TARGET_*, EXTRAS-TARGET-CONTRACT.md);
 * a "==== Extras: name (Mac OS X ver) ====" block per system and a closing summary (OK / failed / skipped and why).
 *
 * 2.9.9 (26 Nov, evening): the quit-on-close method gets the type encoding a compiled class would have, so the
 * SIMBL plug-ins on the owner's 10.6 laptop (ZKSwizzle) stop logging a mismatch at every start.
 *
 * 2.9.8 (26 Nov, on request,
 * "removing the absurdly tiny log section ... show log in a window sub menu with command+L ... a separate little window
 * just like the macOS installer", "the bios selection ... stays interactable during an install", "an actual Mac button
 * should be added to the extras modal"): 740 x 658 instead of 620 x 776; the output moved to its own window (Window >
 * Show Log, Command-L; Check opens it with the summary); the BIOS menu is locked while a job runs like every other
 * choice; Extras... asks "This Hackintosh / A real Mac" (Extras/machine-kind.sh answers first: a real Mac gets the menu
 * bar app, the pane and this installer, never the sleep settings, the NVRAM hook or the laptop fixes); "this Mac" only
 * on a real Mac (mon_names.h).
 * Plain C on the Objective-C runtime like the pane and the menu bar app (no SDK): clang 18 + ld64.lld, hand-written
 * .tbd stubs, -platform_version macos 10.6 (LC_UNIXTHREAD via ../menubar/mkthread.py). Mac OS X 10.6 and later,
 * x86_64; on 10.4 / 10.5 the Terminal installer and install-all-extras.command are the way.
 */
/* ocver7h */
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
extern id objc_getClass(const char *name);
extern SEL sel_registerName(const char *name);
extern id objc_msgSend(id self, SEL op, ...);
extern void NSBeep(void);                      /* AppKit, 10.0 and later */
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
extern char *strchr(const char *s, int c);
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
extern char *strrchr(const char *s, int c);
extern int sscanf(const char *s, const char *fmt, ...);
extern char *getenv(const char *name);
#include "../menubar/mon_notify.h"                /* 2.9.8: Growl / Notification Center notices */
#include "../menubar/mon_names.h"                 /* 2.9.8: This Hackintosh / This PC / This Mac */
#include "../common/ui_native.h"            /* acer-mac-ui-design: controls fit their text on every OS */
#include "../common/ui_switch.h"         /* xapps7h: uiToggle (NSSwitch 10.15+, a check box before) */
#include "ui_controls.h"                  /* ctl7f: big main button (11+), compact metrics (26) */
#include "../common/ui_tahoe.h"                 /* acer-tahoe1: Tahoe helpers, all runtime-gated */
#include "../common/ask7j.h"            /* ui7j: "@@ASK" questions from install-efi.command */
#include "../common/flavour7j.h"         /* ui7j: release or debug copy (-DACER_DEBUG=1, flavour/build_debug.sh) */
static const char *cfBuild(void);
static const char *appFlavour7j(void) { return strcmp(cfBuild(), "release") ? "debug" : "release"; }   /* ui7j: EFI5920G_APP_FLAVOUR */
static void xaSys(const char *v, char *o, size_t n);   /* ui7j: the one place that names the OS by version */
static char gAskEnv[120], gAskQ[300], gAskNext[120];   /* ui7j: the answer for the next run; the open question */
static int gAskWas;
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
static id grey(CGFloat w) {                    /* shots7f I11: the system's label colours on every OS, never a fixed grey */
	static int lc = -1;
	if (lc < 0)
		lc = ((BOOL (*)(id, SEL, SEL))objc_msgSend)(C("NSColor"), S("respondsToSelector:"), S("secondaryLabelColor")) ? 1 : 0;   /* sel-os: 10.10 */
	if (lc)
		return sysColor(w <= 0.2 ? "labelColor" : "secondaryLabelColor");
	return sysColor(w <= 0.2 ? "controlTextColor" : "disabledControlTextColor");
}

#define W 740                                  /* 2.9.8: wider than tall (was 620 x 776) */
#define H 638                                  /* fit7b (owner 10 Dec): fits 1280 x 800 and 1366 x 768 with the Dock (was 700) */
#define LX 36                                  /* card contents */
#define LW 120                                 /* row labels */
#define CX (LX + LW)                           /* controls */
#define CW (W - CX - 36)

static id gWin, gView, gTarget;
/* r1 (owner 23 Dec 2026: the expert choices only in Advanced). gAdv: 1 = Advanced, 0 = Basic (the default; pref
   InstallerAdvanced, read in build() and written by advSet()). Test `gAdv` for anything only Advanced shows. Hiding never
   changes a selection or what is sent: every value is still read from the control. The rows are hidden in devLayout()
   (gAdvRows = the rows that show now), the single controls and menu items in advApply() at the end of refreshChoices(). */
static int gAdv;
static int gAdvHw0;                                /* the Graphics item fillHw picks by itself (the card found in this machine) */
static id gAdvBtn, gAdvIt, gAdvAvailIt, gAdvConIt; /* the header button; Window > Show Advanced Options, Show Unavailable Options, Open Log File in Console */
enum { AR_G = 1, AR_W = 2, AR_S = 4, AR_M = 8, AR_B = 16, AR_L = 32 };   /* Graphics, Wi-Fi and Sound, device pop-ups, Mac Model, Startup; the no-driver line alone */
static int gAdvRows = AR_G | AR_W | AR_S | AR_M | AR_B;
static id gHw[3], gBios, gLeo;                /* 2.9.9.8: gLeo = the 10.5 test configs (1529q) */                       /* 2.9.4: Graphics / Wi-Fi / Other variant, 5920G BIOS */
static int gBuildY;
static id gPart, gPartInfo, gRescan, gRel, gRelInfo, gKind[3], gLap, gModel, gBuild, gBoot, gBootInfo;
static id gMaker, gEra;                        /* 26 Nov: Maker > era > model (gLap is the model) */
static id gStatus, gBar, gText, gCheck, gInstall, gBackup, gExtras, gInfo, gWithEx, gExInfo, gWithOther;
static id gXaBtn, gXaItem, gXaSheet;            /* xapps7h: Extra Apps & Tools\xE2\x80\xA6 (the button, the app menu's item, the sheet) */
static int gXaLoading;
static char gXaFile[256], gXaScript[1200];
static void xaFind(void);
static void xaDone(void);
static int xaLine(const char *l);
static void xaFinished(int rc, const char *why);
static id gClItem, gClSheet;                    /* cleanup7h: File > Clean Up Old Files\xE2\x80\xA6 and its sheet */
static int gClLoading, gClTicked, gTidyRan;
static char gClFile[256], gClScript[1200];
static id gNvSheet, gNvIt, gNvMenu, gNvAfter;      /* nvweb (inst_nvweb.inc): the sheet, its menu item, the menu, the item above */
static int gNvGpu;                                 /* nvgain: a card NVIDIA's own driver helps, or that driver is installed */
static const char *nvProbe(void);
static void nvItem(void);
static void nvSync(void);
static void nvTick(void);
static void nvFinished(const char *why, int nopw);
static void nvPressed(id self, SEL _c, id sender);
static void clFind(void);
static void clDone(void);
static int clLine(const char *c);
static void clFinished(int rc, const char *why);
static const char *clTidyAppend(char *ex, size_t n, int state);
static void clSummary(char *b, size_t n);
static id gLogWin, gLogItem, gLogBtn;                   /* 2.9.8: the output in its own window (Window > Show Log, Command-L) */
/* 2.9.8: what this machine is (Extras/machine-kind.sh, K line: acer / pc / mac) and the owner's choice in Extras...
   (pref RealMac: -1 as found, 0 This Hackintosh, 1 a real Mac) */
static char gMach[8], gMachDesc[120], gMachWhy[200];
static long gRealMac = -1;
static int realMac(void) { return gRealMac >= 0 ? gRealMac != 0 : !strcmp(gMach, "mac"); }
static const char *thisName(int lower) { return mon_this(realMac() ? MON_NM_MAC : MON_NM_HACK, lower); }
static const char *thisLog(int lower) { return mon_this_log(realMac() ? MON_NM_MAC : MON_NM_HACK, lower); }
/* 2.9.3 (owner: the Dell Inspiron 1520 / 1525 have no keyboard in the picker): a third Start-up choice puts LaptopDump.efi
   into UEFI > Drivers of the installed config, so OpenCore runs the hardware dump by itself at every start */
static int wantDump(void);
static id gSerial;                             /* 2.9.2: the serial numbers of the installed config (EFI5920G_SMBIOS_MODE) */
/* 2.8 (on request): the other
   installed systems on mounted volumes (O lines of the background list) */
/* 2.9.9.9 (1529u, on request): up to 32 systems, mounted ones (O lines: path, version, build, disk) and
   partitions that are not mounted (U lines: disk, volume name, file system; mounted by the root run, unmounted after).
   X lines: partitions passed over on purpose (FileVault locked, Time Machine, installers), with the reason. */
#define MAXO 32
static struct { char path[256], name[80], ver[16], build[16], dev[24]; int unmounted; } gOS[MAXO];
static int gNOS, gNOSDropped;                  /* gNOSDropped: found beyond MAXO (said in the tip and the log) */
static struct { char name[80], dev[24], why[120]; } gSkip[MAXO];
static int gNSkip;
static long gOtherPref = -1;                   /* pref OtherSystems: -1 not chosen, 0 turned off in this opening, 1 on */
static int gContract;                          /* the extras script says it follows EXTRAS-TARGET-CONTRACT (EFI5920G_TARGET_CONTRACT=2):
                                                  only then is "every other system" on by default (-1) */
static char gSrc[1024];
static int gSrcUse = -1, gSrcNewer = -1, gSrcWhy;   /* 2.9.9.11 (findSource): the copy in use, a newer one to offer (or -1),
                                                   2 newer by its build stamp, 1 only looks newer */
static int gSrcOverBeside;                       /* instead of the copy beside this app: 1 newer by its stamp, 2 the person's pick */
#define NSRC 5
static struct { char dir[1100], stamp[24], ver[24], mt[24], ck[40], phys[1100]; int ok; } gCand[NSRC];
static id gNewerBtn;
static char gRuScript[1200];                      /* ui7m-c4 rescue (inst_rescue7m.inc) */
static id gRuBtn, gRuItem;
static void ruFind(void);
static void ruTick(void);
static int ruLine(const char *c);
static void ruFinished(int rc, const char *why);
static int gNoPick;                            /* 2.9.9.11: this laptop was not recognised: nothing is preselected */
static int gExMask, gHaveEx;                   /* 2.8: the extras (defined below with their list) */

/* ---- the lists install-efi.command gives (EFI5920G_LIST) ---- */
#define MAXT 24
static struct { char id[16], place[12], name[200], info[240]; } gT[MAXT];
static int gNT;
/* sd7h: the SD cards the list found (SD disk kind size: kind sdhci, apple, realtek, usb or builtin) */
#define MAXSD 8
static struct { char disk[16], kind[12], size[24]; } gSd[MAXSD];
static int gNSd, gSdWant;
static id gSdTg, gSdNote;
static int sdOf(int t);
static void sdTitle(int t, char *b, size_t n);
static void sdIcons(void);
static void sdRefresh(void);
static void sdCfIn(void);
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
	"B\\).*/\\1/p' -e 's/^ *Total Size: *\\([0-9.,]* [KMGT]*B\\).*/\\1/p' | /usr/bin/head -1); printf 'SD\\t%s\\" \
	"t%s\\t%s\\n' \"$d\" \"$k\" \"$s\"; done; "
static char gSysDisk[16];
#define MAXR 16
static struct { char rel[20], label[64], info[220], vars[160]; int inst, instr, mbp51, mkext, hasVars, main; } gRl[MAXR];
static int gRelMain, gRelAll;                     /* ui7m-c: main groups first; the rest behind More Releases... */   /* alt7e: vars */
static int gNR;
/* 26 Nov (on request): the LAPTOPS models (L lines) and the MORE-LAPTOPS ones (M lines: a ready EFI
   each, installed as it is), in the picker's order (P lines: maker, era, id, name, L / M, hint, year) */
#define MAXL 192
static struct { char id[48], name[64], model[4], hint[200], vin[400], vst[200], cards[2000], mem[2000], maker[16], era[40], mac[20];
                int more, lsmc, year; } gL[MAXL];   /* 2.9.4: variants */
static int gNL;
static int gOrd[MAXL], gNOrd;                  /* gL indexes in the picker's order */
static char gDetected[48], gDetectWhy[160], gOsVer[24];
static int lapById(const char *id) { for (int i = 0; i < gNL; i++) if (!strcmp(gL[i].id, id)) return i; return -1; }
/* devslots7e (devopts-1 / devopts-2, 10 Dec 2026): each laptop's device choices, from EFI5920G_LIST=laptops. O lines: laptop
   id, slot, slot title, option, label, default 1/0, support ("first-last:kind:words;..." in Darwin majors); X lines: slot,
   option found in this machine (only when D names a laptop). One pop-up per slot, in the contract's order (wifi, bt, lan,
   wwan, tv, cpu), the laptop's own slots only; they replace the Wi-Fi variants. A pick that differs from what the script
   does with the variable unset goes to install-efi as EFI5920G_PRESET_DEVICES="wifi=bcm4311 bt=none". An older
   install-efi.command prints no O lines: the window is as before. */
#define MAXDO 4000                                 /* vtd7i: was 2400 (+ the vtd rows) */
#define MAXSLOT 10                                 /* vtd7i: was 8 (devtitle7h; + reader, vtd) */
#define MAXSOPT 40
static struct { char lap[48], slot[16], title[40], opt[24], label[100], sup[512]; int def; } gDo[MAXDO];   /* vtd7i: support up to 511 (vtd "on" with held-off ranges) */   /* devtitle7h: any slot, its own title */   /* devslots7f: support up to 255 (the real lines: 197) */
static int gNDo;
static struct { char slot[16], opt[24]; } gDx[16];
static int gNDx;
static int gDevL = -2, gNSlot, gSlotN[MAXSLOT], gSlotIdx[MAXSLOT][MAXSOPT], gSlotBase[MAXSLOT], gSlotLast = -1;
static id gSlotLab[MAXSLOT], gSlotPop[MAXSLOT], gDevLine, gCardBox;
static int devHas(int l) {                         /* this laptop has O lines */
	if (l < 0)
		return 0;
	for (int i = 0; i < gNDo; i++)
		if (!strcmp(gDo[i].lap, gL[l].id))
			return 1;
	return 0;
}
static int gDarwin, gModern, gHaveRelease;
/* perm7h: the shared Permissions window, the last step after a good extras install, and when Restart Now is refused */
#define PW_HOST PW_INST
#define PW_DARWIN() gDarwin
#define PW_THIS(l) thisName(l)
#include "../common/perm_win.h"
#include "../common/nvweb.h"                   /* nvweb: the NVIDIA Web Driver switch */
static int gPwAfter;
/* alt7e (contract 1530d): the "Other Setup\xE2\x80\xA6" configs (EFI5920G_LIST=configs) and the one picked (sent as
   EFI5920G_PRESET_CONFIG only when one is picked; gCfPath[0] == 0 is the normal setup) */
#define MAXCF 128
static struct { char path[120], kind[16], model[8], name[100], purpose[260]; int grp, dmin, dmax; } gCf[MAXCF];
static int gNCf, gCfLoading, gWantOther, gCfIsTest, gCfKind, gCfModel, gCfKeepKind = -1, gCfKeepModel, gCfKeepUser;
static char gCfPath[120], gCfName[100], gCfPurpose[260], gCfFile[256], gCfBuild[8];   /* gCfBuild: the Startup build it was listed for */
static double gWantAt;
#define CFALL7H 1
static char gCfLap[48], gCfListLap[48];          /* cfall7h: the laptop the setup in use is for, and the one the list is for */
static id gCfDesc;                            /* when the pane asked for Other Setup\xE2\x80\xA6 */
static id gOther, gCfSheet, gCfKindPop, gCfPop, gCfInfo, gCfFor, gCfTests, gCfUse, gCfNormal;
static CGFloat gRelY, gRelRoom = 28;   /* ui7k: the System note's room (14 when devLayout lifts Use For) */
static void cfFill(void);
static void cfRefresh(void);
static void cfDone(void);
static void cfWantNow(void);
static void cfClear(void);
static const char *cfEnv(void);
static void lpCfIn(void);                          /* lp7l: Root Patches... (inst_lp7l.inc) */
static void lpTick(void);
static const char *lpVarEnv(void);
static void lpStage(char *out, size_t n);
static int lpRefuse(void);
static void lpPressed(id self, SEL _c, id sender);
static void lpMainFill(void);                      /* c24 */
static void lpMainPressed(id self, SEL _c, id sender);
static void lpMainUpdate(id self, SEL _c, id sender);
static id gLpMain, gLpMainL, gLpMainU;
static int gLpAsk, gLpOwn, gLpMainOn;

/* 'single quoted' for /bin/sh */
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
/* "disk1s1  FAT32   16.0 GB  SanDisk" -> single spaces */
static void squeeze(char *s) {
	char *d = s;
	int sp = 0;
	for (char *p = s; *p; p++) {
		if (*p == ' ') {
			if (!sp && d != s)
				*d++ = ' ';
			sp = 1;
		} else {
			*d++ = *p;
			sp = 0;
		}
	}
	while (d > s && d[-1] == ' ')
		d--;
	*d = 0;
}
static int split(char *line, char **f, int max) {      /* tab-separated fields, in place */
	int n = 0;
	chomp(line);
	f[n++] = line;
	for (char *p = line; *p && n < max; p++)
		if (*p == '\t') {
			*p = 0;
			f[n++] = p + 1;
		}
	return n;
}
/* the lines of EFI5920G_LIST=... (T / S / R / L / D / V / B), from a pipe or a file */
/* UI round 3: " - " between the two ends of a range becomes a spaced en dash (r1: and a straight apostrophe a curly one) */
static void enDash(char *s, size_t n) {
	char t[512];
	size_t k = 0;
	for (const char *p = s; *p && k + 6 < sizeof(t); p++) {
		if (p[0] == ' ' && p[1] == '-' && p[2] == ' ') {
			snprintf(t + k, sizeof(t) - k, " \xE2\x80\x93 ");
			k += 5;
			p += 2;
		} else if (*p == '\'') {
			memcpy(t + k, "\xE2\x80\x99", 3);
			k += 3;
		} else
			t[k++] = *p;
	}
	t[k] = 0;
	snprintf(s, n, "%s", t);
}
static void parseList(FILE *p) {
	static char line[6000];             /* 26 Nov: field 8 (cards); vram1: field 9, the memory sizes */
	char *f[9];
	while (fgets(line, sizeof(line), p)) {
		int n = split(line, f, 9);
		if (!strcmp(f[0], "T") && n >= 5 && gNT < MAXT) {
			snprintf(gT[gNT].id, sizeof(gT[gNT].id), "%s", f[1]);
			snprintf(gT[gNT].place, sizeof(gT[gNT].place), "%s", f[2]);
			snprintf(gT[gNT].name, sizeof(gT[gNT].name), "%s", f[3]);
			squeeze(gT[gNT].name);
			snprintf(gT[gNT].info, sizeof(gT[gNT].info), "%s", f[4]);
			gNT++;
		} else if (!strcmp(f[0], "S") && n >= 2)
			snprintf(gSysDisk, sizeof(gSysDisk), "%s", f[1]);
		else if (!strcmp(f[0], "R") && n >= 5 && gNR < MAXR) {
			snprintf(gRl[gNR].rel, sizeof(gRl[gNR].rel), "%s", f[1]);
			snprintf(gRl[gNR].label, sizeof(gRl[gNR].label), "%s", f[2]);
			snprintf(gRl[gNR].info, sizeof(gRl[gNR].info), "%s", f[3]);
			enDash(gRl[gNR].label, sizeof(gRl[gNR].label));
			enDash(gRl[gNR].info, sizeof(gRl[gNR].info));
			gRl[gNR].inst = f[4][0] == '1';
			gRl[gNR].instr = f[4][0] && f[4][1] == '1';
			gRl[gNR].mbp51 = f[4][0] && f[4][1] && f[4][2] == '1';
			gRl[gNR].mkext = f[4][0] && f[4][1] && f[4][2] && f[4][3] == '1';   /* 2.9.4: installed system, Mkext */
			gRl[gNR].hasVars = n >= 6;             /* alt7e (1530d): the 5920G variants this release has (6th field) */
			snprintf(gRl[gNR].vars, sizeof(gRl[gNR].vars), "%s", n >= 6 ? f[5] : "");
			gRl[gNR].main = n >= 7 && !strncmp(f[6], "main", 4) ? 1 : n >= 7 ? 0 : -1;   /* ui7m-c: -1 = no 7th field */
			if (gRl[gNR].inst)                        /* only what this folder has */
				gNR++;
		} else if (!strcmp(f[0], "L") && n >= 5 && gNL < MAXL) {
			snprintf(gL[gNL].id, sizeof(gL[gNL].id), "%s", f[1]);
			snprintf(gL[gNL].name, sizeof(gL[gNL].name), "%s", f[2]);
			snprintf(gL[gNL].model, sizeof(gL[gNL].model), "%s", f[3]);
			snprintf(gL[gNL].hint, sizeof(gL[gNL].hint), "%s", f[4]);
			snprintf(gL[gNL].vin, sizeof(gL[gNL].vin), "%s", n >= 6 ? f[5] : "");
			snprintf(gL[gNL].vst, sizeof(gL[gNL].vst), "%s", n >= 7 ? f[6] : "");
			snprintf(gL[gNL].cards, sizeof(gL[gNL].cards), "%s", n >= 8 ? f[7] : "");   /* 26 Nov: slug:name;... */
			snprintf(gL[gNL].mem, sizeof(gL[gNL].mem), "%s", n >= 9 ? f[8] : "");      /* vram1: slug:MB,MB;... */
			gL[gNL].more = 0;
			gL[gNL].maker[0] = gL[gNL].era[0] = gL[gNL].mac[0] = 0;
			gNL++;
		} else if (!strcmp(f[0], "M") && n >= 7 && gNL < MAXL) {     /* 26 Nov: id, maker, era, name, Mac model, LaptopSMC */
			memset(&gL[gNL], 0, sizeof(gL[0]));
			snprintf(gL[gNL].id, sizeof(gL[gNL].id), "%s", f[1]);
			snprintf(gL[gNL].maker, sizeof(gL[gNL].maker), "%s", f[2]);
			snprintf(gL[gNL].era, sizeof(gL[gNL].era), "%s", f[3]);
			snprintf(gL[gNL].name, sizeof(gL[gNL].name), "%s", f[4]);
			snprintf(gL[gNL].mac, sizeof(gL[gNL].mac), "%s", f[5]);
			gL[gNL].lsmc = f[6][0] == '1';
			gL[gNL].more = 1;
			gNL++;
		} else if (!strcmp(f[0], "P") && n >= 6 && gNOrd < MAXL) {   /* 26 Nov: maker, era, id, name, L / M, hint, year */
			int k = lapById(f[3]);
			if (k >= 0) {
				snprintf(gL[k].maker, sizeof(gL[k].maker), "%s", f[1]);
				snprintf(gL[k].era, sizeof(gL[k].era), "%s", f[2]);
				if (gL[k].more && n >= 7)
					snprintf(gL[k].hint, sizeof(gL[k].hint), "%s", f[6]);
				gL[k].year = n >= 8 ? atoi(f[7]) : 0;
				gOrd[gNOrd++] = k;
			}
		} else if (!strcmp(f[0], "SD") && n >= 3 && gNSd < MAXSD && !strncmp(f[1], "disk", 4)) {   /* sd7h */
			snprintf(gSd[gNSd].disk, sizeof(gSd[0].disk), "%s", f[1]);
			snprintf(gSd[gNSd].kind, sizeof(gSd[0].kind), "%s", f[2]);
			snprintf(gSd[gNSd].size, sizeof(gSd[0].size), "%s", n >= 4 ? f[3] : "");
			gNSd++;
		} else if (!strcmp(f[0], "D") && n >= 2) {
			snprintf(gDetected, sizeof(gDetected), "%s", f[1]);
			snprintf(gDetectWhy, sizeof(gDetectWhy), "%s", n >= 3 ? f[2] : "");
		} else if (!strcmp(f[0], "V") && n >= 4) {
			snprintf(gOsVer, sizeof(gOsVer), "%s", f[1]);
			gDarwin = atoi(f[2]);
			gModern = atoi(f[3]);
		} else if (!strcmp(f[0], "B"))
			gHaveRelease = 1;
		else if (!strcmp(f[0], "N") && n >= 2)      /* nvweb: nvProbe */
			gNvGpu = 1;
		else if (!strcmp(f[0], "K") && n >= 2) {      /* 2.9.8: Extras/machine-kind.sh: acer | pc | mac, what, why */
			snprintf(gMach, sizeof(gMach), "%s", f[1]);
			snprintf(gMachDesc, sizeof(gMachDesc), "%s", n >= 3 ? f[2] : "");
			snprintf(gMachWhy, sizeof(gMachWhy), "%s", n >= 4 ? f[3] : "");
		}
		else if ((!strcmp(f[0], "Q") || (!strcmp(f[0], "O") && f[1][0] != '/')) && n >= 8) {   /* devslots7e/qy7f: a device option (Q; O from older scripts) */
			if (gNDo < MAXDO) {
				snprintf(gDo[gNDo].lap, sizeof(gDo[0].lap), "%s", f[1]);
				snprintf(gDo[gNDo].slot, sizeof(gDo[0].slot), "%s", f[2]);
				snprintf(gDo[gNDo].title, sizeof(gDo[0].title), "%s", f[3]);
				snprintf(gDo[gNDo].opt, sizeof(gDo[0].opt), "%s", f[4]);
				snprintf(gDo[gNDo].label, sizeof(gDo[0].label), "%s", f[5]);
				enDash(gDo[gNDo].title, sizeof(gDo[0].title));
				enDash(gDo[gNDo].label, sizeof(gDo[0].label));
				gDo[gNDo].def = f[6][0] == '1';
				snprintf(gDo[gNDo].sup, sizeof(gDo[0].sup), "%s", f[7]);
				gNDo++;
			}
		} else if ((!strcmp(f[0], "Y") || !strcmp(f[0], "X")) && n == 3) {     /* devslots7e/qy7f: Y (X before) slot option, a card found here */
			if (gNDx < 16) {
				snprintf(gDx[gNDx].slot, sizeof(gDx[0].slot), "%s", f[1]);
				snprintf(gDx[gNDx].opt, sizeof(gDx[0].opt), "%s", f[2]);
				gNDx++;
			}
		}
		else if ((!strcmp(f[0], "O") || !strcmp(f[0], "U")) && n >= 3) {
			if (gNOS >= MAXO) {                    /* 2.9.9.9: never dropped silently */
				gNOSDropped++;
				continue;
			}
			memset(&gOS[gNOS], 0, sizeof(gOS[0]));
			if (f[0][0] == 'O') {                  /* O path version [build disk] */
				if (f[1][0] != '/')              /* qy7f: only a path is another system */
					continue;
				snprintf(gOS[gNOS].path, sizeof(gOS[0].path), "%s", f[1]);
				const char *b = strrchr(f[1], '/');
				snprintf(gOS[gNOS].name, sizeof(gOS[0].name), "%s", b ? b + 1 : f[1]);
				snprintf(gOS[gNOS].ver, sizeof(gOS[0].ver), "%s", f[2]);
				snprintf(gOS[gNOS].build, sizeof(gOS[0].build), "%s", n >= 4 ? f[3] : "");
				snprintf(gOS[gNOS].dev, sizeof(gOS[0].dev), "%s", n >= 5 ? f[4] : "");
			} else {                               /* U disk name [file system] */
				if (strncmp(f[1], "disk", 4))
					continue;
				snprintf(gOS[gNOS].dev, sizeof(gOS[0].dev), "%s", f[1]);
				snprintf(gOS[gNOS].name, sizeof(gOS[0].name), "%s", f[2][0] ? f[2] : f[1]);
				gOS[gNOS].unmounted = 1;
			}
			gNOS++;
		} else if (!strcmp(f[0], "C"))
			gContract = 1;
		else if (!strcmp(f[0], "X") && n >= 4 && gNSkip < MAXO) {   /* X name disk reason */
			snprintf(gSkip[gNSkip].name, sizeof(gSkip[0].name), "%s", f[1]);
			snprintf(gSkip[gNSkip].dev, sizeof(gSkip[0].dev), "%s", f[2]);
			snprintf(gSkip[gNSkip].why, sizeof(gSkip[0].why), "%s", f[3]);
			gNSkip++;
		}
	}
}
/* 2.8 (on request): the lists are made by a
   background shell (diskutil can take seconds); the 0.25 s timer picks the file up when it is complete */
static int gListing;                           /* 1 everything (start), 2 partitions only (Rescan) */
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
		snprintf(gRunDir, sizeof(gRunDir), "/tmp/acer-root-%u-efi-XXXXXX", getuid());
		if (!mkdtemp(gRunDir))
			gRunDir[0] = 0;
	}
	return gRunDir[0] ? gRunDir : "/var/empty";    /* nobody can write there; runRoot refuses */
}
static void runClean(void);
extern int system(const char *cmd);
extern int unlink(const char *path);
#include "../common/bg_sys7m.h"               /* ui7m-c5: launchers start on a worker thread */
static void listAsync(int what) {
	char q[1100], qf[300];
	static char cmd[12000];
	static int n;
	snprintf(gListFile, sizeof(gListFile), "%s/list-%d", runDir(), ++n);
	shq(gSrc, q, sizeof(q));
	shq(gListFile, qf, sizeof(qf));
	const char *one = "/usr/bin/env EFI5920G_LIST=%s /bin/bash ./install-efi.command 2>/dev/null; ";
	char parts[600] = "";
	const char *ws[4] = {"info", "releases", "laptops", "targets"};
	for (int i = what == 2 ? 3 : 0; i < 4; i++) {
		size_t l = strlen(parts);
		snprintf(parts + l, sizeof(parts) - l, one, ws[i]);
	}
	if (what != 2 && strlen(parts) + strlen(nvProbe()) < sizeof(parts))
		snprintf(parts + strlen(parts), sizeof(parts) - strlen(parts), "%s", nvProbe());
	/* the other installed systems. Mounted (O path version build disk): a volume with a SystemVersion and a Users folder,
	   not this one, not an installer / Time Machine / Recovery. 2.9.9.9: not mounted (U disk name file-system): every HFS+ /
	   HFSX / APFS partition with no mount point, found without root (diskutil list + diskutil info, text output, so 10.4 too);
	   the root run mounts it, checks it really is a system, and unmounts it again. Passed over with a reason (X name disk why):
	   FileVault locked, Time Machine (APFS role), installers. EFI, Recovery, Boot Camp / FAT / NTFS, APFS Preboot / VM / Update /
	   Data roles are left out silently (the Data volume is found again for its system by the run). */
	const char *sys =
		"for v in /Volumes/*; do s=\"$v/System/Library/CoreServices/SystemVersion\"; [ -f \"$s.plist\" ] || continue; "
		"[ \"$v\" -ef / ] && continue; [ -d \"$v/System/Installation\" ] && continue; [ -e \"$v/.IAPhysicalMedia\" ] && continue; "
		"[ -d \"$v/Backups.backupdb\" ] && continue; [ -d \"$v/com.apple.recovery.boot\" ] && continue; "
		"[ -d \"$v/Users\" ] || [ -d \"$v/System/Volumes/Data\" ] || continue; "
		"for a in \"$v\"/Install*OS*.app; do [ -d \"$a\" ] && continue 2; done; "
		"d=$(diskutil info \"$v\" 2>/dev/null | sed -n 's/^ *Device Identifier: *//p'); "
		"printf 'O\\t%s\\t%s\\t%s\\t%s\\n' \"$v\" \"$(defaults read \"$s\" ProductVersion 2>/dev/null)\" \"$(defaults read \"$s\" ProductBuildVersion 2>/dev/null)\" \"$d\"; done; "
		"r=$(diskutil apfs list 2>/dev/null | sed -n 's/.*(Role): *\\(disk[0-9s]*\\) (\\(.*\\)).*/\\1 \\2/p'); "
		"md=\"$(diskutil info / 2>/dev/null | sed -n 's/^ *Device Identifier: *//p') $(mount 2>/dev/null | sed -n 's;^/dev/\\(disk[0-9s]*\\) on .*;\\1;p')\"; "
		"rg=; [ -d /System/Volumes/Data ] && rg=$(diskutil info /System/Volumes/Data 2>/dev/null | sed -n 's/^ *APFS Volume Group: *\\([-0-9A-Fa-f]*\\).*/\\1/p'); "
		"grep -q 'EFI5920G_TARGET_CONTRACT=2' Extras/install-acer-extras.command 2>/dev/null && printf 'C\\t2\\n'; "
		"for d in $(diskutil list 2>/dev/null | awk '$NF ~ /^disk[0-9]+s?[0-9]*$/ {print $NF}'); do "
		"i=$(diskutil info \"$d\" 2>/dev/null | awk '{ p = index($0, \":\"); if (!p) next; k = substr($0, 1, p - 1); w = substr($0, p + 1); sub(/^ +/, \"\", k); sub(/^ +/, \"\", w); sub(/ +$/, \"\", w); gsub(/\\|/, \"/\", w); if (k == \"Mount Point\") m = w; else if (k == \"Volume Name\") n = w; else if (k == \"File System Personality\" || k == \"File System\" || k == \"Type (Bundle)\") { if (f == \"\") f = w } else if (k == \"Partition Type\") t = w; else if (k == \"Protocol\") q = w; else if (k == \"Locked\" || k == \"LV Status\") l = l \" \" w; else if (k == \"APFS Volume Group\") g = w } END { printf \"%s|%s|%s|%s|%s|%s|%s\", m, f, t, q, l, n, g }'); "
		"o=$IFS; IFS=\"|\"; set -f; set -- $i; set +f; IFS=$o; n=${6:-$d}; "
		"case \"$d\" in disk*s*s*) continue;; esac; "   /* shots7f I02: an APFS snapshot (disk3s1s1) is not a system */
		"case \"$1\" in /*) continue;; esac; "
		"case \" $md \" in *\" ${d}s\"[0-9]*) continue;; esac; "
		"g=${7%% *}; [ -n \"$g\" ] && [ \"$g\" = \"$rg\" ] && continue; "
		"kv=$(uname -r | cut -d. -f1); xw=; case \"$3\" in Apple_APFS|7C3457EF-0000-11AA-*) [ $kv -lt 17 ] && xw=\"APFS: only macOS 10.13 or later can set it up\";; "   /* deploy1 */
		"Apple_CoreStorage|53746F72-6167-11AA-*) [ $kv -lt 11 ] && xw=\"Core Storage: only Mac OS X 10.7 or later can set it up\";; esac; "
		"[ -n \"$xw\" ] && { printf 'X\\t%s\\t%s\\t%s\\n' \"$n\" \"$d\" \"$xw\"; continue; }; "
		"case \"$2\" in *[Hh][Ff][Ss]*|*[Aa][Pp][Ff][Ss]*|*\"Mac OS Extended\"*) ;; *) continue;; esac; "
		"case \"$3\" in Apple_Boot|EFI|*Recovery*|Apple_KernelCoreDump|Apple_APFS|Apple_CoreStorage) continue;; esac; "
		"case \"$4\" in *\"Disk Image\"*|*Virtual*) continue;; esac; "
		"case \" $(echo \"$r\" | awk -v d=\"$d\" '$1 == d {print $2}') \" in *\" Preboot \"*|*\" iSCPreboot \"*|*\" Recovery \"*|*\" VM \"*|*\" Update \"*|*\" Data \"*|*\" Hardware \"*|*\" xART \"*|*\" Prelogin \"*|*\" Baseband \"*|*\" Installer \"*) continue;; "
		"*\" Backup \"*) printf 'X\\t%s\\t%s\\t%s\\n' \"$n\" \"$d\" \"a Time Machine backup\"; continue;; esac; "
		"case \"$n\" in \"Recovery HD\"|\"Boot OS X\"|EFI|Preboot|VM|Update) continue;; "
		"\"Install \"*|*\"Install DVD\"*|*\"Base System\"*|*Installer*) printf 'X\\t%s\\t%s\\t%s\\n' \"$n\" \"$d\" \"a Mac OS X installer\"; continue;; esac; "
		"case \"$5\" in *Yes*|*Locked*) printf 'X\\t%s\\t%s\\t%s\\n' \"$n\" \"$d\" \"locked by FileVault: unlock it in Disk Utility (Mount, enter its password), then Rescan\"; continue;; esac; "
		"if [ -n \"$g\" ]; then case \" $sg \" in *\" $g \"*) continue;; esac; sg=\"$sg $g\"; fi; "   /* shots7f I02: one per volume group */
		"printf 'U\\t%s\\t%s\\t%s\\n' \"$d\" \"$n\" \"$2\"; done; ";
	/* 2.9.8: which machine this is (the extras installer's own answer; a subshell, so its names stay there) */
	const char *kind = what == 2 ? "" : "[ -f Extras/machine-kind.sh ] && ( TOP=.; . ./Extras/machine-kind.sh; "
		"printf 'K\\t%s\\t%s\\t%s\\n' \"$MACHINE\" \"$MACHINE_DESC\" \"$MACHINE_WHY\" ); ";
	snprintf(cmd, sizeof(cmd), "( cd %s && { %s%s%s%s} > %s.part; mv %s.part %s ) > /dev/null 2>&1 < /dev/null &", q, parts, kind,
		sys, SD_SH, qf, qf, qf);                     /* sd7h: + the SD cards */
	gListing = what;
	if (gPartInfo && gNT == 0)                 /* UI round 3: the window is refreshed before the look starts */
		m1(gPartInfo, "setStringValue:", ns(""));
	bgSys(cmd);                                     /* ui7m-c5: the shell starts on a worker thread */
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
#if defined(__arm64__) || defined(__aarch64__)
#define UI_RIGHT 2L
#else
#define UI_RIGHT 1L
#endif
/* acer-mac-ui-design: form labels end with a colon and are right-aligned against their controls */
static const char *wifiText(const char *t) { static char b[400]; return mon_wifi_text(t, b, sizeof(b), gDarwin); }   /* airport7d */
static id rowLabel(CGFloat y, const char *text) {
	char b[96];
	snprintf(b, sizeof(b), "%s:", text);
	id t = label(R(LX - 12, y + 4, LW + 4, 17), b, 12.0, 0, grey(0.0));   /* airport7d: right-aligned, room for "AirPort and Sound:" */
	((void (*)(id, SEL, long))objc_msgSend)(t, S("setAlignment:"), UI_RIGHT);
	return t;
}
static id button(NSRect r, const char *title, const char *action, long type) {
	id b = mRect(m0(C("NSButton"), "alloc"), "initWithFrame:", r);
	m1(b, "setTitle:", ns(title));
	m1(b, "setFont:", font(type >= 0 ? 12.0 : 13.0, 0));
	if (type >= 0)
		mLong(b, "setButtonType:", type);          /* 3 switch (checkbox), 4 radio */
	else
		mLong(b, "setBezelStyle:", 1);             /* rounded push button */
	m1(b, "setTarget:", gTarget);
	mSel(b, "setAction:", S(action));
	m1(gView, "addSubview:", b);
	m0(b, "release");
	return b;
}
/* acer-esc1: Escape does what Done/Close does (an invisible twin button holds the second key equivalent) */
static void escTwin(id view, id b, const char *action) {   /* r1: action = b's own */
	if (!view || !b)
		return;
	id t = mRect(m0(C("NSButton"), "alloc"), "initWithFrame:", R(0, 0, 0, 0));
	mBool(t, "setTransparent:", 1);
	mBool(t, "setRefusesFirstResponder:", 1);
	m1(t, "setTarget:", m0(b, "target"));
	((void (*)(id, SEL, SEL))objc_msgSend)(t, S("setAction:"), S(action));
	m1(t, "setKeyEquivalent:", ns("\x1b"));
	m1(view, "addSubview:", t);
	m0(t, "release");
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
/* UI round 2: an item added through the pop-up's menu. NSPopUpButton's own addItemWithTitle: first removes an item with
   the same title, which would shift every later item against the arrays that go by position (two sticks of one name,
   a card named like the laptop's own graphics). The first item is selected as addItemWithTitle: did. */
static void addItem(id p, const char *title) {
	((id (*)(id, SEL, id, SEL, id))objc_msgSend)(m0(p, "menu"), S("addItemWithTitle:action:keyEquivalent:"), ns(title),
		(SEL)0, ns(""));
	if (mGetLong(p, "indexOfSelectedItem") < 0)
		mLong(p, "selectItemAtIndex:", 0);
}
/* fit7b: a hairline across the card between two groups of rows (NSBoxSeparator, drawn by every OS from 10.4) */
static void cardRule(CGFloat y) {
	id b = mRect(m0(C("NSBox"), "alloc"), "initWithFrame:", R(LX - 6, y, W - 2 * LX + 12, 1));
	mLong(b, "setBoxType:", 2);
	mLong(b, "setTitlePosition:", 0);
	m1(gView, "addSubview:", b);
	m0(b, "release");
}
/* a card: the pane's look (rounded, lightly filled, a hairline) with a bold heading above it */
static void card(CGFloat y, CGFloat h, const char *title) {
	if (title)                                     /* fit7b: NULL = no heading, the box starts at y */
		label(R(20, y, W - 40, 18), title, 12.5, 1, grey(0.20));
	id b = mRect(m0(C("NSBox"), "alloc"), "initWithFrame:", R(20, title ? y + 20 : y, W - 40, h));
	gCardBox = b;                                  /* devslots7e: it grows with the device rows */
	if (!((BOOL (*)(id, SEL, SEL))objc_msgSend)(b, S("respondsToSelector:"), S("setFillColor:"))) {   /* sel-os: 10.5 (the custom NSBox) */
		mLong(b, "setTitlePosition:", 0);          /* 27 Nov: 10.4 has no custom box: a plain grouped box */
		((void (*)(id, SEL, id, long, id))objc_msgSend)(gView, S("addSubview:positioned:relativeTo:"), b, -1L, (id)0);
		m0(b, "release");
		return;
	}
	mLong(b, "setBoxType:", 4);                    /* NSBoxCustom */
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
static void setText(id f, const char *t) {
	m1(f, "setStringValue:", ns(t));
	if (f && f == gRelInfo && gRelY > 0) {         /* shots7f I12: a one-line note sits mid-way in its two-line room */
		NSSize ts = ((NSSize (*)(id, SEL, NSRect))objc_msgSend)(m0(f, "cell"), S("cellSizeForBounds:"), R(0, 0, CW, 2000));
		CGFloat h = ts.height > 0 && ts.height < gRelRoom ? ts.height : gRelRoom;
		((void (*)(id, SEL, NSRect))objc_msgSend)(f, S("setFrame:"), R(CX + 2, gRelY + 28 + (gRelRoom - h) / 2, CW, h));
	}
}
static void say(const char *t) { setText(gStatus, t); }

static id gTextAttrs;
static id textAttrs(void) {
	if (!gTextAttrs) {
		id keys[2] = {ns("NSFont"), ns("NSColor")};        /* NSFontAttributeName, NSForegroundColorAttributeName */
		id vals[2] = {mFloat(C("NSFont"), "userFixedPitchFontOfSize:", 11.0), grey(0.10)};   /* 2.9.8: 11 in its own window */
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
	mBool(gBar, "setHidden:", !busy && pct <= 0);  /* shots7f I09: no lone dot at 0 % while nothing runs */
	mBool(gBar, "setIndeterminate:", busy);
	if (busy)
		m1(gBar, "startAnimation:", (id)0);
	else {
		m1(gBar, "stopAnimation:", (id)0);
		mDouble(gBar, "setDoubleValue:", pct);
	}
}

/* ---- the choices ---- */
static int selIndex(id p) { return (int)mGetLong(p, "indexOfSelectedItem"); }   /* sel-ok: every caller passes a popup() NSPopUpButton (gPart, gRel, gLap, gMaker, gBuild, gHw[], gLeo, gBios, gModel, gEra, gSerial, gCfPop, gCfKindPop) or the sender of hwPicked:, which only gHw[] pop-ups send */
static int curT(void) { int i = selIndex(gPart); return i >= 0 && i < gNT ? i : -1; }
static int curR(void) { int i = selIndex(gRel); return i >= 0 && i < gNR && (gRelAll || !gRelMain || i < gRelMain) ? i : -1; }
static int gLapMap[MAXL], gNLap;               /* 26 Nov: item i of the model popup = gL[gLapMap[i]] */
static int curL(void) { int i = selIndex(gLap); return i >= 0 && i < gNLap ? gLapMap[i] : -1; }
/* Mac (No OpenCore): the last item of the maker pop-up (gMacIdx, -1 before the list is in). A real Mac starts macOS by
   itself: only the extras go on it (the Extras sheet's Install Extras Now), never an EFI, a partition or boot code. */
static int gMacIdx = -1, gMacSaid;              /* gMacSaid: the status line is the Mac (No OpenCore) one */
static int gExAfter;                           /* defined with the extras below */
static int macMode(void) { return gMacIdx >= 0 && selIndex(gMaker) == gMacIdx; }
static const char kWithExTip[] = "After a good install, also adds the menu bar app, the pane and the laptop fixes.";   /* its tooltip outside it */
static int isMore(int l) { return l >= 0 && gL[l].more; }
/* 2.9.9.11: partition t is on the disk this computer starts from */
static int onSysDisk(int t) {
	return t >= 0 && gSysDisk[0] && !strncmp(gT[t].id, gSysDisk, strlen(gSysDisk)) && gT[t].id[strlen(gSysDisk)] == 's';
}
/* 2.9.9.11 (the installer's config went on an Inspiron's own disk): internal unless the script said external (it says
   internal when diskutil does not say), and always on the startup disk. The installer start-up never goes on one. */
static int isInternal(int t) { return t >= 0 && ((strcmp(gT[t].place, "external") && sdOf(t) < 0) || onSysDisk(t)); }   /* sd7h: a card in a built-in reader is not */
static const char *kInternalNo = "Only for a USB stick or external disk that holds an installer. For this disk, choose Installed system.";
static int gBusy;
static int exCustom(void);
static int exMaskNow(void);
static void logShow(int on);                 /* 2.9.8 */
static NSRect visible(void);
static void refreshChoices(void);
static int wantDump(void) { return selIndex(gBuild) == (gHaveRelease ? 2 : 1); }

/* 2.9.4 (on request): each choice is one of the laptop's pre-built variant configs (install-efi
   EFI5920G_PRESET_VARIANT), so one at a time - picking one resets the other two. */
static struct { const char *suf, *title; int grp; } gVar[] = {   /* devslots7e: + 4 spare entries (not const) */
	{"x3100-duallink", "GMA X3100, Dual-Link", 0}, {"gpu-noinject", "GeForce, Apple\xE2\x80\x99s Defaults", 0},
	{"bcm4312", "Wi-Fi: DW1395 / 1397 (BCM4312)", 1}, {"dw1395", "Wi-Fi: DW1395 Card (BCM4315)", 1},
	{"applealc", "Sound: AppleALC", 2}, {"native-applehda", "Sound: Native AppleHDA", 2}, {"voodoohda-108", "Sound: VoodooHDA 10.8+", 2},
	{"", "", -1}, {"", "", -1}, {"", "", -1}, {"", "", -1},   /* devslots7e: names of a V list this app has no title for */
};   /* 2.9.4 (owner): cool mode is the pane's switch, not an install choice; the picker-input tests are USB Installer
       Maker's (they are for a stick); the third menu is Sound only */
#define NVAR ((int)(sizeof(gVar) / sizeof(gVar[0])))
#define MAXCARD 64
static int gHwIdx[3][NVAR + 8 + MAXCARD + 1];      /* menu item k (from 1) of popup g -> gVar index, -(1 + laptop), or CARD0 + card */
#define CARD0 1000
static char gCard[MAXCARD][32];                /* 26 Nov: the cards of the chosen laptop (LAPTOPS/gpu-cards/fit.txt) */
static int isVar(int x) { return x >= 0 && x < CARD0; }
static int isSibling(int a, int b) {           /* the same laptop with another GPU: <id> / <id>-ati, and a5920g / a5920 */
	char x[48], y[48];
	if (gL[a].more || gL[b].more) return 0;    /* 26 Nov: a ready EFI has no GPU siblings */
	snprintf(x, sizeof(x), "%s", gL[a].id); snprintf(y, sizeof(y), "%s", gL[b].id);
	char *p;
	if ((p = strstr(x, "-ati")) && !p[4]) *p = 0;
	if ((p = strstr(y, "-ati")) && !p[4]) *p = 0;
	if (!strcmp(x, "a5920")) snprintf(x, sizeof(x), "a5920g");
	if (!strcmp(y, "a5920")) snprintf(y, sizeof(y), "a5920g");
	return a != b && !strcmp(x, y);
}
static void gpuName(int l, char *out, size_t n) {      /* the hint up to its first ':' or ';' */
	size_t i = 0;
	for (; gL[l].hint[i] && gL[l].hint[i] != ':' && gL[l].hint[i] != ';' && i + 1 < n && i < 40; i++) out[i] = gL[l].hint[i];
	out[i] = 0;
}
static int hasWord(const char *list, const char *w) {
	size_t n = strlen(w);
	for (const char *p = list; (p = strstr(p, w)); p += n)
		if ((p == list || p[-1] == ' ') && (p[n] == 0 || p[n] == ' ')) return 1;
	return 0;
}
/* devslots7e: the variant list (EFI5920G_LIST=variants, install-efi 9c65287f, contract "Variant list"). For the laptop
   picked and the Startup build: V lines (release, kind, variants), asked for in the background like the Other Setup
   list (a shell writes /tmp/acer-efi-var-*, the 0.25 s tick: picks it up), again when the laptop or the build changes.
   Where the script printed them, Graphics and Sound offer exactly the names listed for the release, kind and Mac model
   picked, and the pop-ups combine only into a listed name ('+' combinations as listed); the Wi-Fi names (dw1395,
   bcm4312) only for a laptop with no Wi-Fi slot (its wifi slot replaces them). A name this app has no title for goes
   to Graphics. The script is asked only when it knows "variantfile" (the same contract), so an older one is never run
   with an unknown list name; then (and until the list is in) the R / L lines decide as before. */
#define MAXVL 96
#define DEV_SPARE 4
static struct { char rel[20], kind[24], vars[200]; } gVl[MAXVL];
static int gNVl, gVlLoading, gHwDirty;
static char gVlLap[48], gVlBuild[8], gVlFile[256], gVxName[DEV_SPARE][40], gVxTitle[DEV_SPARE][64];
static int kindSel(void);
static const char *cfBuild(void);
static size_t devSpan(const char *p, const char *stop) {   /* the characters before the first of stop */
	size_t n = 0;
	while (p[n] && !strchr(stop, p[n]))
		n++;
	return n;
}
static void vlAsync(int l) {
	static int n;
	static char cmd[2600];
	char q[1100], qf[300], ql[100];
	char want[300];
	if (gVlLoading) {                              /* a list asked for before: its job drops its file when the marker is gone */
		snprintf(want, sizeof(want), "%s.want", gVlFile);
		unlink(want);
		unlink(gVlFile);                           /* and its file, if it came in before the tick */
	}
	snprintf(gVlLap, sizeof(gVlLap), "%s", gL[l].id);
	snprintf(gVlBuild, sizeof(gVlBuild), "%s", cfBuild());
	gNVl = 0;
	snprintf(gVlFile, sizeof(gVlFile), "%s/var-%d", runDir(), ++n);
	shq(gSrc, q, sizeof(q));
	shq(gVlFile, qf, sizeof(qf));
	shq(gL[l].id, ql, sizeof(ql));
	snprintf(cmd, sizeof(cmd), "( cd %s && { grep -q variantfile ./install-efi.command 2>/dev/null && /usr/bin/env "
		"EFI5920G_LIST=variants EFI5920G_PRESET_LAPTOP=%s EFI5920G_PRESET_BUILD=%s /bin/bash ./install-efi.command 2>/dev/null; } "
		"> %s.part; mv -f %s.part %s; if [ -e %s.want ]; then rm -f %s.want; else rm -f %s; fi ) > /dev/null 2>&1 < /dev/null &",
		q, ql, gVlBuild, qf, qf, qf, qf, qf, qf);   /* devslots7f: moved first, then dropped when no longer wanted (an app that
		                                             gave the list up between the test and the move left the file behind) */
	snprintf(want, sizeof(want), "%s.want", gVlFile);
	{ FILE *wf = fopen(want, "w"); if (wf) fclose(wf); }   /* this request is wanted (before its job starts) */
	gVlLoading = 1;
	bgSys(cmd);                                     /* ui7m-c5: the shell starts on a worker thread */
}
static void vlDone(void) {
	FILE *f = fopen(gVlFile, "r");
	char line[600], *fl[6];
	gVlLoading = 0;
	gNVl = 0;
	if (f) {
		while (fgets(line, sizeof(line), f)) {
			int n = split(line, fl, 6);
			if (n < 4 || strcmp(fl[0], "V") || strcmp(fl[1], gVlLap) || gNVl >= MAXVL)
				continue;
			snprintf(gVl[gNVl].rel, sizeof(gVl[0].rel), "%s", fl[2]);
			snprintf(gVl[gNVl].kind, sizeof(gVl[0].kind), "%s", fl[3]);
			snprintf(gVl[gNVl].vars, sizeof(gVl[0].vars), "%s", n >= 5 ? fl[4] : "");
			gNVl++;
		}
		fclose(f);
	}
	unlink(gVlFile);
	{ char want[300]; snprintf(want, sizeof(want), "%s.want", gVlFile); unlink(want); }
	gHwDirty = 1;                                  /* the pop-ups again, with the list */
	refreshChoices();
}
static const char *mac51(int l) {                  /* the Mac in the mbp51 configs: the 8730G's is the 17-inch */
	return l >= 0 && !strncmp(gL[l].id, "a8730g", 6) ? "MacBookPro5,2" : "MacBookPro5,1";
}
static const char *vlKind(void) {                  /* the V line's kind: the kind picked, mbp51- for MacBookPro5,1 */
	static char b[32];
	int k = kindSel(), m = selIndex(gModel), r = curR(), l = curL();
	int m51 = m == 2 || (m == 0 && l >= 0 && !strcmp(gL[l].model, "51") && r >= 0 && gRl[r].mbp51);
	snprintf(b, sizeof(b), "%s%s", m51 ? "mbp51-" : "", k == 1 ? "installer" : k == 2 ? "installed-mkext" : "installed");
	return b;
}
static const char *devVl(int l) {                  /* the names listed for the release, kind and model; 0: no V lines */
	int r = curR();
	if (l < 0 || gL[l].more || gVlLoading || !gNVl || strcmp(gVlLap, gL[l].id) || strcmp(gVlBuild, cfBuild()))
		return 0;
	const char *k = vlKind();
	for (int i = 0; r >= 0 && i < gNVl; i++)
		if (!strcmp(gVl[i].rel, gRl[r].rel) && !strcmp(gVl[i].kind, k))
			return gVl[i].vars;
	return "";                                     /* no config of that kind for that release: Standard only */
}
static const char *devParts(const char *v) {       /* "a b+c" -> "a b c" */
	static char b[240];
	snprintf(b, sizeof(b), "%s", v);
	for (char *p = b; *p; p++)
		if (*p == '+')
			*p = ' ';
	return b;
}
static void devSpare(const char *parts) {          /* a listed name with no title here: a spare entry, in Graphics */
	char w[48];
	for (const char *p = parts; *p; ) {
		while (*p == ' ')
			p++;
		size_t n = devSpan(p, " ");
		if (!n || n >= sizeof(w))
			break;
		snprintf(w, sizeof(w), "%.*s", (int)n, p);
		p += n;
		int known = 0, fr = -1;
		for (int i = 0; i < NVAR; i++) {
			if (!strcmp(gVar[i].suf, w))
				known = 1;
			if (gVar[i].grp < 0 && fr < 0)
				fr = i;
		}
		if (known || fr < 0)
			continue;
		int j = fr - (NVAR - DEV_SPARE);
		snprintf(gVxName[j], sizeof(gVxName[0]), "%s", w);
		if (!strcmp(w, "oclp-rootpatch"))
			snprintf(gVxTitle[j], sizeof(gVxTitle[0]), "OCLP Root Patch");
		else {                                     /* its words, each with a capital */
			for (size_t i = 0; w[i] && i + 1 < sizeof(gVxTitle[0]); i++)
				gVxTitle[j][i] = w[i] == '-' ? ' ' : (i == 0 || w[i - 1] == '-') && w[i] >= 'a' && w[i] <= 'z' ? w[i] - 32 : w[i];
			gVxTitle[j][strlen(w) < sizeof(gVxTitle[0]) ? strlen(w) : sizeof(gVxTitle[0]) - 1] = 0;
		}
		gVar[fr].suf = gVxName[j];
		gVar[fr].title = gVxTitle[j];
		gVar[fr].grp = 0;
	}
}
/* vram1: the Memory pop-up. The sizes of the card picked; with the laptop's own graphics picked, those of the
   card its hint names, or of a slug that isn't in the card list (the own card is not always there). Hidden when there
   are none. The choice goes out as EFI5920G_PRESET_GPU=<slug>@<MB>; Automatic sends what was sent before. */
static id gMem;
#define MAXMEM 12
static int gMemMB[MAXMEM], gNMem;
static char gMemSlug[32];
static int memPlain(const char *cards, const char *slug, size_t n, char *name, size_t nn) {   /* the name in the card list */
	for (const char *p = cards; *p; ) {
		const char *c = strchr(p, ':'), *e = strchr(p, ';');
		if (!e) e = p + strlen(p);
		if (c && c < e && (size_t)(c - p) == n && !strncmp(p, slug, n)) {
			snprintf(name, nn, "%.*s", (int)(e - c - 1), c + 1);
			return 1;
		}
		p = *e ? e + 1 : e;
	}
	return 0;
}
static void memFill(int l) {
	static char was[120];
	char slug[32] = "", key[120], nm[64], own[48];
	const char *cards = l >= 0 && !isMore(l) ? gL[l].cards : "", *mem = l >= 0 && !isMore(l) ? gL[l].mem : "", *at = 0;
	int si = selIndex(gHw[0]), sel = 0;
	size_t n = 0, best = 0;
	if (!gMem)
		return;
	if (l >= 0)
		gpuName(l, own, sizeof(own));
	for (const char *p = mem; *p; ) {
		const char *c = strchr(p, ':'), *e = strchr(p, ';');
		if (!e) e = p + strlen(p);
		if (c && c < e && c - p < 32) {
			size_t w = 0, k = (size_t)(c - p);
			if (si > 0) {
				const char *g = gHwIdx[0][si - 1] >= CARD0 ? gCard[gHwIdx[0][si - 1] - CARD0] : "";
				w = strlen(g) == k && !strncmp(g, p, k);
			} else
				w = !memPlain(cards, p, k, nm, sizeof(nm)) ? 1000 : strstr(own, nm) ? strlen(nm) : 0;
			if (w > best) {
				best = w;
				at = c + 1;
				snprintf(slug, sizeof(slug), "%.*s", (int)k, p);
			}
		}
		p = *e ? e + 1 : e;
	}
	snprintf(key, sizeof(key), "%s %s %d", l >= 0 ? gL[l].id : "", slug, (int)strlen(mem));
	if (!strcmp(key, was))
		return;                                    /* the size picked stays */
	snprintf(was, sizeof(was), "%s", key);
	snprintf(gMemSlug, sizeof(gMemSlug), "%s", slug);
	gNMem = 0;
	m0(gMem, "removeAllItems");
	addItem(gMem, "Automatic");
	n = strlen(slug);
	while (at && *at && *at != ';' && gNMem < MAXMEM) {
		int mb = atoi(at);
		if (mb > 0) {
			char t[24];
			if (mb >= 1024 && mb % 1024 == 0) snprintf(t, sizeof(t), "%d GB", mb / 1024);
			else if (mb > 1024 && mb % 512 == 0) snprintf(t, sizeof(t), "%d.5 GB", mb / 1024);
			else snprintf(t, sizeof(t), "%d MB", mb);
			addItem(gMem, t);
			gMemMB[gNMem++] = mb;
			for (int x = 0; gDetected[0] && !strcmp(gDetected, gL[l].id) && x < gNDx; x++)   /* the card found here, with its size */
				if (!strcmp(gDx[x].slot, "gpu") && !strncmp(gDx[x].opt, slug, n) && gDx[x].opt[n] == '@' && atoi(gDx[x].opt + n + 1) == mb)
					sel = gNMem;
		}
		while (*at >= '0' && *at <= '9') at++;
		if (*at != ',') break;
		at++;
	}
	mLong(gMem, "selectItemAtIndex:", sel);
}
static void fillHw(int l, int installer) {
	static const char *none[3] = {"Standard", "Wi-Fi: Standard", "Sound: Standard"};
	const char *list = l < 0 ? "" : installer ? gL[l].vst : gL[l].vin;
	{   /* alt7e (contract 1530d): the 5920G's own tree offers the variants the release's R line names (its 6th field,
	       files that exist for that release); a 5-field line (an older install-efi.command) keeps the laptop's list */
		int rr = curR();
		if (l >= 0 && !gL[l].more && !strcmp(gL[l].id, "a5920g") && rr >= 0 && gRl[rr].hasVars)
			list = gRl[rr].vars;
	}
	const char *vl = devVl(l);                     /* devslots7e: the V list where the script printed one */
	if (vl) {
		devSpare(devParts(vl));
		list = devParts(vl);
	}
	gAdvHw0 = 0;                                   /* r1: the Graphics item picked with nothing chosen (set below for a card found here) */
	if (isMore(l)) {                               /* 26 Nov: a ready EFI: its hardware is set in it */
		static const char *its[3] = {"Its Own", "Wi-Fi: Its Own", "Sound: Its Own"};
		for (int g = 0; g < 3; g++) {
			m0(gHw[g], "removeAllItems");
			addItem(gHw[g], wifiText(its[g]));
		}
		return;
	}
	for (int g = 0; g < 3; g++) {
		char was[64] = "";
		int si = selIndex(gHw[g]);
		if (si > 0 && isVar(gHwIdx[g][si - 1])) snprintf(was, sizeof(was), "%s", gVar[gHwIdx[g][si - 1]].suf);
		else if (si > 0 && gHwIdx[g][si - 1] >= CARD0) snprintf(was, sizeof(was), "card:%s", gCard[gHwIdx[g][si - 1] - CARD0]);
		m0(gHw[g], "removeAllItems");
		addItem(gHw[g], wifiText(none[g]));
		int k = 0, sel = 0;
		if (g == 0 && l >= 0) {                    /* 2.9.4: this laptop's GPU first, then the same laptop with another */
			char nm[48], t[64];
			gpuName(l, nm, sizeof(nm));
			snprintf(t, sizeof(t), "%s", nm);
			m0(gHw[0], "removeAllItems");
			addItem(gHw[0], t);
			for (int j = 0; j < gNL; j++)
				if (isSibling(l, j) && !(gL[l].cards[0] && gL[j].cards[0])) {   /* 26 Nov: a card list covers the other GPUs */
					gpuName(j, nm, sizeof(nm));
					snprintf(t, sizeof(t), "Other Model: %s", nm);   /* another model of this laptop */
					addItem(gHw[0], t);
					gHwIdx[0][k++] = -(1 + j);
				}
			const char *xg = 0, *xb = 0;           /* ui7l devopts-5: the card found here (X gpu <slug>) */
			for (int x = 0; gDetected[0] && !strcmp(gDetected, gL[l].id) && x < gNDx; x++)
				if (!strcmp(gDx[x].slot, "gpu"))
					xb = gDx[x].opt;
			char xs[32];
			if (xb) {                              /* vram1: a size after @ is for memFill */
				snprintf(xs, sizeof(xs), "%s", xb);
				if (strchr(xs, '@')) *strchr(xs, '@') = 0;
				xb = xs;
			}
			if (!was[0])                           /* r1: xb is the card found whatever is picked now (gAdvHw0) */
				xg = xb;
			int nc = 0;                            /* 26 Nov: every card this laptop can carry */
			for (const char *p = gL[l].cards; *p && nc < MAXCARD; ) {
				const char *c = strchr(p, ':'), *e = strchr(p, ';');
				if (!e) e = p + strlen(p);
				if (c && c < e && c - p < 32) {
					snprintf(gCard[nc], sizeof(gCard[nc]), "%.*s", (int)(c - p), p);
					const char *nm1 = strncmp(c + 1, "Mobility ", 9) ? c + 1 : c + 10;   /* vram1: the narrower menu still shows the XT */
					snprintf(t, sizeof(t), "Other Card: %.*s", (int)(e - nm1), nm1);
					addItem(gHw[0], t);
					gHwIdx[0][k++] = CARD0 + nc;
					char w[40];
					snprintf(w, sizeof(w), "card:%s", gCard[nc]);
					if (!strcmp(was, w) || (xg && !strcmp(xg, gCard[nc]))) sel = k;
					if (xb && !strcmp(xb, gCard[nc])) gAdvHw0 = k;
					nc++;
				}
				p = *e ? e + 1 : e;
			}
		}
		for (int i = 0; i < NVAR; i++)
			if (gVar[i].grp == g && hasWord(list, gVar[i].suf) && !(g == 1 && devHas(l)) &&   /* devslots7e: the wifi slot instead */
			    (vl || i < NVAR - DEV_SPARE)) {
				addItem(gHw[g], wifiText(gVar[i].title));
				gHwIdx[g][k++] = i;
				if (!strcmp(was, gVar[i].suf)) sel = k;
			}
		mLong(gHw[g], "selectItemAtIndex:", sel);
		mBool(gHw[g], "setEnabled:", k > 0);
	}
}
static const char *hwSuffix(void) {             /* 2.9.4: the chosen parts joined in menu order: "gpu-noinject+bcm4312" */
	static char b[96];
	b[0] = 0;
	for (int g = 0; g < 3; g++) {
		int si = selIndex(gHw[g]);
		if (si > 0 && isVar(gHwIdx[g][si - 1])) {
			size_t k = strlen(b);
			snprintf(b + k, sizeof(b) - k, "%s%s", k ? "+" : "", gVar[gHwIdx[g][si - 1]].suf);
		}
	}
	return b[0] ? b : 0;
}
/* devslots7e: with a V list the three pop-ups make one listed name. g = the pop-up just picked (-1: refilled): the
   others go back to Standard, or to the rest of the first listed combination that has the name picked */
static int devSame(const char *a, size_t na, const char *b) {   /* the same '+' set */
	int ca = 0, cb = 0;
	for (const char *p = a; p < a + na; ) {
		size_t n = devSpan(p, "+ ");
		if (n > (size_t)(a + na - p))
			n = (size_t)(a + na - p);
		int hit = 0;
		for (const char *q = b; *q; ) {
			size_t m = devSpan(q, "+");
			if (m == n && !strncmp(p, q, n))
				hit = 1;
			q += m;
			if (*q)
				q++;
		}
		if (!hit)
			return 0;
		ca++;
		p += n;
		if (p < a + na)
			p++;
	}
	for (const char *q = b; *q; q++)
		cb += *q == '+';
	return ca == cb + 1;
}
static int devVlOk(const char *v, const char *suf) {
	if (!suf)
		return 1;                                  /* Standard: always */
	for (const char *p = v; *p; ) {
		while (*p == ' ')
			p++;
		size_t n = devSpan(p, " ");
		if (n && devSame(p, n, suf))
			return 1;
		p += n;
	}
	return 0;
}
static void devHwSel(int h, const char *tok, size_t n) {   /* pop-up h: the item that is a part of tok, else Standard */
	int si = selIndex(gHw[h]), to = 0;
	if (si > 0 && !isVar(gHwIdx[h][si - 1]))
		return;                                    /* a card fitted or another model stays */
	long items = mGetLong(gHw[h], "numberOfItems");
	for (int k = 1; tok && k < items; k++) {
		int x = gHwIdx[h][k - 1];
		if (!isVar(x))
			continue;
		size_t m = strlen(gVar[x].suf);
		for (const char *p = tok; p < tok + n; ) {
			size_t e = devSpan(p, "+ ");
			if (e == m && !strncmp(p, gVar[x].suf, m))
				to = k;
			p += e;
			if (p < tok + n)
				p++;
		}
	}
	mLong(gHw[h], "selectItemAtIndex:", to);
}
static void devVlFix(int g) {
	const char *v = devVl(curL());
	if (!v || devVlOk(v, hwSuffix()))
		return;
	for (int h = 0; h < 3; h++)
		if (h != g)
			devHwSel(h, 0, 0);
	if (devVlOk(v, hwSuffix()))
		return;
	int si = g >= 0 ? selIndex(gHw[g]) : 0;
	if (si > 0 && isVar(gHwIdx[g][si - 1])) {
		const char *w = gVar[gHwIdx[g][si - 1]].suf;
		for (const char *p = v; *p; ) {
			while (*p == ' ')
				p++;
			size_t n = devSpan(p, " ");
			char t[200];
			snprintf(t, sizeof(t), "%.*s", (int)n, p);
			if (n && hasWord(devParts(t), w)) {
				for (int h = 0; h < 3; h++)
					if (h != g)
						devHwSel(h, p, n);
				if (devVlOk(v, hwSuffix()))
					return;
			}
			p += n;
		}
	}
	for (int h = 0; h < 3; h++)
		devHwSel(h, 0, 0);
}
static void selectLap(int l);
static void hwPicked(id self, SEL _c, id sender) {   /* one variant at a time */
	if (gLeo && selIndex(sender) > 0) mLong(gLeo, "selectItemAtIndex:", 0);   /* 2.9.9.8 */
	if (sender == gHw[0] && selIndex(sender) > 0 && gHwIdx[0][selIndex(sender) - 1] < 0) {   /* another GPU model */
		selectLap(-gHwIdx[0][selIndex(sender) - 1] - 1);
		mLong(sender, "selectItemAtIndex:", 0);
		refreshChoices();
		return;
	}
	for (int g = 0; g < 3; g++)                /* devslots7e: only into a listed name (V list) */
		if (gHw[g] == sender)
			devVlFix(g);
	refreshChoices();                          /* 2.9.4: the three menus combine (pre-built combinations) */
}
/* 2.9.9.8 (1529q): the 10.5 test and option configs (config-leo-* / config-installed-mkext-leo-*), one at a time and
   instead of a hardware variant; install-efi reads them as EFI5920G_PRESET_VARIANT like the hardware ones */
static const struct { const char *suf, *title; int mk; } gLeoV[] = {
	{0, "10.5: Standard", 1},
	/* 1529v: the sensor, PLimitSync and test choices are gone: their configs no longer ship (no test configs in the package) */
};
#define NLEO ((int)(sizeof(gLeoV) / sizeof(gLeoV[0])))
static const char *leoSuffix(void) {
	int i = gLeo && !((BOOL (*)(id, SEL))objc_msgSend)(gLeo, S("isHidden")) ? (int)selIndex(gLeo) : 0;
	return i > 0 && i < NLEO ? gLeoV[i].suf : 0;
}
static void leoPicked(id self, SEL _c, id sender) {   /* a 10.5 config replaces any hardware variant */
	if (selIndex(gLeo) > 0)
		for (int g = 0; g < 3; g++) mLong(gHw[g], "selectItemAtIndex:", 0);
	refreshChoices();
}
static const char *hwEnv(void) {
	static char b[160];
	const char *v = leoSuffix() ? leoSuffix() : hwSuffix();
	if (v) snprintf(b, sizeof(b), " EFI5920G_PRESET_VARIANT=%s", v); else b[0] = 0;
	int si = selIndex(gHw[0]), ms = gNMem ? selIndex(gMem) : 0;   /* 26 Nov: the graphics card fitted */
	if (ms > 0 && ms <= gNMem) {                   /* vram1 */
		size_t k = strlen(b);
		snprintf(b + k, sizeof(b) - k, " EFI5920G_PRESET_GPU=%s@%d", gMemSlug, gMemMB[ms - 1]);
	} else if (si > 0 && gHwIdx[0][si - 1] >= CARD0) {
		size_t k = strlen(b);
		snprintf(b + k, sizeof(b) - k, " EFI5920G_PRESET_GPU=%s", gCard[gHwIdx[0][si - 1] - CARD0]);
	}
	return b;
}
static int curL(void);
static int isAcer5920(int l);
static const char *biosEnv(void) {
	int i = isAcer5920(curL()) ? selIndex(gBios) : 0;
	return i == 1 ? " EFI5920G_BIOS=mod" : i == 2 ? " EFI5920G_BIOS=stock" : "";
}
static int isAcer5920(int l) { return l >= 0 && (!strcmp(gL[l].id, "a5920g") || !strncmp(gL[l].id, "a5920", 5)); }

/* 2.9.4: 0 installed system (cacheless), 1 installer, 2 installed system with KernelCache Mkext (TEST) */
static int gKindUser;                              /* 2.9.9.7: the person picked a kind (else Mkext where there is one) */
static int kindSel(void) { return mGetLong(gKind[1], "state") ? 1 : gKind[2] && mGetLong(gKind[2], "state") ? 2 : 0; }
static void kindSet(int k) { for (int i = 0; i < 3; i++) if (gKind[i]) mLong(gKind[i], "setState:", i == k); }
static const char *kindEnv(void) { int k = kindSel(); return k == 1 ? "installer" : k == 2 ? "installed-mkext" : "installed"; }
static const char *kindWords(void) { int k = kindSel(); return k == 1 ? "installer" : k == 2 ? "installed system" : "installed system (fallback)"; }

/* devslots7e: the pop-ups. Graphics and Sound share a row; the slots follow in two columns of label + pop-up (small
   controls), then one line with the support words of the slot picked last (or of the first pick with no driver). */
#define DEV_MW 106                                 /* vram1: the Memory pop-up */
#define DEV_GW 332                                 /* Graphics beside Sound */
#define DEV_PW 214                                 /* a slot pop-up */
#define DEV_RL 106                                 /* the right column's label */
enum { DV_RELI, DV_USE, DV_K0, DV_K1, DV_K2, DV_LABG, DV_LABW, DV_HW0, DV_HW1, DV_HW2, DV_MAC, DV_SERL, DV_START, DV_MODEL, DV_SERIAL, DV_BUILD, DV_LEO, DV_CARD,
	DV_BOOT, DV_BOOTI, DV_LP, DV_LPI, DV_LPU, DV_EX, DV_EXO, DV_EXI, DV_STATUS, DV_BAR, DV_BK, DV_EXB, DV_LOG, DV_CHECK, DV_INST, DV_N };
static id gDevV[DV_N], gDevLabW;
static NSRect gDevBase[DV_N];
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
/* the target system: the System pick's Darwin (a span: the running system when it is in it, else its newest); a ready
   EFI has no System pick: the running system when that is the laptop picked, else macOS 26 */
static int devDarwin(void) {
	int l = curL(), r = curR(), lo = 8, hi = 15;
	if (isMore(l))
		return gDarwin >= 16 && gDarwin <= 25 && !strcmp(gDetected, gL[l].id) ? gDarwin : 25;
	if (r < 0 || !strcmp(gRl[r].rel, "dump"))
		return gDarwin >= 8 && gDarwin <= 25 ? gDarwin : 15;
	if (strcmp(gRl[r].rel, "any")) {
		const char *dash = strchr(gRl[r].rel, '-');
		lo = devVerD(gRl[r].rel);
		hi = dash ? devVerD(dash + 1) : lo;
		if (lo < 8 || hi < lo) {
			lo = 8;
			hi = 25;
		}
	}
	return gDarwin >= lo && gDarwin <= hi ? gDarwin : hi;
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
	id fnt = font(11.0, 0);                        /* the font devBuild gives every slot pop-up */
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
static const char *devAir(const char *t) {         /* r1: and the list's straight apostrophes as curly ones */
	static char b[1400];
	char c[1400];
	size_t k = 0;
	for (; *t && k + 4 < sizeof(c); t++)
		if (*t == '\'') {
			memcpy(c + k, "\xE2\x80\x99", 3);
			k += 3;
		} else
			c[k++] = *t;
	c[k] = 0;
	return mon_wifi_text(c, b, sizeof(b), gDarwin);
}
static int devPick(int s) {
	int k = s < gNSlot ? selIndex(gSlotPop[s]) : -1;
	return k >= 0 && k < gSlotN[s] ? gSlotIdx[s][k] : -1;
}
/* r1 (D-027): Basic with the device pop-ups hidden still says which of this laptop's devices have no driver on the
   system picked, in plain words ("Mac OS X 10.6 has no driver for: Bluetooth."); returns how many (0: nothing to say) */
static int advNoDrv(char *b, size_t n) {
	int d = devDarwin(), nn = 0;
	char sys[40], w[200], list[300] = "";
	devSys(d, sys, sizeof(sys));
	for (int s = 0; s < gNSlot; s++) {
		int i = devPick(s), kind;
		if (i < 0 || ((kind = devAt(gDo[i].sup, d, w, sizeof(w))) != 0 && kind != 4))
			continue;
		size_t k = strlen(list);
		snprintf(list + k, sizeof(list) - k, "%s%s", nn++ ? ", " : "", gDo[i].title);
	}
	if (n) {
		if (nn)
			snprintf(b, n, "%s has no driver for: %s.", sys, list);
		else
			b[0] = 0;
	}
	return nn;
}
/* the support line and each pop-up's tooltip, for the system picked */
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
		snprintf(tip, sizeof(tip), "%s. On %s: %s.", gDo[i].label, sys, kind ? w : "not for this system");
		m1(gSlotPop[s], "setToolTip:", ns(devAir(tip)));
		if (show < 0 && (kind == 0 || kind == 4))
			show = s;
	}
	if (show < 0 || show >= gNSlot)
		show = 0;
	int i = devPick(show);
	if (gNSlot && !(gAdvRows & AR_S)) {            /* r1: Basic, the pop-ups hidden: only what the person has to know */
		if (gCfPath[0])
			b[0] = 0;
		else
			advNoDrv(b, sizeof(b));
	} else if (gCfPath[0])
		b[0] = 0;                                  /* r1 (installer#38): the setup line says it */
	else if (i < 0)
		b[0] = 0;
	else {
		int kind = devAt(gDo[i].sup, d, w, sizeof(w));
		size_t k = (size_t)snprintf(b, sizeof(b), "%s on %s: %s.", gDo[i].title, sys, kind ? w : "not for this system");
		int nn = 0;                                /* the other picks with no driver there */
		for (int s = 0; s < gNSlot && k < sizeof(b); s++) {
			int j = devPick(s);
			if (s == show || j < 0 || ((kind = devAt(gDo[j].sup, d, w, sizeof(w))) != 0 && kind != 4))
				continue;
			k += (size_t)snprintf(b + k, sizeof(b) - k, "%s%s", nn++ ? ", " : " No driver there for: ", gDo[j].title);
		}
		if (nn && k < sizeof(b))
			snprintf(b + k, sizeof(b) - k, ".");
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
/* the pop-ups of laptop l. Another laptop: picks start again (the card found in this machine when it is the laptop
   detected, else the default); the same laptop (another system picked): the picks stay, the marks and words follow */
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
		if (strcmp(gDo[i].lap, gL[l].id) || devIdle(gDo[i].slot, gL[l].id))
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
	int d = devDarwin(), det = l >= 0 && !strcmp(gDetected, gL[l].id);
	char sys[40];
	devSys(d, sys, sizeof(sys));
	for (int s = 0; s < MAXSLOT; s++) {
		mBool(gSlotPop[s], "setHidden:", s >= gNSlot);
		mBool(gSlotLab[s], "setHidden:", s >= gNSlot);
		if (s >= gNSlot)
			continue;
		id p = gSlotPop[s];
		const char *slot = gDo[gSlotIdx[s][0]].slot;
		char t[200], lab[200], w[200], tip[600];
		snprintf(t, sizeof(t), "%s", gDo[gSlotIdx[s][0]].title);
		if (strlen(t) > 18 && strstr(t, " ("))         /* vtd7i: "VT-d (Intel DMA Remapping)" fits as "VT-d:" */
			*strstr(t, " (") = 0;
		snprintf(t + strlen(t), sizeof(t) - strlen(t), ":");
		setText(gSlotLab[s], wifiText(t));
		m1(gSlotLab[s], "setToolTip:", ns(gDo[gSlotIdx[s][0]].title));   /* vtd7i: the whole title */
		m0(p, "removeAllItems");
		int base = -1, sel = -1;
		for (int k = 0; k < gSlotN[s]; k++) {
			int i = gSlotIdx[s][k];
			int here = 0;                              /* wifi34: this one is in the laptop */
			for (int x = 0; det && x < gNDx; x++)
				here |= !strcmp(gDx[x].slot, slot) && !strcmp(gDx[x].opt, gDo[i].opt);
			snprintf(lab, sizeof(lab), "%s%s", here ? "Auto: " : "", wifiText(gDo[i].label));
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
		if (sel >= 0)                              /* the card found in this machine */
			base = sel;
		else if (det && !strcmp(gDo[gSlotIdx[s][0]].opt, "auto"))   /* wifi34: nothing found here: any card, as install-efi does */
			base = 0;
		if (base < 0)
			base = 0;
		gSlotBase[s] = base;                       /* what install-efi does with the variable unset */
		int keep = -1;                             /* the pick before another system was chosen */
		for (int x = 0; x < nw; x++)
			if (!strcmp(ws[x], slot))
				for (int k = 0; k < gSlotN[s]; k++)
					if (!strcmp(wo[x], gDo[gSlotIdx[s][k]].opt))
						keep = k;
		mLong(p, "selectItemAtIndex:", keep >= 0 ? keep : base);
	}
}
/* what goes to install-efi: the slots whose pick differs from what it does with the variable unset (on the laptop
   detected: the cards found in it; elsewhere: the defaults). Never with an other setup (PRESET_CONFIG keeps PART, BUILD,
   BOOT, LAPTOP, GPU, BIOS and SMBIOS_MODE only: contract 1530d). */
static const char *devEnv(void) {
	static char b[400];
	char v[300] = "", q[340];
	b[0] = 0;
	if (gCfPath[0] || curL() < 0 || curL() != gDevL)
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
static const char *devHwEnv(void) {                /* presets(): the variants, the card fitted, then the devices */
	static char b[600];
	snprintf(b, sizeof(b), "%s%s", hwEnv(), devEnv());
	return b;
}
static void devLog(char *out, size_t n) {          /* the log header: the device picks that are sent */
	if (!devEnv()[0])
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
	GET_RECT(&fr, gDevV[i], "frame");
	fr.origin.y = gDevBase[i].origin.y + dy;
	mRect(gDevV[i], "setFrame:", fr);
}
/* the rows: k = rows of slot pairs (0 = no device pop-ups: the window as before). The window keeps its 740 x 638: below
   the slots everything moves down into the room there is, and when that is not enough the extras line, then the boot
   code line give their words up (the check boxes keep their tooltips); with five rows (9 or 10 slots) the System line
   also keeps one line (the whole text in its tooltip); from three rows on they are 23 pt apart */
static CGFloat gDevGrown;                          /* ui7k: what devGrowMain has grown the view by */
static CGFloat gFitH, gFitPad;                     /* r1: fitScreen's scroll view: its height (0: none), the room its horizontal scroller takes */
static void devRowSync(void) {                     /* ui7k: the bottom row sits at the grown bottom edge */
	id row[6] = {gBackup, gExtras, gLogBtn, gXaBtn, gCheck, gInstall};
	for (int i = 0; i < 6; i++)
		if (row[i]) {
			NSRect f;
			GET_RECT(&f, row[i], "frame");
			if (f.origin.y != H - 44 + gDevGrown) {
				f.origin.y = H - 44 + gDevGrown;
				mRect(row[i], "setFrame:", f);
			}
		}
}
/* r1: g is below 0 while Basic hides rows (the window closes up). The bottom row is found by where it sits, and with
   g below 0 a row devLayout has just moved can sit that low too: the views devLayout places itself are left out. */
static int devMine(id v) {
	for (int i = 0; i <= DV_BAR; i++)
		if (v == gDevV[i])
			return 1;
	for (int s = 0; s < MAXSLOT; s++)
		if (v == gSlotLab[s] || v == gSlotPop[s])
			return 1;
	return v == gDevLine;
}
static void devGrowMain(CGFloat g) {              /* devtitle7h: a fourth row of pop-ups: the window (or, scrolled, its view) taller */
	static CGFloat now;
	if (g == now)
		return;
	CGFloat dg = g - now;
	id subs = m0(gView, "subviews");
	long n = mGetLong(subs, "count");
	for (long i = 0; i < n; i++) {                 /* the bottom row of buttons moves down with the bottom edge */
		id v = ((id (*)(id, SEL, unsigned long))objc_msgSend)(subs, S("objectAtIndex:"), (unsigned long)i);
		NSRect fr;
		GET_RECT(&fr, v, "frame");
		if (v != gStatus && v != gBar && !devMine(v) && fr.origin.y >= H + now - 52) {   /* (the status and bar: devLayout's) */
			fr.origin.y += dg;
			mRect(v, "setFrame:", fr);
		}
	}
	now = g;
	gDevGrown = g;
	devRowSync();
	NSRect vr;
	GET_RECT(&vr, gView, "frame");
	vr.size.height = H + g;
	mRect(gView, "setFrame:", vr);
	if (m0(gWin, "contentView") == gView) {        /* (in fitScreen's scroll view the view grows inside it) */
		NSRect fr, vf = visible();
		GET_RECT(&fr, gWin, "frame");
		fr.origin.y -= dg;
		fr.size.height += dg;
		if (vf.size.height > 0 && fr.origin.y < vf.origin.y)
			fr.origin.y = vf.origin.y;
		((void (*)(id, SEL, NSRect, BOOL))objc_msgSend)(gWin, S("setFrame:display:"), fr, 1);
	} else if (gFitH > 0) {                        /* r1: scrolled (a short screen): the window is no taller than its contents */
		static CGFloat cur;
		CGFloat want = H + g + gFitPad < gFitH ? H + g + gFitPad : gFitH;
		if (cur <= 0)
			cur = gFitH;
		if (want != cur) {
			NSRect fr, vf = visible();
			GET_RECT(&fr, gWin, "frame");
			fr.origin.y -= want - cur;
			fr.size.height += want - cur;
			if (vf.size.height > 0 && fr.origin.y < vf.origin.y)
				fr.origin.y = vf.origin.y;
			cur = want;
			((void (*)(id, SEL, NSRect, BOOL))objc_msgSend)(gWin, S("setFrame:display:"), fr, 1);
		}
	}
}
/* r1 (Basic / Advanced): the expert rows of the card. A row shows in Advanced, and in Basic only while a choice on it
   differs from what the app picks by itself, so a choice made in Advanced can still be seen and undone there. k = rows of
   slot pairs (0: a laptop without device pop-ups). AR_L: no pop-ups show, but a device has no driver on the system picked. */
static int advRows(int k) {
	int rows = 0, sl = 0, h0 = selIndex(gHw[0]);
	if (gAdv)
		return AR_G | (k ? AR_S : AR_W) | AR_M | AR_B;
	for (int s = 0; k && s < gNSlot; s++)
		sl |= selIndex(gSlotPop[s]) != gSlotBase[s];
	if ((h0 >= 0 && h0 != gAdvHw0) || (gNMem && selIndex(gMem) > 0) || (k && selIndex(gHw[2]) > 0))
		rows |= AR_G;
	if (!k && (selIndex(gHw[1]) > 0 || selIndex(gHw[2]) > 0))
		rows |= AR_W;
	if (sl)
		rows |= AR_S;
	if ((!gCfPath[0] && selIndex(gModel) > 0) || selIndex(gSerial) > 0)   /* (an other setup's own Mac model is not the person's pick) */
		rows |= AR_M;
	if ((selIndex(gBuild) >= 0 && selIndex(gBuild) != (gHaveRelease ? 1 : 0)) || selIndex(gLeo) > 0)
		rows |= AR_B;
	if (k && !sl && !gCfPath[0] && advNoDrv(0, 0))
		rows |= AR_L;
	return rows;
}
static void advHide(id v, int hide) {              /* r1: the app's own hiding, told to the unavailable-options code as well */
	if (!v)
		return;
	mBool(v, "setHidden:", hide);                  /* sel-ok: only views made by label(), popup() and button() come here (NSView setHidden: 10.3) */
	uiAvailCodeHidden(v, hide);                    /* (else a control it once hid for being greyed out comes back by its hand) */
}
static void devLayout(int on) {
	static int was = -1;
	int k = on && gNSlot ? (gNSlot + 1) / 2 : 0;
	if (!gDevLine)
		return;
	int rows = advRows(k), kv = rows & AR_S ? k : 0, key = k | rows << 4 | (gNMem > 0) << 20;   /* r1: kv = the slot rows that show */
	if (key == was)
		return;
	was = key;
	gAdvRows = rows;
	CGFloat lift = kv >= 5 ? 14 : 0, pitch = kv >= 3 ? 23 : 24, grow = 0;   /* devtitle7h: k 4 */
	CGFloat yG = gDevBase[DV_HW0].origin.y - lift, offA = 0, dyEx = 0, dySt = 0;
	int hideB = 0, hideE = 0;
	{   /* the System line: one line or two */
		NSRect ri = gDevBase[DV_RELI];
		ri.size.height -= lift;
		gRelRoom = ri.size.height;                 /* ui7k: setText keeps to it */
		mRect(gRelInfo, "setFrame:", ri);
		id c = m0(gRelInfo, "cell");
		mBool(c, "setWraps:", !lift);
		mLong(c, "setLineBreakMode:", lift ? 4 : 0);   /* NSCell, 10.4+: an ellipsis at the end / word wrap */
		if (!lift && !gCfPath[0])                  /* (r1: an other setup keeps its own, set by cfRefresh) */
			m1(gRelInfo, "setToolTip:", 0);
		for (int i = DV_USE; i <= DV_K2; i++)
			devY(i, -lift);
	}
	CGFloat y = yG;                                /* r1: the rows that show, one under the other from here */
	if (!k) {
		for (int i = DV_LABG; i <= DV_HW2; i++)
			mRect(gDevV[i], "setFrame:", gDevBase[i]);
		setText(gDevV[DV_LABG], "Graphics:");
		if (gNMem)
			mRect(gHw[0], "setFrame:", R(CX, yG, CW - DEV_MW - 6, 26));
		mRect(gMem, "setFrame:", R(CX + CW - DEV_MW, yG, DEV_MW, 26));
		if (rows & AR_G)
			y += 30;
		devY(DV_LABW, y - (yG + 30));              /* Wi-Fi and Sound: a row up while Graphics is hidden */
		devY(DV_HW1, y - (yG + 30));
		devY(DV_HW2, y - (yG + 30));
		if (rows & AR_W)
			y += 30;
		for (int s = 0; s < MAXSLOT; s++) {        /* (hidden: kept inside the card) */
			mRect(gSlotLab[s], "setFrame:", R(LX - 12, yG + 4, LW + 4, 15));
			mRect(gSlotPop[s], "setFrame:", R(CX, yG, DEV_PW, 22));
		}
		mRect(gDevLine, "setFrame:", R(CX + 2, yG, CW - 2, 14));
	} else {
		devY(DV_LABG, -lift);
		CGFloat gw = gNMem ? 260 : DEV_GW, sx = CX + gw + 6 + (gNMem ? DEV_MW + 6 : 0);   /* vram1: Graphics, Memory, Sound */
		mRect(gHw[0], "setFrame:", R(CX, yG, gw, 26));
		mRect(gMem, "setFrame:", R(CX + gw + 6, yG, DEV_MW, 26));
		mRect(gHw[2], "setFrame:", R(sx, yG, CX + CW - sx, 26));
		setText(gDevV[DV_LABG], "Graphics and Sound:");
		if (rows & AR_G)
			y += 30;
		for (int s = 0; s < MAXSLOT; s++) {
			CGFloat py = y + pitch * (s / 2);
			if (s % 2) {
				mRect(gSlotLab[s], "setFrame:", R(CX + DEV_PW + 6, py + 4, DEV_RL, 15));
				mRect(gSlotPop[s], "setFrame:", R(CX + DEV_PW + 6 + DEV_RL + 8, py, DEV_PW, 22));
			} else {
				mRect(gSlotLab[s], "setFrame:", R(LX - 12, py + 4, LW + 4, 15));
				mRect(gSlotPop[s], "setFrame:", R(CX, py, DEV_PW, 22));
			}
		}
		if (rows & AR_S)
			y += pitch * k;
		mRect(gDevLine, "setFrame:", R(CX + 2, y + (rows & AR_S ? 0 : 2), CW - 2, 14));
		if (rows & AR_S)
			y += 16;
		else if (rows & AR_L)                      /* r1: the no-driver line alone */
			y += 20;
	}
	CGFloat offM = y - gDevBase[DV_MODEL].origin.y;
	if (rows & AR_M)
		y += 30;
	CGFloat offB = y - gDevBase[DV_BUILD].origin.y;
	if (rows & AR_B)
		y += 30;
	offA = y - (gDevBase[DV_BUILD].origin.y + 30);  /* what the card's bottom edge and everything under it move by */
	if (offA > 0) {
		grow = offA > 41 ? offA - 41 : 0;          /* devtitle7h: from a fourth row of pop-ups on the window grows (23 pt a row) */
		CGFloat lim = gDevBase[DV_STATUS].origin.y + 10 + grow, st = gDevBase[DV_STATUS].origin.y + offA;
		if (st > lim) {
			hideE = 1;
			st -= 16;
		}
		if (st > lim) {
			hideB = 1;
			st -= 16;
		}
		dyEx = offA - (hideB ? 16 : 0);
		dySt = dyEx - (hideE ? 16 : 0);
		if (gDevBase[DV_STATUS].origin.y + dySt > lim)     /* (never: three rows need 55 of the 56 pt there are) */
			dySt = lim - gDevBase[DV_STATUS].origin.y;
		{   /* ui7k: the bar ends 4 pt above the bottom buttons (H - 44, moved down by grow) */
			CGFloat barMax = H - 44 + grow - 4 - gDevBase[DV_BAR].size.height;
			if (gDevBase[DV_BAR].origin.y + dySt > barMax)
				dySt = barMax - gDevBase[DV_BAR].origin.y;
		}
	} else
		dyEx = dySt = grow = offA;                 /* r1: Basic: rows are hidden, so everything under the card moves up and the window closes up */
	{   /* r1: each row by its own rule and by the view's */
		int g = !(rows & AR_G), w = k > 0 || !(rows & AR_W), sl = !(rows & AR_S), m = !(rows & AR_M), bd = !(rows & AR_B);
		advHide(gDevV[DV_LABG], g);
		advHide(gHw[0], g);
		advHide(gMem, g || !gNMem);
		advHide(gDevLabW, w);
		advHide(gHw[1], w);
		advHide(gHw[2], k ? g : w);
		for (int s = 0; s < MAXSLOT; s++) {
			advHide(gSlotLab[s], sl || s >= gNSlot);
			advHide(gSlotPop[s], sl || s >= gNSlot);
		}
		mBool(gDevLine, "setHidden:", !(rows & (AR_S | AR_L)));
		advHide(gDevV[DV_MAC], m);
		advHide(gModel, m);
		advHide(gDevV[DV_SERL], m);
		advHide(gSerial, m);
		advHide(gDevV[DV_START], bd);
		advHide(gBuild, bd);
		if (bd)                                    /* (shown by refreshChoices' own rule, where there is one to show) */
			advHide(gLeo, 1);
	}
	devY(DV_MAC, offM);
	devY(DV_SERL, offM);
	devY(DV_MODEL, offM);
	devY(DV_SERIAL, offM);
	devY(DV_START, offB);
	devY(DV_BUILD, offB);
	devY(DV_LEO, offB);
	gBuildY = (int)(gDevBase[DV_BUILD].origin.y + offB);
	if (gDevV[DV_CARD]) {
		NSRect c = gDevBase[DV_CARD];
		c.size.height += offA;
		mRect(gDevV[DV_CARD], "setFrame:", c);
	}
	devY(DV_BOOT, offA);
	devY(DV_BOOTI, offA);
	devY(DV_LP, offA);
	devY(DV_LPI, offA);
	devY(DV_LPU, offA);
	devY(DV_EX, dyEx);
	devY(DV_EXO, dyEx);
	devY(DV_EXI, dyEx);
	devY(DV_STATUS, dySt);
	devY(DV_BAR, dySt);
	mBool(gBootInfo, "setHidden:", hideB);
	lpMainFill();                                  /* c24: its line goes with the boot code's */
	mBool(gExInfo, "setHidden:", hideE);
	devGrowMain(grow);                             /* devtitle7h */
}
static void devRelFit(void) {                      /* the System line on one line (9 or 10 slots): its whole text in the tooltip */
	NSRect fr;
	GET_RECT(&fr, gRelInfo, "frame");
	if (!gDevLine || fr.size.height > 20)
		return;
	char full[400], b[400];
	snprintf(full, sizeof(full), "%s", utf8(m0(gRelInfo, "stringValue")));
	size_t n = strlen(full);
	if (n >= 3 && !strcmp(full + n - 3, "\xE2\x80\xA6"))
		return;                                    /* already cut (no new text since) */
	id fnt = font(11.0, 0);                        /* the font gRelInfo was made with */
	if (devWidth(full, fnt) <= fr.size.width - 6)
		return;
	snprintf(b, sizeof(b), "%s", full);
	for (;;) {
		char *sp = strrchr(b, ' ');
		if (!sp)
			break;
		*sp = 0;
		size_t l = strlen(b);
		while (l && (strchr(" ,;:(-", b[l - 1]) || (l > 2 && !strcmp(b + l - 3, "\xE2\x80\x93")))) {   /* r1: an en dash too */
			l -= strchr(" ,;:(-", b[l - 1]) ? 1 : 3;
			b[l] = 0;
		}
		char t[410];
		snprintf(t, sizeof(t), "%s\xE2\x80\xA6", b);
		if (devWidth(t, fnt) <= fr.size.width - 6) {
			snprintf(b, sizeof(b), "%s", t);
			break;
		}
	}
	setText(gRelInfo, b);
	if (!gCfPath[0])                               /* (an other setup keeps its own tooltip) */
		m1(gRelInfo, "setToolTip:", ns(full));
}
static void slotPicked(id self, SEL _c, id sender) {   /* one slot at a time: the others keep their picks */
	for (int s = 0; s < gNSlot; s++)
		if (gSlotPop[s] == sender)
			gSlotLast = s;
	devLine();
	if (!gAdv)                                     /* r1: Basic shows the pop-ups only while a pick differs from the laptop's own */
		refreshChoices();
}
static void devBuild(void) {                       /* the pop-ups (hidden until a laptop with O lines is picked) */
	for (int s = 0; s < MAXSLOT; s++) {
		gSlotLab[s] = label(R(LX - 12, 0, LW + 4, 15), "", 11.0, 0, grey(0.0));
		((void (*)(id, SEL, long))objc_msgSend)(gSlotLab[s], S("setAlignment:"), UI_RIGHT);
		gSlotPop[s] = popup(R(CX, 0, DEV_PW, 22), "slotPicked:");
		m1(gSlotPop[s], "setFont:", font(11.0, 0));
		mLong(m0(gSlotPop[s], "cell"), "setControlSize:", 1);   /* small; on the cell (NSControl has it from 10.10 only) */
		mBool(gSlotLab[s], "setHidden:", 1);
		mBool(gSlotPop[s], "setHidden:", 1);
	}
	gDevLine = label(R(CX + 2, 0, CW - 2, 14), "", 11.0, 0, grey(0.45));
	id c = m0(gDevLine, "cell");
	mBool(c, "setWraps:", 0);
	mLong(c, "setLineBreakMode:", 4);              /* one line, an ellipsis at the end (NSCell, 10.4+) */
	mBool(gDevLine, "setHidden:", 1);
	gDevV[DV_RELI] = gRelInfo;
	gDevV[DV_K0] = gKind[0];
	gDevV[DV_K1] = gKind[1];
	gDevV[DV_K2] = gKind[2];
	gDevV[DV_HW0] = gHw[0];
	gDevV[DV_HW1] = gHw[1];
	gDevV[DV_HW2] = gHw[2];
	gDevV[DV_MODEL] = gModel;
	gDevV[DV_SERIAL] = gSerial;
	gDevV[DV_BUILD] = gBuild;
	gDevV[DV_LEO] = gLeo;
	gDevV[DV_CARD] = gCardBox;
	gDevV[DV_BOOT] = gBoot;
	gDevV[DV_BOOTI] = gBootInfo;
	gDevV[DV_LP] = gLpMain;
	gDevV[DV_LPI] = gLpMainL;
	gDevV[DV_LPU] = gLpMainU;
	gDevV[DV_EX] = gWithEx;
	gDevV[DV_EXO] = gWithOther;
	gDevV[DV_EXI] = gExInfo;
	gDevV[DV_STATUS] = gStatus;
	gDevV[DV_BAR] = gBar;
	gDevV[DV_BK] = gBackup;
	gDevV[DV_EXB] = gExtras;
	gDevV[DV_LOG] = gLogBtn;
	gDevV[DV_CHECK] = gCheck;
	gDevV[DV_INST] = gInstall;
	for (int i = 0; i < DV_N; i++)
		if (gDevV[i])
			GET_RECT(&gDevBase[i], gDevV[i], "frame");
}
static CGFloat gLapY;
/* ui7m-c2: a menu item that doesn't apply is hidden (10.5+), greyed when Window > Show Unavailable Options is on or on 10.4 */
static void miAvail(id it, int on) {
	if (!it)
		return;
	mBool(it, "setEnabled:", on);                  /* sel-ok: NSMenuItem setEnabled: 10.0 */
	if (((BOOL (*)(id, SEL, SEL))objc_msgSend)(it, S("respondsToSelector:"), S("setHidden:")))   /* sel-os: 10.5 */
		mBool(it, "setHidden:", !on && !uiAvailShowAll());   /* sel-ok: guarded above; NSMenuItem setHidden: 10.5 */
}
/* ui7m-c2: the Use For radio buttons close up when one is hidden (Mkext, cacheless, installer order) */
static void kindPack(void) {
	static const int ord[3] = {2, 0, 1};
	CGFloat x = CX + 2;
	int k2 = !((BOOL (*)(id, SEL))objc_msgSend)(gKind[2], S("isHidden"));   /* sel-ok: NSButton (NSView isHidden 10.3) */
	m1(gKind[0], "setTitle:", ns(k2 ? "Installed system (fallback)" : "Installed system"));
	for (int j = 0; j < 3; j++) {
		id b = gKind[ord[j]];
		NSRect f;
		if (((BOOL (*)(id, SEL))objc_msgSend)(b, S("isHidden")))   /* sel-ok: NSButton (NSView isHidden 10.3) */
			continue;
		GET_RECT(&f, b, "frame");
		if (f.origin.x != x) {
			f.origin.x = x;
			mRect(b, "setFrame:", f);
		}
		x += f.size.width + 4;
	}
}
static void advApply(void);
static void advSet(int on, int save);
static void refreshChoices(void) {
	int t = curT(), r = curR(), l = curL();
	int more = isMore(l);                          /* 26 Nov: a MORE-LAPTOPS model: only where and the serial numbers */
	char b[400];
	{   /* Mac (No OpenCore) chosen or left: the boot code tick is kept for the way back, the extras tick goes back to
	       the person's own (gExAfter, as exSync sets it), Install says what it does */
		static int wasMac, bootKeep;
		static char tip[300];                      /* Install's own tooltip, for the way back */
		int mac = macMode();
		if (mac != wasMac) {
			if (mac) {
				snprintf(tip, sizeof(tip), "%s", utf8(m0(gInstall, "toolTip")));
				bootKeep = mGetLong(gBoot, "state") != 0;
				mLong(gBoot, "setState:", 0);
			} else {
				m1(gInstall, "setToolTip:", ns(tip));
				mLong(gBoot, "setState:", bootKeep);
				mLong(gWithEx, "setState:", gHaveEx && exMaskNow() && gExAfter);
				m1(gWithEx, "setToolTip:", ns(kWithExTip));
				setText(gRelInfo, "");
			}
			m1(gInstall, "setTitle:", ns(mac ? "Install Extras\xE2\x80\xA6" : "Install\xE2\x80\xA6"));
			uiFit(gInstall);
			wasMac = mac;
		}
	}
	if (t < 0 && gListing)
		setText(gPartInfo, "");
	else if (t < 0) {
		char e[420];
		size_t k = (size_t)snprintf(e, sizeof(e), "%s", "No USB stick or disk to install on. Plug one in: it appears here by itself.");   /* r1 (D-008) */
		if (gModern && k < sizeof(e))              /* UI round 2: never "the Mac" for the hackintosh */
			snprintf(e + k, sizeof(e) - k, " %s\xE2\x80\x99s own disk is not offered on this macOS.", thisName(0));
		setText(gPartInfo, e);
	} else {
		snprintf(b, sizeof(b), "%s%s%s%s", gT[t].info, isInternal(t) && gT[t].info[0] ? " " : "", !isInternal(t) ? "" :
			onSysDisk(t) ? thisName(0) : "Internal disk.", isInternal(t) && onSysDisk(t) ? "\xE2\x80\x99s startup disk." : "");
		/* shots7f I06: at most 4 of the disk's volume names, then "and 2 more"; the whole line as the tool tip */
		char sh[sizeof(b)], *p = strstr(b, ", with \"");
		int cnt = 0;
		char *cut = 0;
		if (p) {
			p += 7;
			while (*p == '"') {
				char *e = strchr(p + 1, '"');
				if (!e)
					break;
				if (++cnt == 4)
					cut = e + 1;
				p = e + 1;
				if (p[0] == ',' && p[1] == ' ' && p[2] == '"')
					p += 2;
				else
					break;
			}
		}
		if (cut && cnt > 4) {
			snprintf(sh, sizeof(sh), "%.*s and %d more%s", (int)(cut - b), b, cnt - 4, p);
			setText(gPartInfo, sh);
			m1(gPartInfo, "setToolTip:", ns(b));
		} else {
			setText(gPartInfo, b);
			m1(gPartInfo, "setToolTip:", ns(""));
		}
	}
	int canInstaller = r >= 0 && gRl[r].instr && strcmp(gRl[r].rel, "10.12-26") && !isInternal(t);   /* 2.9.9.11 */
	if (more) {
		if (!gAdv)                                 /* r1 (D-019) */
			snprintf(b, sizeof(b), "This laptop has its own ready EFI, made for the macOS it runs: nothing to choose here.");
		else
			snprintf(b, sizeof(b), "Its own ready EFI (OpenCore, starts as %s%s), made for the macOS this laptop runs: "
			"nothing to choose here.", gL[l].mac, gL[l].lsmc ? ", with LaptopSMC" : "");
		setText(gRelInfo, b);
	} else if (r >= 0)
		setText(gRelInfo, !strcmp(gRl[r].rel, "10.12-26") ? gLpMainOn ? "Sierra \xE2\x80\x93 Tahoe: one setup for the installer and the installed system." :   /* c24: the patches have their own row */
			"Sierra \xE2\x80\x93 Tahoe: one setup for the installer and the installed system. On macOS 11 or later, "
			"turn on graphics acceleration after installing (Extras\xE2\x80\xA6)." : gRl[r].info);
	{   /* 2.9.4 (26 Nov 00:04 install: "the installer (USB stick)" left on for the disk this Mac starts from, and 10.9.5 came
	       up without speakers, brightness and Ethernet): a newly chosen partition on the startup disk means the installed
	       system; another partition keeps what was ticked */
		static int lastT = -2;
		if (t != lastT && t >= 0) {
			if (isInternal(t) && kindSel() == 1) {   /* 2.9.9.11: any internal disk, not only the startup disk */
				kindSet(0);
				gKindUser = 0;                     /* so the default (Mkext where there is one) applies below */
				if (!gBusy) say("Installer (USB stick) can\xE2\x80\x99t be used on an internal disk, so the installed system is picked for this one.");
			}
		}
		lastT = t;
	}
	int canMkext = r >= 0 && gRl[r].mkext;
	for (int i = 0; i < 3; i++)
		mBool(gKind[i], "setEnabled:", !gBusy && !more && (i == 0 || (i == 1 ? canInstaller : canMkext)));
	m1(gKind[1], "setToolTip:", ns(isInternal(t) ? kInternalNo :    /* 2.9.9.11: why it is greyed out */
		"For a stick that holds a Mac OS X installer (USB Installer Maker makes them)."));
	if ((!canInstaller && kindSel() == 1) || (!canMkext && kindSel() == 2))
		kindSet(0);
	/* 2.9.9.7 (3 Dec, on request): the installed
	   system starts through the Mkext / kernel cache wherever the release has that config, unless the person picked */
	if (!gKindUser && canMkext && kindSel() == 0)
		kindSet(2);
	{   /* the Mac model: 5,1 only where this release has it */
		int m51 = r >= 0 && gRl[r].mbp51;
		id it = ((id (*)(id, SEL, long))objc_msgSend)(gModel, S("itemAtIndex:"), 2);
		m1(it, "setTitle:", ns(mac51(l)));
		miAvail(it, m51);
		if (!m51 && selIndex(gModel) == 2)
			mLong(gModel, "selectItemAtIndex:", 0);
		{   /* 2.9.4: the laptop's own Mac, where the laptop has that config (not the 5920G itself: its own Macs) */
			/* 2.9.4 (on request): set in the installed copy now, so any laptop, any variant;
			   not for 10.12 - 26 (neither Mac runs it) or the 10.4 tree (MacBookPro3,1 only, already its model) */
			int ok = r >= 0 && strcmp(gRl[r].rel, "10.12-26") && strcmp(gRl[r].rel, "10.4") && strcmp(gRl[r].rel, "dump");
			int x31 = ok, nv = ok;
			miAvail(((id (*)(id, SEL, long))objc_msgSend)(gModel, S("itemAtIndex:"), 3), x31);
			miAvail(((id (*)(id, SEL, long))objc_msgSend)(gModel, S("itemAtIndex:"), 4), nv);
			if ((selIndex(gModel) == 3 && !x31) || (selIndex(gModel) == 4 && !nv))
				mLong(gModel, "selectItemAtIndex:", 0);
		}
		const char *auto51 = l >= 0 && !strcmp(gL[l].model, "51") && m51 ? mac51(l) : "MacBookPro4,1";
		if (more) {
			snprintf(b, sizeof(b), "Its Own (%s)", gL[l].mac);
			mLong(gModel, "selectItemAtIndex:", 0);
		} else
			snprintf(b, sizeof(b), "Automatic (%s)", !strcmp(r >= 0 ? gRl[r].rel : "", "10.4") ? "MacBookPro3,1" : auto51);
		m1(((id (*)(id, SEL, long))objc_msgSend)(gModel, S("itemAtIndex:"), 0), "setTitle:", ns(b));
	}
	if (l >= 0)
		m1(gLap, "setToolTip:", ns(gL[l].hint));
	else {                                         /* 2.9.9.11 */
		char tip[300];
		snprintf(tip, sizeof(tip), "%s%s%s%s", realMac() ? "" : thisName(0), realMac() ? "Pick the laptop this EFI is for." :
			"\xE2\x80\x99s model wasn\xE2\x80\x99t recognised. Pick its maker, then its model: the EFI is made for the laptop picked here.",
			gDetectWhy[0] ? " Why: " : "", gDetectWhy);
		m1(gLap, "setToolTip:", ns(tip));
	}
	{   /* 2.9.4: the variants this laptop has for this kind; the BIOS menu only for the 5920 / 5920G */
		static int lastL = -2, lastK = -1, lastR = -2;   /* alt7e: and the release (its variants, 1530d) */
		int inst = kindSel() == 1;
		/* devslots7e: the variant list asked for again for another laptop or build; the pop-ups refilled also for another
		   kind or Mac model (the V list has one per kind and model) and once it is in; the slots with them */
		static int lastKs = -1, lastM = -1;
		if (l >= 0 && !more && gSrc[0] && !gListing && (strcmp(gVlLap, gL[l].id) || strcmp(gVlBuild, cfBuild())))
			vlAsync(l);
		if (l != lastL || inst != lastK || r != lastR || kindSel() != lastKs || selIndex(gModel) != lastM || gHwDirty) {
			gHwDirty = 0;
			fillHw(l, inst);
			devVlFix(-1);
			devFill(l);
			lastL = l; lastK = inst; lastR = r; lastKs = kindSel(); lastM = selIndex(gModel);
		}
		int ac = isAcer5920(l), bs = ac && (gAdv || selIndex(gBios) > 0);   /* r1 (D-015): Basic shows it only while a BIOS is picked */
		mBool(gBios, "setHidden:", !bs);
		uiAvailCodeHidden(gBios, !bs);
		mBool(gBios, "setEnabled:", !gBusy && ac);   /* 2.9.8 (owner: it stayed usable during an install) */
		{   /* 2.9.9.8: the 10.5 configs, for the 5920G / 5920 and a release that starts 10.5, not the USB installer */
			int rr = curR();
			int leo = NLEO > 1 && ac && !more && rr >= 0 &&   /* 1529v: hidden while standard is the only 10.5 set */ (!strcmp(gRl[rr].rel, "10.5") || strstr(gRl[rr].label, "10.5"));   /* owner 3 Dec 02:40: every start-up */
			mBool(gLeo, "setHidden:", !leo);
			mBool(gLeo, "setEnabled:", !gBusy && leo);
			if (!leo && selIndex(gLeo) > 0) mLong(gLeo, "selectItemAtIndex:", 0);
			((void (*)(id, SEL, NSRect))objc_msgSend)(gBuild, S("setFrame:"), R(CX, gBuildY, leo ? CW - 256 : CW, 26));
		}
		((void (*)(id, SEL, NSRect))objc_msgSend)(gLap, S("setFrame:"), R(CX, 0 + gLapY, bs ? CW - 186 : CW, 26));
		memFill(curL());
		mBool(gMem, "setEnabled:", !gBusy && !more);
		for (int g = 0; g < 3; g++)
			mBool(gHw[g], "setEnabled:", !gBusy && !more && mGetLong(gHw[g], "numberOfItems") > 1);   /* 2.9.9.8: also with Mkext */
		for (int s = 0; s < gNSlot; s++)          /* devslots7e: a ready EFI's Wi-Fi and Bluetooth too */
			mBool(gSlotPop[s], "setEnabled:", !gBusy && !gCfPath[0] && mGetLong(gSlotPop[s], "numberOfItems") > 1);
		devLayout(gNSlot > 0);
		devLine();
	}
	mBool(gPart, "setEnabled:", !gBusy && gNT > 0);
	mBool(gRescan, "setEnabled:", !gBusy);
	mBool(gRel, "setEnabled:", !gBusy && gNR > 0 && !more);
	mBool(gMaker, "setEnabled:", !gBusy && gNLap > 0);
	mBool(gEra, "setEnabled:", !gBusy && mGetLong(gEra, "numberOfItems") > 1);
	mBool(gLap, "setEnabled:", !gBusy && (mGetLong(gLap, "numberOfItems") > 1 || (gNLap > 0 && gLapMap[0] >= 0)));
	mBool(gModel, "setEnabled:", !gBusy && !more && r >= 0 && strcmp(gRl[r].rel, "10.4"));
	mBool(gBuild, "setEnabled:", !gBusy && !more);
	mBool(gSerial, "setEnabled:", !gBusy && (r >= 0 || more));
	mBool(gBoot, "setEnabled:", !gBusy && !more);
	if (more)
		mLong(gBoot, "setState:", 0);
	setText(gBootInfo, more ? "Not needed for this laptop." :
		"Lets this laptop start up from this disk. What is there now is saved first.");
	/* 2.9.9.11: a laptop must be picked (never a 5920G in its place), and never the installer on an internal disk */
	int ready = !gBusy && t >= 0 && (r >= 0 || more) && l >= 0 && !(kindSel() == 1 && !more && isInternal(t));
	mBool(gCheck, "setEnabled:", ready);
	mBool(gInstall, "setEnabled:", ready);
	if (gNewerBtn)
		mBool(gNewerBtn, "setEnabled:", !gBusy && gSrcNewer >= 0);
	mBool(gBackup, "setEnabled:", !gBusy && t >= 0);
	if (gExtras)
		mBool(gExtras, "setEnabled:", !gBusy);
	if (gXaBtn)                                    /* xapps7h */
		mBool(gXaBtn, "setEnabled:", !gBusy);
	mBool(gWithEx, "setEnabled:", !gBusy && gHaveEx && exMaskNow() && !exCustom());   /* 2.9.2: a customised choice is the sheet's */
	mBool(gWithOther, "setEnabled:", !gBusy && gHaveEx && exMaskNow() && gNOS > 0 && mGetLong(gWithEx, "state"));
	if (macMode()) {                               /* the rows stay where they are, greyed out */
		id off[] = {gEra, gLap, gBios, gRel, gKind[0], gKind[1], gKind[2], gHw[0], gHw[1], gHw[2], gMem, gModel, gSerial, gBuild, gLeo,
			gBoot, gWithEx, gCheck};
		for (int i = 0; i < (int)(sizeof(off) / sizeof(off[0])); i++)
			mBool(off[i], "setEnabled:", 0);   /* sel-ok: off[] holds popup() NSPopUpButtons and button() NSButtons only (NSControl setEnabled: 10.0) */
		for (int s = 0; s < gNSlot; s++)          /* devslots7e: greyed like the other rows */
			mBool(gSlotPop[s], "setEnabled:", 0);
		mLong(gWithEx, "setState:", gHaveEx && exMaskNow());
		mBool(gWithOther, "setEnabled:", !gBusy && realMac() && gHaveEx && exMaskNow() && gNOS > 0);
		mBool(gInstall, "setEnabled:", !gBusy && realMac() && gHaveEx && exMaskNow());
		setText(gPartInfo, realMac() ? "Not needed for a Mac: Install Extras leaves the EFI and every partition as they are." :
			"Not used: A Real Mac (Extras Only) is for a real Mac.");
		setText(gRelInfo, "Not needed for a Mac.");
		setText(gBootInfo, "Not for a Mac: it starts macOS by itself.");
		snprintf(b, sizeof(b), "Install Extras puts the ticked extras on %s, without the EFI (Extras\xE2\x80\xA6 picks which).",
			thisName(1));
		m1(gWithEx, "setToolTip:", ns(realMac() ? b : "Not used: A Real Mac (Extras Only) is for a real Mac."));
		m1(gInstall, "setToolTip:", ns(realMac() ? "Puts the ticked extras on this Mac. The EFI and every partition stay as they are." :
			"Not used: A Real Mac (Extras Only) is for a real Mac."));
		m1(gLap, "setToolTip:", ns("Not needed for a Mac: it starts macOS by itself."));
	}
	lpMainFill();                                  /* c24 */
	cfRefresh();                                   /* alt7e: Other Setup… and the setup picked there */
	advApply();                                    /* r1: what Basic hides, after everything above that shows a control */
	devRelFit();                                   /* devslots7e */
	sdRefresh();                                   /* sd7h: the disk's switch, or the card's line */
	uiAvailWindowSync(gWin ? m0(gWin, "contentView") : 0, gBusy);   /* ui7i */
	kindPack();                                    /* ui7m-c2 */
}

static char gWantT[16];                        /* the partition chosen before a Rescan */
/* shots7f I04 / I06: the script's "disk0s1 EFI 209.7 MB KINGSTON SV300S37A120G Media 120.0 GB, "NAME"" becomes
   "KINGSTON SV300S37A120G \xE2\x80\x9CNAME\xE2\x80\x9D \xC2\xB7 210 MB \xC2\xB7 EFI (disk0s1) (Startup)": no " Media", no whole-disk size, one
   space before the bracket; the script's own line is the item's tool tip */
static void partTitle(int i, char *b, size_t n) {
	const char *w = gT[i].id;
	int sys = gSysDisk[0] && !strncmp(w, gSysDisk, strlen(gSysDisk)) && w[strlen(gSysDisk)] == 's';
	char s[sizeof(gT[0].name)], vol[sizeof(gT[0].name)] = "", *tk[24];
	int nt = 0;
	snprintf(s, sizeof(s), "%s", gT[i].name);
	char *q = strstr(s, ", \"");                   /* the volume name */
	if (q) {
		*q = 0;
		snprintf(vol, sizeof(vol), "%s", q + 3);
		char *e = strrchr(vol, '"');
		if (e)
			*e = 0;
	}
	for (char *p = s; *p && nt < 24; ) {        /* the words */
		while (*p == ' ')
			*p++ = 0;
		if (!*p)
			break;
		tk[nt++] = p;
		while (*p && *p != ' ')
			p++;
	}
	int su = 0;                                    /* shots7f E: the size is the first number followed by a unit, so */
	for (int j = 2; j + 1 < nt && !su; j++) {      /* a type with spaces ("Microsoft Basic Data") stays whole */
		int a = 0, c = 0;
		const char *u = tk[j + 1];
		if (sscanf(tk[j], "%d.%1d", &a, &c) >= 1 &&
			(!strcmp(u, "KB") || !strcmp(u, "MB") || !strcmp(u, "GB") || !strcmp(u, "TB")))
			su = j;
	}
	if (su && nt - 2 > su + 1 && (!strcmp(tk[nt - 1], "GB") || !strcmp(tk[nt - 1], "TB") || !strcmp(tk[nt - 1], "MB")))
		nt -= 2;                                   /* the whole disk's size */
	if (su && nt - 1 > su + 1 && !strcmp(tk[nt - 1], "Media"))
		nt--;
	if (!su) {                                     /* not the expected shape: the line as it comes */
		snprintf(b, n, "%s%s", gT[i].name, sys ? " (Startup)" : "");
		return;
	}
	int vi = 0, vd = 0;
	char sz[32];
	sscanf(tk[su], "%d.%1d", &vi, &vd);
	if (vi >= 10 || !vd)
		snprintf(sz, sizeof(sz), "%d %s", vi + (vi >= 10 && vd >= 5), tk[su + 1]);
	else
		snprintf(sz, sizeof(sz), "%d.%d %s", vi, vd, tk[su + 1]);
	size_t k = 0;                                  /* r1 (D-006): the drive and its name first, the disk's id last */
	b[0] = 0;
	for (int j = su + 2; j < nt && k < n; j++)
		k += (size_t)snprintf(b + k, n - k, "%s%s", k ? " " : "", tk[j]);
	if (vol[0] && k < n)
		k += (size_t)snprintf(b + k, n - k, "%s\xE2\x80\x9C%s\xE2\x80\x9D", k ? " " : "", vol);
	if (k < n)
		k += (size_t)snprintf(b + k, n - k, "%s%s \xC2\xB7", k ? " \xC2\xB7 " : "", sz);
	for (int j = 1; j < su && k < n; j++)
		k += (size_t)snprintf(b + k, n - k, " %s", tk[j]);
	if (k < n)
		k += (size_t)snprintf(b + k, n - k, " (%s)", tk[0]);
	if (sys && k < n)
		snprintf(b + k, n - k, " (Startup)");
}
static void partTip(int i, char *b, size_t n) {     /* r1: the whole disk's name and size; else the script's own line */
	const char *s = gT[i].name, *m = strstr(s, " Media "), *z = m ? m + 7 : 0, *p = 0;
	for (const char *q = m ? 0 : strstr(s, " ("); q && !m; q = strstr(q + 1, " ("))   /* "NAME (250.1 GB)" */
		if (q[2] >= '0' && q[2] <= '9')
			m = q, z = q + 2;
	for (const char *q = s; m && !p && q + 4 <= m; q++)   /* the name starts after the partition's size */
		if (q[0] == ' ' && strchr("KMGT", q[1]) && q[2] == 'B' && q[3] == ' ')
			p = q + 4;
	int l = 0;
	while (z && z[l] && z[l] != ',' && z[l] != ')')
		l++;
	if (p && p < m)
		snprintf(b, n, "On the %.*s disk, %.*s in all.", (int)(m - p), p, l, z);
	else
		snprintf(b, n, "%s", s);
}
static void partTitles(void) {                 /* 2.9.8: the same items, new words (the selection stays) */
	for (int i = 0; i < gNT && i < (int)mGetLong(gPart, "numberOfItems"); i++) {
		char b[300];
		partTitle(i, b, sizeof(b));
		sdTitle(i, b, sizeof(b));                  /* sd7h */
		m1(((id (*)(id, SEL, long))objc_msgSend)(gPart, S("itemAtIndex:"), i), "setTitle:", ns(b));
	}
}
static void fillTargets(void) {
	char want[16];
	snprintf(want, sizeof(want), "%s", gWantT);
	m0(gPart, "removeAllItems");
	int sel = -1;
	for (int i = 0; i < gNT; i++) {
		char b[300];
		const char *w = gT[i].id;
		int sys = gSysDisk[0] && !strncmp(w, gSysDisk, strlen(gSysDisk)) && w[strlen(gSysDisk)] == 's';
		partTitle(i, b, sizeof(b));
		sdTitle(i, b, sizeof(b));                  /* sd7h */
		addItem(gPart, b);
		partTip(i, b, sizeof(b));
		m1(m0(gPart, "lastItem"), "setToolTip:", ns(b));
		if (want[0] && !strcmp(want, gT[i].id))
			sel = i;
		/* first time: this laptop's own EFI partition on 10.4 - 10.10, else the first USB stick */
		if (!want[0] && sel < 0 && (gModern ? !strcmp(gT[i].place, "external") : sys))
			sel = i;
	}
	if (!gNT)
		m1(gPart, "addItemWithTitle:", ns("No Disk Found"));
	mLong(gPart, "selectItemAtIndex:", sel >= 0 ? sel : 0);
	sdIcons();                                     /* sd7h */
}

static int gSrcFallback;
static int gInfoOn;                                /* r1: infoShow has run (advSet shows the line again only then) */
static void infoShow(void) {                   /* the line under the heading: this machine, and where the EFI files are */
	char b[1500], src[600];
	gInfoOn = 1;
	int det = gDetected[0] ? lapById(gDetected) : -1;
	{                                              /* shots7f I05: ~ for the home folder, a long path cut in the middle */
		const char *h = getenv("HOME");
		size_t hl = h ? strlen(h) : 0;
		if (hl > 1 && !strncmp(gSrc, h, hl) && (gSrc[hl] == '/' || !gSrc[hl]))
			snprintf(src, sizeof(src), "~%s", gSrc + hl);
		else
			snprintf(src, sizeof(src), "%s", gSrc);
		size_t sl = strlen(src);
		if (sl > 64) {
			char t[600];
			snprintf(t, sizeof(t), "%.28s\xE2\x80\xA6%s", src, src + sl - 33);
			snprintf(src, sizeof(src), "%s", t);
		}
		m1(gInfo, "setToolTip:", ns(gSrc));
	}
	snprintf(b, sizeof(b), "%s: %s %s%s%s. EFI files from: %s%s.%s", thisName(0), gDarwin >= 16 ? "macOS" : gDarwin >= 12 ? "OS X" : "Mac OS X", gOsVer,
		det >= 0 || realMac() || gNoPick ? ", " : "", det >= 0 ? gL[det].name : realMac() ? "a real Mac" :
		gNoPick ? "model not recognised" : "", src,
		/* 2.9.9.5 (27 Nov: a loose copy of the app silently used the older scripts installed on the laptop) */
		!gSrcFallback ? "" : gSrcNewer >= 0 ? " (not the folder this app is in)" : gSrcOverBeside == 1 ? " (newer than the files beside this app, by their build stamp)" :
		gSrcOverBeside == 2 ? " (the newer files, as you chose)" :
		" (not the folder this app is in; these files may be older)",
		"");
	if (!gAdv)                                     /* r1 (D-002): Basic leaves the folder out (it stays in the tooltip), not that the files are from elsewhere */
		snprintf(b, sizeof(b), "%s: %s %s%s%s.%s", thisName(0), gDarwin >= 16 ? "macOS" : gDarwin >= 12 ? "OS X" : "Mac OS X", gOsVer,
			det >= 0 || realMac() || gNoPick ? ", " : "", det >= 0 ? gL[det].name : realMac() ? "a real Mac" :
			gNoPick ? "model not recognised" : "",
			!gSrcFallback ? "" : gSrcNewer >= 0 ? " Using the files in another folder, not the one this app is in." :
			gSrcOverBeside == 1 ? " Using the newer files in another folder." : gSrcOverBeside == 2 ? " Using the newer files, as you chose." :
			" Using the files in another folder; they may be older.");
	if (!gOsVer[0]) {                              /* r1: the list is not in yet: no system to name */
		if (gAdv)
			snprintf(b, sizeof(b), "EFI files from: %s.", src);
		else
			b[0] = 0;
	}
	setText(gInfo, b);
	if (gNewerBtn) {
		char tip[1400];
		mBool(gNewerBtn, "setHidden:", gSrcNewer < 0);
		mBool(gNewerBtn, "setEnabled:", gSrcNewer >= 0 && !gBusy);
		((void (*)(id, SEL, NSRect))objc_msgSend)(gInfo, S("setFrame:"), R(100, 68, W - 120 - (gRuScript[0] ? 170 : 0) - (gSrcNewer >= 0 ? 170 : 0), 28));
		if (gSrcNewer >= 0) {
			snprintf(tip, sizeof(tip), "Use the EFI files and scripts in %s instead: %s", gCand[gSrcNewer].dir, gSrcWhy == 2 ?
				"their build stamp is newer than the ones in use." : "they look newer (a later version or date), but they "
				"carry no build stamp to be sure.");
			m1(gNewerBtn, "setToolTip:", ns(tip));
		}
	}
}
/* 26 Nov: Maker > era > model. The makers and eras come in the picker's order (gOrd); the model popup lists that maker's
   models of that era. selectLap sets all three for one laptop. */
static int sameStr(const char *a, const char *b) { return !strcmp(a, b); }
static char gMkKey[32][16], gEraKey[24][40];
static int gNMk, gNEra;
static const char *curMaker(void) { int i = selIndex(gMaker); return i >= 0 && i < gNMk ? gMkKey[i] : ""; }
static int makerIndex(const char *mk) { for (int i = 0; i < gNMk; i++) if (sameStr(gMkKey[i], mk)) return i; return 0; }
static int detL(void) { return gDetected[0] ? lapById(gDetected) : -1; }
static void fillModels(int want) {             /* the models of the chosen maker and era; want = a gL index to select */
	const char *mk = curMaker();
	int e = selIndex(gEra), sel = 0;
	m0(gLap, "removeAllItems");
	gNLap = 0;
	if (gNoPick || !mk[0]) {                       /* 2.9.9.11: not recognised: no model until the person picks one */
		m1(gLap, "addItemWithTitle:", ns(macMode() ? "Not Needed" : !mk[0] ? "Pick the Maker First" : "Pick the Model"));
		gLapMap[gNLap++] = -1;
	}
	for (int i = 0; i < gNOrd && mk[0]; i++) {
		int l = gOrd[i];
		if (!sameStr(gL[l].maker, mk) || (e >= 0 && e < gNEra && !sameStr(gL[l].era, gEraKey[e])))
			continue;
		char b[120];
		int me = gDetected[0] && !strcmp(gDetected, gL[l].id);
		snprintf(b, sizeof(b), "%s%s", gL[l].name, me ? " (This Laptop)" : "");   /* shots7f I04: one space */
		addItem(gLap, b);
		if (l == want)
			sel = gNLap;
		gLapMap[gNLap++] = l;
	}
	mLong(gLap, "selectItemAtIndex:", sel);
}
static void fillEras(int want) {
	const char *mk = curMaker();
	char det[40] = "";
	int d = detL(), sel = 0, di = -1;
	char dt[100] = "";
	if (d >= 0 && sameStr(gL[d].maker, mk))
		snprintf(det, sizeof(det), "%s", gL[d].era);
	m0(gEra, "removeAllItems");
	gNEra = 0;
	if (!mk[0])                                    /* 2.9.9.11: the "pick the maker" item */
		m1(gEra, "addItemWithTitle:", ns(macMode() ? "Not Needed" : "Pick the Maker First"));
	for (int i = 0; i < gNOrd && gNEra < 24 && mk[0]; i++) {
		int l = gOrd[i], k;
		if (!sameStr(gL[l].maker, mk))
			continue;
		for (k = 0; k < gNEra && !sameStr(gEraKey[k], gL[l].era); k++) ;
		if (k < gNEra)
			continue;
		snprintf(gEraKey[gNEra], sizeof(gEraKey[0]), "%s", gL[l].era);
		int y0 = 9999, y1 = 0, n = 0;              /* "2018 (Kaby Lake R)", "2019-2020 (Comet Lake)" with an en dash */
		for (int j = 0; j < gNOrd; j++) {
			int q = gOrd[j];
			if (sameStr(gL[q].maker, mk) && sameStr(gL[q].era, gL[l].era) && gL[q].year) {
				if (gL[q].year < y0) y0 = gL[q].year;
				if (gL[q].year > y1) y1 = gL[q].year;
				n++;
			}
		}
		char b[100];
		if (n && y0 != y1) snprintf(b, sizeof(b), gL[l].era[0] ? "%d\xE2\x80\x93%d (%s)" : "%d\xE2\x80\x93%d%s", y0, y1, gL[l].era);   /* r1 (D-014): the years first */
		else if (n) snprintf(b, sizeof(b), gL[l].era[0] ? "%d (%s)" : "%d%s", y0, gL[l].era);
		else snprintf(b, sizeof(b), "%s", gL[l].era[0] ? gL[l].era : "All Models");
		if (det[0] && sameStr(det, gL[l].era)) {   /* shots7f I04: " (This Laptop)" only while its model is not shown */
			di = gNEra;
			snprintf(dt, sizeof(dt), "%s (This Laptop)", b);
		}
		addItem(gEra, b);
		if (want >= 0 && sameStr(gL[want].maker, mk) ? sameStr(gL[want].era, gL[l].era) : det[0] && sameStr(det, gL[l].era))
			sel = gNEra;
		gNEra++;
	}
	mLong(gEra, "selectItemAtIndex:", sel);
	if (di >= 0 && di != sel)
		m1(((id (*)(id, SEL, long))objc_msgSend)(gEra, S("itemAtIndex:"), di), "setTitle:", ns(dt));
	fillModels(want);
}
static void macItem(void) {                    /* its title and the maker pop-up's width follow realMac() */
	if (gMacIdx < 0 || gMacIdx >= (int)mGetLong(gMaker, "numberOfItems"))
		return;
	char b[48];
	snprintf(b, sizeof(b), "%s", realMac() ? "This Mac (Extras Only)" : "A Real Mac (Extras Only)");   /* shots7f I04 */
	m1(((id (*)(id, SEL, long))objc_msgSend)(gMaker, S("itemAtIndex:"), gMacIdx), "setTitle:", ns(b));
	CGFloat mw = realMac() ? 240 : 200;              /* shots7f I04: the longer real-Mac title */
	((void (*)(id, SEL, NSRect))objc_msgSend)(gMaker, S("setFrame:"), R(CX, gLapY - 30, mw, 26));
	((void (*)(id, SEL, NSRect))objc_msgSend)(gEra, S("setFrame:"), R(CX + mw + 6, gLapY - 30, CW - mw - 6, 26));
}
static void fillMakers(void) {
	int d = detL();
	m0(gMaker, "removeAllItems");
	gNMk = 0;
	gMacIdx = -1;
	if (gNoPick && gNOrd) {                        /* 2.9.9.11: not recognised: the first item picks nothing */
		gMkKey[gNMk++][0] = 0;
		m1(gMaker, "addItemWithTitle:", ns("Pick the Maker"));
	}
	for (int i = 0; i < gNOrd && gNMk < 32; i++) {
		int l = gOrd[i], k;
		for (k = 0; k < gNMk && !sameStr(gMkKey[k], gL[l].maker); k++) ;
		if (k < gNMk)
			continue;
		char b[48];
		snprintf(gMkKey[gNMk++], sizeof(gMkKey[0]), "%s", gL[l].maker);
		snprintf(b, sizeof(b), "%s%s", gL[l].maker, d >= 0 && sameStr(gL[d].maker, gL[l].maker) ? " (This Laptop)" : "");
		addItem(gMaker, b);
	}
	if (!gNMk)
		m1(gMaker, "addItemWithTitle:", ns("No Laptop List"));
	gMacIdx = (int)mGetLong(gMaker, "numberOfItems");
	addItem(gMaker, "A Real Mac (Extras Only)");   /* r1 (D-011): macMode() goes by its index */
	macItem();
}
static void selectLap(int l) {                 /* maker, era and model of laptop l */
	if (l < 0 || l >= gNL)
		return;
	mLong(gMaker, "selectItemAtIndex:", makerIndex(gL[l].maker));
	fillEras(l);
}
static void sayReady(void);
static void makerPicked(id self, SEL _c, id sender) {
	int d = detL();
	fillEras(d >= 0 && sameStr(gL[d].maker, curMaker()) ? d : -1);
	refreshChoices();
	if (!gBusy && !gListing) {                     /* r1: also after an extras run: its line and full bar go */
		sayReady();
		bar(0, 0);
	} else if (macMode() || gMacSaid)
		sayReady();
}
static void eraPicked(id self, SEL _c, id sender) {
	fillModels(detL());
	refreshChoices();
}

/* missed-1: the System item for the OS X running now ("10.6-10.11", "10.12-26", "10.5" ...), -1 when none fits.
   Darwin 8-19 = 10.4-10.15, 20-24 = 11-15, 25+ = 26+ (Apple skipped 16-25). */
static int relKey(const char *s, int hi) {
	int a = atoi(s), b = 0;
	const char *d = strchr(s, '.');
	if (d) b = atoi(d + 1);
	else if (hi) b = 99;
	return a * 100 + b;
}
static int relForRunning(void) {
	int d = gDarwin, v;
	if (d < 8)
		return -1;
	v = d <= 19 ? 1000 + (d - 4) : d <= 24 ? (d - 9) * 100 : (d + 1) * 100;
	if (d <= 15)                                   /* 7e: "All releases" is the default for 10.4-10.11.6 */
		for (int i = 0; i < gNR; i++)
			if (!strcmp(gRl[i].rel, "any"))
				return i;
	for (int i = 0; i < gNR; i++) {
		const char *r = gRl[i].rel, *dash = strchr(r, '-');
		if (r[0] < '0' || r[0] > '9')
			continue;                              /* "dump" */
		int lo = relKey(r, 0), hi = dash ? relKey(dash + 1, 1) : strchr(r, '.') ? lo : relKey(r, 1);   /* "10.5": that minor only */
		if (v >= lo && v <= hi)
			return i;
	}
	return -1;
}
static void relOrder(void) {                     /* ui7m-c: main groups first (stable), gRelMain = how many */
	gRelMain = 0;
	for (int i = 0; i < gNR; i++)
		if (gRl[i].main == 1) {
			if (i != gRelMain) {
				__typeof__(gRl[0]) t = gRl[i];
				for (int j = i; j > gRelMain; j--)
					gRl[j] = gRl[j - 1];
				gRl[gRelMain] = t;
			}
			gRelMain++;
		}
	if (gRelMain >= gNR)
		gRelMain = 0;                              /* nothing behind More: list everything */
}
static void relFill(void) {
	m0(gRel, "removeAllItems");
	int k = gRelMain && !gRelAll ? gRelMain : gNR;
	for (int i = 0; i < k; i++)
		addItem(gRel, gRl[i].label);
	if (k < gNR)
		addItem(gRel, "More Releases\xE2\x80\xA6");
}
static void loadAll(void) {                    /* after the lists are in (listDone) */
	relOrder();
	relFill();
	if (!gNR)
		m1(gRel, "addItemWithTitle:", ns("No EFI Folder Next to This App"));
	else {
		int rp = relForRunning();                  /* missed-1: the running system, not the first item */
		if (rp >= 0 && gRelMain && !gRelAll && rp >= gRelMain) {   /* ui7m-c: only a single release fits it */
			gRelAll = 1;
			relFill();
		}
		mLong(gRel, "selectItemAtIndex:", rp >= 0 ? rp : 0);
	}
	if (!gNOrd)                                    /* an older install-efi.command: no P lines */
		for (int i = 0; i < gNL && gNOrd < MAXL; i++) {
			if (!gL[i].maker[0]) {
				const char *sp = strchr(gL[i].name, ' ');
				snprintf(gL[i].maker, sizeof(gL[i].maker), "%.*s", sp ? (int)(sp - gL[i].name) : 15, gL[i].name);
			}
			gOrd[gNOrd++] = i;
		}
	{   /* 26 Nov: this laptop (detected). 2.9.9.11 (an Inspiron 1525 got the 5920G's EFI): never the 5920G or the first
	       laptop in its place: when this laptop was not recognised, the window says so and nothing is picked */
		int det = detL();
		gNoPick = det < 0;
		fillMakers();
		if (det >= 0) selectLap(det);
		else {
			mLong(gMaker, "selectItemAtIndex:", realMac() && gMacIdx >= 0 ? gMacIdx : 0);
			fillEras(-1);
		}
	}
	m0(gBuild, "removeAllItems");
	m1(gBuild, "addItemWithTitle:", ns("Troubleshooting (Debug): Startup Text and a Log File"));
	if (gHaveRelease) {
		m1(gBuild, "addItemWithTitle:", ns("Everyday (Release): Quiet Start, No Logs"));
		mLong(gBuild, "selectItemAtIndex:", 1);    /* 2.8: Release unless asked (the owner's choice for every EFI) */
	}
	m1(gBuild, "addItemWithTitle:", ns("Troubleshooting with Hardware Dump"));
	fillTargets();
	infoShow();
}

/* 2.9.9.4 plainTxt (names inside double quotes in the root line) went in 2.9.9.9: every name is single-quoted (shq) */
/* ---- running install-efi.command as root ---- */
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
	if (gVlLoading) {                              /* devslots7e: a variant list still loading is not wanted */
		snprintf(p, sizeof(p), "%.58s.want", gVlFile);
		unlink(p);
		unlink(gVlFile);
	}
	runClean();                                    /* c7b I3: after the list above */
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
static int runRoot(const char *cmd) {          /* async root: 0 started (tick: / rootPoll tells how it ended), -1 not */
	if (!runDirOk(gRunDir))                        /* no private folder for its output: it is not started */
		return -1;
	static char g[130400];            /* 2.9.9.9: the command can be 130000 bytes (32 systems), each maybe escaped */
	if (!runDirRoot(gRunDir, cmd, g, sizeof(g)))   /* never run a command cut short */
		return -1;
	return rootLaunch(g);
}

enum { ST_IDLE, ST_CHECK, ST_PRECHECK, ST_INSTALL, ST_BACKUP, ST_EXTRAS, ST_XAPPS, ST_CLEAN, ST_RESCUE, ST_NVWEB };   /* ui7m-c4: ST_RESCUE */   /* xapps7h: ST_XAPPS; cleanup7h: ST_CLEAN */
static int gState, gSeq, gExit = -999;
/* 2.8: the extras (Extras/install-acer-extras.command, EFI5920G_EXTRAS words); gExMask bit i = gExItem[i] chosen,
   kept in the app's preferences. gPhase 2 = the extras part of a run; gEfiRc / gExRc = how each part ended. */
static const struct { const char *words, *title, *tip, *help; } gExItem[] = {
	{"app login", "AspireSMC in the menu bar, started at login",
		"Temperatures, fan, battery, brightness and radios in the menu bar.",
		"Shows temperatures, fan, battery and brightness in the menu bar."},
	{"pane", "AspireSMC preference pane",
		"Everything about the laptop, in System Settings (System Preferences before macOS 13).",
		"Adds a pane with everything about the laptop to System Settings (System Preferences before macOS 13)."},
	{"support", "This installer, USB Installer Maker and the log tools on %s",
		"Keeps a copy on the disk, so the pane\xE2\x80\x99s buttons work without this folder.",
		"Keeps a copy of these tools on the disk, so the pane\xE2\x80\x99s buttons work without this folder."},
	{"sleep", "Sleep and wake settings",
		"Settings for reliable sleep and wake; the disk picked in Startup Disk is remembered after a restart.",
		"Sets up reliable sleep and wake, and remembers the disk picked in Startup Disk."},
	{"fixes", "Laptop fixes",
		"Fixes for the Wi-Fi button, launch keys, webcam and display, each only where the system needs it.",
		"Small fixes for the keys, webcam, display and Wi-Fi button, each only where needed."},
};
#define NEX ((int)(sizeof(gExItem) / sizeof(gExItem[0])))
static int gExMask = (1 << NEX) - 1, gHaveEx, gPhase, gEfiRc = -999, gExRc = -999, gLpRc = -999, gExI = 1, gExN = 1;
static char gExScript[1200];
/* 2.9.2 (on request): gExAfter = the
   extras go in right after Install (the main window's tick and the sheet's are the same switch); a customised choice
   (some, not all) greys the main tick - the sheet decides then; "Also on ..." stays usable either way */
static int gExAfter = 1, gForceThis;
/* 2.9.8: a real Mac gets the menu bar app, the pane and this installer with its tools (bits 0 - 2); the sleep settings,
   the NVRAM hook and the laptop fixes are hackintosh things. gExMask keeps the owner's ticks for both kinds. */
#define EX_MAC 0x07
static int exAllowed(void) { return realMac() ? EX_MAC : (1 << NEX) - 1; }
static int exMaskNow(void) { return gExMask & exAllowed(); }
static int exBits(int m) {
	int n = 0;
	for (int i = 0; i < NEX; i++)
		n += (m >> i) & 1;
	return n;
}
static int exCount(void) { return exBits(exMaskNow()); }
static int exCustom(void) { int n = exCount(); return n > 0 && n < exBits(exAllowed()); }
static int exThis(void) { return gForceThis || mGetLong(gWithEx, "state") != 0; }
static void exWords(char *out, size_t n) {
	out[0] = 0;
	for (int i = 0; i < NEX; i++)
		if (exMaskNow() & (1 << i)) {
			size_t l = strlen(out);
			snprintf(out + l, n - l, "%s%s", l ? " " : "", gExItem[i].words);
		}
}
static void exInfoShow(void) {
	char b[300];
	int n = exCount();
	if (!gHaveEx)
		snprintf(b, sizeof(b), "Open the app from the EFI-5920G-READY folder to install the extras.");
	else if (realMac())                        /* 2.9.8 */
		snprintf(b, sizeof(b), n == exBits(EX_MAC) ? "A real Mac: the menu bar app, the pane and this installer (Apple\xE2\x80\x99s own "
			"power settings stay as they are)." : n ? "A real Mac: %d of %d chosen (Extras\xE2\x80\xA6 decides)." : "None chosen (Extras\xE2\x80\xA6 to "
			"choose).", n, exBits(EX_MAC));
	else
		snprintf(b, sizeof(b), n == NEX ? "All of them: the menu bar app, the pane, this installer, sleep settings and the "
			"laptop fixes." : n ? "%d of %d chosen: Extras\xE2\x80\xA6 decides whether they follow Install." : "None chosen (Extras\xE2\x80\xA6 to choose).", n, NEX);
	setText(gExInfo, b);
}
static void prefNum(const char *key, long *v, int set) {    /* 2.9.2: one number of org.acer5920g.installer */
	CFStringRef k = CFStringCreateWithCString(0, key, kCFStringEncodingUTF8);
	CFStringRef a = CFStringCreateWithCString(0, "org.acer5920g.installer", kCFStringEncodingUTF8);
	if (k && a && set) {
		long long w = *v;                        /* 2.9.9.9: 8 bytes on i386 too (long is 4 there) */
		CFNumberRef nmb = CFNumberCreate(0, kCFNumberSInt64Type, &w);
		if (nmb) {
			CFPreferencesSetAppValue(k, nmb, a);
			CFPreferencesAppSynchronize(a);
			CFRelease(nmb);
		}
	} else if (k && a) {
		CFTypeRef o = CFPreferencesCopyAppValue(k, a);
		long long m;
		if (o && CFGetTypeID(o) == CFNumberGetTypeID() && CFNumberGetValue((CFNumberRef)o, kCFNumberSInt64Type, &m))
			*v = (long)m;
		if (o) CFRelease(o);
	}
	if (k) CFRelease(k);
	if (a) CFRelease(a);
}
static void exSave(void) {
	CFStringRef k = CFStringCreateWithCString(0, "ExtrasMask", kCFStringEncodingUTF8);
	CFStringRef a = CFStringCreateWithCString(0, "org.acer5920g.installer", kCFStringEncodingUTF8);
	long long v = gExMask;
	CFNumberRef nmb = CFNumberCreate(0, kCFNumberSInt64Type, &v);
	if (k && a && nmb) {
		CFPreferencesSetAppValue(k, nmb, a);
		CFPreferencesAppSynchronize(a);
	}
	if (nmb) CFRelease(nmb);
	if (k) CFRelease(k);
	if (a) CFRelease(a);
}
static void exLoad(void) {
	CFStringRef k = CFStringCreateWithCString(0, "ExtrasMask", kCFStringEncodingUTF8);
	CFStringRef a = CFStringCreateWithCString(0, "org.acer5920g.installer", kCFStringEncodingUTF8);
	CFTypeRef v = (k && a) ? CFPreferencesCopyAppValue(k, a) : 0;
	long long m;
	if (v && CFGetTypeID(v) == CFNumberGetTypeID() && CFNumberGetValue((CFNumberRef)v, kCFNumberSInt64Type, &m))
		gExMask = (int)m & ((1 << NEX) - 1);
	if (v) CFRelease(v);
	if (k) CFRelease(k);
	if (a) CFRelease(a);
}
/* 2.8: a root run's output is kept in /Library/Logs/Acer5920G (the newest 5 of each kind; /tmp is emptied at restart)
   for collect-boot-logs (installers/) */
static const char *keepLog(const char *kind, const char *qout) {
	static char b[3][600];
	static int k;
	char *o = b[k++ % 3];
	snprintf(o, 600, "mkdir -p /Library/Logs/Acer5920G && cp %s \"/Library/Logs/Acer5920G/install-acer-efi-%s-$(date +%%Y%%m%%d-%%H%%M%%S).txt\"; "
		"ls -t /Library/Logs/Acer5920G/install-acer-efi-%s-* 2>/dev/null | tail -n +6 | while read f; do rm -f \"$f\"; done; ",
		qout, kind, kind);
	return o;
}
/* the extras part of a root command line: cd Extras && env ... bash ./install-acer-extras.command */
static void exCmdT(char *out, size_t n, const char *qprog, const char *target);
/* every extras run of this job (this system if ticked, then each other system if ticked), one after the other: "PHASE 2 i n"
   before each, "EXRC <worst>" at the end.
   2.9.9.9 (1529u): up to MAXO other systems, so the command is built from shell functions sent once (xr runs the extras
   script, xt sets up one other system) and one short "xt" line per system. xt mounts a partition that was not mounted,
   reads that system's own version, build and users, finds its Data volume on 10.15 and later, checks it is a writable
   installed system, runs the extras script with EFI5920G_TARGET_* (EXTRAS-TARGET-CONTRACT.md) and unmounts what it mounted.
   Every system ends as one line of the closing summary: OK, failed or skipped with the reason. Nothing is cut silently:
   a system whose line does not fit is said in the summary (and makes the run count as failed). */
static int exRuns(void) {
	/* the other systems only ride along with this one's extras: unticking "Then install the extras" means EFI only */
	return exThis() ? 1 + (mGetLong(gWithOther, "state") ? gNOS : 0) : 0;
}
static const char *exFuncs =
		"xmp() { diskutil info \"$1\" 2>/dev/null | sed -n 's/^ *Mount Point: *//p'; }; "
		"xg() { diskutil info \"$1\" 2>/dev/null | sed -n 's/^ *APFS Volume Group: *\\([-0-9A-Fa-f]*\\).*/\\1/p'; }; "
		"xt() { n=$((n+1)); echo \"PHASE 2 $n $nr\" >> \"$xp\"; echo; "
		"ot=; omine=; odv=; odm=; odmine=; ov=; ob=; ous=; owhy=; obad=; og=; odd=$4; "
		"if [ \"$1\" = u ]; then ot=$(xmp \"$2\"); "
		"case \"$ot\" in /*) ;; *) echo \"Mounting $3 ($2): it was not mounted.\"; diskutil mount \"$2\" 2>&1 && omine=1; ot=$(xmp \"$2\");; esac; "
		"else ot=$2; fi; "
		"case \"$ot\" in /*) ;; *) echo \"==== Extras: $3 ($2) ====\"; echo \"$3 could not be mounted, so it was not set up.\"; echo \"  $3 ($2): failed (could not be mounted)\" >> \"$sm\"; x=1; return 0;; esac; "
		"os=\"$ot/System/Library/CoreServices/SystemVersion\"; "
		"if [ -f \"$os.plist\" ]; then ov=$(defaults read \"$os\" ProductVersion 2>/dev/null); ob=$(defaults read \"$os\" ProductBuildVersion 2>/dev/null); fi; "
		"[ -n \"$odd\" ] || odd=$(diskutil info \"$ot\" 2>/dev/null | sed -n 's/^ *Device Identifier: *//p'); "
		"case \"$ov\" in 10.1[5-9]*|1[1-9]*|[2-9][0-9]*) "
		"osn=$(diskutil info \"$ot\" 2>/dev/null | sed -n 's/^ *Volume Name: *//p'); oc=$(echo \"$odd\" | sed 's/^\\(disk[0-9]*\\).*/\\1/'); "
		"og=$(xg \"$odd\"); [ -n \"$og\" ] || og=$(xg \"${odd%s[0-9]*}\"); "
		"for od in $(diskutil apfs list 2>/dev/null | sed -n \"s/.*(Role): *\\(${oc}s[0-9]*\\) (Data).*/\\1/p\"); do "
		"if [ -n \"$og\" ]; then [ \"$(xg \"$od\")\" = \"$og\" ] && { odv=$od; break; }; "
		"else on=$(diskutil info \"$od\" 2>/dev/null | sed -n 's/^ *Volume Name: *//p'); [ \"$on\" = \"$osn - Data\" ] && { odv=$od; break; }; fi; done; "
		"if [ -n \"$og\" ] && [ \"$og\" = \"$rg\" ]; then owhy=\"it is the system running now\"; "
		"elif [ -z \"$odv\" ]; then owhy=\"its own data volume was not found\"; obad=1; "
		"else odm=$(xmp \"$odv\"); "
		"case \"$odm\" in /*) ;; *) diskutil mount \"$odv\" 2>&1 && odmine=1; odm=$(xmp \"$odv\");; esac; "
		"case \"$odm\" in /*) [ \"$odm\" -ef /System/Volumes/Data ] && owhy=\"it is the system running now\";; "
		"*) odm=; owhy=\"its data volume is locked or would not mount: unlock it in Disk Utility with Mount and its password, then run again\"; obad=1;; esac; fi;; "
		"esac; ";
static const char *exFuncs2 =                  /* two strings: each under 4 KB, the most verify32 compares of one */
		"ow=${odm:-$ot}; "
		"if [ -n \"$owhy\" ]; then :; "
		"elif [ \"$ot\" -ef / ]; then owhy=\"it is the system running now\"; "
		"elif [ -z \"$ov\" ]; then owhy=\"no Mac OS X on it\"; "
		"elif [ -d \"$ot/System/Installation\" ] || [ -e \"$ot/.IAPhysicalMedia\" ] || ls -d \"$ot\"/Install*OS*.app >/dev/null 2>&1; then owhy=\"it is a Mac OS X installer\"; "
		"elif [ -d \"$ot/Backups.backupdb\" ] || [ -d \"$ow/Backups.backupdb\" ]; then owhy=\"it is a Time Machine backup\"; "
		"elif [ ! -d \"$ow/Users\" ]; then owhy=\"no Users folder, so not an installed system\"; "
		"elif ! ( : > \"$ow/.acer-efi-rw\" ) 2>/dev/null; then owhy=\"it can only be read, not written\"; obad=1; "
		"fi; rm -f \"$ow/.acer-efi-rw\" 2>/dev/null; "
		"for ou in \"$ow\"/Users/*; do ou=${ou##*/}; case \"$ou\" in Shared|Guest|.*|*[!A-Za-z0-9._-]*) continue;; esac; [ -d \"$ow/Users/$ou/Library\" ] && ous=\"$ous${ous:+ }$ou\"; done; "
		"echo \"==== Extras: $3 ($(osnm \"$ov\")) ====\"; "
		"if [ -n \"$owhy\" ]; then echo \"Not set up: $owhy.\"; if [ -n \"$obad\" ]; then echo \"  $3 (${odd:-?}): NOT set up ($owhy)\" >> \"$sm\"; x=1; "
		"else echo \"  $3 (${odd:-?}): skipped ($owhy)\" >> \"$sm\"; fi; "
		"else for oo in \"$ot\" \"$odm\"; do [ -n \"$oo\" ] && [ \"$(diskutil info \"$oo\" 2>/dev/null | sed -n 's/^ *Owners: *//p')\" = Disabled ] && { echo \"Turning on file ownership on $oo (system files need their owners).\"; diskutil enableOwnership \"$oo\"; }; done; "
		"echo \"Disk $odd, build ${ob:-?}, users: ${ous:-none}${odm:+, data volume $odm}\"; "
		"xr EFI5920G_SUMFILE=\"$sm\" EFI5920G_TARGET=\"$ot\" EFI5920G_TARGET_VER=\"$ov\" EFI5920G_TARGET_BUILD=\"$ob\" EFI5920G_TARGET_USERS=\"$ous\" EFI5920G_TARGET_DATA=\"$odm\" EFI5920G_TARGET_DEV=\"$odd\" EFI5920G_TARGET_NAME=\"$3\" EFI5920G_TARGET_MOUNTED_BY_APP=\"${omine:-0}\"; or=$?; "
		"if [ $or = 0 ]; then echo \"  $3 ($(osnm \"$ov\"), $odd): OK, finishes at its next start\" >> \"$sm\"; else echo \"  $3 ($(osnm \"$ov\"), $odd): failed (code $or)\" >> \"$sm\"; x=$or; fi; fi; "
		"if [ -n \"$owhy\" ]; then [ -n \"$odmine\" ] && diskutil unmount \"$odm\" >/dev/null 2>&1; [ -n \"$omine\" ] && diskutil unmount \"$ot\" >/dev/null 2>&1; "
		"elif [ -n \"$omine\" ]; then echo \"$3 stays mounted, so its apps and files can be opened from here.\"; fi; return 0; }; "
		"rg=; [ -d /System/Volumes/Data ] && rg=$(xg /System/Volumes/Data); ";
static int exAdd(char *out, size_t n, size_t keep, const char *piece) {   /* 0: did not fit (out unchanged) */
	size_t l = strlen(out), p = strlen(piece);
	if (l + p + keep >= n)
		return 0;
	memcpy(out + l, piece, p + 1);
	return 1;
}
static void exAll(char *out, size_t n, const char *qprog) {
	static char e[8000], p[16000];
	int nr = exRuns(), dropSys = 0, dropNote = 0, bad;
	const size_t keep = 1200;                      /* the summary lines at the end always fit */
	out[0] = 0;
	if (gSrcFallback) {                            /* ui7m-b2: the extras of Install only from the files beside this app */
		snprintf(out, n, "echo \"Install Extras needs the whole EFI-5920G-READY folder or disk image (this copy was using older files from another folder). Open Install Acer EFI from there. Nothing was set up.\"; x=1; ");
		goto end;
	}
	exCmdT(e, sizeof(e), qprog, 0);
	/* nr is written 5 wide inside $(( )) so it can be lowered below when a system's line does not fit */
	bad = strlen(e) >= sizeof(e) - 1;
	bad |= snprintf(p, sizeof(p), "x=0; n=0; nr=$((%5d)); xp=%s; sd=$(mktemp -d /tmp/acer-efi-sum.XXXXXX 2>/dev/null) || { sd=/tmp/acer-efi-sum-$$; mkdir -m 700 \"$sd\" || sd=; }; sm=${sd:+$sd/sum}; sm=${sm:-/dev/null}; "
		": > \"$sm\"; osnm() { case \"$1\" in 10.[0-7]|10.[0-7].*) echo \"Mac OS X $1\";; 10.[89]|10.[89].*|10.1[01]|10.1[01].*) echo \"OS X $1\";; ''|\\?) echo \"?\";; *) echo \"macOS $1\";; esac; }; xr() { ( %s ); }; %s%s", nr, qprog, e, exFuncs, exFuncs2) >= (int)sizeof(p);
	if (bad || !exAdd(out, n, keep, p)) {          /* never run half a command */
		snprintf(out, n, "echo \"The extras command did not fit: nothing was set up.\"; x=1; ");
		goto end;
	}
	if (exThis()) {
		char qn[200];
		shq(thisName(0), qn, sizeof(qn));
		snprintf(p, sizeof(p), "n=$((n+1)); echo \"PHASE 2 $n $nr\" >> \"$xp\"; tn=%s; tv=$(sw_vers -productVersion 2>/dev/null); "
			"tvn=$(osnm \"$tv\"); echo \"==== Extras: $tn ($tvn, running now) ====\"; xr EFI5920G_SUMFILE=\"$sm\"; r=$?; if [ $r = 0 ]; then "
			"echo \"  $tn ($tvn, running now): OK\" >> \"$sm\"; else echo \"  $tn ($tvn, running now): "
			"failed (code $r)\" >> \"$sm\"; x=$r; fi; ", qn);
		exAdd(out, n, keep, p);
	}
	if (exThis() && !mGetLong(gWithOther, "state"))     /* deploy1 */
		for (int i = 0; i < gNOS; i++) {
			char t[400], q[1700];
			snprintf(t, sizeof(t), "  %s: NOT set up (\"Every other system too\" was off)", gOS[i].name);
			shq(t, q, sizeof(q));
			snprintf(p, sizeof(p), "echo %s >> \"$sm\"; ", q);
			if (!exAdd(out, n, keep, p))
				dropNote++;
		}
	if (exThis() && mGetLong(gWithOther, "state")) {
		for (int i = 0; i < gNOS; i++) {
			char qa[1100], qn[400], qd[120];
			shq(gOS[i].unmounted ? gOS[i].dev : gOS[i].path, qa, sizeof(qa));
			shq(gOS[i].name, qn, sizeof(qn));
			shq(gOS[i].dev, qd, sizeof(qd));
			snprintf(p, sizeof(p), "xt %s %s %s %s; ", gOS[i].unmounted ? "u" : "o", qa, qn, qd);
			if (!exAdd(out, n, keep, p))
				dropSys++;
		}
		for (int i = 0; i < gNSkip; i++) {         /* passed over when listed: in the summary with the reason */
			char t[400], q[1700];
			int locked = !strncmp(gSkip[i].why, "locked", 6);   /* a real system left out: the run is not "all done" */
			snprintf(t, sizeof(t), "  %s (%s): %s (%s)", gSkip[i].name, gSkip[i].dev, locked ? "NOT set up" : "skipped",
				gSkip[i].why);
			shq(t, q, sizeof(q));
			snprintf(p, sizeof(p), "echo %s >> \"$sm\"; %s", q, locked ? "x=1; " : "");
			if (!exAdd(out, n, keep, p))
				dropNote++;
		}
		if (dropSys) {                             /* the progress bar counts only what runs */
			char *f = strstr(out, "nr=$((");
			if (f) {
				char d[8];
				snprintf(d, sizeof(d), "%5d", nr - dropSys);
				memcpy(f + 6, d, 5);
			}
		}
	}
end:
	{
		char t[700] = "";
		size_t k = 0;
		int more = exThis() && mGetLong(gWithOther, "state") ? gNOSDropped : 0;
		if (dropSys)
			k += snprintf(t + k, sizeof(t) - k, "echo \"  %d system(s) NOT set up: the command for one run is full. Run Install "
				"Extras Now again for them.\" >> \"$sm\"; x=1; ", dropSys);
		if (more && k < sizeof(t))
			k += snprintf(t + k, sizeof(t) - k, "echo \"  %d more system(s) found but NOT set up: one run sets up at most %d. "
				"Unmount the ones that are done and run it again.\" >> \"$sm\"; x=1; ", more, MAXO);
		if (dropNote && k < sizeof(t))
			snprintf(t + k, sizeof(t) - k, "echo \"  (%d partition(s) passed over when listed are not named here: no room "
				"left; Rescan shows them.)\" >> \"$sm\"; ", dropNote);
		snprintf(p, sizeof(p), "%secho; echo \"==== Summary: every system ====\"; cat \"$sm\"; [ -n \"$sd\" ] && rm -f \"$sd/sum\" && rmdir \"$sd\"; "
			"echo \"EXRC $x\" >> %s; ", t, qprog);
		size_t l = strlen(out);
		snprintf(out + l, n - l, "%s", p);          /* keep (1200) is reserved for this */
	}
}
static void exCmdT(char *out, size_t n, const char *qprog, const char *target) {
	const char *home = getenv("HOME"), *user = getenv("USER");
	char qd[1300], qh[700], qu[200], words[120], qw[200];
	char d[1200];
	snprintf(d, sizeof(d), "%s", gExScript);
	char *sl = strrchr(d, '/');
	if (sl) *sl = 0;
	shq(d, qd, sizeof(qd));
	shq(home ? home : "", qh, sizeof(qh));
	shq(user ? user : "", qu, sizeof(qu));
	exWords(words, sizeof(words));
	shq(words, qw, sizeof(qw));
	/* 2.9.8: Extras... said what this is: a real Mac, or (when machine-kind.sh took it for one) a PC hackintosh after all */
	const char *mk = realMac() ? " EFI5920G_MACHINE=mac" : !strcmp(gMach, "mac") ? " EFI5920G_MACHINE=pc" : "";
	/* 2.9.9.9: "$@" = xt's EFI5920G_TARGET_* for another system (none for the one running now) */
	snprintf(out, n, "cd %s && " SAFE_SCRIPT("./install-acer-extras.command", "install-acer-extras.command") "%s \"$@\" "
		"EFI5920G_EXTRAS=%s EFI5920G_USER=%s EFI5920G_UID=%u EFI5920G_HOME=%s "
		"EFI5920G_APP_FLAVOUR=%s" ACER_VERBOSE_ENV " EFI5920G_PROGRESS=%s%s%s%s /bin/bash ./install-acer-extras.command; r=$?; "
		/* as7g: what the extras put in place came from a download: without com.apple.quarantine it opens without
		   "damaged" or App Translocation, and its privacy answers stay with the installed copy */
		"if [ -x /usr/bin/xattr ]; then for q in /Applications/AspireSMC.app '/Applications/Install Acer EFI.app' "
		"'/Applications/USB Installer Maker.app' '/Applications/Collect Logs.app' /Library/PreferencePanes/AspireSMC.prefPane "
		"'/Library/Application Support/Acer5920G/EFI-Installer' "
		"%s/Applications/AspireSMC.app %s/Library/PreferencePanes/AspireSMC.prefPane; do "
		"[ -e \"$q\" ] && /usr/bin/env -i PATH=/usr/bin:/bin:/usr/sbin:/sbin /usr/bin/xattr -dr com.apple.quarantine \"$q\" 2>/dev/null; done; fi; exit $r",
		qd, rootEnv(home ? home : "/tmp"), qw, qu, getuid(), qh, appFlavour7j(), qprog,
		target ? " EFI5920G_TARGET=" : "", target ? target : "", mk, qh, qh);
}
static char gProg[256], gOut[256], gRun[64000];
static void runClean(void) {                   /* quitting: the folder goes, unless a root job still writes in it */
	char p[80];
	if (!gRunDir[0] || gState != ST_IDLE)
		return;
	if (runDirOk(gRunDir)) {                       /* c7b I3: with whatever is left in it; the name is mkdtemp's own */
		snprintf(p, sizeof(p), "/bin/rm -rf '%s'", gRunDir);
		system(p);
	}
	gRunDir[0] = 0;
}
static long gProgOff, gOutOff;
static int gBootChosen;                        /* the boot code is part of this install */

static void presets(char *out, size_t n, int boot) {
	int t = curT(), r = curR(), l = curL(), m = selIndex(gModel);
	char qp[40], qr[40], ql[100];
	shq(t >= 0 ? gT[t].id : "", qp, sizeof(qp));
	shq(r >= 0 ? gRl[r].rel : "any", qr, sizeof(qr));
	shq(l >= 0 ? gL[l].id : "", ql, sizeof(ql));     /* 2.9.9.11: never a 5920G in place of no laptop (start refuses it) */
	int sn = selIndex(gSerial);
	if (isMore(l)) {                               /* 26 Nov: its ready EFI; only the serial numbers are a choice */
		snprintf(out, n, "EFI5920G_PRESET_PART=%s EFI5920G_PRESET_LAPTOP=%s EFI5920G_PRESET_BOOT=file%s%s", qp, ql, devEnv(),
			sn == 1 ? " EFI5920G_SMBIOS_MODE=retain" : sn == 2 ? " EFI5920G_SMBIOS_MODE=generate" : "");
		return;
	}
	snprintf(out, n, "EFI5920G_PRESET_PART=%s EFI5920G_PRESET_REL=%s EFI5920G_PRESET_KIND=%s EFI5920G_PRESET_BUILD=%s "
		"EFI5920G_PRESET_LAPTOP=%s EFI5920G_PRESET_BOOT=%s%s%s%s%s", qp, qr, kindEnv(),
		gHaveRelease && selIndex(gBuild) == 1 ? "release" : "debug", ql, boot ? "full" : "file",
		gCfPath[0] ? "" : m == 1 ? " EFI5920G_PRESET_MODEL=mbp41" : m == 2 ? " EFI5920G_PRESET_MODEL=mbp51" :   /* alt7e */
		m == 3 ? " EFI5920G_PRESET_MODEL=mb41" : m == 4 ? " EFI5920G_PRESET_MODEL=mbp31" : "",
		gCfPath[0] ? cfEnv() : lpVarEnv() ? lpVarEnv() : devHwEnv(), biosEnv(),   /* lp7l: the 5920G root-patch variant */  /* alt7e: the other setup in place of a variant; devslots7e: + devices */
		sn == 1 ? " EFI5920G_SMBIOS_MODE=retain" : sn == 2 ? " EFI5920G_SMBIOS_MODE=generate" : "");
	if (wantDump()) {
		size_t k = strlen(out);
		snprintf(out + k, n - k, " EFI5920G_AUTODUMP=1");
	}
}
/* 2.8.1 (21 Nov logs: three installs in a row put the Debug build on the ESP, and the saved logs did not say what the
   window had asked for): the window's choices, the first line of every run's output and of its saved log */
/* UI round 3: the version in the log header comes from the running app's Info.plist (it was typed in and went stale) */
static const char *appVer(void) {
	id v = m1(m0(C("NSBundle"), "mainBundle"), "objectForInfoDictionaryKey:", ns("CFBundleShortVersionString"));
	const char *s = v ? utf8(v) : 0;
	return s && s[0] ? s : "?";
}
static void choices(char *out, size_t n, int state, int boot) {
	int t = curT(), r = curR(), l = curL(), m = selIndex(gModel);
	char w[120];
	size_t k;
	exWords(w, sizeof(w));
	snprintf(out, n, "Install Acer EFI %s - %s", appVer(), state == ST_INSTALL ? "Install" : state == ST_BACKUP ? "Back Up" :
		state == ST_EXTRAS ? "Install Extras" : "Check");
	if (state != ST_EXTRAS && t >= 0) {
		k = strlen(out);
		snprintf(out + k, n - k, " | partition %s (%s, %s)", gT[t].id, gT[t].name, gT[t].place);
		if (state != ST_BACKUP && isMore(l)) {     /* 26 Nov */
			int sn = selIndex(gSerial);
			k = strlen(out);
			snprintf(out + k, n - k, " | laptop: %s (its ready EFI, %s%s) | serial numbers: %s", gL[l].name, gL[l].mac,
				gL[l].lsmc ? ", LaptopSMC" : "", sn == 1 ? "kept from the partition" : sn == 2 ? "new ones generated" : "as the EFI comes");
		} else if (state != ST_BACKUP) {
			k = strlen(out);
			int sn = selIndex(gSerial);
			snprintf(out + k, n - k, " | system: %s, %s | laptop: %s | Mac model: %s | serial numbers: %s | startup: %s | boot code: %s",
				r >= 0 ? gRl[r].label : "all releases", kindWords(),
				l >= 0 ? gL[l].name : "?", m == 1 ? "MacBookPro4,1" : m == 2 ? mac51(l) : m == 3 ? "MacBook4,1" : m == 4 ? "MacBookPro3,1" : "automatic",
				sn == 1 ? "kept from the partition" : sn == 2 ? "new ones generated" : "as the EFI comes",
				gHaveRelease && selIndex(gBuild) == 1 ? "Everyday (Release)" : wantDump() ? "Troubleshooting (Debug) + hardware dump "
				"at every start" : "Troubleshooting (Debug)",
				boot ? "boot file and boot sectors" : "boot file");
			k = strlen(out);                       /* 2.9.4 */
			if (gCfPath[0]) snprintf(out + k, n - k, " | other setup: %s (%s)", gCfName, gCfPath);   /* alt7e */
			else if (leoSuffix()) snprintf(out + k, n - k, " | 10.5: %s", gLeoV[selIndex(gLeo)].title);
			else if (hwSuffix()) snprintf(out + k, n - k, " | variant: %s", hwSuffix());
			k = strlen(out);
			if (*biosEnv()) snprintf(out + k, n - k, " | BIOS: %s", selIndex(gBios) == 1 ? "modded" : "stock");
		}
		if (state != ST_BACKUP) {                  /* devslots7e */
			k = strlen(out);
			devLog(out + k, n - k);
		}
	}
	if (state == ST_EXTRAS || (state == ST_INSTALL && gHaveEx && exMaskNow() && exRuns())) {
		k = strlen(out);
		snprintf(out + k, n - k, " | extras: %s on%s%s%s", w, exThis() ? " " : "", exThis() ? thisLog(1) : "",
			realMac() ? " (a real Mac)" : "");
		if (exThis() && mGetLong(gWithOther, "state"))
			for (int i = 0; i < gNOS; i++) {
				k = strlen(out);
				snprintf(out + k, n - k, "%s %s (%s)", i || exThis() ? "," : "", gOS[i].name, gOS[i].unmounted ? "not mounted" :
					gOS[i].ver);
			}
	}
	k = strlen(out);
	snprintf(out + k, n - k, " | from %s", gSrc);
}
static int start(int state, int boot) {
	const char *home = getenv("HOME");
	char q1[300], q2[300], qs[1100], qh[700], pre[600], extra[80];
	static char cmd[130000], ex[121000], ch[8000], qch[33000];   /* 2.9.9.9: room for 32 other systems (exAll) */
	int t = curT();
	if (t < 0 && state != ST_EXTRAS)
		return -1;
	if ((state == ST_CHECK || state == ST_PRECHECK || state == ST_INSTALL) && (curL() < 0 ||   /* 2.9.9.11 */
	    (kindSel() == 1 && !isMore(curL()) && isInternal(t))))
		return -2;                                 /* no laptop picked, or the installer on an internal disk: nothing runs */
	gSeq++;
	snprintf(gProg, sizeof(gProg), "%s/%d.progress", runDir(), gSeq);
	snprintf(gOut, sizeof(gOut), "%s/%d.out", runDir(), gSeq);
	gProgOff = gOutOff = 0;
	gExit = -999;
	gRun[0] = 0;
	shq(gProg, q1, sizeof(q1));
	shq(gOut, q2, sizeof(q2));
	shq(gSrc, qs, sizeof(qs));
	shq(home ? home : "/tmp", qh, sizeof(qh));
	gPhase = state == ST_EXTRAS ? 2 : 1;
	gEfiRc = gExRc = gLpRc = -999;
	choices(ch, sizeof(ch), state, boot);
	shq(ch, qch, sizeof(qch));
	if (state == ST_EXTRAS) {                      /* the extras on their own */
		exAll(ex, sizeof(ex), q1);
		snprintf(cmd, sizeof(cmd), "rm -f %s %s; ( echo %s; echo; %s%s"
			"echo \"EXIT $x\" >> %s ) > %s 2>&1 < /dev/null &", q1, q2, qch, ex, keepLog("extras", q2), q1, q2);
		int r = runRoot(cmd);
		if (r == 0)
			gState = state;
		return r;
	}
	if (state == ST_BACKUP) {
		char qp[40];
		shq(gT[t].id, qp, sizeof(qp));
		snprintf(pre, sizeof(pre), "EFI5920G_PRESET_PART=%s EFI5920G_PRESET_BACKUP=1", qp);
		extra[0] = 0;
	} else {
		presets(pre, sizeof(pre), boot);
		{                                          /* ui7j: debug or release copies of the apps, as the build picked */
			size_t k = strlen(pre);
			snprintf(pre + k, sizeof(pre) - k, " EFI5920G_APP_FLAVOUR=%s%s", appFlavour7j(), ACER_VERBOSE_ENV);
		}
		if (gAskEnv[0]) {                          /* ui7j: Yes to the script's question, for this job */
			size_t k = strlen(pre);
			snprintf(pre + k, sizeof(pre) - k, " %s", gAskEnv);
		}
		if (state == ST_INSTALL) {
			char whole[16];
			snprintf(whole, sizeof(whole), "%s", gT[t].id);
			char *s = strchr(whole + 4, 's');      /* disk1s1 -> disk1 */
			if (s)
				*s = 0;
			snprintf(extra, sizeof(extra), "EFI5920G_PRESET_YES=%s", whole);
		} else
			snprintf(extra, sizeof(extra), "EFI5920G_PLAN_ONLY=1");
	}
	ex[0] = 0;
	if (state == ST_INSTALL && gHaveEx && exMaskNow() && exRuns()) {   /* 2.8: then the extras, same run */
		static char e[120000];
		exAll(e, sizeof(e), q1);
		snprintf(ex, sizeof(ex), "if [ $rc = 0 ]; then %s fi; ", e);
	}
	if (state == ST_INSTALL) {                     /* lp7l: Root Patches... on: the engine and files, after a good install */
		size_t k = strlen(ex);
		lpStage(ex + k, sizeof(ex) - k);
	}
	int cn = snprintf(cmd, sizeof(cmd), "rm -f %s %s; ( echo %s; echo; cd %s && "
		SAFE_SCRIPT("./install-efi.command", "install-efi.command") "%s SUDO_UID=%u SUDO_GID=%u EFI5920G_GUI=1 "
		"EFI5920G_PLAIN=1 EFI5920G_PROGRESS=%s %s %s /bin/bash ./install-efi.command; rc=$?; echo \"EFIRC $rc\" >> %s; %s%s"
		"echo \"EXIT $rc\" >> %s ) > %s 2>&1 < /dev/null &", q1, q2, qch, qs, rootEnv(home ? home : "/tmp"), getuid(), getgid(),
		q1, extra, pre, q1, clTidyAppend(ex, sizeof(ex), state), keepLog(state == ST_INSTALL ? "install" : state == ST_BACKUP ? "backup" : "check", q2), q1, q2);
	if (cn < 0 || (size_t)cn >= sizeof(cmd))      /* review 5: never run a command cut short (as root) */
		return -1;
	int r = runRoot(cmd);
	if (r == 0)
		gState = state;
	return r;
}

/* lines appended to a file since the last look */
static void readNew(const char *path, long *off, void (*line)(char *)) {
	FILE *f = fopen(path, "r");
	if (!f)
		return;
	char b[800];
	long pos = 0;
	while (fgets(b, sizeof(b), f)) {
		long l = (long)strlen(b);
		if (pos >= *off && l && b[l - 1] == '\n') {   /* whole lines only (the writer may be in the middle of one) */
			line(b);
			*off = pos + l;
		}
		pos += l;
	}
	fclose(f);
}
static void progLine(char *l) {
	chomp(l);
	if (!strncmp(l, "EXIT ", 5)) {
		gExit = atoi(l + 5);
		return;
	}
	if (!strncmp(l, "EFIRC ", 6)) { gEfiRc = atoi(l + 6); return; }
	if (!strncmp(l, "EXRC ", 5)) { gExRc = atoi(l + 5); return; }
	if (!strncmp(l, "LPRC ", 5)) { gLpRc = atoi(l + 5); return; }   /* 0 = the root patches are staged */
	if (!strncmp(l, "PHASE 2", 7)) {               /* "PHASE 2 <run> <runs>" */
		gPhase = 2;
		gExI = 1; gExN = 1;
		sscanf(l + 7, "%d %d", &gExI, &gExN);
		if (gExN < 1) gExN = 1;
		if (gExI < 1 || gExI > gExN) gExI = 1;
		return;
	}
	if (l[0] == 'P' && l[1] == ' ') {
		int pct = atoi(l + 2);
		const char *t = l + 2;
		while (*t && *t != ' ') t++;
		while (*t == ' ') t++;
		int withEx = gState == ST_INSTALL && gHaveEx && exMaskNow() && exRuns();
		double ex0 = gState == ST_EXTRAS ? 0 : 70, exw = gState == ST_EXTRAS ? 100 : 30;   /* the extras' share of the bar */
		double exv = ex0 + exw * ((gExI - 1) + pct / 100.0) / gExN;
		double v = gState == ST_EXTRAS ? exv : gState == ST_INSTALL ? (withEx ? (gPhase == 2 ? exv : pct * 0.7) : pct) :
			gState == ST_BACKUP ? pct : pct * 0.5;
		bar(v, 0);
		char s[300];
		size_t tl = strlen(t);                    /* 2.9.8: "Copying..." came out as "Copying......" */
		int ends = tl && (t[tl - 1] == '.' || t[tl - 1] == ':' || t[tl - 1] == '!' || t[tl - 1] == '?' ||
			(tl >= 3 && !strcmp(t + tl - 3, "\xE2\x80\xA6")));
		snprintf(s, sizeof(s), "%s%s", t, ends ? "" : strcmp(t, "Done") ? "\xE2\x80\xA6" : ".");
		{                                          /* shots7f I08: the script's "this Mac" and "..." in the window's words */
			char w[340], *q;
			size_t k = 0;
			for (const char *c = s; *c && k + 4 < sizeof(w); c++) {
				if (!strncmp(c, "...", 3)) {
					k += (size_t)snprintf(w + k, sizeof(w) - k, "\xE2\x80\xA6");
					c += 2;
				} else if (!strncmp(c, "this Mac", 8) && !realMac()) {
					k += (size_t)snprintf(w + k, sizeof(w) - k, "%s", thisName(1));
					c += 7;
				} else
					w[k++] = *c;
			}
			w[k < sizeof(w) ? k : sizeof(w) - 1] = 0;
			if ((q = strstr(w, "\xE2\x80\xA6\xE2\x80\xA6")) != 0)   /* "Copying..." + "\xE2\x80\xA6" */
				for (char *d = q + 3; (*d = d[3]) != 0; d++)
					;
			say(w);
		}
	}
}
static void outLine(char *l) {
	char c[800];
	size_t o = 0;
	for (const char *p = l; *p && o + 2 < sizeof(c); p++) {   /* no terminal control sequences */
		if (*p == 0x1B) {
			p++;
			if (*p == '[') { p++; while (*p && !((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z'))) p++; }
			if (!*p) break;
			continue;
		}
		if (*p == '\r')
			continue;
		c[o++] = *p;
	}
	c[o] = 0;
	if (gState == ST_XAPPS && xaLine(c))           /* xapps7h: the script's @@ lines go to the sheet */
		return;
	if (gState == ST_RESCUE && ruLine(c))          /* ui7m-c4 */
		return;
	if (gState == ST_NVWEB) {                      /* nvweb: read, and logged as they are */
		nvLine(&gNvRun, c, thisName(1));
		nvSync();
	}
	if (gState == ST_CLEAN || gState == ST_INSTALL)   /* cleanup7h: REMOVED / SKIPPED / FAILED counted (and logged) */
		clLine(c);
	size_t r = strlen(gRun);
	snprintf(gRun + r, sizeof(gRun) - r, "%s", c);
	if (strncmp(c, "EFI5920G:OTHEREFI=", 18))       /* other23: that one is for this window, not for the log */
		textAdd(c);
}

static void finishIdle(void) {
	gAskEnv[0] = 0;                                /* ui7j: an answer counts for one job only */
	gState = ST_IDLE;
	gBusy = 0;
	refreshChoices();
}
static void installNow(int boot);
/* r1: an alert whose button replaces an EFI: Return never installs, Escape cancels (the answers' codes stay as they are) */
static id gSheet, gCfSheet, gXaSheet, gClSheet, gLpSheet, gNvSheet, gRuSheet;
static id gTarget;
static long askRun(id al) {                        /* r2: our questions slide from the window; with another sheet open, the plain alert */
	id s[] = {gSheet, gCfSheet, gXaSheet, gClSheet, gLpSheet, gNvSheet, gRuSheet};
	for (int i = 0; i < 7; i++)
		if (s[i] && ((BOOL (*)(id, SEL))objc_msgSend)(s[i], S("isVisible")))   /* sel-ok: panels (NSWindow 10.0) */
			return mGetLong(al, "runModal");
	return ask7jRun(al, gWin, gTarget);
}
static void noReturn(id al, id act) {
	mLong(al, "setAlertStyle:", 2);                /* critical */
	uiThDestructive(act);
	m1(act, "setKeyEquivalent:", ns(""));
}
static void confirmInstall(void) {
	int t = curT(), r = curR();
	int haveBoot = 1;
	const char *tl = strstr(gRun, "\nTARGET ");
	if (tl) {                                     /* TARGET part whole efi oc boot */
		int k = 0;
		for (const char *p = tl + 8; *p && *p != '\n'; p++)
			if (*p == ' ') {
				k++;
				if (k == 4)
					haveBoot = p[1] == '1';
			}
	}
	char msg[200], inf[1600], sysWords[700], pt[300];
	int sys = onSysDisk(t), l = curL();
	if (t < 0 || l < 0 || (r < 0 && !isMore(l)) || (kindSel() == 1 && !isMore(l) && isInternal(t))) {   /* 2.9.9.11 */
		say(t < 0 || (r < 0 && !isMore(l)) ? "Not installed: the partition or the system is no longer there. Nothing was "
			"written." : l < 0 ? "Not installed: no laptop is picked. Nothing was written." : "Not installed: Installer (USB stick) "
			"can\xE2\x80\x99t be used on an internal disk. Nothing was written.");
		bar(0, 0);
		finishIdle();
		return;
	}
	/* 2.9.9.11: the laptop and whether this is an internal disk, in so many words */
	partTitle(t, pt, sizeof(pt));
	snprintf(sysWords, sizeof(sysWords), "\n\nFor: %s.\nPartition: %s.\nDisk: %s%s%s.", gL[l].name, pt, isInternal(t) ? "internal (inside " :
		"a USB stick or external disk", isInternal(t) ? thisName(1) : "", isInternal(t) ? (sys ? "), the disk it starts from" :
		")") : "");
	if (isMore(l)) {                               /* 26 Nov: a ready EFI: no release, build or boot code to confirm */
		snprintf(msg, sizeof(msg), "Install on %s?", gT[t].id);
		snprintf(inf, sizeof(inf), "The %s EFI, as made for that laptop.\n\n"
			"The EFI on this partition is replaced; the one there now is saved to 5920G-EFI-backups in your home "
			"folder first. Not tested on this model: keep another way to start it until it has started once.%s",
			gL[l].name, sysWords);
		id al = m0(m0(C("NSAlert"), "alloc"), "init");
		m1(al, "setMessageText:", ns(msg));
		m1(al, "setInformativeText:", ns(inf));
		id act = m1(al, "addButtonWithTitle:", ns("Install"));
		m1(al, "addButtonWithTitle:", ns("Cancel"));
		noReturn(al, act);
		long a = askRun(al);
		m0(al, "release");
		if (a == 1000)
			installNow(0);
		else {
			say("Cancelled: nothing was written.");
			bar(0, 0);
			finishIdle();
		}
		return;
	}
	/* 2.9.4's "Keep the Installer" for the startup disk went in 2.9.9.11: the installer start-up never goes on an
	   internal disk (refused above and greyed out in the window) */
	snprintf(msg, sizeof(msg), "Install on %s?", gT[t].id);
	snprintf(inf, sizeof(inf), "%s, %s, %s.\n\nThe EFI on this partition is replaced; the one there now is saved "
		"to 5920G-EFI-backups in your home folder first.%s%s%s",
		gCfPath[0] ? gCfName : gRl[r].label, gCfPath[0] ? "in place of the normal setup" : kindSel() == 1 ? "for the installer" : kindSel() == 2 ? "for the installed system" :
		gAdv || (r >= 0 && gRl[r].mkext) ? "for the installed system (fallback)" : "for the installed system",
		gHaveRelease && selIndex(gBuild) == 1 ? "everyday startup" : "troubleshooting startup",
		gBootChosen ? "\n\nThe boot code is written too; the old one is saved first." : "",
		!gBootChosen && !haveBoot ? "\n\nThis partition can\xE2\x80\x99" "t start the laptop yet. Choose Install with Boot Code "
			"for a new stick or disk." : "",
		sysWords);
	id al = m0(m0(C("NSAlert"), "alloc"), "init");
	m1(al, "setMessageText:", ns(msg));
	m1(al, "setInformativeText:", ns(inf));
	int three = !gBootChosen && !haveBoot;
	id act;
	if (three) {
		act = m1(al, "addButtonWithTitle:", ns("Install with Boot Code"));
		m1(al, "addButtonWithTitle:", ns("Install Without"));
	} else
		act = m1(al, "addButtonWithTitle:", ns("Install"));
	m1(al, "addButtonWithTitle:", ns("Cancel"));
	noReturn(al, act);
	long a = askRun(al);
	m0(al, "release");
	if (a == 1000)
		installNow(three ? 1 : gBootChosen);
	else if (three && a == 1001)
		installNow(0);
	else {
		say("Cancelled: nothing was written.");
		bar(0, 0);
		finishIdle();
	}
}
static void installPressed(id self, SEL _c, id sender);
static void askEnded(id self, SEL _c, id alert, long code, void *ctx) {   /* ui7j: the @@ASK sheet's answer */
	if (ask7jRunEnd(code, ctx))                    /* r2: a question askRun() waits for */
		return;
	ask7jClose(alert);
	if (code != 1001) {
		char m[420];
		snprintf(m, sizeof(m), "Not installed: you cancelled at \xE2\x80\x9C%s\xE2\x80\x9D.", gAskQ);
		say(m);
		return;
	}
	snprintf(gAskEnv, sizeof(gAskEnv), "%s", gAskNext);
	if (gAskWas == ST_INSTALL)
		installNow(gBootChosen);
	else
		installPressed(self, 0, 0);
}
static void installNow(int boot) {
	gBootChosen = boot;
	if (boot)
		mLong(gBoot, "setState:", 1);
	textAdd("\n==== Installing ====\n");
	bar(0, 0);
	say("Installing\xE2\x80\xA6 keep this window open.");
	int r = start(ST_INSTALL, boot);
	if (r != 0) {
		say(r == -2 ? "Not started: pick the laptop first (and use Installer (USB stick) only for a USB stick)." : r == -128 ? "Not installed: no password was given." : "Could not start the installer as administrator.");
		finishIdle();
	}
}
/* 2.8 (on request): after a good install on this Mac (or the extras) a small
   window over the installer asks Restart Now / Later; Later leaves it to the user */
static void restartNow(void) {
	id as = m1(m0(C("NSAppleScript"), "alloc"), "initWithSource:",
		ns("tell application \"loginwindow\" to \xC2\xAB" "event aevtrrst\xC2\xBB"));
	id r = ((id (*)(id, SEL, id *))objc_msgSend)(as, S("executeAndReturnError:"), (id *)0);
	m0(as, "release");
	if (!r)                                        /* perm7f: the restart event was refused */
	{
		say("Could not restart from here. Choose Restart\xE2\x80\xA6 from the Apple menu.");
		pw_open("To restart from here, turn on Install Acer EFI\xE2\x80\x99s switch under Automation.");   /* perm7h */
	}
}
#define RS9_GO restartNow()
#include "../common/restart9.h"
static id gRestartWin, gRestartText;
static int gOffer;
static char gRestartWhy[300];
static void restartPressed(id self, SEL _c, id sender) {
	long t = mGetLong(sender, "tag");
	m1(gRestartWin, "orderOut:", (id)0);
	if (t == 1)
		restartNow();
	else
		say("Done. Restart when it suits you: the new EFI and the extras are used from the next start.");
}
/* restart9: install-efi.command ends with "ONE MORE STEP: ..." and the line EFI5920G:NEXT=bootsector (exit code 0) when the
   disk's start-up sector still has to be written: never "Done" then, and no restart question */
static char gMore[900];
static int moreFind(void) {
	const char *e = strstr(gRun, "\nEFI5920G:NEXT=bootsector"), *p = 0, *q = gRun;
	size_t k = 0;
	gMore[0] = 0;
	if (!e)
		return 0;
	while ((q = strstr(q, "ONE MORE STEP: ")) != 0 && q < e)
		p = q += 15;
	for (; p && p < e && k + 2 < sizeof(gMore); p++)
		if (*p != '\n')
			gMore[k++] = *p;
		else if (!strncmp(p, "\n    ", 5)) {        /* the command to type */
			gMore[k++] = '\n';
			gMore[k++] = '\n';
			p += 4;
		} else
			gMore[k++] = ' ';
	gMore[k] = 0;
	if (!k)
		snprintf(gMore, sizeof(gMore), "The startup sector of the disk could not be written. The end of the log says what to do.");
	return 1;
}
static void moreTell(void) {
	id al = m0(m0(C("NSAlert"), "alloc"), "init");
	m1(al, "setMessageText:", ns("One more step"));
	m1(al, "setInformativeText:", ns(gMore));
	m1(al, "addButtonWithTitle:", ns("OK"));
	ask7jEsc(al);
	gMore[0] = 0;
	askRun(al);
	m0(al, "release");
}
/* other23: install-efi.command found an EFI for another laptop, or from an older package, on another internal disk. The first one that is
   in the list; its button only chooses that partition here, and Install asks as always. 1 = chosen, no restart question now */
static void choicePicked(id self, SEL _c, id sender);
static int otherTell(void) {
	for (const char *q = gRun; (q = strstr(q, "\nEFI5920G:OTHEREFI=")) != 0;) {
		char pt[16], lap[48], why[12], ti[80], b[500];
		q += 19;
		if (sscanf(q, "%15[a-z0-9]|%47[A-Za-z0-9._-]|%11[a-z]", pt, lap, why) != 3)
			continue;
		int t = 0, l = lapById(lap), old = !strcmp(why, "older");
		while (t < gNT && strcmp(gT[t].id, pt))
			t++;
		if (t == gNT)
			continue;
		snprintf(ti, sizeof(ti), old ? "Another disk has an older EFI" : "Another disk has an EFI for a different laptop");
		if (old)
			snprintf(b, sizeof(b), "The EFI on %s is from an older package. It was not changed.", pt);
		else
			snprintf(b, sizeof(b), "The EFI on %s is set up for the %s. If %s starts from that disk, sleep, keys and hibernation may not "
				"work, or it may not start at all. It was not changed.", pt, l >= 0 ? gL[l].name : lap, thisName(1));
		id al = m0(m0(C("NSAlert"), "alloc"), "init");
		m1(al, "setMessageText:", ns(ti));
		m1(al, "setInformativeText:", ns(b));
		m1(al, "addButtonWithTitle:", ns("Update It Too"));    /* 1000 */
		m1(al, "addButtonWithTitle:", ns("Not Now"));          /* 1001, Escape */
		ask7jEsc(al);
		long a = askRun(al);
		m0(al, "release");
		if (a != 1000)
			return 0;
		mLong(gPart, "selectItemAtIndex:", t);
		choicePicked(gTarget, 0, gPart);
		snprintf(b, sizeof(b), "%s is chosen. Click Install to update its EFI too.", pt);
		say(b);
		return 1;
	}
	return 0;
}
static void offerRestart(void) {
	if (!gRestartWin) {
		gRestartWin = ((id (*)(id, SEL, NSRect, unsigned long, unsigned long, BOOL))objc_msgSend)(m0(C("NSPanel"), "alloc"),
			S("initWithContentRect:styleMask:backing:defer:"), R(0, 0, 420, 170), 1, 2, 0);   /* titled */
		m1(gRestartWin, "setTitle:", ns("Restart"));
		mBool(gRestartWin, "setReleasedWhenClosed:", 0);
		id cv = mRect(m0(C("AcerInstFlip"), "alloc"), "initWithFrame:", R(0, 0, 420, 170));
		m1(gRestartWin, "setContentView:", cv);
		m0(cv, "release");
		id was = gView;
		gView = cv;
		id img = uiThAppPicture();
		if (img) {
			id iv = mRect(m0(C("NSImageView"), "alloc"), "initWithFrame:", R(20, 18, 56, 56));
			m1(iv, "setImage:", img);
			mLong(iv, "setImageScaling:", C("NSAnimationContext") ? 3 : 0);
			m1(cv, "addSubview:", iv);
			m0(iv, "release");
			m0(img, "release");
		}
		label(R(92, 18, 308, 22), "Restart now?", 13.0, 1, 0);
		gRestartText = label(R(92, 44, 308, 66), "", 12.0, 0, grey(0.0));
		id later = button(R(420 - 16 - 130 - 96, 122, 96, 32), "Later", "restartPressed:", -1);
		mLong(later, "setTag:", 0);
		m1(later, "setKeyEquivalent:", ns("\x1b"));
		m1(later, "setToolTip:", ns("Closes this. The new EFI and the extras are used from the next start."));
		id now = button(R(420 - 16 - 130, 122, 130, 32), "Restart Now", "restartPressed:", -1);
		mLong(now, "setTag:", 1);
		m1(now, "setToolTip:", ns("Restarts now. Save your work in other apps first."));
		m1(now, "setKeyEquivalent:", ns("\r"));
		gView = was;
	}
	setText(gRestartText, gRestartWhy);
	uiCtlCompact(gRestartWin);                     /* r1: before the fit, as main() does */
	uiFitTree(m0(gRestartWin, "contentView"));
	m0(gRestartWin, "center");
	m1(gRestartWin, "makeKeyAndOrderFront:", (id)0);
}

/* 2.9.8 (on request): a job that ends while the
   installer is in the background says so in a notice too - Growl when it runs, else Notification Center (10.8+) */
static void notice(int ok, const char *title, const char *body) {
	static const char *const kinds[] = {"Finished", "Did not finish", 0};
	if (!nt_appActive())
		nt_post("Install Acer EFI", kinds, ok ? "Finished" : "Did not finish", 0, title, body);
}
/* shots7f I08: the systems the closing summary marks "failed" ("  Name (Mac OS X 10.9.5, disk1s2): failed (code 1)"),
   as "Name and Name"; "" when it names none */
static void failedNames(char *out, size_t n) {
	const char *p = strstr(gRun, "==== Summary: every system ====");
	int cnt = 0;
	out[0] = 0;
	while (p && (p = strchr(p, '\n')) != 0) {
		const char *l = ++p, *e = strchr(l, '\n');
		const char *f = strstr(l, "): failed");
		if (!f || (e && f > e))
			continue;
		while (*l == ' ')
			l++;
		const char *b = l;
		for (const char *q = l; q < f; q++)        /* the name ends at its last " (" before "): failed" */
			if (q[0] == ' ' && q[1] == '(')
				b = q;
		size_t k = strlen(out);
		if (b > l && k + (size_t)(b - l) + 8 < n)
			snprintf(out + k, n - k, "%s%.*s", cnt ? ", " : "", (int)(b - l), l);
		cnt++;
	}
}
static double gDoneAt;                         /* 2.9.9.10: when the last run ended (finished) */
static void finished(int rc) {
	int was = gState, t = curT();
	gDoneAt = CFAbsoluteTimeGetCurrent();
	char b[400];
	gState = ST_IDLE;
	int planOk = strstr(gRun, "PLAN OK") != 0;
	{                                              /* ui7j: the script stopped at a yes / no question (@@ASK) */
		char aq[300], ae[120], used[120];
		snprintf(used, sizeof(used), "%s", gAskEnv);
		if ((was == ST_CHECK || was == ST_PRECHECK || was == ST_INSTALL) && ask7jFind(gRun, aq, sizeof(aq), ae, sizeof(ae))) {
			char m[520];
			bar(0, 0);
			finishIdle();
			if (was == ST_CHECK) {
				snprintf(m, sizeof(m), "The check stopped at a question: %s Install asks it before writing anything.", aq);
				say(m);
				logShow(1);
				return;
			}
			if (!ae[0] || !strcmp(ae, used)) {     /* nothing here can answer it, or Yes was given and it asked again */
				snprintf(m, sizeof(m), ae[0] ? "Not installed: the installer asked again after you clicked Continue: %s Show Log (Command-L) "
					"says why." : "Not installed: the installer stopped at a question this window cannot answer yet: %s", aq);
				say(m);
				logShow(1);
				return;
			}
			snprintf(gAskQ, sizeof(gAskQ), "%s", aq);
			snprintf(gAskNext, sizeof(gAskNext), "%s", ae);
			gAskWas = was;
			say("Waiting for your answer.");
			ask7jSheet(gWin, gTarget, aq, "Continue runs the same install again with that answer. Cancel leaves things as they are.");
			return;
		}
	}
	if (was == ST_XAPPS) {                         /* xapps7h */
		xaFinished(rc, 0);
		return;
	}
	if (was == ST_RESCUE) {                        /* ui7m-c4 */
		ruFinished(rc, 0);
		return;
	}
	if (was == ST_NVWEB) {                         /* nvweb */
		nvFinished(0, 0);
		return;
	}
	if (was == ST_CLEAN) {                         /* cleanup7h */
		clFinished(rc, 0);
		return;
	}
	if (was == ST_CHECK) {
		bar(0, 0);                                 /* r1: a finished run leaves no full bar behind */
		say(rc == 0 && planOk ? "Checked: the log window shows what Install would do. Nothing was written." :
			"The check stopped: the log window says why. Nothing was written.");
		logShow(1);                                /* 2.9.8: the summary is the answer to Check */
		finishIdle();
		return;
	}
	if (was == ST_PRECHECK) {
		if (rc == 0 && planOk) {
			confirmInstall();
			return;
		}
		bar(0, 0);
		say("The check before installing stopped: Show Log (Command-L) says why. Nothing was written.");
		finishIdle();
		return;
	}
	if (was == ST_BACKUP) {
		const char *m = rc == 0 ? (strstr(gRun, "Nothing to back up") ? "Nothing to back up on that partition (no EFI folder, "
			"no boot file)." : "Saved in your home folder, 5920G-EFI-backups (one zip: unzip it and copy EFI back to restore).") :
			"The backup did not finish: Show Log (Command-L) says why.";
		bar(0, 0);
		say(m);
		notice(rc == 0, rc == 0 ? "EFI backup saved" : "EFI backup did not finish", m);
		finishIdle();
		return;
	}
	if (was == ST_EXTRAS) {
		char fn[300], fm[420];
		failedNames(fn, sizeof(fn));
		snprintf(fm, sizeof(fm), "The extras did not install on %s: Show Log (Command-L) says why.", fn);
		int left = rc == 0 && exThis() && (gNSkip || (gNOS && !mGetLong(gWithOther, "state")));   /* leftout1 */
		const char *m = rc != 0 && fn[0] ? fm : left ? (realMac() ?
			"Extras installed. Some systems or disks were left out: Show Log (Command-L) says which." :
			"Extras installed. Some systems or disks were left out: Show Log (Command-L) says which. Restart once so sleep "
			"settings and keys start clean.") : rc == 0 ? (realMac() ? "Extras installed and checked (each one\xE2\x80\x99s lines are in the log, Command-L)." :
			"Extras installed and checked (each one\xE2\x80\x99s lines are in the log, Command-L). Restart once so sleep settings and keys "
			"start clean.") : "Not everything was set up. Show Log (Command-L) lists what failed and why.";
		bar(0, 0);
		say(m);
		notice(rc == 0, rc == 0 ? "Extras installed" : "Some extras did not install", m);
		finishIdle();
		if (rc == 0 && !realMac()) {
			snprintf(gRestartWhy, sizeof(gRestartWhy), "The extras are installed and checked. Restart to finish setting up sleep and the keys. Save your work in other apps first.");
			gOffer = 1;
		}
		return;
	}
	if (was == ST_INSTALL) {
		int more = rc == 0 && moreFind();              /* restart9 */
		if (rc == 0 && (more || strstr(gRun, "FINISHED:"))) {
			bar(0, 0);
			char fn[200], fx[260];
			failedNames(fn, sizeof(fn));
			snprintf(fx, sizeof(fx), " The extras did not install on %s (Show Log, Command-L).", fn[0] ? fn : thisName(1));
			snprintf(b, sizeof(b), "Done: %s is ready. The EFI from before is in 5920G-EFI-backups in your home folder.%s",
				t >= 0 ? gT[t].id : "the partition", gExRc == -999 ? "" : gExRc == 0 ? " The extras are installed and checked." :
				fx);
			if (gLpRc > 0)                         /* two lines of text at most: the rest is in the log */
				snprintf(b, sizeof(b), "Done: %s is ready, but the root patches were not set up: Show Log (Command-L) says why.%s",
					t >= 0 ? gT[t].id : "the partition", gExRc == -999 ? "" : gExRc == 0 ? " The extras are installed and checked." :
					" Some extras did not install either.");
			else
				clSummary(b, sizeof(b));               /* cleanup7h: "Tidied up: N old items, X MB freed." */
			if (more) {
				snprintf(b, sizeof(b), "One more step: the new EFI is on %s, but the disk does not start by itself yet.%s", t >= 0 ? gT[t].id :
					"the partition", gLpRc > 0 ? " The root patches were not set up either." : gExRc > 0 ? " Some extras did not install either." :
					gExRc == 0 ? " The extras are installed." : " The end of the log says what to do.");
				logShow(1);
			}
			say(b);
			{                                      /* shots7f I08: a banner shows two lines */
				char nb[200];
				snprintf(nb, sizeof(nb), more ? "One more step before %s starts by itself." : gLpRc > 0 ? "%s is ready; the root patches were not set up." : gExRc > 0 ? "%s is ready; some extras did not install." : "%s is ready.",   /* ui7j: whole in Growl */
					t >= 0 ? gT[t].id : "The partition");
				notice(1, more ? "One more step" : "EFI installed", nb);
			}
			/* the restart question when the EFI went on this Mac's own disk, or the extras went in */
			int here = isInternal(t);   /* missed-1: as the rest of the window */
			if (here)
				nvForget();                        /* nvweb: a new config, the switch kept for the old one is void */
			if (more)
				gOffer = 1, gPwAfter = gExRc == 0;     /* restart9: moreTell(), no restart question; then the switches */
			else if (here || gExRc == 0) {
				snprintf(gRestartWhy, sizeof(gRestartWhy), "%s%s They are used from the next start. Save your work in other "
					"apps first.", here ? "The new EFI is installed and checked." : "The stick is ready.",
					gExRc == 0 ? " The extras are installed and checked too." : gExRc > 0 ? " Some extras did not install "
					"(see the Summary in the log)." : "");
				if (gLpRc > 0)
					snprintf(gRestartWhy + strlen(gRestartWhy), sizeof(gRestartWhy) - strlen(gRestartWhy),
						" The root patches were not set up.");
				gOffer = 1;
				gPwAfter = gExRc == 0;                 /* perm7h */
			}
		} else {
			bar(0, 0);
			say("Not completed: Show Log (Command-L) says why. It is also in 5920G-EFI-backups/install-log.txt in your home "
				"folder.");
			notice(0, "EFI install did not finish", "Nothing was changed after the step that stopped. The installer window "
				"says why; the log is 5920G-EFI-backups/install-log.txt in your home folder.");
		}
		finishIdle();
	}
}
static void listDone(void);
static void exSync(void);
static void sheetTick(void);                       /* sheet13 */
static void tick(id self, SEL _c, id timer) {
	if (gListing && access(gListFile, 0) == 0)
		listDone();
	if (gCfLoading && access(gCfFile, 0) == 0)      /* alt7e: the Other Setup list is in */
		cfDone();
	if (gXaLoading && access(gXaFile, 0) == 0)      /* xapps7h: the Extra Apps & Tools list is in */
		xaDone();
	if (gClLoading && access(gClFile, 0) == 0)      /* cleanup7h: the Clean Up Old Files list is in */
		clDone();
	if (gVlLoading && access(gVlFile, 0) == 0)      /* devslots7e: the variant list is in */
		vlDone();
	sheetTick();                                   /* sheet13 */
	lpTick();                                      /* lp7l: the root-patch detect is in */
	nvTick();                                      /* nvweb: the Web Driver status is in */
	ruTick();                                      /* ui7m-c4: the rescue stick list is in */
	int rr = rootPoll(0, 0);                       /* async root: the password dialog was answered */
	if (rr != -999 && rr != 0 && gState == ST_RESCUE) {   /* ui7m-c4: the sheet says it */
		ruFinished(-1, rr != -128 ? "Could not start as administrator: nothing was erased." : "Nothing was erased: no password was given.");
		return;
	}
	if (rr != -999 && rr != 0 && gState == ST_XAPPS) {   /* xapps7h: the sheet says it */
		xaFinished(-1, rr != -128 ? "Could not start the installer as administrator." : "Not installed: no password was given.");
		return;
	}
	if (rr != -999 && rr != 0 && gState == ST_NVWEB) {   /* nvweb: the sheet says it */
		nvFinished("Could not start as administrator. Nothing was changed.", rr == -128);
		return;
	}
	if (rr != -999 && rr != 0 && gState == ST_CLEAN) {   /* cleanup7h: the sheet says it */
		clFinished(-1, rr != -128 ? "Could not start the clean-up as administrator." : "Nothing was removed: no password was given.");
		return;
	}
	if (rr != -999 && rr != 0 && gState != ST_IDLE) {   /* not started: the same words the buttons used to say */
		bar(0, 0);
		char why[300];
		snprintf(why, sizeof(why), "Could not start the installer as administrator%s%s", gRootErr[0] ? ": " : ".", gRootErr);
		say(rr != -128 ? why : gState == ST_CHECK ?
			"Not checked: no password was given." : gState == ST_BACKUP ? "Not backed up: no password was given." :
			gState == ST_EXTRAS ? "Extras not installed: no password was given." : "Not installed: no password was given.");
		finishIdle();
		return;
	}
	if (gOffer) {                                  /* the restart question, once the window has redrawn */
		gOffer = 0;
		static int pw;                         /* other23: kept for after the other disk's install */
		pw |= gPwAfter;
		gPwAfter = 0;
		if (gMore[0])
			moreTell();
		else if (otherTell())
			return;
		else
			offerRestart();
		if (pw) {                            /* perm7h: the last step: the switches the tools use */
			pw = 0;
			pw_open("The extras are installed. Last step: check these switches, so the tools work without asking later.");
		}
		return;
	}
	if (gState == ST_IDLE)
		return;
	readNew(gOut, &gOutOff, outLine);
	readNew(gProg, &gProgOff, progLine);
	if (gExit != -999) {
		readNew(gOut, &gOutOff, outLine);           /* the last lines */
		int rc = gExit;
		gExit = -999;
		finished(rc);
	}
}

/* ---- buttons ---- */
static void begin(const char *what) {
	gBusy = 1;
	refreshChoices();
	textSet("");
	gRun[0] = 0;
	bar(0, 1);
	say(what);
}
/* 2.9.9.11: a plain message with one OK button */
static void tellOnly(const char *msg, const char *inf) {
	id al = m0(m0(C("NSAlert"), "alloc"), "init");
	m1(al, "setMessageText:", ns(msg));
	m1(al, "setInformativeText:", ns(inf));
	m1(al, "addButtonWithTitle:", ns("OK"));
	ask7jEsc(al);
	askRun(al);
	m0(al, "release");
}
/* 2.9.9.11 (an Inspiron 1525 got the 5920G's config and the installer start-up on its own disk): before anything runs, a
   laptop must be picked, the installer start-up never goes on an internal disk, and a laptop other than the one
   detected is confirmed. 1 = go on */
static int laptopOk(int install) {
	int t = curT(), l = curL(), d = detL();
	if (l < 0) {
		char nr[120];
		snprintf(nr, sizeof(nr), "%s\xE2\x80\x99s model wasn\xE2\x80\x99t recognised", thisName(0));
		tellOnly(realMac() ? "Pick the laptop this EFI is for" : nr,
			"Pick its maker and model in the Laptop and Model rows first. The EFI is made for the laptop picked there.");
		return 0;
	}
	if (t >= 0 && kindSel() == 1 && !isMore(l) && isInternal(t)) {
		tellOnly("Installer (USB stick) can\xE2\x80\x99t be used on an internal disk", kInternalNo);
		return 0;
	}
	if (install && d >= 0 && d != l) {
		char msg[300], inf[900];
		snprintf(msg, sizeof(msg), "Detected %s, you picked %s", gL[d].name, gL[l].name);
		if (t >= 0 && isInternal(t))
			snprintf(inf, sizeof(inf), "The EFI is made for the laptop you pick: a %s EFI may not start a %s.\n\nThis "
				"partition is on an internal disk, so it is most likely the %s\xE2\x80\x99s own disk. Use %s only if you are sure the "
				"detection is wrong.", gL[l].name, gL[d].name, gL[d].name, gL[l].name);
		else
			snprintf(inf, sizeof(inf), "The EFI is made for the laptop you pick: a %s EFI may not start a %s.\n\nUse %s "
				"only if this USB stick or disk is for a %s.", gL[l].name, gL[d].name, gL[l].name, gL[l].name);
		id al = m0(m0(C("NSAlert"), "alloc"), "init");
		char yes[120];
		snprintf(yes, sizeof(yes), "Use %s", gL[l].name);
		m1(al, "setMessageText:", ns(msg));
		m1(al, "setInformativeText:", ns(inf));
		m1(al, "addButtonWithTitle:", ns("Cancel"));     /* the default: Return does not install the wrong one */
		m1(al, "addButtonWithTitle:", ns(yes));
		long a = askRun(al);
		m0(al, "release");
		if (a != 1001) {
			say("Cancelled: nothing was written.");
			return 0;
		}
	}
	return 1;
}
/* the Extras sheet's Install Extras Now, and Install Extras... of Mac (No OpenCore): the extras on this system (and on
   every other one when that is ticked), without the EFI */
static void extrasNow(void) {
	if (rs9Stop())                                 /* restart9 */
		return;
	begin("Installing the extras (enter your password when asked)\xE2\x80\xA6");
	gMacSaid = 0;                                  /* the status is this run's now, not the Mac (No OpenCore) line */
	gForceThis = 1;                                /* Install Extras Now = this system, whatever "right after Install" says */
	int r = start(ST_EXTRAS, 0);
	gForceThis = 0;
	if (r != 0) {
		bar(0, 0);
		say(r == -128 ? "Extras not installed: no password was given." : "Could not start as administrator.");
		finishIdle();
	}
}
static void checkPressed(id self, SEL _c, id sender) {
	if (macMode())                                 /* greyed out: nothing to check, Install Extras writes */
		return;
	if (!laptopOk(0))
		return;
	if (rs9Stop())                                 /* restart9 */
		return;
	gBootChosen = mGetLong(gBoot, "state") != 0;
	begin("Checking (enter your password when asked)\xE2\x80\xA6");
	int r = start(ST_CHECK, gBootChosen);
	if (r != 0) {
		bar(0, 0);
		say(r == -2 ? "Not started: pick the laptop first (and use Installer (USB stick) only for a USB stick)." : r == -128 ? "Not checked: no password was given." : "Could not start the installer as administrator.");
		finishIdle();
	}
}
static void installPressed(id self, SEL _c, id sender) {
	if (macMode()) {                               /* Mac (No OpenCore): the extras only, on a real Mac only */
		if (realMac() && gHaveEx && exMaskNow() && !gBusy)
			extrasNow();
		return;
	}
	if (!laptopOk(1))
		return;
	if (rs9Stop())                                 /* restart9 */
		return;
	if (lpRefuse())                                /* lp7l: contract 8.1 */
		return;
	gBootChosen = mGetLong(gBoot, "state") != 0;
	begin("Checking first (enter your password when asked)\xE2\x80\xA6");
	int r = start(ST_PRECHECK, gBootChosen);
	if (r != 0) {
		bar(0, 0);
		say(r == -2 ? "Not started: pick the laptop first (and use Installer (USB stick) only for a USB stick)." : r == -128 ? "Not installed: no password was given." : "Could not start the installer as administrator.");
		finishIdle();
	}
}
static void backupPressed(id self, SEL _c, id sender) {
	int t = curT();
	if (t < 0)
		return;
	if (rs9Stop())                                 /* restart9 */
		return;
	char msg[120];
	snprintf(msg, sizeof(msg), "Back up the EFI on %s?", gT[t].id);
	id al = m0(m0(C("NSAlert"), "alloc"), "init");
	m1(al, "setMessageText:", ns(msg));
	m1(al, "setInformativeText:", ns("Its startup files are saved as one zip in 5920G-EFI-backups in your home folder. Nothing on the disk is changed."));
	m1(al, "addButtonWithTitle:", ns("Back Up"));
	m1(al, "addButtonWithTitle:", ns("Cancel"));
	long a = askRun(al);
	m0(al, "release");
	if (a != 1000)
		return;
	begin("Backing up (enter your password when asked)\xE2\x80\xA6");
	int r = start(ST_BACKUP, 0);
	if (r != 0) {
		bar(0, 0);
		say(r == -128 ? "Not backed up: no password was given." : "Could not start the installer as administrator.");
		finishIdle();
	}
}
static void rescanPressed(id self, SEL _c, id sender) {
	int t = curT();
	snprintf(gWantT, sizeof(gWantT), "%s", t >= 0 ? gT[t].id : "");
	say("Looking for disks\xE2\x80\xA6");
	gBusy = 1;
	refreshChoices();
	bar(0, 1);
	listAsync(2);
}
/* the lists are in: fill the window */
static void listDone(void) {
	FILE *f = fopen(gListFile, "r");
	int what = gListing;
	gListing = 0;
	gNT = 0;
	gNSd = 0;                                      /* sd7h */
	gNOS = gNOSDropped = gNSkip = gContract = 0;
	gSysDisk[0] = 0;
	if (what == 1) {
		gNR = gNL = gNOrd = 0;
		gHaveRelease = 0;
		gNDo = gNDx = 0;                           /* devslots7e: and the variant list (another script maybe) */
		gDevL = -2;
		gHwDirty = 1;                              /* the pop-ups and slots again, also for the same laptop (a ready EFI has no V list to do it) */
		gVlLap[0] = 0;
		gNVl = 0;
	}
	if (f) {
		parseList(f);
		fclose(f);
	}
	unlink(gListFile);
	bar(0, 0);
	gBusy = 0;
	if (what == 1)
		loadAll();
	else
		fillTargets();
	if (what == 1)
		nvItem();                                  /* nvweb: the N and K lines are in */
	if (what == 1)
		exSync();                                  /* 2.9.8: "on this Hackintosh" / "on this Mac" now that the K line is in */
	{   /* 2.9.9.9 (1529u): "Every other system too (5 found)", on unless turned off in this opening */
		static char tip[16000];
		char t2[160];
		size_t k;
		int nm = 0;
		for (int i = 0; i < gNOS; i++)
			nm += gOS[i].unmounted;
		char nf[40];
		snprintf(nf, sizeof(nf), "%d found", gNOS);
		snprintf(t2, sizeof(t2), "Every other system too (%s)", gNOS ? nf : "none found");   /* short: the box is 346 px */
		m1(gWithOther, "setTitle:", ns(t2));
		uiFit(gWithOther);
		if (!gNOS)
			snprintf(tip, sizeof(tip), "No other Mac OS X system was found on the disks of %s. Connect its disk and click "
				"Rescan.", thisName(1));
		else if (gContract)
			snprintf(tip, sizeof(tip), "Besides the system running now, the extras go on each of these systems of %s, with the "
				"version that suits its own Mac OS X: the menu bar app and pane (the 32-bit ones on 10.4 / 10.5), this installer, "
				"the sleep, battery and Spotlight settings and the laptop fixes. Settings that need that system running are "
				"written as files and take effect at its next start. Only with \"Then install the extras\" ticked.\n", thisName(1));
		else
			snprintf(tip, sizeof(tip), "Off unless you tick it: the extras installer in this folder does not yet say it picks "
				"the right version for each system, so another system would get what it does today for another disk. Tick it "
				"only if that is what you want. Only with \"Then install the extras\" ticked.\n");
		for (int i = 0; i < gNOS; i++) {
			k = strlen(tip);
			if (gOS[i].unmounted)
				snprintf(tip + k, sizeof(tip) - k, "\n%s (%s, not mounted, will be mounted and checked)", gOS[i].name, gOS[i].dev);
			else
			{
				char osn[40];
				xaSys(gOS[i].ver, osn, sizeof(osn));
				snprintf(tip + k, sizeof(tip) - k, "\n%s (%s%s%s%s%s)", gOS[i].name, osn,
					gOS[i].build[0] ? ", " : "", gOS[i].build, gOS[i].dev[0] ? ", " : "", gOS[i].dev);
			}
		}
		if (nm) {
			k = strlen(tip);
			snprintf(tip + k, sizeof(tip) - k, "\n\nA partition that is not mounted is mounted during the install, checked (a "
				"partition with no system on it is left alone and unmounted again). A system found there stays mounted afterwards.");
		}
		if (gNSkip) {
			k = strlen(tip);
			snprintf(tip + k, sizeof(tip) - k, "\n\nNot set up:");
			for (int i = 0; i < gNSkip; i++) {
				k = strlen(tip);
				snprintf(tip + k, sizeof(tip) - k, "\n%s (%s): %s", gSkip[i].name, gSkip[i].dev, gSkip[i].why);
			}
		}
		if (gNOSDropped) {
			k = strlen(tip);
			snprintf(tip + k, sizeof(tip) - k, "\n\n%d more found, but one run sets up at most %d: unmount the ones that are "
				"done and run it again.", gNOSDropped, MAXO);
		}
		m1(gWithOther, "setToolTip:", ns(tip));
		mLong(gWithOther, "setState:", gNOS > 0 && (gOtherPref == 1 || (gOtherPref == -1 && gContract)));
	}
	refreshChoices();
	sayReady();
	cfWantNow();                                   /* alt7e: the pane's Option-click */
}
static void sayReady(void) {                   /* the status line once the lists are in (and when Mac (No OpenCore) is left) */
	gMacSaid = macMode();
	if (gMacSaid) {
		char m[300];
		snprintf(m, sizeof(m), "%s%s.", !gHaveEx ? "This folder has no "
			"extras to install" : !exMaskNow() ? "Click Extras\xE2\x80\xA6 and tick what goes on " : "Install Extras puts the menu bar "
			"app, the pane and this installer on ", gHaveEx ? thisName(1) : "");
		say(realMac() ? m : "A Real Mac (Extras Only) is for running this app on a real Mac.");
		return;
	}
	char nr[200];
	snprintf(nr, sizeof(nr), "%s\xE2\x80\x99s model wasn\xE2\x80\x99t recognised: pick its maker and model, and the disk, then click Install.",
		thisName(0));
	say(gNT && curL() < 0 && gNOrd ? (realMac() ? "Pick the laptop this EFI is for (maker, then model) and the disk, then "
		"click Install." : nr) :   /* 2.9.9.11 */
		gNT ? (curT() >= 0 && curL() >= 0 && curR() >= 0 ? "" : "Choose the disk, the laptop and the system, then click Install.") :
		gHaveEx ? "Plug in a USB stick, or click Extras\xE2\x80\xA6 to install only the extras." : "Plug in a USB stick to install on.");
}
/* 2.8: Extras... - which extras, and "Install Extras Now" (on their own, without the EFI).
   2.9.2: a sheet on the window instead of an alert. Its ticks are the extras (gExMask), "right after every Install"
   (gExAfter = the main window's "Then install the extras" tick) and "Also on ..." (the main window's own tick).
   Done keeps the choice, Install Extras Now keeps it and installs on this Mac at once, Cancel changes nothing.
   Graphics Patch (macOS 11 and later, where Extras/apply-system-patches.command is in the folder) opens OpenCore Legacy
   Patcher's root patch in Terminal: never part of Install, always asked for. */
static id gSheet, gShCb[8], gShAfter, gShOther, gShOclp, gShKind[2], gShMacInfo, gShNow, gShSub;
static id gShTip[8], gShBtn[3];                /* shots7f I03: the tips under the boxes; Select All, Cancel, Done */
static void sheetFlow(void);
/* 2.9.9.10 (A-USB-1, 1529x): a stick plugged in or taken out shows up by itself. NSWorkspace's mount / unmount
   notifications (10.4 and later) start a Rescan 1.5 s later (one for a burst of them), never while a list or a run is
   going, the restart question is pending, the Extras sheet is open, or within 3 s of a run ending (its own mounts and
   unmounts); the 0.25 s tick: timer stays (listDone and offerRestart need it). */
static int autoOK(void) {
	if (gBusy || gState != ST_IDLE || gListing || gOffer || CFAbsoluteTimeGetCurrent() - gDoneAt < 3.0)
		return 0;
	if (gCfSheet && ((BOOL (*)(id, SEL))objc_msgSend)(gCfSheet, S("isVisible")))   /* alt7e: nor with Other Setup open */
		return 0;
	if (gXaSheet && ((BOOL (*)(id, SEL))objc_msgSend)(gXaSheet, S("isVisible")))   /* xapps7h: nor with Extra Apps & Tools open */
		return 0;
	if (gClSheet && ((BOOL (*)(id, SEL))objc_msgSend)(gClSheet, S("isVisible")))   /* cleanup7h: nor with Clean Up Old Files open */
		return 0;
	if (gNvSheet && ((BOOL (*)(id, SEL))objc_msgSend)(gNvSheet, S("isVisible")))   /* nvweb */
		return 0;
	return !(gSheet && ((BOOL (*)(id, SEL))objc_msgSend)(gSheet, S("isVisible")));
}
static void autoRescan(id self, SEL _c, id arg) {
	if (autoOK())
		rescanPressed(self, 0, 0);
}
static void volChanged(id self, SEL _c, id note) {
	if (!autoOK())
		return;
	((void (*)(id, SEL, id, SEL, id))objc_msgSend)(C("NSObject"), S("cancelPreviousPerformRequestsWithTarget:selector:object:"),
		self, S("autoRescan:"), (id)0);
	((void (*)(id, SEL, SEL, id, double))objc_msgSend)(self, S("performSelector:withObject:afterDelay:"), S("autoRescan:"),
		(id)0, 1.5);
}
static void watchVolumes(void) {
	id nc = m0(m0(C("NSWorkspace"), "sharedWorkspace"), "notificationCenter");
	static const char *const nm[] = {"NSWorkspaceDidMountNotification", "NSWorkspaceDidUnmountNotification"};
	for (int i = 0; i < 2; i++)
		((void (*)(id, SEL, id, SEL, id, id))objc_msgSend)(nc, S("addObserver:selector:name:object:"), gTarget,
			S("volChanged:"), m0(ns(nm[i]), "retain"), (id)0);
}
static int gSheetModal, gShReal, gShKeep;     /* 2.9.8: the sheet's This Hackintosh / real Mac, the hackintosh-only ticks */
static void exSync(void) {                     /* the main window after a change of gExMask / gExAfter */
	char t[96];
	int n = exCount();
	if (exCustom())
		snprintf(t, sizeof(t), "Then install the chosen extras (%d of %d)", n, exBits(exAllowed()));
	else
		snprintf(t, sizeof(t), "Then install the extras on %s", thisName(1));
	m1(gWithEx, "setTitle:", ns(t));
	uiFit(gWithEx);
	mLong(gWithEx, "setState:", gHaveEx && exMaskNow() && gExAfter);
	macItem();
	exInfoShow();
	refreshChoices();
	if (!gBusy && (macMode() || gMacSaid))         /* the sheet changed the machine kind or the extras: say why again */
		sayReady();
}
static void sheetKindShow(void) {               /* 2.9.8: the two kinds, and what each one gets */
	char b[400];
	mLong(gShKind[0], "setState:", !gShReal);
	mLong(gShKind[1], "setState:", gShReal);
	for (int i = 0; i < NEX; i++)
		if (!((EX_MAC >> i) & 1)) {
			mBool(gShCb[i], "setEnabled:", !gShReal);
			if (gShReal)
				mLong(gShCb[i], "setState:", 0);
			else
				mLong(gShCb[i], "setState:", (gShKeep >> i) & 1);
		}
	int found = gAdv && gMachDesc[0];              /* r1 (D-059, D-060): what was detected, Advanced only */
	if (gShReal)
		snprintf(b, sizeof(b), "A real Mac gets the menu bar app, the pane and this installer. Its power settings and "
			"keys stay as Apple made them.%s%s%s", found ? " Found: " : "", found ? gMachDesc : "", found ? "." : "");
	else
		snprintf(b, sizeof(b), "A Hackintosh: every extra fits.%s%s%s%s%s", found ? " Found: " : "", found ? gMachDesc : "",
			found && gMachWhy[0] ? " (" : "", found ? gMachWhy : "", !found ? "" : gMachWhy[0] ? ")." : ".");
	setText(gShMacInfo, b);
	sheetFlow();
}
static void sheetKind(id self, SEL _c, id sender) {
	int real = mGetLong(sender, "tag") == 1;
	if (real && !gShReal)                          /* remember the hackintosh-only ticks for the way back */
		for (int i = 0; i < NEX; i++)
			if (!((EX_MAC >> i) & 1)) {
				gShKeep &= ~(1 << i);
				gShKeep |= (mGetLong(gShCb[i], "state") ? 1 : 0) << i;
			}
	gShReal = real;
	sheetKindShow();
}
static void sheetBuild(void) {
	const CGFloat w = 660;                          /* 2.9.8: 580 + the machine row */
	CGFloat h = 66 + 58 + NEX * 50 + 10 + 24 + 30 + 52;
	gSheet = ((id (*)(id, SEL, NSRect, unsigned long, unsigned long, BOOL))objc_msgSend)(m0(C("NSPanel"), "alloc"),
		S("initWithContentRect:styleMask:backing:defer:"), R(0, 0, w, h), 1, 2, 0);
	mBool(gSheet, "setReleasedWhenClosed:", 0);
	id cv = mRect(m0(C("AcerInstFlip"), "alloc"), "initWithFrame:", R(0, 0, w, h));
	m1(gSheet, "setContentView:", cv);
	m0(cv, "release");
	id was = gView;
	gView = cv;
	label(R(20, 14, w - 40, 20), "Extras", 14.0, 1, 0);
	gShSub = label(R(20, 36, w - 40, 28), "", 11.0, 0, grey(0.40));
	CGFloat y = 66;
	/* 2.9.8 (on request) */
	label(R(20, y + 2, 90, 17), "Install On:", 12.0, 0, grey(0.20));
	gShKind[0] = button(R(118, y, 170, 20), "This Hackintosh", "sheetKind:", 4);
	gShKind[1] = button(R(292, y, 170, 20), "A real Mac", "sheetKind:", 4);
	mLong(gShKind[0], "setTag:", 0);
	mLong(gShKind[1], "setTag:", 1);
	m1(gShKind[0], "setToolTip:", ns("A PC or laptop started by OpenCore (this folder\xE2\x80\x99s EFI or another): every extra fits."));
	m1(gShKind[1], "setToolTip:", ns("Apple\xE2\x80\x99s own hardware: only the menu bar app, the pane and this installer go on it."));
	gShMacInfo = label(R(38, y + 22, w - 58, 30), "", 11.0, 0, grey(0.40));
	y += 58;
	for (int i = 0; i < NEX; i++) {
		char ti[140];
		snprintf(ti, sizeof(ti), gExItem[i].title, "this system");
		gShCb[i] = button(R(20, y, w - 40, 18), ti, "noop:", 3);   /* shots7f I03: the regular font (sheetFlow places them) */
		gShTip[i] = label(R(38, y + 18, w - 58, 26), wifiText(gExItem[i].tip), 11.0, 0, grey(0.40));
		if (gExItem[i].help)                       /* r1: T-installer-tips-064 .. 068 */
			uiToggleTip(gShCb[i], wifiText(gExItem[i].help));
		y += 50;
	}
	y += 10;
	gShAfter = button(R(20, y, w - 40, 18), "Install them after every Install", "noop:", 3);
	m1(gShAfter, "setToolTip:", ns("The same choice as \xE2\x80\x9CThen install the extras\xE2\x80\x9D in the main window."));
	y += 24;
	gShOther = button(R(20, y, w - 40, 18), "Every other system too", "noop:", 3);
	y += 30 + 10;
	gShOclp = button(R(116, y, 190, 32), "Graphics Acceleration\xE2\x80\xA6", "sheetButton:", -1);   /* lp7l */
	mLong(gShOclp, "setTag:", 4);
	m1(gShOclp, "setToolTip:", ns("Opens the patches that make old graphics and Wi-Fi cards work on macOS 11 and later."));
	id all = gShBtn[0] = button(R(16, y, 100, 32), "Select All", "sheetButton:", -1);
	mLong(all, "setTag:", 3);
	m1(all, "setToolTip:", ns("Ticks every extra this machine can get."));
	id can = gShBtn[1] = button(R(w - 16 - 78 - 84, y, 84, 32), "Cancel", "sheetButton:", -1);
	mLong(can, "setTag:", 2);
	m1(can, "setToolTip:", ns("Closes this sheet and keeps the choices as they were."));
	m1(can, "setKeyEquivalent:", ns("\x1b"));
	id done = gShBtn[2] = button(R(w - 16 - 78, y, 78, 32), "Done", "sheetButton:", -1);
	mLong(done, "setTag:", 1);
	m1(done, "setToolTip:", ns("Keeps these choices for the next Install."));
	m1(done, "setKeyEquivalent:", ns("\r"));
	id now = button(R(w - 16 - 78 - 84 - 150, y, 150, 32), "Install Extras", "sheetButton:", -1);
	mLong(now, "setTag:", 0);
	gShNow = now;
	gView = was;
}
/* shots7f I03: a real Mac's sheet lists only what it gets (no greyed hackintosh rows), each tip as tall as its text,
   the sheet as tall as its rows; Graphics Patch\xE2\x80\xA6 only on an Intel hackintosh with macOS 11+ and the patcher */
static void moveTo(id v, CGFloat x, CGFloat y) {
	NSRect f;
	GET_RECT(&f, v, "frame");
	((void (*)(id, SEL, NSRect))objc_msgSend)(v, S("setFrame:"), R(x, y, f.size.width, f.size.height));
}
/* sheet13 (owner 24 Dec): a sheet hangs from the title bar. AppKit up to 10.15 moves one that would end below the screen up,
   over the title bar and the menu bar, so the window makes room first; tick: looks again while the sheet is open */
static id gHungSheet;
static int gHungN;
static CGFloat sheetTop(void) {                    /* the top edge of the window's contents, on the screen */
	NSRect wr, cr;
	GET_RECT(&wr, gWin, "frame");
	GET_RECT(&cr, m0(gWin, "contentView"), "frame");
	return wr.origin.y + cr.size.height;
}
static void sheetRoom(id sheet) {
	NSRect vf = visible(), wr, cr;
	GET_RECT(&wr, gWin, "frame");
	GET_RECT(&cr, m0(sheet, "contentView"), "frame");
	CGFloat up = vf.origin.y + cr.size.height - sheetTop(), most = vf.origin.y + vf.size.height - wr.origin.y - wr.size.height;
	if (up > most)
		up = most;
	if (vf.size.height > 300 && up > 0)
		((void (*)(id, SEL, NSPoint))objc_msgSend)(gWin, S("setFrameTopLeftPoint:"),
			(NSPoint){wr.origin.x, wr.origin.y + wr.size.height + up});
}
static void sheetBegin(id app, SEL bs, id sheet) {
	sheetRoom(sheet);
	gHungSheet = sheet;
	gHungN = 0;
	((void (*)(id, SEL, id, id, id, SEL, void *))objc_msgSend)(app, bs, sheet, gWin, (id)0, (SEL)0, (void *)0);
}
static int cfVisible(id w);
static void sheetTick(void) {
	if (!gHungSheet || gHungN > 5 || gDarwin >= 20 || !cfVisible(gHungSheet))
		return;                                    /* 11+ places its sheets differently */
	NSRect fr;
	GET_RECT(&fr, gHungSheet, "frame");
	if (fr.origin.y + fr.size.height <= sheetTop() + 4)
		return;
	gHungN++;                                      /* a few tries, never a tug of war with the system */
	sheetRoom(gHungSheet);
	GET_RECT(&fr, gHungSheet, "frame");
	fr.origin.y = sheetTop() - fr.size.height;
	((void (*)(id, SEL, NSRect, BOOL))objc_msgSend)(gHungSheet, S("setFrame:display:"), fr, 1);
}
/* r1: a sheet's content w x h with its top edge where it is (setContentSize: keeps the bottom one: an open sheet then grows
   up, off the top of the screen) */
static void sheetTall(id sheet, CGFloat w, CGFloat h) {
	id cv = m0(sheet, "contentView");
	NSRect fr, cr;
	GET_RECT(&fr, sheet, "frame");
	GET_RECT(&cr, cv, "frame");
	CGFloat d = h - cr.size.height;
	fr.origin.y -= d;
	fr.size.height += d;
	((void (*)(id, SEL, NSRect, BOOL))objc_msgSend)(sheet, S("setFrame:display:"), fr, 1);
	mRect(cv, "setFrame:", R(0, 0, w, h));
}
static void sheetFlow(void) {
	const CGFloat w = 660;
	CGFloat y = 66 + 58;
	if (!gSheet)
		return;
	for (int i = 0; i < NEX; i++) {
		int off = gShReal && !((EX_MAC >> i) & 1);
		mBool(gShCb[i], "setHidden:", off);
		mBool(gShTip[i], "setHidden:", off);
		if (off)
			continue;
		if (i == 0 || i == 2)                      /* shots7f I07: a real Mac's own words (no SD card, EFI or 10.4 build) */
			setText(gShTip[i], !gShReal ? wifiText(gExItem[i].tip) : i == 0 ? "Temperatures, fan, battery and the radios in "
				"the menu bar, started when you log in." : "Install Acer EFI, USB Installer Maker and Collect Logs in "
				"/Library/Application Support/Acer5920G, so the pane\xE2\x80\x99s buttons work without this folder.");
		NSSize ts = ((NSSize (*)(id, SEL, NSRect))objc_msgSend)(m0(gShTip[i], "cell"), S("cellSizeForBounds:"), R(0, 0, w - 58, 2000));
		CGFloat th = ts.height > 12 && ts.height < 200 ? ts.height : 26;
		((void (*)(id, SEL, NSRect))objc_msgSend)(gShCb[i], S("setFrame:"), R(20, y, w - 40, 18));
		((void (*)(id, SEL, NSRect))objc_msgSend)(gShTip[i], S("setFrame:"), R(38, y + 18, w - 58, th));
		y += 18 + th + 12;
	}
	moveTo(gShAfter, 20, y);
	y += 24;
	moveTo(gShOther, 20, y);
	y += 40;
	{
		char pth[1300];
		int arm = 0;
		size_t an = sizeof(arm);
		if (sysctlbyname("hw.optional.arm64", &arm, &an, 0, 0) != 0)
			arm = 0;
		snprintf(pth, sizeof(pth), "%s/Extras/legacypatch/legacypatch", gSrc);   /* lp7l */
		mBool(gShOclp, "setHidden:", !(gDarwin >= 20 && !gShReal && !arm && access(pth, 0) == 0));
		if (gNvIt && nvRange(gDarwin) && !gShReal) {   /* nvweb: 10.8 - 10.13 have this one in its place */
			mBool(gShOclp, "setHidden:", 0);
			((void (*)(id, SEL, NSRect))objc_msgSend)(gShOclp, S("setFrame:"), R(116, y, 190, 32));
			m1(gShOclp, "setTitle:", ns("Graphics Driver\xE2\x80\xA6"));
			m1(gShOclp, "setToolTip:", ns("Switches between Apple\xE2\x80\x99s driver and NVIDIA\xE2\x80\x99s own. It takes effect after a restart."));
		}
	}
	id bs[5] = {gShOclp, gShBtn[0], gShBtn[1], gShBtn[2], gShNow};
	for (int i = 0; i < 5; i++) {
		NSRect f;
		GET_RECT(&f, bs[i], "frame");
		moveTo(bs[i], f.origin.x, y);
	}
	sheetTall(gSheet, w, y + 42);
}
static void sheetEnd(void) {
	id app = m0(C("NSApplication"), "sharedApplication");
	if (gSheetModal)
		m0(app, "stopModal");
	else
		m1(app, "endSheet:", gSheet);
	m1(gSheet, "orderOut:", (id)0);
}
static void extrasPressed(id self, SEL _c, id sender) {
	if (!gHaveEx) {
		say("The extras install from the EFI-5920G-READY folder or disk image: open Install Acer EFI from there.");
		return;
	}
	if (gSrcFallback) {                            /* ui7m-b2: never the extras of an older copy elsewhere */
		say("Open Install Acer EFI from the EFI-5920G-READY folder or disk image to install the extras.");
		return;
	}
	if (!gSheet)
		sheetBuild();
	for (int i = 0; i < NEX; i++)
		mLong(gShCb[i], "setState:", (gExMask >> i) & 1);
	gShReal = realMac();                           /* 2.9.8 */
	gShKeep = gExMask;
	sheetKindShow();
	{
		char t[200];
		snprintf(t, sizeof(t), "What goes on %s besides the EFI.",   /* shots7f I07 */
			thisName(1));
		setText(gShSub, t);
		snprintf(t, sizeof(t), "Puts the ticked extras on %s now, and on every other system when that is ticked, without "
			"touching the EFI.", thisName(1));
		m1(gShNow, "setToolTip:", ns(t));
		snprintf(t, sizeof(t), gExItem[2].title, thisName(1));
		m1(gShCb[2], "setTitle:", ns(t));
	}
	mLong(gShAfter, "setState:", gExAfter != 0);
	m1(gShOther, "setTitle:", m0(gWithOther, "title"));
	m1(gShOther, "setToolTip:", ns("Also puts the extras on the other Mac OS X systems found on the disks."));
	mLong(gShOther, "setState:", gNOS > 0 && mGetLong(gWithOther, "state"));
	mBool(gShOther, "setEnabled:", gNOS > 0);
	sheetFlow();                                   /* shots7f I03: Graphics Patch\xE2\x80\xA6 is decided there */
	id app = m0(C("NSApplication"), "sharedApplication");
	SEL bs = S("beginSheet:modalForWindow:modalDelegate:didEndSelector:contextInfo:");
	uiCtlCompact(gSheet);                          /* r1: before the fit, as main() does */
	uiFitTree(m0(gSheet, "contentView"));
	gSheetModal = !((BOOL (*)(id, SEL, SEL))objc_msgSend)(app, S("respondsToSelector:"), bs);
	if (gSheetModal) {                             /* a system without the sheet call: the same panel, application-modal */
		m0(gSheet, "center");
		m1(app, "runModalForWindow:", gSheet);
	} else
		sheetBegin(app, bs, gSheet);
}
__attribute__((unused)) static void oclpPatch(void) {   /* lp7l: replaced by Root Patches... */
	id al = m0(m0(C("NSAlert"), "alloc"), "init");
	m1(al, "setMessageText:", ns("Patch this system\xE2\x80\x99s graphics with OpenCore Legacy Patcher?"));
	m1(al, "setInformativeText:", ns("This is OpenCore Legacy Patcher\xE2\x80\x99s root patch: it changes this macOS system volume so the "
		"old graphics card gets acceleration. It only works when the laptop was started with the root-patch config "
		"(alt-configs/config-oclp-rootpatch.plist); the default config stays unpatched on purpose. The patcher comes from this "
		"folder (Extras/OCLP), runs in Terminal and asks for your password there. Undo: OpenCore-Patcher > Post-Install Root "
		"Patch > Revert Root Patches."));
	m1(al, "addButtonWithTitle:", ns("Open in Terminal"));
	m1(al, "addButtonWithTitle:", ns("Cancel"));
	long a = mGetLong(al, "runModal");
	m0(al, "release");
	if (a != 1000)
		return;
	char pth[1300], q[2700], cmd[2900];
	snprintf(pth, sizeof(pth), "%s/Extras/apply-system-patches.command", gSrc);
	shq(pth, q, sizeof(q));
	snprintf(cmd, sizeof(cmd), "/usr/bin/open -a Terminal %s", q);
	say(system(cmd) == 0 ? "The graphics patch is running in Terminal: follow it there. Nothing else was changed here." :
		"Terminal could not be opened for Extras/apply-system-patches.command.");
}
static void sheetButton(id self, SEL _c, id sender) {
	long t = mGetLong(sender, "tag");
	if (t == 3) {                                  /* All: every extra ticked, the sheet stays (2.9.8: that this kind gets) */
		for (int i = 0; i < NEX; i++)
			if (!gShReal || ((EX_MAC >> i) & 1))
				mLong(gShCb[i], "setState:", 1);
		return;
	}
	sheetEnd();
	if (t == 2)
		return;
	if (t == 4) {                                  /* lp7l: Root Patches... (the engine), not OCLP in Terminal */
		if (nvRange(gDarwin))                      /* nvweb */
			nvPressed(0, 0, 0);
		else
			lpPressed(0, 0, 0);
		return;
	}
	int mask = 0;
	for (int i = 0; i < NEX; i++) {
		int on = gShReal && !((EX_MAC >> i) & 1) ? (gShKeep >> i) & 1 : mGetLong(gShCb[i], "state") != 0;
		if (on)
			mask |= 1 << i;
	}
	gExMask = mask;
	{   /* 2.9.8: the machine kind; "as found" when it is what machine-kind.sh said */
		int found = !strcmp(gMach, "mac");
		gRealMac = gShReal == found && gMach[0] ? -1 : gShReal;
		prefNum("RealMac", &gRealMac, 1);
		infoShow();
		partTitles();
	}
	gExAfter = mGetLong(gShAfter, "state") != 0;
	exSave();
	long v = gExAfter;
	prefNum("ExtrasAfter", &v, 1);
	if (gNOS > 0 && (mGetLong(gShOther, "state") != 0) != (mGetLong(gWithOther, "state") != 0)) {   /* 2.9.9.9 */
		gOtherPref = mGetLong(gShOther, "state") != 0;
		prefNum("OtherSystems", &gOtherPref, 1);
	}
	mLong(gWithOther, "setState:", gNOS > 0 && mGetLong(gShOther, "state"));
	exSync();
	if (t != 0 || !exMaskNow())
		return;
	extrasNow();
}
static void choicePicked(id self, SEL _c, id sender) {
	if (sender && sender == gRel && gRelMain && !gRelAll && selIndex(gRel) == gRelMain) {   /* ui7m-c: More Releases... */
		gRelAll = 1;
		relFill();
		mLong(gRel, "selectItemAtIndex:", gRelMain);   /* the first single release */
	}
	if (sender && sender == gWithEx)               /* the main window's tick is the sheet's "right after every Install" */
		gExAfter = mGetLong(gWithEx, "state") != 0;
	if (sender && sender == gWithOther && gNOS > 0) {   /* kept over a Rescan; off is for this opening only */
		gOtherPref = mGetLong(gWithOther, "state") != 0;
		prefNum("OtherSystems", &gOtherPref, 1);
	}
	refreshChoices();
}
static void kindPicked(id self, SEL _c, id sender) {
	kindSet((int)mGetLong(sender, "tag"));
	gKindUser = 1;
	refreshChoices();                              /* 2.9.9.11: Check / Install follow the kind (installer: never internal) */
}
static BOOL yes(id self, SEL _c) { return 1; }
static BOOL termAfterClose(id self, SEL _c, id app) { return 1; }
/* UI round 2: Window > Close (Command-W) made closing one keystroke, and closing the main window ends the app: not while
   a check, install, backup or the extras run. gState, not gBusy: gBusy also stays set when the files cannot be read. */
static BOOL winShouldClose(id self, SEL _c, id w) {
	if (w == gWin && gState != ST_IDLE) {
		NSBeep();
		return 0;
	}
	return 1;
}

/* 2.9.8 (on request): the output of every run in its own window, Window > Show Log (Command-L),
   as the macOS Installer's Window > Installer Log. Check opens it at the end (the summary is Check's answer); the text
   is kept while the window is closed. */
static void logPlace(void) {
	NSRect fr, vf = visible();
	GET_RECT(&fr, gWin, "frame");
	CGFloat lw = 600;
	CGFloat x = fr.origin.x + fr.size.width + 10, top = fr.origin.y + fr.size.height;
	if (vf.size.width > 0 && x + lw > vf.origin.x + vf.size.width) /* no room on the right: over the window, a bit down */
		x = fr.origin.x + 40, top -= 60;
	((void (*)(id, SEL, NSPoint))objc_msgSend)(gLogWin, S("setFrameTopLeftPoint:"), (NSPoint){x, top});
}
static void logShow(int on) {
	static int placed;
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
	if (gLogBtn)
		m1(gLogBtn, "setTitle:", ns(on ? "Hide Log" : "Show Log"));
}
/* UI round 2: Window > Open Log File in Console, as USB Installer Maker has: the log install-efi.command keeps */
static void consoleLog(id self, SEL _c, id sender) {
	const char *home = getenv("HOME");
	char p[1100];
	snprintf(p, sizeof(p), "%s/5920G-EFI-backups/install-log.txt", home ? home : "");
	if (access(p, 0) != 0) {
		if (gState == ST_IDLE && !gBusy)           /* never over a run's step text or the "cannot read" message */
			say("No log file yet (it is written when an EFI is installed).");
		else
			NSBeep();
		return;
	}
	((BOOL (*)(id, SEL, id, id))objc_msgSend)(m0(C("NSWorkspace"), "sharedWorkspace"), S("openFile:withApplication:"),
		ns(p), ns("Console"));
}
static void toggleLog(id self, SEL _c, id sender) {
	logShow(!((BOOL (*)(id, SEL))objc_msgSend)(gLogWin, S("isVisible")));
}
static void windowWillClose(id self, SEL _c, id note) {
	id w = m0(note, "object");
	if (w == gLogWin) {
		if (gLogItem)
			m1(gLogItem, "setTitle:", ns("Show Log"));
		if (gLogBtn)
			m1(gLogBtn, "setTitle:", ns("Show Log"));
	} else if (w == gWin) {                        /* the main window closing ends the app, as before */
		if (gLogWin)
			m1(gLogWin, "orderOut:", (id)0);
		m1(m0(C("NSApplication"), "sharedApplication"), "terminate:", (id)0);
	}
}
static void logBuild(void) {
	gLogWin = ((id (*)(id, SEL, NSRect, unsigned long, unsigned long, BOOL))objc_msgSend)(m0(C("NSWindow"), "alloc"),
		S("initWithContentRect:styleMask:backing:defer:"), R(0, 0, 600, 420), 1 | 2 | 4 | 8, 2, 1);   /* + resizable */
	m1(gLogWin, "setTitle:", ns("Log"));       /* r1 (consistency#24) */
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

/* the app's menu: Quit; File with the tools, Copy / Select All for the log, and (2.9.8) Window with Show Log */
static id menuItem(id menu, const char *title, const char *action, const char *key) {
	id it = m0(C("NSMenuItem"), "alloc");
	it = ((id (*)(id, SEL, id, SEL, id))objc_msgSend)(it, S("initWithTitle:action:keyEquivalent:"), ns(title), S(action), ns(key));
	m1(menu, "addItem:", it);
	m0(it, "release");
	return it;
}
static id miTip(id it, const char *tip) { m1(it, "setToolTip:", ns(tip)); return it; }   /* r1 */
static void mainMenu(id app) {
	id bar0 = m1(m0(C("NSMenu"), "alloc"), "initWithTitle:", ns(""));
	id appItem = menuItem(bar0, "", "noop:", "");
	id am = m1(m0(C("NSMenu"), "alloc"), "initWithTitle:", ns("Install Acer EFI"));
	miTip(menuItem(am, "About Install Acer EFI", "orderFrontStandardAboutPanel:", ""), "Shows the version of this installer.");
	m1(am, "addItem:", m0(C("NSMenuItem"), "separatorItem"));
	mBool(am, "setAutoenablesItems:", 0);
	miTip(menuItem(am, "Hide Install Acer EFI", "hide:", "h"), "Hides this app\xE2\x80\x99s windows.");
	mLong(miTip(menuItem(am, "Hide Others", "hideOtherApplications:", "h"), "Hides the windows of every other app."), "setKeyEquivalentModifierMask:", (1L << 19) | (1L << 20));   /* Option-Command-H */
	miTip(menuItem(am, "Show All", "unhideAllApplications:", ""), "Shows the windows of every app again.");
	m1(am, "addItem:", m0(C("NSMenuItem"), "separatorItem"));
	miTip(menuItem(am, "Quit Install Acer EFI", "terminate:", "q"), "Closes the installer.");
	m1(appItem, "setSubmenu:", am);
	m0(am, "release");
	id fileItem = menuItem(bar0, "File", "noop:", "");   /* cleanup7h; r1: the tools too, out of the app menu */
	id fm = m1(m0(C("NSMenu"), "alloc"), "initWithTitle:", ns("File"));
	mBool(fm, "setAutoenablesItems:", 0);          /* xapps7h: an item greys out when its script is missing */
	gXaItem = menuItem(fm, "Extra Apps & Tools\xE2\x80\xA6", "xappsPressed:", "");
	m1(gXaItem, "setTarget:", gTarget);
	miTip(gXaItem, "Opens a list of more apps, browsers and tools for this system and the others on its disks.");
	mBool(gXaItem, "setEnabled:", gXaScript[0] != 0);
	gRuItem = menuItem(fm, "Make Rescue USB\xE2\x80\xA6", "rescuePressed:", "");   /* ui7m-c4 */
	m1(gRuItem, "setTarget:", gTarget);
	miTip(gRuItem, "Prepares a USB stick that can start this laptop if the EFI on its disk fails.");
	mBool(gRuItem, "setEnabled:", gRuScript[0] != 0);
	m1(gNvAfter = menuItem(gNvMenu = fm, "Graphics Acceleration\xE2\x80\xA6", "lpPressed:", ""), "setTarget:", gTarget);   /* lp7l: contract 8.1 */
	m1(fm, "addItem:", m0(C("NSMenuItem"), "separatorItem"));
	gClItem = menuItem(fm, "Clean Up Old Files\xE2\x80\xA6", "cleanPressed:", "");
	m1(gClItem, "setTarget:", gTarget);
	miTip(gClItem, "Lists old log bundles and download copies you can remove to free space.");
	mBool(gClItem, "setEnabled:", gClScript[0] != 0);
	m1(fileItem, "setSubmenu:", fm);
	m0(fm, "release");
	id editItem = menuItem(bar0, "Edit", "noop:", "");
	id em = m1(m0(C("NSMenu"), "alloc"), "initWithTitle:", ns("Edit"));
	miTip(menuItem(em, "Copy", "copy:", "c"), "Copies the selected text.");
	miTip(menuItem(em, "Select All", "selectAll:", "a"), "Selects all the text in the log or in the field you are in.");
	m1(editItem, "setSubmenu:", em);
	m0(em, "release");
	id winItem = menuItem(bar0, "Window", "noop:", "");
	id wm = m1(m0(C("NSMenu"), "alloc"), "initWithTitle:", ns("Window"));
	miTip(menuItem(wm, "Minimize", "performMiniaturize:", "m"), "Puts the front window in the Dock.");
	miTip(menuItem(wm, "Close", "performClose:", "w"), "Closes the front window. Closing the main window quits the installer.");
	m1(wm, "addItem:", m0(C("NSMenuItem"), "separatorItem"));
	gLogItem = menuItem(wm, "Show Log", "toggleLog:", "l");
	m1(wm, "addItem:", m0(C("NSMenuItem"), "separatorItem"));   /* ui7i */
	gAdvAvailIt = menuItem(wm, "Show Unavailable Options", "availPicked:", "");
	mLong(gAdvAvailIt, "setState:", uiAvailShowAll());
	gAdvIt = menuItem(wm, "Show Advanced Options", "advPressed:", "");   /* r1: the header button's choice */
	m1(gAdvIt, "setTarget:", gTarget);
	mLong(gAdvIt, "setState:", gAdv);
	m1(gLogItem, "setTarget:", gTarget);
	m1(gAdvConIt = menuItem(wm, "Open Log File in Console", "consoleLog:", ""), "setTarget:", gTarget);
	if (!((BOOL (*)(id, SEL, SEL))objc_msgSend)(gAdvIt, S("respondsToSelector:"), S("setHidden:")))   /* sel-os: 10.5 */
		mBool(wm, "setAutoenablesItems:", 0);      /* r1: 10.4 cannot hide a menu item: advMi greys the Advanced ones out there */
	m1(wm, "addItem:", m0(C("NSMenuItem"), "separatorItem"));
	miTip(menuItem(wm, "Bring All to Front", "arrangeInFront:", ""), "Brings all of this app\xE2\x80\x99s windows to the front.");
	miTip(gAdvAvailIt, "Shows the choices that can\xE2\x80\x99t be used here, dimmed, instead of hiding them.");
	miTip(gAdvConIt, "Opens the saved log of the EFI installs in Console.");
	m1(winItem, "setSubmenu:", wm);
	m1(app, "setWindowsMenu:", wm);
	m0(wm, "release");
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

/* 10.12+: a quarantined app opened where it was unzipped runs from a random read-only copy (App Translocation); the
   Security framework says where the original is (SecTranslocateCreateOriginalPathForURL, looked up at run time) */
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
/* 2.9.9.11 (1529z, an older remembered / installed copy of the scripts used after a new zip): every place the scripts can
   be is looked at, and the newest wins by the build stamp the zip's install-efi.command carries (a line
   "# EFI5920G_BUILD=YYYYMMDDHHMMSS", UTC, that tools/build-unified.py writes into the zip's copy). The copy beside this
   app is used unless another one is newer by that stamp; without stamps, a copy that only looks newer (a higher "2.x.y:"
   version in its notes, or a later date where dates can be trusted) is offered with "Use the newer files" and never
   taken by itself. The copy in /Library/Application Support/Acer5920G is made with cp -R, so its date is the day it was
   installed, not the day the zip was built: its date never counts. */
static int numLess(const char *a, const char *b) {   /* digits: shorter is smaller */
	size_t x = strlen(a), y = strlen(b);
	return x != y ? x < y : strcmp(a, b) < 0;
}
/* 2 a is newer by the build stamp, 1 a only looks newer, 0 not newer (or the same files) */
static int srcNewer(int a, int b) {
	if (a == b || !gCand[a].ok || !gCand[b].ok)
		return 0;
	if (gCand[a].phys[0] && !strcmp(gCand[a].phys, gCand[b].phys))
		return 0;
	if (gCand[a].ck[0] && !strcmp(gCand[a].ck, gCand[b].ck))
		return 0;                                  /* the same install-efi.command */
	if (gCand[a].stamp[0] && gCand[b].stamp[0])
		return numLess(gCand[b].stamp, gCand[a].stamp) ? 2 : 0;
	if (gCand[a].stamp[0] || gCand[b].stamp[0])
		return gCand[a].stamp[0] ? 2 : 0;          /* stamps came later than every copy without one */
	if (gCand[a].ver[0] || gCand[b].ver[0]) {
		if (strcmp(gCand[a].ver, gCand[b].ver))
			return strcmp(gCand[a].ver, gCand[b].ver) > 0 ? 1 : 0;
	}
	if (a >= 3 || b >= 3 || !gCand[a].mt[0] || !gCand[b].mt[0])   /* installed or in-app copy: its date says nothing */
		return 0;
	return numLess(gCand[b].mt, gCand[a].mt) ? 1 : 0;
}
/* async (on request): the look at every copy (below), off the main thread */
static void srcDone(id self, SEL _c, id res);
static void srcThread(id self, SEL _c, id arg) {
	id pool = m0(m0(C("NSAutoreleasePool"), "alloc"), "init");
	static char out[NSRC * 2500];                  /* one srcThread at a time (srcInfo runs once, from main) */
	char line[2400];
	out[0] = 0;
	FILE *p = popen(utf8(arg), "r");
	if (p) {
		while (fgets(line, sizeof(line), p)) {
			size_t k = strlen(out);
			snprintf(out + k, sizeof(out) - k, "%s", line);
		}
		pclose(p);
	}
	((void (*)(id, SEL, SEL, id, BOOL))objc_msgSend)(self, S("performSelectorOnMainThread:withObject:waitUntilDone:"),
		S("srcDone:"), ns(out), 0);
	m0(pool, "release");
}
static void srcParse(const char *s) {          /* srcThread's lines: index, stamp, version, date, checksum, real path */
	char line[2400], *f[8];
	while (*s) {
		const char *e = strchr(s, '\n');
		size_t l = e ? (size_t)(e - s) + 1 : strlen(s);
		snprintf(line, sizeof(line), "%.*s", (int)(l < sizeof(line) ? l : sizeof(line) - 1), s);
		s += l;
		int n = split(line, f, 7);
		int i = f[0][0] >= '0' && f[0][0] < '0' + NSRC && !f[0][1] ? f[0][0] - '0' : -1;
		if (i < 0 || n < 6)
			continue;
		for (const char *c = f[1]; *c; c++) if (*c < '0' || *c > '9') { f[1] = ""; break; }   /* digits only */
		for (const char *c = f[3]; *c; c++) if (*c < '0' || *c > '9') { f[3] = ""; break; }
		snprintf(gCand[i].stamp, sizeof(gCand[i].stamp), "%s", strlen(f[1]) >= 8 && strlen(f[1]) < sizeof(gCand[i].stamp) ? f[1] : "");
		snprintf(gCand[i].ver, sizeof(gCand[i].ver), "%s", f[2]);
		snprintf(gCand[i].mt, sizeof(gCand[i].mt), "%s", f[3]);
		snprintf(gCand[i].ck, sizeof(gCand[i].ck), "%s", strchr(f[4], '-') ? f[4] : "");
		snprintf(gCand[i].phys, sizeof(gCand[i].phys), "%s", f[5][0] == '/' ? f[5] : "");
	}
}
static void srcInfo(void) {                    /* stamp, version, date, checksum, real path of each readable copy */
	static char cmd[16000];
	char q[2300];
	size_t k = 0;
	cmd[0] = 0;
	for (int i = 0; i < NSRC; i++) {
		if (!gCand[i].ok)
			continue;
		shq(gCand[i].dir, q, sizeof(q));
		k = strlen(cmd);
		snprintf(cmd + k, sizeof(cmd) - k, "d=%s; f=\"$d/install-efi.command\"; "
			"s=$(awk 'BEGIN { s = \"\"; v = \"\" } "
			"s == \"\" && /^#[ \\t]*EFI5920G_BUILD=[0-9]/ { x = $0; sub(/^#[ \\t]*EFI5920G_BUILD=/, \"\", x); sub(/[^0-9].*$/, \"\", x); s = x } "
			"{ l = \" \" $0; while (match(l, /[^0-9.]2\\.[0-9]+(\\.[0-9]+)*:/)) { t = substr(l, RSTART + 1, RLENGTH - 2); "
			"l = substr(l, RSTART + RLENGTH); n = split(t, a, \".\"); w = \"\"; "
			"for (j = 1; j <= 4; j++) w = w sprintf(\"%%04d\", j <= n ? a[j] + 0 : 0); if (w > v) v = w } } "
			"END { printf \"%%s\\t%%s\", s, v }' \"$f\" 2>/dev/null); case \"$s\" in *'\t'*) ;; *) s='\t' ;; esac; "
			"printf '%d\\t%%s\\t%%s\\t%%s\\t%%s\\n' \"$s\" \"$(stat -f %%m \"$f\" 2>/dev/null)\" "
			"\"$(cksum < \"$f\" 2>/dev/null | awk '{ print $1 \"-\" $2 }')\" \"$(cd \"$d\" 2>/dev/null && pwd -P)\"; ", q, i);
		if (strlen(cmd) + 64 >= sizeof(cmd)) {     /* never read a cut-short command */
			cmd[0] = 0;
			break;
		}
	}
	if (!cmd[0]) {                                 /* nothing to look at: on at once */
		srcDone(gTarget, 0, 0);
		return;
	}
	((void (*)(id, SEL, SEL, id, id))objc_msgSend)(C("NSThread"), S("detachNewThreadSelector:toTarget:withObject:"),
		S("srcThread:"), gTarget, ns(cmd));
}
static void srcUse(int i) {                    /* the scripts and EFI trees of copy i from now on */
	gSrcUse = i;
	if (gCfPath[0])                                /* alt7e: another script, another catalog */
		cfClear();
	gNCf = 0;
	snprintf(gSrc, sizeof(gSrc), "%s", gCand[i].dir);
	snprintf(gExScript, sizeof(gExScript), "%s/Extras/install-acer-extras.command", gSrc);   /* 2.8 */
	gHaveEx = access(gExScript, 0) == 0;
	xaFind();                                      /* xapps7h: Extras/install-extra-apps.command beside it */
	ruFind();                                      /* ui7m-c4: Extras/make-rescue-usb.command beside it */
	clFind();                                      /* cleanup7h: Extras/cleanup-old-installs.command beside it */
	gSrcFallback = i >= 2;                         /* 2.9.9.5: not beside this app */
	if (i < 2)
		srcPref(0, 0, gSrc);
	gSrcNewer = -1;
	gSrcWhy = 0;
	for (int j = 0; j < NSRC; j++) {               /* a copy that is (or only looks) newer than this one: offered */
		int w = srcNewer(j, i);
		if (w > gSrcWhy) {
			gSrcNewer = j;
			gSrcWhy = w;
		}
	}
}
static int gSrcBeside = -1;                   /* async: findSource's copy beside this app, for srcPick */
static int findSource(void) {
	char bp[1024];
	untranslocate(utf8(m0(m0(C("NSBundle"), "mainBundle"), "bundlePath")), bp, sizeof(bp));
	realDir(bp, sizeof(bp));
	char dir[1024], cand[NSRC][1100];
	snprintf(dir, sizeof(dir), "%s", bp);
	char *sl = dir + strlen(dir);
	while (sl > dir && *sl != '/') sl--;
	*sl = 0;                                       /* the folder the app is in */
	snprintf(cand[0], sizeof(cand[0]), "%s", dir);
	snprintf(cand[1], sizeof(cand[1]), "%s", dir);      /* Extras/ of the unzipped EFI folder: its parent */
	sl = cand[1] + strlen(cand[1]);
	while (sl > cand[1] && *sl != '/') sl--;
	if (sl > cand[1]) *sl = 0; else snprintf(cand[1], sizeof(cand[1]), "%s/..", dir);
	srcPref(cand[2], sizeof(cand[2]), 0);                            /* 2.9.2: where it was found last time */
	snprintf(cand[3], sizeof(cand[3]), "/Library/Application Support/Acer5920G/EFI-Installer");
	snprintf(cand[4], sizeof(cand[4]), "%s/Contents/Resources/EFI-Installer", bp);
	int beside = -1, blockedBeside = 0;
	for (int i = 0; i < NSRC; i++) {
		char a[1200], b[1200];
		memset(&gCand[i], 0, sizeof(gCand[i]));
		snprintf(gCand[i].dir, sizeof(gCand[i].dir), "%s", cand[i]);
		if (!cand[i][0] || (i == 1 && beside == 0))
			continue;
		snprintf(a, sizeof(a), "%s/install-efi.command", cand[i]);
		snprintf(b, sizeof(b), "%s/EFI/OC/OpenCore.efi", cand[i]);
		if (blockedByPrivacy(a, cand[i])) {
			if (i < 2)
				blockedBeside = 1;
			continue;
		}
		if (access(a, 0) == 0 && access(b, 0) == 0) {
			gCand[i].ok = 1;
			if (i < 2 && beside < 0)
				beside = i;
		}
	}
	/* the files beside this app are there but macOS does not let the app read them: say so (the privacy message), never
	   use another, maybe older, copy instead */
	if (blockedBeside && beside < 0)
		return 0;
	int use = beside;                              /* async: for now (srcPick picks again once srcInfo is in) */
	for (int j = 2; use < 0 && j < NSRC; j++)
		if (gCand[j].ok)
			use = j;
	if (use < 0)
		return 0;
	gSrcBeside = beside;
	gBlocked[0] = 0;                               /* (a remembered folder macOS would not let it read: not needed) */
	gSrcOverBeside = 0;
	srcUse(use);
	return 1;
}
static void srcPick(void) {                    /* findSource's pick, with the build stamps srcInfo found */
	int beside = gSrcBeside, use = beside;
	if (use >= 0) {                                /* beside the app: only a copy newer by its build stamp goes first */
		for (int j = 0; j < NSRC; j++)
			if (srcNewer(j, use) == 2)
				use = j;
	} else {                                       /* a loose copy of the app: the newest of the others */
		for (int j = 2; j < NSRC; j++)
			if (gCand[j].ok && (use < 0 || srcNewer(j, use)))
				use = j;
	}
	if (use < 0)
		return;
	gSrcOverBeside = beside >= 0 && use != beside;
	srcUse(use);
}
static void srcDone(id self, SEL _c, id res) {  /* main thread: srcThread's answer is in */
	srcParse(res ? utf8(res) : "");
	srcPick();
	infoShow();
	refreshChoices();
	listAsync(1);                                  /* 2.8: in the background (listDone fills the window) */
}
static void newerPressed(id self, SEL _c, id sender) {   /* 2.9.9.11: "Use the newer files" */
	if (gBusy || gSrcNewer < 0 || !gCand[gSrcNewer].ok)
		return;
	int j = gSrcNewer, t = curT();
	gSrcOverBeside = j >= 2 ? 2 : 0;
	srcUse(j);
	snprintf(gWantT, sizeof(gWantT), "%s", t >= 0 ? gT[t].id : "");
	char m[1300];
	snprintf(m, sizeof(m), "Using the newer files in %s. Looking for disks\xE2\x80\xA6", gSrc);
	say(m);
	gBusy = 1;
	infoShow();
	refreshChoices();
	bar(0, 1);
	listAsync(1);                                  /* the laptops, releases and partitions of those files */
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

/* ---- alt7e (contract 1530d, owner 10 Dec): Other Setup\xE2\x80\xA6 ----
   EFI5920G_LIST=configs EFI5920G_PRESET_BUILD=debug|release prints, for each alternative config of the 5920G tree whose
   file is in that build:  C path kind model group name purpose darwin_min darwin_max  (path: relative to the EFI folder,
   alt-configs/... or EFI/OC/config.plist for the standard one). It is
   read as the other lists are (a background shell writes a file; the existing tick: timer picks it up: no popen and no
   new timer), when the sheet opens, for the Startup build picked then. The sheet shows the rows of the kind picked
   under Use For, in the contract's group order, tests only with "Show tests" (off each time), and greys out (and marks)
   the rows whose darwin span misses the system picked (All releases: 10.4 - 10.11). The one used goes to
   install-efi.command as EFI5920G_PRESET_CONFIG=<path>, which overrides release, kind, model and variant (PART, BUILD,
   BOOT, LAPTOP, GPU, BIOS and SMBIOS_MODE stay). The list needs an install-efi.command that knows PRESET_CONFIG; an
   older one is not asked. Only for the Aspire 5920G (a5920g, this folder's own trees): hidden for other laptops, for
   Mac (No OpenCore) and on a real Mac. */
static const char *const kCfGrp[] = {"standard", "hardware", "power", "input", "look", "rollback", "tools", "test"};
static const char *const kCfGrpTitle[] = {"Standard", "Other Hardware", "Power and Cooling", "Keyboard and Trackpad", "Look",
	"Go Back to Earlier Drivers", "Tools", "Tests"};
#define NCFG ((int)(sizeof(kCfGrp) / sizeof(kCfGrp[0])))
static int gCfMap[MAXCF + 3 * NCFG], gCfModal;
#define NCFMAP ((int)(sizeof(gCfMap) / sizeof(gCfMap[0])))
static int cfAllowed(void) {
	int l = curL();
	return l >= 0 && !macMode() && !realMac();     /* cfall7h: every laptop (its own LAPTOPS/<id>/CATALOG.tsv) */
}
static int cfV2D(const char *s) {                  /* "10.7" -> 11, "11" -> 20, "26" -> 25 */
	int a = atoi(s), b = 0;
	const char *d = strchr(s, '.');
	if (d) b = atoi(d + 1);
	return a == 10 ? b + 4 : a >= 11 && a <= 15 ? a + 9 : a >= 26 ? a - 1 : 0;
}
static void cfSpan(int *lo, int *hi) {             /* the darwin span of the system picked (none: the one running) */
	int r = curR();
	*lo = 8;
	*hi = 15;
	if (r < 0) {
		if (gDarwin >= 8) *lo = *hi = gDarwin;
		return;
	}
	const char *s = gRl[r].rel, *dash = strchr(s, '-');
	if (s[0] < '0' || s[0] > '9') {                /* any: 10.4 - 10.11.6; dump: every system */
		if (!strcmp(s, "dump")) *hi = 25;
		return;
	}
	*lo = cfV2D(s);
	*hi = dash ? cfV2D(dash + 1) : *lo;
	if (!*lo || !*hi) {
		*lo = 8;
		*hi = 25;
	}
}
static int cfFits(int i) {
	int lo, hi;
	cfSpan(&lo, &hi);
	return gCf[i].dmax >= lo && gCf[i].dmin <= hi;
}
static void cfVer(int d, char *b, size_t n) {      /* 8 -> 10.4, 20 -> 11, 25 -> 26 */
	if (d <= 19) snprintf(b, n, "10.%d", d - 4);
	else snprintf(b, n, "%d", d <= 24 ? d - 9 : d + 1);
}
static const char *cfBuild(void) { return gHaveRelease && selIndex(gBuild) == 1 ? "release" : "debug"; }
static const char *cfEnv(void) {                   /* presets(): in place of hwEnv(); the card fitted stays */
	static char b[400];
	char q[300];
	shq(gCfPath, q, sizeof(q));
	const char *g = strstr(hwEnv(), " EFI5920G_PRESET_GPU=");
	snprintf(b, sizeof(b), " EFI5920G_PRESET_CONFIG=%s%s", q, g ? g : "");
	return b;
}
static void cfAsync(void) {
	static int n;
	static char cmd[2800];
	char q[1100], qf[300], ql[120];
	int l = curL();
	if (gCfLoading)                                /* a list asked for before (the sheet closed and opened again) */
		unlink(gCfFile);
	snprintf(gCfListLap, sizeof(gCfListLap), "%s", l >= 0 ? gL[l].id : "a5920g");   /* cfall7h */
	shq(gCfListLap, ql, sizeof(ql));
	snprintf(gCfFile, sizeof(gCfFile), "%s/cfg-%d", runDir(), ++n);
	shq(gSrc, q, sizeof(q));
	shq(gCfFile, qf, sizeof(qf));
	snprintf(cmd, sizeof(cmd), "( cd %s && { grep -q PRESET_CONFIG ./install-efi.command 2>/dev/null && /usr/bin/env "
		"EFI5920G_LIST=configs EFI5920G_PRESET_LAPTOP=%s EFI5920G_PRESET_BUILD=%s /bin/bash ./install-efi.command 2>/dev/null; } > %s.part; "
		"mv %s.part %s ) > /dev/null 2>&1 < /dev/null &", q, ql, cfBuild(), qf, qf, qf);
	gCfLoading = 1;
	gNCf = 0;
	bgSys(cmd);                                     /* ui7m-c5: the shell starts on a worker thread */
}
static int cfMine(const char *p) {                 /* cfall7h: the laptop's own rows (the script falls back to the 5920G list) */
	char pre[64];
	if (!gCfListLap[0] || !strcmp(gCfListLap, "a5920g"))
		return strncmp(p, "LAPTOPS/", 8) != 0;
	snprintf(pre, sizeof(pre), "LAPTOPS/%s/", gCfListLap);
	return !strncmp(p, pre, strlen(pre));
}
static void xaCurly(char *s, size_t n);
static CGFloat xaTall(id lab, CGFloat w, CGFloat max);
static void cfDone(void) {
	FILE *f = fopen(gCfFile, "r");
	char line[1100], *fl[10];
	gCfLoading = 0;
	gNCf = 0;
	if (f) {
		while (fgets(line, sizeof(line), f)) {
			int n = split(line, fl, 10);
			if (n < 9 || strcmp(fl[0], "C") || gNCf >= MAXCF || !fl[1][0] || fl[1][0] == '/' || strstr(fl[1], "..") ||
			    strlen(fl[1]) >= sizeof(gCf[0].path) || !cfMine(fl[1]))   /* cfall7h */
				continue;
			snprintf(gCf[gNCf].path, sizeof(gCf[0].path), "%s", fl[1]);
			snprintf(gCf[gNCf].kind, sizeof(gCf[0].kind), "%s", fl[2]);
			snprintf(gCf[gNCf].model, sizeof(gCf[0].model), "%s", fl[3]);
			snprintf(gCf[gNCf].name, sizeof(gCf[0].name), "%s", fl[5]);
			snprintf(gCf[gNCf].purpose, sizeof(gCf[0].purpose), "%s", fl[6]);
			enDash(gCf[gNCf].name, sizeof(gCf[0].name));
			enDash(gCf[gNCf].purpose, sizeof(gCf[0].purpose));
			const char *wn = wifiText(gCf[gNCf].name);   /* AirPort on 10.4 - 10.6 (a new text only where it differs) */
			if (wn != gCf[gNCf].name)
				snprintf(gCf[gNCf].name, sizeof(gCf[0].name), "%s", wn);
			wn = wifiText(gCf[gNCf].purpose);
			if (wn != gCf[gNCf].purpose)
				snprintf(gCf[gNCf].purpose, sizeof(gCf[0].purpose), "%s", wn);
			xaCurly(gCf[gNCf].name, sizeof(gCf[0].name));
			xaCurly(gCf[gNCf].purpose, sizeof(gCf[0].purpose));
			gCf[gNCf].grp = 6;                     /* a group this app does not know: with the tools */
			for (int g = 0; g < NCFG; g++)
				if (!strcmp(fl[4], kCfGrp[g]))
					gCf[gNCf].grp = g;
			if (!strncmp(fl[4], "test", 4))        /* the contract: any group starting with "test" is a test */
				gCf[gNCf].grp = NCFG - 1;
			gCf[gNCf].dmin = atoi(fl[7]);
			gCf[gNCf].dmax = atoi(fl[8]) ? atoi(fl[8]) : 99;
			gNCf++;
		}
		fclose(f);
	}
	unlink(gCfFile);
	sdCfIn();                                      /* sd7h: asked for by Show SD cards in the startup picker */
	lpCfIn();                                      /* lp7l: asked for by Root Patches... */
	if (gCfSheet)
		cfFill();
}
static void cfInfoShow(void) {                     /* the purpose of the row selected, and why one is greyed out */
	int s = selIndex(gCfPop), i = s >= 0 && s < NCFMAP ? gCfMap[s] : -1;
	char b[600], a[16], z[16];
	if (i < 0) {
		mBool(gCfUse, "setEnabled:", 0);
		setText(gCfInfo, gCfLoading ? "" : !gNCf ? "No other setups in this EFI folder. The newer EFI download has them." : "None of the other setups is for this Use For choice.");
		return;
	}
	int ok = cfFits(i);
	cfVer(gCf[i].dmin, a, sizeof(a));
	cfVer(gCf[i].dmax, z, sizeof(z));
	{                                              /* cfrange7h: say why, and flag lowered SIP */
		int lo, hi;
		size_t m;
		cfSpan(&lo, &hi);
		if (ok)
			snprintf(b, sizeof(b), "%s", gCf[i].purpose);
		else if (hi < gCf[i].dmin && gCf[i].dmax >= 25)
		{                                          /* ui7j: name each end by its own version */
			char an[40];
			xaSys(a, an, sizeof(an));
			snprintf(b, sizeof(b), "%s Needs %s or later.", gCf[i].purpose, an);
		} else {
			char an[40], zn[40];
			xaSys(a, an, sizeof(an));
			xaSys(z, zn, sizeof(zn));
			snprintf(b, sizeof(b), "%s Not for this system: made for %s%s%s.", gCf[i].purpose, an,
				gCf[i].dmax != gCf[i].dmin ? " \xE2\x80\x93 " : "", gCf[i].dmax != gCf[i].dmin ? zn : "");
		}
		m = strlen(b);
		if (strstr(gCf[i].path, "rootpatch") && m + 50 < sizeof(b))
			snprintf(b + m, sizeof(b) - m, " Turns off System Integrity Protection.");
	}
	setText(gCfInfo, b);
	{                                              /* r1: Show tests right under the note */
		CGFloat th = xaTall(gCfInfo, 508, 56);
		((void (*)(id, SEL, NSRect))objc_msgSend)(gCfInfo, S("setFrame:"), R(112, 168, 508, th));
		moveTo(gCfTests, 110, 168 + th + 6);
	}
	mBool(gCfUse, "setEnabled:", ok);
}
/* the sheet's Use For pop-up: item -> the kind in the C lines, and -> the main window's kind (kindSel: 0 cacheless,
   1 installer, 2 Mkext) */
static const char *const kCfKind[3] = {"installed-mkext", "installed", "installer"};
static int cfKindSel(const char *k) { return !strcmp(k, "installer") ? 1 : !strcmp(k, "installed") ? 0 : 2; }
static void cfItem(id menu, const char *t, int on, int indent) {
	id it = ((id (*)(id, SEL, id, SEL, id))objc_msgSend)(menu, S("addItemWithTitle:action:keyEquivalent:"), ns(t), (SEL)0,
		ns(""));
	mBool(it, "setEnabled:", on);
	if (indent && ((BOOL (*)(id, SEL, SEL))objc_msgSend)(it, S("respondsToSelector:"), S("setIndentationLevel:")))   /* 10.5+ */
		mLong(it, "setIndentationLevel:", 1);
}
static void cfFill(void) {
	int k = 0, sel = -1, first = -1, tests = mGetLong(gCfTests, "state") != 0, r = curR(), t = curT();
	const char *ke = kCfKind[selIndex(gCfKindPop) > 0 ? selIndex(gCfKindPop) : 0];
	id menu = m0(gCfPop, "menu");
	char b[300];
	miAvail(((id (*)(id, SEL, long))objc_msgSend)(gCfKindPop, S("itemAtIndex:"), 2), !(t >= 0 && isInternal(t)));
	snprintf(b, sizeof(b), "Startup: %s. System: %s.", gHaveRelease && selIndex(gBuild) == 1 ? "Everyday (Release)" :
		"Troubleshooting (Debug)", r >= 0 ? gRl[r].label : "the one running now");
	setText(gCfFor, b);
	m0(gCfPop, "removeAllItems");
	if (gCfLoading) {
		cfItem(menu, "Looking for the other setups\xE2\x80\xA6", 0, 0);
		gCfMap[0] = -1;
		mLong(gCfPop, "selectItemAtIndex:", 0);
		mBool(gCfPop, "setEnabled:", 0);
		cfInfoShow();
		return;
	}
	for (int g = 0; g < NCFG; g++) {
		if (!strcmp(kCfGrp[g], "test") && !tests)
			continue;
		int head = 0;
		for (int i = 0; i < gNCf && k + 3 <= NCFMAP; i++) {
			if (gCf[i].grp != g || strcmp(gCf[i].kind, ke))
				continue;
			if (!cfFits(i) && !uiAvailShowAll())   /* ui7m-c2 */
				continue;
			if (!head) {                           /* the group's name, greyed, after a separator */
				if (k) {
					m1(menu, "addItem:", m0(C("NSMenuItem"), "separatorItem"));
					gCfMap[k++] = -1;
				}
				cfItem(menu, kCfGrpTitle[g], 0, 0);
				gCfMap[k++] = -1;
				head = 1;
			}
			int ok = cfFits(i);
			snprintf(b, sizeof(b), "%s%s", gCf[i].name, ok ? "" : gCf[i].dmax >= 25 && gCf[i].dmin >= 20 ? " (needs macOS 11 or later)" : " (not for this system)");   /* shots7f I04, cfrange7h */
			cfItem(menu, b, ok, 1);
			if (!strcmp(gCf[i].path, gCfPath))
				sel = k;
			if (first < 0 && ok)
				first = k;
			gCfMap[k++] = i;
		}
	}
	if (!k) {
		cfItem(menu, gNCf ? "No other setups for this Use For choice" : "No other setups in this EFI folder", 0, 0);
		gCfMap[k++] = -1;
	}
	mLong(gCfPop, "selectItemAtIndex:", sel >= 0 ? sel : first >= 0 ? first : 0);
	mBool(gCfPop, "setEnabled:", first >= 0);
	cfInfoShow();
}
static void cfSheetBuild(void) {
	const CGFloat w = 640, h = 300;
	gCfSheet = ((id (*)(id, SEL, NSRect, unsigned long, unsigned long, BOOL))objc_msgSend)(m0(C("NSPanel"), "alloc"),
		S("initWithContentRect:styleMask:backing:defer:"), R(0, 0, w, h), 1, 2, 0);
	mBool(gCfSheet, "setReleasedWhenClosed:", 0);
	id cv = mRect(m0(C("AcerInstFlip"), "alloc"), "initWithFrame:", R(0, 0, w, h));
	m1(gCfSheet, "setContentView:", cv);
	m0(cv, "release");
	id was = gView;
	gView = cv;
	label(R(20, 14, w - 40, 20), "Other Setup", 14.0, 1, 0);
	gCfDesc = label(R(20, 36, w - 40, 44), "Ready-made setups for this laptop. The one you use replaces the normal setup; Normal Setup goes back.", 11.0, 0, grey(0.40));
	gCfFor = label(R(20, 84, w - 40, 16), "", 11.0, 0, grey(0.40));
	id kl = label(R(20, 112, 84, 17), "Use For:", 12.0, 0, grey(0.0));
	((void (*)(id, SEL, long))objc_msgSend)(kl, S("setAlignment:"), UI_RIGHT);
	gCfKindPop = popup(R(110, 108, w - 130, 26), "cfTests:");
	mBool(gCfKindPop, "setAutoenablesItems:", 0);
	m1(gCfKindPop, "addItemWithTitle:", ns("Installed system"));
	m1(gCfKindPop, "addItemWithTitle:", ns("Installed system (fallback)"));
	m1(gCfKindPop, "addItemWithTitle:", ns("Installer (USB stick)"));
	m1(gCfKindPop, "setToolTip:", ns("Shows the setups made for this way of starting."));
	id sl = label(R(20, 142, 84, 17), "Setup:", 12.0, 0, grey(0.0));
	((void (*)(id, SEL, long))objc_msgSend)(sl, S("setAlignment:"), UI_RIGHT);
	gCfPop = popup(R(110, 138, w - 130, 26), "cfSel:");
	m1(gCfPop, "setToolTip:", ns("The ready-made setup Install will use in place of the normal one."));
	mBool(gCfPop, "setAutoenablesItems:", 0);
	gCfInfo = label(R(112, 168, w - 132, 44), "", 11.0, 0, grey(0.30));
	gCfTests = button(R(110, 218, 300, 18), "Show tests", "cfTests:", 3);
	m1(gCfTests, "setToolTip:", ns("Experiments for finding a fault: use one only when asked to try it, then go back."));
	gCfNormal = button(R(16, h - 46, 150, 32), "Normal Setup", "cfButton:", -1);
	mLong(gCfNormal, "setTag:", 3);
	m1(gCfNormal, "setToolTip:", ns("Back to the setup picked in the main window: system, Use For, hardware and Mac model."));
	id can = button(R(w - 16 - 150 - 84, h - 46, 84, 32), "Cancel", "cfButton:", -1);
	mLong(can, "setTag:", 2);
	m1(can, "setToolTip:", ns("Closes this sheet and keeps the setup as it was."));
	m1(can, "setKeyEquivalent:", ns("\x1b"));
	gCfUse = button(R(w - 16 - 150, h - 46, 150, 32), "Use This Setup", "cfButton:", -1);
	mLong(gCfUse, "setTag:", 1);
	m1(gCfUse, "setToolTip:", ns("Install will put this setup on in place of the normal one."));
	m1(gCfUse, "setKeyEquivalent:", ns("\r"));
	gView = was;
}
static void cfClear(void) {                        /* back to the normal setup: the main window's own kind and Mac */
	gCfPath[0] = 0;
	if (gCfKeepKind >= 0) {
		kindSet(gCfKeepKind);
		mLong(gModel, "selectItemAtIndex:", gCfKeepModel);
		gKindUser = gCfKeepUser;
		gCfKeepKind = -1;
	}
}
static void cfSheetEnd(void) {
	id app = m0(C("NSApplication"), "sharedApplication");
	if (gCfModal)
		m0(app, "stopModal");
	else
		m1(app, "endSheet:", gCfSheet);
	m1(gCfSheet, "orderOut:", (id)0);
}
static int cfVisible(id w) { return w && ((BOOL (*)(id, SEL))objc_msgSend)(w, S("isVisible")); }   /* sel-ok: only ever passed NSWindows/NSPanels (NSWindow isVisible 10.0) */
static void otherPressed(id self, SEL _c, id sender) {
	if (gBusy || !cfAllowed() || cfVisible(gCfSheet) || cfVisible(gSheet) || m0(m0(C("NSApplication"), "sharedApplication"), "modalWindow"))
		return;
	if (!gCfSheet)
		cfSheetBuild();
	mLong(gCfTests, "setState:", gCfPath[0] && gCfIsTest);   /* off, unless the setup in use is a test */
	{   /* the list of the setup in use, else of the main window's Use For */
		int k = gCfPath[0] ? gCfKind : kindSel();
		mLong(gCfKindPop, "selectItemAtIndex:", k == 2 ? 0 : k == 0 ? 1 : 2);
	}
	mBool(gCfNormal, "setEnabled:", gCfPath[0] != 0);
	cfAsync();                                     /* the list of the Startup build picked now */
	cfFill();                                      /* "Looking for the other setups..." until it is in */
	id app = m0(C("NSApplication"), "sharedApplication");
	SEL bs = S("beginSheet:modalForWindow:modalDelegate:didEndSelector:contextInfo:");
	uiCtlCompact(gCfSheet);                        /* r1: before the fit, as main() does */
	uiFitTree(m0(gCfSheet, "contentView"));
	gCfModal = !((BOOL (*)(id, SEL, SEL))objc_msgSend)(app, S("respondsToSelector:"), bs);
	if (gCfModal) {                                /* as the Extras sheet: the same panel, application-modal */
		m0(gCfSheet, "center");
		m1(app, "runModalForWindow:", gCfSheet);
	} else
		sheetBegin(app, bs, gCfSheet);
}
static void cfSel(id self, SEL _c, id sender) { cfInfoShow(); }
static void cfTests(id self, SEL _c, id sender) { cfFill(); }
static void cfButton(id self, SEL _c, id sender) {
	long t = mGetLong(sender, "tag");
	char m[300];
	if (t == 1) {                                  /* Use This Setup */
		int s = selIndex(gCfPop), i = s >= 0 && s < NCFMAP ? gCfMap[s] : -1;
		if (i < 0 || !cfFits(i))
			return;
		snprintf(gCfPath, sizeof(gCfPath), "%s", gCf[i].path);
		snprintf(gCfName, sizeof(gCfName), "%s", gCf[i].name);
		snprintf(gCfPurpose, sizeof(gCfPurpose), "%s", gCf[i].purpose);
		gCfIsTest = gCf[i].grp == NCFG - 1;
		snprintf(gCfLap, sizeof(gCfLap), "%s", gCfListLap);   /* cfall7h */
		snprintf(gCfBuild, sizeof(gCfBuild), "%s", cfBuild());
		if (gCfKeepKind < 0) {                     /* what the main window had, for Normal Setup */
			gCfKeepKind = kindSel();
			gCfKeepModel = selIndex(gModel);
			gCfKeepUser = gKindUser;
		}
		gCfKind = cfKindSel(gCf[i].kind);          /* shown in the main window (greyed out): the setup's own */
		gCfModel = !strcmp(gCf[i].model, "mbp51") ? 2 : !strcmp(gCf[i].model, "mbp31") ? 4 : 1;
	} else if (t == 3)                             /* Normal Setup */
		cfClear();
	cfSheetEnd();
	if (t == 2)
		return;
	refreshChoices();
	snprintf(m, sizeof(m), "Other setup picked: %s. Install puts it on in place of the normal setup.", gCfName);
	say(t == 1 ? m : "Back to the normal setup.");
}
static void cfRefresh(void) {                      /* end of refreshChoices: the button, and the rows the setup replaces */
	char b[400];
	if (!gOther)
		return;
	int ok = cfAllowed();
	if (gCfPath[0] && (!ok || strcmp(gCfBuild, cfBuild()) || strcmp(gCfLap, gL[curL()].id))) {   /* cfall7h: + another laptop */   /* another laptop, Mac (No OpenCore), a real Mac, or
	                                                  another Startup build (its list may not have it): never sent */
		cfClear();
		if (!gBusy && !gLpOwn)                 /* c24: the patches picked beforehand are looked up again, no words */
			say(!ok ? "The other setup was dropped: it does not apply to a real Mac."
			        : strcmp(gCfBuild, cfBuild()) == 0 ? gAdv ? "The other setup was dropped: it was for another laptop. Pick one for this "
			        "laptop under Other Setup\xE2\x80\xA6" : "The other setup was dropped: it was for another laptop. To pick one for this laptop, "
			        "click Advanced, then Other Setup\xE2\x80\xA6"
			        : gAdv ? "The other setup was dropped: Startup changed. Pick it again under Other Setup\xE2\x80\xA6 if that build has it."
			        : "The other setup was dropped: Startup changed. To pick it again, click Advanced, then Other Setup\xE2\x80\xA6");
		refreshChoices();                          /* the enables again, with the restored kind (gCfPath is empty now) */
		return;
	}
	int show = ok && (gAdv || gCfPath[0]);         /* r1 (D-016): Basic shows it only while a setup is in use, for the way back */
	mBool(gOther, "setHidden:", !show);
	uiAvailCodeHidden(gOther, !show);
	mBool(gOther, "setEnabled:", ok && !gBusy);
	((void (*)(id, SEL, NSRect))objc_msgSend)(gRel, S("setFrame:"), R(CX, gRelY, show ? CW - 136 : CW, 26));
	if (!gCfPath[0]) {
		m1(gRelInfo, "setToolTip:", (id)0);
		return;
	}
	kindSet(gCfKind);                              /* the setup's own kind and Mac, greyed out (they come with it) */
	mLong(gModel, "selectItemAtIndex:", gCfModel);
	id off[] = {gRel, gKind[0], gKind[1], gKind[2], gHw[0], gHw[1], gHw[2], gMem, gModel, gLeo};
	for (int i = 0; i < (int)(sizeof(off) / sizeof(off[0])); i++)
		mBool(off[i], "setEnabled:", 0);   /* sel-ok: off[] holds popup() NSPopUpButtons and button() NSButtons only (NSControl setEnabled: 10.0) */
	for (int s = 0; s < gNSlot; s++)              /* devslots7e: not sent with PRESET_CONFIG */
		mBool(gSlotPop[s], "setEnabled:", 0);
	devLine();
	if (gCfKind == 1 && curT() >= 0 && isInternal(curT())) {   /* an installer setup: never on an internal disk */
		mBool(gCheck, "setEnabled:", 0);
		mBool(gInstall, "setEnabled:", 0);
	}
	snprintf(b, sizeof(b), "Setup: %s (in place of the normal setup).", gCfName);
	setText(gRelInfo, b);
	snprintf(b, sizeof(b), "%s\n\nFile: %s. To go back: Other Setup\xE2\x80\xA6, then Normal Setup.", gCfPurpose, gCfPath);
	m1(gRelInfo, "setToolTip:", ns(b));
}
/* the pane's Option-click on Install EFI: OpenOtherSetup = when (CFAbsoluteTime, seconds) in this app's settings, read
   when the app becomes active (started, or already running and brought to the front), cleared once read, honoured for
   2 minutes; the sheet opens once the lists are in */
static void devWantNow(void);
static void xappsPressed(id self, SEL _c, id sender);
static int gWantXa;                                /* ui7m-c2: the pane's Extra Apps & Tools... */
static double gWantXaAt;
static void xaWantNow(void) {
	if (!gWantXa)
		return;
	if (CFAbsoluteTimeGetCurrent() - gWantXaAt > 120.0) {
		gWantXa = 0;
		return;
	}
	if (gListing || gBusy || gState != ST_IDLE || m0(m0(C("NSApplication"), "sharedApplication"), "modalWindow"))
		return;
	gWantXa = 0;
	xappsPressed(gTarget, 0, 0);
}
static void cfWantNow(void) {
	devWantNow();                                  /* ui7l */
	xaWantNow();                                   /* ui7m-c2 */
	if (gWantOther && CFAbsoluteTimeGetCurrent() - gWantAt > 120.0)
		gWantOther = 0;                            /* asked too long ago (busy until now): forgotten */
	if (!gWantOther || gListing || gBusy || !gNL || m0(m0(C("NSApplication"), "sharedApplication"), "modalWindow"))
		return;
	gWantOther = 0;
	if (cfAllowed())
		otherPressed(gTarget, 0, 0);
	else
		say(gAdv ? "Other Setup\xE2\x80\xA6 is for laptops that start through OpenCore: pick the laptop, then click Other Setup\xE2\x80\xA6"
		         : "Other Setup\xE2\x80\xA6 is for laptops that start through OpenCore: pick the laptop, then click Advanced and Other Setup\xE2\x80\xA6");   /* cfall7h */
}
static int gWantDev = -1;                          /* ui7l: the pane's Change... (a slot number, -1 none) */
static double gWantDevAt;
static void devWantNow(void) {
	static const char *const sl[8] = {"wifi", "bt", "lan", "wwan", "tv", "cpu", "gpu", "modem"};
	if (gWantDev < 0)
		return;
	if (CFAbsoluteTimeGetCurrent() - gWantDevAt > 120.0) {
		gWantDev = -1;
		return;
	}
	if (gListing || gBusy || !gNL || m0(m0(C("NSApplication"), "sharedApplication"), "modalWindow"))
		return;
	int w = gWantDev;
	gWantDev = -1;
	id p = 0;
	if (w == 6)
		p = gHw[0];
	else
		for (int s = 0; s < gNSlot; s++)
			if (w >= 0 && w < 8 && !strcmp(gDo[gSlotIdx[s][0]].slot, sl[w]))
				p = gSlotPop[s];
	if (p && !gAdv)                                /* r1 (D-026): the pop-up it points at is an Advanced one: Advanced for this run, the pref as it is */
		advSet(1, 0);
	if (p && !((BOOL (*)(id, SEL))objc_msgSend)(p, S("isHidden"))) {   /* sel-ok: p is an NSPopUpButton (NSView isHidden 10.3) */
		m1(gWin, "makeFirstResponder:", p);
		say("Pick the card in the highlighted pop-up, then Install. Every card that fits this laptop is listed.");
	} else
		say("This laptop has no such card pop-up for the system picked: pick the laptop and system first.");
}
static void cfAppActive(id self, SEL _c, id note) {
	CFStringRef a = CFStringCreateWithCString(0, "org.acer5920g.installer", kCFStringEncodingUTF8);
	long v = 0;
	if (a) {
		CFPreferencesAppSynchronize(a);            /* what the pane wrote a moment ago */
		CFRelease(a);
	}
	{                                              /* ui7l: the pane's Change... on Devices > Cards */
		long dv = 0, ds = 0, z = 0;
		prefNum("OpenDevices", &dv, 0);
		prefNum("OpenDevicesSlot", &ds, 0);
		if (dv) {
			double dd = CFAbsoluteTimeGetCurrent() - (double)dv;
			prefNum("OpenDevices", &z, 1);
			if (dd > -10.0 && dd < 120.0) {
				gWantDev = (int)ds;
				gWantDevAt = (double)dv;
			}
		}
	}
	{                                              /* ui7m-c2: the pane's Extra Apps & Tools... */
		long xv = 0, z = 0;
		prefNum("OpenExtraApps", &xv, 0);
		if (xv) {
			double dd = CFAbsoluteTimeGetCurrent() - (double)xv;
			prefNum("OpenExtraApps", &z, 1);
			if (dd > -10.0 && dd < 120.0) {
				gWantXa = 1;
				gWantXaAt = (double)xv;
			}
		}
	}
	{                                              /* c24: the pane's Set Up… for the patches: any laptop with a patch setup */
		long pv = 0, z = 0;
		prefNum("OpenPatches", &pv, 0);
		if (pv) {
			double dd = CFAbsoluteTimeGetCurrent() - (double)pv;
			prefNum("OpenPatches", &z, 1);
			if (dd > -10.0 && dd < 120.0)
				gLpAsk = 1;
		}
	}
	prefNum("OpenOtherSetup", &v, 0);
	if (v) {
		long z = 0;
		double d = CFAbsoluteTimeGetCurrent() - (double)v;
		prefNum("OpenOtherSetup", &z, 1);
		if (d > -10.0 && d < 120.0) {
			gWantOther = 1;
			gWantAt = (double)v;
		}
	}
	cfWantNow();
}

/* ---- sd7h (sweep1/sd/SD-CARD-SPEC.md sections 2-5, owner 10 Dec 2026; section 3 as corrected by sd-boot-2/FINDINGS.md,
   16 Dec 2026): SD cards as targets, and the card in the startup picker ----
   The background list (listAsync) also prints SD <disk> <kind> <size> for each whole disk that is an SD card:
   diskutil info's Protocol "Secure Digital" / "SD", or an ioreg parent IOSDHCIBlockDevice / VoodooSDHC (kind sdhci),
   AppleSDXC (apple), RealtekSDXC / RealtekCardReader / Sinetek_rtsx / SDDisk (realtek), or a USB reader whose product
   name holds Card Reader, SD, MMC or Multi-Card (usb); diskutil's SD with no class: builtin (Internal) or usb. Such a
   partition is titled "SD Card (<size>)" with the SdCard icon, and is never "internal" for this window's rules.
   The 5920G and every BIOS-only laptop cannot start from the built-in card slot (no INT 13h device): an EFI on the card
   is never read. So the card gets no start-up switch; its info line says so. On the disk or USB stick the laptop starts
   from, while a card sits in this laptop's own reader (sdhci / builtin; the laptop picked is the one detected), the switch
   "Show SD cards in the startup picker" (uiToggle: small NSSwitch 10.15+, a check box before; off by default) with the
   note "This laptop starts from its disk, which then shows the card." takes the place of the info line; on, it picks the
   laptop's config-sd-boot.plist (SdMmcPciHcDxe + SdDxe, ScanPolicy 0) from the Other Setup list as EFI5920G_PRESET_CONFIG,
   so it goes to THAT disk's EFI, never to the card's. Mac (No OpenCore), a real Mac, a ready-EFI laptop: none. */
static int sdOf(int t) {                           /* the SD card partition t is on, or -1 */
	char w[16];
	if (t < 0 || t >= gNT)
		return -1;
	snprintf(w, sizeof(w), "%s", gT[t].id);
	char *s = strchr(w + 4, 's');
	if (s)
		*s = 0;
	for (int i = 0; i < gNSd; i++)
		if (!strcmp(gSd[i].disk, w))
			return i;
	return -1;
}
static int sdIsBoot(void);
static int sdBios(void) {                          /* a BIOS laptop of this folder, the one detected (its own card reader) */
	int l = curL();
	return l >= 0 && !gL[l].more && !macMode() && !realMac() && !strcmp(gL[l].id, gDetected);
}
static int sdCapable(int t) {                      /* 1 the switch (a disk or stick), 2 the card's own line, 0 nothing */
	int card = 0;
	if (t < 0 || !sdBios())
		return 0;
	if (sdOf(t) >= 0)
		return 2;
	for (int i = 0; i < gNSd; i++)
		if (!strcmp(gSd[i].kind, "sdhci") || !strcmp(gSd[i].kind, "builtin"))
			card = 1;
	return card || sdIsBoot() ? 1 : 0;              /* a card in the laptop's reader, or the setup already picked */
}
static int sdIsBoot(void) {
	const char *b = strrchr(gCfPath, '/');
	return gCfPath[0] && !strcmp(b ? b + 1 : gCfPath, "config-sd-boot.plist");
}
static void sdTitle(int t, char *b, size_t n) {    /* "SD Card (31.9 GB) · 210 MB · EFI (disk2s1)" */
	int c = sdOf(t);
	char o[340];
	if (c < 0)
		return;
	if (gSd[c].size[0])
		snprintf(o, sizeof(o), "SD Card (%s) \xC2\xB7 %s", gSd[c].size, b);
	else
		snprintf(o, sizeof(o), "SD Card \xC2\xB7 %s", b);
	snprintf(b, n, "%s", o);
}
static void sdIcons(void) {                        /* the SdCard icon on the cards' items (NSMenuItem -setImage: 10.0) */
	static id img;
	static int tried;
	if (!tried) {
		tried = 1;
		id p = m1(m0(m0(C("NSBundle"), "mainBundle"), "resourcePath"), "stringByAppendingPathComponent:", ns("SdCard.icns"));
		img = m1(m0(C("NSImage"), "alloc"), "initWithContentsOfFile:", p);
		if (img)
			((void (*)(id, SEL, NSSize))objc_msgSend)(img, S("setSize:"), (NSSize){16, 16});
	}
	for (int i = 0; img && i < gNT && i < (int)mGetLong(gPart, "numberOfItems"); i++)
		if (sdOf(i) >= 0)
			m1(((id (*)(id, SEL, long))objc_msgSend)(gPart, S("itemAtIndex:"), i), "setImage:", img);
}
static void sdUse(int i) {                         /* the sd-boot setup, as Use This Setup does it */
	snprintf(gCfPath, sizeof(gCfPath), "%s", gCf[i].path);
	snprintf(gCfName, sizeof(gCfName), "%s", gCf[i].name);
	snprintf(gCfPurpose, sizeof(gCfPurpose), "%s", gCf[i].purpose);
	gCfIsTest = gCf[i].grp == NCFG - 1;
	snprintf(gCfBuild, sizeof(gCfBuild), "%s", cfBuild());
	snprintf(gCfLap, sizeof(gCfLap), "%s", gCfListLap);
	if (gCfKeepKind < 0) {
		gCfKeepKind = kindSel();
		gCfKeepModel = selIndex(gModel);
		gCfKeepUser = gKindUser;
	}
	gCfKind = cfKindSel(gCf[i].kind);
	gCfModel = !strcmp(gCf[i].model, "mbp51") ? 2 : !strcmp(gCf[i].model, "mbp31") ? 4 : 1;
}
static void sdCfIn(void) {                         /* cfDone: the list asked for by the switch is in */
	if (!gSdWant)
		return;
	gSdWant = 0;
	int ks = kindSel(), best = -1;
	const char *want = ks == 1 ? "installer" : ks == 2 ? "installed-mkext" : "installed";
	for (int i = 0; i < gNCf; i++) {
		const char *b = strrchr(gCf[i].path, '/');
		if (strcmp(b ? b + 1 : gCf[i].path, "config-sd-boot.plist") || !cfFits(i))
			continue;
		if (best < 0 || (!strcmp(gCf[i].kind, want) && strcmp(gCf[best].kind, want)))
			best = i;
	}
	if (best < 0 || sdCapable(curT()) != 1) {
		uiToggleSet(gSdTg, 0);
		say("This EFI folder has no setup that shows SD cards for this system.");
		return;
	}
	sdUse(best);
	refreshChoices();
	say("Show SD cards in the startup picker: on. It takes effect after Install.");
}
static void sdPicked(id self, SEL _c, id sender) {
	if (gBusy)
		return;
	if (uiToggleOn(gSdTg)) {
		gSdWant = 1;
		cfAsync();                                 /* the laptop's setups for the Startup build picked now; tick: -> cfDone */
		say("Looking for the SD card setup\xE2\x80\xA6");
	} else {
		gSdWant = 0;
		if (sdIsBoot()) {
			cfClear();
			refreshChoices();
		}
		say("Show SD cards in the startup picker: off. The disk gets the normal setup.");
	}
}
#include "inst_lp7l.inc"                         /* lp7l */
#include "inst_nvweb.inc"                        /* nvweb */
static void sdRefresh(void) {                      /* end of refreshChoices */
	int t = curT(), c = sdCapable(t);
	if (!gSdTg)
		return;
	if (c != 1 && sdIsBoot() && !gSdWant) {          /* a card, another laptop: the sd-boot setup goes */
		cfClear();
		refreshChoices();
		return;
	}
	uiToggleHide(gSdTg, c != 1);
	mBool(gSdNote, "setHidden:", c != 1 || !gAdv);   /* r1 (D-010) */
	mBool(gPartInfo, "setHidden:", c == 1);
	if (c == 1) {
		uiToggleSet(gSdTg, sdIsBoot() || gSdWant);
		uiToggleEnable(gSdTg, !gBusy);
	} else if (c == 2)
		setText(gPartInfo, "This laptop can\xE2\x80\x99t start up from the card itself. Install to its disk and turn on Show SD cards there.");
}

/* ---- xapps7h2 (contract extras-apps-2 1.1.0, owner 10-11 Dec 2026; was xapps7h, 1.0.0): Extra Apps & Tools\xE2\x80\xA6 ----
   Extras/install-extra-apps.command (found as install-acer-extras.command is: the Extras folder of the files in use,
   else the copy in /Library/Application Support/Acer5920G) puts apps, web browsers, utilities and developer tools, each
   in the newest build that runs there, on this system and on every other Mac OS X system on the mounted disks. The sheet
   asks it what there is (--list, as the user: @@GROUP, @@ITEM and @@TARGET lines; a background shell writes them to a
   file that the tick: timer picks up, as Other Setup\xE2\x80\xA6 does: no new timer). One on/off row per item (uiToggle: NSSwitch
   on 10.15+, a check box before), in two columns under each @@GROUP's title, ticked as the item's default field says
   (0: unticked, "Older macOS SDKs"); the version in the grey line under it, then the item's note. Developer Tools is a
   disclosure (closed at first; its title counts what is ticked in it). One row per system. The rows sit in a scroll
   view that shows its scroller only when the sheet would not fit the screen (1280 x 800 with the Dock: it fits closed).
   Install runs --install <ids> --targets <paths> as root through runRoot (the one password dialog), reading @@STEP /
   @@PCT / @@INSTALLED / @@SKIPPED / @@FAILED / @@DONE / @@FAIL from the run's output (outLine): each item's grey line
   then says what happened to it, skipped in grey with the script's reason, failed in red. Real Mac mode: the same sheet.
   Nothing keeps the computer awake; the bar animates only while the list or a run goes. */
#define XA_LIB "/Library/Application Support/Acer5920G/EFI-Installer/Extras/install-extra-apps.command"
#define XA_W 736                                   /* the sheet (ui7k: 720 + the scroller's 16, so both columns fit) */
#define XA_COL 332                                 /* one column of rows */
#define XA_RH 36                                   /* an item's row: its switch or check box, the grey line under it */
#define MAXXI 32
#define MAXXG 8
#define MAXXT 8
static struct { char id[24], name[80], ver[24], src[16], note[200], grp[16], res[300], wst[10], wfor[80], wwas[24]; int def, g, n[4], def0, hand, had; } gXi[MAXXI];   /* w..: wfh7, the item on this system */
static int gXaHold;                                /* wfh7: items that wait for an Apple update here */
static struct { char id[16], title[48]; int open; } gXg[MAXXG];
static struct { char path[300], ver[24], apps[320], st[80], fits[2400]; struct { char st, have[24], our[24]; } in[MAXXI]; } gXt[MAXXT];   /* ui7m-c2: fits */
static int gXaHad;                                 /* state14: left as they were, already installed */
static int gXaHaveFits;                            /* ui7m-c2: the script gave TARGET's fifth field */
static int gNXi, gNXg, gNXt, gNXtMore, gXaModal, gXaStep, gXaSteps, gXaN[4], gXaRan;   /* gXaN: installed, skipped, failed, ready (ready9) */
static char gXaRoot[120], gXaWhy[300], gXaSum[2400];
static id gXaSub, gXaScroll, gXaDoc, gXaHead[MAXXG], gXaDisc[MAXXG], gXaTi[MAXXI], gXaTiNote[MAXXI], gXaTHead, gXaTt[MAXXT],
	gXaMore, gXaStat, gXaBar, gXaB[4];
static NSPoint gXaTiAt[MAXXI], gXaTtAt[MAXXT];
static void xaFind(void) {
	snprintf(gXaScript, sizeof(gXaScript), "%s/Extras/install-extra-apps.command", gSrc);
	if (!gSrc[0] || access(gXaScript, 0) != 0)
		snprintf(gXaScript, sizeof(gXaScript), "%s", XA_LIB);
	if (access(gXaScript, 0) != 0)
		gXaScript[0] = 0;
	if (gXaBtn)
		mBool(gXaBtn, "setHidden:", !gXaScript[0]);   /* show only what exists */
	if (gXaItem)
		mBool(gXaItem, "setEnabled:", gXaScript[0] != 0);
}
static int xaSplit(char *s, char **f, int max) {     /* '|'-separated fields, in place */
	int n = 0;
	chomp(s);
	f[n++] = s;
	for (char *p = s; *p && n < max; p++)
		if (*p == '|') {
			*p = 0;
			f[n++] = p + 1;
		}
	return n;
}
static int xaIdOk(const char *s) {                    /* the ids go on the root command line: letters, digits, - and _ */
	if (!*s || strlen(s) >= sizeof(gXi[0].id))
		return 0;
	for (; *s; s++)
		if (!((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z') || (*s >= '0' && *s <= '9') || *s == '-' || *s == '_'))
			return 0;
	return 1;
}
static void xaCurly(char *s, size_t n) {              /* the catalog's straight apostrophes in words: ' -> \xE2\x80\x99 */
	char t[400];
	size_t k = 0;
	for (const char *p = s; *p && k + 4 < sizeof(t); p++)
		if (*p == '\'') {
			memcpy(t + k, "\xE2\x80\x99", 3);
			k += 3;
		} else
			t[k++] = *p;
	t[k] = 0;
	snprintf(s, n, "%s", t);
}
static void xaSys(const char *v, char *o, size_t n) {   /* "10.6.8" -> "Mac OS X 10.6.8", "10.9.5" -> "OS X 10.9.5" */
	int a = atoi(v), b = strchr(v, '.') ? atoi(strchr(v, '.') + 1) : 0;
	snprintf(o, n, "%s %s", a == 10 && b <= 7 ? "Mac OS X" : a == 10 && b <= 11 ? "OS X" : "macOS", v[0] ? v : "?");
}
static void xaVol(const char *p, char *o, size_t n) {   /* "Macintosh HD (this system)", "Lion" */
	const char *b = strrchr(p, '/');
	if (!strcmp(p, "/")) {
		if (gXaRoot[0])
			snprintf(o, n, "%s (this system)", gXaRoot);
		else
			snprintf(o, n, "this system");
	} else
		snprintf(o, n, "%s", b && b[1] ? b + 1 : p);
}
static int xaItem(const char *id) {
	for (int i = 0; i < gNXi; i++)
		if (!strcmp(gXi[i].id, id))
			return i;
	return -1;
}
static const char *xaName(const char *id) {
	int i = xaItem(id);
	return i >= 0 ? gXi[i].name : id;
}
static int xaGroup(const char *id, const char *title) {   /* the group of that id, made when it is new */
	static const char *const known[][2] = {{"apps", "Apps"}, {"browsers", "Web Browsers"}, {"utilities", "Utilities"},
		{"developer", "Developer Tools"}};
	for (int g = 0; g < gNXg; g++)
		if (!strcmp(gXg[g].id, id)) {
			if (title && title[0])
				snprintf(gXg[g].title, sizeof(gXg[0].title), "%s", title);
			return g;
		}
	if (gNXg >= MAXXG)
		return gNXg - 1;
	snprintf(gXg[gNXg].id, sizeof(gXg[0].id), "%s", id);
	snprintf(gXg[gNXg].title, sizeof(gXg[0].title), "%s", id);
	for (int k = 0; k < 4; k++)
		if (!strcmp(known[k][0], id))
			snprintf(gXg[gNXg].title, sizeof(gXg[0].title), "%s", known[k][1]);
	if (title && title[0])
		snprintf(gXg[gNXg].title, sizeof(gXg[0].title), "%s", title);
	gXg[gNXg].open = strcmp(id, "developer") != 0;    /* the long developer group starts closed */
	return gNXg++;
}
static int xaUsable(int t) { return !strcmp(gXt[t].st, "ok") && !strchr(gXt[t].path, ','); }   /* --targets is a comma list */
static void xaBar(double v, int busy) {
	mBool(gXaBar, "setHidden:", !busy && v <= 0);
	mBool(gXaBar, "setIndeterminate:", busy);
	if (busy)
		m1(gXaBar, "startAnimation:", (id)0);
	else {
		m1(gXaBar, "stopAnimation:", (id)0);
		mDouble(gXaBar, "setDoubleValue:", v);
	}
}
#include "../common/wfh7.h"
static void xaList(void) {                            /* --list in the background; xaDone reads it (tick:) */
	static int n;
	static char cmd[6000];
	char d[1200], q[2500], qf[300];
	if (gXaLoading)
		unlink(gXaFile);
	snprintf(gXaFile, sizeof(gXaFile), "%s/xa-%d", runDir(), ++n);
	snprintf(d, sizeof(d), "%s", gXaScript);
	char *sl = strrchr(d, '/');
	if (sl)
		*sl = 0;
	shq(d, q, sizeof(q));
	shq(gXaFile, qf, sizeof(qf));
	snprintf(cmd, sizeof(cmd), "( ( cd %s && /usr/bin/env EFI5920G_GUI=1 /bin/bash ./install-extra-apps.command --list 2>/dev/null; "
		"/usr/bin/env EFI5920G_GUI=1 /bin/bash ./wfh-check.sh > %s.wfh 2>/dev/null && { /bin/cat %s.wfh; /bin/cp -f %s.wfh \"$HOME/" WFH_TXT "\" 2>/dev/null; }; /bin/rm -f %s.wfh; "   /* wfh7: read-only; the pane shows the copy */
		"echo \"@@XROOT $(/usr/sbin/diskutil info / 2>/dev/null | /usr/bin/sed -n 's/^ *Volume Name: *//p' | /usr/bin/head -1)\" ) "
		"> %s.part; mv %s.part %s ) > /dev/null 2>&1 < /dev/null &", q, qf, qf, qf, qf, qf, qf, qf);
	gXaLoading = 1;
	gXaHold = 0;
	gNXi = gNXg = gNXt = gNXtMore = 0;
	bgSys(cmd);                                     /* ui7m-c5: the shell starts on a worker thread */
}
static void xaFill(void);
static void xaFlow(void);
static void xaEnable(void);
static void xaAuto(void);
static void xaNote(int i);
static void xaHeads(void);
static int xaFits(int i);
static int xaAllHere(void);
static int xaOlder(const char *a, const char *b) {   /* r1: 10.9.5 before 10.10.5: number by number */
	while (*a || *b) {
		int x = atoi(a), y = atoi(b);
		if (x != y)
			return x < y;
		while (*a && *a++ != '.')
			;
		while (*b && *b++ != '.')
			;
	}
	return 0;
}
static void xaDone(void) {
	FILE *f = fopen(gXaFile, "r");
	static char line[4000];                        /* ui7m-c2: TARGET lines carry the ids that fit */
	char *fl[8];
	int cur = -1;
	gXaLoading = 0;
	gNXi = gNXg = gNXt = gNXtMore = 0;
	gXaRoot[0] = gXaWhy[0] = 0;
	gXaHaveFits = 0;
	if (f) {
		while (fgets(line, sizeof(line), f)) {
			if (!strncmp(line, "@@GROUP ", 8)) {         /* 1.1.0: @@GROUP id|title before each group's items */
				int n = xaSplit(line + 8, fl, 2);
				if (xaIdOk(fl[0]))
					cur = xaGroup(fl[0], n > 1 ? fl[1] : 0);
			} else if (!strncmp(line, "@@ITEM ", 7)) {   /* id|name|version|source|note|group|default (1.0.0: the first five) */
				int n = xaSplit(line + 7, fl, 7);
				if (n < 3 || gNXi >= MAXXI || !xaIdOk(fl[0]))
					continue;
				memset(&gXi[gNXi], 0, sizeof(gXi[0]));
				snprintf(gXi[gNXi].id, sizeof(gXi[0].id), "%s", fl[0]);
				snprintf(gXi[gNXi].name, sizeof(gXi[0].name), "%s", fl[1][0] ? fl[1] : fl[0]);
				snprintf(gXi[gNXi].ver, sizeof(gXi[0].ver), "%s", fl[2]);
				snprintf(gXi[gNXi].src, sizeof(gXi[0].src), "%s", n > 3 ? fl[3] : "");
				snprintf(gXi[gNXi].note, sizeof(gXi[0].note), "%s", n > 4 ? fl[4] : "");
				xaCurly(gXi[gNXi].name, sizeof(gXi[0].name));
				xaCurly(gXi[gNXi].note, sizeof(gXi[0].note));
				gXi[gNXi].g = n > 5 && xaIdOk(fl[5]) ? xaGroup(fl[5], 0) : cur >= 0 ? cur : xaGroup("apps", 0);
				gXi[gNXi].def = !(n > 6 && fl[6][0] == '0');   /* 1.1.0: default 0 = not ticked */
				gXi[gNXi].def0 = gXi[gNXi].def;
				gNXi++;
			} else if (!strncmp(line, "@@TARGET ", 9)) {
				int n = xaSplit(line + 9, fl, 5);
				if (n < 2 || fl[0][0] != '/' || strlen(fl[0]) >= sizeof(gXt[0].path))
					continue;
				if (gNXt >= MAXXT) {
					gNXtMore++;
					continue;
				}
				snprintf(gXt[gNXt].path, sizeof(gXt[0].path), "%s", fl[0]);
				snprintf(gXt[gNXt].ver, sizeof(gXt[0].ver), "%s", fl[1]);
				snprintf(gXt[gNXt].apps, sizeof(gXt[0].apps), "%s", n > 2 ? fl[2] : "");
				snprintf(gXt[gNXt].st, sizeof(gXt[0].st), "%s", n > 3 ? fl[3] : "ok");
				snprintf(gXt[gNXt].fits, sizeof(gXt[0].fits), "%s", n > 4 ? fl[4] : "");   /* ui7m-c2 */
				chomp(gXt[gNXt].fits);
				memset(gXt[gNXt].in, 0, sizeof(gXt[0].in));
				gXaHaveFits |= n > 4;
				gNXt++;
			} else if (!strncmp(line, "@@STATE ", 8)) {   /* state14: id|volume|missing, current, older or queued (installs itself at that system's next start)|installed|ours */
				int n = xaSplit(line + 8, fl, 5), i = n > 2 ? xaItem(fl[0]) : -1;
				chomp(fl[n - 1]);
				for (int k = 0; i >= 0 && k < gNXt; k++)
					if (!strcmp(gXt[k].path, fl[1])) {
						gXt[k].in[i].st = !strcmp(fl[2], "missing") ? 'm' : !strcmp(fl[2], "current") ? 'c' : !strcmp(fl[2], "older") ? 'o' : !strcmp(fl[2], "queued") ? 'q' : 0;
						snprintf(gXt[k].in[i].have, sizeof(gXt[0].in[0].have), "%s", n > 3 ? fl[3] : "");
						snprintf(gXt[k].in[i].our, sizeof(gXt[0].in[0].our), "%s", n > 4 ? fl[4] : "");
					}
			} else if (!strncmp(line, "WFH:item=", 9)) {   /* wfh7: after the items */
				char *w[11];
				int i = wfhItem(line, w) ? xaItem(w[0]) : -1;
				if (i < 0)
					continue;
				snprintf(gXi[i].wst, sizeof(gXi[0].wst), "%s", w[2]);
				snprintf(gXi[i].wwas, sizeof(gXi[0].wwas), "%s", w[3]);
				snprintf(gXi[i].wfor, sizeof(gXi[0].wfor), "%s", !strcmp(w[5], "restart") ? "a restart" : w[6][0] ? w[6] : "an Apple update");
				if (!strcmp(w[2], "update") || !strcmp(w[2], "broken"))
					gXi[i].def = 1;            /* proactive: ticked */
				else if (!strcmp(w[2], "current"))
					gXi[i].def = 0;
				else if (!strcmp(w[2], "hold") && strcmp(w[5], "restart") && strcmp(w[5], "download"))
					gXaHold++;
			} else if (!strncmp(line, "@@XROOT ", 8)) {
				chomp(line);
				snprintf(gXaRoot, sizeof(gXaRoot), "%s", line + 8);
			} else if (!strncmp(line, "@@FAIL ", 7)) {
				chomp(line);
				snprintf(gXaWhy, sizeof(gXaWhy), "%s", line + 7);
			}
		}
		fclose(f);
	}
	unlink(gXaFile);
	for (int i = 1; i < gNXt; i++)                 /* r1: this system first, then the oldest first */
		for (int k = i; k > 0; k--) {
			int here = !strcmp(gXt[k].path, "/"), was = !strcmp(gXt[k - 1].path, "/");
			if (was || (!here && !xaOlder(gXt[k].ver, gXt[k - 1].ver)))
				break;
			__typeof__(gXt[0]) t = gXt[k];
			gXt[k] = gXt[k - 1];
			gXt[k - 1] = t;
		}
	if (gXaSheet) {
		for (int i = 0; i < gNXi; i++)
			uiToggleSet(gXaTi[i], gXi[i].def);         /* the contract's default, each time the list is made */
		xaFill();
		xaAuto();                                      /* state14: not ticked where it is already installed */
		xaFlow();
		xaEnable();
	}
}
/* a toggle row (the switch and its label, or the check box) moved from where it is (*at) to x, y */
static void xaPut(id t, NSPoint *at, CGFloat x, CGFloat y) {
	id l = uiToggleLabel(t);
	NSRect f;
	GET_RECT(&f, t, "frame");
	moveTo(t, f.origin.x + x - at->x, f.origin.y + y - at->y);
	if (l != t) {
		GET_RECT(&f, l, "frame");
		moveTo(l, f.origin.x + x - at->x, f.origin.y + y - at->y);
	}
	at->x = x;
	at->y = y;
	if (l == t) {                                  /* ui7k: a check box keeps to its column */
		GET_RECT(&f, t, "frame");
		if (f.size.width > XA_COL) {
			f.size.width = XA_COL;
			mRect(t, "setFrame:", f);
			mLong(m0(t, "cell"), "setLineBreakMode:", 4);   /* NSCell 10.4+: an ellipsis at the end */
		}
	}
}
static CGFloat xaTall(id lab, CGFloat w, CGFloat max) {   /* a wrapping label as tall as its text (sheetFlow's way) */
	NSSize ts = ((NSSize (*)(id, SEL, NSRect))objc_msgSend)(m0(lab, "cell"), S("cellSizeForBounds:"), R(0, 0, w, 2000));
	return ts.height > 12 && ts.height < max ? ts.height : ts.height >= max ? max : 15;
}
static id xaRed(void) { return ((id (*)(id, SEL, CGFloat, CGFloat, CGFloat, CGFloat))objc_msgSend)(C("NSColor"),
	S("colorWithCalibratedRed:green:blue:alpha:"), 0.85, 0.16, 0.14, 1.0); }   /* readable in light and dark */
/* state14: how an item stands on the ticked systems (none ticked: on all of them) that say so. h: the grey line's start,
   tip: a line for each system. The number of systems; miss, cur, old: how many of each */
static int xaState(int i, int *miss, int *cur, int *old, char *h, size_t hn, char *tip, size_t tn) {
	int any = 0, n = 0, q = 0, last = -1, c[3] = {0, 0, 0};
	char list[3][100] = {"", "", ""};
	for (int t = 0; t < gNXt && t < MAXXT; t++)
		any |= xaUsable(t) && uiToggleOn(gXaTt[t]);
	h[0] = tip[0] = 0;
	for (int t = 0; t < gNXt && t < MAXXT; t++) {
		const char *have = gXt[t].in[i].have, *our = gXt[t].in[i].our;
		char w[24], v[120], sys[60];
		int k = gXt[t].in[i].st == 'c' || gXt[t].in[i].st == 'q' ? 0 : gXt[t].in[i].st == 'o' ? 1 : gXt[t].in[i].st == 'm' ? 2 : -1;
		if (k < 0 || !xaUsable(t) || (any && !uiToggleOn(gXaTt[t])))
			continue;
		n++;
		c[k]++;
		last = t;
		snprintf(w, sizeof(w), "%s", gXt[t].ver);      /* "10.9.5" -> 10.9, "11.7.10" -> 11 */
		char *dot = strchr(w, '.');
		if (dot && atoi(w) == 10)
			dot = strchr(dot + 1, '.');
		if (dot)
			*dot = 0;
		size_t s = strlen(list[k]);
		snprintf(list[k] + s, sizeof(list[k]) - s, "%s%s", s ? ", " : "", w);
		xaVol(gXt[t].path, v, sizeof(v));
		xaSys(gXt[t].ver, sys, sizeof(sys));
		s = strlen(tip);
		if (gXt[t].in[i].st == 'q')
			snprintf(tip + s, tn - s, "\n%s on %s: installs itself the next time it starts up", sys, v), q++;
		else if (k == 0)
			snprintf(tip + s, tn - s, "\n%s on %s: installed%s%s", sys, v, have[0] ? ", " : "", have);
		else if (k == 1)
			snprintf(tip + s, tn - s, "\n%s on %s: %s%sour version is %s", sys, v, have[0] ? have : "older", ", ", our);
		else
			snprintf(tip + s, tn - s, "\n%s on %s: not installed", sys, v);
	}
	*cur = c[0], *old = c[1], *miss = c[2];
	if (!n || c[2] == n)
		return n;                                      /* nowhere yet: the line as it always was */
	if (n == 1 && q) {
		char v[120];
		xaVol(gXt[last].path, v, sizeof(v));
		snprintf(h, hn, "Installs itself the next time %s starts up", v);
	} else if (n == 1 && c[0])
		snprintf(h, hn, "Installed%s%s", gXt[last].in[i].have[0] ? " " : "", gXt[last].in[i].have);
	else if (n == 1)
		snprintf(h, hn, gXt[last].in[i].have[0] ? "Update: %s to %s" : "Update%s to %s", gXt[last].in[i].have, gXt[last].in[i].our);
	else if (c[0] == n)
		snprintf(h, hn, q ? "Installed, or ready for the next start, on all %d" : n == 2 ? "Installed on both systems" : "Installed on all %d systems", n);
	else if (n > 4) {
		snprintf(h, hn, "Installed on %d of %d systems", c[0] + c[1], n);
		if (c[1])
			snprintf(h + strlen(h), hn - strlen(h), ", %d older", c[1]);
	} else {
		static const char *const say3[2][3] = {{"Installed on ", "Older on ", "Missing on "}, {", installed on ", ", older on ", ", missing on "}};
		for (int k = 0; k < 3; k++)
			if (c[k])
				snprintf(h + strlen(h), hn - strlen(h), "%s%s", say3[h[0] != 0][k], list[k]);
	}
	return n;
}
static int xaAllHere(void) {                          /* nothing ticked, and at least one item is on every ticked system */
	char h[200], tip[1200];
	int m, c, o, here = 0;
	for (int i = 0; i < gNXi && i < MAXXI; i++) {
		if (uiToggleOn(gXaTi[i]) && xaFits(i))
			return 0;
		int n = xaState(i, &m, &c, &o, h, sizeof(h), tip, sizeof(tip));
		here |= n && c == n;
	}
	return here;
}
static void xaAuto(void) {                             /* state14: the ticks nobody set by hand, and every grey line */
	char h[200], tip[1200];
	int m, c, o;
	for (int i = 0; i < gNXi && i < MAXXI; i++) {
		int wfh = !strcmp(gXi[i].wst, "update") || !strcmp(gXi[i].wst, "broken");
		if (!gXi[i].hand)
			uiToggleSet(gXaTi[i], xaState(i, &m, &c, &o, h, sizeof(h), tip, sizeof(tip)) && !wfh ? gXi[i].def0 && m > 0 : gXi[i].def);
		xaNote(i);
	}
	xaHeads();
}
static void xaNote(int i) {                            /* an item's grey line: what it is, or (after a run) what happened */
	char t[1800], v[80];
	if (gXaRan && gXi[i].res[0]) {
		setText(gXaTiNote[i], gXi[i].res);
		m1(gXaTiNote[i], "setTextColor:", gXi[i].n[2] ? xaRed() : gXi[i].n[0] || gXi[i].n[3] ? grey(0.0) : grey(0.45));
		m1(gXaTiNote[i], "setToolTip:", ns(gXi[i].res));
		return;
	}
	const char *ver = gXi[i].ver;
	if (!strcmp(ver, "none") || !ver[0])
		snprintf(v, sizeof(v), "%s", gNXt > 1 ? "Not for this system" : "Nothing for this system");
	else if (!strcmp(ver, "current") || !strcmp(ver, "latest"))
		snprintf(v, sizeof(v), "The newest version");
	else
		snprintf(v, sizeof(v), "%s", ver);
	char h[200] = "";                              /* wfh7: how it stands on this system comes first */
	const char *ws = gXi[i].wst;
	if (!strcmp(ws, "update"))
		snprintf(h, sizeof(h), "Update available");
	else if (!strcmp(ws, "broken"))
		snprintf(h, sizeof(h), "Needs putting back");
	else if (!strcmp(ws, "current"))
		snprintf(h, sizeof(h), "Installed, up to date");
	else if (!strcmp(ws, "hold"))
		snprintf(h, sizeof(h), "Waits for %s", gXi[i].wfor);
	char sh[200], tip[1200];                       /* state14: then how it stands on the ticked systems */
	int sm, sc, so, sn = xaState(i, &sm, &sc, &so, sh, sizeof(sh), tip, sizeof(tip));
	if (sh[0] && (!h[0] || (sn > 1 && !strcmp(ws, "current")))) {
		snprintf(h, sizeof(h), "%s", sh);
		v[0] = 0;                                  /* the versions are in the hover text */
	}
	snprintf(t, sizeof(t), "%s%s%s%s%s", h, h[0] && v[0] ? " \xC2\xB7 " : "", v, gXi[i].note[0] ? " \xC2\xB7 " : "", gXi[i].note);
	setText(gXaTiNote[i], t);
	m1(gXaTiNote[i], "setTextColor:", !strcmp(ws, "update") || !strcmp(ws, "broken") ? grey(0.0) : grey(0.45));
	snprintf(t, sizeof(t), "%s: %s%s%s.%s%s", gXi[i].name, !strcmp(ver, "none") || !ver[0] ? "no version of it runs on this system" :
		!strcmp(ver, "current") || !strcmp(ver, "latest") ? "the newest version" : "version ", !strcmp(ver, "none") || !ver[0] ||
		!strcmp(ver, "current") || !strcmp(ver, "latest") ? "" : ver, !strcmp(gXi[i].src, "bundled") ? ", comes with this folder" :
		", downloads from its developer and is checked first", !strcmp(ver, "none") && gNXt > 1 ?
		" Another system below can still get it." : "", gXi[i].note[0] ? "\n" : "");
	{
		size_t k = strlen(t);
		k += (size_t)snprintf(t + k, sizeof(t) - k, "%s", gXi[i].note);
		if (sn && k < sizeof(t))
			snprintf(t + k, sizeof(t) - k, "%s", tip);
		else if (h[0] && k < sizeof(t))
			snprintf(t + k, sizeof(t) - k, "\nThis system: %s%s%s.%s", h, !strcmp(ws, "update") && gXi[i].wwas[0] ? ", now " : "", !strcmp(ws, "update") ? gXi[i].wwas : "",
				!strcmp(ws, "hold") ? " Tick it and it is added after that." : "");
	}
	m1(gXaTiNote[i], "setToolTip:", ns(t));
	uiToggleTip(gXaTi[i], t);
}
/* ui7m-c2: an item is listed when it has a build for a ticked system (none ticked: for any system on the list); with an
   older script (no fits field), when it has one for the running system or another system is ticked */
static int xaFitsOn(int i, int ticked) {
	char k[40];
	snprintf(k, sizeof(k), ",%s,", gXi[i].id);
	for (int t = 0; t < gNXt && t < MAXXT; t++) {
		if (!xaUsable(t) || (ticked && !uiToggleOn(gXaTt[t])))
			continue;
		if (gXaHaveFits) {
			static char f[sizeof(gXt[0].fits) + 4];
			snprintf(f, sizeof(f), ",%s,", gXt[t].fits);
			if (strstr(f, k))
				return 1;
		} else if (strcmp(gXt[t].path, "/") || (gXi[i].ver[0] && strcmp(gXi[i].ver, "none")))
			return 1;
	}
	return 0;
}
static int xaFits(int i) {
	if (i < 0 || i >= gNXi)
		return 0;
	if (uiAvailShowAll() || !gXaTt[0])
		return 1;
	int any = 0;
	for (int t = 0; t < gNXt && t < MAXXT; t++)
		any |= xaUsable(t) && uiToggleOn(gXaTt[t]);
	if (!gNXt)
		return !gXaHaveFits && gXi[i].ver[0] && strcmp(gXi[i].ver, "none");
	return xaFitsOn(i, any);
}
static void xaHeads(void) {                           /* each group's title; a closed one counts what is ticked in it */
	for (int g = 0; g < MAXXG; g++) {
		int on = 0, all = 0;
		char t[120];
		for (int i = 0; i < gNXi; i++)
			if (gXi[i].g == g && xaFits(i)) {
				all++;
				on += uiToggleOn(gXaTi[i]);
			}
		if (g >= gNXg || !all)
			continue;
		if (gXg[g].open)
			snprintf(t, sizeof(t), "%s", gXg[g].title);
		else
			snprintf(t, sizeof(t), "%s (%d of %d ticked)", gXg[g].title, on, all);
		setText(gXaHead[g], t);
	}
}
static void xaFill(void) {                            /* the rows from the list */
	char t[400], v[120], s[200];
	int shown = !gXaLoading && gNXi > 0;
	for (int i = 0; i < MAXXI; i++) {
		int on = shown && i < gNXi;
		uiToggleHide(gXaTi[i], !on);
		mBool(gXaTiNote[i], "setHidden:", !on);
		if (!on)
			continue;
		uiToggleSetTitle(gXaTi[i], gXi[i].name);
		uiToggleEnable(gXaTi[i], 1);
		xaNote(i);
	}
	for (int g = 0; g < MAXXG; g++) {
		int on = shown && g < gNXg && !strcmp(gXg[g].id, "developer");
		mBool(gXaDisc[g], "setHidden:", !on);
		if (on)
			mLong(gXaDisc[g], "setState:", gXg[g].open);
	}
	xaHeads();
	for (int i = 0; i < MAXXT; i++) {
		int on = shown && i < gNXt;
		uiToggleHide(gXaTt[i], !on);
		if (!on)
			continue;
		xaSys(gXt[i].ver, s, sizeof(s));
		xaVol(gXt[i].path, v, sizeof(v));
		snprintf(t, sizeof(t), "%s on %s", s, v);
		if (!strcmp(gXt[i].path, "/") && !gXaRoot[0])
			snprintf(t, sizeof(t), "%s (this system)", s);
		int ok = xaUsable(i);
		if (!ok) {
			size_t k = strlen(t);
			snprintf(t + k, sizeof(t) - k, ": %s", strcmp(gXt[i].st, "ok") ? gXt[i].st : "its name has a comma");
		}
		uiToggleSetTitle(gXaTt[i], t);
		uiToggleSet(gXaTt[i], ok);
		uiToggleEnable(gXaTt[i], ok);
		if (ok)
			snprintf(t, sizeof(t), "The apps go into %s.", gXt[i].apps[0] ? gXt[i].apps : "its Applications folder");
		else
			snprintf(t, sizeof(t), "Not available: %s.", strcmp(gXt[i].st, "ok") ? gXt[i].st : "its name has a comma");
		uiToggleTip(gXaTt[i], t);
	}
	if (gNXtMore) {
		snprintf(t, sizeof(t), "%d more system%s found, not listed: one run sets up at most %d. Unmount the ones that are done "
			"and open this again.", gNXtMore, gNXtMore == 1 ? "" : "s", MAXXT);
		setText(gXaMore, t);
	}
	if (gXaLoading)
		setText(gXaStat, "Looking for the apps and tools and for the systems on the disks\xE2\x80\xA6");
	else if (!gNXi && gXaWhy[0]) {
		snprintf(t, sizeof(t), "The list could not be made: %s", gXaWhy);
		setText(gXaStat, t);
	} else if (!gNXi)
		setText(gXaStat, "The list is empty. Download a fresh copy of the EFI folder and open this again.");
	else if (gXaHold)                              /* wfh7 */
		setText(gXaStat, "Some items wait for an Apple update. Software Update\xE2\x80\xA6 installs it; ticked items are added after it.");
	else
		setText(gXaStat, "Install asks for your password once, then installs the ticked items on the ticked systems.");
	m1(gXaStat, "setToolTip:", (id)0);
	xaBar(0, gXaLoading);
}
static void xaFlow(void) {                            /* every row where it goes; the sheet as tall as its rows, up to the screen */
	const CGFloat w = XA_W;
	CGFloat y = 36, h, dy = 0, top, bot, room, sh, hmax;
	int shown = !gXaLoading && gNXi > 0;
	if (!gXaSheet)
		return;
	h = xaTall(gXaSub, w - 40, 60);
	((void (*)(id, SEL, NSRect))objc_msgSend)(gXaSub, S("setFrame:"), R(20, y, w - 40, h));
	y += h + 10;
	for (int g = 0; g < MAXXG; g++) {                  /* the groups, in the scroll view's document view */
		int k = 0;
		for (int i = 0; i < gNXi && i < MAXXI; i++)
			k += gXi[i].g == g && xaFits(i);
		int on = shown && g < gNXg && k;
		mBool(gXaHead[g], "setHidden:", !on);
		if (!on)
			continue;
		int disc = !((BOOL (*)(id, SEL))objc_msgSend)(gXaDisc[g], S("isHidden"));
		moveTo(gXaDisc[g], 0, dy);
		moveTo(gXaHead[g], disc ? 22 : 0, dy + 2);
		dy += 24;
		k = 0;
		for (int i = 0; i < gNXi && i < MAXXI; i++) {
			if (gXi[i].g != g)
				continue;
			if (!xaFits(i)) {                      /* ui7m-c2: nothing of it runs on the ticked systems */
				uiToggleHide(gXaTi[i], 1);
				mBool(gXaTiNote[i], "setHidden:", 1);
				continue;
			}
			int open = gXg[g].open;
			uiToggleHide(gXaTi[i], !open);
			mBool(gXaTiNote[i], "setHidden:", !open);
			if (!open)
				continue;
			CGFloat x = k % 2 ? XA_COL + 16 : 0, ry = dy + XA_RH * (k / 2), nx = uiToggleIsSwitch(gXaTi[i]) ? 0 : 18;
			xaPut(gXaTi[i], &gXaTiAt[i], x, ry);
			((void (*)(id, SEL, NSRect))objc_msgSend)(gXaTiNote[i], S("setFrame:"), R(x + nx, ry + 19, XA_COL - nx, 15));
			k++;
		}
		dy += XA_RH * ((k + 1) / 2) + 6;
	}
	if (!shown)
		dy = 0;
	/* what goes below the groups, to know how much room they have */
	bot = 8;
	if (shown)
		bot += 24 + 24 * ((gNXt + 1) / 2) + 4;
	if (shown && gNXtMore)
		bot += 34;
	bot += 8 + xaTall(gXaStat, w - 40, 46) + 4 + 26 + 8 + 46;
	{
		NSRect vf = visible(), pc = {{0, 0}, {0, 0}};
		hmax = vf.size.height > 300 ? vf.size.height - 40 : 640;
		id pv = gWin ? m0(gWin, "contentView") : 0;   /* ui7m-b: the sheet hangs inside the window: no taller than its content */
		if (pv)
			GET_RECT(&pc, pv, "frame");
		if (pc.size.height > 300 && pc.size.height - 8 < hmax)
			hmax = pc.size.height - 8;
		top = y;
		room = hmax - top - bot;
		if (room < 60)
			room = 60;
	}
	sh = shown ? room : 0;                             /* sheet13: always the same height, whatever the list holds */
	((void (*)(id, SEL, NSRect))objc_msgSend)(gXaDoc, S("setFrame:"), R(0, 0, w - 40 - (dy > room ? 16 : 0), dy > 0 ? dy : 1));
	((void (*)(id, SEL, NSRect))objc_msgSend)(gXaScroll, S("setFrame:"), R(20, y, w - 40, sh > 0 ? sh : 1));
	mBool(gXaScroll, "setHasVerticalScroller:", dy > room);
	if (dy > room && ((BOOL (*)(id, SEL, SEL))objc_msgSend)(gXaScroll, S("respondsToSelector:"), S("flashScrollers")))   /* sel-os: 10.7 */
		m0(gXaScroll, "flashScrollers");               /* sel-ok: guarded above; sheet13 (owner 24 Dec): the system's own scroll bar style, never set here */
	mBool(gXaScroll, "setHidden:", !shown);
	y += sh + (shown ? 8 : 0);
	mBool(gXaTHead, "setHidden:", !shown);
	if (shown) {                                       /* the systems, down the first column, then the second */
		int rows = (gNXt + 1) / 2;
		moveTo(gXaTHead, 20, y);
		y += 24;
		for (int i = 0; i < gNXt && i < MAXXT; i++)
			xaPut(gXaTt[i], &gXaTtAt[i], i >= rows ? 20 + XA_COL + 16 : 20, y + 24 * (i % rows));
		y += 24 * rows + 4;
	}
	mBool(gXaMore, "setHidden:", !shown || !gNXtMore);
	if (shown && gNXtMore) {
		h = xaTall(gXaMore, w - 40, 30);
		((void (*)(id, SEL, NSRect))objc_msgSend)(gXaMore, S("setFrame:"), R(20, y, w - 40, h));
		y += h + 4;
	}
	y += 8;
	h = xaTall(gXaStat, w - 40, 46);
	((void (*)(id, SEL, NSRect))objc_msgSend)(gXaStat, S("setFrame:"), R(20, y, w - 40, h));
	y += h + 4;
	{
		BOOL hid = ((BOOL (*)(id, SEL))objc_msgSend)(gXaBar, S("isHidden"));
		moveTo(gXaBar, 20, y);
		if (!hid)
			y += 26;
	}
	y += 8;
	if (y + 46 < hmax)                                 /* sheet13: the buttons stay at the lower edge */
		y = hmax - 46;
	for (int i = 0; i < 4; i++) {
		NSRect f;
		GET_RECT(&f, gXaB[i], "frame");
		moveTo(gXaB[i], f.origin.x, y);
	}
	sheetTall(gXaSheet, w, y + 46);
}
static void xaEnable(void) {
	int run = gState == ST_XAPPS, ni = 0, nt = 0;
	for (int i = 0; i < gNXi && i < MAXXI; i++) {
		uiToggleEnable(gXaTi[i], !run);
		ni += uiToggleOn(gXaTi[i]) && xaFits(i);
	}
	for (int i = 0; i < gNXt && i < MAXXT; i++) {
		uiToggleEnable(gXaTt[i], !run && xaUsable(i));
		nt += xaUsable(i) && uiToggleOn(gXaTt[i]);
	}
	for (int g = 0; g < MAXXG; g++)
		mBool(gXaDisc[g], "setEnabled:", 1);
	if (!run && !gXaLoading && gNXi && !gXaHold && !gXaRan)   /* state14: why Install is grey */
		setText(gXaStat, xaAllHere() ? "Nothing is ticked. What is already installed starts unticked: tick it to install it again." :
			"Install asks for your password once, then installs the ticked items on the ticked systems.");
	mBool(gXaB[1], "setEnabled:", !run);
	mBool(gXaB[3], "setHidden:", !gXaHold || gXaLoading);   /* wfh7 */
	mBool(gXaB[3], "setEnabled:", !run && !gBusy);
	mBool(gXaB[2], "setEnabled:", !run && !gBusy && !gXaLoading && ni && nt);
}
static void xaBuild(void) {
	const CGFloat w = XA_W, h = 300;
	gXaSheet = ((id (*)(id, SEL, NSRect, unsigned long, unsigned long, BOOL))objc_msgSend)(m0(C("NSPanel"), "alloc"),
		S("initWithContentRect:styleMask:backing:defer:"), R(0, 0, w, h), 1, 2, 0);
	mBool(gXaSheet, "setReleasedWhenClosed:", 0);
	id cv = mRect(m0(C("AcerInstFlip"), "alloc"), "initWithFrame:", R(0, 0, w, h));
	m1(gXaSheet, "setContentView:", cv);
	m0(cv, "release");
	id was = gView;
	gView = cv;
	label(R(20, 14, w - 40, 20), "Extra Apps & Tools", 14.0, 1, 0);
	gXaSub = label(R(20, 36, w - 40, 44), "Apps, browsers and tools, each in the newest version a system can run. Tick what to install and where.", 11.0, 0, grey(0.40));
	gXaScroll = mRect(m0(C("NSScrollView"), "alloc"), "initWithFrame:", R(20, 90, w - 40, 100));   /* a scroller only when needed */
	mBool(gXaScroll, "setDrawsBackground:", 0);
	mLong(gXaScroll, "setBorderType:", 0);
	mBool(gXaScroll, "setHasVerticalScroller:", 0);
	mBool(gXaScroll, "setHasHorizontalScroller:", 0);
	gXaDoc = mRect(m0(C("AcerInstFlip"), "alloc"), "initWithFrame:", R(0, 0, w - 40, 100));
	m1(gXaScroll, "setDocumentView:", gXaDoc);
	m0(gXaDoc, "release");
	m1(cv, "addSubview:", gXaScroll);
	m0(gXaScroll, "release");
	gView = gXaDoc;
	for (int g = 0; g < MAXXG; g++) {
		gXaDisc[g] = button(R(0, 0, 20, 20), "", "xaDisclose:", 6);   /* NSOnOffButton, the disclosure triangle */
		mLong(gXaDisc[g], "setBezelStyle:", 13);
		mLong(gXaDisc[g], "setTag:", g);
		mBool(gXaDisc[g], "setHidden:", 1);
		m1(gXaDisc[g], "setToolTip:", ns("Show or hide this group\xE2\x80\x99s items. A hidden item that is ticked is still installed."));
		gXaHead[g] = label(R(0, 0, w - 40 - 16 - 24, 17), "", 12.0, 1, grey(0.20));   /* ui7k: inside the list beside a scroller */
		mBool(gXaHead[g], "setHidden:", 1);
	}
	for (int i = 0; i < MAXXI; i++) {
		gXaTi[i] = uiToggle(gXaDoc, R(0, 0, XA_COL, 20), "", gTarget, S("xaPicked:"), 1);
		gXaTiAt[i].x = gXaTiAt[i].y = 0;
		gXaTiNote[i] = label(R(18, 19, XA_COL - 18, 15), "", 11.0, 0, grey(0.45));
		id nc = m0(gXaTiNote[i], "cell");
		mBool(nc, "setWraps:", 0);
		mLong(nc, "setLineBreakMode:", 4);             /* one line, an ellipsis at the end; the whole text in its tooltip */
	}
	gView = cv;
	gXaTHead = label(R(20, 200, w - 40, 17), "Install on", 12.0, 1, grey(0.20));
	for (int i = 0; i < MAXXT; i++) {
		gXaTt[i] = uiToggle(cv, R(0, 0, XA_COL, 22), "", gTarget, S("xaPicked:"), 1);
		gXaTtAt[i].x = gXaTtAt[i].y = 0;
	}
	gXaMore = label(R(20, 240, w - 40, 15), "", 11.0, 0, grey(0.40));
	gXaStat = label(R(20, 250, w - 40, 17), "", 12.0, 0, grey(0.15));
	gXaBar = mRect(m0(C("NSProgressIndicator"), "alloc"), "initWithFrame:", R(20, 270, w - 40, 20));
	mLong(gXaBar, "setStyle:", 0);
	mBool(gXaBar, "setIndeterminate:", 0);
	mDouble(gXaBar, "setMinValue:", 0.0);
	mDouble(gXaBar, "setMaxValue:", 100.0);
	mBool(gXaBar, "setHidden:", 1);
	m1(cv, "addSubview:", gXaBar);
	m0(gXaBar, "release");
	gXaB[0] = button(R(16, h - 46, 110, 32), "Show Log", "xaButton:", -1);
	mLong(gXaB[0], "setTag:", 3);
	m1(gXaB[0], "setToolTip:", ns("Every line of the run in the log window (Window > Show Log, Command-L)."));
	gXaB[3] = button(R(126, h - 46, 160, 32), "Software Update\xE2\x80\xA6", "xaButton:", -1);   /* wfh7: only while something waits for Apple */
	mLong(gXaB[3], "setTag:", 4);
	mBool(gXaB[3], "setHidden:", 1);
	m1(gXaB[3], "setToolTip:", ns("Closes this sheet and opens Legacy Software Update, which installs the Apple update first."));
	gXaB[1] = button(R(w - 16 - 110 - 96, h - 46, 96, 32), "Close", "xaButton:", -1);
	mLong(gXaB[1], "setTag:", 2);
	m1(gXaB[1], "setToolTip:", ns("Closes this sheet. It stays open while an install is running."));
	m1(gXaB[1], "setKeyEquivalent:", ns("\x1b"));
	gXaB[2] = button(R(w - 16 - 110, h - 46, 110, 32), "Install", "xaButton:", -1);
	mLong(gXaB[2], "setTag:", 1);
	m1(gXaB[2], "setKeyEquivalent:", ns("\r"));
	m1(gXaB[2], "setToolTip:", ns("Asks for your password once. What a system already has in this version is left as it is."));
	gView = was;
}
static void xaEnd(void) {
	id app = m0(C("NSApplication"), "sharedApplication");
	xaBar(0, 0);                                       /* no animation while the sheet is away */
	if (gXaModal)
		m0(app, "stopModal");
	else
		m1(app, "endSheet:", gXaSheet);
	m1(gXaSheet, "orderOut:", (id)0);
}
static void xappsPressed(id self, SEL _c, id sender) {
	if (!gXaScript[0]) {
		say("Extra Apps & Tools is missing from this copy. Open Install Acer EFI from the EFI folder or disk image.");
		return;
	}
	if (gBusy || gState != ST_IDLE || cfVisible(gXaSheet) || cfVisible(gClSheet) || cfVisible(gSheet) || cfVisible(gCfSheet) ||
	    m0(m0(C("NSApplication"), "sharedApplication"), "modalWindow")) {
		NSBeep();
		return;
	}
	if (!gXaSheet)
		xaBuild();
	gXaSum[0] = 0;
	gXaRan = 0;
	xaList();
	xaFill();
	xaFlow();
	xaEnable();
	id app = m0(C("NSApplication"), "sharedApplication");
	SEL bs = S("beginSheet:modalForWindow:modalDelegate:didEndSelector:contextInfo:");
	uiCtlCompact(gXaSheet);                        /* r1: before the fit, as main() does */
	uiThClipTree(m0(gXaSheet, "contentView"));
	uiFitTree(m0(gXaSheet, "contentView"));
	gXaModal = !((BOOL (*)(id, SEL, SEL))objc_msgSend)(app, S("respondsToSelector:"), bs);
	if (gXaModal) {                                    /* as the Extras sheet: the same panel, application-modal */
		m0(gXaSheet, "center");
		m1(app, "runModalForWindow:", gXaSheet);
	} else
		sheetBegin(app, bs, gXaSheet);
}
static void xaPicked(id self, SEL _c, id sender) {
	int hand = 0;                                  /* state14: an item ticked by hand stays so; a system: look again */
	for (int i = 0; i < gNXi && i < MAXXI; i++)
		if (sender && sender == gXaTi[i])
			hand = gXi[i].hand = 1;
	if (!hand && !gXaLoading) {
		gXaRan = 0;
		xaAuto();
	}
	xaHeads();
	if (!gXaLoading && gNXi > 0)                   /* ui7m-c2: a system ticked or not: the items that fit it */
		xaFlow();
	xaEnable();
}
static void xaDisclose(id self, SEL _c, id sender) {   /* a group's disclosure triangle: show or hide its rows */
	long g = mGetLong(sender, "tag");
	if (g < 0 || g >= gNXg)
		return;
	gXg[g].open = mGetLong(sender, "state") != 0;
	xaHeads();
	xaFlow();
}
static void xaCheck(void) {                           /* wfh7: after an installation the saved answer is out of date */
	char d[1200], q[2500], cmd[2800];
	snprintf(d, sizeof(d), "%s", gXaScript);
	char *sl = strrchr(d, '/');
	if (sl)
		*sl = 0;
	shq(d, q, sizeof(q));
	snprintf(cmd, sizeof(cmd), "( cd %s && f=\"$HOME/" WFH_TXT "\" && /usr/bin/env EFI5920G_GUI=1 /bin/bash ./wfh-check.sh > \"$f.part\" "
		"&& /bin/mv -f \"$f.part\" \"$f\" ) > /dev/null 2>&1 < /dev/null &", q);
	bgSys(cmd);
}
static void xaFinished(int rc, const char *why) {     /* the run ended (finished), or never started (why) */
	char m[700];
	int n = gXaN[0] + gXaN[1] + gXaN[2] + gXaN[3] + gXaHad, ok;
	if (!why)
		xaCheck();
	gState = ST_IDLE;
	if (why)
		snprintf(m, sizeof(m), "%s", why);
	else if (gXaWhy[0])
		snprintf(m, sizeof(m), "Stopped: %s", gXaWhy);
	else if (rc != 0 && !n)
		snprintf(m, sizeof(m), "The extra apps did not install: Show Log (Command-L) says why.");
	else {
		snprintf(m, sizeof(m), "%s: %d installed", gXaN[2] ? "Finished, with problems" : "Done", gXaN[0]);
		size_t k = strlen(m);
		if (gXaN[3])
			k += (size_t)snprintf(m + k, sizeof(m) - k, ", %d ready to install when that system starts", gXaN[3]);
		if (gXaN[1])
			k += (size_t)snprintf(m + k, sizeof(m) - k, ", %d skipped", gXaN[1]);
		if (gXaHad)                                    /* state14 */
			k += (size_t)snprintf(m + k, sizeof(m) - k, ", %d already there", gXaHad);
		if (gXaN[2] && k < sizeof(m))
			k += (size_t)snprintf(m + k, sizeof(m) - k, ", %d failed", gXaN[2]);
		if (k < sizeof(m))
			snprintf(m + k, sizeof(m) - k, ". Each item\xE2\x80\x99s line says what happened; Show Log (Command-L) has every step.");
	}
	ok = !why && !gXaWhy[0] && rc == 0 && !gXaN[2];
	bar(0, 0);                                     /* r1 (installer#5): the status line says how it ended */
	say(m);
	if (!why)
		notice(ok, ok ? "Extra apps installed" : "Some extra apps did not install", m);
	finishIdle();
	if (gXaSheet) {
		setText(gXaStat, m);
		m1(gXaStat, "setToolTip:", gXaSum[0] ? ns(gXaSum) : (id)0);
		for (int i = 0; i < gNXi && i < MAXXI; i++)    /* state14: done items lose their tick */
			if (gXi[i].n[0] + gXi[i].n[3] && !gXi[i].n[2])
				gXi[i].hand = 0;
		xaAuto();
		xaBar(0, 0);
		xaFlow();
		xaEnable();
	}
}
static void xaInstall(void) {
	char ag[MAXXI * 26 + 8] = "", qa[MAXXI * 30 + 40] = "", sh[200], tip[1200];   /* state14: installed again on purpose */
	int sm, sc, so;
	static char cmd[16000], tg[MAXXT * 320 + 16], qt[MAXXT * 700 + 16], qch[6000];
	char ids[MAXXI * 26 + 8] = "", d[1200], q1[300], q2[300], qd[2500], qi[MAXXI * 30 + 16], ch[1800];
	const char *home = getenv("HOME");
	for (int i = 0; i < gNXi && i < MAXXI; i++)
		if (uiToggleOn(gXaTi[i]) && xaFits(i)) {    /* ui7m-c2: never an item that is not listed */
			size_t k = strlen(ids);
			snprintf(ids + k, sizeof(ids) - k, "%s%s", k ? "," : "", gXi[i].id);
			int sn = xaState(i, &sm, &sc, &so, sh, sizeof(sh), tip, sizeof(tip));
			k = strlen(ag);
			if (sn && sc == sn)
				snprintf(ag + k, sizeof(ag) - k, "%s%s", k ? "," : "", gXi[i].id);
		}
	tg[0] = 0;
	for (int i = 0; i < gNXt && i < MAXXT; i++)
		if (xaUsable(i) && uiToggleOn(gXaTt[i])) {
			size_t k = strlen(tg);
			snprintf(tg + k, sizeof(tg) - k, "%s%s", k ? "," : "", gXt[i].path);
		}
	if (!ids[0] || !tg[0])
		return;
	if (rs9Stop())                                 /* restart9 */
		return;
	begin("Installing the extra apps and tools (enter your password when asked)\xE2\x80\xA6");
	gMacSaid = 0;
	gXaN[0] = gXaN[1] = gXaN[2] = gXaN[3] = gXaHad = 0;
	gXaStep = 0;
	gXaSteps = 1;
	gXaSum[0] = gXaWhy[0] = 0;
	gXaRan = 1;
	for (int i = 0; i < gNXi && i < MAXXI; i++) {
		gXi[i].res[0] = 0;
		gXi[i].n[0] = gXi[i].n[1] = gXi[i].n[2] = gXi[i].n[3] = gXi[i].had = 0;
	}
	setText(gXaStat, "Enter your password when asked\xE2\x80\xA6");
	xaBar(0, 1);
	gSeq++;
	snprintf(gProg, sizeof(gProg), "%s/%d.progress", runDir(), gSeq);
	snprintf(gOut, sizeof(gOut), "%s/%d.out", runDir(), gSeq);
	gProgOff = gOutOff = 0;
	gExit = -999;
	gRun[0] = 0;
	snprintf(d, sizeof(d), "%s", gXaScript);
	char *sl = strrchr(d, '/');
	if (sl)
		*sl = 0;
	shq(gProg, q1, sizeof(q1));
	shq(gOut, q2, sizeof(q2));
	shq(d, qd, sizeof(qd));
	shq(ids, qi, sizeof(qi));
	shq(tg, qt, sizeof(qt));
	if (ag[0]) {
		snprintf(qa, sizeof(qa), " --again ");
		shq(ag, qa + 9, sizeof(qa) - 9);
	}
	snprintf(ch, sizeof(ch), "Install Acer EFI %s - Extra Apps & Tools | items: %s | systems: %s | from %s", appVer(), ids, tg, gXaScript);
	shq(ch, qch, sizeof(qch));
	int cn = snprintf(cmd, sizeof(cmd), "rm -f %s %s; ( echo %s; echo; cd %s && "
		SAFE_SCRIPT("./install-extra-apps.command", "install-extra-apps.command") "%s EFI5920G_GUI=1 /bin/bash "
		"./install-extra-apps.command --install %s --targets %s%s; x=$?; %secho \"EXIT $x\" >> %s ) > %s 2>&1 < /dev/null &",
		q1, q2, qch, qd, rootEnv(home ? home : "/tmp"), qi, qt, qa, keepLog("extra-apps", q2), q1, q2);
	gState = ST_XAPPS;
	for (int i = 0; i < gNXi && i < MAXXI; i++)
		xaNote(i);
	xaFlow();
	xaEnable();
	if (cn < 0 || (size_t)cn >= sizeof(cmd) || runRoot(cmd) != 0)   /* never a command cut short (as root) */
		xaFinished(-1, "Could not start the installer as administrator.");
}
#include "inst_rescue7m.inc"                      /* ui7m-c4 */
static void xaUpdater(void) {                         /* wfh7: Legacy Software Update, beside the script or installed */
	char a[1300], q[2700], cmd[2800];
	snprintf(a, sizeof(a) - 40, "%s", gXaScript);
	char *sl = strrchr(a, '/');
	snprintf(sl ? sl + 1 : a, 40, "Legacy Software Update.app");
	if (access(a, 0) != 0)
		snprintf(a, sizeof(a), "/Library/Application Support/Acer5920G/EFI-Installer/Legacy Software Update.app");
	if (access(a, 0) != 0) {
		say("Legacy Software Update isn\xE2\x80\x99t here: open it from the EFI folder or disk image.");
		return;
	}
	shq(a, q, sizeof(q));
	snprintf(cmd, sizeof(cmd), "/usr/bin/open %s > /dev/null 2>&1 &", q);
	bgSys(cmd);
}
static void xaButton(id self, SEL _c, id sender) {
	long t = mGetLong(sender, "tag");
	if (t == 3) {
		logShow(1);
		return;
	}
	if (t == 1) {
		if (gState == ST_IDLE && !gBusy)
			xaInstall();
		return;
	}
	if (gState == ST_XAPPS)                            /* the sheet is the run's window until it ends */
		return;
	xaEnd();
	if (t == 4)
		xaUpdater();
}
/* the run's @@ lines (outLine, while gState is ST_XAPPS): 1 = taken (not shown as they are) */
static int xaLine(const char *c) {
	char l[800], *f[4], m[700], v[120];
	if (strncmp(c, "@@", 2))
		return 0;
	snprintf(l, sizeof(l), "%s", c + 2);
	chomp(l);
	if (!strncmp(l, "STEP ", 5)) {
		int a = 0, b = 0;
		const char *nm = strchr(l + 5, ' ');
		sscanf(l + 5, "%d/%d", &a, &b);
		gXaStep = a > 0 ? a : 1;
		gXaSteps = b >= gXaStep ? b : gXaStep;
		snprintf(m, sizeof(m), "Installing %s (%d of %d)\xE2\x80\xA6", nm ? nm + 1 : "", gXaStep, gXaSteps);
		setText(gXaStat, m);
		xaBar(100.0 * (gXaStep - 1) / gXaSteps, 0);
		bar(100.0 * (gXaStep - 1) / gXaSteps, 0);
	} else if (!strncmp(l, "PCT ", 4)) {
		char id[40] = "";
		int p = 0;
		sscanf(l + 4, "%39s %d", id, &p);
		if (p < 0) p = 0;
		if (p > 100) p = 100;
		double x = 100.0 * ((gXaStep > 0 ? gXaStep - 1 : 0) + p / 100.0) / (gXaSteps > 0 ? gXaSteps : 1);
		snprintf(m, sizeof(m), "Downloading %s (%d%%)\xE2\x80\xA6", xaName(id), p);
		setText(gXaStat, m);
		xaBar(x, 0);
		bar(x, 0);
	} else if (!strncmp(l, "INSTALLED ", 10) || !strncmp(l, "SKIPPED ", 8) || !strncmp(l, "FAILED ", 7)) {
		int k = l[0] == 'I' ? 0 : l[0] == 'S' ? 1 : 2;
		int n = xaSplit(l + (k == 0 ? 10 : k == 1 ? 8 : 7), f, 3);
		xaVol(n > 1 ? f[1] : "?", v, sizeof(v));
		if (k == 1 && n > 2 && !strncmp(f[2], "installs itself the next time", 29))
			k = 3;                                 /* ready9: prepared on another system */
		if ((k == 0 || k == 3) && n > 1)               /* state14: what that system has now */
			for (int t = 0, i = xaItem(f[0]); i >= 0 && t < gNXt; t++)
				if (!strcmp(gXt[t].path, f[1]) && gXt[t].in[i].st) {
					gXt[t].in[i].st = k ? 'q' : 'c';
					snprintf(gXt[t].in[i].have, sizeof(gXt[0].in[0].have), "%s", !k && n > 2 ? f[2] : "");
				}
		if (k == 1 && n > 2 && !strncmp(f[2], "already installed", 17)) {
			int i = xaItem(f[0]);
			gXaHad++;
			snprintf(m, sizeof(m), "%s: %s on %s, left as it is", xaName(f[0]), f[2], v);
			textAdd(m), textAdd("\n");
			if (i >= 0) {
				size_t s = strlen(gXi[i].res);
				gXi[i].had++;
				snprintf(gXi[i].res + s, sizeof(gXi[0].res) - s, "%s on %s", s ? "; already" : "Already", v);
				xaNote(i);
			}
			size_t s = strlen(gXaSum);
			snprintf(gXaSum + s, sizeof(gXaSum) - s, "%s%s", s ? "\n" : "", m);
			return 1;
		}
		if (k == 0)
			snprintf(m, sizeof(m), "%s %s: installed on %s", xaName(f[0]), n > 2 && f[2] ? f[2] : "", v);
		else
			snprintf(m, sizeof(m), "%s: %s on %s (%s)", xaName(f[0]), k == 1 ? "not installed" : k == 3 ? "ready" : "failed", v, n > 2 ? f[2] : "?");
		if (k == 0 && (n < 3 || !f[2][0]))             /* no version: no double space */
			snprintf(m, sizeof(m), "%s: installed on %s", xaName(f[0]), v);
		gXaN[k]++;
		size_t s = strlen(gXaSum);
		snprintf(gXaSum + s, sizeof(gXaSum) - s, "%s%s", s ? "\n" : "", m);
		{                                              /* the item's own line: what happened on each system */
			int i = xaItem(f[0]);
			if (i >= 0 && i < MAXXI) {
				char w[300], was[sizeof(gXi[0].res)];
				snprintf(was, sizeof(was), "%s", gXi[i].res);
				if (k == 0)
					snprintf(w, sizeof(w), "Installed%s%s on %s", n > 2 && f[2][0] ? " " : "", n > 2 ? f[2] : "", v);
				else
					snprintf(w, sizeof(w), "%s on %s: %s", k == 1 ? "Skipped" : k == 3 ? "Ready" : "Failed", v, n > 2 && f[2][0] ? f[2] : "no reason given");
				if (k == 0 && !gXi[i].had && gXi[i].n[0] && !gXi[i].n[1] && !gXi[i].n[2] && !gXi[i].n[3])
					snprintf(gXi[i].res, sizeof(gXi[0].res), "Installed on %d systems", gXi[i].n[0] + 1);
				else                           /* r1: one line, cut at its end: a failure goes first */
					snprintf(gXi[i].res, sizeof(gXi[0].res), "%s%s%s", k == 2 ? w : was, was[0] ? "; " : "", k == 2 ? was : w);
				gXi[i].n[k]++;
				xaNote(i);
			}
		}
		if (k)                                         /* the script prints its own line for an install and a failure */
			textAdd(m), textAdd("\n");
	} else if (!strncmp(l, "DONE ", 5)) {
		snprintf(m, sizeof(m), "The apps\xE2\x80\x99 own log: %s\n", l + 5);
		textAdd(m);
	} else if (!strncmp(l, "FAIL ", 5)) {
		snprintf(gXaWhy, sizeof(gXaWhy), "%s", l + 5);
		snprintf(m, sizeof(m), "Stopped: %s\n", l + 5);
		textAdd(m);
	} else
		return 0;
	return 1;
}
/* lesson 9: the bottom row from its fitted sizes (once, after uiFitTree): four buttons from the left edge, Check and
   Install at the right one. r1: a tight row gets smaller gaps; only a row too wide even without gaps stays as built */
static void xaRow(void) {
	id b[6] = {gBackup, gExtras, gLogBtn, gXaBtn, gCheck, gInstall};
	CGFloat w[6], x = 16, sum = 0, gap;
	NSRect f;
	for (int i = 0; i < 6; i++) {
		NSSize s = ui_cellSize(b[i]);
		GET_RECT(&f, b[i], "frame");
		w[i] = s.width >= 40 && s.width <= 260 ? s.width + 6 : f.size.width;
		if (w[i] < (i == 5 ? 124 : 84))            /* Install: room for a real Mac's "Install Extras" */
			w[i] = i == 5 ? 124 : 84;
		sum += w[i];
	}
	gap = (W - 32 - sum) / 5;
	if (gap < 0)
		return;
	if (gap > UI_GAP)
		gap = UI_GAP;
	for (int i = 0; i < 6; i++) {
		if (i == 4)
			x = W - 16 - w[5] - gap - w[4];
		GET_RECT(&f, b[i], "frame");
		((void (*)(id, SEL, NSRect))objc_msgSend)(b[i], S("setFrame:"), R(x, f.origin.y, w[i], f.size.height));
		x += w[i] + gap;
	}
}

/* ---- cleanup7h (contract ui-common/cleanup-7h 1.0.0, owner 10 Dec 2026): Clean Up Old Files\xE2\x80\xA6 ----
   Extras/cleanup-old-installs.command (found as install-extra-apps.command is: the Extras folder of the files in use, else
   the copy in /Library/Application Support/Acer5920G/EFI-Installer/Extras) lists what older installs left behind (--list,
   as the user, in a background shell that tick: reads: C lines can go, K lines stay) and removes the ticked ones
   (--apply --items <the ticked C lines>, as root through runRoot, one password dialog). File > Clean Up Old Files\xE2\x80\xA6
   opens the sheet: a native NSTableView with check cells (10.4 and later), grouped by kind, sizes from
   NSByteCountFormatter on 10.8+ (else worked out here), a total, Keep: 1 / 2 / 3 / 5 (lists again), Show kept items, and
   the switch "Tidy up old files after a successful install" (uiToggle: NSSwitch 10.15+, a check box before; prefs
   CleanupAfterInstall2, default off, and CleanupKeep, default 2). With it on, a successful install (install-efi 0 and the
   extras 0) runs --list and --apply in the same root shell, for the kinds the contract allows unattended only, and the summary says
   "Tidied up: N old items, X MB freed." No new timer, no power assertion; the spinner turns only while the sheet is up. */
#define CL_LIB "/Library/Application Support/Acer5920G/EFI-Installer/Extras/cleanup-old-installs.command"
#define MAXCL 300
static struct { char kind[20], path[700], reason[240]; double bytes; int c, tick, g; } gCl[MAXCL];
static int gNCl, gClKeepOpen, gClN[3], gClModal;
static struct { int t, i; } gClRow[MAXCL + 12];        /* t: 0 a group's header, 1 a C item, 2 "Kept", 3 a K item */
static int gNClRow;
static char gClFail[300], gClRes[2000];
static double gClFreed;
static long gClKeep = 2, gClAuto = 0;   /* 23 Dec: the tidy-up after an install is off until the user turns it on */
static id gClTable, gClScroll, gClSpin, gClLoad, gClTotal, gClKeepPop, gClKeptBtn, gClKeptLab, gClTidy, gClStat, gClB[2], gClBar;
static const char *const kClGrp[4] = {"Old log bundles", "Older copies of the download",
	"Leftovers from older versions", "Old installer logs and temporary files"};
static double clNum(const char *s) {                  /* the byte counts (past 2 GB: no atoi) */
	double v = 0;
	while (s && *s >= '0' && *s <= '9')
		v = v * 10 + (*s++ - '0');
	return v;
}
static int clGroup(const char *k) {
	if (!strcmp(k, "log-bundle")) return 0;
	if (!strcmp(k, "ready-copy") || !strcmp(k, "ready-image")) return 1;
	if (!strcmp(k, "dead-login-item") || !strcmp(k, "old-app") || !strcmp(k, "old-pane") || !strcmp(k, "staged-extras")) return 2;
	return 3;
}
static void clPrefs(int set) {                         /* CleanupAfterInstall2 (bool), CleanupKeep (number) */
	CFStringRef k = CFStringCreateWithCString(0, "CleanupAfterInstall2", kCFStringEncodingUTF8);   /* c7b I2: the old key was also stored by changing Keep */
	CFStringRef a = CFStringCreateWithCString(0, "org.acer5920g.installer", kCFStringEncodingUTF8);
	if (k && a && set) {
		CFPreferencesSetAppValue(k, gClAuto ? kCFBooleanTrue : kCFBooleanFalse, a);
		CFPreferencesAppSynchronize(a);
	} else if (k && a) {
		CFTypeRef o = CFPreferencesCopyAppValue(k, a);
		if (o && CFGetTypeID(o) == CFBooleanGetTypeID())
			gClAuto = o == (CFTypeRef)kCFBooleanTrue;
		if (o) CFRelease(o);
	}
	if (k) CFRelease(k);
	if (a) CFRelease(a);
	prefNum("CleanupKeep", &gClKeep, set);
	if (gClKeep < 1 || gClKeep > 99)
		gClKeep = 2;
}
static void clFind(void) {
	snprintf(gClScript, sizeof(gClScript), "%s/Extras/cleanup-old-installs.command", gSrc);
	if (!gSrc[0] || access(gClScript, 0) != 0)
		snprintf(gClScript, sizeof(gClScript), "%s", CL_LIB);
	if (access(gClScript, 0) != 0)
		gClScript[0] = 0;
	if (gClItem)
		mBool(gClItem, "setEnabled:", gClScript[0] != 0);
	static int read;
	if (!read) {
		read = 1;
		clPrefs(0);
	}
}
static const char *clInUse(void) {                     /* the real folder of the download in use, or none (the installed copy) */
	return !gSrc[0] || !strncmp(gSrc, "/Library/", 9) || !strncmp(gSrc, "/Applications/", 14) ? "none" : gSrc;
}
static void clSize(double b, char *o, size_t n) {      /* "1.2 GB": NSByteCountFormatter (10.8+), else worked out here */
	Class f = (Class)C("NSByteCountFormatter");
	if (f) {
		id s = ((id (*)(id, SEL, long long, long))objc_msgSend)((id)f, S("stringFromByteCount:countStyle:"), (long long)b, 0);   /* sel-ok: f is NSByteCountFormatter, only there on 10.8+ (class-bound) */
		if (s) {
			snprintf(o, n, "%s", utf8(s));   /* sel-ok: s is the NSString +stringFromByteCount:countStyle: returns (-UTF8String 10.0) */
			return;
		}
	}
	if (b >= 1e9) snprintf(o, n, "%.1f GB", b / 1e9);
	else if (b >= 1e6) snprintf(o, n, "%.1f MB", b / 1e6);
	else if (b >= 1e3) snprintf(o, n, "%.0f KB", b / 1e3);
	else snprintf(o, n, "%.0f bytes", b);
}
static void clCmdOpts(char *o, size_t n) {             /* the options --list and --apply share (shell words, quoted) */
	char qi[2200], qr[200];
	shq(clInUse(), qi, sizeof(qi));
	shq(runDir(), qr, sizeof(qr));
	snprintf(o, n, "--project acer --keep %ld --exclude %s --in-use %s", gClKeep, qr, qi);
}
static void clDir(char *q, size_t n) {
	char d[1200];
	snprintf(d, sizeof(d), "%s", gClScript);
	char *sl = strrchr(d, '/');
	if (sl)
		*sl = 0;
	shq(d, q, n);
}
static void clList(void) {                             /* --list in the background, as the user; clDone reads it (tick:) */
	static int n;
	static char cmd[8000];
	char qd[2500], qf[300], op[2600];
	if (!gClScript[0])
		return;
	if (gClLoading)
		unlink(gClFile);
	snprintf(gClFile, sizeof(gClFile), "%s/cl-%d", runDir(), ++n);
	clDir(qd, sizeof(qd));
	shq(gClFile, qf, sizeof(qf));
	clCmdOpts(op, sizeof(op));
	snprintf(cmd, sizeof(cmd), "( ( cd %s && /bin/sh ./cleanup-old-installs.command --list %s 2>/dev/null ) > %s.part; mv %s.part %s ) > /dev/null 2>&1 < /dev/null &",
		qd, op, qf, qf, qf);
	gClLoading = 1;
	gNCl = 0;
	gClFail[0] = 0;
	bgSys(cmd);                                     /* ui7m-c5: the shell starts on a worker thread */
}
static void clRows(void) {                             /* the table's rows: groups of C items, then (when shown) the kept ones */
	gNClRow = 0;
	for (int g = 0; g < 4; g++) {
		int any = 0;
		for (int i = 0; i < gNCl; i++)
			if (gCl[i].c && gCl[i].g == g) {
				if (!any++) {
					gClRow[gNClRow].t = 0;
					gClRow[gNClRow++].i = g;
				}
				gClRow[gNClRow].t = 1;
				gClRow[gNClRow++].i = i;
			}
	}
	if (gClKeepOpen) {
		int any = 0;
		for (int pass = 0; pass < 2; pass++)        /* "in use" first */
			for (int i = 0; i < gNCl && gNClRow < MAXCL + 10; i++) {
				if (gCl[i].c || (strstr(gCl[i].reason, "in use") != 0) != (pass == 0))
					continue;
				if (!any++) {
					gClRow[gNClRow].t = 2;
					gClRow[gNClRow++].i = 0;
				}
				gClRow[gNClRow].t = 3;
				gClRow[gNClRow++].i = i;
			}
	}
}
static void clTotal(void) {
	int n = 0, c = 0;
	double b = 0;
	char s[64], m[200];
	for (int i = 0; i < gNCl; i++)
		if (gCl[i].c) {
			c++;
			if (gCl[i].tick) {
				n++;
				b += gCl[i].bytes;
			}
		}
	clSize(b, s, sizeof(s));
	if (gClLoading)
		m[0] = 0;
	else if (!c)
		snprintf(m, sizeof(m), "%s", gClFail[0] ? "" : "Nothing to clean up.");
	else if (!n)
		m[0] = 0;
	else
		snprintf(m, sizeof(m), "%d item%s, %s will be freed", n, n == 1 ? "" : "s", s);
	setText(gClTotal, m);
	mBool(gClB[1], "setEnabled:", n > 0 && !gClLoading && gState == ST_IDLE && !gBusy);
}
static void clEnable(void) {
	int idle = gState == ST_IDLE && !gBusy;
	mBool(gClKeepPop, "setEnabled:", idle && !gClLoading);
	mBool(gClB[0], "setEnabled:", gState != ST_CLEAN);
	uiToggleEnable(gClTidy, idle);
	clTotal();
}
static void clShowLoading(int on) {
	mBool(gClSpin, "setHidden:", !on);
	mBool(gClLoad, "setHidden:", !on);
	if (on)
		m1(gClSpin, "startAnimation:", (id)0);
	else
		m1(gClSpin, "stopAnimation:", (id)0);
}
static void clReload(void) {
	clRows();
	m0(gClTable, "reloadData");
	clEnable();
}
static void clDone(void) {                             /* the list is in */
	FILE *f = fopen(gClFile, "r");
	char l[1400];
	gClLoading = 0;
	gNCl = 0;
	gClFail[0] = 0;
	while (f && fgets(l, sizeof(l), f)) {
		chomp(l);
		char *fl[6];
		int nf = 0;
		for (char *p = l; nf < 6; ) {
			fl[nf++] = p;
			char *tb = strchr(p, '\t');
			if (!tb)
				break;
			*tb = 0;
			p = tb + 1;
		}
		if (!strncmp(l, "FAIL", 4) && nf == 1) {
			snprintf(gClFail, sizeof(gClFail), "%s", l[4] ? l + 5 : "the list did not finish");
			continue;
		}
		int c = nf >= 5 && !strcmp(fl[0], "C"), k = nf >= 4 && !strcmp(fl[0], "K");
		if ((!c && !k) || gNCl >= MAXCL || fl[2][0] != '/')
			continue;
		snprintf(gCl[gNCl].kind, sizeof(gCl[0].kind), "%s", fl[1]);
		snprintf(gCl[gNCl].path, sizeof(gCl[0].path), "%s", fl[2]);
		snprintf(gCl[gNCl].reason, sizeof(gCl[0].reason), "%s", c ? fl[4] : fl[3]);
		xaCurly(gCl[gNCl].reason, sizeof(gCl[0].reason));
		gCl[gNCl].bytes = c ? clNum(fl[3]) : 0;
		gCl[gNCl].c = c;
		size_t pl = strlen(fl[2]);                 /* only the user ticks a disk image, or an unzipped copy (it may hold changes) */
		gCl[gNCl].tick = c && strcmp(fl[1], "ready-image") && (strcmp(fl[1], "ready-copy") || (pl > 4 && !strcmp(fl[2] + pl - 4, ".zip")));
		gCl[gNCl].g = clGroup(fl[1]);
		gNCl++;
	}
	if (f)
		fclose(f);
	else
		snprintf(gClFail, sizeof(gClFail), "the clean-up script gave no list");
	unlink(gClFile);
	if (gClSheet) {
		clShowLoading(0);
		if (gClFail[0] && !gClRes[0]) {
			char m[400];
			snprintf(m, sizeof(m), "The list did not finish: %s.", gClFail);
			setText(gClStat, m);
		}
		clReload();
	}
}
static void clKeptShow(void) {
	m1(gClKeptLab, "setTitle:", ns(gClKeepOpen ? "Hide kept items" : "Show kept items"));
}
static void clBuild(void) {
	const CGFloat w = 680, h = 512;
	gClSheet = ((id (*)(id, SEL, NSRect, unsigned long, unsigned long, BOOL))objc_msgSend)(m0(C("NSPanel"), "alloc"),
		S("initWithContentRect:styleMask:backing:defer:"), R(0, 0, w, h), 1, 2, 0);
	mBool(gClSheet, "setReleasedWhenClosed:", 0);
	id cv = mRect(m0(C("AcerInstFlip"), "alloc"), "initWithFrame:", R(0, 0, w, h));
	m1(gClSheet, "setContentView:", cv);
	m0(cv, "release");
	id was = gView;
	gView = cv;
	label(R(20, 16, w - 40, 20), "Clean Up Old Files", 14.0, 1, 0);
	label(R(20, 40, w - 40, 32), "Old log bundles and download copies left by older installs. The newest ones and the files in use are kept.", 11.0, 0, grey(0.40));
	gClScroll = mRect(m0(C("NSScrollView"), "alloc"), "initWithFrame:", R(20, 114, w - 40, 230));
	mBool(gClScroll, "setHasVerticalScroller:", 1);
	mBool(gClScroll, "setHasHorizontalScroller:", 0);
	mLong(gClScroll, "setBorderType:", 2);             /* NSBezelBorder, as the system's own lists */
	gClTable = mRect(m0(C("NSTableView"), "alloc"), "initWithFrame:", R(0, 0, w - 44, 230));
	static const struct { const char *id, *title; CGFloat w; } col[4] = {{"c", "", 22}, {"n", "Name", 250}, {"f", "Folder", 248},
		{"s", "Size", 96}};
	for (int i = 0; i < 4; i++) {
		id c = m1(m0(C("NSTableColumn"), "alloc"), "initWithIdentifier:", ns(col[i].id));
		mDouble(c, "setWidth:", col[i].w);
		m1(m0(c, "headerCell"), "setStringValue:", ns(col[i].title));
		mBool(c, "setEditable:", i == 0);
		if (i == 0) {
			id bc = m0(m0(C("NSButtonCell"), "alloc"), "init");
			mLong(bc, "setButtonType:", 3);            /* NSSwitchButton: the OS's own check box */
			m1(bc, "setTitle:", ns(""));
			m1(c, "setDataCell:", bc);
			m0(bc, "release");
		} else {
			id dc = m0(c, "dataCell");
			m1(dc, "setFont:", font(12.0, 0));
			mLong(dc, "setLineBreakMode:", i == 3 ? 4 : 5);   /* the name and folder cut in the middle, the size at the end */
			if (i == 3)
				mLong(dc, "setAlignment:", UI_RIGHT);
		}
		m1(gClTable, "addTableColumn:", c);
		m0(c, "release");
	}
	mDouble(gClTable, "setRowHeight:", 20.0);
	mBool(gClTable, "setUsesAlternatingRowBackgroundColors:", 1);
	mBool(gClTable, "setAllowsColumnReordering:", 0);
	m1(gClTable, "setDataSource:", gTarget);
	m1(gClTable, "setDelegate:", gTarget);
	m1(gClScroll, "setDocumentView:", gClTable);
	m0(gClTable, "release");
	m1(cv, "addSubview:", gClScroll);
	m0(gClScroll, "release");
	gClSpin = mRect(m0(C("NSProgressIndicator"), "alloc"), "initWithFrame:", R(w / 2 - 90, 211, 16, 16));
	mLong(gClSpin, "setStyle:", 1);                    /* NSProgressIndicatorSpinningStyle */
	mLong(gClSpin, "setControlSize:", 1);
	mBool(gClSpin, "setDisplayedWhenStopped:", 0);
	m1(cv, "addSubview:", gClSpin);
	m0(gClSpin, "release");
	gClLoad = label(R(w / 2 - 68, 210, 200, 17), "Looking for old files\xE2\x80\xA6", 12.0, 0, grey(0.40));
	gClKeptBtn = button(R(18, 352, 20, 20), "", "clKept:", 6);   /* NSOnOffButton with the disclosure bezel: the triangle */
	mLong(gClKeptBtn, "setBezelStyle:", 13);
	m1(gClKeptBtn, "setToolTip:", ns("Shows the items that are always kept, each with its reason."));
	gClKeptLab = button(R(38, 353, 200, 18), "Show kept items", "clKept:", 7);   /* r1: the words take the click too */
	mBool(gClKeptLab, "setBordered:", 0);
	((void (*)(id, SEL, long))objc_msgSend)(gClKeptLab, S("setAlignment:"), 0);
	m1(gClKeptLab, "setToolTip:", ns("Shows the items that are always kept, each with its reason."));
	gClTotal = label(R(w - 20 - 300, 354, 300, 17), "", 12.0, 0, 0);
	((void (*)(id, SEL, long))objc_msgSend)(gClTotal, S("setAlignment:"), UI_RIGHT);
	gClTidy = uiToggle(cv, R(20, 386, w - 40, 22), "Tidy up after a successful install", gTarget,
		S("clTidy:"), gClAuto != 0);
	uiToggleTip(gClTidy, "After each good install, removes all but the newest download copies and installer logs.");
	gClStat = label(R(20, 411, w - 40, 30), "", 11.0, 0, grey(0.40));
	gClBar = mRect(m0(C("NSProgressIndicator"), "alloc"), "initWithFrame:", R(20, 442, w - 40, 20));
	mLong(gClBar, "setStyle:", 0);
	mBool(gClBar, "setIndeterminate:", 0);
	mDouble(gClBar, "setMaxValue:", 100.0);
	mBool(gClBar, "setHidden:", 1);
	m1(cv, "addSubview:", gClBar);
	m0(gClBar, "release");
	((void (*)(id, SEL, long))objc_msgSend)(label(R(20, 86, 112, 17), "Keep the newest:", 12.0, 0, 0), S("setAlignment:"), UI_RIGHT);
	gClKeepPop = popup(R(136, 82, 64, 26), "clKeep:");
	label(R(204, 86, 200, 17), "of each kind", 12.0, 0, 0);
	addItem(gClKeepPop, "1");
	addItem(gClKeepPop, "2");
	addItem(gClKeepPop, "3");
	addItem(gClKeepPop, "5");
	m1(gClKeepPop, "setToolTip:", ns("How many of each kind to keep: the newest, and the ones before it. The list is made again."));
	gClB[0] = button(R(w - 16 - 176 - 8 - 96, h - 46, 96, 32), "Close", "clButton:", -1);
	mLong(gClB[0], "setTag:", 2);
	m1(gClB[0], "setToolTip:", ns("Closes this sheet. Nothing more is removed."));
	m1(gClB[0], "setKeyEquivalent:", ns("\x1b"));
	gClB[1] = button(R(w - 16 - 176, h - 46, 176, 32), "Remove Ticked Items", "clButton:", -1);   /* it asks for the password; r1: it deletes, so not Return */
	mLong(gClB[1], "setTag:", 1);
	m1(gClB[1], "setToolTip:", ns("Asks for your password once, then removes the ticked items. Each one is checked again "
		"just before it goes."));
	gView = was;
}
static void clKeepSync(void) {
	static const int kv[4] = {1, 2, 3, 5};
	int s = 1;
	for (int i = 0; i < 4; i++)
		if (kv[i] == gClKeep)
			s = i;
	mLong(gClKeepPop, "selectItemAtIndex:", s);
	uiToggleSet(gClTidy, gClAuto != 0);
}
static void clEnd(void) {
	id app = m0(C("NSApplication"), "sharedApplication");
	clShowLoading(0);                                  /* no animation while the sheet is away */
	mBool(gClBar, "setHidden:", 1);
	if (gClModal)
		m0(app, "stopModal");
	else
		m1(app, "endSheet:", gClSheet);
	m1(gClSheet, "orderOut:", (id)0);
}
static void cleanPressed(id self, SEL _c, id sender) {
	if (!gClScript[0]) {
		say("Clean Up Old Files needs the whole EFI folder: open Install Acer EFI from the EFI folder or disk image.");
		return;
	}
	if (gBusy || gState != ST_IDLE || cfVisible(gClSheet) || cfVisible(gXaSheet) || cfVisible(gSheet) || cfVisible(gCfSheet) ||
	    m0(m0(C("NSApplication"), "sharedApplication"), "modalWindow")) {
		NSBeep();
		return;
	}
	if (!gClSheet)
		clBuild();
	gClRes[0] = 0;
	setText(gClStat, "");
	m1(gClStat, "setTextColor:", grey(0.40));
	clKeepSync();
	clKeptShow();
	clList();
	clShowLoading(1);
	clReload();
	id app = m0(C("NSApplication"), "sharedApplication");
	SEL bs = S("beginSheet:modalForWindow:modalDelegate:didEndSelector:contextInfo:");
	uiCtlCompact(gClSheet);                        /* r1: before the fit, as main() does */
	uiThClipTree(m0(gClSheet, "contentView"));
	uiFitTree(m0(gClSheet, "contentView"));
	gClModal = !((BOOL (*)(id, SEL, SEL))objc_msgSend)(app, S("respondsToSelector:"), bs);
	if (gClModal) {
		m0(gClSheet, "center");
		m1(app, "runModalForWindow:", gClSheet);
	} else
		sheetBegin(app, bs, gClSheet);
}
static void clKeep(id self, SEL _c, id sender) {
	static const int kv[4] = {1, 2, 3, 5};
	long s = mGetLong(gClKeepPop, "indexOfSelectedItem");
	if (s < 0 || s > 3)
		return;
	gClKeep = kv[s];
	clPrefs(1);
	clKeepSync();
	clList();
	clShowLoading(1);
	clReload();
}
static void clTidy(id self, SEL _c, id sender) {
	gClAuto = uiToggleOn(sender) ? 1 : 0;
	clPrefs(1);
}
static void clKept(id self, SEL _c, id sender) {
	if (sender == gClKeptLab)
		mLong(gClKeptBtn, "setState:", !gClKeepOpen);
	gClKeepOpen = mGetLong(gClKeptBtn, "state") != 0;
	clKeptShow();
	clReload();
}
static void clApply(void) {
	if (rs9Stop())                                 /* restart9 */
		return;
	static char cmd[12000];
	char qd[2500], q1[300], q2[300], qi[300], op[2600], ch[600], qch[1400], items[300];
	int n = 0;
	snprintf(items, sizeof(items), "%s/items", runDir());
	FILE *f = fopen(items, "w");
	if (!f) {
		setText(gClStat, "Could not write the list of ticked items.");
		return;
	}
	for (int i = 0; i < gNCl; i++)                     /* only the paths the script itself listed, as it listed them */
		if (gCl[i].c && gCl[i].tick) {
			fputs(gCl[i].path, f);
			fputs("\n", f);
			n++;
		}
	fclose(f);
	if (!n)
		return;
	begin("Removing the ticked old files (enter your password when asked)\xE2\x80\xA6");
	gClN[0] = gClN[1] = gClN[2] = 0;
	gClFreed = 0;
	gClRes[0] = 0;
	gClTicked = n;
	setText(gClStat, "Enter your password when asked\xE2\x80\xA6");
	m1(gClStat, "setTextColor:", grey(0.40));
	mBool(gClBar, "setHidden:", 0);
	mDouble(gClBar, "setDoubleValue:", 0.0);
	gSeq++;
	snprintf(gProg, sizeof(gProg), "%s/%d.progress", runDir(), gSeq);
	snprintf(gOut, sizeof(gOut), "%s/%d.out", runDir(), gSeq);
	gProgOff = gOutOff = 0;
	gExit = -999;
	gRun[0] = 0;
	clDir(qd, sizeof(qd));
	shq(gProg, q1, sizeof(q1));
	shq(gOut, q2, sizeof(q2));
	shq(items, qi, sizeof(qi));
	clCmdOpts(op, sizeof(op));
	snprintf(ch, sizeof(ch), "Install Acer EFI %s - Clean Up Old Files | %d items | keep %ld | in use: %s", appVer(), n, gClKeep, clInUse());
	shq(ch, qch, sizeof(qch));
	const char *home = getenv("HOME");
	int cn = snprintf(cmd, sizeof(cmd), "rm -f %s %s; ( echo %s; echo; cd %s && "
		SAFE_SCRIPT("./cleanup-old-installs.command", "cleanup-old-installs.command") "%s /bin/sh ./cleanup-old-installs.command --apply --items %s %s; x=$?; /bin/rm -f %s; %secho \"EXIT $x\" >> %s ) "
		"> %s 2>&1 < /dev/null &", q1, q2, qch, qd, rootEnv(home ? home : "/tmp"), qi, op,
		qi, keepLog("cleanup", q2), q1, q2);
	gState = ST_CLEAN;
	clEnable();
	if (cn < 0 || (size_t)cn >= sizeof(cmd) || runRoot(cmd) != 0)   /* never a command cut short (as root) */
		clFinished(-1, "Could not start the clean-up as administrator.");
}
static void clButton(id self, SEL _c, id sender) {
	long t = mGetLong(sender, "tag");
	if (t == 1) {
		if (gState == ST_IDLE && !gBusy && !gClLoading)
			clApply();
		return;
	}
	if (gState == ST_CLEAN)                            /* the sheet is the run's window until it ends */
		return;
	if (gClLoading) {
		unlink(gClFile);
		gClLoading = 0;
	}
	clEnd();
}
static const char *clLast(const char *p) { const char *s = strrchr(p, '/'); return s && s[1] ? s + 1 : p; }
static int clLine(const char *c) {                     /* REMOVED / SKIPPED / FAILED: the sheet's run, or the tidy-up after an install */
	int k = !strncmp(c, "REMOVED\t", 8) ? 0 : !strncmp(c, "SKIPPED\t", 8) ? 1 : !strncmp(c, "FAILED\t", 7) ? 2 : -1;
	if (k < 0)
		return 0;
	char b[1000], *p = b, *r;
	snprintf(b, sizeof(b), "%s", c + (k == 2 ? 7 : 8));
	chomp(b);
	r = strchr(p, '\t');
	if (r)
		*r++ = 0;
	gClN[k]++;
	if (k == 0)
		gClFreed += r ? clNum(r) : 0;
	else if (r) {
		char w[300];
		size_t o = strlen(gClRes);
		snprintf(w, sizeof(w), "%s", r);
		xaCurly(w, sizeof(w));
		snprintf(gClRes + o, sizeof(gClRes) - o, "%s%s %s: %s", o ? "\n" : "", k == 2 ? "Not removed (failed)" : "Skipped",
			clLast(p), w);
	}
	if (gState == ST_CLEAN && gClBar && gClTicked > 0)
		mDouble(gClBar, "setDoubleValue:", 100.0 * (gClN[0] + gClN[1] + gClN[2]) / gClTicked);
	return 0;
}
static void clFinished(int rc, const char *why) {     /* the sheet's run ended (finished), or never started (why) */
	char m[2600], s[64];
	gState = ST_IDLE;
	clSize(gClFreed, s, sizeof(s));
	if (why)
		snprintf(m, sizeof(m), "%s", why);
	else if (!gClN[0] && !gClN[1] && !gClN[2])
		snprintf(m, sizeof(m), "Nothing was removed: Show Log (Command-L) says why.");
	else {                                         /* r1: two lines at most; each item is in the log and the tooltip */
		size_t k = (size_t)snprintf(m, sizeof(m), "Removed %d old item%s, %s freed.", gClN[0], gClN[0] == 1 ? "" : "s", s);
		if (gClN[1])
			k += (size_t)snprintf(m + k, sizeof(m) - k, " %d skipped%s", gClN[1], gClN[2] ? "," : "");
		if (gClN[2])
			k += (size_t)snprintf(m + k, sizeof(m) - k, " %d could not be removed", gClN[2]);
		if (gClN[1] || gClN[2])
			snprintf(m + k, sizeof(m) - k, ": Show Log (Command-L) lists them.");
	}
	bar(0, 0);                                     /* r1 (installer#5) */
	say(why ? why : gClN[2] ? "Some old files were not removed: Show Log (Command-L) lists them." : "Old files cleaned up.");
	finishIdle();
	if (gClSheet) {
		mBool(gClBar, "setHidden:", 1);
		setText(gClStat, m);
		m1(gClStat, "setTextColor:", why || (gClN[2] && !gClN[0]) ? xaRed() : grey(0.40));
		m1(gClStat, "setToolTip:", gClRes[0] ? ns(gClRes) : (id)0);
		if (!why) {                                    /* list again: what is left */
			clList();
			clShowLoading(1);
		}
		clReload();
	}
}
/* the tidy-up after a successful install, in the install's root shell (start): appended to the extras' words */
static const char *clTidyAppend(char *ex, size_t n, int state) {
	gTidyRan = 0;
	gClN[0] = gClN[1] = gClN[2] = 0;
	gClFreed = 0;
	gClRes[0] = 0;
	if (state != ST_INSTALL || !gClAuto || !gClScript[0])
		return ex;
	char qd[2500], op[2600];
	size_t k = strlen(ex);
	clDir(qd, sizeof(qd));
	clCmdOpts(op, sizeof(op));
	int cn = snprintf(ex + k, n - k, "if [ $rc = 0 ] && [ \"${x:-0}\" = 0 ]; then echo; echo \"Tidying up old files (keep the newest %ld)\xE2\x80\xA6\"; "
		"( cd %s && " SAFE_SCRIPT("./cleanup-old-installs.command", "cleanup-old-installs.command") "{ "
		"set -- %s; "
		"tl=$(/usr/bin/mktemp /tmp/acer-efi-tidy.XXXXXX) || exit 0; "
		"/bin/sh ./cleanup-old-installs.command --list \"$@\" 2>/dev/null | /usr/bin/awk -F'\\t' '$1 == \"C\" && ("
		"($2 == \"ready-copy\" && $3 ~ /[.]zip$/) || $2 == \"install-log\" || $2 == \"temp\" || "
		"$2 == \"staged-extras\")' > \"$tl\"; "
		"if [ -s \"$tl\" ]; then /bin/sh ./cleanup-old-installs.command --apply --items \"$tl\" \"$@\"; else echo \"Nothing old to tidy up.\"; fi; "
		"/bin/rm -f \"$tl\"; true; } ); fi; ",
		gClKeep, qd, op);
	if (cn < 0 || (size_t)cn >= n - k)                 /* did not fit: no tidy-up rather than half a command */
		ex[k] = 0;
	else
		gTidyRan = 1;
	return ex;
}
static void clSummary(char *b, size_t n) {             /* "Tidied up: N old items, X MB freed." after the install's summary */
	char s[64];
	size_t k = strlen(b);
	if (!gTidyRan || !gClN[0] || k + 2 >= n)
		return;
	clSize(gClFreed, s, sizeof(s));
	snprintf(b + k, n - k, " Tidied up: %d old item%s, %s freed.", gClN[0], gClN[0] == 1 ? "" : "s", s);
}
/* the table's data source and delegate (on AcerInstTarget) */
static long clNumRows(id self, SEL _c, id tv) { return gNClRow; }
static id clValue(id self, SEL _c, id tv, id col, long row) {
	if (row < 0 || row >= gNClRow)
		return (id)0;
	int t = gClRow[row].t, i = gClRow[row].i;
	const char *c = utf8(m0(col, "identifier"));
	char b[800];
	if (!c)
		return (id)0;
	if (c[0] == 'c')
		return ((id (*)(id, SEL, int))objc_msgSend)(C("NSNumber"), S("numberWithInt:"), t == 1 && gCl[i].tick);
	if (t == 0 || t == 2)
		return ns(c[0] == 'n' ? (t == 0 ? kClGrp[i] : "Kept") : "");
	if (c[0] == 'n')
		return ns(clLast(gCl[i].path));
	if (c[0] == 's') {
		if (t == 3)
			return ns("");
		clSize(gCl[i].bytes, b, sizeof(b));
		return ns(b);
	}
	snprintf(b, sizeof(b), "%s", gCl[i].path);        /* the folder, with ~ for the home folder */
	char *sl = strrchr(b, '/');
	if (sl && sl != b)
		*sl = 0;
	const char *home = getenv("HOME");
	size_t hl = home ? strlen(home) : 0;
	if (hl > 1 && !strncmp(b, home, hl) && (b[hl] == '/' || !b[hl])) {
		char o[800];
		snprintf(o, sizeof(o), "~%s", b + hl);
		return ns(o);
	}
	return ns(b);
}
static void clSetValue(id self, SEL _c, id tv, id v, id col, long row) {
	if (row < 0 || row >= gNClRow || gClRow[row].t != 1 || gState != ST_IDLE || gBusy)
		return;
	gCl[gClRow[row].i].tick = ((int (*)(id, SEL))objc_msgSend)(v, S("intValue")) != 0;
	clTotal();
}
static void clWillDisplay(id self, SEL _c, id tv, id cell, id col, long row) {
	if (row < 0 || row >= gNClRow)
		return;
	int t = gClRow[row].t;
	const char *c = utf8(m0(col, "identifier"));
	if (!c)
		return;
	if (c[0] == 'c') {
		mBool(cell, "setTransparent:", t != 1);
		mBool(cell, "setEnabled:", t == 1 && gState == ST_IDLE && !gBusy);   /* sel-ok: cell is the column's NSButtonCell (NSCell -setEnabled: 10.0) */
		return;
	}
	m1(cell, "setFont:", font(12.0, t == 0 || t == 2));
	m1(cell, "setTextColor:", c[0] == 'f' || t == 3 ? grey(0.40) : grey(0.0));
}
static id clTip(id self, SEL _c, id tv, id cell, NSRect *r, id col, long row, NSPoint p) {
	if (row < 0 || row >= gNClRow || (gClRow[row].t != 1 && gClRow[row].t != 3))
		return (id)0;
	int i = gClRow[row].i;
	char b[1000];
	snprintf(b, sizeof(b), "%s\n%s", gCl[i].path, gCl[i].reason);
	return ns(b);
}
static void clMethods(Class c) {
	addMethod(c, S("numberOfRowsInTableView:"), (IMP)clNumRows, "l@:@");
	addMethod(c, S("tableView:objectValueForTableColumn:row:"), (IMP)clValue, "@@:@@l");
	addMethod(c, S("tableView:setObjectValue:forTableColumn:row:"), (IMP)clSetValue, "v@:@@@l");
	addMethod(c, S("tableView:willDisplayCell:forTableColumn:row:"), (IMP)clWillDisplay, "v@:@@@l");
	addMethod(c, S("tableView:toolTipForCell:rect:tableColumn:row:mouseLocation:"), (IMP)clTip, "@@:@@^{CGRect}@l{CGPoint=dd}");
}

/* r1 (owner 23 Dec 2026): Basic / Advanced. advSet: the button's title, the menu item's tick and (save) the pref; the
   window then lays itself out again. Nothing a hidden control holds is changed. */
static void advMi(id it, int show) {               /* a menu item only Advanced has: hidden (10.5+), greyed out on 10.4 */
	if (!it)
		return;
	if (((BOOL (*)(id, SEL, SEL))objc_msgSend)(it, S("respondsToSelector:"), S("setHidden:")))   /* sel-os: 10.5 */
		mBool(it, "setHidden:", !show);            /* sel-ok: guarded above; NSMenuItem setHidden: 10.5 */
	else
		mBool(it, "setEnabled:", show);            /* sel-ok: NSMenuItem setEnabled: 10.0 */
}
static void advApply(void) {                       /* the end of refreshChoices(), before uiAvailWindowSync */
	if (!gDevLine)                                 /* (build() refreshes once before the window is whole) */
		return;
	int r = curR(), k = gNSlot ? (gNSlot + 1) / 2 : 0;
	devLayout(gNSlot > 0);                         /* again: cfRefresh may have dropped an other setup */
	devLine();
	if (k && !(gAdvRows & AR_S))                   /* devFill shows the pop-ups again at every fill */
		for (int s = 0; s < gNSlot; s++) {
			advHide(gSlotLab[s], 1);
			advHide(gSlotPop[s], 1);
		}
	{   /* D-022: the fallback radio stays while it is the one picked, or the only one for the installed system */
		static int was = -1;
		int h = !gAdv && r >= 0 && gRl[r].mkext && !isMore(curL()) && kindSel() != 0;
		if (h || h != was)
			advHide(gKind[0], h);
		was = h;
	}
	mBool(gCheck, "setHidden:", !gAdv);            /* D-036: Install runs the same check first and asks before it writes */
	{   /* D-051, 053, 054, 055: the menu items */
		char pth[1300];
		snprintf(pth, sizeof(pth), "%s/Extras/legacypatch/legacypatch", gSrc);
		advMi(gNvAfter, gAdv || (gDarwin >= 20 && !realMac() && !lpArm() && access(pth, 0) == 0));   /* where the Extras sheet has its button */
		advMi(gNvIt, gAdv || gDarwin < 20);        /* on macOS 11 and later its sheet only points at the item above */
		advMi(gAdvAvailIt, gAdv || uiAvailShowAll());   /* (there while it is ticked, so it can be unticked) */
		advMi(gAdvConIt, gAdv);
	}
}
static void advTitle(void) {                       /* the button names the view it goes to */
	if (!gAdvBtn)
		return;
	m1(gAdvBtn, "setTitle:", ns(gAdv ? "Basic" : "Advanced"));
	m1(gAdvBtn, "setToolTip:", ns(gAdv ? "Hides the expert choices again. What is picked there still applies." :
		"Shows the expert choices: another graphics card or driver, Mac model, serial numbers, startup mode and Check."));
}
static void advSet(int on, int save) {
	gAdv = on != 0;
	if (save) {
		long v = gAdv;
		prefNum("InstallerAdvanced", &v, 1);
	}
	advTitle();
	if (gAdvIt)
		mLong(gAdvIt, "setState:", gAdv);
	if (gInfoOn)
		infoShow();                                /* D-002: the folder in the line under the heading */
	refreshChoices();
}
static void advPressed(id self, SEL _c, id sender) {   /* the header button and Window > Show Advanced Options */
	if (cfVisible(gSheet) || cfVisible(gCfSheet) || cfVisible(gXaSheet) || cfVisible(gClSheet) || cfVisible(gLpSheet) ||
	    cfVisible(gNvSheet) || cfVisible(gRuSheet) || m0(m0(C("NSApplication"), "sharedApplication"), "modalWindow")) {
		NSBeep();                                  /* (a sheet hangs from the window that would change its height) */
		return;
	}
	advSet(!gAdv, 1);
}
/* ui7i (owner, 16 Dec: hide and show inactive pop-ups and buttons): Window > Show Unavailable Options */
static void availPicked(id self, SEL _c, id sender) {
	uiAvailMenuPicked(gWin ? m0(gWin, "contentView") : 0, sender);
	refreshChoices();                              /* ui7m-c2: the menu items that hide, and the lists */
	if (gCfSheet && !gCfLoading)
		cfFill();
	if (gXaSheet && !gXaLoading && gNXi > 0) {
		xaHeads();
		xaFlow();
		xaEnable();
	}
}
static void build(void) {
	Class f = newClass((Class)C("NSView"), "AcerInstFlip");
	if (f) {
		addMethod(f, S("isFlipped"), (IMP)yes, "c@:");
		doneClass(f);
	}
	Class c = newClass((Class)C("NSObject"), "AcerInstTarget");
	static const struct { const char *sel; IMP imp; } m[] = {
		{"checkPressed:", (IMP)checkPressed}, {"installPressed:", (IMP)installPressed}, {"backupPressed:", (IMP)backupPressed},
		{"rescanPressed:", (IMP)rescanPressed}, {"extrasPressed:", (IMP)extrasPressed}, {"choicePicked:", (IMP)choicePicked},
		{"makerPicked:", (IMP)makerPicked}, {"eraPicked:", (IMP)eraPicked},
		{"kindPicked:", (IMP)kindPicked}, {"hwPicked:", (IMP)hwPicked}, {"memPick:", (IMP)choicePicked}, {"leoPicked:", (IMP)leoPicked}, {"tick:", (IMP)tick}, {"noop:", (IMP)choicePicked}, {"srcThread:", (IMP)srcThread}, {"srcDone:", (IMP)srcDone},
		{"applicationWillTerminate:", (IMP)rootAbandon},                  /* async root */
		{"nvPressed:", (IMP)nvPressed}, {"nvPicked:", (IMP)nvPicked}, {"nvButton:", (IMP)nvButton},   /* nvweb */
		{"restartPressed:", (IMP)restartPressed}, {"sheetButton:", (IMP)sheetButton},
		{"sheetKind:", (IMP)sheetKind}, {"availPicked:", (IMP)availPicked}, {"advPressed:", (IMP)advPressed},   /* r1 */ {"toggleLog:", (IMP)toggleLog}, {"consoleLog:", (IMP)consoleLog}, {"windowWillClose:", (IMP)windowWillClose},
		{"autoRescan:", (IMP)autoRescan}, {"volChanged:", (IMP)volChanged}, {"bgSysWork:", (IMP)bgSysWork}, {"bgSysRootWork:", (IMP)bgSysRootWork},
		{"newerPressed:", (IMP)newerPressed}, {"otherPressed:", (IMP)otherPressed}, {"cfSel:", (IMP)cfSel},   /* alt7e */
		{"cfTests:", (IMP)cfTests}, {"lpMainPressed:", (IMP)lpMainPressed}, {"lpMainUpdate:", (IMP)lpMainUpdate}, {"xappsPressed:", (IMP)xappsPressed}, {"rescuePressed:", (IMP)rescuePressed}, {"ruButton:", (IMP)ruButton}, {"ruPicked:", (IMP)ruPicked}, {"controlTextDidChange:", (IMP)ruTyped},   /* ui7m-c4 */ {"xaPicked:", (IMP)xaPicked}, {"xaButton:", (IMP)xaButton}, {"xaDisclose:", (IMP)xaDisclose},   /* xapps7h, xapps7h2 */ {"sdPicked:", (IMP)sdPicked}, {"lpPressed:", (IMP)lpPressed}, {"lpPicked:", (IMP)lpPicked}, {"lpButton:", (IMP)lpButton},   /* lp7l */ {"cleanPressed:", (IMP)cleanPressed}, {"clButton:", (IMP)clButton}, {"clKeep:", (IMP)clKeep}, {"clTidy:", (IMP)clTidy}, {"clKept:", (IMP)clKept},   /* cleanup7h */ {"cfButton:", (IMP)cfButton}, {"slotPicked:", (IMP)slotPicked}, {"applicationDidBecomeActive:", (IMP)cfAppActive},                                /* 2.9.9.11 */
	};
	for (size_t i = 0; i < sizeof(m) / sizeof(m[0]); i++)
		addMethod(c, S(m[i].sel), m[i].imp, "v@:@");
	clMethods(c);                                  /* cleanup7h: the table's data source and delegate */
	addMethod(c, S("applicationShouldTerminateAfterLastWindowClosed:"), (IMP)termAfterClose, TERM_ENC);
	addMethod(c, S("windowShouldClose:"), (IMP)winShouldClose, TERM_ENC);
	addMethod(c, S("askEnded:returnCode:contextInfo:"), (IMP)askEnded, "v@:@l^v");   /* ui7j */
	doneClass(c);
	gTarget = m0(m0(C("AcerInstTarget"), "alloc"), "init");
	gWin = ((id (*)(id, SEL, NSRect, unsigned long, unsigned long, BOOL))objc_msgSend)(m0(C("NSWindow"), "alloc"),
		S("initWithContentRect:styleMask:backing:defer:"), R(0, 0, W, H), 1 | 2 | 4, 2, 0);   /* titled, closable, minimizable */
	m1(gWin, "setTitle:", ns("Install Acer EFI"));
	uiThNoTabs(gWin);                              /* acer-tahoe1 */
	m1(gWin, "setDelegate:", gTarget);              /* 2.9.8: closing it closes the log window too */
	gView = mRect(m0(C("AcerInstFlip"), "alloc"), "initWithFrame:", R(0, 0, W, H));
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
	/* 2.9.8: 740 x 658 (was 620 x 776): the output box went to its own window, the rest moved up */
	label(R(100, 12, W - 120 - 110, 24), "Install the Startup Files (EFI)", 18.0, 1, 0);   /* r1: D-001; 110 pt narrower for the button */
	{   /* r1: Basic (the default) or Advanced; the same choice is Window > Show Advanced Options */
		long v = 0;
		prefNum("InstallerAdvanced", &v, 0);       /* 0 or not there: Basic */
		gAdv = v != 0;
		gAdvBtn = button(R(W - 16 - 110, 8, 110, 32), "Advanced", "advPressed:", -1);
		advTitle();
	}
	{                                              /* shots7f I05: "to macOS 27" on 27 (Darwin 25 = macOS 26) */
		char rel[32] = "", hd[200];
		int dm = mon_osrelease(rel, sizeof(rel)) == 0 ? atoi(rel) : 0;   /* shots7f E: uname() where 10.4 lacks the sysctl name */
		snprintf(hd, sizeof(hd), "For the Aspire 5920G and 155 more laptops, Mac OS X 10.4 to macOS %d.", dm >= 26 ? dm + 1 : 26);
		label(R(100, 36, W - 120, 32), hd, 11.0, 0, uiSecondaryColor());
	}
	gInfo = label(R(100, 68, W - 120 - 170, 28), "", 11.0, 0, grey(0.42));
	gNewerBtn = button(R(W - 16 - 162 - 170, 64, 162, 32), "Use Newer Files", "newerPressed:", -1);   /* 2.9.9.11; ui7m-c4 left of Rescue */
	mBool(gNewerBtn, "setHidden:", 1);
	gRuBtn = button(R(W - 16 - 162, 64, 162, 32), "Make Rescue USB\xE2\x80\xA6", "rescuePressed:", -1);   /* ui7m-c4 */
	m1(gRuBtn, "setToolTip:", ns("Prepares a USB stick that can start this laptop if its own EFI fails. Erases the stick."));
	mBool(gRuBtn, "setHidden:", !gRuScript[0]);

	/* 1: where */
	CGFloat y = 100;
	card(y, 346, NULL);                            /* fit7b: one card, the partition above a separator, the laptop below */
	y += 8;
	rowLabel(y, "Install On");
	gPart = popup(R(CX, y, CW - 90, 26), "choicePicked:");
	m1(gPart, "setToolTip:", ns("The partition the EFI is written to. A USB stick appears here when you plug it in."));
	gRescan = button(R(W - 36 - 87, y - 3, 90, 32), "Rescan", "rescanPressed:", -1);
	m1(gRescan, "setToolTip:", ns("Look again after plugging in a USB stick."));
	gPartInfo = label(R(CX + 2, y + 28, CW, 28), "", 11.0, 0, grey(0.45));
	gSdTg = uiToggle(gView, R(CX, y + 27, CW, 18), "Show SD cards in the startup picker", gTarget, S("sdPicked:"), 0);   /* sd7h */
	uiToggleFont(gSdTg, UI_SMALL);                 /* a small switch: the note fits under it, above the card's rule */
	uiToggleTip(gSdTg, "For starting a system or installer kept on an SD card. Takes effect at the next Install.");
	uiToggleHide(gSdTg, 1);
	gSdNote = label(R(CX + 2, y + 46, CW, 14), "This laptop starts from its disk, which then shows the card.", 10.0, 0, grey(0.45));
	mBool(gSdNote, "setHidden:", 1);
	{                                              /* shots7f I06: two lines at most, the last one cut with "\xE2\x80\xA6" */
		id pc = m0(gPartInfo, "cell");
		if (((BOOL (*)(id, SEL, SEL))objc_msgSend)(pc, S("respondsToSelector:"), S("setTruncatesLastVisibleLine:")))   /* 10.5 */
			mBool(pc, "setTruncatesLastVisibleLine:", 1);
	}

	/* 2: what. 26 Nov: the laptop first (Maker > era > model), it decides what else there is to choose */
	y = 170;
	cardRule(y);
	y += 7;
	rowLabel(y, "Laptop");
	gMaker = popup(R(CX, y, 200, 26), "makerPicked:");
	m1(gMaker, "setToolTip:", ns("Who made the laptop this EFI is for. A real Mac needs no EFI, only the extras."));
	gEra = popup(R(CX + 206, y, CW - 206, 26), "eraPicked:");
	m1(gEra, "setToolTip:", ns("The processor generation and the years of that maker\xE2\x80\x99s models."));
	y += 30;
	rowLabel(y, "Model");
	gLapY = y;
	gLap = popup(R(CX, y, CW, 26), "choicePicked:");
	gBios = popup(R(CX + CW - 180, y, 180, 26), "choicePicked:");      /* 2.9.4: 5920 / 5920G only */
	m1(gBios, "addItemWithTitle:", ns("BIOS: Automatic"));
	m1(gBios, "addItemWithTitle:", ns("BIOS: Modded 1.3813"));
	m1(gBios, "addItemWithTitle:", ns("BIOS: Stock 1.3813"));
	m1(gBios, "setToolTip:", ns("Automatic works with both BIOS versions. Modded or Stock: only the fixes for that BIOS "
		"stay on."));
	mBool(gBios, "setHidden:", 1);
	y += 30;
	rowLabel(y, "System");
	gRel = popup(R(CX, y, CW, 26), "choicePicked:");
	m1(gRel, "setToolTip:", ns("The version of Mac OS X or macOS this EFI will start."));
	gRelY = y;                                     /* alt7e: Other Setup… beside it (the 5920G only) */
	gOther = button(R(W - 36 - 129, y - 3, 132, 32), "Other Setup\xE2\x80\xA6", "otherPressed:", -1);
	m1(gOther, "setToolTip:", ns(wifiText("Opens other ready-made setups: another Wi-Fi card, other sound, or earlier drivers.")));
	mBool(gOther, "setHidden:", 1);
	gRelInfo = label(R(CX + 2, y + 28, CW, 28), "", 11.0, 0, grey(0.45));
	y += 58;
	gDevV[DV_USE] = rowLabel(y - 1, "Use For");          /* devslots7e: it moves up with six slots */
	/* 2.9.9.8 (3 Dec screenshots): say what each start-up is; Mkext is the default */
	gKind[2] = button(R(CX + 2, y, 136, 20), "Installed system", "kindPicked:", 4);     /* 2.9.4; UI round 1: the default first */
	gKind[0] = button(R(CX + 142, y, 236, 20), "Installed system (fallback)", "kindPicked:", 4);   /* ui7i K3 */
	gKind[1] = button(R(CX + 382, y, 166, 20), "Installer (USB stick)", "kindPicked:", 4);
	mLong(gKind[0], "setTag:", 0);
	mLong(gKind[1], "setTag:", 1);
	mLong(gKind[2], "setTag:", 2);
	mLong(gKind[2], "setState:", 1);                /* 7e: Installed system (Mkext) first; cacheless only where a release has no Mkext */
	m1(gKind[0], "setToolTip:", ns("Another way to start an installed system, for when the usual choice fails. The installers and Recovery of 10.7 to 10.9 don\xE2\x80\x99t start with it."));
	m1(gKind[2], "setToolTip:", ns("For a system that is already installed on the disk. The usual choice."));
	m1(gKind[1], "setToolTip:", ns("For a stick that holds a Mac OS X installer (USB Installer Maker makes them)."));
	y += 28;
	gDevV[DV_LABG] = rowLabel(y, "Graphics");      /* UI round 3: Graphics on its own row, Wi-Fi and sound on the next */
	gDevLabW = rowLabel(y + 30, wifiText("Wi-Fi and Sound"));   /* devslots7e: kept to move them */
	gDevV[DV_LABW] = gDevLabW;
	for (int g = 0; g < 3; g++) {
		static const CGFloat hx[3] = {0, 0, (CW + 6) / 2}, hw[3] = {CW, (CW - 6) / 2, (CW - 6) / 2};
		gHw[g] = popup(R(CX + hx[g], y + (g ? 30 : 0), hw[g], 26), "hwPicked:");
		m1(gHw[g], "setToolTip:", ns(wifiText(g == 0 ? "The graphics this laptop has. Other Card is for a card fitted in place of its own." :
			g == 1 ? "The Wi-Fi card variants this laptop has." :
			"The sound driver choices this laptop has. Graphics, Wi-Fi and sound choices combine.")));
	}
	gMem = popup(R(CX + CW - DEV_MW, y, DEV_MW, 26), "memPick:");   /* vram1 */
	m1(gMem, "setToolTip:", ns("The memory size the system is told for this card. Leave it on Automatic unless the size it shows is wrong."));
	mBool(gMem, "setHidden:", 1);
	y += 30;
	y += 30;
	gDevV[DV_MAC] = rowLabel(y, "Mac Model");
	gModel = popup(R(CX, y, 202, 26), "choicePicked:");
	((void (*)(id, SEL, long))objc_msgSend)(gDevV[DV_SERL] = label(R(CX + 206, y + 4, 108, 17), "Serial Numbers:", 12.0, 0, grey(0.0)), S("setAlignment:"), UI_RIGHT);
	gSerial = popup(R(CX + 322, y, CW - 322, 26), "choicePicked:");
	m1(gSerial, "addItemWithTitle:", ns("Use the EFI\xE2\x80\x99s Own"));   /* shots7f I10: plain words */
	m1(gSerial, "addItemWithTitle:", ns("Keep the Ones on This Disk"));
	m1(gSerial, "addItemWithTitle:", ns("Make New Ones"));
	m1(gSerial, "setToolTip:", ns("The serial numbers macOS sees. Keep the ones on this disk to stay signed in to iMessage."));
	m1(gModel, "addItemWithTitle:", ns("Automatic"));
	m1(gModel, "addItemWithTitle:", ns("MacBookPro4,1"));
	m1(gModel, "addItemWithTitle:", ns("MacBookPro5,1"));
	m1(gModel, "addItemWithTitle:", ns("MacBook4,1 (GMA X3100)"));        /* 2.9.4: LAPTOPS -mb41 / -mbp31 */
	m1(gModel, "addItemWithTitle:", ns("MacBookPro3,1 (GeForce)"));
	mBool(gModel, "setAutoenablesItems:", 0);
	m1(gModel, "setToolTip:", ns("The Mac model the system is told it runs on. Automatic is right unless you are testing."));
	y += 30;
	gDevV[DV_START] = rowLabel(y, "Startup");
	gBuildY = y;
	gBuild = popup(R(CX, y, CW, 26), "choicePicked:");
	gLeo = popup(R(CX + CW - 250, y, 250, 26), "leoPicked:");   /* 2.9.9.8 */
	for (int i = 0; i < NLEO; i++) m1(gLeo, "addItemWithTitle:", ns(gLeoV[i].title));
	mBool(gLeo, "setAutoenablesItems:", 0);
	mBool(gLeo, "setHidden:", 1);
	m1(gLeo, "setToolTip:", ns("The set of drivers used for Mac OS X 10.5."));
	m1(gBuild, "setToolTip:", ns("Quiet start with the Apple logo, or startup text and a log file for finding a fault."));

	/* 3: boot code (26 Nov: +30 for the Laptop row; 2.9.8: one line of words) */
	y = 452;
	gBoot = button(R(LX - 14, y, W - 2 * LX, 20), "Write the boot code too", "choicePicked:", 3);
	m1(gBoot, "setToolTip:", ns("Needed once on a new USB stick or disk, so the laptop\xE2\x80\x99s BIOS can start from it."));
	gBootInfo = label(R(LX + 4, y + 20, W - 2 * LX - 18, 16), "", 11.0, 0, grey(0.45));
	gLpMain = button(R(LX - 14 + 336, y, W - 2 * LX - 336 + 14, 20), "Patch macOS for this laptop", "lpMainPressed:", 3);   /* c24 */
	gLpMainL = label(R(LX + 4 + 336, y + 20, W - 2 * LX - 336 - 4, 16), "", 11.0, 0, grey(0.45));
	gLpMainU = button(R(LX - 14 + 336, y - 6, 160, 26), "Software Update\xE2\x80\xA6", "lpMainUpdate:", -1);
	m1(gLpMainU, "setToolTip:", ns("Update macOS first, then the patches can go on."));
	mBool(gLpMain, "setHidden:", 1);
	mBool(gLpMainL, "setHidden:", 1);
	mBool(gLpMainU, "setHidden:", 1);

	/* 2.8: the extras, after a good install (same password) */
	y = 492;
	char t0[96];
	snprintf(t0, sizeof(t0), "Then install the extras on %s", thisName(1));
	gWithEx = button(R(LX - 14, y, 330, 20), t0, "choicePicked:", 3);
	gWithOther = button(R(LX - 14 + 336, y, W - 2 * LX - 336 + 14, 20), "Every other system too", "choicePicked:", 3);
	m1(gWithEx, "setToolTip:", ns(kWithExTip));
	gExInfo = label(R(LX + 4, y + 20, W - 2 * LX - 18, 16), "", 11.0, 0, grey(0.45));

	/* 4: progress (2.9.8: the output is in the log window, Window > Show Log) */
	y = 532;
	gStatus = label(R(20, y, W - 40, 32), "", 12.0, 0, grey(0.15));
	gBar = mRect(m0(C("NSProgressIndicator"), "alloc"), "initWithFrame:", R(20, y + 34, W - 40, 20));
	mLong(gBar, "setStyle:", 0);
	mBool(gBar, "setIndeterminate:", 0);
	mDouble(gBar, "setMinValue:", 0.0);
	mDouble(gBar, "setMaxValue:", 100.0);
	mBool(gBar, "setHidden:", 1);                  /* shots7f I09: shown while a step runs */
	m1(gView, "addSubview:", gBar);
	m0(gBar, "release");
	logBuild();

	/* buttons */
	gBackup = button(R(16, H - 44, 96, 32), "Back Up\xE2\x80\xA6", "backupPressed:", -1);
	m1(gBackup, "setToolTip:", ns("Save the EFI that is on this partition now, without changing anything."));
	gExtras = button(R(120, H - 44, 88, 32), "Extras\xE2\x80\xA6", "extrasPressed:", -1);   /* 2.8: choose / install now */
	gLogBtn = button(R(216, H - 44, 98, 32), "Show Log", "toggleLog:", -1);
	gXaBtn = button(R(322, H - 44, 164, 32), "Extra Apps & Tools\xE2\x80\xA6", "xappsPressed:", -1);   /* xapps7h (xaRow places it) */
	m1(gXaBtn, "setToolTip:", ns("Opens a list of more apps, browsers and tools, each in the newest version that runs here."));   /* xapps7h2 */
	mBool(gXaBtn, "setHidden:", !gXaScript[0]);
	m1(gLogBtn, "setToolTip:", ns("Shows every step of the installer in its own window (Command-L)."));
	m1(gExtras, "setToolTip:", ns("Opens the list of extras: the menu bar app, the pane, the tools and the laptop fixes."));
	exLoad();
	{
		long v = 1;
		prefNum("ExtrasAfter", &v, 0);
		gExAfter = v != 0;
		prefNum("RealMac", &gRealMac, 0);          /* 2.9.8 */
		if (gRealMac < -1 || gRealMac > 1)
			gRealMac = -1;
	}
	prefNum("OtherSystems", &gOtherPref, 0);           /* 2.9.9.9: every system unless turned off (set when the list is in) */
	if (gOtherPref != 1)                           /* deploy1 (24 Dec: one run deploys to every system): off is for this opening only */
		gOtherPref = -1;
	mLong(gWithOther, "setState:", 0);
	exSync();
	gCheck = button(R(W - 16 - 124 - 8 - 92, H - 44, 92, 32), "Check", "checkPressed:", -1);
	m1(gCheck, "setToolTip:", ns("Shows what Install would do on this partition. Nothing is written."));
	gInstall = button(R(W - 16 - 124, H - 44, 124, 32), "Install\xE2\x80\xA6", "installPressed:", -1);
	devRowSync();                                  /* ui7k: made after a first grow (8 slots): to the grown edge */
	uiAvailNever(gInstall);                        /* ui7i: the bottom row stays as it is */
	uiAvailNever(gCheck);
	uiAvailNever(gBackup);
	uiAvailNever(gExtras);
	uiAvailNever(gLogBtn);
	uiAvailNever(gXaBtn);
	m1(gInstall, "setKeyEquivalent:", ns("\r"));
	m1(gInstall, "setToolTip:", ns("Asks first, then saves the EFI that is there now and writes the new one."));
	/* tahoe2 no uiCtlBigButton: Install is a Regular default button like its neighbours */
	devBuild();                                    /* devslots7e */
}

/* 2.8 (owner's 10.9.5 screenshot, 1280 x 800: the Dock covered the buttons): the window fits the screen's visible
   area - the output box gets shorter (down to 3 lines), and the window's top goes to the top of that area */
static NSRect visible(void) {
	NSRect vf = {{0, 0}, {0, 0}};
	id scr = m0(C("NSScreen"), "mainScreen");
	if (scr)
		GET_RECT(&vf, scr, "visibleFrame");
	return vf;
}
/* 2.9.8: nothing gives way any more (the output box is gone); on a screen shorter than the window (1024 x 600) the
   window is as tall as the screen and its contents scroll */
/* fit7b (owner 10 Dec): 638 high fits 1280 x 800 and 1366 x 768 with the Dock; the title bar is measured (22 up to
   10.15, taller from 11), and a screen narrower than the window (a Dock on the side of an 800-wide one) scrolls sideways */
static void fitScreen(void) {
	NSRect vf = visible(), fr;
	if (vf.size.height <= 0 || vf.size.width <= 0)
		return;
	GET_RECT(&fr, gWin, "frame");
	CGFloat bar = fr.size.height - H;
	if (bar < 22 || bar > 60)
		bar = 22;
	CGFloat room = vf.size.height - bar, cw = W, ch = H;
	if (room < 300)
		return;
	if (ch > room)
		ch = room, cw += 16;
	if (cw > vf.size.width)
		cw = vf.size.width, ch = ch + 16 > room ? room : ch + 16;
	if (cw == W && ch == H)
		return;
	id sv = mRect(m0(C("NSScrollView"), "alloc"), "initWithFrame:", R(0, 0, cw, ch));
	mBool(sv, "setHasVerticalScroller:", ch < H + (cw < W ? 16 : 0));
	mBool(sv, "setHasHorizontalScroller:", cw < W + (ch < H ? 16 : 0));
	gFitH = ch;                                    /* r1: devGrowMain keeps the window no taller than what Basic shows */
	gFitPad = cw < W + (ch < H ? 16 : 0) ? 16 : 0;
	mBool(sv, "setDrawsBackground:", 0);
	m0(gView, "retain");
	m1(gWin, "setContentView:", sv);
	m1(sv, "setDocumentView:", gView);
	m0(gView, "release");
	m0(sv, "release");
	((void (*)(id, SEL, NSSize))objc_msgSend)(gWin, S("setContentSize:"), (NSSize){cw, ch});
	((void (*)(id, SEL, NSPoint))objc_msgSend)(m0(sv, "contentView"), S("scrollToPoint:"), (NSPoint){0, 0});
}
static void placeWindow(void) {
	m0(gWin, "center");
	NSRect vf = visible(), fr;
	GET_RECT(&fr, gWin, "frame");
	if (vf.size.height <= 0 || vf.size.width <= 0)
		return;
	NSPoint tl = {fr.origin.x, fr.origin.y + fr.size.height};
	CGFloat right = vf.origin.x + vf.size.width, top = vf.origin.y + vf.size.height;
	if (tl.x + fr.size.width > right)              /* fit7b: a Dock on the right or left takes width */
		tl.x = right - fr.size.width;
	if (tl.x < vf.origin.x)
		tl.x = vf.origin.x;
	if (fr.origin.y < vf.origin.y || tl.y > top)
		tl.y = top;
	if (tl.x != fr.origin.x || tl.y != fr.origin.y + fr.size.height)
		((void (*)(id, SEL, NSPoint))objc_msgSend)(gWin, S("setFrameTopLeftPoint:"), tl);
}

#ifdef __i386__
/* 2 Dec 2026 (FIX-LIST A11, crash report of 27 Nov on 10.11.6: SIGSEGV in objc_msgSend "alloc", the first message of
   main): the i386 slice is for Mac OS X 10.4 / 10.5. On 10.6 and later with a 64-bit processor it starts the x86_64
   slice of this same file instead (arch -x86_64), so the classic-format i386 image never meets the newer ObjC runtime. */
extern int execv(const char *path, char *const argv[]);
extern size_t fread(void *p, size_t size, size_t n, FILE *f);
static int has64(const char *path) {               /* a fat file with an x86_64 slice (CPU_TYPE_X86_64, big-endian) */
	unsigned char h[8 + 20 * 8];
	FILE *f = path && path[0] == '/' ? fopen(path, "rb") : 0;
	if (!f)
		return 0;
	size_t got = fread(h, 1, sizeof(h), f);
	fclose(f);
	if (got < 8 || h[0] != 0xCA || h[1] != 0xFE || h[2] != 0xBA || h[3] != 0xBE)
		return 0;
	unsigned na = h[7];
	for (unsigned i = 0; i < na && 8 + 20 * i + 4 <= got; i++) {
		const unsigned char *a = h + 8 + 20 * i;
		if (a[0] == 0x01 && a[1] == 0 && a[2] == 0 && a[3] == 0x07)
			return 1;
	}
	return 0;
}
static void prefer64(char **argv) {
	char rel[32];
	int cap = 0;
	size_t n = sizeof(rel), m = sizeof(cap);
	if (!has64(argv[0]))
		return;
	if (getenv("EFI5920G_I386") || sysctlbyname("kern.osrelease", rel, &n, 0, 0) != 0 || atoi(rel) < 10)
		return;
	if (sysctlbyname("hw.cpu64bit_capable", &cap, &m, 0, 0) != 0 || !cap || access("/usr/bin/arch", 1) != 0)
		return;
	char *av[64];
	int i = 0;
	av[i++] = "/usr/bin/arch";
	av[i++] = "-x86_64";
	for (char **p = argv; *p && i < 63; p++)
		av[i++] = *p;
	av[i] = 0;
	execv("/usr/bin/arch", av);                    /* returns only if it failed: carry on in 32-bit */
}
#endif

int main(int argc, char **argv) {
#ifdef __i386__
	prefer64(argv);
#endif
	id pool = m0(m0(C("NSAutoreleasePool"), "alloc"), "init");
	id app = m0(C("NSApplication"), "sharedApplication");
	int have = findSource();
	build();
	fitScreen();
	devLayout(0);                                  /* r1: Basic's height before the window is placed and shown */
	mainMenu(app);
	m1(app, "setDelegate:", gTarget);
	placeWindow();
	uiCtlCompact(gView);                           /* ctl7f: 26 keeps the 1280x800 fit */
	uiThClipTree(gView);                           /* acer-tahoe1: sdk 26 stamp: keep pre-14 clipping */
	uiFitTree(gView);
	xaRow();                                       /* xapps7h: the bottom row's left buttons from their fitted sizes */
	((void (*)(id, SEL, id))objc_msgSend)(gWin, S("makeKeyAndOrderFront:"), (id)0);
	mBool(app, "activateIgnoringOtherApps:", 1);
	if (!have && gBlocked[0]) {
		char m[1400];
		snprintf(m, sizeof(m), "macOS won\xE2\x80\x99t let this app read %s. Allow it in %s > Files and Folders, then open the app again.", gBlocked,
			gDarwin >= 22 ? "System Settings > Privacy & Security" : "System Preferences > Security & Privacy > Privacy");
		say(m);
		gBusy = 1;
		refreshChoices();
	} else if (!have) {
		say("The EFI folder is not next to this app. Open the app from the EFI-5920G-READY folder or disk image.");
		gBusy = 1;
		refreshChoices();
	} else {
		say("Looking for disks and USB sticks\xE2\x80\xA6");
		gBusy = 1;
		gListing = 1;                              /* srcInfo, then listAsync(1): the hint stays empty until listDone */
		refreshChoices();
		bar(0, 1);
		srcInfo();                                 /* async: srcThread, then srcDone: the copy to use, then listAsync(1) */
	}
	id t = ((id (*)(id, SEL, double, id, SEL, id, BOOL))objc_msgSend)(C("NSTimer"),
		S("scheduledTimerWithTimeInterval:target:selector:userInfo:repeats:"), 0.25, gTarget, S("tick:"), (id)0, 1);
	(void)t;
	watchVolumes();
	m0(pool, "drain");
	m0(app, "run");
	return 0;
}
