/*
 * Acer Aspire 5920G - Broadcom BCM5787M (14e4:1693) behind root port 6 (RP06.LANE).
 *
 * Problem this addresses: IOPCIFamily up to 2.6.1 (10.6.0-10.6.7, and 10.6.8 with the
 * rollback pair) never assigns PCI resources itself on a static root port. A memory BAR
 * the BIOS left at zero is published in "reg" but not in "assigned-addresses", so
 * IOPCIDevice::mapDeviceMemoryWithRegister(0x10) returns NULL and the Ethernet driver
 * leaves start() silently (BCM5722D) or logs "mapping device memory failed" (Apple-derived
 * drivers, as two 5920G owners reported in 2009).
 *
 * Evidence (linuxhw/Dmesg on GitHub, 71 boot logs of Aspire 5920/5920G, BIOS v0.3505 to
 * v1.3813, Network Boot setting unknown): in every log the BIOS left BOTH the NIC's BAR0
 * ("reg 0x10: [mem 0x00000000-0x0000ffff 64bit]") AND the RP06 (00:1c.5) memory window
 * ("[mem 0x00000000-0x000fffff]") unprogrammed; Linux assigned both itself. Version 1 of
 * this table only filled BAR0 inside an existing window, so on this BIOS it would always
 * have stopped at state 3. Version 2 also programs the window when it is empty.
 *
 * Window used when RP06 has none: 0xCFF00000-0xCFFFFFFF (1 MiB). In all 71 logs nothing
 * the BIOS placed touches it: the lowest discrete-GPU window ends at 0xCEFFFFFF (Radeon
 * units), the 8600M GS / IGD prefetch BARs start at 0xD0000000, root-port windows Linux
 * added stay below 0xC1300000. It is still checked at run time against TOLUD and against
 * the PEG and RP01-RP05 windows; on any overlap nothing is changed (state 3).
 *
 * LANE._INI runs during ACPI namespace initialisation, before the PCI root bridge is probed.
 *
 * Published on the PCI nub through _DSM so one ioreg line shows what happened:
 *   lan-fix-state  0 not run / region unavailable     1 not the BCM5787M
 *                  2 BAR0 already assigned by the BIOS 3 BAR0 empty, no usable window (nothing done)
 *                  4 BAR0 assigned inside the BIOS window
 *                  5 window 0xCFF00000-0xCFFFFFFF programmed and BAR0 assigned by this table
 *   lan-fix-bar0   BAR0 low dword as seen before any change
 *   lan-fix-window RP06 memory base/limit register (limit << 16 | base) as found
 *
 * Compile: iasl -oE SSDT-LAN.dsl ; tools/strip_ext.py SSDT-LAN.aml
 */
DefinitionBlock ("", "SSDT", 2, "ACER", "LANFIX", 0x00003000)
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
    External (\_SB.PCI0.RP06.LANE, DeviceObj)

    /* Bridge memory windows (type 1 header 0x20-0x27) of the other bridges on bus 0. */
    Scope (\_SB.PCI0.PEGP)
    {
        OperationRegion (LXW0, PCI_Config, 0x20, 0x08)
        Field (LXW0, WordAcc, NoLock, Preserve) { XMB0, 16, XML0, 16, XPB0, 16, XPL0, 16 }
    }
    Scope (\_SB.PCI0.RP01)
    {
        OperationRegion (LXW1, PCI_Config, 0x20, 0x08)
        Field (LXW1, WordAcc, NoLock, Preserve) { XMB1, 16, XML1, 16, XPB1, 16, XPL1, 16 }
    }
    Scope (\_SB.PCI0.RP02)
    {
        OperationRegion (LXW2, PCI_Config, 0x20, 0x08)
        Field (LXW2, WordAcc, NoLock, Preserve) { XMB2, 16, XML2, 16, XPB2, 16, XPL2, 16 }
    }
    Scope (\_SB.PCI0.RP03)
    {
        OperationRegion (LXW3, PCI_Config, 0x20, 0x08)
        Field (LXW3, WordAcc, NoLock, Preserve) { XMB3, 16, XML3, 16, XPB3, 16, XPL3, 16 }
    }
    Scope (\_SB.PCI0.RP04)
    {
        OperationRegion (LXW4, PCI_Config, 0x20, 0x08)
        Field (LXW4, WordAcc, NoLock, Preserve) { XMB4, 16, XML4, 16, XPB4, 16, XPL4, 16 }
    }
    Scope (\_SB.PCI0.RP05)
    {
        OperationRegion (LXW5, PCI_Config, 0x20, 0x08)
        Field (LXW5, WordAcc, NoLock, Preserve) { XMB5, 16, XML5, 16, XPB5, 16, XPL5, 16 }
    }

    Scope (\_SB.PCI0.RP06)
    {
        OperationRegion (RPCF, PCI_Config, 0x00, 0x40)
        Field (RPCF, WordAcc, NoLock, Preserve)
        {
            Offset (0x04),
            RCMD,   16,
            Offset (0x20),
            RMBS,   16,
            RMLM,   16
        }
        Field (RPCF, ByteAcc, NoLock, Preserve) { Offset (0x19), RSBN, 8 }     /* secondary bus */
    }

    Scope (\_SB.PCI0.RP06.LANE)
    {
        OperationRegion (LNCF, PCI_Config, 0x00, 0x40)
        Field (LNCF, WordAcc, NoLock, Preserve)
        {
            LVID,   16,
            LDID,   16,
            LCMD,   16
        }
        Field (LNCF, DWordAcc, NoLock, Preserve)
        {
            Offset (0x10),
            LBR0,   32,
            LBR1,   32
        }

        Name (LSTA, Zero)
        Name (LOLD, Zero)
        Name (LWIN, Zero)
        Name (LCAN, 0xCFF0)     /* candidate window, register units (address >> 16) */

        /* 1 if the 1 MiB unit LCAN lies inside the bridge window [Arg0, Arg1]. */
        Method (LOVL, 2, NotSerialized)
        {
            And (Arg0, 0xFFF0, Local0)
            And (Arg1, 0xFFF0, Local1)
            If (LGreater (Local0, Local1)) { Return (Zero) }    /* window off */
            If (LLess (LCAN, Local0)) { Return (Zero) }
            If (LGreater (LCAN, Local1)) { Return (Zero) }
            Return (One)
        }

        Method (LFRE, 0, NotSerialized)
        {
            /* Above top of low DRAM (TOLUD), so inside the PCI0 _CRS window */
            If (LGreater (ShiftLeft (\_SB.PCI0.MCHC.TLUD, 0x04), LCAN)) { Return (Zero) }
            If (LOVL (\_SB.PCI0.PEGP.XMB0, \_SB.PCI0.PEGP.XML0)) { Return (Zero) }
            If (LOVL (\_SB.PCI0.PEGP.XPB0, \_SB.PCI0.PEGP.XPL0)) { Return (Zero) }
            If (LOVL (\_SB.PCI0.RP01.XMB1, \_SB.PCI0.RP01.XML1)) { Return (Zero) }
            If (LOVL (\_SB.PCI0.RP01.XPB1, \_SB.PCI0.RP01.XPL1)) { Return (Zero) }
            If (LOVL (\_SB.PCI0.RP02.XMB2, \_SB.PCI0.RP02.XML2)) { Return (Zero) }
            If (LOVL (\_SB.PCI0.RP02.XPB2, \_SB.PCI0.RP02.XPL2)) { Return (Zero) }
            If (LOVL (\_SB.PCI0.RP03.XMB3, \_SB.PCI0.RP03.XML3)) { Return (Zero) }
            If (LOVL (\_SB.PCI0.RP03.XPB3, \_SB.PCI0.RP03.XPL3)) { Return (Zero) }
            If (LOVL (\_SB.PCI0.RP04.XMB4, \_SB.PCI0.RP04.XML4)) { Return (Zero) }
            If (LOVL (\_SB.PCI0.RP04.XPB4, \_SB.PCI0.RP04.XPL4)) { Return (Zero) }
            If (LOVL (\_SB.PCI0.RP05.XMB5, \_SB.PCI0.RP05.XML5)) { Return (Zero) }
            If (LOVL (\_SB.PCI0.RP05.XPB5, \_SB.PCI0.RP05.XPL5)) { Return (Zero) }
            Return (One)
        }

        /* 10.4's ACPI can't look behind a port (its AcpiOsDerivePciId is empty): the fields above answer for the
         * host bridge there. In that case, and only then, _INI asks the chip through ports 0xCF8 / 0xCFC. */
        OperationRegion (LCFX, SystemIO, 0x0CF8, 0x08)
        Field (LCFX, DWordAcc, NoLock, Preserve) { LCFA, 32, LCFD, 32 }
        Method (LCFR, 1, Serialized) { Store (Arg0, LCFA) Return (LCFD) }
        Method (LCFW, 2, Serialized) { Store (Arg0, LCFA) Store (Arg1, LCFD) }

        Method (_INI, 0, Serialized)
        {
            If (LNot (_OSI ("Darwin")))      /* multiboot: macOS only */
            {
                Return (Zero)
            }

            Store (Zero, Local7)
            Store (Or (ShiftLeft (LDID, 0x10), LVID), Local6)
            If (LEqual (Local6, LCFR (0x80000000)))
            {
                Or (ShiftLeft (\_SB.PCI0.RP06.RSBN, 0x10), 0x80000000, Local7)
                Store (LCFR (Local7), Local6)
            }
            
            If (LNotEqual (Local6, 0x169314E4))
            {
                Store (One, LSTA)
                Return (Zero)
            }

            If (Local7) { Store (LCFR (Or (Local7, 0x10)), LOLD) }
            Else { Store (LBR0, LOLD) }
            Store (\_SB.PCI0.RP06.RMBS, Local0)
            Store (\_SB.PCI0.RP06.RMLM, Local1)
            Or (ShiftLeft (Local1, 0x10), Local0, LWIN)
            And (Local0, 0xFFF0, Local0)
            And (Local1, 0xFFF0, Local1)

            If (LNotEqual (And (LOLD, 0xFFFFFFF0), Zero))
            {
                Store (0x02, LSTA)
                Return (Zero)
            }

            Store (0x04, Local3)
            If (LOr (LEqual (Local0, Zero), LGreater (Local0, Local1)))
            {
                /* No window from the BIOS: open 0xCFF00000-0xCFFFFFFF if it is free. */
                If (LNot (LFRE ()))
                {
                    Store (0x03, LSTA)
                    Return (Zero)
                }
                Store (LCAN, \_SB.PCI0.RP06.RMBS)
                Store (LCAN, \_SB.PCI0.RP06.RMLM)
                Store (LCAN, Local0)
                Store (0x05, Local3)
            }

            /* Decode off while the BAR changes, then leave it as the BIOS had it. */
            If (Local7)
            {
                Store (And (LCFR (Or (Local7, 0x04)), 0xFFFF), Local2)
                LCFW (Or (Local7, 0x04), And (Local2, 0xFFFC))
                LCFW (Or (Local7, 0x10), ShiftLeft (Local0, 0x10))
                LCFW (Or (Local7, 0x14), Zero)
                LCFW (Or (Local7, 0x04), Local2)
            }
            Else
            {
                Store (LCMD, Local2)
                And (Local2, 0xFFFC, LCMD)
                Store (ShiftLeft (Local0, 0x10), LBR0)
                Store (Zero, LBR1)
                Store (Local2, LCMD)
            }

            /* Bridge: memory decode and bus mastering on. */
            Or (\_SB.PCI0.RP06.RCMD, 0x06, \_SB.PCI0.RP06.RCMD)

            Store (Local3, LSTA)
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

            /* Values as 4-byte buffers so they land in the registry as data. */
            Store (Buffer (0x04) {}, Local1)
            CreateDWordField (Local1, Zero, VAL1)
            Store (LSTA, VAL1)
            Store (Buffer (0x04) {}, Local2)
            CreateDWordField (Local2, Zero, VAL2)
            Store (LOLD, VAL2)
            Store (Buffer (0x04) {}, Local3)
            CreateDWordField (Local3, Zero, VAL3)
            Store (LWIN, VAL3)

            Store (Package (0x06)
                {
                    "lan-fix-state", Zero,
                    "lan-fix-bar0", Zero,
                    "lan-fix-window", Zero
                }, Local0)
            Store (Local1, Index (Local0, One))
            Store (Local2, Index (Local0, 0x03))
            Store (Local3, Index (Local0, 0x05))
            Return (Local0)
        }
    }
}
