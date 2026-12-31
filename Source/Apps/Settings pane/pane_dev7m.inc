/* pane_dev7m.inc (ui-round 7m, 17 Dec 2026). Owner 17 Dec: "add USB port viewing and control and display controls to the
   prefpane and move detect displays to there", "show when things are plugged in and what's daisy chained"; mockups
   approved 17 Dec 5:12 AM (build/previews-1217/mockups). Devices > Displays and Devices > USB, ported from the XPS
   pane's xps_devices.inc (pv11) to this pane's helpers. Displays follows NATIVE-PANES.md: before macOS 13 one display
   picture with the controls beside it; 13+ the screens as tiles across the top. The built-in screen is the laptop's own
   icon cropped to the screen with a glossy fade (Laptop-screen[-dark].png, screen_crop.py). Lists are read from the I/O
   Registry at most every 3 s and only while the page shows (no timers of their own). Included after pane_cards7l.inc. */
typedef const void *D7Arr;                         /* CFArrayRef: the pane has no CFArray header */
static void *d7Sym(const char *n) { return dlsym((void *)-2, n); }   /* sym-ok: RTLD_DEFAULT; every caller tests the result */
/* by dlsym, not linked: the i386 10.4 link (mlink32) imports only the symbols it lists */
static CFIndex d7ArrCount(D7Arr a) {
	static CFIndex (*f)(D7Arr);
	if (!f) f = (CFIndex (*)(D7Arr))d7Sym("CFArrayGetCount");
	return f && a ? f(a) : 0;
}
static const void *d7ArrAt(D7Arr a, CFIndex i) {
	static const void *(*f)(D7Arr, CFIndex);
	if (!f) f = (const void *(*)(D7Arr, CFIndex))d7Sym("CFArrayGetValueAtIndex");
	return f && a ? f(a, i) : 0;
}
static void d7RegName(io_object_t o, char *name) {   /* name: io_name_t (128) */
	static kern_return_t (*f)(io_object_t, char *);
	if (!f) f = (kern_return_t (*)(io_object_t, char *))d7Sym("IORegistryEntryGetName");
	name[0] = 0;
	if (!f || f(o, name) != 0) name[0] = 0;
}
typedef int (*D7BeginFn)(void **);
typedef int (*D7MirFn)(void *, unsigned, unsigned);
typedef int (*D7DoneFn)(void *, int);
typedef int (*D7ListFn)(unsigned, unsigned *, unsigned *);
typedef unsigned (*D7MainFn)(void);
typedef unsigned (*D7MirrorsFn)(unsigned);
typedef int (*D7BuiltinFn)(unsigned);
typedef D7Arr (*D7ModesFn)(unsigned, CFDictionaryRef);
typedef size_t (*D7ModeSzFn)(const void *);
typedef int (*D7ModeOkFn)(const void *);
typedef const void *(*D7CurModeFn)(unsigned);
typedef int (*D7SetModeFn)(unsigned, const void *, CFDictionaryRef);
typedef void (*D7ModeRelFn)(const void *);
typedef int (*D7ProbeFn)(io_object_t, uint32_t);
static id modeImage(const char *name, const char *ext);
static void d7cat(char *dst, size_t n, const char *src) { size_t l = strlen(dst); snprintf(dst + l, n > l ? n - l : 0, "%s", src); }

static int d7Str(io_object_t o, const char *key, char *out, size_t n) {
	CFStringRef k = CFStringCreateWithCString(0, key, kCFStringEncodingUTF8);
	CFTypeRef p = k ? IORegistryEntryCreateCFProperty(o, k, 0, 0) : 0;
	if (k) CFRelease(k);
	out[0] = 0;
	if (p && CFGetTypeID(p) == CFStringGetTypeID())
		CFStringGetCString((CFStringRef)p, out, (CFIndex)n, kCFStringEncodingUTF8);
	if (p) CFRelease(p);
	return out[0] != 0;
}
static long long d7Num(io_object_t o, const char *key, long long def) {
	CFStringRef k = CFStringCreateWithCString(0, key, kCFStringEncodingUTF8);
	CFTypeRef p = k ? IORegistryEntryCreateCFProperty(o, k, 0, 0) : 0;
	if (k) CFRelease(k);
	long long v = def;
	if (p && CFGetTypeID(p) == CFNumberGetTypeID())
		CFNumberGetValue((CFNumberRef)p, kCFNumberSInt64Type, &v);
	if (p) CFRelease(p);
	return v;
}
static const char *d7Speed(long long s) {
	switch (s) { case 0: return "USB 1 (low)"; case 1: return "USB 1"; case 2: return "USB 2"; case 3: return "USB 3"; case 4: return "USB 3 (10 Gb/s)"; }
	return "";
}

/* ---- USB: a tidy list. One line for each part, never wrapped: a plain name on the left, a short detail on the right ---- */
/* 23 Dec 2026 (on request): the list was one wrapped text with the parts' raw
   names ("USB2.0-CRW (Generic) · USB 2 · 500 mA"). Known parts are told by class and maker number now, so a laptop whose
   parts have odd names reads well too; the raw facts are in Debug's tool tips. c9/pane-h/clicks_usb.inc keeps it so. */
static char gD7Disp[600];
static int gD7DispN;
static double gD7At;
static const char *gD7Cls;                         /* IOUSBHostDevice (10.11+) or IOUSBDevice (10.4-10.10) */
#define D7_UDEV 40
#define D7_ULINE 13                                /* lines of 17 pt in the card */
typedef struct { char name[100], det[48], dbg[48], raw[260]; unsigned loc; int dep, in; } D7Dev;
typedef struct { char name[120], det[48], tip[400]; int head; } D7Line;
static D7Dev gD7Dev[D7_UDEV];
static int gD7DevN;
static int d7Has(const char *h, const char *n) {     /* case-blind strstr (SDK-less: no strcasestr) */
	size_t ln = strlen(n);
	for (; *h; h++) {
		size_t i = 0;
		while (i < ln && h[i] && (h[i] | 32) == (n[i] | 32))
			i++;
		if (i == ln)
			return 1;
	}
	return 0;
}
/* the UsbConnector of the nearest port above o (255 = internal), -1 when no port says */
static long long d7Conn(io_object_t o) {
	io_object_t cur = o, par;
	long long c = -1;
	char nr[8];
	if (d7Str(o, "non-removable", nr, sizeof(nr)) && !strcmp(nr, "yes"))   /* 10.7+: the hub or the firmware says so */
		return 255;
	for (int i = 0; i < 6 && c < 0; i++) {
		if (IORegistryEntryGetParentEntry(cur, "IOService", &par)) break;
		if (cur != o) IOObjectRelease(cur);
		cur = par;
		c = d7Num(cur, "UsbConnector", -1);
		if (c < 0) c = d7Num(cur, "port-type", -1) == 2 ? 255 : -1;   /* AppleUSBHostPort: kUSBHostPortType internal */
		if (IOObjectConformsTo(cur, gD7Cls)) break;    /* the next device up: its port is not ours */
	}
	if (cur != o) IOObjectRelease(cur);
	return c;
}
/* makers of the parts inside laptops. kind: what everything of that maker number is (0: tells only the name),
   cam: it is a camera when it has several functions (class 0xEF, as every UVC camera has) */
static const struct { unsigned short vid; unsigned char kind, cam; const char *name; } kD7Mk[] = {
	{0x0a5c, 0, 0, "Broadcom"}, {0x8087, 0, 0, "Intel"}, {0x0bda, 0, 1, "Realtek"}, {0x064e, 2, 1, "Suyin"},
	{0x5986, 2, 1, "Bison"}, {0x04f2, 0, 1, "Chicony"}, {0x0c45, 0, 1, "Sonix"}, {0x174f, 0, 1, "Syntek"},
	{0x13d3, 0, 1, "IMC Networks"}, {0x04ca, 0, 1, "Lite-On"}, {0x147e, 4, 0, "UPEK"}, {0x08ff, 4, 0, "AuthenTec"},
	{0x138a, 4, 0, "Validity"}, {0x1c7a, 4, 0, "EgisTec"}, {0x27c6, 4, 0, "Goodix"}, {0x0cf3, 0, 0, "Atheros"}, {0, 0, 0, 0}};
/* 0 none, else the kind of a part that sits inside a laptop */
static const char *const kD7Kind[8] = {"", "Bluetooth", "Camera", "Touchscreen", "Fingerprint Reader", "Card Reader", "Mobile Broadband", "TV Tuner"};
static int d7Kind(const char *name, long long cls, long long vid, long long pid) {
	if (cls == 9) return 0;
	if (cls == 0xE0 || d7Has(name, "Bluetooth") || vid == 0x8087) return 1;
	if (vid != 0x05ac && d7Has(name, "touch") && !d7Has(name, "pad")) return 3;   /* not an iPod touch */
	if (d7Has(name, "Camera") || d7Has(name, "Webcam") || d7Has(name, "Web Cam") || d7Has(name, "UVC") || d7Has(name, "Crystal Eye")) return 2;
	if (d7Has(name, "Fingerprint") || d7Has(name, "Biometric") || d7Has(name, "Validity") || d7Has(name, "AuthenTec") || d7Has(name, "UPEK")) return 4;
	if (d7Has(name, "Card Reader") || d7Has(name, "Card-Reader") || d7Has(name, "CardReader") || d7Has(name, "-CRW") ||
		(vid == 0x0bda && pid >= 0x0100 && pid < 0x0200)) return 5;
	if (d7Has(name, "WWAN") || d7Has(name, "Gobi") || d7Has(name, "Mobile Broadband")) return 6;
	if (d7Has(name, "TV Tuner") || (vid == 0x04ca && pid == 0xf01a)) return 7;
	for (int i = 0; kD7Mk[i].vid; i++)
		if (kD7Mk[i].vid == vid)
			return kD7Mk[i].cam && cls == 0xEF ? 2 : kD7Mk[i].kind;
	return 0;
}
static int d7BuiltIn(io_object_t o, int kind, const char *name, int dep, long long vid, long long pid) {
	long long c = d7Conn(o);
	if (c >= 0)
		return c == 255;
	if (dep)                                       /* behind a hub that is not the laptop's own: plugged in */
		return 0;
	if (kind == 1 || kind == 3 || kind == 4 || kind == 6)
		return 1;
	if (kind == 2)
		return d7Has(name, "Integrated") || d7Has(name, "Internal") || d7Has(name, "Built-in") || d7Has(name, "Crystal Eye") ||
			d7Has(name, "EasyCamera") || d7Has(name, "Chicony") || d7Has(name, "Suyin") || d7Has(name, "Bison") ||
			vid == 0x064e || vid == 0x5986 || vid == 0x04f2;
	if (kind == 5)                                 /* sold as loose readers too, so only where it is known to be inside */
		return vid == 0x0bda && (pid == 0x0129 || pid == 0x0139 || (pid == 0x0158 && !strncmp(gSys.lap, "a8730g", 6)));
	return kind == 7 && vid == 0x04ca;             /* Acer's own module */
}
static int d7UsbName(io_object_t o, char *name) {  /* name[128], spaces tidied; 1 = a controller's own root hub */
	if (!d7Str(o, "USB Product Name", name, 128) && !d7Str(o, "kUSBProductString", name, 128))
		d7RegName(o, name);
	char *w = name;
	for (char *r = name; *r; r++)
		if (*r > ' ' || *r < 0 || (*r == ' ' && w > name && w[-1] != ' '))
			*w++ = *r;
	while (w > name && w[-1] == ' ')
		w--;
	*w = 0;
	return IOObjectConformsTo(o, "IOUSBRootHubDevice") || d7Has(name, "Root Hub");
}
static int d7OwnHub(io_object_t o) {               /* a hub inside the laptop (rate matching, or on an internal port) */
	char name[128];
	if (d7UsbName(o, name))
		return 1;
	if (d7Num(o, "bDeviceClass", -1) != 9)
		return 0;
	return d7Has(name, "Rate Matching") || d7Conn(o) == 255;
}
static int d7Depth(io_object_t o) {                /* how many plugged-in hubs sit above o */
	int d = 0;
	io_object_t cur = o, par;
	for (int i = 0; i < 24; i++) {
		if (IORegistryEntryGetParentEntry(cur, "IOService", &par)) break;
		if (cur != o) IOObjectRelease(cur);
		cur = par;
		if (IOObjectConformsTo(cur, gD7Cls) && !d7OwnHub(cur)) d++;
	}
	if (cur != o) IOObjectRelease(cur);
	return d;
}
static void d7Maker(io_object_t o, long long vid, char *mk, size_t n) {   /* a short maker's name, "" = not known */
	mk[0] = 0;
	for (int i = 0; kD7Mk[i].vid; i++)
		if (kD7Mk[i].vid == vid) {
			snprintf(mk, n, "%s", kD7Mk[i].name);
			return;
		}
	char ven[64];
	d7Str(o, "USB Vendor Name", ven, sizeof(ven));
	int letters = 0;
	for (char *q = ven; *q; q++) {
		if (*q == ',' || *q == '(' || (*q == ' ' && (d7Has(q, " Corp") || d7Has(q, " Inc") || d7Has(q, " Ltd") || d7Has(q, " Co.") || d7Has(q, " Tech")) &&
			(d7Has(q + 1, " ") == 0 || q[1] == 'C' || q[1] == 'I' || q[1] == 'L' || q[1] == 'T'))) {
			*q = 0;                                /* "Broadcom Corp." -> "Broadcom" */
			break;
		}
		letters += (*q | 32) >= 'a' && (*q | 32) <= 'z';
	}
	if (letters > 1 && !d7Has(ven, "Generic") && !d7Has(ven, "Vendor"))
		snprintf(mk, n, "%s", ven);
}
static void d7UsbList(void) {
	gD7DevN = 0;
	for (int pass = 0; pass < 2 && !gD7DevN; pass++) {
		gD7Cls = pass ? "IOUSBDevice" : "IOUSBHostDevice";
		io_object_t it = 0, o;
		if (IOServiceGetMatchingServices(0, (CFDictionaryRef)IOServiceMatching(gD7Cls), &it) || !it)
			continue;
		while ((o = IOIteratorNext(it))) {
			if (gD7DevN >= D7_UDEV || d7OwnHub(o)) {   /* the laptop's own hubs: not plugged in, nothing to show */
				IOObjectRelease(o);
				continue;
			}
			D7Dev d;
			char name[128], mk[40], l[12] = "";
			memset(&d, 0, sizeof(d));
			d7UsbName(o, name);
			long long cls = d7Num(o, "bDeviceClass", -1), ma = d7Num(o, "Requested Power", -1);
			long long vid = d7Num(o, "idVendor", -1) & 0xffff, pid = d7Num(o, "idProduct", -1) & 0xffff;
			d.loc = (unsigned)d7Num(o, "locationID", 0);   /* 32 bits: 10.9 hands it over with the sign spread out */
			d.dep = d7Depth(o);
			int kind = d7Kind(name, cls, vid, pid);
			d.in = d7BuiltIn(o, kind, name, d.dep, vid, pid);
			const char *sp = d7Speed(d7Num(o, "Device Speed", d7Num(o, "kUSBCurrentSpeed", -1)));
			d7Maker(o, vid, mk, sizeof(mk));
			snprintf(d.raw, sizeof(d.raw), "%s \xC2\xB7 %04x:%04x \xC2\xB7 0x%08x", name, (unsigned)vid, (unsigned)pid, d.loc);
			size_t ln = strlen(name);
			if (ln > 4 && !strcmp(name + ln - 4, " DRV"))   /* "dynabook USB DRV" */
				snprintf(name + ln - 4, sizeof(name) - ln + 4, " Drive");
			if (kind)                              /* a plain name; its maker beside it where the speed doesn't stand */
				snprintf(d.name, sizeof(d.name), "%s%s%s%s", kD7Kind[kind], !d.in && mk[0] ? " (" : "", d.in ? "" : mk, !d.in && mk[0] ? ")" : "");
			else if (cls == 9)
				snprintf(d.name, sizeof(d.name), "%s", d7Has(name, "hub") ? name : "USB Hub");
			else if (!name[0] || d7Has(name, "IOUSB"))
				snprintf(d.name, sizeof(d.name), "%s%sUSB Device", mk, mk[0] ? " " : "");
			else
				snprintf(d.name, sizeof(d.name), "%s%s%s", !d.in && !d7Has(name, mk) ? mk : "", !d.in && !d7Has(name, mk) ? " " : "", name);
			snprintf(d.det, sizeof(d.det), "%s", d.in ? mk : sp);
			if (ma > 0)
				snprintf(l, sizeof(l), "%d mA", (int)(ma * 2 > 900 ? ma : ma * 2));
			snprintf(d.dbg, sizeof(d.dbg), "%s%s%s", sp, sp[0] && l[0] ? " \xC2\xB7 " : "", l);
			int at = gD7DevN++;                    /* by place: a hub's devices follow their hub */
			while (at > 0 && gD7Dev[at - 1].loc > d.loc) {
				gD7Dev[at] = gD7Dev[at - 1];
				at--;
			}
			gD7Dev[at] = d;
			IOObjectRelease(o);
		}
		IOObjectRelease(it);
	}
}
static int d7UsbLines(D7Line *t, int dbg) {        /* the list as lines, D7_ULINE at most; returns how many */
	int nb = 0, n = 0;
	for (int i = 0; i < gD7DevN; i++)
		nb += gD7Dev[i].in;
	int rest = gD7DevN - nb, need = 1 + (rest ? rest : 1) + (nb ? nb + 1 : 0), gap = nb && need < D7_ULINE;
	memset(t, 0, sizeof(D7Line) * D7_ULINE);
	for (int in = 1, left = gD7DevN; in >= 0; in--) {
		if (in && !nb)
			continue;
		if (n >= D7_ULINE - 1)
			break;
		if (!in && gap)
			n++;
		t[n].head = 1;
		snprintf(t[n].tip, sizeof(t[n].tip), "%s", in ? "The laptop\xE2\x80\x99s own USB parts: Bluetooth, camera, card reader and so on." :
			"What is in the ports. A hub\xE2\x80\x99s devices are listed under it.");
		snprintf(t[n++].name, sizeof(t[0].name), "%s", in ? "Built-in" : "Plugged in");
		if (!in && !rest) {
			snprintf(t[n].tip, sizeof(t[0].tip), "A USB device you plug in shows here within a few seconds.");
			snprintf(t[n++].name, sizeof(t[0].name), "Nothing plugged in");
		}
		for (int i = 0; i < gD7DevN; i++) {
			const D7Dev *d = &gD7Dev[i];
			if (d->in != in)
				continue;
			if (n == D7_ULINE - 1 && left > 1) {   /* the last line, and more than one to go */
				snprintf(t[n].name, sizeof(t[0].name), "and %d more", left);
				snprintf(t[n++].tip, sizeof(t[0].tip), "More devices than fit here. The report button on the right lists them all.");
				return n;
			}
			snprintf(t[n].name, sizeof(t[0].name), "%*s%s%s", d->dep > 1 ? (d->dep > 4 ? 3 : d->dep - 1) * 3 : 0, "", d->dep ? "\xE2\x94\x94 " : "", d->name);
			snprintf(t[n].det, sizeof(t[0].det), "%s", dbg ? d->dbg : d->det);
			if (dbg)
				snprintf(t[n++].tip, sizeof(t[0].tip), "%s\n%s", d->name, d->raw);
			else                                   /* r1 */
				snprintf(t[n++].tip, sizeof(t[0].tip), "%s", d->in ? "Built into this laptop." : d->dep ? "Plugged into the hub above it." :
					"Plugged into a USB port.");
			left--;
		}
	}
	return n;
}

/* ---- screens ---- */
static struct { char name[96], size[64]; int builtin, tv; unsigned did; } gD7Scr[4];
static void d7DispList(void) {
	char t[600] = "";
	int n = 0;
	D7BuiltinFn isB = (D7BuiltinFn)d7Sym("CGDisplayIsBuiltin");
	CFStringRef nk = CFStringCreateWithCString(0, "NSScreenNumber", kCFStringEncodingUTF8);
	id scr = m0(C("NSScreen"), "screens");
	long cnt = scr ? mGetLong(scr, "count") : 0;
	for (long i = 0; i < cnt && i < 8; i++) {
		id s = mIdx(scr, "objectAtIndex:", i);
		char name[96] = "";
		if (responds(s, "localizedName")) {        /* 10.15+ */
			id ln = m0(s, "localizedName");
			const char *u = ln ? ((const char *(*)(id, SEL))objc_msgSend)(ln, S("UTF8String")) : 0;
			if (u) snprintf(name, sizeof(name), "%s", u);
		}
		NSRect f = ui_rect(s, "frame");
		double sc = responds(s, "backingScaleFactor") ? ((double (*)(id, SEL))objc_msgSend)(s, S("backingScaleFactor")) : 1.0;
		if (i < 4) {
			id dd = m0(s, "deviceDescription"), num = dd && nk ? m1(dd, "objectForKey:", (id)nk) : 0;
			gD7Scr[i].did = num ? (unsigned)mGetLong(num, "unsignedIntValue") : 0;
			gD7Scr[i].builtin = gD7Scr[i].did && isB ? isB(gD7Scr[i].did) != 0 || (cnt == 1 && paneDarwin() < 9) : i == 0;   /* sym-ok: isB tested */
			if (!name[0])
				snprintf(name, sizeof(name), gD7Scr[i].builtin ? "Built-in Display" : "Display %ld", i + 1);
			gD7Scr[i].tv = strstr(name, "TV") || strstr(name, "Television");
			snprintf(gD7Scr[i].name, sizeof(gD7Scr[i].name), "%s", gD7Scr[i].builtin && !strncmp(name, "Built-in", 8) ? "Built-in Display" : name);
			snprintf(gD7Scr[i].size, sizeof(gD7Scr[i].size), "%.0f \xC3\x97 %.0f%s", f.size.width, f.size.height, sc > 1.5 ? " Retina" : "");
		}
		char line[200];
		snprintf(line, sizeof(line), "%s: %.0f \xC3\x97 %.0f%s\n", i < 4 ? gD7Scr[i].name : name, f.size.width, f.size.height, i == 0 ? ", main" : "");
		if (strlen(t) + strlen(line) < sizeof(t) - 1)
			d7cat(t, sizeof(t), line);
		n++;
	}
	if (!n) {                                      /* no screen list (a preview, or AppKit gave none): the laptop's own */
		memset(&gD7Scr[0], 0, sizeof(gD7Scr[0]));
		gD7Scr[0].builtin = 1;
		snprintf(gD7Scr[0].name, sizeof(gD7Scr[0].name), "Built-in Display");
		const MonSysInfo *si = gPreview ? &gSysLive : &gSys;
		snprintf(gD7Scr[0].size, sizeof(gD7Scr[0].size), "%s", mon_lap_family(si->lap) == MON_FAM_5920G ? "1280 \xC3\x97 800" : "");
		gD7DispN = 1;
		if (nk) CFRelease(nk);
		snprintf(gD7Disp, sizeof(gD7Disp), "No screen list.");
		return;
	}
	if (nk) CFRelease(nk);
	snprintf(gD7Disp, sizeof(gD7Disp), "%s", n ? t : "No screen found.");
	gD7DispN = n;
}
static int d7Mirrored(void) {
	D7ListFn list = (D7ListFn)d7Sym("CGGetOnlineDisplayList");
	D7MirrorsFn mir = (D7MirrorsFn)d7Sym("CGDisplayMirrorsDisplay");
	unsigned ids[8], n = 0;
	if (!list || !mir || list(8, ids, &n))   /* sym-ok: tested here */
		return 0;
	for (unsigned i = 0; i < n; i++)
		if (mir(ids[i]))
			return 1;
	return 0;
}

/* ---- per view ---- */
static id gD7UsbN[3][D7_ULINE], gD7UsbD[3][D7_ULINE];   /* name, detail */
static D7Line gD7UsbT[3][D7_ULINE];                /* what they show now */
static id gD7DispL[3], gD7Mirror[3], gD7Bright[3], gD7Page[3][2];
static id gD7Img[3][4], gD7Name[3][4], gD7Sub[3][4], gD7Res[3];
static int gD7Kind[3][4], gD7Max = 4;
static CGFloat gD7X0, gD7W;
static id d7Icon(id view, int kind) {             /* +1 */
	if (kind == 1) {                               /* owner 17 Dec: the laptop's own screen, glossy fade-out */
		const MonSysInfo *si = gPreview ? &gSysLive : &gSys;
		int fam = mon_lap_family(si->lap);
		if (fam == MON_FAM_5920G) {
			id im = modeImage("Laptop-screen", "png");
			if (im) return im;
		}
		if (!strncmp(si->lap, "a8730g", 6)) {     /* 22 Dec: its own screen, from the photo icon */
			id im = modeImage("Lap-a8730g-screen", "png");
			if (im) return im;
		}
		return fam != MON_FAM_5920G ? (id)mon_laptop_image(fam, 96.0) : modeImage("Laptop", "icns");
	}
	id cls = C("NSImage");
	if (responds(cls, "imageWithSystemSymbolName:accessibilityDescription:")) {   /* 11+: Displays settings' own symbols */
		CFStringRef n = CFStringCreateWithCString(0, kind == 3 ? "tv" : "display", kCFStringEncodingUTF8);
		id im = n ? m2(cls, "imageWithSystemSymbolName:accessibilityDescription:", (id)n, (id)0) : 0;
		if (n) CFRelease(n);
		if (im) return m0(im, "retain");
	}
	CFStringRef p = CFStringCreateWithCString(0, "/System/Library/CoreServices/CoreTypes.bundle/Contents/Resources/"
		"com.apple.cinema-display.icns", kCFStringEncodingUTF8);
	id im = p ? m1(m0(cls, "alloc"), "initWithContentsOfFile:", (id)p) : 0;
	if (p) CFRelease(p);
	if (!im) {
		CFStringRef c = CFStringCreateWithCString(0, "NSComputer", kCFStringEncodingUTF8);
		im = c ? m1(cls, "imageNamed:", (id)c) : 0;
		if (c) CFRelease(c);
		if (im) m0(im, "retain");
	}
	(void)view;
	return im;
}
static void d7Tiles(int m) {                       /* the tiles follow the screens, centred as in Displays settings */
	int n = gD7DispN < gD7Max ? gD7DispN : gD7Max;
	CGFloat x = gD7X0 + (gD7W - n * 150) / 2;
	for (int i = 0; i < 4; i++) {
		if (!gD7Img[m][i])
			continue;
		int show = i < n, kind = !show ? 0 : gD7Scr[i].builtin ? 1 : gD7Scr[i].tv ? 3 : 2;
		hide(gD7Img[m][i], !show);
		hide(gD7Name[m][i], !show);
		hide(gD7Sub[m][i], !show);
		if (!show)
			continue;
		if (kind != gD7Kind[m][i]) {
			id im = d7Icon(gD7Img[m][i], kind);
			m1(gD7Img[m][i], "setImage:", im);
			if (im) m0(im, "release");
			gD7Kind[m][i] = kind;
		}
		NSRect f = ui_rect(gD7Img[m][i], "frame");
		f.origin.x = x + i * 150 + (150 - f.size.width) / 2;
		ui_setFrame(gD7Img[m][i], f);
		f = ui_rect(gD7Name[m][i], "frame"); f.origin.x = x + i * 150; ui_setFrame(gD7Name[m][i], f);
		f = ui_rect(gD7Sub[m][i], "frame"); f.origin.x = x + i * 150; ui_setFrame(gD7Sub[m][i], f);
		setStr(gD7Name[m][i], "setStringValue:", gD7Scr[i].name);
		setStr(gD7Sub[m][i], "setStringValue:", gD7Scr[i].size);
	}
}
/* Resolution (c9, 23 Dec 2026; on request, "don't want someone to randomly or accidentally stop using retina"). The rules are the
   XPS pane's (ddc1s): a sharp (Retina) screen lists the five HiDPI sizes nearest to its default, any other screen the five
   largest one-to-one sizes in the panel's shape, plus the size in use; "Advanced…" lists the rest. A new size is tried for
   this process only and goes back after 15 seconds unless Keep is pressed. By name from CoreGraphics 10.6 on; 10.4 / 10.5
   show "Default" greyed. */
#define D7_RES 256
#define D7_KEEP 15.0
typedef double (*D7ModeHzFn)(const void *);
typedef CFStringRef (*D7ModeEncFn)(const void *);
typedef struct { int idx, w, h, pw, hz, main; } D7Mode;
static D7Arr gD7Modes;
static unsigned gD7ResFor[3];                       /* the screen each copy of the pop-up shows */
static unsigned gD7ModesDid;                        /* the screen the list belongs to */
static int gD7ModeIdx[3][D7_RES], gD7ModeN[3];     /* one per menu item: a mode, -1 a separator, -2 Advanced…, -3 Retina Sizes… */
static int gD7ResAll;                              /* Advanced… was chosen: every size is listed */
static void d7Refresh(int force);
static unsigned d7ResDisplay(void) {
	for (int i = 0; i < gD7DispN && i < 4; i++)
		if (gD7Scr[i].builtin)
			return gD7Scr[i].did;
	return gD7DispN ? gD7Scr[0].did : 0;
}
static int d7ResShape(const D7Mode *r, int nw, int nh) {   /* within 1 % of the panel's shape */
	long a = (long)r->w * nh, b = (long)r->h * nw;
	return (a > b ? a - b : b - a) * 100 <= b;
}
static void d7ResMain(D7Mode *r, int n, int nw, int nh, int retina) {
	int c[D7_RES], k = 0;                          /* candidates, by width */
	for (int i = 0; i < n; i++) {
		r[i].main = 0;
		if (retina ? r[i].pw <= r[i].w || r[i].w * 3 < nw || r[i].w * 3 > nw * 2 + 2 : r[i].pw != r[i].w || r[i].w > nw || (r[i].w > r[i].h ? r[i].w : r[i].h) < 1024)
			continue;
		if (!d7ResShape(&r[i], nw, nh))
			continue;
		int j = k++;
		for (; j > 0 && r[c[j - 1]].w > r[i].w; j--)
			c[j] = c[j - 1];
		c[j] = i;
	}
	int from = k > 5 ? k - 5 : 0;
	if (retina && k > 5) {
		int d = 0;
		while (d < k - 1 && r[c[d]].w * 2 < nw) d++;
		from = d - 2 < 0 ? 0 : d - 2 > k - 5 ? k - 5 : d - 2;
	}
	for (int i = from; i < k && i < from + 5; i++)
		r[c[i]].main = 1;
}
static void d7ResItem(int m, const char *t, int idx) {
	if (gD7ModeN[m] >= D7_RES)
		return;
	if (t) setStr(gD7Res[m], "addItemWithTitle:", t);
	else m1(m0(gD7Res[m], "menu"), "addItem:", m0(C("NSMenuItem"), "separatorItem"));
	gD7ModeIdx[m][gD7ModeN[m]++] = idx;
}
static int gD7RetStd;                              /* the panel's full size in Retina is its standard size */
static void d7ResName(char *t, size_t n, const D7Mode *r, int nw, int nh, int retina) {
	snprintf(t, n, "%d \xC3\x97 %d%s", r->w, r->h, retina ? (r->pw > r->w ? (r->w * 2 != nw ? "" : nw >= 3400 || nh >= 3400 ? " (Default)" : " (sharpest)") :
		r->w >= nw ? " (tiny, not Retina)" : " (low resolution)") : r->pw > r->w ? (gD7RetStd && r->w == nw && r->h == nh ? " (Default)" : r->main > 0 ? " (Retina)" : " (large)") :
		r->w == nw && r->h == nh ? (gD7RetStd ? " (not Retina)" : " (Default)") : r->w > nw ? "" : r->main > 0 ? " (bigger, less sharp)" : " (low resolution)");
}
static const char kRetSh[] =
	"WIDTHS=\"1920 1680 1600 1440 1366 1280\"\n"
	"ROOT=\"${ROOT:-}\"\n"
	"OSV=\"${OSV:-$(sw_vers -productVersion)}\"\n"
	"STATE=\"$ROOT/Library/Application Support/RetinaSizes\"\n"
	"PB=/usr/libexec/PlistBuddy\n"
	"\n"
	"case \"$OSV\" in\n"
	"  10.8|10.8.*|10.9|10.9.*|10.10|10.10.*) DIR=\"$ROOT/System/Library/Displays/Overrides\" ;;\n"
	"  1[1-9]|1[1-9].*|2[0-9]|2[0-9].*) DIR=\"$ROOT/Library/Displays/Contents/Resources/Overrides\" ;;\n"
	"  *) DIR=\"\" ;;\n"
	"esac\n"
	"\n"
	"die() { echo \"$*\" >&2; exit 1; }\n"
	"regs() { if [ -n \"$IOREG_FILE\" ]; then cat \"$IOREG_FILE\"; else ioreg -lw0; fi; }\n"
	"\n"
	"displays() {\n"
	"  regs | awk '\n"
	"    function val(s) { sub(/^.*\" = /, \"\", s); gsub(/[<> \\r]/, \"\", s); return s }\n"
	"    /\\+-o / && /<class / { if ($0 ~ /IODisplayConnect/) { v = p = e = \"\" } else if ($0 !~ /I2CInterface|UserClient/ && $0 ~ /IOFramebuffer|NVDA,Display|AppleIntelFramebuffer|ATY,/) sc = \"\" }\n"
	"    /\"IOFBScalerInfo\" = </ { sc = val($0) }\n"
	"    /\"DisplayVendorID\" = / { v = val($0) }\n"
	"    /\"DisplayProductID\" = / { p = val($0) }\n"
	"    /\"IODisplayEDID\" = </ { e = val($0) }\n"
	"    v != \"\" && p != \"\" && e != \"\" { print (sc == \"\" ? \"-\" : sc), v, p, e; v = p = e = \"\" }'\n"
	"}\n"
	"\n"
	"le32() { local h=${1:$2:8}; echo $((16#${h:6:2}${h:4:2}${h:2:2}${h:0:2})); }\n"
	"\n"
	"parse() {\n"
	"  local sc=$1 e=$4\n"
	"  ID=$(printf '%x-%x' \"$2\" \"$3\"); VID=$2; PID=$3\n"
	"  [ ${#e} -ge 256 ] || return 1\n"
	"  NW=$(( 16#${e:112:2} + ((16#${e:116:2} & 0xf0) << 4) ))\n"
	"  NH=$(( 16#${e:118:2} + ((16#${e:122:2} & 0xf0) << 4) ))\n"
	"  [ \"$NW\" -ge 640 ] && [ \"$NH\" -ge 480 ] || return 1\n"
	"  FEAT=0; MAXW=0; MAXH=0\n"
	"  if [ ${#sc} -ge 56 ]; then FEAT=$(le32 \"$sc\" 32); MAXW=$(le32 \"$sc\" 40); MAXH=$(le32 \"$sc\" 48); fi\n"
	"  return 0\n"
	"}\n"
	"\n"
	"sizes() {\n"
	"  local w h need\n"
	"  for w in $WIDTHS $((NW / 2)); do\n"
	"    [ \"$w\" -lt \"$NW\" ] || { [ \"$w\" = 1920 ] && [ \"$NW\" = 1920 ]; } || continue\n"
	"    h=$(( (w * NH + NW / 2) / NW ))\n"
	"    if [ $((w * 2)) -eq \"$NW\" ]; then echo \"$w $h yes\"; continue; fi\n"
	"    if [ $((w * 2)) -gt \"$NW\" ]; then need=4; else need=2; fi\n"
	"    if [ $((w * 2)) -le \"$MAXW\" ] && [ $((h * 2)) -le \"$MAXH\" ] && [ $((FEAT & need)) -ne 0 ]; then echo \"$w $h yes\"; else echo \"$w $h no\"; fi\n"
	"  done\n"
	"}\n"
	"\n"
	"b64() { local h; h=$(printf '%08x' \"$@\"); printf \"$(echo \"$h\" | sed 's/../\\\\x&/g')\" | base64 | tr -d '\\n'; }\n"
	"\n"
	"pick() { # pick [id]: parses the wanted display\n"
	"  local a b c d\n"
	"  while read -r a b c d; do\n"
	"    parse \"$a\" \"$b\" \"$c\" \"$d\" || continue\n"
	"    if [ -z \"$1\" ] || [ \"$1\" = \"$ID\" ]; then return 0; fi\n"
	"  done < <(displays)\n"
	"  return 1\n"
	"}\n"
	"\n"
	"names() { FILE=\"$DIR/DisplayVendorID-${ID%-*}/DisplayProductID-${ID#*-}\"; SAVED=\"$STATE/$ID.original\"; NONE=\"$STATE/$ID.none\"; }\n"
	"\n"
	"case \"$1\" in\n"
	"list)\n"
	"  displays | while read -r a b c d; do\n"
	"    parse \"$a\" \"$b\" \"$c\" \"$d\" || continue\n"
	"    echo \"Display $ID: ${NW}x${NH}, driver limit ${MAXW}x${MAXH}, features $(printf '0x%x' \"$FEAT\")\"\n"
	"    sizes | while read -r w h ok; do echo \"  ${w}x${h}: $ok\"; done\n"
	"  done ;;\n"
	"on)\n"
	"  [ -n \"$DIR\" ] || die \"Retina sizes can't be added on $OSV: its display settings folder is protected or has no Retina sizes.\"\n"
	"  pick \"$2\" || die \"That display wasn't found.\"\n"
	"  names\n"
	"  good=$(sizes | grep ' yes$')\n"
	"  [ -n \"$good\" ] || die \"The graphics driver accepts none of the sizes. Nothing was changed.\"\n"
	"  d=$(mktemp -d \"${TMPDIR:-/tmp}/retina.XXXXXX\") || exit 1; tmp=$d/a; made=; trap 'rm -f \"$d/a\" \"$d/a.2\"; rmdir \"$d\"; [ -z \"$made\" ] || rm -f \"$made\"' EXIT\n"
	"  mkdir -p \"$STATE\" \"${FILE%/*}\" || die \"Couldn't write to the display settings folder.\"\n"
	"  if [ ! -e \"$SAVED\" ] && [ ! -e \"$NONE\" ]; then\n"
	"    if [ -e \"$FILE\" ]; then made=$SAVED; cp -p \"$FILE\" \"$SAVED\" || die \"Couldn't save the original file.\"; else made=$NONE; : > \"$NONE\" || die \"Couldn't save the state.\"; fi\n"
	"  fi\n"
	"  if [ -e \"$SAVED\" ]; then\n"
	"    cat \"$SAVED\" > \"$tmp\"\n"
	"    \"$PB\" -c 'Print :scale-resolutions' \"$tmp\" >/dev/null 2>&1 || \"$PB\" -c 'Add :scale-resolutions array' \"$tmp\" || die \"The original file couldn't be read.\"\n"
	"    base=1\n"
	"  else\n"
	"    base=0\n"
	"  fi\n"
	"  new=$(echo \"$good\" | while read -r w h ok; do\n"
	"    [ $((w * 2)) -ne \"$NW\" ] || continue\n"
	"    b64 $((w * 2)) $((h * 2)) 1; echo\n"
	"  done)\n"
	"  if [ -z \"$new\" ]; then\n"
	"    : # Only half size works here, so the settings file stays as it was.\n"
	"  elif [ $base = 1 ]; then\n"
	"    plutil -convert xml1 \"$tmp\" || die \"The original file couldn't be read.\"\n"
	"    printf '%s\\n' \"$new\" | awk 'NR == FNR { n[++c] = $0; next }\n"
	"      { if (k && !done && $0 ~ /<array\\/>/) { print \"\\t<array>\"; for (i = 1; i <= c; i++) print \"\\t\\t<data>\" n[i] \"</data>\"; print \"\\t</array>\"; done = 1; next }\n"
	"        print\n"
	"        if ($0 ~ /<key>scale-resolutions<\\/key>/) k = 1\n"
	"        else if (k && !done && $0 ~ /<array>/) { for (i = 1; i <= c; i++) print \"\\t\\t<data>\" n[i] \"</data>\"; done = 1 } }' - \"$tmp\" > \"$tmp.2\" && cat \"$tmp.2\" > \"$tmp\"; rm -f \"$tmp.2\"\n"
	"  else\n"
	"    { echo '<?xml version=\"1.0\" encoding=\"UTF-8\"?>'\n"
	"      echo '<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">'\n"
	"      echo '<plist version=\"1.0\"><dict>'\n"
	"      echo \"<key>DisplayVendorID</key><integer>$VID</integer><key>DisplayProductID</key><integer>$PID</integer>\"\n"
	"      case \"$ID:$OSV\" in daf-1803:10.9|daf-1803:10.9.*|daf-1803:10.10|daf-1803:10.10.*)\n"
	"        echo '<key>default-resolution</key><data>AAAPAAAACHAAPQAA</data>'\n"
	"        new=$(printf '%s\\n' \"$new\" | sed 's/^AAAPAAAACHAAAAAB$/AAAPAAAACHAAAAABAAAABA==/') ;;\n"
	"      esac\n"
	"      echo '<key>scale-resolutions</key><array>'\n"
	"      printf '%s\\n' \"$new\" | sed 's/.*/<data>&<\\/data>/'\n"
	"      echo '</array></dict></plist>'; } > \"$tmp\"\n"
	"  fi\n"
	"  if [ -n \"$new\" ]; then\n"
	"    plutil -lint \"$tmp\" >/dev/null || die \"The new file didn't pass its check. Nothing was changed.\"\n"
	"    made=   # from here on, off has something to put back\n"
	"    cat \"$tmp\" > \"$FILE\" && chmod 644 \"$FILE\" || die \"Couldn't write $FILE.\"\n"
	"  fi\n"
	"  [ \"$(defaults read \"$ROOT/Library/Preferences/com.apple.windowserver\" DisplayResolutionEnabled 2>/dev/null)\" = 1 ] || : > \"$STATE/switched-on\"\n"
	"  defaults write \"$ROOT/Library/Preferences/com.apple.windowserver\" DisplayResolutionEnabled -bool YES || die \"Couldn't turn Retina sizes on.\"\n"
	"  made=\n"
	"  echo \"Added for $ID:\"; echo \"$good\" | while read -r w h ok; do echo \"  ${w}x${h}\"; done\n"
	"  echo \"Log out and in to see them.\" ;;\n"
	"off)\n"
	"  if [ -n \"$2\" ]; then ID=$2; else pick \"\" || die \"No display was found.\"; fi\n"
	"  case \"$ID\" in *[!0-9a-f-]*|-*|*-) die \"That isn't a display id.\" ;; esac\n"
	"  names\n"
	"  p=System/Library/Displays; q=Overrides$FILE\n"
	"  if [ -z \"$DIR\" ] && [ -e \"$NONE\" ] && { [ -e \"$ROOT/$p/Contents/Resources/$q\" ] || [ -e \"$ROOT/$p/$q\" ]; }; then\n"
	"    [ -e \"$STATE/$ID.installer\" ] || die \"$OSV protects the file that holds them.\"\n"
	"    rm -f \"$NONE\" || die \"Couldn't remove the saved state.\"\n"
	"    echo \"They go later.\"; exit 0\n"
	"  fi\n"
	"  if [ -z \"$DIR\" ] || { [ -e \"$SAVED\" ] && [ ! -d \"${FILE%/*}\" ]; }; then\n"
	"    rm -f \"$SAVED\" \"$NONE\" || die \"Couldn't remove the saved state.\"\n"
	"  elif [ -e \"$SAVED\" ]; then cat \"$SAVED\" > \"$FILE\" && rm -f \"$SAVED\" || die \"Couldn't put the original file back.\"\n"
	"  elif [ -e \"$NONE\" ]; then rm -f \"$FILE\" \"$NONE\"\n"
	"  else die \"This tool hasn't changed $ID.\"; fi\n"
	"  if [ -e \"$STATE/switched-on\" ] && ! ls \"$STATE\"/*.none >/dev/null 2>&1 && ! ls \"$STATE\"/*.original >/dev/null 2>&1; then\n"
	"    defaults delete \"$ROOT/Library/Preferences/com.apple.windowserver\" DisplayResolutionEnabled; rm -f \"$STATE/switched-on\"\n"
	"  fi\n"
	"  echo \"The original settings for $ID are back. Log out and in.\" ;;\n"
	"*) die \"Use: retina-sizes.sh list | on [id] | off [id]\" ;;\n"
	"esac\n";
/* Retina sizes for a screen that isn't one (c9, 23 Dec 2026; on request, "Make sure I
   can still do the full res"). build/a8730g/retina/retina-sizes.sh does the work: its list runs when Advanced… is clicked and
   changes nothing; on / off run as root behind the password question. No size is selected and none is taken away. */
static char gD7RetId[24], gD7RetT[64];             /* the screen the list was read for; the widths its driver takes */
static char gD7PanId[24];                          /* the screen in Resolution, "10ac-a0c4"; empty: Retina already, or unknown */
static int gD7PanW, gD7PanH;
static char gD7RetGone[24];                        /* removed since the pane opened: listed until the user logs out */
/* the panel's own size from its EDID: once Retina sizes are added, the largest size listed is no longer the panel's */
static int d7Panel(unsigned did, int *w, int *h) {
	unsigned (*vf)(unsigned) = (unsigned (*)(unsigned))d7Sym("CGDisplayVendorNumber");
	unsigned (*mf)(unsigned) = (unsigned (*)(unsigned))d7Sym("CGDisplayModelNumber");
	io_object_t it = 0;
	io_object_t o;
	int ok = 0;
	gD7PanId[0] = 0;
	if (!vf || !mf || IOServiceGetMatchingServices(0, (CFDictionaryRef)IOServiceMatching("IODisplay"), &it) || !it)   /* sym-ok: tested */
		return 0;
	unsigned v = vf(did), p = mf(did);             /* sym-ok: tested above */
	while ((o = IOIteratorNext(it))) {
		if (!ok && d7Num(o, "DisplayVendorID", -1) == v && d7Num(o, "DisplayProductID", -1) == p) {
			CFStringRef k = CFStringCreateWithCString(0, "IODisplayEDID", kCFStringEncodingUTF8);
			id e = k ? (id)IORegistryEntryCreateCFProperty(o, k, 0, 0) : 0;
			if (k) CFRelease(k);
			const unsigned char *b = e && mGetLong(e, "length") >= 128 ? (const unsigned char *)m0(e, "bytes") : 0;
			if (b) {                               /* the first detailed timing, as the script reads it */
				*w = b[56] | (b[58] & 0xf0) << 4;
				*h = b[59] | (b[61] & 0xf0) << 4;
				ok = *w >= 640 && *h >= 480;
			}
			if (e) CFRelease((CFTypeRef)e);
		}
		IOObjectRelease(o);
	}
	IOObjectRelease(it);
	if (ok)
		snprintf(gD7PanId, sizeof(gD7PanId), "%x-%x", v, p);
	return ok;
}
static FILE *d7RetFile(void) {                     /* the system's own override file; 10.11 to 10.15 look in Contents/Resources first */
	unsigned v, d;
	int maj = 0, min = 0;
	char p[140];
	FILE *f = 0;
	osVer(&maj, &min);
	if (maj == 10 && sscanf(gD7PanId, "%x-%x", &v, &d) == 2)   /* 11 and later keep the added file in /Library */
		for (int i = 0; !f && i < 2; i++) {
			snprintf(p, sizeof(p), "/System/Library/Displays/%sOverrides/DisplayVendorID-%x/DisplayProductID-%x", i ? "" : "Contents/Resources/", v, d);
			f = fopen(p, "r");
		}
	return f;
}
static int d7RetStd(void) {                        /* that file names a standard size */
	char l[300];
	int is = 0;
	FILE *f = d7RetFile();
	if (!f)
		return 0;
	while (!is && fgets(l, sizeof(l), f)) is = strstr(l, "<key>default-resolution</key>") != 0;
	fclose(f);
	return is;
}
/* 10.11 to 10.15 protect that file: only the extras write or delete it, from an older system on the same laptop. Switching the sizes off
   here would leave its standard size behind, a full size drawn at 3840 x 2160, so Remove only takes the mark away and the extras do the
   rest. 0 = not so here, 1 = nobody takes them away, 2 = Remove can ask for it, 3 = asked for */
static int d7RetStuck(void) {
	int maj = 0, min = 0, none, inst;
	char p[120];
	FILE *f;
	osVer(&maj, &min);
	if (maj != 10 || min < 11 || !gD7PanId[0])
		return 0;
	snprintf(p, sizeof(p), "/Library/Application Support/RetinaSizes/%s.none", gD7PanId);
	none = access(p, 0) == 0;
	snprintf(p, sizeof(p), "/Library/Application Support/RetinaSizes/%s.installer", gD7PanId);
	inst = access(p, 0) == 0;
	if ((!none && !inst) || !(f = d7RetFile()))
		return 0;
	fclose(f);
	return !none ? d7RetStd() * 3 : inst ? 2 : 1;
}
static int d7RetOn(void) {                         /* the script or the extras added sizes for this screen */
	char p[120];
	snprintf(p, sizeof(p), "/Library/Application Support/RetinaSizes/%s.none", gD7PanId);
	if (gD7PanId[0] && access(p, 0) == 0) return 1;
	snprintf(p, sizeof(p), "/Library/Application Support/RetinaSizes/%s.original", gD7PanId);
	return gD7PanId[0] && (access(p, 0) == 0 || d7RetStuck() == 3);
}
/* c24: on macOS 11 and later the 8730G's card runs on the root patches' driver. Only the one of patch image v2 (lp048b) takes
   sizes above the panel's own; with any other, or none, nothing is offered. Not run on the laptop yet, so it says so. */
#define RET_NV "/System/Library/Extensions/NVDAResmanTesla.kext/Contents/MacOS/NVDAResmanTesla"
static int d7RetNew(void) { return liveDarwin() >= 20 && !strncmp(gSys.lap, "a8730g", 6); }
static const char *d7RetGate(void) {
	return d7RetNew() ? "[ \"$(/sbin/md5 -q " RET_NV " 2>/dev/null)\" = 08b4e3c89b7fad0c599fb2f2c8406f68 ] && " : "";
}
static const char *d7RetItem(void) {               /* the last item of the long list, or none */
	return d7RetOn() ? "Remove Retina Sizes\xE2\x80\xA6" : gD7RetT[0] && gD7PanId[0] && !strcmp(gD7RetId, gD7PanId) ?
		d7RetNew() ? "Add Retina Sizes (untested)\xE2\x80\xA6" : "Add Retina Sizes\xE2\x80\xA6" : 0;
}
static const char *d7ShCmd(const char *sh, const char *args) {   /* nothing of the user's environment reaches the script */
	static char cmd[12000];
	size_t o = (size_t)snprintf(cmd, sizeof(cmd), "/usr/bin/env -i PATH=/usr/bin:/bin:/usr/sbin:/sbin /bin/bash -c '");
	for (const char *p = sh; *p; p++) {
		if (o + 100 > sizeof(cmd))
			return 0;                              /* never a script cut short */
		if (*p == '\'') {
			memcpy(cmd + o, "'\\''", 4);
			o += 4;
		} else
			cmd[o++] = *p;
	}
	snprintf(cmd + o, sizeof(cmd) - o, "' %s 2>&1 || true", args);
	return cmd;
}
static const char *d7RetCmd(const char *verb) {
	char a[80];
	snprintf(a, sizeof(a), "retina %s %s", verb, gD7PanId);
	return d7ShCmd(kRetSh, a);
}
#define RET_TXT "Library/Caches/AspireSMC-retina.txt"  /* in the user's home: ioreg can take seconds, so nothing here waits for it */
static double gD7RetAsk;                           /* when that list was asked for, 0: not being read */
static void d7RetLater(int later) {                /* 0 = they can't go */
	char m[300];
	id al = m0(m0(C("NSAlert"), "alloc"), "init");
	setStr(al, "setMessageText:", later ? "The Retina sizes go later" : "The Retina sizes can\xE2\x80\x99t be removed here");
	snprintf(m, sizeof(m), "This version of the system protects them. %s choose %d \xC3\x97 %d%s in Resolution.",
		later ? "They go the next time Install Acer EFI is run for this system from OS X 10.9 or 10.10. Until then," : "To stop using them,", gD7PanW, gD7PanH, gD7RetStd ? " (not Retina)" : "");
	setStr(al, "setInformativeText:", m);
	mGetLong(al, "runModal");
	m0(al, "release");
	note(later ? "The Retina sizes go later." : "Nothing was changed.");
}
static int d7RetSwitch(void) {                     /* 1 = the added sizes were removed */
	char out[700], m[300], *p, *l;
	int on = d7RetOn(), stuck = d7RetStuck();
	if (stuck == 1 || stuck == 3) {
		d7RetLater(stuck == 3);
		return 0;
	}
	const char *cmd = gD7PanId[0] ? d7RetCmd(on ? "off" : "on") : 0;
	if (!cmd)
		return 0;
	int r = efiRoot(cmd, out, sizeof(out));
	if (r == -128)
		note("Retina sizes not changed: no password was given.");
	else if (r == 0 && on && strstr(out, "They go later."))
		d7RetLater(1);
	else if (r == 0 && strstr(out, on ? "are back" : "Added for")) {
		snprintf(m, sizeof(m), on ? "Retina sizes are removed after you log out and in." : "Added. Log out and in to see the sizes the screen takes. %d \xC3\x97 %d stays in the list.", gD7PanW, gD7PanH);
		note(m);
		snprintf(gD7RetGone, sizeof(gD7RetGone), "%s", on ? gD7PanId : "");
		if (on)
			return 1;
		else {                                     /* the line above goes away, and was missed */
			id al = m0(m0(C("NSAlert"), "alloc"), "init");
			setStr(al, "setMessageText:", "Log out and in to see the Retina sizes");
			setStr(al, "setInformativeText:", "They are added. They show in the Resolution list once you have logged in again.");
			mGetLong(al, "runModal");
			m0(al, "release");
		}
	} else {                                       /* its last line is one sentence that says why */
		for (p = l = out; *p; p++)
			if (*p == '\r' || *p == '\n') {
				*p = 0;
				if (p[1] && p[1] != '\r' && p[1] != '\n') l = p + 1;
			}
		snprintf(m, sizeof(m), "Retina sizes not changed. %s", l);
		note(m);
	}
	return 0;
}
/* pickhi1: the 8730G's OpenCore picker at 1x or 2x. The script is Extras' Picker Size 8730G.command; it leaves its answer in PICK_F,
   because the EFI partition is not mounted and the pane never asks for a password only to draw this */
#define PICK_F "/Library/Application Support/Acer5920G/picker-"
static const char kPickSh[] =
	"PB=/usr/libexec/PlistBuddy; OCG=4D1FDA02-38C7-4A6A-9CC6-4BCCA8B30102; DRV=PickerMode-8730G.efi; OLD=OpenCanopy.efi; NEW=OpenCanopy-1600.efi\n"
	"PATH=/usr/bin:/bin:/usr/sbin:/sbin; export PATH\n"
	"STATE=\"/Library/Application Support/Acer5920G/picker-hidpi\"; STATE2=\"${STATE%/*}/picker-look\"\n"
	"HERE=\"\"; case \"$0\" in */*.command) HERE=$(cd \"$(dirname \"$0\")\" && pwd) ;; esac\n"
	"MOUNTED=\"\"; T=\"\"; CFG=\"\"\n"
	"say() { echo \"$*\" >&2; }\n"
	"finish() { trap '' HUP INT TERM; [ -z \"$T\" ] || rm -rf \"${T:?}\"; [ -z \"$MOUNTED\" ] || diskutil unmount \"$EFIDEV\" >/dev/null 2>&1 || { sleep 1; diskutil unmount \"$EFIDEV\" >/dev/null 2>&1; }; exit \"$1\"; }\n"
	"die() { say \"$1\"; echo \"PICKER:result=fail\"; finish 1; }\n"
	"trap 'finish 1' HUP INT TERM\n"
	"keep() { echo \"$2\" > \"$1.new\" 2>/dev/null && chmod 644 \"$1.new\" && mv -f \"$1.new\" \"$1\" || rm -f \"$1.new\"; }\n"
	"answer() {\t# look: 1600 1x hidpi 800 none\n"
	"\tlocal z=1080 h=off\n"
	"\tcase \"$1\" in hidpi) h=on ;; 800) z=800 ;; none) z=none; h=none ;; esac\n"
	"\techo \"PICKER:size=$z\"; echo \"PICKER:hidpi=$h\"; echo \"PICKER:look=$1\"\n"
	"\tmkdir -p \"${STATE%/*}\" 2>/dev/null && { keep \"$STATE\" $h; keep \"$STATE2\" \"$1\"; }\n"
	"}\n"
	"pb() { \"$PB\" -c \"$1\" \"$C\" >/dev/null 2>&1; }\n"
	"get() { \"$PB\" -c \"Print $1\" \"$C\" 2>/dev/null; }\n"
	"\n"
	"V=$1\n"
	"if [ -z \"$V\" ]; then\n"
	"\techo \"Picker size on the Aspire 8730G\"; echo \"  1  Standard (looks like 1600x900)\"; echo \"  2  Small (1920x1080)\"; echo \"  3  Large (HiDPI, double size, slower)\"; echo \"  4  1280x800\"; echo \"  Return  change nothing\"\n"
	"\tprintf \"Your choice: \"; read -r a\n"
	"\tcase \"$a\" in 1) V=1600 ;; 2) V=1x ;; 3) V=hidpi-on ;; 4) V=800 ;; *) echo \"Nothing changed.\"; exit 0 ;; esac\n"
	"fi\n"
	"case \"$V\" in 1080|hidpi-off) W=1600 ;; hidpi-on) W=hidpi ;; status|1600|1x|800) W=$V ;; *) say \"usage: $0 status|1600|1x|hidpi-on|hidpi-off|800\"; exit 2 ;; esac\n"
	"[ \"$(id -u)\" = 0 ] || { say \"This step needs an administrator password.\"; exec sudo /bin/bash \"$0\" \"$V\"; }\n"
	"\n"
	"efis() {\n"
	"\tlocal guid id parent store\n"
	"\tguid=$(nvram \"$OCG:boot-path\" 2>/dev/null | sed -n 's/.*HD([0-9]*,GPT,\\([0-9A-Fa-f-]\\{36\\}\\),.*/\\1/p' | head -1)\n"
	"\tif [ -n \"$guid\" ]; then\n"
	"\t\tfor id in $(diskutil list 2>/dev/null | grep -o 'disk[0-9]*s[0-9]*$'); do\n"
	"\t\t\tdiskutil info \"$id\" 2>/dev/null | grep -i \"Partition UUID: *$guid\" >/dev/null && { echo \"$id\"; break; }\n"
	"\t\tdone\n"
	"\tfi\n"
	"\tstore=$(diskutil info / 2>/dev/null | sed -n 's/^ *APFS Physical Store: *//p' | head -1)\n"
	"\t[ -n \"$store\" ] || store=$(diskutil info / 2>/dev/null | sed -n 's/^ *Device Identifier: *//p' | head -1)\n"
	"\tparent=$(diskutil info \"$store\" 2>/dev/null | sed -n 's/^ *Part of Whole: *//p' | head -1)\n"
	"\t[ -z \"$parent\" ] || diskutil list \"$parent\" 2>/dev/null | awk '/ EFI /{print $NF; exit}'\n"
	"}\n"
	"where() { mount | sed -n \"s|^/dev/$EFIDEV on \\(.*\\) (.*|\\1|p\" | head -1; }\n"
	"L=$(efis); [ -n \"$L\" ] || die \"Could not find the EFI partition this laptop started from.\"\n"
	"SEEN=\"\"\n"
	"for EFIDEV in $L; do\n"
	"\tM=$(where); MOUNTED=\"\"\n"
	"\tif [ -z \"$M\" ]; then diskutil mount \"$EFIDEV\" >/dev/null 2>&1 || continue; MOUNTED=1; M=$(where); fi\n"
	"\tCFG=\"$M/EFI/OC/config.plist\"\n"
	"\tif [ -n \"$M\" ] && [ -f \"$CFG\" ]; then SEEN=1; grep \"$DRV\" \"$CFG\" >/dev/null && break; fi\n"
	"\tCFG=\"\"; [ -z \"$MOUNTED\" ] || diskutil unmount \"$EFIDEV\" >/dev/null 2>&1; MOUNTED=\"\"\n"
	"done\n"
	"if [ -z \"$CFG\" ]; then\n"
	"\t[ -n \"$SEEN\" ] || die \"Could not read EFI/OC/config.plist on the EFI partition.\"\n"
	"\tanswer none; [ \"$V\" = status ] && finish 0; die \"This EFI has no 1920x1080 picker. It is only for the Aspire 8730G.\"\n"
	"fi\n"
	"T=$(mktemp -d /tmp/pickersize.XXXXXX) || die \"No room for a working copy.\"\n"
	"C=\"$T/config.plist\"; cp \"$CFG\" \"$C\" && cmp -s \"$CFG\" \"$C\" || die \"Could not read config.plist.\"\n"
	"\n"
	"I=\"\"; J=\"\"; n=0\n"
	"while p=$(get \":UEFI:Drivers:$n:Path\"); do case \"$p\" in \"$DRV\") I=$n ;; \"$OLD\"|\"$NEW\") [ -n \"$J\" ] || J=$n ;; esac; n=$((n + 1)); done\n"
	"if [ -z \"$I\" ]; then answer none; [ \"$V\" = status ] && finish 0; die \"This EFI has no 1920x1080 picker. It is only for the Aspire 8730G.\"; fi\n"
	"[ -n \"$J\" ] || die \"This EFI does not use the graphical picker. Nothing changed.\"\n"
	"canopy=$(get \":UEFI:Drivers:$J:Path\")\n"
	"now=800\n"
	"if [ \"$(get \":UEFI:Drivers:$I:Enabled\")\" = true ] && [ \"$(get :UEFI:Output:Resolution)\" = 1920x1080 ]; then\n"
	"\tnow=1x; [ \"$(get :UEFI:Output:UIScale)\" = -1 ] && now=hidpi; [ \"$canopy/$now\" = \"$NEW/1x\" ] && now=1600\n"
	"fi\n"
	"[ \"$V\" = status ] && { answer $now; finish 0; }\n"
	"[ \"$V\" = hidpi-off ] && [ $now != hidpi ] && { answer $now; say \"The picker is set to that already.\"; finish 3; }\n"
	"on=true; res=1920x1080; ui=1; can=$OLD; cm=\"Picker at 1920x1080. HiDPI off.\"\n"
	"case \"$W\" in\n"
	"\t1600) can=$NEW ;;\n"
	"\t1x) cm=\"Picker at 1920x1080. Size 1x.\" ;;\n"
	"\thidpi) ui=-1; [ -f \"$M/EFI/OC/Drivers/$NEW\" ] && can=$NEW; cm=\"Picker at 1920x1080. HiDPI on.\" ;;\n"
	"\t800) on=false; res=1280x800; ui=0 ;;\n"
	"esac\n"
	"cm=\"$cm Change: Extras, Picker Size 8730G\"\n"
	"if [ $W = 1600 ] && [ ! -f \"$M/EFI/OC/Drivers/$NEW\" ]; then\t# an EFI from before 1.3\n"
	"\t[ \"$V\" = 1600 ] && die \"This EFI is older and has no standard size picker yet. Install the EFI again first.\"\n"
	"\tW=1x; can=$OLD\n"
	"fi\n"
	"[ -f \"$M/EFI/OC/Drivers/$can\" ] || die \"The picker's file $can is missing on this EFI. Install the EFI again first.\"\n"
	"want=\"$on/$res/$ui/$cm/$can\"\n"
	"state() { echo \"$(get \":UEFI:Drivers:$I:Enabled\")/$(get :UEFI:Output:Resolution)/$(get :UEFI:Output:UIScale)/$(get \":UEFI:Drivers:$I:Comment\")/$(get \":UEFI:Drivers:$J:Path\")\"; }\n"
	"if [ \"$(state)\" = \"$want\" ]; then\n"
	"\tanswer $W; say \"The picker is set to that already.\"; finish 3\n"
	"fi\n"
	"[ -f \"$M/EFI/OC/Drivers/$DRV\" ] || [ $W = 800 ] || die \"The picker's 1920x1080 driver is missing on this EFI. Install the EFI again first.\"\n"
	"pb \"Set :UEFI:Drivers:$I:Enabled $on\" && pb \"Set :UEFI:Output:Resolution $res\" && pb \"Set :UEFI:Output:UIScale $ui\" && pb \"Set :UEFI:Drivers:$I:Comment $cm\" && pb \"Set :UEFI:Drivers:$J:Path $can\" || die \"Could not edit the config. Nothing changed.\"\n"
	"[ \"$(state)\" = \"$want\" ] && plutil -lint \"$C\" >/dev/null 2>&1 || die \"The edited config did not pass its check. Nothing changed.\"\n"
	"for v in \"$HERE/ocvalidate\" \"$HERE/../Utilities/ocvalidate\"; do\n"
	"\t[ -n \"$HERE\" ] && [ -x \"$v\" ] || continue\n"
	"\t\"$v\" \"$C\" >/dev/null 2>&1 || die \"OpenCore's own check refused the edited config. Nothing changed.\"; break\n"
	"done\n"
	"O=\"$M/EFI/OC/config-before-picker.plist\"\n"
	"swap() { cp \"$1\" \"$2.new\" && cmp -s \"$1\" \"$2.new\" && mv -f \"$2.new\" \"$2\" && cmp -s \"$1\" \"$2\"; }     # source, target on the EFI\n"
	"cp \"$CFG\" \"$T/old.plist\" && swap \"$T/old.plist\" \"$O\" || { rm -f \"$O.new\"; die \"No room on the EFI partition for a copy of the old config. Nothing changed.\"; }\n"
	"if ! swap \"$C\" \"$CFG\"; then\n"
	"\trm -f \"$CFG.new\"; cmp -s \"$T/old.plist\" \"$CFG\" || cp \"$T/old.plist\" \"$CFG\"\n"
	"\tcmp -s \"$T/old.plist\" \"$CFG\" && die \"Could not write the new config. The old one is in place.\"\n"
	"\tdie \"Could not write config.plist. Before you restart, copy config-before-picker.plist to config.plist in EFI/OC.\"\n"
	"fi\n"
	"sync; answer $W; echo \"PICKER:result=ok\"; say \"Done. It takes effect at the next start.\"; finish 0\n";
static id gD7Hi[3];
static int d7HiNow(void) {                         /* 0 standard, 1 small, 2 large, 3 1280 x 800, 4 not known yet, 5 this EFI has no such picker */
	static const char *look[] = {"1600", "1x", "hidpi", "800"};
	char b[2][16] = {"", ""};
	if (gPreview)
		return 0;
	for (int i = 0; i < 2; i++) {
		FILE *f = fopen(i ? PICK_F "look" : PICK_F "hidpi", "r");
		if (!f)
			continue;
		if (!fgets(b[i], sizeof(b[i]), f)) b[i][0] = 0;
		fclose(f);
		for (char *p = b[i]; *p; p++) if (*p == '\n') *p = 0;
	}
	if (!strcmp(b[0], "on"))                       /* an older pane writes only this one */
		return 2;
	if (!strcmp(b[0], "none") || !strcmp(b[1], "none"))
		return 5;
	for (int i = 0; i < 4; i++)
		if (i != 2 && !strcmp(b[1], look[i])) return i;
	return !strcmp(b[0], "off") ? 1 : 4;           /* an EFI from before script 1.3: 1920 x 1080 without the standard size */
}
static void d7HiShow(int m) {
	static const char *t[] = {"Standard (1600 x 900)", "Small (1920 x 1080)", "Large (HiDPI)", "Basic (1280 x 800)", "Not checked yet", "Not available"};
	int h = d7HiNow();
	if (!gD7Hi[m])
		return;
	m0(gD7Hi[m], "removeAllItems");
	for (int i = 0; i < 6; i++)
		if (i < 3 || i == h) setStr(gD7Hi[m], "addItemWithTitle:", t[i]);
	mLong(gD7Hi[m], "selectItemAtIndex:", h < 3 ? h : 3);
	setStr(gD7Hi[m], "setToolTip:", h == 5 ? "The start-up files had no such picker when last checked. Pick a size to check again." :
		h == 4 ? "The pane learns this the first time you change it. Works from the next start." :
		"How big OpenCore\xE2\x80\x99s start-up picker looks. It is sharp at every size; Large moves more slowly. Works from the next start.");
}
static void d7Hi(id self, SEL _cmd, id sender) {
	static const char *v[] = {"1600", "1x", "hidpi-on"}, *look[] = {"PICKER:look=1600", "PICKER:look=1x", "PICKER:look=hidpi"},
		*say[] = {"The start-up picker is standard size from the next start.", "The start-up picker is small from the next start.",
			"The start-up picker is large from the next start."};
	char out[900], m[600], a[32], *p, *l;
	long i = sender && (sender == gD7Hi[0] || sender == gD7Hi[1] || sender == gD7Hi[2]) ? mGetLong(sender, "indexOfSelectedItem") : -1;
	if (i < 0 || i > 2)                            /* the fourth item only says how it is now */
		return;
	snprintf(a, sizeof(a), "picker %s", v[i]);
	const char *cmd = gPreview ? 0 : d7ShCmd(kPickSh, a);
	int r = cmd ? efiRoot(cmd, out, sizeof(out)) : -1;
	if (!cmd)
		note("Preview: the start-up picker was not changed.");
	else if (r == -128)
		note("Start-up picker not changed: no password was given.");
	else if (r == 0 && !strstr(out, "result=fail") && (strstr(out, "PICKER:result=ok") || strstr(out, look[i])))
		note(say[i]);
	else {                                         /* the script's last sentence says why */
		for (p = l = out; r == 0 && *p; p++)
			if (*p == '\r' || *p == '\n') {
				*p = 0;
				if (p[1] && p[1] != '\r' && p[1] != '\n' && strncmp(p + 1, "PICKER:", 7)) l = p + 1;
			}
		int fix = r == 0 && strstr(l, "Before you restart") != 0;   /* revc10b: a line that goes away would not do here */
		snprintf(m, sizeof(m), "%s%s", fix ? "" : "Start-up picker not changed. ", r == 0 && strncmp(l, "PICKER:", 7) ? l : "");
		note(m);
		if (fix) {
			id al = m0(m0(C("NSAlert"), "alloc"), "init");
			setStr(al, "setMessageText:", "Repair the start-up files before you restart");
			setStr(al, "setInformativeText:", m);
			mGetLong(al, "runModal");
			m0(al, "release");
		}
	}
	for (int k = 0; k < 3; k++) d7HiShow(k);
}
static void d7ResFill(int m) {
	D7ModesFn all = (D7ModesFn)d7Sym("CGDisplayCopyAllDisplayModes");
	D7ModeSzFn w = (D7ModeSzFn)d7Sym("CGDisplayModeGetWidth"), h = (D7ModeSzFn)d7Sym("CGDisplayModeGetHeight");
	D7ModeSzFn pwf = (D7ModeSzFn)d7Sym("CGDisplayModeGetPixelWidth"), pw = pwf ? pwf : w;   /* sym-ok: 10.8+; without it w stands in, pixels = points */
	D7ModeOkFn ok = (D7ModeOkFn)d7Sym("CGDisplayModeIsUsableForDesktopGUI");
	D7CurModeFn cur = (D7CurModeFn)d7Sym("CGDisplayCopyDisplayMode");
	D7ModeRelFn rel = (D7ModeRelFn)d7Sym("CGDisplayModeRelease");
	D7ModeHzFn hz = (D7ModeHzFn)d7Sym("CGDisplayModeGetRefreshRate");
	D7ModeEncFn enc = (D7ModeEncFn)d7Sym("CGDisplayModeCopyPixelEncoding");
	unsigned d = d7ResDisplay();
	gD7ResFor[m] = d;
	gD7ModeN[m] = 0;
	if (!gD7Res[m])
		return;
	m0(gD7Res[m], "removeAllItems");
	if (!all || !w || !h || !pw || !ok || !cur || !rel || !hz || !d) {   /* sym-ok: every pointer tested here */
		setStr(gD7Res[m], "addItemWithTitle:", "Default for display");
		mBool(gD7Res[m], "setEnabled:", 0);
		return;
	}
	if (gD7Modes && gD7ModesDid != d) {
		CFRelease(gD7Modes);
		gD7Modes = 0;
	}
	gD7ModesDid = d;
	if (!gD7Modes) {                               /* 10.8+: the not sharp ones of a Retina screen too, for Advanced… */
		id *key = (id *)d7Sym("kCGDisplayShowDuplicateLowResolutionModes");
		id opt = key && *key ? m2(C("NSDictionary"), "dictionaryWithObject:forKey:", ((id (*)(id, SEL, BOOL))objc_msgSend)(C("NSNumber"), S("numberWithBool:"), 1), *key) : 0;
		gD7Modes = all(d, (CFDictionaryRef)opt);
	}
	const void *now = cur(d);
	D7Mode r[D7_RES], c = {0, 0, 0, 0, 0, 0};
	if (now) {
		c.w = (int)w(now); c.h = (int)h(now); c.pw = (int)pw(now); c.hz = (int)(hz(now) + 0.5);
		rel(now);
	}
	int n = 0, nw = 0, nh = 0, bi = 0, sel = -1, more = 0, hi = 0;
	CFIndex cnt = gD7Modes ? d7ArrCount(gD7Modes) : 0;
	for (CFIndex i = 0; i < cnt; i++) {
		const void *md = d7ArrAt(gD7Modes, i);
		if (!ok(md))
			continue;
		CFStringRef e = enc ? enc(md) : 0;         /* sym-ok: tested; old systems list 8 and 16 bit modes too: "PPPPPPPP", */
		long bits = e ? mGetLong((id)e, "length") : 32;   /* "-RRRRRGGGGGBBBBB"; millions of colours have 32 characters or more */
		if (e) CFRelease(e);
		if (bits < 32)
			continue;
		D7Mode x = {(int)i, (int)w(md), (int)h(md), (int)pw(md), (int)(hz(md) + 0.5), 0};
		if (x.pw == x.w && x.w > nw && x.w != 4096) {   /* the panel's own pixels: the largest one-to-one size (4096 is a */
			nw = x.w; nh = x.h;                    /* television's second 4K format) */
		}
		hi |= x.pw > x.w;
		int j = 0;                                 /* one item per size and sharpness, at the rate in use if it has it */
		while (j < n && !(r[j].w == x.w && r[j].h == x.h && (r[j].pw > r[j].w) == (x.pw > x.w))) j++;
		if (j == n && n < D7_RES - 6)              /* room for the separators, Advanced… and Retina Sizes… */
			r[n++] = x;
		else if (j < n && r[j].hz != c.hz && (x.hz == c.hz || x.hz > r[j].hz))
			r[j] = x;
	}
	for (int i = 0; i < gD7DispN && i < 4; i++)
		if (gD7Scr[i].did == d) bi = gD7Scr[i].builtin;
	int a = 0, b = 0, own = d7Panel(d, &a, &b), has = 0, turn = 0;
	for (int i = 0; own && i < n; i++)
		if (r[i].pw == r[i].w) {
			has |= r[i].w == a && r[i].h == b;
			turn |= r[i].w == b && r[i].h == a;    /* a screen on its side */
		}
	if (!has && turn) {
		int x = a;
		a = b;
		b = x;
		has = 1;
	}
	int on = own && (d7RetOn() || !strcmp(gD7RetGone, gD7PanId) ||
		(has && bi && a < nw && nw <= (a == 1920 ? 3840 : 3360)));   /* a size larger than the panel can be listed: the script's largest */
	if (has && (on || (a < b ? a : b) >= 2000)) {   /* a 4K screen: macOS lists 5120 and 6720 wide ones too */
		nw = a;
		nh = b;
	} else if (!has || nw != a || nh != b)     /* a television whose first timing is a small one: not offered */
		if (!on) gD7PanId[0] = 0;
	gD7RetStd = 0;
	for (int i = 0; on && i < n; i++)
		if (r[i].pw > r[i].w && r[i].w == nw && r[i].h == nh) gD7RetStd = d7RetOn() && d7RetStd();
	gD7PanW = nw;
	gD7PanH = nh;
	int retina = hi && ((nw < nh ? nw : nh) >= 2000 || (bi && nw >= 2304));   /* 2304: the 12-inch MacBook; the short side: not an ultrawide */
	if (on) retina = 0;                            /* the added ones don't make it a Retina screen: the full size stays */
	d7ResMain(r, n, nw, nh, retina);
	if (retina) gD7PanId[0] = 0;
	for (int i = 0; has && on && i < n; i++)   /* Retina sizes that were added: main ones too */
		if (r[i].pw > r[i].w && r[i].w * 2 >= nw && r[i].w <= nw && d7ResShape(&r[i], nw, nh)) r[i].main = 1;
	char t[64];
	for (int part = 0; part < 3; part++) {         /* the main sizes, the one in use if it isn't one of them, the others */
		if (part == 2 && !gD7ResAll)
			break;
		for (int first = 1;; first = 0) {          /* by width, smallest first */
			int b = -1, bin = 0;
			for (int i = 0; i < n; i++) {
				int in = r[i].w == c.w && r[i].h == c.h && (r[i].pw > r[i].w) == (c.pw > c.w);
				if (r[i].main >= 0 && (r[i].main ? 0 : in ? 1 : 2) == part && (b < 0 || r[i].w < r[b].w || (r[i].w == r[b].w && (r[i].h < r[b].h || (r[i].h == r[b].h && r[i].pw < r[b].pw)))))
					b = i, bin = in;
			}
			if (b < 0)
				break;
			if (first && part && gD7ModeN[m])
				d7ResItem(m, 0, -1);
			if (bin)
				sel = gD7ModeN[m];
			d7ResName(t, sizeof(t), &r[b], nw, nh, retina);
			d7ResItem(m, t, r[b].idx);
			r[b].main = -1;                        /* listed */
		}
	}
	for (int i = 0; i < n; i++)
		more |= r[i].main >= 0;
	if (more || gD7ResAll) {
		d7ResItem(m, 0, -1);
		d7ResItem(m, gD7ResAll ? "Main Sizes Only" : "Advanced\xE2\x80\xA6", -2);
		if (gD7ResAll && d7RetItem()) d7ResItem(m, d7RetItem(), -3);
	}
	if (sel >= 0 || now)                           /* -1: the size in use is not in the list, so none is shown as picked */
		mLong(gD7Res[m], "selectItemAtIndex:", sel);
	mBool(gD7Res[m], "setEnabled:", gD7ModeN[m] > 1 && !gPreview);
}
extern void syslog(int, const char *, ...);
static id gD7Keep, gD7KeepMsg;
static const void *gD7Old;
static unsigned gD7KeepDid;
static int gD7KeepSheet;                           /* the question was opened as a sheet */
static double gD7KeepAt;                           /* 0 = no question open */
static void d7KeepText(void) {
	char t[120];
	double left = gD7KeepAt - CFAbsoluteTimeGetCurrent();
	snprintf(t, sizeof(t), "The screen goes back to how it was in %d second%s.", left > 1.5 ? (int)(left + 0.5) : 1, left > 1.5 ? "s" : "");
	setStr(gD7KeepMsg, "setStringValue:", t);
}
static int d7ModeIs(const void *a, const void *b) {   /* the same size and sharpness */
	static const char *const q[3] = {"CGDisplayModeGetWidth", "CGDisplayModeGetHeight", "CGDisplayModeGetPixelWidth"};
	for (int i = 0; i < 3; i++) {
		D7ModeSzFn g = (D7ModeSzFn)d7Sym(q[i]);    /* sym-ok: tested; the third is 10.8+ */
		if (g && g(a) != g(b))
			return 0;
	}
	return 1;
}
/* keep17: the size is stored as Displays settings does it, right when it is picked. CGDisplaySetDisplayMode alone lasts only
   until System Preferences quits, and storing the size already in use later may store nothing. 0 = done */
static int gD7How;                                 /* how the last one was stored: 2 for good, 1 until logout, 0 until this window closes */
static int d7ModeSet(unsigned did, const void *mode) {
	D7BeginFn begin = (D7BeginFn)d7Sym("CGBeginDisplayConfiguration");
	D7DoneFn done = (D7DoneFn)d7Sym("CGCompleteDisplayConfiguration");
	int (*conf)(void *, unsigned, const void *, CFDictionaryRef) =
		(int (*)(void *, unsigned, const void *, CFDictionaryRef))d7Sym("CGConfigureDisplayWithDisplayMode");
	D7SetModeFn set = (D7SetModeFn)d7Sym("CGDisplaySetDisplayMode");
	int e = -1;
	for (int how = 2; how > 0 && e && begin && done && conf; how--) {   /* 2 = kCGConfigurePermanently, 1 = until logout */
		void *cfg = 0;
		if (begin(&cfg) || !cfg)                   /* sym-ok: every pointer tested */
			break;
		int c = conf(cfg, did, mode, 0);
		e = done(cfg, c ? 0 : how);                /* 0 closes an empty one */
		if (c) e = c;
		gD7How = e ? 0 : how;
		syslog(5, "AspireSMC: screen size stored (%d) = %d", how, e);
	}
	if (e && set) {
		e = set(did, mode, 0);                     /* sym-ok: tested */
		syslog(5, "AspireSMC: screen size set for now = %d", e);
	}
	return e;
}
static int gD7KeepSeen;                            /* the question was on screen */
static void d7KeepDone(int keep) {
	if (gD7KeepAt <= 0)
		return;
	gD7KeepAt = 0;
	syslog(5, "AspireSMC: screen size question: %s", keep ? "kept" : "back");
	if (keep)
		note(gD7How == 2 ? "The new screen size is kept." : gD7How ? "The new screen size is kept until you log out." :
			"The system did not store this size: it lasts until this window closes.");
	else {
		int e = d7ModeSet(gD7KeepDid, gD7Old);
		D7CurModeFn cur = (D7CurModeFn)d7Sym("CGDisplayCopyDisplayMode");
		const void *n = e && cur ? cur(gD7KeepDid) : 0;   /* sym-ok: tested */
		if (n) {
			if (d7ModeIs(n, gD7Old)) e = 0;
			CFRelease(n);
		}
		note(e ? "The old size could not be set. Pick it in the list, or in Displays settings." : "The screen is back to how it was.");
	}
	CFRelease(gD7Old);
	gD7Old = 0;
	if (gD7KeepSheet)
		m1(m0(C("NSApplication"), "sharedApplication"), "endSheet:", gD7Keep);
	gD7KeepSheet = 0;
	m1(gD7Keep, "orderOut:", (id)0);
	d7Refresh(1);
	for (int m = 0; m < 3; m++)
		d7ResFill(m);
}
static void d7Keep(id self, SEL _cmd, id sender) { d7KeepDone(1); }
static void d7KeepLater(void) {
	((void (*)(id, SEL, SEL, id, double))objc_msgSend)(gSelf, S("performSelector:withObject:afterDelay:"), S("d7Back:"), (id)0, 1.0);
}
static void d7Back(id self, SEL _cmd, id sender) {   /* the button, Escape and Return; no sender: once a second while the question is open */
	if (!sender && gD7KeepAt <= 0)
		return;
	if (!sender && gD7KeepAt - CFAbsoluteTimeGetCurrent() > 0.5) {
		d7KeepLater();                             /* first: whatever goes wrong below, the old size comes back in time */
		d7KeepText();
		if (gD7Keep && ((BOOL (*)(id, SEL))objc_msgSend)(gD7Keep, S("isVisible"))) gD7KeepSeen = 1;
		id win = gMain ? m0(gMain, "window") : 0;
		if (gD7Keep && !((BOOL (*)(id, SEL))objc_msgSend)(gD7Keep, S("isVisible")) &&   /* keep12: the sheet did not come up */
			(!win || ((BOOL (*)(id, SEL))objc_msgSend)(win, S("isVisible")))) {   /* not while the application is hidden */
			syslog(5, "AspireSMC: screen size question not on screen, shown as a window");
			m0(gD7Keep, "center");
			m1(gD7Keep, "makeKeyAndOrderFront:", (id)0);
		}
		return;
	}
	d7KeepDone(!sender && !gD7KeepSeen);          /* keep17: a question nobody could see takes nothing away */
}
static void d7KeepTick(void) {                     /* refresh, 2 s */
	if (gD7KeepAt <= 0)
		return;
	if (CFAbsoluteTimeGetCurrent() >= gD7KeepAt) d7Back(gSelf, 0, 0);
	else d7KeepText();
}
static void d7KeepOpen(void) {
	if (!gD7Keep) {
		const CGFloat W = 420, H = 128;
		id v = flipView(R(0, 0, W, H));
		uiCtlCompact(v);                           /* r1 (pane-new#3) */
		label(v, R(20, 18, W - 40, 18), "Keep this screen size?", 13.0, 1, uiTextColor(), 0);
		gD7KeepMsg = keep(label(v, R(20, 44, W - 40, 17), "", 11.0, 0, uiTextColor(), 0));
		id b = button(v, R(W - 232, H - 46, 106, 28), "Go Back", "d7Back:", 0);
		setStr(b, "setToolTip:", "Puts the screen back as it was. This also happens by itself after 15 seconds.");
		setStr(b, "setKeyEquivalent:", "\r");
		escTwin(v, b);
		setStr(button(v, R(W - 122, H - 46, 106, 28), "Keep", "d7Keep:", 0), "setToolTip:", "Uses the new size from now on.");
		id s = ((id (*)(id, SEL, NSRect, unsigned long, unsigned long, BOOL))objc_msgSend)(m0(C("NSPanel"), "alloc"),
			S("initWithContentRect:styleMask:backing:defer:"), R(0, 0, W, H), 1UL, 2UL, 1);
		mBool(s, "setReleasedWhenClosed:", 0);
		setStr(s, "setTitle:", "Keep this screen size?");
		m1(s, "setContentView:", v);
		m0(v, "release");
		gD7Keep = s;                               /* +1 from alloc: kept */
	}
	d7KeepText();
	id win = gMain ? m0(gMain, "window") : 0;
	gD7KeepSheet = win != 0;
	if (win)
		((void (*)(id, SEL, id, id, id, SEL, void *))objc_msgSend)(m0(C("NSApplication"), "sharedApplication"),
			S("beginSheet:modalForWindow:modalDelegate:didEndSelector:contextInfo:"), gD7Keep, win, (id)0, (SEL)0, (void *)0);
	else {
		m0(gD7Keep, "center");
		m1(gD7Keep, "makeKeyAndOrderFront:", (id)0);
	}
}
static int d7ResTry(const void *mode) {            /* 0 = set, and the question is open */
	D7CurModeFn cur = (D7CurModeFn)d7Sym("CGDisplayCopyDisplayMode");
	if (!cur || !mode || gD7KeepAt > 0)    /* sym-ok: tested */
		return -1;
	gD7KeepDid = d7ResDisplay();
	gD7Old = cur(gD7KeepDid);
	if (!gD7Old)
		return -1;
	int e = d7ModeSet(gD7KeepDid, mode), got = e == 0;
	const void *n = e ? cur(gD7KeepDid) : 0;
	if (n) {
		got = !d7ModeIs(n, gD7Old);              /* also when the system chose a slightly different one */
		CFRelease(n);
	}
	syslog(5, "AspireSMC: screen size set = %d, on screen %d", e, got);
	if (!got) {
		CFRelease(gD7Old);
		gD7Old = 0;
		return -1;
	}
	gD7KeepSeen = 0;
	gD7KeepAt = CFAbsoluteTimeGetCurrent() + D7_KEEP;
	d7KeepLater();
	d7KeepOpen();
	return 0;
}
static void d7ResPick(id self, SEL _cmd, id sender) {
	int m = (int)(gU - gUIs);
	if (!sender || !responds(sender, "indexOfSelectedItem")) return;
	long k = mGetLong(sender, "indexOfSelectedItem");
	if (!gD7Modes || gD7ResFor[m] != gD7ModesDid || k < 0 || k >= gD7ModeN[m])
		return;
	int i = gD7ModeIdx[m][k];
	int ask = 0;                                   /* read which sizes the driver takes */
	if (i == -2) {                                 /* Advanced… / Main Sizes Only: the same list, longer or shorter */
		gD7ResAll = !gD7ResAll;
		note(gD7ResAll ? "Open Resolution again: every size is listed now. Low resolution ones look blurry." : "");
		ask = gD7ResAll;
	} else if (i == -3) {
		ask = d7RetSwitch();                       /* removed: "Add Retina Sizes" comes back (8730G, 25 Dec) */
	} else if (i >= 0 && d7ResTry(d7ArrAt(gD7Modes, i)))
		note("That size could not be set.");
	if (ask) {
		int maj = 0, min = 0;
		const char *cmd;
		static char run[12300];
		FILE *f;
		osVer(&maj, &min);
		if (!gPreview && !gD7RetAsk && gD7PanId[0] && !d7RetOn() && (maj >= 11 || (maj == 10 && min >= 8 && min <= 10)) && (cmd = d7RetCmd("list")) != 0) {
			gD7RetT[0] = 0;
			snprintf(gD7RetId, sizeof(gD7RetId), "%s", gD7PanId);
			snprintf(run, sizeof(run), "f=\"$HOME/" RET_TXT "\"; /bin/rm -f \"$f\"; ( %s{ %s; } > \"$f.part\" 2>/dev/null; /bin/mv -f \"$f.part\" \"$f\" ) > /dev/null 2>&1 &", d7RetGate(), cmd);
			if ((f = popen(run, "r")) != 0) {      /* reads ioreg, changes nothing; d7RetTick takes the answer */
				pclose(f);
				gD7RetAsk = CFAbsoluteTimeGetCurrent();
			}
		}
	}
	d7Refresh(1);
	d7ResFill(m);
}
static int d7Showing(int m) {                      /* the Displays or USB page is on screen in this view */
	for (int p = 0; p < 2; p++) {
		id v = gD7Page[m][p];
		if (!v || !m0(v, "window"))
			continue;
		BOOL h = responds(v, "isHiddenOrHasHiddenAncestor") ? ((BOOL (*)(id, SEL))objc_msgSend)(v, S("isHiddenOrHasHiddenAncestor")) :
			((BOOL (*)(id, SEL))objc_msgSend)(v, S("isHidden"));   /* sel-ok: 10.4 has only isHidden */
		if (!h)
			return 1;
	}
	return 0;
}
static void d7RetTick(void) {                      /* from refresh: the list that Advanced… asked for, once it is there */
	char l[300], w[24], t[200];
	const char *h = getenv("HOME");
	int in = 0, a, b;
	FILE *f;
	if (!gD7RetAsk || gD7KeepAt > 0)
		return;
	snprintf(l, sizeof(l), "%s/" RET_TXT, h ? h : "");
	if (!(f = fopen(l, "r"))) {
		if (CFAbsoluteTimeGetCurrent() - gD7RetAsk > 60.0) gD7RetAsk = 0;
		return;
	}
	snprintf(w, sizeof(w), "%s:", gD7RetId);
	while (fgets(l, sizeof(l), f)) {
		if (!strncmp(l, "Display ", 8))
			in = !strncmp(l + 8, w, strlen(w));
		else if (in && strstr(l, ": yes") && sscanf(l, " %dx%d", &a, &b) == 2 && a >= 960)   /* half of a small panel is no use */
			snprintf(gD7RetT + strlen(gD7RetT), sizeof(gD7RetT) - strlen(gD7RetT), "%s%d", gD7RetT[0] ? ", " : "", a);
	}
	fclose(f);
	gD7RetAsk = 0;
	if (!gD7ResAll || !gD7RetT[0] || strcmp(gD7RetId, gD7PanId))
		return;                                    /* the list is short again, or another screen now */
	for (int m = 0; m < 3; m++)
		if (gD7Res[m]) d7ResFill(m);
	snprintf(t, sizeof(t), "Open Resolution again: every size is listed. The last item adds Retina sizes (%s wide).%s", gD7RetT,
		d7RetNew() ? " They are untested on this macOS." : "");
	note(t);
}
static void d7UsbFill(int m) {                     /* only what changed: a tool tip that shows stays */
	static D7Line t[D7_ULINE];
	if (!gD7UsbN[m][0])
		return;
	d7UsbLines(t, m == 2);
	for (int i = 0; i < D7_ULINE; i++) {
		D7Line *w = &gD7UsbT[m][i];
		if (w->head == t[i].head && !strcmp(w->name, t[i].name) && !strcmp(w->det, t[i].det) && !strcmp(w->tip, t[i].tip))
			continue;
		if (w->head != t[i].head)
			m1(gD7UsbN[m][i], "setFont:", mFloat(C("NSFont"), t[i].head ? "boldSystemFontOfSize:" : "systemFontOfSize:", 11.0));
		*w = t[i];
		setStr(gD7UsbN[m][i], "setStringValue:", w->name);
		setStr(gD7UsbD[m][i], "setStringValue:", w->det);
		setStr(gD7UsbN[m][i], "setToolTip:", w->tip);
	}
}
static void d7Refresh(int force) {
	double now = CFAbsoluteTimeGetCurrent();
	if (!force && now - gD7At < 3.0 && now >= gD7At)
		return;
	int any = 0;
	for (int m = 0; m < 3; m++)
		any |= force ? gD7Page[m][0] != 0 || gD7Page[m][1] != 0 : d7Showing(m);
	if (!any)
		return;
	gD7At = now;
	d7UsbList();
	d7DispList();
	int mir = gD7DispN > 1 && d7Mirrored();
	for (int m = 0; m < 3; m++) {
		d7UsbFill(m);
		setStr(gD7DispL[m], "setStringValue:", gD7Disp);
		d7Tiles(m);
		if (gD7Res[m] && gD7KeepAt <= 0 && gD7ResFor[m] != d7ResDisplay())   /* c9: another screen now */
			d7ResFill(m);
		if (gD7Mirror[m]) {
			mLong(gD7Mirror[m], "setState:", mir); /* sel-ok: a check box or switch from check(), a pop-up or a slider: NSControl setState:/setEnabled: are 10.0 */
			mBool(gD7Mirror[m], "setEnabled:", gD7DispN > 1 && !gPreview); /* sel-ok: a check box or switch from check(), a pop-up or a slider: NSControl setState:/setEnabled: are 10.0 */
		}
	}
}
static void ddcPaneRefresh(void);                 /* ddc1: pane_ddc.inc */
static void ddcCard(id v);
static void ddcSwitch(id v, NSRect r, int m);     /* c7b */
static void dev7mRefresh(void) {                   /* from refresh: the Displays page's brightness, the lists */
	ddcPaneRefresh();                              /* ddc1 */
	d7KeepTick();                                  /* c9 */
	d7RetTick();
	int m = (int)(gU - gUIs);
	if (gD7Bright[m] && gBright && gD7Bright[m] != gBright) {
		mBool(gD7Bright[m], "setEnabled:", !na(gR.bright));
		if (!na(gR.bright) && CFAbsoluteTimeGetCurrent() >= gBrightHold)
			mDouble(gD7Bright[m], "setDoubleValue:", (double)gR.bright);
	}
	d7Refresh(0);
}
static void d7Run(const char *cmd) {
	FILE *f = popen(cmd, "r");
	if (!f)
		return;
	char b[256];
	while (fgets(b, sizeof(b), f))
		;
	pclose(f);
}
static void d7Eject(id self, SEL _cmd, id sender) {
	if (gPreview) { note("Preview: nothing was ejected."); return; }
	/* ui7m-b3: never another system's disk (a mounted volume with a macOS system on it): those stay mounted */
	FILE *f = popen("k=0; c=0; for d in $(/usr/sbin/diskutil list 2>/dev/null | /usr/bin/awk '/^\\/dev\\/disk.*external/{print $1}'); do "
		"c=$((c+1)); n=${d#/dev/}; sys=0; /sbin/mount | /usr/bin/awk -v n=\"/dev/${n}s\" 'index($1,n)==1{sub(/^[^ ]+ on /,\"\"); "
		"sub(/ [(][^(]*[)]$/,\"\"); print}' | while read -r m; do [ -f \"$m/System/Library/CoreServices/SystemVersion.plist\" ] "
		"&& echo s; done | /usr/bin/grep -q s && sys=1; "
		"if [ $sys = 1 ]; then k=$((k+1)); else /usr/sbin/diskutil eject \"$d\" >/dev/null 2>&1; fi; done; echo $k $c", "r");
	char kb[32] = "0";
	if (f) {
		if (!fgets(kb, sizeof(kb), f))
			kb[0] = '0';
		pclose(f);
	}
	int kept = 0, found = 0;                       /* r1: before 10.11 diskutil's list doesn't say which disks are external */
	sscanf(kb, "%d %d", &kept, &found);
	note(!found ? liveDarwin() < 15 ? "Nothing was ejected. Eject USB disks in the Finder." : "No USB disk to eject." :
		kept > 0 ? "USB disks and SD cards were ejected. Disks with another macOS system on them stay connected." :
		"USB disks were ejected. They can be unplugged now.");
	d7Refresh(1);
}
static void d7Report(id self, SEL _cmd, id sender) {
	d7Run("/usr/bin/open -b com.apple.SystemProfiler 2>/dev/null || /usr/bin/open '/Applications/Utilities/System Profiler.app'");
}
static void d7RefreshT(id self, SEL _cmd, id sender) { d7Refresh(1); note("Read again."); }
static void d7Settings(id self, SEL _cmd, id sender) {
	openUrlStr(paneDarwin() >= 22 ? "x-apple.systempreferences:com.apple.Displays-Settings.extension" :
		"x-apple.systempreferences:com.apple.preference.displays");
}
static void d7Detect(id self, SEL _cmd, id sender) {   /* Detect Displays (moved here, owner 17 Dec): what macOS's button does */
	D7ProbeFn probe = (D7ProbeFn)d7Sym("IOServiceRequestProbe");
	io_object_t it = 0, o;
	int n = 0;
	if (probe && !IOServiceGetMatchingServices(0, (CFDictionaryRef)IOServiceMatching("IOFramebuffer"), &it) && it) {   /* sym-ok: probe tested */
		while ((o = IOIteratorNext(it))) {
			if (!gPreview && !probe(o, 0x400))     /* kIOFBUserRequestProbe */
				n++;
			IOObjectRelease(o);
		}
		IOObjectRelease(it);
	}
	note(gPreview ? "Preview: screens were not looked for." : n ? "Looked for screens on every port." : "Screens could not be looked for here. Displays settings can.");
	d7Refresh(1);
}
static void d7Mirror(id self, SEL _cmd, id sender) {
	D7BeginFn begin = (D7BeginFn)d7Sym("CGBeginDisplayConfiguration");
	D7MirFn mir = (D7MirFn)d7Sym("CGConfigureDisplayMirrorOfDisplay");
	D7DoneFn done = (D7DoneFn)d7Sym("CGCompleteDisplayConfiguration");
	D7ListFn list = (D7ListFn)d7Sym("CGGetOnlineDisplayList");
	D7MainFn mainId = (D7MainFn)d7Sym("CGMainDisplayID");
	unsigned ids[8], n = 0;
	void *cfg = 0;
	if (gPreview || !sender || !begin || !mir || !done || !list || !mainId || list(8, ids, &n) || n < 2 || begin(&cfg) || !cfg) {   /* sym-ok: tested */
		note("Mirroring could not be changed here. Displays settings can do it.");
		d7Refresh(1);
		return;
	}
	int on = mGetLong(sender, "state") != 0;
	unsigned main = mainId();
	for (unsigned i = 0; i < n; i++)
		if (ids[i] != main)
			mir(cfg, ids[i], on ? main : 0);
	done(cfg, 2);                                  /* keep17: kCGConfigurePermanently, as Displays settings does */
	note(on ? "The screens show the same picture now." : "Each screen has its own desktop now.");
	d7Refresh(1);
}

/* ---- the pages ---- */
static void tabUSB(id v) {
	int m = (int)(gU - gUIs);
	gD7Page[m][1] = v;
	CGFloat y = section(v, COL_L, 6, "USB Devices", MON_ICON_PLUG);
	memset(gD7UsbT[m], 0, sizeof(gD7UsbT[m]));
	for (int i = 0; i < D7_ULINE; i++) {           /* the name gives way (…) before the detail does */
		CGFloat w = m == 2 ? 118 : 92;
		gD7UsbN[m][i] = keep(label(v, R(COL_L - 2, y + 2 + i * 17, COL_W + 4 - w, 16), "", 11.0, 0, uiTextColor(), 0));
		gD7UsbD[m][i] = keep(label(v, R(COL_L + COL_W + 2 - w, y + 2 + i * 17, w, 16), "", 11.0, 0, uiSecondaryColor(), 1));
	}
	endCard(v, y + 234);
	CGFloat yr = section(v, COL_R, 6, "USB Tools", PI_WRENCH);
	setStr(button(v, R(COL_R - 4, yr + 2, COL_W + 8, 26), "Eject USB Disks", "d7Eject:", 0), "setToolTip:",
		"Ejects USB drives and SD cards so you can unplug them. Disks with Mac OS X on them stay.");
	yr += 32;
	setStr(button(v, R(COL_R - 4, yr + 2, COL_W + 8, 26), paneDarwin() < 11 ? "System Profiler\xE2\x80\xA6" : "System Information\xE2\x80\xA6", "d7Report:", 0), "setToolTip:",
		"Lists every USB port and device in full, under USB.");
	yr += 32;
	if (DBG) {                                     /* r1: the list reads itself */
		setStr(button(v, R(COL_R - 4, yr + 2, COL_W + 8, 26), "Read Again", "d7RefreshT:", 0), "setToolTip:", "Reads the USB list now instead of waiting for the next 3-second read.");
		yr += 34;
	}
	wrapped(v, R(COL_R - 2, yr, COL_W + 4, 46), "\xE2\x94\x94 marks a device plugged into the hub above it.");
	endCard(v, yr + 48);
	d7Refresh(1);
}
static void tabDisplays(id v) {                    /* laid out like the running macOS's Displays (NATIVE-PANES.md) */
	int m = (int)(gU - gUIs);
	gD7Page[m][0] = v;
	int e2 = paneDarwin() < 22;                    /* before macOS 13: one display picture, controls beside it */
	gD7Max = e2 ? 1 : 4;
	CGFloat x0 = COL_L, w0 = e2 ? COL_W : COL_R + COL_W - COL_L;
	CGFloat y = section(v, COL_L, 6, e2 ? "Display" : "Displays", MON_ICON_DISPLAY);
	gD7X0 = x0, gD7W = w0;
	for (int i = 0; i < 4; i++) {
		gD7Img[m][i] = keep(mRect(m0(C("NSImageView"), "alloc"), "initWithFrame:", R(x0 + i * 150 + 15, y + 4, 120, 80)));
		mLong(gD7Img[m][i], "setImageScaling:", C("NSAnimationContext") ? 3 : 0);   /* tiger32: 10.4 has no 3 */
		m1(v, "addSubview:", gD7Img[m][i]);
		m0(gD7Img[m][i], "release");
		gD7Name[m][i] = keep(label(v, R(x0 + i * 150, y + 88, 150, 17), "", 12.0, 1, uiTextColor(), 2));
		gD7Sub[m][i] = keep(label(v, R(x0 + i * 150, y + 104, 150, 16), "", 11.0, 0, uiSecondaryColor(), 2));
		{                                          /* r1 */
			id part[3] = {gD7Img[m][i], gD7Name[m][i], gD7Sub[m][i]};
			for (int k = 0; k < 3; k++)
				setStr(part[k], "setToolTip:", "The screen\xE2\x80\x99s name and the size of its desktop.");
		}
		gD7Kind[m][i] = -1;
		if (i && e2) {                             /* one picture before 13; the other tiles stay hidden */
			hide(gD7Img[m][i], 1); hide(gD7Name[m][i], 1); hide(gD7Sub[m][i], 1);
		}
	}
	y += 124;
	gCardW = w0;                                   /* 13+: the tiles card spans both columns */
	endCard(v, y);
	CGFloat xc = e2 ? COL_R : COL_L, yc = e2 ? 6 : y + 10;
	CGFloat yb = section(v, xc, yc, "Built-in Display", MON_ICON_DISPLAY);
	{                                              /* the Power page's brightness slider, kept in step by refresh */
		id keepB = gBright, kp[3] = {gU->brightPart[0], gU->brightPart[1], gU->brightPart[2]}, kw = gU->brightWhy;
		yb = brightRow(v, xc, yb);
		gD7Bright[m] = gBright;
		hide(gU->brightWhy, 1);
		gBright = keepB;
		for (int i = 0; i < 3; i++) gU->brightPart[i] = kp[i];
		gU->brightWhy = kw;
	}
	gD7Res[m] = 0;
	if (d7Sym("CGDisplayCopyAllDisplayModes")) {   /* tiger32: 10.4 and 10.5 have no such list, so no empty row either */
		gD7Res[m] = popupRow(v, xc, yb, paneDarwin() < 11 ? "Resolutions" : "Resolution", 0, 0, "d7ResPick:", 0);   /* 10.6 said Resolutions */
		setStr(gD7Res[m], "setToolTip:", "Bigger numbers fit more on the screen; smaller ones make everything larger.");
		yb += 30;
	}
	gD7Hi[m] = 0;
	if (!strncmp(gSys.lap, "a8730g", 6) && paneDarwin() >= 10) {   /* pickhi1; revc10b: always there, a click looks again */
		gD7Hi[m] = keep(popupRow(v, xc, yb, "Start-up picker", 0, 0, "d7Hi:", 0));
		d7HiShow(m);
		yb += 30;
	}
	setStr(button(v, R(xc - 4, yb + 2, 80, 26), paneDarwin() >= 22 ? "Displays Settings\xE2\x80\xA6" : "Displays Preferences\xE2\x80\xA6",
		"d7Settings:", 0), "setToolTip:", "Arrangement, colour and refresh rate are set there.");
	yb += 34;
	if (DBG) {
		yb = section(v, xc, yb + 4, "Screens", MON_ICON_DISPLAY);
		gD7DispL[m] = keep(wrapped(v, R(xc - 2, yb, COL_W + 4, 60), DASH));
		setStr(gD7DispL[m], "setToolTip:", "Every screen the system reports, with its desktop size in points.");
		yb += 62;
	}
	endCard(v, yb);
	int under = e2 && !DBG;                        /* r1: before 13 the right column is the shorter one, but not with Debug's Screens in it */
	CGFloat xm = e2 && !under ? COL_L : COL_R, ym = under ? yb + 10 : y + 10;
	CGFloat yr = section(v, xm, ym, "More Displays", MON_ICON_DISPLAY);
	int side = paneDarwin() < 19;                  /* tiger32: Mirror is hidden with one screen, so it sits beside the button */
	if (side)
		setStr(button(v, R(xm - 4, yr + 2, 80, 26), "Detect Displays", "d7Detect:", 0), "setToolTip:",
			"Looks again for a screen you just plugged in, like replugging its cable.");
	gD7Mirror[m] = keep(check(v, side ? R(xm + 136, yr + 6, COL_W - 138, 18) : R(xm - 2, yr + 2, COL_W, 18), paneDarwin() < 22 ? "Mirror Displays" : "Mirror the screens", "d7Mirror:", 0)   /* Apple's own words 10.4-12 */);
	setStr(gD7Mirror[m], "setToolTip:", "Every screen shows the same picture. Off: each screen has its own desktop. Until logout.");
	yr += side ? 32 : 26;
	ddcSwitch(v, R(xm - 2, yr + 2, COL_W, 18), m);
	yr += 28;
	if (!side) {
		setStr(button(v, R(xm - 4, yr + 2, 80, 26), "Detect Displays", "d7Detect:", 0), "setToolTip:",
			"Looks again for a screen you just plugged in, like replugging its cable.");
		yr += 34;
	}
	wrapped(v, R(xm - 2, yr, COL_W + 4, 32), "A screen you plug in shows up here.");
	endCard(v, yr + 34);
	d7Refresh(1);
	d7ResFill(m);
	ddcCard(v);                                    /* ddc1: under the Displays cards, both columns */
}
