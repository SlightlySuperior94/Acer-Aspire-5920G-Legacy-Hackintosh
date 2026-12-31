/* mon_notify.h - one notice from any of our apps (2.9.8, 26 Nov 2026; on request). Header only: static functions, nt_ names. Included by menubar/mon_pods.c
 * (AspireSMC: AirPods battery low, AirPods connected), installer/acer_installer.c (Install Acer EFI.app) and
 * usbmaker/usb_maker.c (USB Installer Maker.app: a job that finished while the window was in the background).
 * The includer declares id, SEL, objc_msgSend, objc_getClass, sel_registerName and dlsym, and includes mon_sys.h.
 * Main thread only (NSAppleScript, AppKit). Mac OS X 10.4 (the i386 build) to macOS 26.
 *
 * Where a notice goes, the first that works:
 *   1. Growl, when it is running (1.1 on Tiger ... 2.x): AppleScript to the running helper, found by its bundle id
 *      com.Growl.GrowlHelperApp ("GrowlHelperApp" up to 1.2, inside Growl.prefPane; "Growl" from 1.3). Nothing links
 *      against Growl.framework and nothing starts Growl. The app registers once per run with its own icon (once more
 *      without the icon when that Growl cannot find the app by name). Every kind is on by default; Growl's
 *      Applications list switches each one off or changes its look.
 *   2. Notification Center (10.8+, NSUserNotificationCenter).
 *   3. For an important notice only (AirPods battery low): an alert panel that closes itself after 30 s
 *      (CFUserNotificationDisplayNotice; 10.4 - 10.7 without Growl).
 * nt_post returns 1, 2 or 3 for where the notice went, 0 when nowhere (the caller says it in its window or log too). */
#ifndef MON_NOTIFY_H
#define MON_NOTIFY_H

extern void syslog(int, const char *, ...);
typedef int (*nt_PanelFn)(double, unsigned long, CFURLRef, CFURLRef, CFURLRef, CFStringRef, CFStringRef, CFStringRef);

static SEL nt_S(const char *n) { return sel_registerName(n); }
static id nt_m0(id o, const char *s) { return o ? ((id (*)(id, SEL))objc_msgSend)(o, nt_S(s)) : 0; }
static id nt_m1(id o, const char *s, id a) { return o ? ((id (*)(id, SEL, id))objc_msgSend)(o, nt_S(s), a) : 0; }
static int nt_responds(id o, const char *s) {
	return o && ((signed char (*)(id, SEL, SEL))objc_msgSend)(o, nt_S("respondsToSelector:"), nt_S(s)) != 0;
}
static long nt_count(id a) { return a ? (long)((unsigned long (*)(id, SEL))objc_msgSend)(a, nt_S("count")) : 0; }
static id nt_at(id a, long i) { return ((id (*)(id, SEL, unsigned long))objc_msgSend)(a, nt_S("objectAtIndex:"), (unsigned long)i); }
static int nt_isStr(id s) { return s && CFGetTypeID((CFTypeRef)s) == CFStringGetTypeID(); }
static void nt_cstr(id s, char *out, size_t n, const char *def) {
	if (!nt_isStr(s) || !CFStringGetCString((CFStringRef)s, out, (CFIndex)n, kCFStringEncodingUTF8))
		snprintf(out, n, "%s", def);
}
static int nt_eq(id s, const char *c) {
	char b[96];
	return nt_isStr(s) && CFStringGetCString((CFStringRef)s, b, sizeof(b), kCFStringEncodingUTF8) && !strcmp(b, c);
}
static id nt_get(id dict, const char *key) {
	CFStringRef k = CFStringCreateWithCString(0, key, kCFStringEncodingUTF8);
	id v = k && dict ? nt_m1(dict, "objectForKey:", (id)k) : 0;
	if (k) CFRelease(k);
	return v;
}

/* 3.3 (27 Nov, owner's El Capitan screenshots: the notice icon was coloured noise): on 10.10 and later Notification
   Center draws the posting app's icon from the IconServices cache, which can keep a broken copy of an app that was
   replaced in place (10.9 and Finder drew the same icon file fine). The banner gets the icon read from the app's own
   .icns instead: NSUserNotification's _identityImage, set only where the class has that instance variable (looked up
   at run time, so nothing new is imported and an OS without it is left as it was). */
static void nt_icon(id n) {
	static id img;
	static int tried;
	typedef void *(*IvarFn)(id, const char *);
	IvarFn ivar = (IvarFn)dlsym((void *)-2 /* RTLD_DEFAULT */, "class_getInstanceVariable");
	id cls = objc_getClass("NSUserNotification");
	if (!n || !ivar || !cls || !ivar(cls, "_identityImage"))
		return;
	if (!tried) {
		tried = 1;
		CFStringRef k = CFStringCreateWithCString(0, "CFBundleIconFile", kCFStringEncodingUTF8);
		CFStringRef ext = CFStringCreateWithCString(0, "icns", kCFStringEncodingUTF8);
		id b = nt_m0(objc_getClass("NSBundle"), "mainBundle");
		id f = k ? nt_m1(b, "objectForInfoDictionaryKey:", (id)k) : 0;
		id p = nt_isStr(f) && ext ? ((id (*)(id, SEL, id, id))objc_msgSend)(b, nt_S("pathForResource:ofType:"),
			nt_m0(f, "stringByDeletingPathExtension"), (id)ext) : 0;
		if (p)
			img = nt_m1(nt_m0(objc_getClass("NSImage"), "alloc"), "initWithContentsOfFile:", p);
		if (k) CFRelease(k);
		if (ext) CFRelease(ext);
	}
	if (!img)
		return;
	CFStringRef key = CFStringCreateWithCString(0, "_identityImage", kCFStringEncodingUTF8);
	if (key) {
		((void (*)(id, SEL, id, id))objc_msgSend)(n, nt_S("setValue:forKey:"), img, (id)key);
		CFRelease(key);
	}
	if (ivar(cls, "_identityImageHasBorder")) {
		CFStringRef kb = CFStringCreateWithCString(0, "_identityImageHasBorder", kCFStringEncodingUTF8);
		if (kb) {
			((void (*)(id, SEL, id, id))objc_msgSend)(n, nt_S("setValue:forKey:"), (id)kCFBooleanFalse, (id)kb);
			CFRelease(kb);
		}
	}
}

/* the running Growl helper's name for AppleScript; 0 when Growl is not running */
static int nt_growlHelper(char *name, size_t n) {
	static const char bid[] = "com.Growl.GrowlHelperApp";
	id ws = nt_m0(objc_getClass("NSWorkspace"), "sharedWorkspace");
	name[0] = 0;
	if (nt_responds(ws, "runningApplications")) {          /* sel-os: 10.6 */
		id arr = nt_m0(ws, "runningApplications");
		for (long i = 0, k = nt_count(arr); i < k; i++) {
			id a = nt_at(arr, i);
			if (nt_eq(nt_m0(a, "bundleIdentifier"), bid)) {
				nt_cstr(nt_m0(a, "localizedName"), name, n, "Growl");
				return 1;
			}
		}
		return 0;
	}
	if (nt_responds(ws, "launchedApplications")) {         /* 10.4 / 10.5: one dictionary per application */
		id arr = nt_m0(ws, "launchedApplications");
		for (long i = 0, k = nt_count(arr); i < k; i++) {
			id d = nt_at(arr, i);
			if (nt_eq(nt_get(d, "NSApplicationBundleIdentifier"), bid)) {
				nt_cstr(nt_get(d, "NSApplicationName"), name, n, "GrowlHelperApp");
				return 1;
			}
		}
	}
	return 0;
}
/* text inside an AppleScript string literal: \ and " escaped, control characters left out */
static void nt_asq(char *out, size_t n, const char *in) {
	size_t j = 0;
	for (; in && *in && j + 3 < n; in++) {
		unsigned char c = (unsigned char)*in;
		if (c < 0x20 || c == 0x7f)
			continue;
		if (c == '"' || c == '\\')
			out[j++] = '\\';
		out[j++] = (char)c;
	}
	out[j] = 0;
}
static int nt_script(const char *src, const char *what) {
	id cls = objc_getClass("NSAppleScript");
	CFStringRef s = CFStringCreateWithCString(0, src, kCFStringEncodingUTF8);
	id scr = s && cls ? nt_m1(nt_m0(cls, "alloc"), "initWithSource:", (id)s) : 0;
	id err = 0;
	id res = scr ? ((id (*)(id, SEL, id *))objc_msgSend)(scr, nt_S("executeAndReturnError:"), &err) : 0;
	if (!res) {
		char m[200];
		nt_cstr(nt_get(err, "NSAppleScriptErrorMessage"), m, sizeof(m), "no reason given");
		id num = nt_get(err, "NSAppleScriptErrorNumber");
		long e = num ? ((long (*)(id, SEL))objc_msgSend)(num, nt_S("longValue")) : 0;
		syslog(5, "notice: Growl %s did not work (%ld: %s)", what, e, m);
	}
	nt_m0(scr, "release");
	if (s) CFRelease(s);
	return res != 0;
}
/* osd-hud-1: a picture for each notice (the menu bar app sets it; the pane and the installers leave it 0) */
static const char *(*nt_imageFor)(const char *kind);
static void nt_fileURL(char *out, size_t n, const char *path) {   /* file:// with %XX for anything but plain bytes */
	size_t j = (size_t)snprintf(out, n, "file://");
	for (const unsigned char *p = (const unsigned char *)path; *p && j + 4 < n; p++) {
		if ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') || strchr("/._-", *p))
			out[j++] = (char)*p;
		else
			j += (size_t)snprintf(out + j, n - j, "%%%02X", *p);
	}
	out[j] = 0;
}
static int nt_growl(const char *app, const char *const *kinds, const char *kind, const char *title, const char *body) {
	static char reg[64];                       /* the Growl helper this run has registered with */
	static int noIcon;
	char h[64], hq[96], aq[96], kq[96], tq[256], bq[700], list[700], src[3000];
	if (!objc_getClass("NSAppleScript") || !nt_growlHelper(h, sizeof(h)))
		return 0;
	nt_asq(hq, sizeof(hq), h);
	nt_asq(aq, sizeof(aq), app);
	nt_asq(kq, sizeof(kq), kind);
	nt_asq(tq, sizeof(tq), title);
	nt_asq(bq, sizeof(bq), body);
	size_t j = 0;
	list[0] = 0;
	for (int i = 0; kinds && kinds[i]; i++) {
		char one[96];
		nt_asq(one, sizeof(one), kinds[i]);
		if (j + strlen(one) + 5 >= sizeof(list))
			break;
		j += (size_t)snprintf(list + j, sizeof(list) - j, "%s\"%s\"", i ? ", " : "", one);
	}
	for (int pass = 0; pass < 2; pass++) {
		if (strcmp(reg, h)) {
			int ok = 0;
			for (int ic = noIcon; ic < 2 && !ok; ic++) {
				char icon[160] = "", bn[96], bnq[120];
				if (!ic) {                         /* this app's icon, found by Growl from the app's name */
					id p = nt_m0(nt_m0(nt_m0(nt_m0(objc_getClass("NSBundle"), "mainBundle"), "bundlePath"),
						"lastPathComponent"), "stringByDeletingPathExtension");
					nt_cstr(p, bn, sizeof(bn), "");
					nt_asq(bnq, sizeof(bnq), bn);
					if (!bnq[0])
						continue;
					snprintf(icon, sizeof(icon), " icon of application \"%s\"", bnq);
				}
				snprintf(src, sizeof(src), "with timeout of 10 seconds\ntell application \"%s\"\nregister as application "
					"\"%s\" all notifications {%s} default notifications {%s}%s\nend tell\nend timeout", hq, aq, list, list, icon);
				ok = nt_script(src, ic ? "registration" : "registration with the icon");
				if (!ok && !ic)
					noIcon = 1;
			}
			if (!ok)
				return 0;
			snprintf(reg, sizeof(reg), "%s", h);
		}
		const char *ip = nt_imageFor ? nt_imageFor(kind) : 0;
		for (int im = (ip && ip[0]) ? 0 : 1; im < 2; im++) {   /* with the picture, then without (older Growl) */
			char img[700] = "";
			if (!im) {
				char u[640];
				nt_fileURL(u, sizeof(u), ip);
				snprintf(img, sizeof(img), " image from location \"%s\"", u);
			}
			snprintf(src, sizeof(src), "with timeout of 10 seconds\ntell application \"%s\"\nnotify with name \"%s\" title \"%s\" "
				"description \"%s\" application name \"%s\"%s\nend tell\nend timeout", hq, kq, tq, bq, aq, img);
			if (nt_script(src, im ? "notice" : "notice with the picture"))
				return 1;
		}
		reg[0] = 0;                                /* Growl restarted or forgot this app: register once more */
	}
	return 0;
}
/* app: the name Growl lists (and the log says); kinds: every notice name this app sends, 0-terminated */
static int nt_post(const char *app, const char *const *kinds, const char *kind, int important, const char *title,
	const char *body) {
	int r = 0;
	if (nt_growl(app, kinds, kind, title, body))
		r = 1;
	else {
		id cls = objc_getClass("NSUserNotification"), ctr = objc_getClass("NSUserNotificationCenter");
		CFStringRef t = CFStringCreateWithCString(0, title, kCFStringEncodingUTF8);
		CFStringRef b = CFStringCreateWithCString(0, body, kCFStringEncodingUTF8);
		if (cls && ctr && t && b) {                /* 10.8+ */
			id n = nt_m0(nt_m0(cls, "alloc"), "init");
			nt_m1(n, "setTitle:", (id)t);
			nt_m1(n, "setInformativeText:", (id)b);
			nt_icon(n);                            /* 3.3 */
			const char *ip = nt_imageFor ? nt_imageFor(kind) : 0;   /* 10.9+: the symbol on the right */
			if (ip && ip[0] && nt_responds(n, "setContentImage:")) {
				CFStringRef ps = CFStringCreateWithCString(0, ip, kCFStringEncodingUTF8);
				id pic = ps ? nt_m1(nt_m0(objc_getClass("NSImage"), "alloc"), "initWithContentsOfFile:", (id)ps) : 0;
				if (pic) {
					nt_m1(n, "setContentImage:", pic);
					nt_m0(pic, "release");
				}
				if (ps) CFRelease(ps);
			}
			nt_m1(nt_m0(ctr, "defaultUserNotificationCenter"), "deliverNotification:", n);
			nt_m0(n, "release");
			r = 2;
		} else if (important && t && b) {          /* 10.4 - 10.7 without Growl */
			nt_PanelFn panel = (nt_PanelFn)dlsym((void *)-2 /* RTLD_DEFAULT */, "CFUserNotificationDisplayNotice");
			if (panel && panel(30.0, 1UL /* note */, 0, 0, 0, t, b, 0) == 0)
				r = 3;
		}
		if (t) CFRelease(t);
		if (b) CFRelease(b);
	}
	syslog(5, "%s: notice (%s): %s - %s", app, r == 1 ? "Growl" : r == 2 ? "Notification Center" : r == 3 ? "alert panel" :
		"not shown: no Growl, no Notification Center", title, body);
	return r;
}
/* is the calling app the active one (its own window already says it)? */
__attribute__((unused)) static int nt_appActive(void) {
	id app = nt_m0(objc_getClass("NSApplication"), "sharedApplication");
	return app && ((signed char (*)(id, SEL))objc_msgSend)(app, nt_S("isActive")) != 0;
}
#endif
