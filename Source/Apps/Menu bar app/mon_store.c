/* AspireSMC 2.7 - storage readings (see mon_store.h). Plain C, CoreFoundation, IOKit and libSystem only.
 *
 * SD card reader: the Ricoh R5C822 SD function (PCI 1180:0822). Its driver is VoodooSDHC-5920G on 10.6 and later (the
 * run-time class is AppleSDXC, so System Profiler lists it as a card reader) or IOSDHCIBlockDevice on 10.5; either is
 * an IOBlockStorageDevice, so a card shows as a whole IOMedia below it. Mounted volumes come from getfsstat().
 * Startup disk: the device "/" is mounted from, then its IOMedia's providers (Device / Protocol Characteristics).
 * Optical drive: IOSCSIPeripheralDeviceType05 (the ATAPI Blu-ray / DVD drive), its media if a disc is in.
 * ports7b: the SD reader of any laptop and its Thunderbolt / USB-C controller (scanKept: looked up once, kept). */
#include "mon_sys.h"
#include "mon_store.h"

extern kern_return_t IORegistryEntryCreateIterator(io_object_t entry, const char *plane, uint32_t options, io_object_t *it);
extern kern_return_t IOObjectGetClass(io_object_t object, char *className);
extern CFMutableDictionaryRef IOBSDNameMatching(uint32_t masterPort, uint32_t options, const char *bsdName);
extern CFTypeRef IORegistryEntrySearchCFProperty(io_object_t entry, const char *plane, CFStringRef key, CFAllocatorRef a,
	uint32_t options);

#ifdef __i386__
/* 2.8, the 32-bit build (10.4 / 10.5): the original struct statfs and getfsstat (10.4 has no 64-bit inode variant) */
struct mon_statfs {
	short f_otype, f_oflags;
	long f_bsize, f_iosize, f_blocks, f_bfree, f_bavail, f_files, f_ffree;
	int32_t f_fsid[2];
	uint32_t f_owner;
	short f_reserved1, f_type;
	long f_flags, f_reserved2[2];
	char f_fstypename[15];
	char f_mntonname[90];
	char f_mntfromname[90];
	char f_reserved3;
	long f_reserved4[4];
};
extern int mon_getfsstat(struct mon_statfs *buf, int bufsize, int flags) __asm("_getfsstat");
_Static_assert(sizeof(struct mon_statfs) == 272, "struct statfs (32-bit, original) is 272 bytes");
_Static_assert(__builtin_offsetof(struct mon_statfs, f_mntonname) == 75 && __builtin_offsetof(struct mon_statfs, f_mntfromname) == 165,
	"struct statfs field offsets");
#else
/* struct statfs with 64-bit inodes (the layout getfsstat$INODE64 fills: 10.5 and later) */
struct mon_statfs {
	uint32_t f_bsize;
	int32_t f_iosize;
	uint64_t f_blocks, f_bfree, f_bavail, f_files, f_ffree;
	int32_t f_fsid[2];
	uint32_t f_owner, f_type, f_flags, f_fssubtype;
	char f_fstypename[16];
	char f_mntonname[1024];
	char f_mntfromname[1024];
	uint32_t f_reserved[8];
};
#if defined(__arm64__) || defined(__aarch64__)
/* arm64-7f: the same layout, under the plain name (arm64 has only 64-bit inodes: no $INODE64 variant) */
extern int mon_getfsstat(struct mon_statfs *buf, int bufsize, int flags) __asm("_getfsstat");
#else
extern int mon_getfsstat(struct mon_statfs *buf, int bufsize, int flags) __asm("_getfsstat$INODE64");
#endif
_Static_assert(sizeof(struct mon_statfs) == 2168, "struct statfs (64-bit inodes) is 2168 bytes");
_Static_assert(__builtin_offsetof(struct mon_statfs, f_fstypename) == 72 && __builtin_offsetof(struct mon_statfs, f_mntonname) == 88 &&
	__builtin_offsetof(struct mon_statfs, f_mntfromname) == 1112, "struct statfs field offsets");
#endif
#define MNT_NOWAIT 2
#define MAX_FS 48
static struct mon_statfs gFs[MAX_FS];
static int gNfs;

static int na(int v) { return v == MON_NA; }

static CFTypeRef prop(io_object_t e, const char *key) {
	CFStringRef k = CFStringCreateWithCString(0, key, kCFStringEncodingUTF8);
	CFTypeRef v = (e && k) ? IORegistryEntryCreateCFProperty(e, k, 0, 0) : 0;
	if (k) CFRelease(k);
	return v;
}
static CFTypeRef dget(CFTypeRef d, const char *key) {
	if (!d || CFGetTypeID(d) != CFDictionaryGetTypeID())
		return 0;
	CFStringRef k = CFStringCreateWithCString(0, key, kCFStringEncodingUTF8);
	CFTypeRef v = k ? CFDictionaryGetValue((CFDictionaryRef)d, k) : 0;
	if (k) CFRelease(k);
	return v;
}
/* CFString -> trimmed C string (product names carry trailing blanks); 0 when not a string */
static int text(CFTypeRef v, char *out, size_t n) {
	out[0] = 0;
	if (!v || CFGetTypeID(v) != CFStringGetTypeID() || !CFStringGetCString((CFStringRef)v, out, (CFIndex)n, kCFStringEncodingUTF8))
		return 0;
	size_t l = strlen(out);
	while (l && out[l - 1] == ' ')
		out[--l] = 0;
	size_t s = 0;
	while (out[s] == ' ')
		s++;
	if (s) {
		size_t i = 0;
		for (; out[s + i]; i++)
			out[i] = out[s + i];
		out[i] = 0;
	}
	return out[0] != 0;
}
static int num(CFTypeRef v, long long *x) {
	return v && CFGetTypeID(v) == CFNumberGetTypeID() && CFNumberGetValue((CFNumberRef)v, kCFNumberSInt64Type, x);
}
static int boolOf(CFTypeRef v) {
	long long x;
	if (!v) return MON_NA;
	if (CFGetTypeID(v) == CFBooleanGetTypeID()) return CFBooleanGetValue((CFBooleanRef)v) ? 1 : 0;
	return num(v, &x) ? x != 0 : MON_NA;
}
static uint32_t dataU32(CFTypeRef v) {
	uint32_t x = 0;
	if (v && CFGetTypeID(v) == CFDataGetTypeID()) {
		const uint8_t *p = CFDataGetBytePtr((CFDataRef)v);
		CFIndex len = CFDataGetLength((CFDataRef)v);
		for (CFIndex i = len < 4 ? len : 4; i > 0; i--)
			x = (x << 8) | p[i - 1];
	}
	return x;
}

/* "/dev/disk2s1" belongs to the whole disk "disk2" */
static int onDisk(const char *from, const char *bsd) {
	size_t l = strlen(bsd);
	if (!bsd[0] || strncmp(from, "/dev/", 5) || strncmp(from + 5, bsd, l))
		return 0;
	return from[5 + l] == 0 || from[5 + l] == 's';
}
/* mounts of a whole disk: the first one's path and type, how many */
static int mounts(const char *bsd, char *mnt, size_t mn, char *fs, size_t fn) {
	int c = 0;
	if (mnt) mnt[0] = 0;
	if (fs) fs[0] = 0;
	for (int i = 0; i < gNfs; i++) {
		if (!onDisk(gFs[i].f_mntfromname, bsd))
			continue;
		if (!c) {
			if (mnt) snprintf(mnt, mn, "%.*s", (int)sizeof(gFs[i].f_mntonname), gFs[i].f_mntonname);
			if (fs) snprintf(fs, fn, "%.*s", (int)sizeof(gFs[i].f_fstypename), gFs[i].f_fstypename);
		}
		c++;
	}
	return c;
}

/* first whole IOMedia anywhere below e: size, BSD name, writable */
static int wholeMedia(io_object_t e, long long *bytes, char *bsd, size_t bn, int *writable) {
	io_object_t it = 0, c;
	int found = 0;
	if (IORegistryEntryCreateIterator(e, "IOService", 1 /* recursively */, &it) != 0 || !it)
		return 0;
	while (!found && (c = IOIteratorNext(it))) {
		if (IOObjectConformsTo(c, "IOMedia")) {
			CFTypeRef w = prop(c, "Whole"), sz = prop(c, "Size"), b = prop(c, "BSD Name"), wr = prop(c, "Writable");
			long long x = 0;
			if (boolOf(w) == 1 && num(sz, &x)) {
				found = 1;
				if (bytes) *bytes = x;
				if (bsd) text(b, bsd, bn);
				if (writable) *writable = boolOf(wr);
			}
			if (w) CFRelease(w);
			if (sz) CFRelease(sz);
			if (b) CFRelease(b);
			if (wr) CFRelease(wr);
		}
		IOObjectRelease(c);
	}
	IOObjectRelease(it);
	return found;
}

/* ports7b (on request): the SD card reader of any
   laptop and its Thunderbolt / USB-C controller. Which registry entries they are is looked up once and kept (retained);
   a kept entry is checked with IORegistryEntryInPlane on every read, and a lookup that found nothing is tried again only
   every 15th read (about 30 s of the pane's 2 s refresh, a USB reader or a Thunderbolt controller that wakes up), never
   on a timer of its own. Each read then looks only below the kept entries. */
extern int IORegistryEntryInPlane(io_object_t entry, const char *plane);
static io_object_t gSdNub, gTbPci, gTbXtra;        /* the reader; the Thunderbolt controller (NHI) or, asleep, its other part */
static int gSdUsb, gScanN, gTcN;
static uint32_t gTbIds[4];
static int gTbNids;

static uint32_t pciU32(io_object_t e, const char *key) {
	CFTypeRef v = prop(e, key);
	uint32_t x = dataU32(v);
	if (v) CFRelease(v);
	return x;
}
static int numProp(io_object_t e, const char *key, long long *x) {
	CFTypeRef v = prop(e, key);
	int ok = num(v, x);
	if (v) CFRelease(v);
	return ok;
}
/* an SD reader on the PCI bus: the SD host class (08 05 xx) or a known card reader chip */
static int sdPci(uint32_t ven, uint32_t dev, uint32_t cls) {
	if ((cls >> 8) == 0x0805)
		return 1;
	if (ven == 0x1180)                             /* Ricoh: the SD function of the card bus chips */
		return dev == 0x0822 || dev == 0xE822 || dev == 0xE823;
	if (ven == 0x10EC)                             /* Realtek RTS5xxx PCIe card readers (class FF: no class of their own) */
		return (dev >> 8) == 0x52;
	if (ven == 0x1217)                             /* O2 Micro / BayHub */
		return (dev >> 12) == 0x8;
	if (ven == 0x1AEA)                             /* Alcor Micro AU6601 / AU6621 */
		return dev == 0x6601 || dev == 0x6621 || dev == 0x6625;
	if (ven == 0x197B)                             /* JMicron JMB38x SD functions */
		return dev == 0x2381 || dev == 0x2382 || dev == 0x2391 || dev == 0x2392;
	return 0;
}
/* Intel Thunderbolt chips: 1 the controller (NHI), 2 another part of the same chip (its bridge or USB controller) */
static const struct { uint16_t dev; uint8_t part; const char *name; } kTbChip[] = {
	{0x1513, 1, "Intel Light Ridge"}, {0x151A, 1, "Intel Eagle Ridge"}, {0x151B, 1, "Intel Eagle Ridge"},
	{0x1547, 1, "Intel Cactus Ridge"}, {0x1548, 2, "Intel Cactus Ridge"}, {0x1549, 2, "Intel Cactus Ridge"},
	{0x1566, 1, "Intel Redwood Ridge"}, {0x1567, 2, "Intel Redwood Ridge"}, {0x1568, 1, "Intel Redwood Ridge"},
	{0x1569, 2, "Intel Redwood Ridge"}, {0x156A, 1, "Intel Falcon Ridge"}, {0x156B, 2, "Intel Falcon Ridge"},
	{0x156C, 1, "Intel Falcon Ridge"}, {0x156D, 2, "Intel Falcon Ridge"}, {0x157D, 1, "Intel Win Ridge"},
	{0x157E, 2, "Intel Win Ridge"},
	{0x1575, 1, "Intel Alpine Ridge (DSL6340)"}, {0x1576, 2, "Intel Alpine Ridge (DSL6340)"}, {0x15B5, 2, "Intel Alpine Ridge (DSL6340)"},
	{0x1577, 1, "Intel Alpine Ridge (DSL6540)"}, {0x1578, 2, "Intel Alpine Ridge (DSL6540)"}, {0x15B6, 2, "Intel Alpine Ridge (DSL6540)"},
	{0x15BF, 1, "Intel Alpine Ridge (JHL6240)"}, {0x15C0, 2, "Intel Alpine Ridge (JHL6240)"}, {0x15C1, 2, "Intel Alpine Ridge (JHL6240)"},
	{0x15D9, 1, "Intel Alpine Ridge (JHL6340)"}, {0x15DA, 2, "Intel Alpine Ridge (JHL6340)"}, {0x15DB, 2, "Intel Alpine Ridge (JHL6340)"},
	{0x15D2, 1, "Intel Alpine Ridge (JHL6540)"}, {0x15D3, 2, "Intel Alpine Ridge (JHL6540)"}, {0x15D4, 2, "Intel Alpine Ridge (JHL6540)"},
	{0x15E8, 1, "Intel Titan Ridge (JHL7340)"}, {0x15E7, 2, "Intel Titan Ridge (JHL7340)"}, {0x15E9, 2, "Intel Titan Ridge (JHL7340)"},
	{0x15EB, 1, "Intel Titan Ridge (JHL7540)"}, {0x15EA, 2, "Intel Titan Ridge (JHL7540)"}, {0x15EC, 2, "Intel Titan Ridge (JHL7540)"},
	{0x15EF, 2, "Intel Titan Ridge (JHL7440)"}, {0x15F0, 2, "Intel Titan Ridge (JHL7440)"},
	{0x1137, 1, "Intel Maple Ridge (JHL8540)"}, {0x1136, 2, "Intel Maple Ridge (JHL8540)"}, {0x1138, 2, "Intel Maple Ridge (JHL8540)"},
	{0x1134, 1, "Intel Maple Ridge (JHL8340)"}, {0x1133, 2, "Intel Maple Ridge (JHL8340)"}, {0x1135, 2, "Intel Maple Ridge (JHL8340)"},
	{0x8A17, 1, "Intel Thunderbolt 3 (in the processor)"}, {0x8A0D, 1, "Intel Thunderbolt 3 (in the processor)"},
	{0x9A1B, 1, "Intel Thunderbolt 4 (in the processor)"}, {0x9A1D, 1, "Intel Thunderbolt 4 (in the processor)"},
	{0x9A1F, 1, "Intel Thunderbolt 4 (in the processor)"}, {0x9A21, 1, "Intel Thunderbolt 4 (in the processor)"},
};
static int tbChip(uint32_t ven, uint32_t dev, uint32_t cls, const char **name) {
	if (ven == 0x8086)
		for (size_t i = 0; i < sizeof(kTbChip) / sizeof(kTbChip[0]); i++)
			if (kTbChip[i].dev == dev) {
				*name = kTbChip[i].name;
				return kTbChip[i].part;
			}
	if ((cls & 0xFFFFFF) == 0x0C0340) {            /* USB4 host interface (any maker) */
		*name = ven == 0x8086 ? "Intel Thunderbolt 4 / USB4" : ven == 0x1022 ? "AMD USB4" : "USB4 controller";
		return 1;
	}
	return 0;
}
static int keptOk(io_object_t *e) {
	if (*e && !IORegistryEntryInPlane(*e, "IOService")) {
		IOObjectRelease(*e);
		*e = 0;
	}
	return *e != 0;
}
/* one pass over the PCI devices: the SD reader and the Thunderbolt chip */
static void pciScan(int wantSd, int wantTb) {
	io_object_t it = 0, e;
	const char *nm = 0;
	if (IOServiceGetMatchingServices(0, (CFDictionaryRef)IOServiceMatching("IOPCIDevice"), &it) != 0 || !it)
		return;
	if (wantTb)
		gTbNids = 0;
	while ((e = IOIteratorNext(it))) {
		uint32_t ven = pciU32(e, "vendor-id") & 0xFFFF, dev = pciU32(e, "device-id") & 0xFFFF, cls = pciU32(e, "class-code");
		int keep = 0, part;
		if (wantSd && !gSdNub && sdPci(ven, dev, cls)) {
			gSdNub = e;
			gSdUsb = 0;
			keep = 1;
		}
		if (wantTb && (part = tbChip(ven, dev, cls, &nm))) {
			int seen = 0;
			for (int i = 0; i < gTbNids; i++)
				seen |= gTbIds[i] == (ven << 16 | dev);
			if (!seen && gTbNids < 4)          /* each function once (a bridge's two ports share an id) */
				gTbIds[gTbNids++] = ven << 16 | dev;
			if (part == 1 && !gTbPci) {
				gTbPci = e;
				keep = 1;
			} else if (part == 2 && !gTbXtra) {
				gTbXtra = e;
				keep = 1;
			}
		}
		if (!keep)
			IOObjectRelease(e);
	}
	IOObjectRelease(it);
}
static int ciHas(const char *s, const char *w) {
	size_t l = strlen(w);
	for (; *s; s++) {
		size_t i = 0;
		while (i < l && s[i] && (s[i] | 0x20) == (w[i] | 0x20))
			i++;
		if (i == l)
			return 1;
	}
	return 0;
}
/* a USB card reader (built in on many laptops): Realtek's USB readers by id, any other by its name */
static void usbScan(void) {
	static const char *const cls[2] = {"IOUSBHostDevice", "IOUSBDevice"};   /* 10.11+, then the older family */
	for (int c = 0; c < 2 && !gSdNub; c++) {
		io_object_t it = 0, e;
		if (IOServiceGetMatchingServices(0, (CFDictionaryRef)IOServiceMatching(cls[c]), &it) != 0 || !it)
			continue;
		while (!gSdNub && (e = IOIteratorNext(it))) {
			long long v = 0, p = 0;
			char nm[64] = "";
			CFTypeRef pn = prop(e, "USB Product Name");
			text(pn, nm, sizeof(nm));
			if (pn) CFRelease(pn);
			numProp(e, "idVendor", &v);
			numProp(e, "idProduct", &p);
			int rt = v == 0x0BDA && (p == 0x0129 || p == 0x0138 || p == 0x0139 || p == 0x0158 || p == 0x0159 || p == 0x0169 ||
				p == 0x0177 || p == 0x0184 || p == 0x0186);
			if (rt || ciHas(nm, "card reader") || ciHas(nm, "card-reader") || ciHas(nm, "cardreader") || ciHas(nm, "sd reader")) {
				gSdNub = e;
				gSdUsb = 1;
			} else
				IOObjectRelease(e);
		}
		IOObjectRelease(it);
	}
}
static void scanKept(void) {
	int sd = keptOk(&gSdNub), tb = keptOk(&gTbPci), tx = keptOk(&gTbXtra);
	int again = gScanN++ % 15 == 0;
	(void)tx;
	if (again && (!sd || !tb))
		pciScan(!sd, !tb);
	if (again && !gSdNub)
		usbScan();
	if (again && !gTbPci && !gTbXtra) {            /* USB-C port controllers (Apple's AppleHPM, 10.12 and later) */
		static const char *const cls[2] = {"AppleHPMDevice", "AppleTCControllerType10"};
		gTcN = 0;
		for (int c = 0; c < 2 && !gTcN; c++) {
			io_object_t it = 0, e;
			if (IOServiceGetMatchingServices(0, (CFDictionaryRef)IOServiceMatching(cls[c]), &it) != 0 || !it)
				continue;
			while ((e = IOIteratorNext(it))) {
				gTcN++;
				IOObjectRelease(e);
			}
			IOObjectRelease(it);
		}
	}
}

static const char *sdMaker(uint32_t v) {
	return v == 0x10EC ? "Realtek" : v == 0x1180 ? "Ricoh" : v == 0x1217 ? "O2 Micro" : v == 0x1AEA ? "Alcor Micro" :
		v == 0x197B ? "JMicron" : v == 0x17A0 ? "Genesys Logic" : v == 0x14E4 ? "Broadcom" : v == 0x8086 ? "Intel" :
		v == 0x0BDA ? "Realtek" : v == 0x05AC ? "Apple" : 0;
}
static void sdRead(MonStore *s) {
	io_object_t it = 0, e, nub = gSdNub;
	s->sd_card = s->sd_writable = MON_NA;
	if (!nub)
		return;
	s->sd_found = 1;
	s->sd_usb = gSdUsb;
	if (gSdUsb) {
		long long v = 0, p = 0;
		CFTypeRef pn = prop(nub, "USB Product Name");
		numProp(nub, "idVendor", &v);
		numProp(nub, "idProduct", &p);
		s->sd_vid = (uint32_t)v & 0xFFFF;
		s->sd_did = (uint32_t)p & 0xFFFF;
		if (s->sd_vid == 0x0BDA || !text(pn, s->sd_name, sizeof(s->sd_name)))
			snprintf(s->sd_name, sizeof(s->sd_name), "%s%sUSB card reader", sdMaker(s->sd_vid) ? sdMaker(s->sd_vid) : "",
				sdMaker(s->sd_vid) ? " " : "");
		if (pn) CFRelease(pn);
	} else {
		uint32_t v = pciU32(nub, "vendor-id") & 0xFFFF, d = pciU32(nub, "device-id") & 0xFFFF;
		const char *mk = sdMaker(v);
		s->sd_vid = v;
		s->sd_did = d;
		if (v == 0x1180 && d == 0x0822) snprintf(s->sd_name, sizeof(s->sd_name), "Ricoh R5C822");
		else if (v == 0x10EC) snprintf(s->sd_name, sizeof(s->sd_name), "Realtek RTS%04X", (unsigned)d);
		else if (v == 0x1AEA) snprintf(s->sd_name, sizeof(s->sd_name), "Alcor Micro AU%04X", (unsigned)d);
		else if (v == 0x17A0) snprintf(s->sd_name, sizeof(s->sd_name), "Genesys Logic GL%04X", (unsigned)d);
		else if (mk) snprintf(s->sd_name, sizeof(s->sd_name), "%s SD card reader", mk);
		else {
			CFTypeRef m = prop(nub, "model");     /* a name the EFI's device properties gave it */
			char t[48] = "";
			if (m && CFGetTypeID(m) == CFDataGetTypeID()) {
				CFIndex n = CFDataGetLength((CFDataRef)m);
				snprintf(t, sizeof(t), "%.*s", (int)(n < 47 ? n : 47), (const char *)CFDataGetBytePtr((CFDataRef)m));
			} else
				text(m, t, sizeof(t));
			if (m) CFRelease(m);
			snprintf(s->sd_name, sizeof(s->sd_name), "%s", t[0] ? t : "SD card reader");
		}
	}
	/* the driver: the block storage device below the reader, else (PCI) whatever attached to it first, (USB) its mass
	   storage driver; a USB reader's own interfaces are not a driver of the card */
	char first[128] = "";
	if (IORegistryEntryCreateIterator(nub, "IOService", 1, &it) == 0 && it) {
		while ((e = IOIteratorNext(it))) {
			char cls[128] = "";
			IOObjectGetClass(e, cls);
			if (!first[0] && (gSdUsb ? strstr(cls, "MassStorage") != 0 : strncmp(cls, "IOPCI", 5) != 0))
				snprintf(first, sizeof(first), "%s", cls);
			if (!s->sd_driver[0] && IOObjectConformsTo(e, "IOBlockStorageDevice"))
				snprintf(s->sd_driver, sizeof(s->sd_driver), "%s", cls);
			IOObjectRelease(e);
		}
		IOObjectRelease(it);
	}
	if (!s->sd_driver[0] && first[0])
		snprintf(s->sd_driver, sizeof(s->sd_driver), "%s", first);
	if (s->sd_driver[0]) {
		s->sd_card = wholeMedia(nub, &s->sd_bytes, s->sd_bsd, sizeof(s->sd_bsd), &s->sd_writable) ? 1 : 0;
		if (s->sd_card == 1)
			s->sd_mounts = mounts(s->sd_bsd, s->sd_mnt, sizeof(s->sd_mnt), s->sd_fs, sizeof(s->sd_fs));
	}
}

/* Thunderbolt: the controller kept by scanKept; Apple's driver (IOThunderboltController below it) counts the devices */
static int powerOn(io_object_t e) {
	CFTypeRef pm = prop(e, "IOPowerManagement");
	long long cur = -1, max = -1;
	int on = MON_NA;
	if (num(dget(pm, "CurrentPowerState"), &cur)) {
		if (!num(dget(pm, "MaxPowerState"), &max))
			max = 2;                               /* IOPCIDevice: 0 off, 1 asleep (D3), 2 on */
		on = cur >= max;
	}
	if (pm) CFRelease(pm);
	return on;
}
static void tbRead(MonStore *p) {
	io_object_t it = 0, e, pci = gTbPci ? gTbPci : gTbXtra;
	char drv2[48] = "";
	p->tb_awake = p->tb_devices = MON_NA;
	if (pci) {
		const char *nm = "Thunderbolt controller";
		uint32_t ven = pciU32(pci, "vendor-id") & 0xFFFF, dev = pciU32(pci, "device-id") & 0xFFFF;
		tbChip(ven, dev, pciU32(pci, "class-code"), &nm);
		p->tb_found = 1;
		snprintf(p->tb_name, sizeof(p->tb_name), "%s", nm);
		for (int i = 0; i < gTbNids; i++) {
			size_t l = strlen(p->tb_ids);
			snprintf(p->tb_ids + l, sizeof(p->tb_ids) - l, "%s%04X:%04X", i ? " " : "", (unsigned)(gTbIds[i] >> 16),
				(unsigned)(gTbIds[i] & 0xFFFF));
		}
	}
	if (gTbPci) {
		int sw = 0, deep = 0, keyed = 0;
		p->tb_awake = powerOn(gTbPci);
		if (IORegistryEntryCreateIterator(gTbPci, "IOService", 1, &it) == 0 && it) {
			while ((e = IOIteratorNext(it))) {
				char cls[128] = "";
				IOObjectGetClass(e, cls);
				if (!p->tb_driver[0] && IOObjectConformsTo(e, "IOThunderboltController"))
					snprintf(p->tb_driver, sizeof(p->tb_driver), "%s", cls);
				else if (!p->tb_driver[0] && !drv2[0])
					snprintf(drv2, sizeof(drv2), "%s", cls);
				if (IOObjectConformsTo(e, "IOThunderboltSwitch")) {
					long long d = 0;
					sw++;
					if (numProp(e, "Depth", &d)) {
						keyed = 1;
						deep += d > 0;
					}
				}
				IOObjectRelease(e);
			}
			IOObjectRelease(it);
		}
		if (p->tb_driver[0])
			p->tb_devices = keyed ? deep : sw > 0 ? sw - 1 : 0;
		else if (drv2[0])
			snprintf(p->tb_driver, sizeof(p->tb_driver), "%s", drv2);
		if (p->tb_driver[0] && na(p->tb_awake))
			p->tb_awake = 1;
	} else if (gTbXtra)
		p->tb_awake = 0;                           /* only the chip's bridge / USB part is there: the controller sleeps */
	if (!p->tb_found)
		p->tc_ports = gTcN;                         /* USB-C port controllers: counted by scanKept */
}

static void bootRead(MonStore *s) {
	s->boot_ssd = MON_NA;
	for (int i = 0; i < gNfs; i++) {
		if (strcmp(gFs[i].f_mntonname, "/") || strncmp(gFs[i].f_mntfromname, "/dev/disk", 9))
			continue;
		const char *p = gFs[i].f_mntfromname + 5;       /* "disk0s2" -> "disk0" */
		size_t l = 4;
		while (p[l] >= '0' && p[l] <= '9')
			l++;
		snprintf(s->boot_bsd, sizeof(s->boot_bsd), "%.*s", (int)l, p);
		snprintf(s->boot_fs, sizeof(s->boot_fs), "%.*s", (int)sizeof(gFs[i].f_fstypename), gFs[i].f_fstypename);
		break;
	}
	if (!s->boot_bsd[0])
		return;
	io_object_t e = IOServiceGetMatchingService(0, (CFDictionaryRef)IOBSDNameMatching(0, 0, s->boot_bsd));
	if (!e)
		return;
	{
		long long x = 0;
		CFTypeRef sz = prop(e, "Size");
		if (num(sz, &x))
			s->boot_disk_bytes = x;
		if (sz) CFRelease(sz);
	}
	/* up the providers to the block storage device: its characteristics */
	for (int up = 0; up < 8 && e; up++) {
		io_object_t par = 0;
		if (IORegistryEntryGetParentEntry(e, "IOService", &par) != 0)
			par = 0;
		IOObjectRelease(e);
		e = par;
		if (!e)
			break;
		CFTypeRef dc = prop(e, "Device Characteristics"), pc = prop(e, "Protocol Characteristics");
		if (dc && !s->boot_name[0]) {
			char vn[32] = "", pn[48] = "", mt[24] = "";
			text(dget(dc, "Vendor Name"), vn, sizeof(vn));
			text(dget(dc, "Product Name"), pn, sizeof(pn));
			text(dget(dc, "Medium Type"), mt, sizeof(mt));
			if (pn[0])
				snprintf(s->boot_name, sizeof(s->boot_name), "%s%s%s", vn[0] && strncmp(pn, vn, strlen(vn)) ? vn : "",
					vn[0] && strncmp(pn, vn, strlen(vn)) ? " " : "", pn);
			if (mt[0])
				s->boot_ssd = strstr(mt, "Solid") != 0;
		}
		if (pc && !s->boot_bus[0])
			text(dget(pc, "Physical Interconnect"), s->boot_bus, sizeof(s->boot_bus));
		if (dc) CFRelease(dc);
		if (pc) CFRelease(pc);
		if (s->boot_name[0] && s->boot_bus[0])
			break;
	}
	if (e)
		IOObjectRelease(e);
	/* no Medium Type (10.6): an SSD usually says so in its name */
	if (na(s->boot_ssd) && s->boot_name[0] && (strstr(s->boot_name, "SSD") || strstr(s->boot_name, "Solid")))
		s->boot_ssd = 1;
}

static void oddRead(MonStore *s) {
	s->odd_disc = MON_NA;
	/* 2.9.6 (on request): IOSCSIPeripheralDeviceType05 is never registered (ioreg of
	   26 Nov 03:26: "!registered, !matched"), and IOServiceGetMatchingService only finds registered services. Its
	   registered child is the drive class: IOBDServices (the 5920G's Optiarc BC-5500A), IODVDServices or
	   IOCompactDiscServices; it also carries "Device Characteristics". */
	static const char *cls[4] = {"IOBDServices", "IODVDServices", "IOCompactDiscServices", "IOSCSIPeripheralDeviceType05"};
	io_object_t e = 0;
	for (int i = 0; i < 4 && !e; i++)
		e = IOServiceGetMatchingService(0, (CFDictionaryRef)IOServiceMatching(cls[i]));
	if (!e)
		return;
	s->odd_found = 1;
	CFStringRef k = CFStringCreateWithCString(0, "Device Characteristics", kCFStringEncodingUTF8);
	CFTypeRef dc = k ? IORegistryEntrySearchCFProperty(e, "IOService", k, 0, 1 /* recursively */) : 0;
	if (!dc && k)                                      /* above it (from IOSCSIPeripheralDeviceType05 on old systems) */
		dc = IORegistryEntrySearchCFProperty(e, "IOService", k, 0, 3 /* recursively, parents */);
	if (k) CFRelease(k);
	char vn[32] = "", pn[48] = "";
	if (dc) {
		text(dget(dc, "Vendor Name"), vn, sizeof(vn));
		text(dget(dc, "Product Name"), pn, sizeof(pn));
		CFRelease(dc);
	}
	if (!pn[0]) {                                      /* the SCSI inquiry strings of the drive itself */
		CFTypeRef v = prop(e, "Vendor Identification"), p = prop(e, "Product Identification");
		text(v, vn, sizeof(vn));
		text(p, pn, sizeof(pn));
		if (v) CFRelease(v);
		if (p) CFRelease(p);
	}
	snprintf(s->odd_name, sizeof(s->odd_name), "%s%s%s", vn, vn[0] && pn[0] ? " " : "", pn);
	char bsd[16] = "";
	s->odd_disc = wholeMedia(e, 0, bsd, sizeof(bsd), 0) ? 1 : 0;
	if (s->odd_disc == 1)
		mounts(bsd, s->odd_mnt, sizeof(s->odd_mnt), 0, 0);
	IOObjectRelease(e);
}

void mon_store_read(MonStore *s) {
	memset(s, 0, sizeof(*s));
	gNfs = mon_getfsstat(gFs, (int)sizeof(gFs), MNT_NOWAIT);
	if (gNfs < 0)
		gNfs = 0;
	if (gNfs > MAX_FS)
		gNfs = MAX_FS;
	scanKept();                                    /* ports7b */
	sdRead(s);
	bootRead(s);
	oddRead(s);
	tbRead(s);
}

/* 3.4.5 (Mount EFI): the mount point of exactly /dev/<bsd> ("disk0s1"), from a fresh mount list */
int mon_store_mnt_of(const char *bsd, char *mnt, size_t n) {
	size_t l = strlen(bsd);
	if (n)
		mnt[0] = 0;
	gNfs = mon_getfsstat(gFs, (int)sizeof(gFs), MNT_NOWAIT);
	if (gNfs < 0)
		gNfs = 0;
	if (gNfs > MAX_FS)
		gNfs = MAX_FS;
	for (int i = 0; l && i < gNfs; i++) {
		const char *f = gFs[i].f_mntfromname;
		if (l + 6 > sizeof(gFs[i].f_mntfromname) || strncmp(f, "/dev/", 5) || strncmp(f + 5, bsd, l) || f[5 + l])
			continue;
		if (n)
			snprintf(mnt, n, "%.*s", (int)sizeof(gFs[i].f_mntonname), gFs[i].f_mntonname);
		return 1;
	}
	return 0;
}

const char *mon_store_name(const char *mnt) {
	const char *n = mnt;
	for (const char *p = mnt; *p; p++)
		if (*p == '/' && p[1])
			n = p + 1;
	return n;
}

/* decimal units, as the Finder counts them on 10.6 and later (a "16 GB" card is 15.9 GB here, not 14.8) */
void mon_store_size(long long v, char *out, size_t n) {
	if (v <= 0) snprintf(out, n, "\xE2\x80\x94");
	else if (v >= 100000000000LL) snprintf(out, n, "%lld GB", (v + 500000000LL) / 1000000000LL);
	else if (v >= 1000000000LL) { long long t = (v + 50000000LL) / 100000000LL; snprintf(out, n, "%lld.%lld GB", t / 10, t % 10); }
	else snprintf(out, n, "%lld MB", (v + 500000LL) / 1000000LL);
}

void mon_store_sd_text(const MonStore *s, char *out, size_t n) {
	if (!s->sd_found) { snprintf(out, n, "Not found"); return; }
	if (!s->sd_driver[0]) { snprintf(out, n, "Reader not working"); return; }
	if (s->sd_card != 1) { snprintf(out, n, "No card"); return; }
	char b[24];
	mon_store_size(s->sd_bytes, b, sizeof(b));
	snprintf(out, n, "Inserted" " \xC2\xB7 " "%s%s", b, s->sd_writable == 0 ? " \xC2\xB7 locked" : "");   /* shots7f P37 */
}
