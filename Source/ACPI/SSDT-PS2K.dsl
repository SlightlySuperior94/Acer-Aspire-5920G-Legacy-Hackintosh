/*
 * SSDT-PS2K (27 Nov 2026): tells VoodooPS2 which laptop this is, on every Mac OS X release.
 *
 * VoodooPS2 1.9.2 picks its Acer 5920G settings (the e / Web / Mail keys as F18 / F20 / 0x66 for AspireSMC, the
 * three-finger swipes, the faster pointer without software smoothing, the touch media pad keys) from the DSDT's
 * OEM ID and table ID ("INTEL" / "CRESTLNE" -> "Acer5920G" in its Platform Profile). It reads them from the
 * "ACPI Tables" property of AppleACPIPlatformExpert, which 10.11 El Capitan no longer publishes (27 Nov logs:
 * present on 10.9, absent on 10.11), so El Capitan fell back to the Default profile: the e key and the Web key did
 * nothing, no gestures, and the old pointer speed (Resolution 2000, SmoothInput Yes in ioreg).
 * RehabMan's own override is "RM,oem-id" / "RM,oem-table-id" on the keyboard's ACPI device, read before the DSDT;
 * it carries the same two values the DSDT has, so every release gets the same profile as 10.9 does now.
 * Only Darwin is answered; other systems get an empty function list.
 */
DefinitionBlock ("", "SSDT", 2, "ACER", "PS2K", 0x00001000)
{
    External (_SB_.PCI0.LPCB.PS2K, DeviceObj)

    Scope (_SB.PCI0.LPCB.PS2K)
    {
        Method (_DSM, 4, NotSerialized)  // _DSM: Device-Specific Method
        {
            If (!_OSI ("Darwin"))
            {
                Return (Buffer (One) { 0x00 })
            }

            If (!Arg2)
            {
                Return (Buffer (One) { 0x03 })
            }

            Return (Package (0x04)
            {
                "RM,oem-id",
                "INTEL",
                "RM,oem-table-id",
                "CRESTLNE"
            })
        }
    }
}
