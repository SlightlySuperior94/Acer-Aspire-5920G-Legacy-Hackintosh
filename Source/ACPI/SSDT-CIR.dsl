
DefinitionBlock ("", "SSDT", 2, "ACER", "CIR1", 0x00002000)
{
    External (\_SB.PCI0.LPCB.CIR, DeviceObj)
    External (\_SB.PCI0.LPCB.CIR.ENFG, MethodObj)
    External (\_SB.PCI0.LPCB.CIR.EXFG, MethodObj)
    External (\_SB.PCI0.LPCB.CIR.INTR, FieldUnitObj)
    External (\_SB.PCI0.LPCB.CIR.IOAH, FieldUnitObj)
    External (\_SB.PCI0.LPCB.CIR.IOAL, FieldUnitObj)
    External (\_SB.PCI0.LPCB.CIR.ACTR, FieldUnitObj)

    // Winbond CIR, HID WEC1020 once OSYS is Vista.
    // This is not an Apple USB IR receiver. AppleIRController will not bind.
    // The logical devices are turned on at the Vista resources, IO 0x600 and 0x620, IRQ 4.
    Scope (\_SB.PCI0.LPCB.CIR)
    {
        Method (_INI, 0, NotSerialized)
        {
            If (_OSI ("Darwin"))      // v2: macOS only; Windows/Linux keep the firmware setup
            {
                ENFG (0x03)
                INTR = 0x04
                IOAH = 0x06
                IOAL = Zero
                ACTR = One
                EXFG ()
                ENFG (0x04)
                INTR = Zero
                IOAH = 0x06
                IOAL = 0x20
                ACTR = One
                EXFG ()
            }
        }
    }
}
