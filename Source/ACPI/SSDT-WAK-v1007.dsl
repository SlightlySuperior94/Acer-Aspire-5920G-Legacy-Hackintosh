/*
 * Acer Aspire 5920G - _WAK wrapper (v1007, 26 Nov 2026).
 * The DSDT _WAK (renamed to XWAK by config.plist) returns an integer; return the two-element package instead.
 * The firmware method still runs: it copies \_SB.WLAN / \_SB.BTEN (kept at 1 by SSDT-RADIO v5) into EC 0x60, which
 * re-arms the wireless / Bluetooth button gates. CFGD (read by XWAK) is SSDT-PMVARS' zero, or the OEM CpuPm value.
 * v1006: SATA port enables. The BIOS S3 resume path leaves ICH8M PCS (D31:F2 0x92) at 0x8004 - port 0 (the boot SSD)
 * disabled - where cold boot sets 0x8105. The AHCI driver then waits on a port that has no link and the machine
 * comes back to a frozen desktop. SMC5920G 1.5.3 restores it at IOPlatformWakeAction on 10.6.x (verified 14 Nov
 * 18:18, "PCS 8004 ... port enables restored"); this does the same for every release (10.5, 10.7-10.11), as
 * Linux's ahci PCS quirk does. _INI records the boot port enables and the SATA mode (MAP bits 7:6); _WAK sets back
 * any enable the resume path cleared, only if the controller is present and still in the boot mode.
 * v1004 also called SSDT-RADIO's RFRS here: two software SMIs (0x91) that talk to the EC over its second port
 * (0x68/0x6C) in the middle of the ACPI wake, while the EC is still finishing its own resume. A BIOS SMI handler that
 * waits for the EC without a timeout freezes every CPU (no pointer, nothing logged) - removed. The radios keep their
 * state through S3 (the EC stays powered and holds WLST / BLTS and W_DISABLE#), so there is nothing to re-apply.
 * v1007: the button gates at the source. XWAK copies NVS \_SB.WLAN / \_SB.BTEN into EC 0x60 bits 0 / 1, and the S3
 * resume path can hand those NVS bits back as 0: the wireless / Bluetooth buttons were then ignored until SMC5920G
 * re-armed the gates (1.5.6+, up to 3 s after the wake, or never without the kext). SSDT-RADIO v6's RFPW sets the two
 * NVS bits just before XWAK, so XWAK itself opens the gates. Memory writes only: no SMI, no EC access is added here
 * (XWAK's own three EC writes are unchanged).
 * Compile with: iasl -oE, then strip External opcodes.
 */
DefinitionBlock ("", "SSDT", 2, "ACER", "WAK2", 0x00001007)
{
    External (XWAK, MethodObj)
    External (\_SB.PCI0.SATA, DeviceObj)
    External (\_SB.PCI0.LPCB.EC0.RFPW, MethodObj)

    Scope (\_SB.PCI0.SATA)
    {
        OperationRegion (PCSR, PCI_Config, 0x90, 0x04)
        Field (PCSR, ByteAcc, NoLock, Preserve)
        {
            SMAP,   8
        }
        Field (PCSR, WordAcc, NoLock, Preserve)
        {
            Offset (0x02),
            PCSV,   16
        }
        Name (PCSB, Zero)           /* boot port enables (PCS bits 5:0) */
        Name (MAPB, Zero)           /* boot SATA mode (MAP bits 7:6) */

        Method (_INI, 0, NotSerialized)
        {
            Store (PCSV, Local0)
            If (LNotEqual (Local0, 0xFFFF))
            {
                Store (And (Local0, 0x3F), PCSB)
                Store (And (SMAP, 0xC0), MAPB)
            }
        }

        /* Returns the enables it set back (0 = nothing to do). */
        Method (PCSF, 0, Serialized)
        {
            Store (PCSV, Local0)
            If (LOr (LEqual (Local0, 0xFFFF), LEqual (PCSB, Zero)))
            {
                Return (Zero)
            }
            If (LNotEqual (And (SMAP, 0xC0), MAPB))
            {
                Return (Zero)
            }
            And (PCSB, Not (Local0), Local1)
            And (Local1, 0x3F, Local1)
            If (Local1)
            {
                Store (Or (Local0, Local1), PCSV)
            }
            Return (Local1)
        }
    }

    Method (_WAK, 1, NotSerialized)
    {
        If (LNot (_OSI ("Darwin")))      /* Windows/Linux: the firmware _WAK as is */
        {
            Return (\XWAK (Arg0))
        }
        \_SB.PCI0.SATA.PCSF ()
        If (LAnd (LOr (LEqual (Arg0, 0x03), LEqual (Arg0, 0x04)), CondRefOf (\_SB.PCI0.LPCB.EC0.RFPW)))
        {
            \_SB.PCI0.LPCB.EC0.RFPW ()      /* SSDT-RADIO v6: NVS gate bits = 1, XWAK copies them to the EC */
        }
        If (CondRefOf (\XWAK))
        {
            \XWAK (Arg0)
        }
        Return (Package (0x02) { Zero, Zero })
    }
}
