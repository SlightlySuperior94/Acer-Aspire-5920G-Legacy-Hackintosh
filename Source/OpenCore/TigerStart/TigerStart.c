// TigerStart.efi (30 Dec 2026): lets the 64-bit OpenCore start Mac OS X 10.4.8 and 10.4.9.
// The 64-bit half of Apple's boot.efi in those two carries the 32-bit mark (0x10B) in a PE32+ optional header (0x20B from 10.4.10 on).
// The loader then reads the directory table at the wrong place, applies no relocations, and boot.efi stops on a grey screen.
// When OpenCore starts such a file by its path, this driver reads it, sets the mark right in that copy in memory and hands the copy on.
// Nothing on a disk changes. Every other start (other systems, Windows, tools, drivers) is passed on exactly as it came.
typedef unsigned char U8; typedef unsigned short U16; typedef unsigned int U32; typedef unsigned long long U64;
#define API __attribute__((ms_abi))
typedef U64 (API *FN) ();
#define F(t, o) (*(FN *)((U8 *)(t) + (o)))
enum { BOOT_SERVICES = 0x60 };                                                                 // in the 64-bit system table
enum { ALLOC = 0x40, FREE = 0x48, HANDLE_PROTOCOL = 0x98, LOCATE_PATH = 0xB8, LOAD_IMAGE = 0xC8, CRC = 0x158 };   // boot services
enum { OPEN_VOLUME = 0x08 }; enum { OPEN = 0x08, CLOSE = 0x10, READ = 0x20, SEEK = 0x38 };     // volume; file
static U32 mFs[4] = { 0x964E5B22, 0x11D26459, 0xA000398E, 0x3B7269C9 };                        // EFI_SIMPLE_FILE_SYSTEM_PROTOCOL
static FN mNext; static U8 *mBs;

static U64 ReadAt (void *File, U64 At, U8 *To, U64 Size) { U64 n = Size; return F (File, SEEK) (File, At) == 0 && F (File, READ) (File, &n, To) == 0 && n == Size; }

// the file of a device path, open for reading, or 0
static void *Open (U8 *Path)
{
  void *h, *fs, *dir = 0, *f = 0; U16 name[260]; U32 i, n, at = 0;
  if (F (mBs, LOCATE_PATH) (mFs, &Path, &h) || F (mBs, HANDLE_PROTOCOL) (h, mFs, &fs)) return 0;
  for (; Path[0] == 4 && Path[1] == 4; Path += n) {                                            // the file path parts, put together
    n = Path[2] | (U32)Path[3] << 8;
    if (n < 6 || at + n / 2 > 256) return 0;
    if (at && name[at - 1] != '\\') name[at++] = '\\';
    for (i = 4; i + 1 < n && *(U16 *)(Path + i); i += 2) name[at++] = *(U16 *)(Path + i);
  }
  if (!at || F (fs, OPEN_VOLUME) (fs, &dir)) return 0;
  name[at] = 0;
  if (F (dir, OPEN) (dir, &f, name, (U64)1, (U64)0)) f = 0;
  F (dir, CLOSE) (dir);
  return f;
}

// Apple's two-part file with the wrong mark in its 64-bit part: a corrected copy, else 0
static U8 *Corrected (U8 *Path, U64 *Size)
{
  U32 fat[42], hdr[128], i, at = 0, pe = 0; U64 all = 0; U8 *h, *copy = 0; void *f = Open (Path);
  if (!f) return 0;
  if (ReadAt (f, 0, (U8 *)fat, sizeof fat) && fat[0] == 0x0EF1FAB9 && fat[1] && fat[1] <= 8) {
    for (i = 0; i < fat[1]; i++) {                                                              // 5 words a part: cpu, model, place, length, alignment
      if ((U64)fat[4 + 5 * i] + fat[5 + 5 * i] > all) all = (U64)fat[4 + 5 * i] + fat[5 + 5 * i];
      if (fat[2 + 5 * i] == 0x01000007) at = fat[4 + 5 * i];
    }
    if (at && all < 0x400000 && at + sizeof hdr <= all && ReadAt (f, at, (U8 *)hdr, sizeof hdr) && *(U16 *)hdr == 0x5A4D && (pe = hdr[15]) <= sizeof hdr - 0x88) {
      h = (U8 *)hdr + pe;
      if (*(U32 *)h == 0x4550 && *(U16 *)(h + 4) == 0x8664 && *(U16 *)(h + 20) == 0xF0          // PE, x86-64, optional header as long as a PE32+ one
          && *(U16 *)(h + 24) == 0x10B && *(U32 *)(h + 132) == 16                               // marked PE32, 16 directories where PE32+ counts them
          && F (mBs, ALLOC) ((U64)4, all, &copy) == 0) {
        if (ReadAt (f, 0, copy, all)) *(U16 *)(copy + at + pe + 24) = 0x20B; else { F (mBs, FREE) (copy); copy = 0; }
      } else copy = 0;
    }
  }
  F (f, CLOSE) (f); *Size = all;
  return copy;
}

static U64 API Load (U64 Policy, void *Parent, U8 *Path, U8 *Image, U64 Size, void **Handle)
{
  U64 n = 0, s; U8 *copy = !Image && Path ? Corrected (Path, &n) : 0;
  s = mNext (Policy, Parent, Path, copy ? copy : Image, copy ? n : Size, Handle);
  if (copy) F (mBs, FREE) (copy);
  return s;
}

U64 API efi_main (void *Handle __attribute__((unused)), U8 *System)
{
  U32 crc = 0;
  mBs = *(U8 **)(System + BOOT_SERVICES);
  mNext = F (mBs, LOAD_IMAGE); F (mBs, LOAD_IMAGE) = (FN)Load;
  *(U32 *)(mBs + 16) = 0;                                                                       // the table's checksum
  if (F (mBs, CRC) (mBs, (U64)*(U32 *)(mBs + 12), &crc) == 0) *(U32 *)(mBs + 16) = crc;
  return 0;
}
