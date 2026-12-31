// NoCaches.efi (a5920g-4): a picker entry. Switches "the next start without caches" on, or off again, and goes back to the picker.
#include <Uefi.h>
#include "HibernateGuard.h"
EFI_STATUS EFIAPI Main (EFI_HANDLE Me, EFI_SYSTEM_TABLE *St)
{
  EFI_GUID g = APPLE_GUID; UINT8 one = 1; UINTN n = 1; EFI_RUNTIME_SERVICES *rt = St->RuntimeServices;
  BOOLEAN on = !EFI_ERROR (rt->GetVariable (FLAG_NAME, &g, NULL, &n, &one));
  one = 1;
  rt->SetVariable (FLAG_NAME, &g, EFI_VARIABLE_BOOTSERVICE_ACCESS, on ? 0 : 1, &one);
  St->ConOut->ClearScreen (St->ConOut);
  St->ConOut->OutputString (St->ConOut, on ? L"\r\n  Caches are back on.\r\n"
    : L"\r\n  Caches are off for this start.\r\n  Now choose 10.4 to 10.9 in the picker. Newer systems start as always.\r\n");
  St->BootServices->Stall (2500000);
  return EFI_SUCCESS;
}
