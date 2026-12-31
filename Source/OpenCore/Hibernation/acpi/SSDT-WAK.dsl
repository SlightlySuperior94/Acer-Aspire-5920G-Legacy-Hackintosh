// SSDT-WAK for the 5920G, 1008 (a5920g-2, 27 Dec 2026): 1007 plus NETR, the network chips after hibernation
DefinitionBlock ("", "SSDT", 2, "ACER", "WAK2", 0x00001008)
{
    
    External (_SB_.PCI0, DeviceObj)
    External (_SB_.PCI0.RP04.ACMD, FieldUnitObj)
    External (_SB_.PCI0.RP04.AMBS, FieldUnitObj)
    External (_SB_.PCI0.RP04.AMLM, FieldUnitObj)
    External (_SB_.PCI0.RP04.ARPT.AVID, FieldUnitObj)
    External (_SB_.PCI0.RP04.ARPT.AWCM, FieldUnitObj)
    External (_SB_.PCI0.RP04.ARPT.ABR0, FieldUnitObj)
    External (_SB_.PCI0.RP04.ARPT.ABR1, FieldUnitObj)
    External (_SB_.PCI0.RP04.ARPT.ASTA, IntObj)
    External (_SB_.PCI0.RP04.ARPT.ACAN, IntObj)
    External (_SB_.PCI0.RP04.ARPT.AFRE, MethodObj)
    External (_SB_.PCI0.RP06.RCMD, FieldUnitObj)
    External (_SB_.PCI0.RP06.RMBS, FieldUnitObj)
    External (_SB_.PCI0.RP06.RMLM, FieldUnitObj)
    External (_SB_.PCI0.RP06.LANE.LVID, FieldUnitObj)
    External (_SB_.PCI0.RP06.LANE.LCMD, FieldUnitObj)
    External (_SB_.PCI0.RP06.LANE.LBR0, FieldUnitObj)
    External (_SB_.PCI0.RP06.LANE.LBR1, FieldUnitObj)
    External (_SB_.PCI0.RP06.LANE.LSTA, IntObj)
    External (_SB_.PCI0.RP06.LANE.LCAN, IntObj)
    External (_SB_.PCI0.RP06.LANE.LFRE, MethodObj)
    External (_SB_.PCI0.LPCB.EC0_.RFPW, MethodObj)
    External (_SB_.PCI0.SATA, DeviceObj)
    External (XWAK, MethodObj)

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

        Name (PCSB, Zero)
        Name (MAPB, Zero)
        Method (_INI, 0, NotSerialized)  // _INI: Initialize
        {
            Local0 = PCSV /* \_SB_.PCI0.SATA.PCSV */
            If ((Local0 != 0xFFFF))
            {
                PCSB = (Local0 & 0x3F)
                MAPB = (SMAP & 0xC0)
            }
        }

        Method (PCSF, 0, Serialized)
        {
            Local0 = PCSV /* \_SB_.PCI0.SATA.PCSV */
            If (((Local0 == 0xFFFF) || (PCSB == Zero)))
            {
                Return (Zero)
            }

            If (((SMAP & 0xC0) != MAPB))
            {
                Return (Zero)
            }

            Local1 = (PCSB & ~Local0)
            Local1 &= 0x3F
            If (Local1)
            {
                PCSV = (Local0 | Local1)
            }

            Return (Local1)
        }
    }

    Scope (\_SB.PCI0)
    {
        // A power off empties the addresses of the Wi-Fi and Ethernet chips and of their bridges. The BIOS leaves them empty and
        // the _INI methods of SSDT-LAN and SSDT-ARPT, which fill them, do not run when OS X comes back from an image.
        Name (NWST, Zero)       // last repair: Wi-Fi in bits 0-7, Ethernet in bits 8-15

        // Wi-Fi: only where the start-up table placed the card itself (ASTA 4 or 5) and the card answers
        Method (NP04, 0, Serialized)
        {
            If (!CondRefOf (\_SB.PCI0.RP04.ARPT.ASTA)) { Return (Zero) }
            If ((\_SB.PCI0.RP04.ARPT.ASTA != 0x04) && (\_SB.PCI0.RP04.ARPT.ASTA != 0x05)) { Return (Zero) }
            If (\_SB.PCI0.RP04.ARPT.AVID != 0x14E4) { Return (Zero) }
            Local0 = (\_SB.PCI0.RP04.AMBS & 0xFFF0)
            Local1 = (\_SB.PCI0.RP04.AMLM & 0xFFF0)
            Local2 = (\_SB.PCI0.RP04.ARPT.ABR0 & 0xFFFFFFF0)
            Local4 = Zero
            If ((Local0 == Zero) || (Local0 > Local1))
            {
                If ((Local2 != Zero) && (Local2 != (\_SB.PCI0.RP04.ARPT.ACAN << 0x10))) { Return (0x80) }
                If (!\_SB.PCI0.RP04.ARPT.AFRE ()) { Return (0x81) }
                \_SB.PCI0.RP04.AMBS = \_SB.PCI0.RP04.ARPT.ACAN
                \_SB.PCI0.RP04.AMLM = \_SB.PCI0.RP04.ARPT.ACAN
                Local0 = \_SB.PCI0.RP04.ARPT.ACAN
                Local4 = One
            }
            If (Local2 == Zero)
            {
                Local3 = \_SB.PCI0.RP04.ARPT.AWCM
                \_SB.PCI0.RP04.ARPT.AWCM = (Local3 & 0xFFFC)
                \_SB.PCI0.RP04.ARPT.ABR0 = (Local0 << 0x10)
                \_SB.PCI0.RP04.ARPT.ABR1 = Zero
                \_SB.PCI0.RP04.ARPT.AWCM = (Local3 | 0x06)
                Local4 |= 0x02
            }
            If ((\_SB.PCI0.RP04.ACMD & 0x06) != 0x06) { \_SB.PCI0.RP04.ACMD |= 0x06 }
            Return (Local4)
        }

        // Ethernet: only where the start-up table placed the card itself (LSTA 4 or 5) and the card answers
        Method (NP06, 0, Serialized)
        {
            If (!CondRefOf (\_SB.PCI0.RP06.LANE.LSTA)) { Return (Zero) }
            If ((\_SB.PCI0.RP06.LANE.LSTA != 0x04) && (\_SB.PCI0.RP06.LANE.LSTA != 0x05)) { Return (Zero) }
            If (\_SB.PCI0.RP06.LANE.LVID != 0x14E4) { Return (Zero) }
            Local0 = (\_SB.PCI0.RP06.RMBS & 0xFFF0)
            Local1 = (\_SB.PCI0.RP06.RMLM & 0xFFF0)
            Local2 = (\_SB.PCI0.RP06.LANE.LBR0 & 0xFFFFFFF0)
            Local4 = Zero
            If ((Local0 == Zero) || (Local0 > Local1))
            {
                If ((Local2 != Zero) && (Local2 != (\_SB.PCI0.RP06.LANE.LCAN << 0x10))) { Return (0x80) }
                If (!\_SB.PCI0.RP06.LANE.LFRE ()) { Return (0x81) }
                \_SB.PCI0.RP06.RMBS = \_SB.PCI0.RP06.LANE.LCAN
                \_SB.PCI0.RP06.RMLM = \_SB.PCI0.RP06.LANE.LCAN
                Local0 = \_SB.PCI0.RP06.LANE.LCAN
                Local4 = One
            }
            If (Local2 == Zero)
            {
                Local3 = \_SB.PCI0.RP06.LANE.LCMD
                \_SB.PCI0.RP06.LANE.LCMD = (Local3 & 0xFFFC)
                \_SB.PCI0.RP06.LANE.LBR0 = (Local0 << 0x10)
                \_SB.PCI0.RP06.LANE.LBR1 = Zero
                \_SB.PCI0.RP06.LANE.LCMD = (Local3 | 0x06)
                Local4 |= 0x02
            }
            If ((\_SB.PCI0.RP06.RCMD & 0x06) != 0x06) { \_SB.PCI0.RP06.RCMD |= 0x06 }
            Return (Local4)
        }

        Method (NETR, 0, Serialized)
        {
            If (!_OSI ("Darwin")) { Return (Zero) }
            NWST = (NP04 () | (NP06 () << 0x08))
            Return (NWST)
        }
    }

    Method (_WAK, 1, NotSerialized)  // _WAK: Wake
    {
        If (!_OSI ("Darwin"))
        {
            Return (\XWAK (Arg0))
        }

        \_SB.PCI0.SATA.PCSF ()
        \_SB.PCI0.NETR ()
        If ((((Arg0 == 0x03) || (Arg0 == 0x04)) && CondRefOf (\_SB.PCI0.LPCB.EC0.RFPW)))
        {
            \_SB.PCI0.LPCB.EC0.RFPW ()
        }

        If (CondRefOf (\XWAK))
        {
            \XWAK (Arg0)
        }

        Return (Package (0x02)
        {
            Zero, 
            Zero
        })
    }
}

