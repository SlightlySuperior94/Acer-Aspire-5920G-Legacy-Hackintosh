/*
 * Acer Aspire 5920G - USBX for IOUSBHostFamily (10.11 and the 10.12-26 tree only), v1.
 * AppleBusPowerController reads these from \_SB.USBX._DSM (acidanthera SSDT-EC-USBX, Dortania "Fixing USB Power").
 * Wake: 1200 mA per port, 2700 mA budget (4 x 500 base + 700 extra: safe whether the key is read as total or extra).
 * Sleep keys left out on purpose: the ports carry no VBUS in S3 with USB wake disabled (config _PRW patches).
 * Load only if the tree has no other USBX. If AppleBusPowerController needs an "EC" device on this tree, add
 * acidanthera's fake EC (_HID "ACID0001", Darwin-only _STA); never rename EC0.
 * The _DSM answers only Apple's property UUID a0b5b7c6-1318-441c-b0c9-fe695eaf949b; any other UUID gets Buffer {0}.
 * Compile with: iasl -oE.
 */
DefinitionBlock ("", "SSDT", 2, "ACER", "USBX", 0x00001001)
{
    Scope (\_SB)
    {
        Device (USBX)
        {
            Name (_ADR, Zero)
            Method (_DSM, 4, NotSerialized)
            {
                If (LNotEqual (Arg0, ToUUID ("a0b5b7c6-1318-441c-b0c9-fe695eaf949b")))   // Apple device-properties UUID only
                {
                    Return (Buffer (One) { 0x00 })
                }
                If (LEqual (Arg2, Zero))
                {
                    Return (Buffer (One) { 0x03 })
                }
                Return (Package (0x04)
                {
                    "kUSBWakePortCurrentLimit", 0x04B0,
                    "kUSBWakePowerSupply",      0x0A8C
                })
            }
            Method (_STA, 0, NotSerialized)
            {
                If (_OSI ("Darwin")) { Return (0x0F) }
                Return (Zero)
            }
        }
    }
}
