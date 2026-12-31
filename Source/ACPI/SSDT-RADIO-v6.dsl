/*
 * Acer Aspire 5920G - wireless / Bluetooth buttons and radio switching (v6, 26 Nov 2026).
 *
 * The wireless and Bluetooth buttons are handled by the EC itself (WPC8769L firmware in the BIOS image,
 * disassembled): button routine 0x85F2 (WLAN) / 0x8654 (BT)
 *     if EC 0x60 bit 0 (WLAN) / bit 1 (BLTH) is CLEAR: do nothing but refresh the LED   <- button gate
 *     else toggle WLST (bit 6) / BLTS (bit 7), drive W_DISABLE# (GPIO action 0x1D/0x1E, BT 0x1B/0x1C)
 *     and raise SCI event 0x90 (WLAN on) / 0x91 (off) / 0x92 (BT on) / 0x93 (off).
 * EC 0x60 bits 0/1 are "radio allowed" flags the BIOS sets from NVS \_SB.WLAN / \_SB.BTEN (EC0._REG and _WAK).
 * v4 and earlier mirrored the radio STATE into those bits: the first button press that switched a radio off also
 * cleared its gate, so every later press was ignored -> "turning WiFi / Bluetooth back on with the button never
 * works". v5 keeps both gate bits (and their NVS copies) at 1 and tracks the state only in WLST / BLTS.
 *
 * Software switching (preference pane / acer-wifi-sync / SMC5920G setProperties) uses the Launch Manager path:
 *   WMID.PHSR (0x02, 0x10 | v) WLAN, (0x02, 0x20 | v) BT  -> SW SMI 0x91 -> EC private command 0x23-0x26 on
 *   port 0x6C -> the same EC routines as the button (state bit, W_DISABLE#, SCI event).
 *
 *   EC0._INI   macOS: gate bits + NVS = 1, both radios ON at every boot (before the OS EC handler exists; the
 *              firmware _REG then copies NVS into EC 0x60).
 *   RFAR       re-arm the button gates (NVS + EC 0x60 bits 0/1 = 1).
 *   RFSW(d,v,f) d 0 WLAN / 1 BT, v 0 off / 1 on, f 1 = send even if the EC already reports v. Re-arms, then
 *              SMI 0x91 only when the real state (EC WLST / BLTS) differs, then waits up to 0.5 s for the EC to
 *              report the new state. Returns 0 nothing to do, 1 switched (EC confirms), 2 sent but the EC still
 *              reports the old state, 3 sent, EC not readable yet (no check). v5 returned 1 for every switch sent.
 *   RFCY(d)    power-cycle a radio: SMI off, 0.5 s, SMI on (W_DISABLE# pulse; restarts a stuck card / BT module).
 *   RFRS       kept for older SSDT-WAK / tools: re-arms the gates only (no SMI). Nothing calls it on wake any more.
 *   RFPW       NVS \_SB.WLAN / \_SB.BTEN = 1 only (no EC access, no SMI). SSDT-WAK v1007 calls it just before the
 *              firmware _WAK (XWAK), which copies those bits into the EC's button gates: the S3 resume path can
 *              leave them at 0, and the buttons were then ignored until SMC5920G re-armed the gates seconds later.
 *
 * Every LaptopDump of this machine (25 Nov, 9 dumps, OpenCore picker) reads EC 0x60 = C0: both radios on, both
 * button gates closed, CPLE clear. The BIOS POST switches the radios on; only the OS's EC0._REG opens the gates.
 *   _Q90.._Q93 the EC already switched: re-arm + Notify (\_SB.ACSM, 0x80) so SMC5920G re-reads the state at once.
 * Windows / Linux: firmware behaviour (XQ90..XQ93 notify WMID for Launch Manager / acer-wmi).
 * Requires the DSDT renames _Q90.._Q93 -> XQ90..XQ93. No _REG rename.
 * Compile: iasl -oE, then strip External opcodes (10.5-10.7 ACPICA rejects them).
 */
DefinitionBlock ("", "SSDT", 2, "ACER", "RADIO", 0x00006000)
{
    External (\_SB.WMID, DeviceObj)
    External (\_SB.WMID.PHSR, MethodObj)
    External (\_SB.WLAN, FieldUnitObj)
    External (\_SB.BTEN, FieldUnitObj)
    External (\_SB.ECOK, IntObj)
    External (\_SB.ACSM, DeviceObj)
    External (\_SB.PCI0.LPCB.EC0, DeviceObj)
    External (\_SB.PCI0.LPCB.EC0.WLAN, FieldUnitObj)
    External (\_SB.PCI0.LPCB.EC0.BLTH, FieldUnitObj)
    External (\_SB.PCI0.LPCB.EC0.WLST, FieldUnitObj)
    External (\_SB.PCI0.LPCB.EC0.BLTS, FieldUnitObj)
    External (\_SB.PCI0.LPCB.EC0.MUT1, MutexObj)
    External (\_SB.PCI0.LPCB.EC0.XQ90, MethodObj)
    External (\_SB.PCI0.LPCB.EC0.XQ91, MethodObj)
    External (\_SB.PCI0.LPCB.EC0.XQ92, MethodObj)
    External (\_SB.PCI0.LPCB.EC0.XQ93, MethodObj)

    Scope (\_SB.PCI0.LPCB.EC0)
    {
        Method (_INI, 0, NotSerialized)
        {
            If (_OSI ("Darwin"))      /* macOS only: Windows/Linux keep the firmware / Launch Manager behaviour */
            {
                Store (One, \_SB.WLAN)
                Store (One, \_SB.BTEN)
                \_SB.WMID.PHSR (0x02, 0x11)
                \_SB.WMID.PHSR (0x02, 0x21)
            }
        }

        Method (RFAR, 0, Serialized)
        {
            Store (One, \_SB.WLAN)
            Store (One, \_SB.BTEN)
            If (\_SB.ECOK)
            {
                Acquire (\_SB.PCI0.LPCB.EC0.MUT1, 0xFFFF)
                Store (One, \_SB.PCI0.LPCB.EC0.WLAN)
                Store (One, \_SB.PCI0.LPCB.EC0.BLTH)
                Release (\_SB.PCI0.LPCB.EC0.MUT1)
            }
        }

        /* real radio state from the EC: WLST / BLTS (EC 0x60 bits 6 / 7); Ones when the EC is not usable yet */
        Method (RFRD, 1, Serialized)
        {
            If (LNot (\_SB.ECOK))
            {
                Return (Ones)
            }
            Acquire (\_SB.PCI0.LPCB.EC0.MUT1, 0xFFFF)
            If (LEqual (Arg0, Zero))
            {
                Store (\_SB.PCI0.LPCB.EC0.WLST, Local0)
            }
            Else
            {
                Store (\_SB.PCI0.LPCB.EC0.BLTS, Local0)
            }
            Release (\_SB.PCI0.LPCB.EC0.MUT1)
            Return (Local0)
        }

        /* NVS copies of the button gates only: _WAK (SSDT-WAK v1007) calls this before XWAK copies them to the EC */
        Method (RFPW, 0, NotSerialized)
        {
            Store (One, \_SB.WLAN)
            Store (One, \_SB.BTEN)
        }

        /* Arg0: 0 = WLAN, 1 = Bluetooth.  Arg1: 0 = off, 1 = on.  Arg2: 1 = send even if already in that state.
           Returns 0 already in that state, 1 switched and confirmed by the EC, 2 the EC did not follow in 0.5 s,
           3 sent while the EC is not readable. One SMI per call: a second one is the caller's decision. */
        Method (RFSW, 3, Serialized)
        {
            Store (And (Arg0, One), Local1)
            Store (And (Arg1, One), Local0)
            RFAR ()
            If (LAnd (LEqual (Arg2, Zero), LEqual (RFRD (Local1), Local0)))
            {
                Return (Zero)
            }
            If (LEqual (Local1, Zero))
            {
                \_SB.WMID.PHSR (0x02, Or (0x10, Local0))
            }
            Else
            {
                \_SB.WMID.PHSR (0x02, Or (0x20, Local0))
            }
            Store (Zero, Local2)
            While (LLess (Local2, 0x0A))
            {
                Store (RFRD (Local1), Local3)
                If (LEqual (Local3, Ones))
                {
                    Return (0x03)
                }
                If (LEqual (Local3, Local0))
                {
                    Return (One)
                }
                Sleep (0x32)
                Increment (Local2)
            }
            Return (0x02)
        }

        /* power-cycle one radio (W_DISABLE# off -> on): the "force it back on" path */
        Method (RFCY, 1, Serialized)
        {
            RFSW (And (Arg0, One), Zero, One)
            Sleep (0x01F4)
            RFSW (And (Arg0, One), One, One)
            Return (RFRD (And (Arg0, One)))
        }

        Method (RFRS, 0, NotSerialized)
        {
            RFAR ()
        }

        Method (RFNT, 0, NotSerialized)
        {
            RFAR ()
            If (CondRefOf (\_SB.ACSM))
            {
                Notify (\_SB.ACSM, 0x80)
            }
        }

        /* Windows/Linux: the firmware events (renamed XQ9x) notify WMID for Launch Manager / acer-wmi */
        Method (_Q90, 0, NotSerialized) { If (_OSI ("Darwin")) { RFNT () } Else { \_SB.PCI0.LPCB.EC0.XQ90 () } }
        Method (_Q91, 0, NotSerialized) { If (_OSI ("Darwin")) { RFNT () } Else { \_SB.PCI0.LPCB.EC0.XQ91 () } }
        Method (_Q92, 0, NotSerialized) { If (_OSI ("Darwin")) { RFNT () } Else { \_SB.PCI0.LPCB.EC0.XQ92 () } }
        Method (_Q93, 0, NotSerialized) { If (_OSI ("Darwin")) { RFNT () } Else { \_SB.PCI0.LPCB.EC0.XQ93 () } }
    }
}
