/*
 * Intel ACPI Component Architecture
 * AML/ASL+ Disassembler version 20230628 (64-bit version)
 * Copyright (c) 2000 - 2023 Intel Corporation
 * 
 * Disassembling to symbolic ASL+ operators
 *
 * Disassembly of sens.aml, Thu Dec  3 06:54:18 2026
 *
 * Original Table Header:
 *     Signature        "SSDT"
 *     Length           0x00000743 (1859)
 *     Revision         0x02
 *     Checksum         0xEE
 *     OEM ID           "ACER"
 *     OEM Table ID     "SENS"
 *     OEM Revision     0x00003500 (13568)
 *     Compiler ID      "INTL"
 *     Compiler Version 0x20230628 (539166248)
 */
DefinitionBlock ("", "SSDT", 2, "ACER", "SENS", 0x00003502)
{
    /*
     * iASL Warning: There were 2 external control methods found during
     * disassembly, but only 1 was resolved (1 unresolved). Additional
     * ACPI tables may be required to properly disassemble the code. This
     * resulting disassembler output file may not compile because the
     * disassembler did not know how many arguments to assign to the
     * unresolved methods. Note: SSDTs can be dynamically loaded at
     * runtime and may or may not be available via the host OS.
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
    External (_SB_.BAT1, DeviceObj)
    External (_SB_.BAT1._BIF, MethodObj)    // 0 Arguments
    External (_SB_.BAT1.BTIN, IntObj)
    External (_SB_.ECOK, IntObj)
    External (_SB_.PCI0.LPCB.EC0_, DeviceObj)
    External (_SB_.PCI0.LPCB.EC0_.BLTS, FieldUnitObj)
    External (_SB_.PCI0.LPCB.EC0_.CTMP, FieldUnitObj)
    External (_SB_.PCI0.LPCB.EC0_.ERAM, OpRegionObj)
    External (_SB_.PCI0.LPCB.EC0_.MUT1, MutexObj)
    External (_SB_.PCI0.LPCB.EC0_.RFCY, MethodObj)    // 1 Arguments
    External (_SB_.PCI0.LPCB.EC0_.RFSW, MethodObj)    // Warning: Unknown method, guessing 3 arguments
    External (_SB_.PCI0.LPCB.EC0_.WLST, FieldUnitObj)
    External (_SB_.PCI0.MCHC.MHBR, FieldUnitObj)
    External (_SB_.PCI0.MCHC.MHEN, FieldUnitObj)
    External (_SB_.WMID.PHSR, MethodObj)    // 2 Arguments

    Scope (\_SB.PCI0.LPCB.EC0)
    {
        Field (ERAM, ByteAcc, NoLock, Preserve)
        {
            EDMP,   2040
        }

        Field (ERAM, ByteAcc, NoLock, Preserve)
        {
            Offset (0x55), 
            XFAL,   8, 
            Offset (0x5C), 
            XFTL,   8, 
            XFTH,   8, 
            XFAP,   8, 
            Offset (0x60), 
            XF60,   8, 
            Offset (0x63), 
            XFMD,   8
        }

        Method (FANS, 0, Serialized)
        {
            If (!\_SB.ECOK)
            {
                Return (Package (0x05)
                {
                    0xFFFF, 
                    0xFF, 
                    0xFF, 
                    0xFF, 
                    0xFF
                })
            }

            Local3 = Package (0x05)
                {
                    Zero, 
                    Zero, 
                    Zero, 
                    Zero, 
                    Zero
                }
            Acquire (\_SB.PCI0.LPCB.EC0.MUT1, 0xFFFF)
            Local1 = XFTH /* \_SB_.PCI0.LPCB.EC0_.XFTH */
            Local0 = XFTL /* \_SB_.PCI0.LPCB.EC0_.XFTL */
            Local2 = XFTH /* \_SB_.PCI0.LPCB.EC0_.XFTH */
            If ((Local1 != Local2))
            {
                Local0 = XFTL /* \_SB_.PCI0.LPCB.EC0_.XFTL */
                Local1 = Local2
            }

            Local3 [Zero] = ((Local1 << 0x08) | Local0)
            Local3 [One] = XFAL /* \_SB_.PCI0.LPCB.EC0_.XFAL */
            Local3 [0x02] = XFAP /* \_SB_.PCI0.LPCB.EC0_.XFAP */
            Local3 [0x03] = XFMD /* \_SB_.PCI0.LPCB.EC0_.XFMD */
            Local3 [0x04] = XF60 /* \_SB_.PCI0.LPCB.EC0_.XF60 */
            Release (\_SB.PCI0.LPCB.EC0.MUT1)
            Return (Local3)
        }

        Method (FANL, 1, Serialized)
        {
            If ((!\_SB.ECOK || ((Arg0 < One) || (Arg0 > 0x04))))
            {
                Return (Ones)
            }

            Acquire (\_SB.PCI0.LPCB.EC0.MUT1, 0xFFFF)
            XFAP = Arg0
            Local0 = XFAP /* \_SB_.PCI0.LPCB.EC0_.XFAP */
            Release (\_SB.PCI0.LPCB.EC0.MUT1)
            Return (Local0)
        }

        /* 0x3502 (SMC5920G 1.5.47): FANW writes the held fan level (EC 0x5E) and nothing else: no read-back inside
           MUT1 (the driver reads EC 0x5E with ECRB on its next tick). Returns Arg0, or Ones when refused. FANL is
           kept as it was for older drivers. FANM takes EC0.MUT1 and gives it back at once: the driver times it to
           tell a wait for the EC mutex from a slow EC write. */
        Method (FANW, 1, Serialized)
        {
            If ((!\_SB.ECOK || ((Arg0 < One) || (Arg0 > 0x04))))
            {
                Return (Ones)
            }

            Acquire (\_SB.PCI0.LPCB.EC0.MUT1, 0xFFFF)
            XFAP = Arg0
            Release (\_SB.PCI0.LPCB.EC0.MUT1)
            Return (Arg0)
        }

        Method (FANM, 0, Serialized)
        {
            Acquire (\_SB.PCI0.LPCB.EC0.MUT1, 0xFFFF)
            Release (\_SB.PCI0.LPCB.EC0.MUT1)
            Return (Zero)
        }

        Method (FANA, 0, Serialized)
        {
            If (!\_SB.ECOK)
            {
                Return (Ones)
            }

            Acquire (\_SB.PCI0.LPCB.EC0.MUT1, 0xFFFF)
            Local0 = XFAL /* \_SB_.PCI0.LPCB.EC0_.XFAL */
            If ((Local0 == Zero))
            {
                XFAL = One
            }
            ElseIf ((Local0 <= 0x04))
            {
                XFAP = Local0
            }

            Release (\_SB.PCI0.LPCB.EC0.MUT1)
            Return (Local0)
        }

        Method (ECRB, 1, Serialized)
        {
            If ((!\_SB.ECOK || (Arg0 > 0xFE)))
            {
                Return (0xFFFF)
            }

            OperationRegion (ECR1, EmbeddedControl, Arg0, One)
            Field (ECR1, ByteAcc, NoLock, Preserve)
            {
                ECB1,   8
            }

            Acquire (\_SB.PCI0.LPCB.EC0.MUT1, 0xFFFF)
            Local0 = ECB1 /* \_SB_.PCI0.LPCB.EC0_.ECRB.ECB1 */
            Release (\_SB.PCI0.LPCB.EC0.MUT1)
            Return (Local0)
        }
    }

    Scope (\_SB)
    {
        Device (ACSM)
        {
            Name (_HID, "ACSM0001")  // _HID: Hardware ID
            Name (_UID, Zero)  // _UID: Unique ID
            Method (_STA, 0, NotSerialized)  // _STA: Status
            {
                If (!_OSI ("Darwin"))
                {
                    Return (Zero)
                }

                Return (0x0B)
            }

            Method (TJMX, 0, NotSerialized)
            {
                Return (0x69)
            }

            Method (TCPU, 0, Serialized)
            {
                If (\_SB.ECOK)
                {
                    Acquire (\_SB.PCI0.LPCB.EC0.MUT1, 0xFFFF)
                    Local0 = \_SB.PCI0.LPCB.EC0.CTMP /* External reference */
                    Release (\_SB.PCI0.LPCB.EC0.MUT1)
                    Return (Local0)
                }

                Return (Zero)
            }

            Method (RFEC, 0, Serialized)
            {
                If (\_SB.ECOK)
                {
                    Acquire (\_SB.PCI0.LPCB.EC0.MUT1, 0xFFFF)
                    Local0 = (\_SB.PCI0.LPCB.EC0.WLST | (\_SB.PCI0.LPCB.EC0.BLTS << One))
                    Release (\_SB.PCI0.LPCB.EC0.MUT1)
                    Return (Local0)
                }

                Return (0xFF)
            }

            Method (RFGT, 1, Serialized)
            {
                Return ((\_SB.WMID.PHSR (One, (Arg0 & One)) & One))
            }

            Method (RFST, 2, Serialized)
            {
                If (CondRefOf (\_SB.PCI0.LPCB.EC0.RFSW))
                {
                    \_SB.PCI0.LPCB.EC0.RFSW ((Arg0 & One), (Arg1 & One), Zero)
                }

                Local0 = RFEC ()
                If ((Local0 == 0xFF))
                {
                    Return (Ones)
                }

                Return (((Local0 >> (Arg0 & One)) & One))
            }

            Method (RFCY, 1, Serialized)
            {
                If (CondRefOf (\_SB.PCI0.LPCB.EC0.RFCY))
                {
                    Return (\_SB.PCI0.LPCB.EC0.RFCY ((Arg0 & One)))
                }

                Return (Ones)
            }

            Method (ECRB, 1, NotSerialized)
            {
                Return (\_SB.PCI0.LPCB.EC0.ECRB (Arg0))
            }

            Method (FANS, 0, NotSerialized)
            {
                Return (\_SB.PCI0.LPCB.EC0.FANS ())
            }

            Method (FANL, 1, NotSerialized)
            {
                Return (\_SB.PCI0.LPCB.EC0.FANL (Arg0))
            }

            Method (FANA, 0, NotSerialized)
            {
                Return (\_SB.PCI0.LPCB.EC0.FANA ())
            }

            Method (FANW, 1, NotSerialized)
            {
                Return (\_SB.PCI0.LPCB.EC0.FANW (Arg0))
            }

            Method (FANM, 0, NotSerialized)
            {
                Return (\_SB.PCI0.LPCB.EC0.FANM ())
            }

            Method (MCHT, 0, Serialized)
            {
                If (!\_SB.PCI0.MCHC.MHEN)
                {
                    Return (Package (0x00){})
                }

                Local0 = (\_SB.PCI0.MCHC.MHBR << 0x0E)
                OperationRegion (MCTS, SystemMemory, (Local0 + 0x1000), 0x14)
                Field (MCTS, ByteAcc, NoLock, Preserve)
                {
                    Offset (0x01), 
                    TSC1,   16, 
                    Offset (0x04), 
                    TSS1,   16, 
                    TR1,    8, 
                    Offset (0x08), 
                    RTR1,   8, 
                    Offset (0x10), 
                    TTP1,   32
                }

                Local1 = Package (0x05)
                    {
                        Zero, 
                        Zero, 
                        Zero, 
                        Zero, 
                        Zero
                    }
                Local1 [Zero] = TSC1 /* \_SB_.ACSM.MCHT.TSC1 */
                Local1 [One] = TSS1 /* \_SB_.ACSM.MCHT.TSS1 */
                Local1 [0x02] = TR1 /* \_SB_.ACSM.MCHT.TR1_ */
                Local1 [0x03] = RTR1 /* \_SB_.ACSM.MCHT.RTR1 */
                Local1 [0x04] = TTP1 /* \_SB_.ACSM.MCHT.TTP1 */
                Return (Local1)
            }

            Method (ECDM, 0, Serialized)
            {
                If (\_SB.ECOK)
                {
                    Acquire (\_SB.PCI0.LPCB.EC0.MUT1, 0xFFFF)
                    Local0 = \_SB.PCI0.LPCB.EC0.EDMP
                    Release (\_SB.PCI0.LPCB.EC0.MUT1)
                    Return (Local0)
                }

                Return (Buffer (One)
                {
                     0x00                                             // .
                })
            }
        }
    }

    Scope (\_SB.BAT1)
    {
        /* 0x3501 (SMC5920G 1.5.41): _BIX = this battery's _BIF plus the EC's own cycle counter, MCYC (EC0 ERAM 0x78-0x79,
           the field the firmware's WMI method Z00M reads). Without _BIX, SMCBatteryManager (10.6+) makes the cycle
           count up as (design - full) x 1000 / design and AppleACPIBatteryManager (10.5) as (design - full) / 7. */
        Method (_BIX, 0, Serialized)  // _BIX: Battery Information Extended
        {
            Local0 = _BIF ()
            Local1 = Package (0x14)
                {
                    Zero, One, Zero, Zero, One, Zero, Zero, Zero,
                    0xFFFFFFFF, 0x00017318, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF,
                    Zero, Zero, "", "", "", ""
                }
            Local2 = Zero
            While ((Local2 < 0x07))
            {
                Local1 [(Local2 + One)] = DerefOf (Local0 [Local2])
                Local2++
            }

            Local2 = 0x07
            While ((Local2 < 0x0D))
            {
                Local1 [(Local2 + 0x07)] = DerefOf (Local0 [Local2])
                Local2++
            }

            Local3 = 0xFFFF
            If ((\_SB.ECOK && \_SB.BAT1.BTIN))
            {
                Local3 = CBRW (0x78)
            }

            If ((Local3 < 0xFFFF))
            {
                Local1 [0x08] = Local3
            }
            Else
            {
                Local4 = DerefOf (Local0 [One])
                Local5 = DerefOf (Local0 [0x02])
                If ((((Local4 > Local5) && (Local5 > Zero)) && (Local4 < 0xFFFF)))
                {
                    Local1 [0x08] = (((Local4 - Local5) * 0x03E8) / Local4)
                }
                Else
                {
                    Local1 [0x08] = Zero
                }
            }

            Return (Local1)
        }

        Name (CBTK, 0x0BB8)
        Method (CBRW, 1, Serialized)
        {
            Local0 = \_SB.PCI0.LPCB.EC0.ECRB (Arg0)
            Local1 = \_SB.PCI0.LPCB.EC0.ECRB ((Arg0 + One))
            If (((Local0 > 0xFF) || (Local1 > 0xFF)))
            {
                Return (0xFFFF)
            }

            Return (((Local1 << 0x08) | Local0))
        }

        Method (CBIS, 0, Serialized)
        {
            Local0 = Package (0x08)
                {
                    0x00010002, 
                    0xFFFFFFFF, 
                    0xFFFFFFFF, 
                    0xFFFFFFFF, 
                    0xFFFFFFFF, 
                    0xFFFFFFFF, 
                    0xFFFFFFFF, 
                    0xFFFFFFFF
                }
            If ((\_SB.ECOK && \_SB.BAT1.BTIN))
            {
                Local1 = CBRW (0x7C)
                If (((Local1 != Zero) && (Local1 != 0xFFFF)))
                {
                    Local0 [One] = Local1
                }
            }

            Return (Local0)
        }

        Method (CBSS, 0, Serialized)
        {
            If ((\_SB.ECOK && \_SB.BAT1.BTIN))
            {
                Local1 = CBRW (0x7A)
                If (((Local1 > 0x09E3) && (Local1 < 0x0E2E)))
                {
                    CBTK = Local1
                }
            }

            Local0 = Package (0x08)
                {
                    Zero, 
                    0xFFFFFFFF, 
                    0xFFFFFFFF, 
                    0xFFFFFFFF, 
                    0xFFFFFFFF, 
                    0xFFFFFFFF, 
                    0xFFFFFFFF, 
                    0xFFFFFFFF
                }
            Local0 [Zero] = CBTK /* \_SB_.BAT1.CBTK */
            Return (Local0)
        }
    }
}

