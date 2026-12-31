// HibernateGuard.efi (a5920g-4, 29 Dec 2026): an OpenCore driver, loaded after the saved NVRAM and before OpenCore looks for a
// hibernate wake (OpenCore.c: OcLoadNvramSupport, OcLoadUefiSupport, OcMiscLateInit).
//  1. A hibernate record is used once, and only when the disk really holds an image. Apple's boot.efi RESTARTS the machine when a
//     record leads to no usable image, so a record that stays behind stops every OS X from starting, for good.
//     The record is a file of its own, NVRAM\hibernate.rec. Without this driver nothing reads it: an ordinary start.
//  2. After NoCaches.efi was picked, 10.4 to 10.9 do not get their kernel cache or mkext, so OpenCore starts them cacheless.
#include <Uefi.h>
#include <Protocol/BlockIo.h>
#include <Protocol/DevicePath.h>
#include <Protocol/LoadedImage.h>
#include <Protocol/SimpleFileSystem.h>
#include <Guid/GlobalVariable.h>
#include "HibernateGuard.h"

STATIC EFI_GUID mBlockIo = EFI_BLOCK_IO_PROTOCOL_GUID, mPath = EFI_DEVICE_PATH_PROTOCOL_GUID, mImage = EFI_LOADED_IMAGE_PROTOCOL_GUID,
  mFs = EFI_SIMPLE_FILE_SYSTEM_PROTOCOL_GUID, mApple = APPLE_GUID, mGlobal = EFI_GLOBAL_VARIABLE;
STATIC EFI_BOOT_SERVICES *gBS; STATIC EFI_RUNTIME_SERVICES *gRT;
#define NVATTR (EFI_VARIABLE_NON_VOLATILE | EFI_VARIABLE_BOOTSERVICE_ACCESS | EFI_VARIABLE_RUNTIME_ACCESS)

void *memcpy (void *d, const void *s, __SIZE_TYPE__ n) { volatile UINT8 *a = d; const UINT8 *b = s; while (n--) *a++ = *b++; return d; }
void *memset (void *d, int c, __SIZE_TYPE__ n) { volatile UINT8 *a = d; while (n--) *a++ = (UINT8)c; return d; }
STATIC BOOLEAN Same (CONST VOID *A, CONST VOID *B, UINTN N) { CONST UINT8 *a = A, *b = B; while (N--) if (*a++ != *b++) return FALSE; return TRUE; }

// ---- the hibernate record -------------------------------------------------------------------------------------------------
STATIC BOOLEAN HasVar (CHAR16 *Name, EFI_GUID *Guid) { UINTN n = 0; return gRT->GetVariable (Name, Guid, NULL, &n, NULL) == EFI_BUFFER_TOO_SMALL; }

STATIC VOID Drop (CHAR16 *Name, EFI_GUID *Guid)
{
  UINT8 b[1024]; UINTN n = sizeof (b); UINT32 at = 0; EFI_STATUS s;
  s = gRT->GetVariable (Name, Guid, &at, &n, b);
  if (s == EFI_NOT_FOUND) return;
  if (EFI_ERROR (s)) at = NVATTR;
  gRT->SetVariable (Name, Guid, at, 0, NULL);
}

STATIC BOOLEAN ReadRec (EFI_FILE_PROTOCOL *Root, HIB_REC *R)
{
  EFI_FILE_PROTOCOL *f; UINTN n = sizeof (*R); UINT32 crc = 0; EFI_STATUS s;
  if (EFI_ERROR (Root->Open (Root, &f, REC_PATH, EFI_FILE_MODE_READ, 0))) return FALSE;
  s = f->Read (f, &n, R); f->Close (f);
  if (EFI_ERROR (s) || n != sizeof (*R) || !Same (R->Magic, REC_MAGIC, 8)) return FALSE;
  if (R->ImageLen < 8 || R->BootLen < 32 || (UINTN)R->ImageLen + R->BootLen > sizeof (R->Data)) return FALSE;
  gBS->CalculateCrc32 (&R->ImageLen, sizeof (*R) - OFFSET_OF (HIB_REC, ImageLen) - 4, &crc);
  return crc == R->Crc;
}

// one sector, same size and place, then read again through a new handle: TRUE only when the disk says "used"
STATIC BOOLEAN MarkUsed (EFI_FILE_PROTOCOL *Root, HIB_REC *R)
{
  EFI_FILE_PROTOCOL *f; UINTN n = sizeof (*R); EFI_STATUS s; HIB_REC again;
  if (EFI_ERROR (Root->Open (Root, &f, REC_PATH, EFI_FILE_MODE_READ | EFI_FILE_MODE_WRITE, 0))) return FALSE;
  R->State = REC_USED;
  s = f->Write (f, &n, R);
  if (!EFI_ERROR (s)) s = f->Flush (f);
  f->Close (f);
  return !EFI_ERROR (s) && n == sizeof (*R) && ReadRec (Root, &again) && again.State == REC_USED;
}

STATIC EFI_DEVICE_PATH_PROTOCOL *Node (UINT8 *P, UINTN Len, UINT8 Type, UINT8 Sub, UINTN Min)
{
  UINTN i = 0, n;
  while (i + 4 <= Len) {
    n = P[i + 2] | (UINTN)P[i + 3] << 8;
    if (n < 4 || i + n > Len || P[i] == END_DEVICE_PATH_TYPE) return NULL;
    if (P[i] == Type && P[i + 1] == Sub && n >= Min) return (EFI_DEVICE_PATH_PROTOCOL *)(P + i);
    i += n;
  }
  return NULL;
}

// xnu writes "emis" into the image's header at a sleep and spoils it at the wake
STATIC BOOLEAN ImageThere (HIB_REC *R)
{
  UINT8 *boot = R->Data + R->ImageLen, *p, *buf = NULL; UINTN i, k, n, count = 0; UINT64 off = 0, lba; CHAR16 c; BOOLEAN ok = FALSE;
  EFI_DEVICE_PATH_PROTOCOL *file; HARDDRIVE_DEVICE_PATH hd, *h; EFI_HANDLE *all = NULL; EFI_BLOCK_IO_PROTOCOL *b;
  file = Node (R->Data, R->ImageLen, MEDIA_DEVICE_PATH, MEDIA_FILEPATH_DP, 6);         // the image's place on the whole disk, in hex
  if (file == NULL) return FALSE;
  p = (UINT8 *)file; n = (p[2] | (UINTN)p[3] << 8);
  for (i = 4; i + 1 < n; i += 2) {
    c = p[i] | p[i + 1] << 8;
    if (c >= '0' && c <= '9') off = off << 4 | (c - '0');
    else if ((c | 32) >= 'a' && (c | 32) <= 'f') off = off << 4 | ((c | 32) - 'a' + 10);
    else break;
  }
  for (i = 6; i + 1 < R->BootLen && (boot[i] | boot[i + 1]); i += 2) { }              // over the entry's name
  i += 2;
  if (off == 0 || i >= R->BootLen) return FALSE;
  h = (HARDDRIVE_DEVICE_PATH *)Node (boot + i, R->BootLen - i, MEDIA_DEVICE_PATH, MEDIA_HARDDRIVE_DP, sizeof (hd));
  if (h == NULL) return FALSE;
  memcpy (&hd, h, sizeof (hd));
  if (EFI_ERROR (gBS->LocateHandleBuffer (ByProtocol, &mBlockIo, NULL, &count, &all))) return FALSE;
  for (k = 0; k < count && !ok; k++) {
    if (EFI_ERROR (gBS->HandleProtocol (all[k], &mPath, (VOID **)&p)) || EFI_ERROR (gBS->HandleProtocol (all[k], &mBlockIo, (VOID **)&b))) continue;
    h = (HARDDRIVE_DEVICE_PATH *)Node (p, 4096, MEDIA_DEVICE_PATH, MEDIA_HARDDRIVE_DP, sizeof (hd));
    if (h == NULL || !Same (h->Signature, hd.Signature, 16) || !b->Media->MediaPresent || b->Media->BlockSize < 512 || b->Media->BlockSize > 4096) continue;
    lba = off / b->Media->BlockSize;
    if (off % b->Media->BlockSize || lba < hd.PartitionStart || lba - hd.PartitionStart > b->Media->LastBlock) continue;
    if (EFI_ERROR (gBS->AllocatePages (AllocateAnyPages, EfiBootServicesData, 1, (EFI_PHYSICAL_ADDRESS *)&buf))) break;
    if (!EFI_ERROR (b->ReadBlocks (b, b->Media->MediaId, lba - hd.PartitionStart, b->Media->BlockSize, buf)))
      for (i = 0; i < 512; i += 4) if (Same (buf + i, "emis", 4)) ok = TRUE;
    gBS->FreePages ((EFI_PHYSICAL_ADDRESS)(UINTN)buf, 1);
  }
  gBS->FreePool (all);
  return ok;
}

STATIC CONST CHAR8 *Guard (EFI_HANDLE Me)
{
  EFI_LOADED_IMAGE_PROTOCOL *li; EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *fs; EFI_FILE_PROTOCOL *root; HIB_REC r; BOOLEAN old;
  STATIC UINT8 dummy[44] = { 'A', 'A', 'P', 'L', 1 }; UINT16 next = 0x82; CONST CHAR8 *say;

  // whatever an earlier start, another system or an older version left in the saved NVRAM
  old = HasVar (L"IOHibernateRTCVariables", &mApple) || HasVar (L"boot-signature", &mApple) || HasVar (L"boot-switch-vars", &mApple);
  Drop (L"IOHibernateRTCVariables", &mApple); Drop (L"boot-signature", &mApple); Drop (L"boot-image-key", &mApple);
  Drop (L"boot-switch-vars", &mApple); Drop (L"boot-image", &mApple);
  if (old) { Drop (L"BootNext", &mGlobal); Drop (L"Boot0082", &mGlobal); }

  // OpenCore loads drivers from memory: its own image, the parent, knows the EFI partition
  if (EFI_ERROR (gBS->HandleProtocol (Me, &mImage, (VOID **)&li)) || li->ParentHandle == NULL
      || EFI_ERROR (gBS->HandleProtocol (li->ParentHandle, &mImage, (VOID **)&li)) || li->DeviceHandle == NULL
      || EFI_ERROR (gBS->HandleProtocol (li->DeviceHandle, &mFs, (VOID **)&fs)) || EFI_ERROR (fs->OpenVolume (fs, &root)))
    return "ordinary: EFI partition not found";
  if (!ReadRec (root, &r)) say = old ? "ordinary: old record dropped" : "ordinary: no record";
  else if (!ImageThere (&r)) say = "ordinary: no image";
  else if (r.State != REC_READY) say = "ordinary: image was tried before";
  else if (!MarkUsed (root, &r)) say = "ordinary: record could not be marked";
  else {
    gRT->SetVariable (L"boot-image", &mApple, NVATTR, r.ImageLen, r.Data);
    gRT->SetVariable (L"IOHibernateRTCVariables", &mApple, NVATTR, sizeof (dummy), dummy);
    gRT->SetVariable (L"Boot0082", &mGlobal, NVATTR, r.BootLen, r.Data + r.ImageLen);
    gRT->SetVariable (L"BootNext", &mGlobal, NVATTR, sizeof (next), &next);
    say = "resume";
  }
  root->Close (root);
  return say;
}

// ---- one start without caches ---------------------------------------------------------------------------------------------
// Each file system driver has its own Open, so each gets its own stand-in. Nothing is replaced unless NoCaches.efi was picked.
#define SLOTS 8
STATIC EFI_SIMPLE_FILE_SYSTEM_PROTOCOL_OPEN_VOLUME mVol[SLOTS]; STATIC EFI_FILE_OPEN mOpen[SLOTS]; STATIC VOID *mReg; STATIC EFI_EVENT mEvent;

STATIC BOOLEAN Holds (CONST CHAR16 *S, CONST CHAR8 *W)
{
  UINTN i; CHAR16 a, b;
  for ( ; *S; S++) {
    for (i = 0; W[i]; i++) {
      a = S[i]; b = W[i]; if (a >= 'A' && a <= 'Z') a |= 32; if (b >= 'A' && b <= 'Z') b |= 32;
      if (a != b) break;
    }
    if (!W[i]) return TRUE;
  }
  return FALSE;
}

STATIC BOOLEAN There (EFI_FILE_PROTOCOL *Dir, EFI_FILE_OPEN Open, CHAR16 *Name)
{
  EFI_FILE_PROTOCOL *f;
  if (EFI_ERROR (Open (Dir, &f, Name, EFI_FILE_MODE_READ, 0))) return FALSE;
  f->Close (f); return TRUE;
}

STATIC EFI_STATUS OpenN (UINTN N, EFI_FILE_OPEN Mine, EFI_FILE_PROTOCOL *This, EFI_FILE_PROTOCOL **New, CHAR16 *Name, UINT64 Mode, UINT64 Attr)
{
  EFI_STATUS s;
  // 10.4 to 10.9 have \mach_kernel; 10.10 and later have \System\Library\Kernels\kernel and no cacheless way in OpenCore
  if (Name != NULL && Mode == EFI_FILE_MODE_READ
      && (Holds (Name, "Extensions.mkext") || ((Holds (Name, "com.apple.kext.caches") || Holds (Name, "com.apple.kernelcaches")) && Holds (Name, "kernelcache")))
      && There (This, mOpen[N], L"\\mach_kernel") && !There (This, mOpen[N], L"\\System\\Library\\Kernels\\kernel"))
    return EFI_NOT_FOUND;
  s = mOpen[N] (This, New, Name, Mode, Attr);
  if (!EFI_ERROR (s) && (*New)->Open == mOpen[N]) (*New)->Open = Mine;
  return s;
}
STATIC EFI_STATUS VolN (UINTN N, EFI_FILE_OPEN Mine, EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *This, EFI_FILE_PROTOCOL **Root)
{
  EFI_STATUS s = mVol[N] (This, Root);
  if (EFI_ERROR (s) || !HasVar (FLAG_NAME, &mApple) || (*Root)->Open == Mine) return s;
  mOpen[N] = (*Root)->Open; (*Root)->Open = Mine;
  return s;
}
#define SLOT(N) \
  STATIC EFI_STATUS EFIAPI Open##N (EFI_FILE_PROTOCOL *T, EFI_FILE_PROTOCOL **O, CHAR16 *F, UINT64 M, UINT64 A) { return OpenN (N, Open##N, T, O, F, M, A); } \
  STATIC EFI_STATUS EFIAPI Vol##N (EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *T, EFI_FILE_PROTOCOL **R) { return VolN (N, Open##N, T, R); }
SLOT (0) SLOT (1) SLOT (2) SLOT (3) SLOT (4) SLOT (5) SLOT (6) SLOT (7)
STATIC EFI_SIMPLE_FILE_SYSTEM_PROTOCOL_OPEN_VOLUME mNew[SLOTS] = { Vol0, Vol1, Vol2, Vol3, Vol4, Vol5, Vol6, Vol7 };

STATIC VOID EFIAPI OnFs (EFI_EVENT E, VOID *C)
{
  EFI_HANDLE h; UINTN n, i; EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *fs;
  for (;;) {
    n = sizeof (h);
    if (EFI_ERROR (gBS->LocateHandle (ByRegisterNotify, NULL, mReg, &n, &h))) return;
    if (EFI_ERROR (gBS->HandleProtocol (h, &mFs, (VOID **)&fs))) continue;
    for (i = 0; i < SLOTS && fs->OpenVolume != mNew[i]; i++) { }
    if (i < SLOTS) continue;
    for (i = 0; i < SLOTS && mVol[i] != NULL && mVol[i] != fs->OpenVolume; i++) { }
    if (i < SLOTS) { mVol[i] = fs->OpenVolume; fs->OpenVolume = mNew[i]; }
  }
}

EFI_STATUS EFIAPI Main (EFI_HANDLE Me, EFI_SYSTEM_TABLE *St)
{
  CONST CHAR8 *say; UINTN n;
  gBS = St->BootServices; gRT = St->RuntimeServices;
  say = Guard (Me);
  for (n = 0; say[n]; n++) { }
  Drop (L"hibernate-guard", &mApple);
  gRT->SetVariable (L"hibernate-guard", &mApple, NVATTR, n, (VOID *)say);      // "nvram hibernate-guard" in OS X says what it did
  if (!EFI_ERROR (gBS->CreateEvent (EVT_NOTIFY_SIGNAL, TPL_CALLBACK, OnFs, NULL, &mEvent)))
    gBS->RegisterProtocolNotify (&mFs, mEvent, &mReg);
  return EFI_SUCCESS;
}
