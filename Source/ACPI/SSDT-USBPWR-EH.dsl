/*
 * Acer Aspire 5920G - USB port power budget for IOUSBFamily (10.5 - 10.10; harmless on 10.11+), v1.
 * One _DSM per controller (EHC1 1D,7 / EHC2 1A,7 / USB1-USB5 UHCI). The DSDT has no _DSM on these nodes.
 * Integers, not buffers: IOUSBFamily reads the keys with OSDynamicCast(OSNumber) (343.4.3+, 424.4.1, 458.4.1,
 * 560.4.2, 630.4.5 IOUSBHubPolicyMaker::AllocateExtraPower); 315.4.1 AppleUSBEHCI casts blindly, so OSData
 * (OpenCore DeviceProperties) is unsafe there.
 *   AAPL,current-available        1200  per-port ceiling incl. the 500 mA base (=> at most +700 extra per port)
 *   AAPL,current-extra             700  extra pool above 500 mA (per root hub on 10.6.8+, system-wide on 10.5)
 *   AAPL,current-in-sleep            0  10.5 / 10.6: suppresses AppleUSBHub's numPorts x 500 mA default; unused in the 458.4.1-630.4.5 sources, where IOUSBFamily sets standard-port-current-in-sleep 500 itself
 *   AAPL,max-port-current-in-sleep 500  10.6.8 - 10.10: no extra in sleep; presence of
 *   AAPL,current-extra-in-sleep      0  this key stops the MacBookPro4,1 table (1000 / 500) from applying
 * Same values on all seven controllers: 10.7+ copies the first root hub's set into IOResources.
 * Paths: \_SB.PCI0 USB1 1D,0 / USB2 1D,1 / USB3 1D,2 / USB4 1A,0 / USB5 1A,1 / EHC1 1D,7 / EHC2 1A,7 (stock DSDT).
 * THIS IS THE -EH VARIANT: for configs whose ACPI/Patch renames EHC1/EHC2 to EH01/EH02 (MacBookPro5,1 ehc_rename).
 * Every other config loads SSDT-USBPWR.aml.
 * The _DSM answers only Apple's property UUID a0b5b7c6-1318-441c-b0c9-fe695eaf949b; any other UUID gets Buffer {0}.
 * No _PRW, _PSW, GPE, EC or SMI: nothing here can wake or hold the machine awake.
 * Compile with: iasl -oE, then strip External opcodes.
 */
DefinitionBlock ("", "SSDT", 2, "ACER", "USBPWRE", 0x00001001)
{
    External (\_SB.PCI0.EH01, DeviceObj)
    External (\_SB.PCI0.EH02, DeviceObj)
    External (\_SB.PCI0.USB1, DeviceObj)
    External (\_SB.PCI0.USB2, DeviceObj)
    External (\_SB.PCI0.USB3, DeviceObj)
    External (\_SB.PCI0.USB4, DeviceObj)
    External (\_SB.PCI0.USB5, DeviceObj)

    Method (\UPWR, 2, NotSerialized)    // Arg0 = _DSM UUID, Arg1 = _DSM function index
    {
        If (LNot (_OSI ("Darwin")))
        {
            Return (Buffer (One) { 0x00 })
        }
        If (LNotEqual (Arg0, ToUUID ("a0b5b7c6-1318-441c-b0c9-fe695eaf949b")))   // Apple device-properties UUID only
        {
            Return (Buffer (One) { 0x00 })
        }
        If (LEqual (Arg1, Zero))
        {
            Return (Buffer (One) { 0x03 })
        }
        Return (Package (0x0A)
        {
            "AAPL,current-available",        0x04B0,
            "AAPL,current-extra",            0x02BC,
            "AAPL,current-in-sleep",         Zero,
            "AAPL,max-port-current-in-sleep", 0x01F4,
            "AAPL,current-extra-in-sleep",   Zero
        })
    }

    Scope (\_SB.PCI0.EH01) { Method (_DSM, 4, NotSerialized) { Return (\UPWR (Arg0, Arg2)) } }
    Scope (\_SB.PCI0.EH02) { Method (_DSM, 4, NotSerialized) { Return (\UPWR (Arg0, Arg2)) } }
    Scope (\_SB.PCI0.USB1) { Method (_DSM, 4, NotSerialized) { Return (\UPWR (Arg0, Arg2)) } }
    Scope (\_SB.PCI0.USB2) { Method (_DSM, 4, NotSerialized) { Return (\UPWR (Arg0, Arg2)) } }
    Scope (\_SB.PCI0.USB3) { Method (_DSM, 4, NotSerialized) { Return (\UPWR (Arg0, Arg2)) } }
    Scope (\_SB.PCI0.USB4) { Method (_DSM, 4, NotSerialized) { Return (\UPWR (Arg0, Arg2)) } }
    Scope (\_SB.PCI0.USB5) { Method (_DSM, 4, NotSerialized) { Return (\UPWR (Arg0, Arg2)) } }
}
