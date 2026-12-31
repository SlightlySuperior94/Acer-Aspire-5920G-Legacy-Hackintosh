/*
 * Acer Aspire 5920G - ICH8M PCI Express root ports: close the windows the BIOS leaves at zero,
 * and (RP01, ExpressCard, 00:1C.0) stop Lilu's long "pci bridge RP01 is not configured" wait.
 *
 * 1. WINDOWS (v3, 13 Nov 2026)
 * BIOS v1.3813 leaves every root port with I/O base/limit 0x00/0x00, memory 0x0000/0x0000 and
 * prefetchable 0x0000/0x0000 (71 of 71 linuxhw dmesg logs: "bridge window [io 0x0000-0x0fff]",
 * "[mem 0x00000000-0x000fffff]") and keeps them inert only through Command = 0x0000
 * ("pcieport 0000:00:1c.0: enabling device (0000 -> 0003)"). A base/limit pair of zero is an OPEN
 * window: I/O 0x0000-0x0FFF, memory 0-1 MiB.
 * IOPCIFamily 2.6.5 (10.6.8) and 2.7 (10.7) treat RP01 as hot-plug (PXSX._RMV = 1), reconfigure it at
 * boot and end bridgeApplyConfiguration with Command |= I/O | Memory | BusMaster (verbose log on this
 * machine: "Bridge Command = 0x00100007"). They rewrite the memory windows as closed, but not the I/O
 * window (size 0, nothing to change). RP01 then claims I/O 0x0000-0x0FFF: the EC at 0x62/0x66 and the
 * other LPC ports. 10.6.7's IOPCIFamily 2.6.1 never touches the bridge, so the rollback pair is not
 * affected.
 * _INI below writes the standard closed values (I/O 0x00F0, memory 0x0000FFF0, prefetch 0x0000FFF0,
 * the same values Linux and IOPCIFamily use) to every present root port whose window is still the
 * all-zero BIOS value. A window that holds anything else is left alone (SSDT-LAN/ARPT/ARP2 windows, a
 * card present at boot). Result in the "rp-window-fix" property on RP01: bit 31 = ran; one nibble
 * per port RP01..RP06 from bit 0: 1 = I/O closed, 2 = memory closed, 4 = prefetch closed,
 * 8 = port absent.
 *
 * 2. LILU WAIT (v2)
 * Lilu (DeviceInfo::awaitPublishing, run from its init thread before any plugin callback) polls each
 * PCI bridge every 20 ms, up to 256 times (5.1 s), until it carries "IOPCIConfigured". IOPCIFamily's
 * boot-time configurator sets that on every static bridge, but not on hot-plug ones; RP01 is hot-plug
 * only because its child PXSX has _RMV = One. So RP01 is marked late, when its own IOPCI2PCIBridge
 * runs probeBus, and Lilu (with VirtualSMC and every other plugin behind it) waits that long.
 * RP01 _DSM publishes "IOPCIConfigured" when the slot is EMPTY (PDSX = 0). With a card present at
 * boot the key is NOT published and the normal hot-plug path is untouched.
 * The firmware root ports have no _INI and no _DSM.
 *
 * Compile: iasl -oE, then tools/strip_ext.py.
 */
DefinitionBlock ("", "SSDT", 2, "ACER", "RP01CFG", 0x00003000)
{
    External (\_SB.PCI0.RP01, DeviceObj)
    External (\_SB.PCI0.RP02, DeviceObj)
    External (\_SB.PCI0.RP03, DeviceObj)
    External (\_SB.PCI0.RP04, DeviceObj)
    External (\_SB.PCI0.RP05, DeviceObj)
    External (\_SB.PCI0.RP06, DeviceObj)
    External (\_SB.PCI0.RP01.PDSX, FieldUnitObj)

    Scope (\_SB.PCI0.RP01)
    {
        OperationRegion (WNCF, PCI_Config, 0x00, 0x40)
        Field (WNCF, WordAcc, NoLock, Preserve)
        {
            WVID,   16,
            Offset (0x1C),
            WIOB,   16
        }
        Field (WNCF, DWordAcc, NoLock, Preserve)
        {
            Offset (0x20),
            WMEM,   32,
            WPFM,   32,
            WPBU,   32,
            WPLU,   32
        }

        Method (WFIX, 0, Serialized)
        {
            If (LNotEqual (WVID, 0x8086))
            {
                Return (0x08)
            }
            Store (Zero, Local0)
            If (LEqual (And (WIOB, 0xF0F0), Zero))
            {
                Store (0x00F0, WIOB)
                Or (Local0, One, Local0)
            }
            If (LEqual (And (WMEM, 0xFFF0FFF0), Zero))
            {
                Store (0x0000FFF0, WMEM)
                Or (Local0, 0x02, Local0)
            }
            If (LAnd (LEqual (And (WPFM, 0xFFF0FFF0), Zero), LAnd (LEqual (WPBU, Zero), LEqual (WPLU, Zero))))
            {
                Store (0x0000FFF0, WPFM)
                Or (Local0, 0x04, Local0)
            }
            Return (Local0)
        }
    }

    Scope (\_SB.PCI0.RP02)
    {
        OperationRegion (WNCF, PCI_Config, 0x00, 0x40)
        Field (WNCF, WordAcc, NoLock, Preserve)
        {
            WVID,   16,
            Offset (0x1C),
            WIOB,   16
        }
        Field (WNCF, DWordAcc, NoLock, Preserve)
        {
            Offset (0x20),
            WMEM,   32,
            WPFM,   32,
            WPBU,   32,
            WPLU,   32
        }

        Method (WFIX, 0, Serialized)
        {
            If (LNotEqual (WVID, 0x8086))
            {
                Return (0x08)
            }
            Store (Zero, Local0)
            If (LEqual (And (WIOB, 0xF0F0), Zero))
            {
                Store (0x00F0, WIOB)
                Or (Local0, One, Local0)
            }
            If (LEqual (And (WMEM, 0xFFF0FFF0), Zero))
            {
                Store (0x0000FFF0, WMEM)
                Or (Local0, 0x02, Local0)
            }
            If (LAnd (LEqual (And (WPFM, 0xFFF0FFF0), Zero), LAnd (LEqual (WPBU, Zero), LEqual (WPLU, Zero))))
            {
                Store (0x0000FFF0, WPFM)
                Or (Local0, 0x04, Local0)
            }
            Return (Local0)
        }
    }

    Scope (\_SB.PCI0.RP03)
    {
        OperationRegion (WNCF, PCI_Config, 0x00, 0x40)
        Field (WNCF, WordAcc, NoLock, Preserve)
        {
            WVID,   16,
            Offset (0x1C),
            WIOB,   16
        }
        Field (WNCF, DWordAcc, NoLock, Preserve)
        {
            Offset (0x20),
            WMEM,   32,
            WPFM,   32,
            WPBU,   32,
            WPLU,   32
        }

        Method (WFIX, 0, Serialized)
        {
            If (LNotEqual (WVID, 0x8086))
            {
                Return (0x08)
            }
            Store (Zero, Local0)
            If (LEqual (And (WIOB, 0xF0F0), Zero))
            {
                Store (0x00F0, WIOB)
                Or (Local0, One, Local0)
            }
            If (LEqual (And (WMEM, 0xFFF0FFF0), Zero))
            {
                Store (0x0000FFF0, WMEM)
                Or (Local0, 0x02, Local0)
            }
            If (LAnd (LEqual (And (WPFM, 0xFFF0FFF0), Zero), LAnd (LEqual (WPBU, Zero), LEqual (WPLU, Zero))))
            {
                Store (0x0000FFF0, WPFM)
                Or (Local0, 0x04, Local0)
            }
            Return (Local0)
        }
    }

    Scope (\_SB.PCI0.RP04)
    {
        OperationRegion (WNCF, PCI_Config, 0x00, 0x40)
        Field (WNCF, WordAcc, NoLock, Preserve)
        {
            WVID,   16,
            Offset (0x1C),
            WIOB,   16
        }
        Field (WNCF, DWordAcc, NoLock, Preserve)
        {
            Offset (0x20),
            WMEM,   32,
            WPFM,   32,
            WPBU,   32,
            WPLU,   32
        }

        Method (WFIX, 0, Serialized)
        {
            If (LNotEqual (WVID, 0x8086))
            {
                Return (0x08)
            }
            Store (Zero, Local0)
            If (LEqual (And (WIOB, 0xF0F0), Zero))
            {
                Store (0x00F0, WIOB)
                Or (Local0, One, Local0)
            }
            If (LEqual (And (WMEM, 0xFFF0FFF0), Zero))
            {
                Store (0x0000FFF0, WMEM)
                Or (Local0, 0x02, Local0)
            }
            If (LAnd (LEqual (And (WPFM, 0xFFF0FFF0), Zero), LAnd (LEqual (WPBU, Zero), LEqual (WPLU, Zero))))
            {
                Store (0x0000FFF0, WPFM)
                Or (Local0, 0x04, Local0)
            }
            Return (Local0)
        }
    }

    Scope (\_SB.PCI0.RP05)
    {
        OperationRegion (WNCF, PCI_Config, 0x00, 0x40)
        Field (WNCF, WordAcc, NoLock, Preserve)
        {
            WVID,   16,
            Offset (0x1C),
            WIOB,   16
        }
        Field (WNCF, DWordAcc, NoLock, Preserve)
        {
            Offset (0x20),
            WMEM,   32,
            WPFM,   32,
            WPBU,   32,
            WPLU,   32
        }

        Method (WFIX, 0, Serialized)
        {
            If (LNotEqual (WVID, 0x8086))
            {
                Return (0x08)
            }
            Store (Zero, Local0)
            If (LEqual (And (WIOB, 0xF0F0), Zero))
            {
                Store (0x00F0, WIOB)
                Or (Local0, One, Local0)
            }
            If (LEqual (And (WMEM, 0xFFF0FFF0), Zero))
            {
                Store (0x0000FFF0, WMEM)
                Or (Local0, 0x02, Local0)
            }
            If (LAnd (LEqual (And (WPFM, 0xFFF0FFF0), Zero), LAnd (LEqual (WPBU, Zero), LEqual (WPLU, Zero))))
            {
                Store (0x0000FFF0, WPFM)
                Or (Local0, 0x04, Local0)
            }
            Return (Local0)
        }
    }

    Scope (\_SB.PCI0.RP06)
    {
        OperationRegion (WNCF, PCI_Config, 0x00, 0x40)
        Field (WNCF, WordAcc, NoLock, Preserve)
        {
            WVID,   16,
            Offset (0x1C),
            WIOB,   16
        }
        Field (WNCF, DWordAcc, NoLock, Preserve)
        {
            Offset (0x20),
            WMEM,   32,
            WPFM,   32,
            WPBU,   32,
            WPLU,   32
        }

        Method (WFIX, 0, Serialized)
        {
            If (LNotEqual (WVID, 0x8086))
            {
                Return (0x08)
            }
            Store (Zero, Local0)
            If (LEqual (And (WIOB, 0xF0F0), Zero))
            {
                Store (0x00F0, WIOB)
                Or (Local0, One, Local0)
            }
            If (LEqual (And (WMEM, 0xFFF0FFF0), Zero))
            {
                Store (0x0000FFF0, WMEM)
                Or (Local0, 0x02, Local0)
            }
            If (LAnd (LEqual (And (WPFM, 0xFFF0FFF0), Zero), LAnd (LEqual (WPBU, Zero), LEqual (WPLU, Zero))))
            {
                Store (0x0000FFF0, WPFM)
                Or (Local0, 0x04, Local0)
            }
            Return (Local0)
        }
    }

    Scope (\_SB.PCI0.RP01)
    {
        Name (WNST, Zero)

        Method (_INI, 0, Serialized)
        {
            If (LNot (_OSI ("Darwin")))      /* multiboot: macOS only */
            {
                Return (Zero)
            }
            Store (\_SB.PCI0.RP01.WFIX (), Local0)
            Or (Local0, ShiftLeft (\_SB.PCI0.RP02.WFIX (), 0x04), Local0)
            Or (Local0, ShiftLeft (\_SB.PCI0.RP03.WFIX (), 0x08), Local0)
            Or (Local0, ShiftLeft (\_SB.PCI0.RP04.WFIX (), 0x0C), Local0)
            Or (Local0, ShiftLeft (\_SB.PCI0.RP05.WFIX (), 0x10), Local0)
            Or (Local0, ShiftLeft (\_SB.PCI0.RP06.WFIX (), 0x14), Local0)
            Or (Local0, 0x80000000, WNST)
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

            Store (Buffer (0x04) { 0x00, 0x00, 0x00, 0x00 }, Local1)
            CreateDWordField (Local1, Zero, WDWD)
            Store (WNST, WDWD)

            If (\_SB.PCI0.RP01.PDSX)
            {
                Store (Package (0x04)
                    {
                        "rp01-slot", Buffer (One) { 0x01 },
                        "rp-window-fix", Buffer (One) { 0x00 }
                    }, Local0)
                Store (Local1, Index (Local0, 0x03))
                Return (Local0)
            }

            Store (Package (0x06)
                {
                    "IOPCIConfigured", Buffer (One) { 0x01 },
                    "rp01-slot", Buffer (One) { 0x00 },
                    "rp-window-fix", Buffer (One) { 0x00 }
                }, Local0)
            Store (Local1, Index (Local0, 0x05))
            Return (Local0)
        }
    }
}
