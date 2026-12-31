/*
 * Acer Aspire 5920G - second mini-PCIe socket, root port 2 (00:1C.1). Here a Dell DW1395,
 * BCM4312 LP-PHY 14e4:4315 rev 01, subsystem 1028:000B.
 *
 * Same BIOS defect and the same fix as SSDT-ARPT (RP04): if the card's BAR0 is empty, open a
 * 1 MiB window on RP02 at 0xCFD00000-0xCFDFFFFF (below RP04's 0xCFE00000 and LAN's 0xCFF00000;
 * above every GPU range in the linuxhw logs, which end at 0xCEFFFFFF on Radeon units and start
 * at 0xD0000000 on 8600M units), after a run-time check against TOLUD and the PEG, RP01, RP03,
 * RP04, RP05, RP06 windows; put BAR0 at its base; turn on memory decode and bus master.
 * Self-contained: its own config-space fields, nothing shared with SSDT-ARPT, any load order.
 * Published through _DSM on the nub (device ARP2): wlan2-fix-state / -bar0 / -window / -id,
 * same values as wlan-fix-* (1 no card, 2 BIOS assigned, 3 no window, 4 BIOS window, 5 programmed).
 * Compile: iasl -oE SSDT-ARP2.dsl ; strip_ext.py SSDT-ARP2.aml
 */
DefinitionBlock ("", "SSDT", 2, "ACER", "ARP2FIX", 0x00002000)
{
    External (\_SB.PCI0, DeviceObj)
    External (\_SB.PCI0.MCHC.TLUD, FieldUnitObj)
    External (\_SB.PCI0.PEGP, DeviceObj)
    External (\_SB.PCI0.RP01, DeviceObj)
    External (\_SB.PCI0.RP04, DeviceObj)
    External (\_SB.PCI0.RP03, DeviceObj)
    External (\_SB.PCI0.RP02, DeviceObj)
    External (\_SB.PCI0.RP05, DeviceObj)
    External (\_SB.PCI0.RP06, DeviceObj)

    Scope (\_SB.PCI0.PEGP)
    {
        OperationRegion (BXW0, PCI_Config, 0x20, 0x08)
        Field (BXW0, WordAcc, NoLock, Preserve) { BMB0, 16, BML0, 16, BPB0, 16, BPL0, 16 }
    }
    Scope (\_SB.PCI0.RP01)
    {
        OperationRegion (BXW1, PCI_Config, 0x20, 0x08)
        Field (BXW1, WordAcc, NoLock, Preserve) { BMB1, 16, BML1, 16, BPB1, 16, BPL1, 16 }
    }
    Scope (\_SB.PCI0.RP04)
    {
        OperationRegion (BXW4, PCI_Config, 0x20, 0x08)
        Field (BXW4, WordAcc, NoLock, Preserve) { BMB4, 16, BML4, 16, BPB4, 16, BPL4, 16 }
    }
    Scope (\_SB.PCI0.RP03)
    {
        OperationRegion (BXW3, PCI_Config, 0x20, 0x08)
        Field (BXW3, WordAcc, NoLock, Preserve) { BMB3, 16, BML3, 16, BPB3, 16, BPL3, 16 }
    }
    Scope (\_SB.PCI0.RP05)
    {
        OperationRegion (BXW5, PCI_Config, 0x20, 0x08)
        Field (BXW5, WordAcc, NoLock, Preserve) { BMB5, 16, BML5, 16, BPB5, 16, BPL5, 16 }
    }
    Scope (\_SB.PCI0.RP06)
    {
        OperationRegion (BXW6, PCI_Config, 0x20, 0x08)
        Field (BXW6, WordAcc, NoLock, Preserve) { BMB6, 16, BML6, 16, BPB6, 16, BPL6, 16 }
    }

    Scope (\_SB.PCI0.RP02)
    {
        OperationRegion (BRCF, PCI_Config, 0x00, 0x40)
        Field (BRCF, WordAcc, NoLock, Preserve)
        {
            Offset (0x04),
            BCMD,   16,
            Offset (0x20),
            BMBS,   16,
            BMLM,   16
        }
        Field (BRCF, ByteAcc, NoLock, Preserve) { Offset (0x19), BSBN, 8 }     /* secondary bus */

        Device (ARP2)
        {
            Name (_ADR, Zero)

            OperationRegion (BPCF, PCI_Config, 0x00, 0x40)
            Field (BPCF, WordAcc, NoLock, Preserve)
            {
                BVID,   16,
                BDID,   16,
                BWCM,   16
            }
            Field (BPCF, DWordAcc, NoLock, Preserve)
            {
                Offset (0x10),
                BBR0,   32,
                BBR1,   32
            }

            Name (BSTA, Zero)
            Name (BOLD, Zero)
            Name (BWIN, Zero)
            Name (BIDS, Zero)
            Name (BCAN, 0xCFD0)     /* candidate window, register units (address >> 16) */

            Method (BOVL, 2, NotSerialized)
            {
                And (Arg0, 0xFFF0, Local0)
                And (Arg1, 0xFFF0, Local1)
                If (LGreater (Local0, Local1)) { Return (Zero) }
                If (LLess (BCAN, Local0)) { Return (Zero) }
                If (LGreater (BCAN, Local1)) { Return (Zero) }
                Return (One)
            }

            Method (BFRE, 0, NotSerialized)
            {
                If (LGreater (ShiftLeft (\_SB.PCI0.MCHC.TLUD, 0x04), BCAN)) { Return (Zero) }
                If (BOVL (\_SB.PCI0.PEGP.BMB0, \_SB.PCI0.PEGP.BML0)) { Return (Zero) }
                If (BOVL (\_SB.PCI0.PEGP.BPB0, \_SB.PCI0.PEGP.BPL0)) { Return (Zero) }
                If (BOVL (\_SB.PCI0.RP01.BMB1, \_SB.PCI0.RP01.BML1)) { Return (Zero) }
                If (BOVL (\_SB.PCI0.RP01.BPB1, \_SB.PCI0.RP01.BPL1)) { Return (Zero) }
                If (BOVL (\_SB.PCI0.RP04.BMB4, \_SB.PCI0.RP04.BML4)) { Return (Zero) }
                If (BOVL (\_SB.PCI0.RP04.BPB4, \_SB.PCI0.RP04.BPL4)) { Return (Zero) }
                If (BOVL (\_SB.PCI0.RP03.BMB3, \_SB.PCI0.RP03.BML3)) { Return (Zero) }
                If (BOVL (\_SB.PCI0.RP03.BPB3, \_SB.PCI0.RP03.BPL3)) { Return (Zero) }
                If (BOVL (\_SB.PCI0.RP05.BMB5, \_SB.PCI0.RP05.BML5)) { Return (Zero) }
                If (BOVL (\_SB.PCI0.RP05.BPB5, \_SB.PCI0.RP05.BPL5)) { Return (Zero) }
                If (BOVL (\_SB.PCI0.RP06.BMB6, \_SB.PCI0.RP06.BML6)) { Return (Zero) }
                If (BOVL (\_SB.PCI0.RP06.BPB6, \_SB.PCI0.RP06.BPL6)) { Return (Zero) }
                Return (One)
            }

            /* 10.4's ACPI can't look behind a port (its AcpiOsDerivePciId is empty): the fields above answer for the
             * host bridge there. In that case, and only then, _INI asks the chip through ports 0xCF8 / 0xCFC. */
            OperationRegion (BCFX, SystemIO, 0x0CF8, 0x08)
            Field (BCFX, DWordAcc, NoLock, Preserve) { BCFA, 32, BCFD, 32 }
            Method (BCFR, 1, Serialized) { Store (Arg0, BCFA) Return (BCFD) }
            Method (BCFW, 2, Serialized) { Store (Arg0, BCFA) Store (Arg1, BCFD) }

            Method (_INI, 0, Serialized)
            {
                If (LNot (_OSI ("Darwin")))      /* multiboot: macOS only */
                {
                    Return (Zero)
                }

                Store (Zero, Local7)
                Store (Or (ShiftLeft (BDID, 0x10), BVID), Local6)
                If (LEqual (Local6, BCFR (0x80000000)))
                {
                    Or (ShiftLeft (\_SB.PCI0.RP02.BSBN, 0x10), 0x80000000, Local7)
                    Store (BCFR (Local7), Local6)
                }
                Store (Local6, BIDS)
                If (LOr (LEqual (Local6, BCFR (0x80000000)), LOr (LEqual (And (Local6, 0xFFFF), 0xFFFF), LEqual (And (Local6, 0xFFFF), Zero))))
                {
                    Store (One, BSTA)
                    Return (Zero)
                }

                If (Local7) { Store (BCFR (Or (Local7, 0x10)), BOLD) }
                Else { Store (BBR0, BOLD) }
                Store (\_SB.PCI0.RP02.BMBS, Local0)
                Store (\_SB.PCI0.RP02.BMLM, Local1)
                Or (ShiftLeft (Local1, 0x10), Local0, BWIN)
                And (Local0, 0xFFF0, Local0)
                And (Local1, 0xFFF0, Local1)

                /* BAR0 must be a memory BAR; leave it alone if the BIOS assigned it */
                If (LOr (And (BOLD, One), LNotEqual (And (BOLD, 0xFFFFFFF0), Zero)))
                {
                    Store (0x02, BSTA)
                    Return (Zero)
                }

                Store (0x04, Local3)
                If (LOr (LEqual (Local0, Zero), LGreater (Local0, Local1)))
                {
                    If (LNot (BFRE ()))
                    {
                        Store (0x03, BSTA)
                        Return (Zero)
                    }
                    Store (BCAN, \_SB.PCI0.RP02.BMBS)
                    Store (BCAN, \_SB.PCI0.RP02.BMLM)
                    Store (BCAN, Local0)
                    Store (0x05, Local3)
                }

                If (Local7)
                {
                    Store (And (BCFR (Or (Local7, 0x04)), 0xFFFF), Local2)
                    BCFW (Or (Local7, 0x04), And (Local2, 0xFFFC))
                    BCFW (Or (Local7, 0x10), ShiftLeft (Local0, 0x10))
                    If (LEqual (And (BOLD, 0x06), 0x04)) { BCFW (Or (Local7, 0x14), Zero) }
                    BCFW (Or (Local7, 0x04), Or (Local2, 0x06))
                }
                Else
                {
                    Store (BWCM, Local2)
                    And (Local2, 0xFFFC, BWCM)
                    Store (ShiftLeft (Local0, 0x10), BBR0)
                    If (LEqual (And (BOLD, 0x06), 0x04))
                    {
                        Store (Zero, BBR1)      /* 64-bit BAR: clear the upper half */
                    }
                    Or (Local2, 0x06, BWCM)     /* this table is the BIOS here: memory decode + bus master on */
                }

                Or (\_SB.PCI0.RP02.BCMD, 0x06, \_SB.PCI0.RP02.BCMD)

                Store (Local3, BSTA)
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
                Store (BSTA, VAL1)
                Store (Buffer (0x04) {}, Local2)
                CreateDWordField (Local2, Zero, VAL2)
                Store (BOLD, VAL2)
                Store (Buffer (0x04) {}, Local3)
                CreateDWordField (Local3, Zero, VAL3)
                Store (BWIN, VAL3)
                Store (Buffer (0x04) {}, Local4)
                CreateDWordField (Local4, Zero, VAL4)
                Store (BIDS, VAL4)

                Store (Package (0x08)
                    {
                        "wlan2-fix-state", Zero,
                        "wlan2-fix-bar0", Zero,
                        "wlan2-fix-window", Zero,
                        "wlan2-fix-id", Zero
                    }, Local0)
                Store (Local1, Index (Local0, One))
                Store (Local2, Index (Local0, 0x03))
                Store (Local3, Index (Local0, 0x05))
                Store (Local4, Index (Local0, 0x07))
                Return (Local0)
            }
        }
    }
}
