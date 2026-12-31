/*
 * Acer Aspire 5920G - LCD as an ACPIBacklight "backlight" device.
 * ACPIBacklight binds to this device directly (it has _BCL/_BCM/_BQC), so it also sends its
 * _DOS(4) here. The firmware LCD has no _DOS, which logged "Error in getDeviceControl _DOS".
 * The _DOS below accepts the call and does nothing: it must NOT forward to VGA._DOS, whose
 * PHSR(4,..) SMI tells the BIOS the OS owns brightness and could stop the EC's own Fn+Left/Right.
 *
 * v4: _BQC. The firmware's _BQC reads EC BLVL unconditionally; ACPIBacklight queries it at start,
 * before the EC region is up (ECOK 0), and logged "Error in queryACPICurentBrightnessLevel _BQC".
 * With the DSDT _BQC renamed to XBQC (ACPI patch, all three: LCD, GFX0.DD03, GFX0.DD04 - the GFX0
 * ones are the absent IGD), this _BQC reads BLVL only once ECOK is set and otherwise returns the
 * firmware's own cached level BRTN; same mapping as the firmware: (level + 1) * 10, _BCL 10..100.
 */
DefinitionBlock ("", "SSDT", 2, "ACER", "BKLT", 0x00000006)
{
    External (_SB_.PCI0.PEGP.VGA_.LCD_, DeviceObj)
    External (_SB_.ECOK, IntObj)
    External (_SB_.PCI0.LPCB.EC0_.MUT1, MutexObj)
    External (_SB_.PCI0.LPCB.EC0_.BLVL, FieldUnitObj)
    External (BRTN, IntObj)

    External (_SB_.PCI0.PEGP.VGA_.LCD_._BCL, MethodObj)
    External (_SB_.PCI0.PEGP.VGA_.LCD_._BCM, MethodObj)

    /* v5 (13 Nov, multiboot): the APP0002 backlight nub is its own device PNLF, present only for macOS
     * (Windows/Linux: _STA 0, so no unknown device and the firmware LCD output is untouched).
     * ACPIBacklight matches APP0002 and calls _BCL/_BCM/_BQC/_DOS on its provider: forwarded to LCD. */
    Device (\_SB.PNLF)
    {
        Name (_HID, EisaId ("APP0002"))
        Name (_CID, "backlight")
        Name (_UID, 0x0A)
        Method (_STA, 0, NotSerialized)
        {
            If (_OSI ("Darwin"))
            {
                Return (0x0B)
            }

            Return (Zero)
        }

        Method (_DOS, 1, NotSerialized)
        {
        }

        Method (_BCL, 0, NotSerialized)
        {
            Return (\_SB.PCI0.PEGP.VGA.LCD._BCL ())
        }

        /* v6 (19 Nov): "in 10.7 lion and up the system freezes for a second when changing brightness". Lion and
         * later fade the backlight, and ACPIBacklight's own smoothing steps through its range on a timer: each
         * step calls _BCM with the nearest of the ten levels, so one change sends the same level many times.
         * Every call is an EC write (EC and keyboard controller are one chip here). A level that was sent
         * less than 2 s ago is not sent again; after 2 s it is, so a level the EC changed on its own
         * (Fn + arrows) can always be set back. */
        Name (LSET, 0xFF)
        Name (LTIM, Zero)
        Method (_BCM, 1, Serialized)
        {
            Store (Timer, Local0)
            If (LAnd (LEqual (Arg0, LSET), LLess (Subtract (Local0, LTIM), 20000000)))
            {
                Return (Zero)
            }

            Store (Arg0, LSET)
            Store (Local0, LTIM)
            \_SB.PCI0.PEGP.VGA.LCD._BCM (Arg0)
            Return (Zero)
        }

        Method (_BQC, 0, NotSerialized)
        {
            Return (\_SB.PCI0.PEGP.VGA.LCD._BQC ())
        }
    }

    /* _BQC fix for every OS (the firmware one, renamed XBQC, read the EC before it was up) */
    Scope (\_SB.PCI0.PEGP.VGA.LCD)
    {
        Method (_BQC, 0, Serialized)
        {
            If (\_SB.ECOK)
            {
                Acquire (\_SB.PCI0.LPCB.EC0.MUT1, 0xFFFF)
                Store (\_SB.PCI0.LPCB.EC0.BLVL, Local0)
                Release (\_SB.PCI0.LPCB.EC0.MUT1)
                Store (Local0, \BRTN)
            }
            Else
            {
                Store (\BRTN, Local0)
            }
            If (LGreater (Local0, 0x09))
            {
                Store (0x09, Local0)
            }
            Return (Multiply (Add (Local0, One), 0x0A))
        }
    }
}
