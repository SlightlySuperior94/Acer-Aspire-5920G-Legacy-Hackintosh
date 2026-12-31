/*
 * Acer Aspire 5920G - give the PCI host bridge a _UID.
 * The firmware PCI0 has _HID/_CID only (no _UID, _ADR or _BBN). Apple's own tables carry _UID Zero on PCI0,
 * and "_UID Zero on PCI0" is the documented DSDT-side fix for boards that stall at "[ PCI configuration begin ]"
 * with the 10.6.8 / 10.7 IOPCIFamily + AppleACPIPlatform pair. Used only in the STOCKPCI variant.
 * Compile: iasl -oE ; tools/strip_ext.py
 */
DefinitionBlock ("", "SSDT", 2, "ACER", "PCI0UID", 0x00001000)
{
    External (\_SB.PCI0, DeviceObj)

    Scope (\_SB.PCI0)
    {
        Name (_UID, Zero)
    }
}
