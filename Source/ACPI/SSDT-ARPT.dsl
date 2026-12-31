/*
 * Acer Aspire 5920G - WLAN card behind root port 4 (00:1C.3, mini-PCIe WLAN socket; here a
 * Dell DW1390, BCM4311 14e4:4311).
 *
 * Same BIOS defect as the Ethernet port (see SSDT-LAN): in all 68 linuxhw boot logs of
 * Aspire 5920/5920G that show RP04 (BIOS v0.3505 - v1.3813, 31 on v1.3813, Intel 3945/4965,
 * Atheros and Realtek cards alike) the BIOS leaves BOTH the RP04 memory window
 * ("bridge window [mem 0x00000000-0x000fffff]") AND the card's BAR0 ("reg 0x10: [mem
 * 0x00000000-...]") unprogrammed; Linux assigns them itself. IOPCIFamily up to 2.6.1
 * (10.6.0-10.6.7, and 10.6.8 with the 10.6.7 rollback pair) never allocates on a static root
 * port, so the AirPort nub gets no IODeviceMemory and AirPort_Brcm43xx cannot map the card.
 *
 * Fix: ARPT._INI (runs during ACPI namespace init, before the PCI root bridge is probed)
 *   - any 14e4 (Broadcom) or other card with BAR0 empty: if RP04 has no window, open
 *     0xCFE00000-0xCFEFFFFF (1 MiB; free in every log; SSDT-LAN uses 0xCFF00000) after a
 *     run-time check against TOLUD and the PEG, RP01-RP03, RP05, RP06 windows; put BAR0
 *     at the window base; enable memory decode + bus master on the bridge.
 *   - BAR0 already assigned or no card: nothing changed. Card memory decode + bus master
 *     are switched on after the BAR is placed (what the BIOS does for every device it assigns).
 * Published through _DSM on the nub:
 *   wlan-fix-state 0 not run  1 no card  2 BAR0 already assigned  3 no usable window
 *                  4 BAR0 placed in the BIOS window  5 window + BAR0 programmed by this table
 *   wlan-fix-bar0  BAR0 low dword before any change    wlan-fix-window  RP04 limit<<16|base
 *   wlan-fix-id    device id << 16 | vendor id
 *   name = "acer5920g,wifi": only on 10.4 and only for the Broadcom cards Apple's 10.4 driver takes. That
 *                  driver froze the laptop right after it started (31 Dec 2026, 2 of 2 starts), so it must not start by
 *                  itself. SMC5920G-Tiger holds a card of that name; wifi104.sh starts it there after the start, and leaves it off after a start that froze.
 * Compile: iasl -oE SSDT-ARPT.dsl ; strip_ext.py SSDT-ARPT.aml
 */
DefinitionBlock ("", "SSDT", 2, "ACER", "ARPTFIX", 0x00002000)
{
    External (\_SB.PCI0, DeviceObj)
    External (\_SB.PCI0.MCHC.TLUD, FieldUnitObj)
    External (\_SB.PCI0.PEGP, DeviceObj)
    External (\_SB.PCI0.RP01, DeviceObj)
    External (\_SB.PCI0.RP02, DeviceObj)
    External (\_SB.PCI0.RP03, DeviceObj)
    External (\_SB.PCI0.RP04, DeviceObj)
    External (\_SB.PCI0.RP05, DeviceObj)
    External (\_SB.PCI0.RP06, DeviceObj)

    Scope (\_SB.PCI0.PEGP)
    {
        OperationRegion (AXW0, PCI_Config, 0x20, 0x08)
        Field (AXW0, WordAcc, NoLock, Preserve) { AMB0, 16, AML0, 16, APB0, 16, APL0, 16 }
    }
    Scope (\_SB.PCI0.RP01)
    {
        OperationRegion (AXW1, PCI_Config, 0x20, 0x08)
        Field (AXW1, WordAcc, NoLock, Preserve) { AMB1, 16, AML1, 16, APB1, 16, APL1, 16 }
    }
    Scope (\_SB.PCI0.RP02)
    {
        OperationRegion (AXW2, PCI_Config, 0x20, 0x08)
        Field (AXW2, WordAcc, NoLock, Preserve) { AMB2, 16, AML2, 16, APB2, 16, APL2, 16 }
    }
    Scope (\_SB.PCI0.RP03)
    {
        OperationRegion (AXW3, PCI_Config, 0x20, 0x08)
        Field (AXW3, WordAcc, NoLock, Preserve) { AMB3, 16, AML3, 16, APB3, 16, APL3, 16 }
    }
    Scope (\_SB.PCI0.RP05)
    {
        OperationRegion (AXW5, PCI_Config, 0x20, 0x08)
        Field (AXW5, WordAcc, NoLock, Preserve) { AMB5, 16, AML5, 16, APB5, 16, APL5, 16 }
    }
    Scope (\_SB.PCI0.RP06)
    {
        OperationRegion (AXW6, PCI_Config, 0x20, 0x08)
        Field (AXW6, WordAcc, NoLock, Preserve) { AMB6, 16, AML6, 16, APB6, 16, APL6, 16 }
    }

    Scope (\_SB.PCI0.RP04)
    {
        OperationRegion (ARCF, PCI_Config, 0x00, 0x40)
        Field (ARCF, WordAcc, NoLock, Preserve)
        {
            Offset (0x04),
            ACMD,   16,
            Offset (0x20),
            AMBS,   16,
            AMLM,   16
        }
        Field (ARCF, ByteAcc, NoLock, Preserve) { Offset (0x19), ASBN, 8 }     /* secondary bus */

        Device (ARPT)
        {
            Name (_ADR, Zero)

            OperationRegion (APCF, PCI_Config, 0x00, 0x40)
            Field (APCF, WordAcc, NoLock, Preserve)
            {
                AVID,   16,
                ADID,   16,
                AWCM,   16
            }
            Field (APCF, DWordAcc, NoLock, Preserve)
            {
                Offset (0x10),
                ABR0,   32,
                ABR1,   32
            }

            Name (ASTA, Zero)
            Name (AOLD, Zero)
            Name (AWIN, Zero)
            Name (AIDS, Zero)
            Name (ATIG, Zero)               /* 1 = the running system is 10.4 */
            Name (ACRD, Package (0x08) { 0x4311, 0x4312, 0x4313, 0x4319, 0x431A, 0x4328, 0x4329, 0x432A })  /* Apple's 10.4 driver */
            Name (ACAN, 0xCFE0)     /* candidate window, register units (address >> 16) */

            Method (AOVL, 2, NotSerialized)
            {
                And (Arg0, 0xFFF0, Local0)
                And (Arg1, 0xFFF0, Local1)
                If (LGreater (Local0, Local1)) { Return (Zero) }
                If (LLess (ACAN, Local0)) { Return (Zero) }
                If (LGreater (ACAN, Local1)) { Return (Zero) }
                Return (One)
            }

            Method (AFRE, 0, NotSerialized)
            {
                If (LGreater (ShiftLeft (\_SB.PCI0.MCHC.TLUD, 0x04), ACAN)) { Return (Zero) }
                If (AOVL (\_SB.PCI0.PEGP.AMB0, \_SB.PCI0.PEGP.AML0)) { Return (Zero) }
                If (AOVL (\_SB.PCI0.PEGP.APB0, \_SB.PCI0.PEGP.APL0)) { Return (Zero) }
                If (AOVL (\_SB.PCI0.RP01.AMB1, \_SB.PCI0.RP01.AML1)) { Return (Zero) }
                If (AOVL (\_SB.PCI0.RP01.APB1, \_SB.PCI0.RP01.APL1)) { Return (Zero) }
                If (AOVL (\_SB.PCI0.RP02.AMB2, \_SB.PCI0.RP02.AML2)) { Return (Zero) }
                If (AOVL (\_SB.PCI0.RP02.APB2, \_SB.PCI0.RP02.APL2)) { Return (Zero) }
                If (AOVL (\_SB.PCI0.RP03.AMB3, \_SB.PCI0.RP03.AML3)) { Return (Zero) }
                If (AOVL (\_SB.PCI0.RP03.APB3, \_SB.PCI0.RP03.APL3)) { Return (Zero) }
                If (AOVL (\_SB.PCI0.RP05.AMB5, \_SB.PCI0.RP05.AML5)) { Return (Zero) }
                If (AOVL (\_SB.PCI0.RP05.APB5, \_SB.PCI0.RP05.APL5)) { Return (Zero) }
                If (AOVL (\_SB.PCI0.RP06.AMB6, \_SB.PCI0.RP06.AML6)) { Return (Zero) }
                If (AOVL (\_SB.PCI0.RP06.APB6, \_SB.PCI0.RP06.APL6)) { Return (Zero) }
                Return (One)
            }

            /* 10.4's ACPI can't look behind a port (its AcpiOsDerivePciId is empty): the fields above answer for the
             * host bridge there. In that case, and only then, _INI asks the chip through ports 0xCF8 / 0xCFC. */
            OperationRegion (ACFX, SystemIO, 0x0CF8, 0x08)
            Field (ACFX, DWordAcc, NoLock, Preserve) { ACFA, 32, ACFD, 32 }
            Method (ACFR, 1, Serialized) { Store (Arg0, ACFA) Return (ACFD) }
            Method (ACFW, 2, Serialized) { Store (Arg0, ACFA) Store (Arg1, ACFD) }

            Method (_INI, 0, Serialized)
            {
                If (LNot (_OSI ("Darwin")))      /* multiboot: macOS only */
                {
                    Return (Zero)
                }

                Store (Zero, Local7)
                Store (Or (ShiftLeft (ADID, 0x10), AVID), Local6)
                If (LEqual (Local6, ACFR (0x80000000)))
                {
                    Or (ShiftLeft (\_SB.PCI0.RP04.ASBN, 0x10), 0x80000000, Local7)
                    Store (One, ATIG)       /* only 10.4 comes here */
                    Store (ACFR (Local7), Local6)
                }
                Store (Local6, AIDS)
                If (LOr (LEqual (Local6, ACFR (0x80000000)), LOr (LEqual (And (Local6, 0xFFFF), 0xFFFF), LEqual (And (Local6, 0xFFFF), Zero))))
                {
                    Store (One, ASTA)
                    Return (Zero)
                }

                If (Local7) { Store (ACFR (Or (Local7, 0x10)), AOLD) }
                Else { Store (ABR0, AOLD) }
                Store (\_SB.PCI0.RP04.AMBS, Local0)
                Store (\_SB.PCI0.RP04.AMLM, Local1)
                Or (ShiftLeft (Local1, 0x10), Local0, AWIN)
                And (Local0, 0xFFF0, Local0)
                And (Local1, 0xFFF0, Local1)

                /* BAR0 must be a memory BAR; leave it alone if the BIOS assigned it */
                If (LOr (And (AOLD, One), LNotEqual (And (AOLD, 0xFFFFFFF0), Zero)))
                {
                    Store (0x02, ASTA)
                    Return (Zero)
                }

                Store (0x04, Local3)
                If (LOr (LEqual (Local0, Zero), LGreater (Local0, Local1)))
                {
                    If (LNot (AFRE ()))
                    {
                        Store (0x03, ASTA)
                        Return (Zero)
                    }
                    Store (ACAN, \_SB.PCI0.RP04.AMBS)
                    Store (ACAN, \_SB.PCI0.RP04.AMLM)
                    Store (ACAN, Local0)
                    Store (0x05, Local3)
                }

                If (Local7)
                {
                    Store (And (ACFR (Or (Local7, 0x04)), 0xFFFF), Local2)
                    ACFW (Or (Local7, 0x04), And (Local2, 0xFFFC))
                    ACFW (Or (Local7, 0x10), ShiftLeft (Local0, 0x10))
                    If (LEqual (And (AOLD, 0x06), 0x04)) { ACFW (Or (Local7, 0x14), Zero) }
                    ACFW (Or (Local7, 0x04), Or (Local2, 0x06))
                }
                Else
                {
                    Store (AWCM, Local2)
                    And (Local2, 0xFFFC, AWCM)
                    Store (ShiftLeft (Local0, 0x10), ABR0)
                    If (LEqual (And (AOLD, 0x06), 0x04))
                    {
                        Store (Zero, ABR1)      /* 64-bit BAR: clear the upper half */
                    }
                    Or (Local2, 0x06, AWCM)     /* this table is the BIOS here: memory decode + bus master on */
                }

                Or (\_SB.PCI0.RP04.ACMD, 0x06, \_SB.PCI0.RP04.ACMD)

                Store (Local3, ASTA)
                Return (Zero)
            }

            Method (_DSM, 4, NotSerialized)
            {
                If (LNot (_OSI ("Darwin")))      /* multiboot: macOS only */
                {
                    Return (Buffer (One) { 0x00 })
                }

                If (LEqual (Arg2, Zero))
                {
                    Return (Buffer (One) { 0x03 })
                }

                Store (Buffer (0x04) {}, Local1)
                CreateDWordField (Local1, Zero, VAL1)
                Store (ASTA, VAL1)
                Store (Buffer (0x04) {}, Local2)
                CreateDWordField (Local2, Zero, VAL2)
                Store (AOLD, VAL2)
                Store (Buffer (0x04) {}, Local3)
                CreateDWordField (Local3, Zero, VAL3)
                Store (AWIN, VAL3)
                Store (Buffer (0x04) {}, Local4)
                CreateDWordField (Local4, Zero, VAL4)
                Store (AIDS, VAL4)

                If (LAnd (ATIG, LAnd (LEqual (And (AIDS, 0xFFFF), 0x14E4),
                          LLess (Match (ACRD, MEQ, ShiftRight (AIDS, 0x10), MTR, Zero, Zero), 0x08))))
                {
                    Store (Package (0x0A)
                        {
                            "wlan-fix-state", Zero,
                            "wlan-fix-bar0", Zero,
                            "wlan-fix-window", Zero,
                            "wlan-fix-id", Zero,
                            "name", Buffer () { "acer5920g,wifi" }
                        }, Local0)
                }
                Else
                {
                    Store (Package (0x08)
                    {
                        "wlan-fix-state", Zero,
                        "wlan-fix-bar0", Zero,
                        "wlan-fix-window", Zero,
                        "wlan-fix-id", Zero
                    }, Local0)
                }
                Store (Local1, Index (Local0, One))
                Store (Local2, Index (Local0, 0x03))
                Store (Local3, Index (Local0, 0x05))
                Store (Local4, Index (Local0, 0x07))
                Return (Local0)
            }
        }
    }
}
