/* Acer 5920G: original single BAT1 and EC0, cold-start state, byte EC reads.
 * Native EC0 is unchanged: Snow Leopard EC does not need ECEnabler or a rename.
 * The seven battery words become XTDC/XLFC/XTSN/XTDV/XCUP/XCRM/XCVG
 * in DSDT; read their same offsets as eight-bit fields.
 * Retain all native charging/unit/string code, ACAD and BAT1 notifications.
 * 12 Nov 2026: two firmware slips fixed in _BST - "Local3 && 0x8000" and "Local4 && One" were logical ANDs
 *   (DSDT line 7164), so a positive (charging) current was negated to ~64 A and the discharge bit test was a non-zero test.
 * Strip compile-time External ops for Snow Leopard ACPICA 20071219.
 */
DefinitionBlock ("", "SSDT", 2, "ACER", "BAT1", 2)
{
    External (_SB_.ECOK, IntObj)
    External (_SB_.BAT1, DeviceObj)
    External (_SB_.BAT1.BTIN, IntObj)
    External (_SB_.BAT1.BTCH, IntObj)
    External (_SB_.BAT1.BIFI, IntObj)
    External (_SB_.BAT1.LFCC, IntObj)
    External (_SB_.BAT1.PBIF, PkgObj)
    External (_SB_.BAT1.PBST, PkgObj)
    External (ITOS, MethodObj)
    External (_SB_.PCI0.LPCB.EC0_, DeviceObj)
    External (_SB_.PCI0.LPCB.EC0.ERAM, OpRegionObj)
    External (_SB_.PCI0.LPCB.EC0.MUT1, MutexObj)
    External (_SB_.PCI0.LPCB.EC0.RB16, MethodObj)
    External (_SB_.PCI0.LPCB.EC0.XCUP, FieldUnitObj)
    External (_SB_.PCI0.LPCB.EC0.XCRM, FieldUnitObj)
    External (_SB_.PCI0.LPCB.EC0.XCVG, FieldUnitObj)
    External (_SB_.PCI0.LPCB.EC0.XLFC, FieldUnitObj)
    External (_SB_.PCI0.LPCB.EC0.XTSN, FieldUnitObj)
    External (_SB_.PCI0.LPCB.EC0.XTDC, FieldUnitObj)
    External (_SB_.PCI0.LPCB.EC0.XTDV, FieldUnitObj)
    External (_SB_.PCI0.LPCB.EC0.BRFR, MethodObj) // 0 arguments
    External (_SB_.PCI0.LPCB.EC0.BTDC, FieldUnitObj)
    External (_SB_.PCI0.LPCB.EC0.LFCC, FieldUnitObj)
    External (_SB_.PCI0.LPCB.EC0.BTSN, FieldUnitObj)
    External (_SB_.PCI0.LPCB.EC0.BTDV, FieldUnitObj)
    External (_SB_.PCI0.LPCB.EC0.MCUR, FieldUnitObj)
    External (_SB_.PCI0.LPCB.EC0.MBRM, FieldUnitObj)
    External (_SB_.PCI0.LPCB.EC0.MBVG, FieldUnitObj)
    External (_SB_.PCI0.LPCB.EC0.MTMP, FieldUnitObj)
    External (_SB_.PCI0.LPCB.EC0.MBTS, FieldUnitObj)
    External (_SB_.PCI0.LPCB.EC0.MBTC, FieldUnitObj)
    External (_SB_.PCI0.LPCB.EC0.MBTF, FieldUnitObj)
    External (_SB_.PCI0.LPCB.EC0.BTST, FieldUnitObj)
    External (_SB_.PCI0.LPCB.EC0.ACDF, FieldUnitObj)
    External (_SB_.PCI0.LPCB.EC0.BTMD, FieldUnitObj)
    External (_SB_.PCI0.LPCB.EC0.BTMN, FieldUnitObj)
    External (_SB_.PCI0.LPCB.EC0.LION, FieldUnitObj)

    Scope (\_SB.PCI0.LPCB.EC0_)
    {
        Field (ERAM, ByteAcc, NoLock, Preserve)
        {
            Offset (0x7E),
            BCU0, 8, BCU1, 8,
            BRM0, 8, BRM1, 8,
            BVG0, 8, BVG1, 8,
            Offset (0x88),
            BFC0, 8, BFC1, 8,
            BSN0, 8, BSN1, 8,
            BDC0, 8, BDC1, 8,
            BDV0, 8, BDV1, 8
        }
        Method (RB16, 2, NotSerialized)
        {
            Return ((Arg0 | (Arg1 << 8)))
        }
        // Presence only with both the EC presence bit and valid capacity.
        Method (BRFR, 0, NotSerialized)
        {
            If ((Acquire (MUT1, 0xFFFF) != Zero)) { Return (Zero) }
            If ((MBTS != One))
            {
                Release (MUT1)
                Return (Zero)
            }
            Local0 = RB16 (\_SB.PCI0.LPCB.EC0.BDC0, \_SB.PCI0.LPCB.EC0.BDC1)
            Release (MUT1)
            If ((Local0 == Zero)) { Return (Zero) }
            If ((Local0 == 0xFFFF)) { Return (Zero) }
            Return (Local0)
        }
    }
    Scope (\_SB.BAT1)
    {
        Method (_STA, 0, NotSerialized)
        {
            If (\_SB.ECOK)
            {
                // BTIN must be exactly One/Zero: DSDT Z001 tests (BTIN == One).
                // A logical result would store Ones in this rev-2 table.
                Local1 = Zero
                If (\_SB.PCI0.LPCB.EC0.BRFR ()) { Local1 = One }
                If ((BTIN != Local1))
                {
                    BTIN = Local1
                    BTCH = One
                    BIFI = Zero
                }
            }
            If (BTIN) { Return (0x1F) }
            Return (0x0F)
        }
        Method (UBIF, 0, NotSerialized)
        {
            If (\_SB.ECOK)
            {
                Acquire (\_SB.PCI0.LPCB.EC0.MUT1, 0xFFFF)
                Local0 = \_SB.PCI0.LPCB.EC0.RB16 (\_SB.PCI0.LPCB.EC0.BDC0, \_SB.PCI0.LPCB.EC0.BDC1)
                Local1 = \_SB.PCI0.LPCB.EC0.RB16 (\_SB.PCI0.LPCB.EC0.BFC0, \_SB.PCI0.LPCB.EC0.BFC1)
                Local2 = \_SB.PCI0.LPCB.EC0.RB16 (\_SB.PCI0.LPCB.EC0.BDV0, \_SB.PCI0.LPCB.EC0.BDV1)
                Local3 = \_SB.PCI0.LPCB.EC0.BTMD
                Local4 = \_SB.PCI0.LPCB.EC0.BTMN
                Local5 = \_SB.PCI0.LPCB.EC0.RB16 (\_SB.PCI0.LPCB.EC0.BSN0, \_SB.PCI0.LPCB.EC0.BSN1)
                Local6 = \_SB.PCI0.LPCB.EC0.LION
                Release (\_SB.PCI0.LPCB.EC0.MUT1)
                PBIF [One] = Local0
                PBIF [0x02] = Local1
                PBIF [0x04] = Local2
                LFCC = Local1
                Local7 = (Local1 * 0x04)
                Local7 /= 0x64
                PBIF [0x06] = Local7
                If (Local6) { PBIF [0x0B] = "NiMH" }
                Else { PBIF [0x0B] = "LION" }
                Local3 &= 0x0F
                PBIF [0x09] = "Chapala"
                If ((Local4 == 0x08)) { PBIF [0x0C] = "MOTOROLA" }
                ElseIf ((Local4 == 0x07)) { PBIF [0x0C] = "SIMPLO" }
                ElseIf ((Local4 == 0x03)) { PBIF [0x0C] = "SANYO" }
                ElseIf ((Local4 == 0x04)) { PBIF [0x0C] = "SONY" }
                ElseIf ((Local4 == 0x05)) { PBIF [0x0C] = "PANASONIC" }
                Else { PBIF [0x0C] = "UNKNOWN" }
                PBIF [0x0A] = ITOS (ToBCD (Local5))
            }
        }
        Method (_BST, 0, NotSerialized)
        {
            Local0 = _STA ()
            If (((Local0 & 0x10) == Zero))
            {
                PBST [Zero] = Zero
                PBST [One] = 0xFFFFFFFF
                PBST [0x02] = 0xFFFFFFFF
                PBST [0x03] = 0xFFFFFFFF
                Return (PBST)
            }
            If (\_SB.ECOK)
            {
                Acquire (\_SB.PCI0.LPCB.EC0.MUT1, 0xFFFF)
                Local0 = \_SB.PCI0.LPCB.EC0.MBTC
                Local1 = \_SB.PCI0.LPCB.EC0.RB16 (\_SB.PCI0.LPCB.EC0.BRM0, \_SB.PCI0.LPCB.EC0.BRM1)
                Local2 = \_SB.PCI0.LPCB.EC0.RB16 (\_SB.PCI0.LPCB.EC0.BVG0, \_SB.PCI0.LPCB.EC0.BVG1)
                Local3 = \_SB.PCI0.LPCB.EC0.RB16 (\_SB.PCI0.LPCB.EC0.BCU0, \_SB.PCI0.LPCB.EC0.BCU1)
                Local4 = \_SB.PCI0.LPCB.EC0.BTST
                Local5 = \_SB.PCI0.LPCB.EC0.MBTF
                Local6 = \_SB.PCI0.LPCB.EC0.ACDF
                Release (\_SB.PCI0.LPCB.EC0.MUT1)
                If (Local6)
                {
                    If ((Local5 == One))
                    {
                        Local7 = Zero
                        Local1 = LFCC
                    }
                    ElseIf ((Local0 == One)) { Local7 = 0x02 }
                    Else { Local7 = Zero }
                }
                ElseIf ((Local4 & One)) { Local7 = One }
                Else { Local7 = Zero }
                Local4 &= 0x04
                If ((Local4 == 0x04)) { Local7 |= Local4 }
                PBST [Zero] = Local7
                If (!(Local1 & 0x8000)) { PBST [0x02] = Local1 }
                If (!(Local2 & 0x8000)) { PBST [0x03] = Local2 }
                If ((Local3 & 0x8000))
                {
                    If ((Local3 != 0xFFFF))
                    {
                        Local3 = ~Local3
                        Local3++
                        Local3 &= 0xFFFF
                    }
                }
                PBST [One] = Local3
            }
            Return (PBST)
        }
    }
}
