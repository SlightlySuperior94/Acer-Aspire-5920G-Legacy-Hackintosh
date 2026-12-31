// SSDT-RADIO for the 5920G (a5920g-2, 27 Dec 2026): as it was, and the network repair of SSDT-WAK runs with RFAR
DefinitionBlock ("", "SSDT", 2, "ACER", "RADIO", 0x00008001)
{
    /*
     * iASL Warning: There were 5 external control methods found during
     * disassembly, but only 0 were resolved (5 unresolved). Additional
     * ACPI tables may be required to properly disassemble the code. This
     * resulting disassembler output file may not compile because the
     * disassembler did not know how many arguments to assign to the
     * unresolved methods. Note: SSDTs can be dynamically loaded at
     * runtime and may or may not be available via the host OS.
     *
     * To specify the tables needed to resolve external control method
     * references, the -e option can be used to specify the filenames.
     * Example iASL invocations:
     *     iasl -e ssdt1.aml ssdt2.aml ssdt3.aml -d dsdt.aml
     *     iasl -e dsdt.aml ssdt2.aml -d ssdt1.aml
     *     iasl -e ssdt*.aml -d dsdt.aml
     *
     * In addition, the -fe option can be used to specify a file containing
     * control method external declarations with the associated method
     * argument counts. Each line of the file must be of the form:
     *     External (<method pathname>, MethodObj, <argument count>)
     * Invocation:
     *     iasl -fe refs.txt -d dsdt.aml
     *
     * The following methods were unresolved and many not compile properly
     * because the disassembler had to guess at the number of arguments
     * required for each:
     */
    External (_SB_.ACSM, UnknownObj)
    External (_SB_.BTEN, UnknownObj)
    External (_SB_.ECOK, IntObj)
    External (_SB_.PCI0.LPCB.EC0_, DeviceObj)
    External (_SB_.PCI0.LPCB.EC0_.BLTH, UnknownObj)
    External (_SB_.PCI0.LPCB.EC0_.BLTS, IntObj)
    External (_SB_.PCI0.LPCB.EC0_.MUT1, UnknownObj)
    External (_SB_.PCI0.LPCB.EC0_.WLAN, UnknownObj)
    External (_SB_.PCI0.LPCB.EC0_.WLST, IntObj)
    External (_SB_.PCI0.LPCB.EC0_.XQ90, MethodObj)
    External (_SB_.PCI0.LPCB.EC0_.XQ91, MethodObj)
    External (_SB_.PCI0.LPCB.EC0_.XQ92, MethodObj)
    External (_SB_.PCI0.LPCB.EC0_.XQ93, MethodObj)
    External (_SB_.PCI0.NETR, MethodObj)
    External (_SB_.WLAN, UnknownObj)
    External (_SB_.WMID.PHSR, MethodObj)

    Scope (\_SB.PCI0.LPCB.EC0)
    {
        OperationRegion (RFIO, SystemIO, 0x62, 0x05)
        Field (RFIO, ByteAcc, NoLock, Preserve)
        {
            RFDT,   8, 
            Offset (0x04), 
            RFSC,   8
        }

        Method (RFBW, 2, Serialized)
        {
            Local0 = Zero
            While ((Local0 < 0x03E8))
            {
                If (((RFSC & Arg0) == Arg1))
                {
                    Return (One)
                }

                Stall (0x0A)
                Local0++
            }

            Return (Zero)
        }

        Method (RFBR, 1, Serialized)
        {
            If ((RFSC & One))
            {
                Debug = RFDT /* \_SB_.PCI0.LPCB.EC0_.RFDT */
            }

            If (!RFBW (0x02, Zero))
            {
                Return (Ones)
            }

            RFSC = 0x80
            If (!RFBW (0x02, Zero))
            {
                Return (Ones)
            }

            RFDT = Arg0
            If (!RFBW (One, One))
            {
                Return (Ones)
            }

            Return (RFDT) /* \_SB_.PCI0.LPCB.EC0_.RFDT */
        }

        Method (_INI, 0, NotSerialized)  // _INI: Initialize
        {
            If (_OSI ("Darwin"))
            {
                \_SB.WLAN = One
                \_SB.BTEN = One
                Local1 = 0x03
                Local0 = RFBR (0xFE)
                If (((Local0 & 0xFC) == 0x58))
                {
                    Local1 = (Local0 & 0x03)
                }

                Local1 |= One
                \_SB.WMID.PHSR (0x02, (0x10 | (Local1 & One)))
                \_SB.WMID.PHSR (0x02, (0x20 | (Local1 >> One)))
            }
        }

        OperationRegion (RFSR, EmbeddedControl, 0xFE, One)
        Field (RFSR, ByteAcc, NoLock, Preserve)
        {
            RFSB,   8
        }

        Method (RFSV, 0, Serialized)
        {
            If (!\_SB.ECOK)
            {
                Return (Ones)
            }

            Acquire (\_SB.PCI0.LPCB.EC0.MUT1, 0xFFFF)
            Local0 = (0x58 | (\_SB.PCI0.LPCB.EC0.WLST | (\_SB.PCI0.LPCB.EC0.BLTS << One)))
            If ((RFSB != Local0))
            {
                RFSB = Local0
            }

            Release (\_SB.PCI0.LPCB.EC0.MUT1)
            Return (Local0)
        }

        Method (RFAR, 0, Serialized)
        {
            If (CondRefOf (\_SB.PCI0.NETR))
            {
                \_SB.PCI0.NETR ()
            }

            \_SB.WLAN = One
            \_SB.BTEN = One
            If (\_SB.ECOK)
            {
                Acquire (\_SB.PCI0.LPCB.EC0.MUT1, 0xFFFF)
                \_SB.PCI0.LPCB.EC0.WLAN = One
                \_SB.PCI0.LPCB.EC0.BLTH = One
                Release (\_SB.PCI0.LPCB.EC0.MUT1)
            }
        }

        Method (RFRD, 1, Serialized)
        {
            If (!\_SB.ECOK)
            {
                Return (Ones)
            }

            Acquire (\_SB.PCI0.LPCB.EC0.MUT1, 0xFFFF)
            If ((Arg0 == Zero))
            {
                Local0 = \_SB.PCI0.LPCB.EC0.WLST /* External reference */
            }
            Else
            {
                Local0 = \_SB.PCI0.LPCB.EC0.BLTS /* External reference */
            }

            Release (\_SB.PCI0.LPCB.EC0.MUT1)
            Return (Local0)
        }

        Method (RFPW, 0, NotSerialized)
        {
            \_SB.WLAN = One
            \_SB.BTEN = One
        }

        Method (RFSW, 3, Serialized)
        {
            Local1 = (Arg0 & One)
            Local0 = (Arg1 & One)
            RFAR ()
            If (((Arg2 == Zero) && (RFRD (Local1) == Local0)))
            {
                RFSV ()
                Return (Zero)
            }

            If ((Local1 == Zero))
            {
                \_SB.WMID.PHSR (0x02, (0x10 | Local0))
            }
            Else
            {
                \_SB.WMID.PHSR (0x02, (0x20 | Local0))
            }

            Local2 = Zero
            While ((Local2 < 0x0A))
            {
                Local3 = RFRD (Local1)
                If ((Local3 == Ones))
                {
                    Return (0x03)
                }

                If ((Local3 == Local0))
                {
                    RFSV ()
                    Return (One)
                }

                Sleep (0x32)
                Local2++
            }

            RFSV ()
            Return (0x02)
        }

        Method (RFCY, 1, Serialized)
        {
            RFSW ((Arg0 & One), Zero, One)
            Sleep (0x01F4)
            RFSW ((Arg0 & One), One, One)
            Return (RFRD ((Arg0 & One)))
        }

        Method (RFRS, 0, NotSerialized)
        {
            RFAR ()
        }

        Method (RFNT, 0, NotSerialized)
        {
            RFAR ()
            RFSV ()
            If (CondRefOf (\_SB.ACSM))
            {
                Notify (\_SB.ACSM, 0x80) // Status Change
            }
        }

        Method (_Q90, 0, NotSerialized)  // _Qxx: EC Query, xx=0x00-0xFF
        {
            If (_OSI ("Darwin"))
            {
                RFNT ()
            }
            Else
            {
                \_SB.PCI0.LPCB.EC0.XQ90 ()
            }
        }

        Method (_Q91, 0, NotSerialized)  // _Qxx: EC Query, xx=0x00-0xFF
        {
            If (_OSI ("Darwin"))
            {
                RFNT ()
            }
            Else
            {
                \_SB.PCI0.LPCB.EC0.XQ91 ()
            }
        }

        Method (_Q92, 0, NotSerialized)  // _Qxx: EC Query, xx=0x00-0xFF
        {
            If (_OSI ("Darwin"))
            {
                RFNT ()
            }
            Else
            {
                \_SB.PCI0.LPCB.EC0.XQ92 ()
            }
        }

        Method (_Q93, 0, NotSerialized)  // _Qxx: EC Query, xx=0x00-0xFF
        {
            If (_OSI ("Darwin"))
            {
                RFNT ()
            }
            Else
            {
                \_SB.PCI0.LPCB.EC0.XQ93 ()
            }
        }
    }
}

