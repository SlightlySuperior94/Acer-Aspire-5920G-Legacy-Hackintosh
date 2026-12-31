/*
 * Model31-Tiger 1.0.0 (31 Dec 2026): Mac OS X 10.4 alone sees the Acer as a MacBookPro3,1.
 *
 * Owner, 31 Dec 2026: "let's have tiger specifically use a macbook pro 3,1 smbios even in all releases 4,1 that we're
 * using now". OpenCore has one PlatformInfo per config (MacBookPro4,1 here, which 10.5 and later need), so the model is
 * corrected inside Tiger. 10.4.11 knows the MacBookPro3,1 (it shipped with 10.4.9 / 10.4.10, build 8R3xxx) and does not
 * know the 4,1: ACPI_SMC_PlatformPlugin 2.7.3d4's profile list ends at MacBookPro3,1.
 *
 * Where 10.4 takes the model from (read in Apple's 10.4.11 files, 31 Dec 2026):
 *   - the device tree root's "model" and "compatible" (written by boot.efi from the firmware's Model): what
 *     IOPlatformExpert::getModelName and so the platform plug-in and System Profiler read;
 *   - the SMBIOS table (/efi/configuration-table/EB9D2D31-...): AppleSMBIOS 1.0.12 publishes product-name, version
 *     and the rest from it. It matches the IOPlatformDevice "bios" in the match category "AppleSMBIOS".
 * Two personalities, both only probe and never attach (probe returns 0, so nothing of Apple's is displaced):
 *   - on the IOPlatformExpertDevice: the root's "model" / "compatible" / name and /efi/platform's "Model";
 *   - on "bios", in AppleSMBIOS's own category with a higher score, so IOKit asks this driver first: the model, board
 *     and firmware strings of the SMBIOS table are changed in memory, then Apple's AppleSMBIOS starts and reads them.
 * Every replacement has the length of what it replaces, so no table offset or length moves; the SMBIOS entry point's
 * checksums cover the entry point only. Other systems are not touched: OpenCore adds this kext for Darwin 8 only and
 * the code checks version_major itself. Boot-arg model31=off leaves everything as it is.
 */
#include <IOKit/IOService.h>
#include <IOKit/IOLib.h>
#include <IOKit/IODeviceTreeSupport.h>
#include <IOKit/IOMemoryDescriptor.h>
#include <libkern/c++/OSData.h>

extern "C" {
extern const int version_major;
boolean_t PE_parse_boot_arg(const char *arg_string, void *arg_ptr);   /* 10.4 has no PE_parse_boot_argn */
int strcmp(const char *, const char *);
/* 10.4 i386: IOPhysicalAddress and IOByteCount are unsigned long ('m'); called by name, not through this SDK's types */
IOMemoryDescriptor *_ZN18IOMemoryDescriptor19withPhysicalAddressEmm11IODirection(UInt32 address, UInt32 length, IODirection dir);
UInt32 _ZN18IOMemoryDescriptor9readBytesEmPvm(IOMemoryDescriptor *, UInt32 offset, void *bytes, UInt32 length);
UInt32 _ZN18IOMemoryDescriptor10writeBytesEmPKvm(IOMemoryDescriptor *, UInt32 offset, const void *bytes, UInt32 length);
}

#define M31_VER "1.0.0"

/* what OpenCore's MacBookPro4,1 writes -> the MacBookPro3,1 (15 inch) value; each pair has one length */
static const char *const kPairs[][2] = {
    { "MacBookPro4,1",                 "MacBookPro3,1" },
    { "Mac-F42C89C8",                  "Mac-F4238BC8" },
    { "MBP41.88Z.00C1.B03.0802271651", "MBP31.88Z.0070.B07.0803051658" },
    { "02/27/08",                      "03/05/08" },
};
enum { kPairCount = sizeof(kPairs) / sizeof(kPairs[0]) };

static UInt32 slen(const char *s) { UInt32 n = 0; while (s[n]) n++; return n; }

/* replaces every pair in b[0..n), as plain text (wide = 1) or as UTF-16LE (wide = 2); returns the number of changes */
static int swapText(UInt8 *b, UInt32 n, int wide)
{
    int changes = 0;
    for (int p = 0; p < kPairCount; p++) {
        const char *from = kPairs[p][0], *to = kPairs[p][1];
        UInt32 l = slen(from);
        if (l != slen(to) || l * wide > n) continue;
        for (UInt32 i = 0; i + l * wide <= n; i++) {
            UInt32 k = 0;
            while (k < l && b[i + k * wide] == (UInt8)from[k] && (wide == 1 || b[i + k * wide + 1] == 0)) k++;
            if (k < l) continue;
            for (k = 0; k < l; k++) b[i + k * wide] = (UInt8)to[k];
            changes++;
            i += l * wide - 1;
        }
    }
    return changes;
}

/* one OSData property of one registry entry */
static int fixProperty(IORegistryEntry *e, const char *key)
{
    OSData *d = e ? OSDynamicCast(OSData, e->getProperty(key)) : 0;
    UInt32 n = d ? d->getLength() : 0;
    if (!n || n > 512) return 0;
    UInt8 b[512];
    bcopy(d->getBytesNoCopy(), b, n);
    int c = swapText(b, n, 1) + swapText(b, n, 2);
    if (c) e->setProperty(key, b, n);
    return c;
}

static int fixTree(void)
{
    int c = 0;
    IORegistryEntry *root = IORegistryEntry::fromPath("/", gIODTPlane);
    if (root) {
        c += fixProperty(root, "model") + fixProperty(root, "compatible") + fixProperty(root, "board-id");
        const char *nm = root->getName();
        if (nm && !strcmp(nm, kPairs[0][0])) { root->setName(kPairs[0][1]); c++; }
        root->release();
    }
    IORegistryEntry *pl = IORegistryEntry::fromPath("/efi/platform", gIODTPlane);
    if (pl) { c += fixProperty(pl, "Model") + fixProperty(pl, "board-id"); pl->release(); }
    return c;
}

/* the SMBIOS structure table, in place; -1 when it could not be found or read */
static int fixSMBIOS(void)
{
    IORegistryEntry *t = IORegistryEntry::fromPath("/efi/configuration-table/EB9D2D31-2D88-11D3-9A16-0090273FC14D", gIODTPlane);
    OSData *d = t ? OSDynamicCast(OSData, t->getProperty("table")) : 0;
    UInt32 eps = (d && d->getLength() >= 4) ? *(const UInt32 *)d->getBytesNoCopy() : 0;
    bool high = d && d->getLength() >= 8 && ((const UInt32 *)d->getBytesNoCopy())[1] != 0;
    if (t) t->release();
    if (!eps || high) return -1;

    UInt8 h[32];
    IOMemoryDescriptor *m = _ZN18IOMemoryDescriptor19withPhysicalAddressEmm11IODirection(eps, sizeof(h), kIODirectionOutIn);
    if (!m) return -1;
    UInt32 got = _ZN18IOMemoryDescriptor9readBytesEmPvm(m, 0, h, sizeof(h));
    m->release();
    if (got != sizeof(h) || h[0] != '_' || h[1] != 'S' || h[2] != 'M' || h[3] != '_' ||
        h[16] != '_' || h[17] != 'D' || h[18] != 'M' || h[19] != 'I' || h[20] != '_') return -1;
    UInt32 len = h[22] | (h[23] << 8);
    UInt32 addr = h[24] | (h[25] << 8) | (h[26] << 16) | ((UInt32)h[27] << 24);
    if (!addr || len < 8) return -1;

    UInt8 *b = (UInt8 *)IOMalloc(len), *o = (UInt8 *)IOMalloc(len);
    int c = -1;
    m = (b && o) ? _ZN18IOMemoryDescriptor19withPhysicalAddressEmm11IODirection(addr, len, kIODirectionOutIn) : 0;
    if (m && _ZN18IOMemoryDescriptor9readBytesEmPvm(m, 0, b, len) == len) {
        bcopy(b, o, len);
        c = swapText(b, len, 1);
        /* only the runs that changed are written back */
        for (UInt32 i = 0; c > 0 && i < len; i++) {
            if (b[i] == o[i]) continue;
            UInt32 j = i;
            while (j < len && b[j] != o[j]) j++;
            if (_ZN18IOMemoryDescriptor10writeBytesEmPKvm(m, i, b + i, j - i) != j - i) { c = -1; break; }
            i = j;
        }
    }
    if (m) m->release();
    if (b) IOFree(b, len);
    if (o) IOFree(o, len);
    return c;
}

class Model31Tiger : public IOService {
    OSDeclareDefaultStructors(Model31Tiger)
public:
    virtual IOService *probe(IOService *provider, SInt32 *score);
};
OSDefineMetaClassAndStructors(Model31Tiger, IOService)

IOService *Model31Tiger::probe(IOService *provider, SInt32 *score)
{
    char off[64];
    off[0] = 0;
    if (version_major != 8) return 0;                       /* Mac OS X 10.4 only */
    PE_parse_boot_arg("model31", off);
    if (!strcmp(off, "off")) {
        IOLog("Model31-Tiger " M31_VER ": off (model31=off), Tiger stays a MacBookPro4,1\n");
        return 0;
    }
    int tree = fixTree();
    const char *nm = provider ? provider->getName() : 0;
    if (nm && !strcmp(nm, "bios")) {
        int smb = fixSMBIOS();
        if (smb < 0) IOLog("Model31-Tiger " M31_VER ": SMBIOS table not found or not readable, left as it is\n");
        else IOLog("Model31-Tiger " M31_VER ": SMBIOS table says MacBookPro3,1 now (%d strings changed), before AppleSMBIOS reads it\n", smb);
    } else {
        IOLog("Model31-Tiger " M31_VER ": Tiger runs as a MacBookPro3,1 (%d device tree values changed)\n", tree);
    }
    return 0;                                               /* never attaches */
}
