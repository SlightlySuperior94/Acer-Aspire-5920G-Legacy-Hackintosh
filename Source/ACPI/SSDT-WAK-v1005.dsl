/*
 * Acer Aspire 5920G - _WAK wrapper (v1005, 14 Nov 2026).
 * The DSDT _WAK (renamed to XWAK by config.plist) returns an integer; return the two-element package instead.
 * The firmware method runs first: it copies \_SB.WLAN / \_SB.BTEN (kept at 1 by SSDT-RADIO v5) into EC 0x60, which
 * re-arms the wireless / Bluetooth button gates.
 * v1004 also called SSDT-RADIO's RFRS here: two software SMIs (0x91) that talk to the EC over its second port
 * (0x68/0x6C) in the middle of the ACPI wake, while the EC is still finishing its own resume. A BIOS SMI handler that
 * waits for the EC without a timeout freezes every CPU (no pointer, nothing logged) - removed. The radios keep their
 * state through S3 (the EC stays powered and holds WLST / BLTS and W_DISABLE#), so there is nothing to re-apply.
 * Compile with: iasl -oE, then strip External opcodes.
 */
DefinitionBlock ("", "SSDT", 2, "ACER", "WAK2", 0x00001005)
{
    External (XWAK, MethodObj)

    Method (_WAK, 1, NotSerialized)
    {
        If (LNot (_OSI ("Darwin")))      /* Windows/Linux: the firmware _WAK as is */
        {
            Return (\XWAK (Arg0))
        }
        If (CondRefOf (\XWAK))
        {
            \XWAK (Arg0)
        }
        Return (Package (0x02) { Zero, Zero })
    }
}
