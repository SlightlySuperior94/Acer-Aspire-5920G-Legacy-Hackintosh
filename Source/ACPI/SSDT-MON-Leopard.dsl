/*
 * SSDT-MON-Leopard (3 Dec 2026): sensor device for FakeSMC 3.1 ACPIMonitor on Mac OS X 10.4 / 10.5 only.
 * Reads what SSDT-SENS's \_SB.ACSM already provides; adds no EC fields and no timer (ACPIMonitor evaluates
 * these only when something reads the SMC key), so it can never hold the laptop awake.
 *   TCPU  EC CPU temperature (CTMP, EC 0x58), degrees C          -> SMC Th0H
 *   FAN0  fan RPM from the EC tach period, 983040 / period        -> SMC F0Ac
 */
DefinitionBlock ("", "SSDT", 2, "ACER", "MONLEO", 0x00001000)
{
    External (\_SB.ACSM, DeviceObj)
    External (\_SB.ACSM.TCPU, MethodObj)
    External (\_SB.ACSM.FANS, MethodObj)

    Scope (\_SB)
    {
        Device (SMCD)
        {
            Name (_HID, "MON0000")
            Name (_CID, "monitor")
            Method (_STA, 0, NotSerialized)
            {
                If (CondRefOf (\_SB.ACSM.TCPU)) { Return (0x0B) }
                Return (Zero)
            }
            Method (TCPU, 0, Serialized)
            {
                Local0 = \_SB.ACSM.TCPU ()
                If ((Local0 > 0) && (Local0 < 128)) { Return (Local0) }
                Return (Zero)
            }
            Method (FAN0, 0, Serialized)
            {
                If (!CondRefOf (\_SB.ACSM.FANS)) { Return (Zero) }
                Local0 = \_SB.ACSM.FANS ()
                Local1 = DerefOf (Local0 [Zero])
                If ((Local1 < 0x60) || (Local1 >= 0xFFFF)) { Return (Zero) }
                Return (0x000F0000 / Local1)
            }
        }
    }
}
