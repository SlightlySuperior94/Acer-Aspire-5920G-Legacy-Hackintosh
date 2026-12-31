/* TigerDisplay.kext (Darwin 8 only): a picture on 10.4 with a card whose labels are written for 10.5 and later.
 * DeviceProperties call the card "NVDA,Parent" (or "ATY,...Parent"): Apple's accelerated driver needs that, but Tiger's plain
 * framebuffer (IONDRVFramebuffer::start) refuses every card whose device_type isn't "display". Tiger has no driver for the
 * GeForce 8 and 9 unless NVDANV50Hal.kext (MacBook Pro Software Update 1.2) is on the disk, so without it nothing draws at all.
 * This takes the labels off again before kextd loads the graphics drivers, except when that driver is there.
 * Plain 2D is also chosen in safe mode (-x), with the start argument tigergfx=plain, and while /private/var/db/.tigergfx-2d exists.
 * tigergfx=off leaves every card alone.
 * 1.0.2: a start with Apple's driver that doesn't end well makes the next one plain 2D by itself. As soon as the disk can be written
 * (rc's "mount -uw /", before kextd), this puts /private/var/db/.tigergfx-trying there; local.acer.tigergfx (tiger-graphics) takes it away
 * when Tiger is shut down or restarted in order. Still there at the next start: the last one stopped or was switched off by hand.
 * 1.1.0 (31 Dec 2026): the 5920G's first start with Apple's driver froze solid, and "NVDA,Parent" is what differs from the setups known to
 * draw in 10.4 (NVinject's say "NVDA,GeForce"): the driver takes it as "the card has been set up already" and leaves its video BIOS out.
 *  - Way 1: "NVDA,GeForce", so the driver sets the card up itself. Way 2: "NVDA,Parent" as before, but with the card's own (message) interrupt
 *    in place of the one it shares with USB and FireWire. Way 1 first; a start that doesn't end well moves on to way 2, then to plain 2D.
 *    The marks .tigergfx-way1 / -way2 say which ways have been tried; .tigergfx-trying is still the only one the keeper takes away.
 *  - Recorder: the driver's own functions that read and write the card are replaced in memory (nothing on the disk) by ones that first note the
 *    address in three spare bytes of the ICH8M. Those keep their value through a freeze and a reset, and the next start logs them.
 *  - Watchdog: the ICH8M resets the laptop when the system has stood still for a minute in the first ten minutes of such a start.
 * Plain C on purpose: no classes, so none of 10.4's vtable rules apply. The personality only makes the kernel load it. */
typedef unsigned int u32;
typedef struct kmod_info { struct kmod_info *next; int info_version; u32 id; char name[64], version[64]; int reference_count; void *reference_list;
    u32 address, size, hdr_size; int (*start)(struct kmod_info *, void *), (*stop)(struct kmod_info *, void *); } kmod_info_t;
int td_start(kmod_info_t *, void *), td_stop(kmod_info_t *, void *);
kmod_info_t kmod_info = { 0, 1, -1, "local.acer.TigerDisplay", "1.1.0", -1, 0, 0, 0, 0, td_start, td_stop };

extern void *rootvnode;
extern int vnode_open(const char *, int, int, int, void **, void *), vnode_close(void *, int, void *), VNOP_FSYNC(void *, int, void *);
extern int vnode_lookup(const char *, int, void **, void *), vnode_put(void *), vfs_context_rele(void *);
extern void *vfs_context_create(void *), *IOCreateThread(void (*)(void *), void *);
extern void IOExitThread(void), IOSleep(u32), IOLog(const char *, ...);
extern int PE_parse_boot_arg(const char *, void *), strncmp(const char *, const char *, unsigned long);
extern void *serviceMatching(const char *, void *) __asm__("__ZN9IOService15serviceMatchingEPKcP12OSDictionary");
extern void *getMatchingServices(void *) __asm__("__ZN9IOService19getMatchingServicesEP12OSDictionary");
extern void *getNextObject(void *) __asm__("__ZN20OSCollectionIterator13getNextObjectEv");
extern void *getProperty(void *, const char *) __asm__("__ZNK15IORegistryEntry11getPropertyEPKc");
extern int setProperty(void *, const char *, const char *) __asm__("__ZN15IORegistryEntry11setPropertyEPKcS1_");
extern void removeProperty(void *, const char *) __asm__("__ZN15IORegistryEntry14removePropertyEPKc");
extern void *dataCast(void *, void *) __asm__("__ZN15OSMetaClassBase12safeMetaCastEPKS_PK11OSMetaClass");
extern const char *dataBytes(void *) __asm__("__ZNK6OSData14getBytesNoCopyEv");
extern u32 dataLength(void *) __asm__("__ZNK6OSData9getLengthEv");
extern void *OSDataClass __asm__("__ZN6OSData9metaClassE");

extern int setBytes(void *, const char *, const void *, u32) __asm__("__ZN15IORegistryEntry11setPropertyEPKcPvj");
extern int setObject(void *, const char *, void *) __asm__("__ZN15IORegistryEntry11setPropertyEPKcP8OSObject");
extern void *arrayOf(void **, u32, u32) __asm__("__ZN7OSArray11withObjectsEPPK8OSObjectjj");
extern void *arrayAt(void *, u32) __asm__("__ZNK7OSArray9getObjectEj");
extern void *OSArrayClass __asm__("__ZN7OSArray9metaClassE");
extern void *physical(u32, u32, u32) __asm__("__ZN18IOMemoryDescriptor19withPhysicalAddressEmm11IODirection");
extern void *mapIn(void *, u32) __asm__("__ZN18IOMemoryDescriptor3mapEm");
extern int vnode_getattr(void *, void *, void *);

#define DB "/private/var/db/"
#define TRYING "/private/var/db/.tigergfx-trying"
#define KEEPER "/Library/LaunchDaemons/local.acer.tigergfx.plist"

static int on_disk(const char *path)
{
    void *vp = 0, *ctx = vfs_context_create(0);
    int r = vnode_lookup(path, 0, &vp, ctx);
    if (!r) vnode_put(vp);
    vfs_context_rele(ctx);
    return !r;
}

/* seconds of a file's last change, 0: not there (struct vnode_attr of 10.4: the wish at 8, the answer at 104) */
static u32 changed(const char *path)
{
    u32 a[64], i, t = 0;
    void *vp = 0, *ctx = vfs_context_create(0);
    for (i = 0; i < 64; i++) a[i] = 0;
    a[2] = 1 << 14;
    if (!vnode_lookup(path, 0, &vp, ctx)) {
        if (!vnode_getattr(vp, a, ctx) && (a[0] & 1 << 14)) t = a[26];
        vnode_put(vp);
    }
    vfs_context_rele(ctx);
    return t;
}

static int put_mark(const char *path)
{
    void *vp, *ctx = vfs_context_create(0);
    int i, r = 1;
    for (i = 0; r && i < 24000; i++) {                          /* read-only until rc has checked the disk: up to 20 minutes */
        vp = 0;
        r = vnode_open(path, 0x202, 0600, 0, &vp, ctx);       /* O_CREAT | FWRITE */
        if (r) IOSleep(50);
    }
    if (!r) { VNOP_FSYNC(vp, 1, ctx); vnode_close(vp, 2, ctx); }
    vfs_context_rele(ctx);
    return !r;
}

/* ---- the PC's south bridge: watchdog (TCO) and the three bytes that outlive a reset */
static inline void outb(u32 p, u32 v) { __asm__ volatile("outb %b0,%w1" :: "a"(v), "d"(p)); }
static inline void outw(u32 p, u32 v) { __asm__ volatile("outw %w0,%w1" :: "a"(v), "d"(p)); }
static inline void outl(u32 p, u32 v) { __asm__ volatile("outl %0,%w1" :: "a"(v), "d"(p)); }
static inline u32 inb(u32 p) { unsigned char v; __asm__ volatile("inb %w1,%0" : "=a"(v) : "d"(p)); return v; }
static inline u32 inw(u32 p) { unsigned short v; __asm__ volatile("inw %w1,%0" : "=a"(v) : "d"(p)); return v; }
static inline u32 inl(u32 p) { u32 v; __asm__ volatile("inl %w1,%0" : "=a"(v) : "d"(p)); return v; }

static u32 pm, tco, rcba;       /* ports; 0: not a south bridge this knows */
static volatile int recording;

#define SLOT(o, n) (((void *(**)())(*(u32 **)(o)))[(n) / 4])
static u32 config(void *nub, u32 reg) { return ((u32 (*)(void *, u32))SLOT(nub, 0x4bc))(nub, reg); }    /* IOPCIDevice::configRead32(UInt8) */

static void bridge(void *nub)
{
    u32 id = config(nub, 0);
    if (id != 0x28118086 && id != 0x28158086 && id != 0x29188086) return;      /* ICH8M-E, ICH8M; ICH9 is the test machine's */
    pm = config(nub, 0x40) & 0xff80; rcba = config(nub, 0xf0);
    rcba = rcba & 1 ? rcba & ~0x3fff : 0;
    tco = pm ? pm + 0x60 : 0;
}

static void watch(void *unused)
{
    void *d = physical(rcba + 0x3410, 4, 3), *m = d ? mapIn(d, 0x100) : 0;     /* GCS; not cached */
    volatile u32 *gcs = m ? (volatile u32 *)((u32 (*)(void *))SLOT(m, 0x94))(m) : 0;
    u32 smi, i;
    if (gcs) *gcs &= ~0x20;                                     /* NO_REBOOT off */
    if (!gcs || *gcs & 0x20 || inw(tco + 8) & 0x1000) {
        IOLog("TigerDisplay: the watchdog can't be used here\n");
        gcs = 0;
    }
    if (gcs) {
        smi = inl(pm + 0x30); outl(pm + 0x30, smi & ~0x2000);   /* or the BIOS would answer the first ring and calm it */
        outw(tco + 0x12, 50); outw(tco + 4, 8); outw(tco + 6, 2); outw(tco, 1);  /* 50 x 0.6 s, twice */
        outw(tco + 8, inw(tco + 8) & ~0x800);
        IOLog("TigerDisplay: watchdog on, for ten minutes\n");
    }
    for (i = 0; i < 300; i++) { IOSleep(2000); if (gcs) outw(tco, 1); }
    recording = 0;
    if (gcs) { outw(tco + 8, inw(tco + 8) | 0x800); outl(pm + 0x30, inl(pm + 0x30) | (smi & 0x2000)); *gcs |= 0x20; }
    for (i = 0; i < 3; i++) outb(tco + 0xc + i, 0);
    IOLog("TigerDisplay: ten minutes with Apple's driver, watchdog and recorder off\n");
    IOExitThread();
}

/* ---- the recorder, inside NVDAResman 5.0.8 (MacBook Pro Software Update 1.2) */
static int message;                                             /* way 2: the card's message interrupt */
#define CARD(g) (*(u32 *)((g) + 0x1b4))                         /* where the card's registers are mapped */

static void note(u32 off, u32 bits)
{
    static unsigned char last[2];
    u32 a = off >> 2;
    if (!recording) return;
    if (last[0] != (a & 255)) outb(tco + 0xc, last[0] = a);
    if (last[1] != (a >> 8 & 255)) outb(tco + 0xd, last[1] = a >> 8);
    outb(tco + 0xe, (a >> 16 & 0x3f) | bits);
}
#define READ(name, type, mask) static u32 name(void *o, u32 g, u32 off) \
    { u32 v; note(off, 0); v = *(volatile type *)(CARD(g) + (off & mask)); note(off, 0x80); return v; }
#define WRITE(name, type, mask) static void name(void *o, u32 g, u32 off, u32 v) \
    { note(off, 0x40); *(volatile type *)(CARD(g) + (off & mask)) = v; note(off, 0xc0); }
READ(r8, unsigned char, ~0u) READ(r16, unsigned short, ~1u) READ(r32, u32, ~3u)
WRITE(w8, unsigned char, ~0u) WRITE(w16, unsigned short, ~1u)
static void w32(void *o, u32 g, u32 off, u32 v)
{
    note(off, 0x40);
    *(volatile u32 *)(CARD(g) + (off & ~3u)) = v;
    if (message && off == 0x140 && v) *(volatile unsigned char *)(CARD(g) + 0x88068) = 0xff;    /* the next message may come */
    note(off, 0xc0);
}

static const struct { u32 at; void *to; unsigned char is[8]; } hooks[] = {
    { 0x21b54, w8,  { 0x55, 0x89, 0xe5, 0x8b, 0x45, 0x0c, 0x8b, 0x80 } }, { 0x21b6a, w16, { 0x55, 0x89, 0xe5, 0x8b, 0x45, 0x10, 0x83, 0xe0 } },
    { 0x21b84, w32, { 0x55, 0x89, 0xe5, 0x8b, 0x45, 0x10, 0x83, 0xe0 } }, { 0x21b9d, r8,  { 0x55, 0x89, 0xe5, 0x8b, 0x45, 0x0c, 0x8b, 0x80 } },
    { 0x21bb4, r16, { 0x55, 0x89, 0xe5, 0x8b, 0x45, 0x10, 0x83, 0xe0 } }, { 0x21bce, r32, { 0x55, 0x89, 0xe5, 0x8b, 0x45, 0x10, 0x83, 0xe0 } },
    { 0x23052, r32, { 0x55, 0x89, 0xe5, 0x8b, 0x45, 0x10, 0x83, 0xe0 } }, { 0x23068, w32, { 0x55, 0x89, 0xe5, 0x8b, 0x45, 0x10, 0x83, 0xe0 } } };
#define HOOKS (sizeof hooks / sizeof *hooks)

static int same(const unsigned char *a, const unsigned char *b, u32 n) { while (n--) if (*a++ != *b++) return 0; return 1; }

static void hook(u32 text)
{
    u32 i, r = 1, b, c = 0, d;
    for (i = 0; i < HOOKS; i++) if (!same((unsigned char *)text + hooks[i].at, hooks[i].is, 8)) r = 0;
    for (i = 0; r && i < HOOKS; i++) {
        unsigned char *p = (unsigned char *)text + hooks[i].at;
        *(volatile u32 *)(p + 1) = (u32)hooks[i].to - (u32)p - 5; *(volatile unsigned char *)p = 0xe9;
    }
    __asm__ volatile("cpuid" : "+a"(i), "=b"(b), "+c"(c), "=d"(d));
    recording = r;
    IOLog("TigerDisplay: %s\n", r ? "recorder on" : "another version of Apple's driver, no recorder");
}

/* The card's own table of functions, copied, with one changed: the driver maps the registers with it before it first touches them. */
static u32 table[2 + 0x800 / 4], *table0;
static void *map_register(void *nub, u32 reg, u32 options)      /* IOPCIDevice::mapDeviceMemoryWithRegister */
{
    static const unsigned char call[6] = { 0xff, 0x92, 0, 5, 0, 0 }, after[8] = { 0x89, 0xc2, 0x89, 0x87, 0x44, 2, 0, 0 };
    u32 back = (u32)__builtin_return_address(0);
    void *m = ((void *(*)(void *, u32, u32))table0[0x500 / 4])(nub, reg, options);
    if (m && (reg & 255) == 0x10 && same((unsigned char *)back - 6, call, 6) && same((unsigned char *)back, after, 8)) {
        *(u32 **)nub = table0;
        hook(back - 0xb3f);
    }
    return m;
}

static void swap(void *card, const char *key)                   /* interrupt 0 <-> interrupt 1 */
{
    void *a = dataCast(getProperty(card, key), OSArrayClass), *two[2];
    if (!a || !(two[0] = arrayAt(a, 1)) || !(two[1] = arrayAt(a, 0))) { message = 0; return; }
    if ((a = arrayOf(two, 2, 0))) setObject(card, key, a);
}

static void prepare(void *card, int way)
{
    u32 i;
    if (way == 1) setBytes(card, "device_type", "NVDA,GeForce", 13);
    if (way == 2) {
        message = 1;
        swap(card, "IOInterruptControllers");
        if (message) swap(card, "IOInterruptSpecifiers");
    }
    setProperty(card, "TigerDisplayWay", way == 1 ? "1: the driver sets the card up" : message ? "2: message interrupt" : "2: labels as before");
    if (!tco) return;
    table0 = *(u32 **)card;
    for (i = 0; i < sizeof table / 4; i++) table[i] = table0[(int)i - 2];
    table[2 + 0x500 / 4] = (u32)map_register;
    *(u32 **)card = table + 2;
}

/* 1: a card whose device_type ends in "Parent"; *nv: it is NVIDIA's */
static int labelled(void *card, int *nv)
{
    void *d = dataCast(getProperty(card, "device_type"), OSDataClass);
    const char *p = d ? dataBytes(d) : 0;
    u32 n = d ? dataLength(d) : 0;
    while (n && !p[n - 1]) n--;
    if (n < 11 || strncmp(p + n - 6, "Parent", 6)) return 0;
    *nv = !strncmp(p, "NVDA,", 5);
    return 1;
}

static void td_thread(void *unused)
{
    static const char *const labels[] = { "device_type", "compatible", "NVCAP", "VRAM,totalsize", "built-in",
        "@0,AAPL,boot-display", "@0,built-in", "@0,compatible", "@0,device_type", "@0,display-cfg", "@0,name",
        "@1,built-in", "@1,compatible", "@1,device_type", "@1,display-cfg", "@1,name", "@0,connector-type", 0 };
    char arg[16];
    int i, nv, plain = 0, apple = 0, failed = 0, given = 0, way = 0;
    u32 way1 = 0, way2 = 0, two_d = 0, was;
    void *it, *card;

    for (i = 0; !rootvnode && i < 6000; i++) IOSleep(50);       /* kextd, which loads the graphics drivers, starts seconds after this */
    if (PE_parse_boot_arg("tigergfx", arg) && !strncmp(arg, "off", 3)) {
        IOLog("TigerDisplay: switched off (tigergfx=off), the card keeps its labels\n");
        IOExitThread();
    }
    if (PE_parse_boot_arg("-x", arg) || (PE_parse_boot_arg("tigergfx", arg) && !strncmp(arg, "plain", 5))) plain = 1;
    if (rootvnode) {
        apple = on_disk("/System/Library/Extensions/NVDANV50Hal.kext/Contents/MacOS/NVDANV50Hal");
        way1 = changed(DB ".tigergfx-way1"); way2 = changed(DB ".tigergfx-way2"); two_d = changed(DB ".tigergfx-2d");
        way = way2 ? 2 : 1;                                     /* the one that is in use, or the first */
        if (on_disk(TRYING) && on_disk(KEEPER)) failed = 1;     /* the last start stopped */
        if (two_d && two_d >= (way2 ? way2 : way1) && (way1 || !failed)) plain = 1;     /* a choice, or a start without a picture */
        if (failed && !plain && way1 && ++way > 2) plain = 1;   /* no mark of a way: that start was 1.0.2's, so way 1 */
    }
    it = getMatchingServices(serviceMatching("IOPCIDevice", 0));
    while (it && !tco && (card = getNextObject(it))) bridge(card);
    if (tco) {
        was = inb(tco + 0xc) | inb(tco + 0xd) << 8 | inb(tco + 0xe) << 16;
        if (was) IOLog("TigerDisplay: the last recorded start stopped %s a %s of register 0x%06x (%06x)\n", was >> 23 & 1 ? "after" : "IN",
            was >> 22 & 1 ? "write" : "read", (was & 0x3fffff) << 2, was);
    }
    it = getMatchingServices(serviceMatching("IOPCIDevice", 0));
    while (it && (card = getNextObject(it))) {
        if (!labelled(card, &nv)) continue;
        if (nv && apple && !plain) {
            setProperty(card, "TigerDisplay", "Apple's driver");
            IOLog("TigerDisplay: Apple's NVIDIA driver is on this disk, it gets the card (way %d)\n", way);
            if (!given) prepare(card, way);
            given = 1;
            continue;
        }
        for (i = 0; labels[i]; i++) removeProperty(card, labels[i]);
        setProperty(card, "TigerDisplay", "plain 2D");
        IOLog("TigerDisplay: plain 2D (%s)\n", failed ? "the last start with Apple's driver did not end well" : plain ? "asked for" : "no Apple driver for this card on the disk");
    }
    if (given && tco) IOCreateThread(watch, 0);
    if (given && on_disk(KEEPER)) {
        i = put_mark(way == 1 ? DB ".tigergfx-way1" : DB ".tigergfx-way2");
        i = put_mark(TRYING) && i;
        IOLog("TigerDisplay: %s\n", i ? "a mark for this try is on the disk" : "no mark for this try could be written");
    }
    IOExitThread();
}

int td_start(kmod_info_t *k, void *d) { return IOCreateThread(td_thread, 0) ? 0 : 5; }
int td_stop(kmod_info_t *k, void *d) { return 5; }      /* nothing to stop, and never unloaded under its own thread */
