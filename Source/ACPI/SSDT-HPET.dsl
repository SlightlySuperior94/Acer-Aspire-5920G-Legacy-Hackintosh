/*
 * Acer Aspire 5920G - HPET with interrupts (opt-in, used only by alt-configs/config-cstate-c4.plist).
 * Firmware HPET (\_SB.PCI0.LPCB.HPET) declares only its 1 KiB MMIO window, no IRQs. With deep C-states
 * (C4) the LAPIC timer stops on Penryn, so the kernel needs a working HPET to wake the CPU.
 * Standard fix: HPET gets IRQ 0 and 8; RTC (IRQ 8) and TIMR (IRQ 0) drop theirs (two ACPI byte patches
 * in the same alt-config). Firmware _CRS is renamed to XCRS for this device only (unique byte pattern).
 * Base 0xFED00000 matches the HPET ACPI table of this machine.
 */
DefinitionBlock ("", "SSDT", 2, "ACER", "HPET", 0x00001000)
{
    External (\_SB.PCI0.LPCB.HPET, DeviceObj)

    Scope (\_SB.PCI0.LPCB.HPET)
    {
        Name (BUFX, ResourceTemplate ()
        {
            IRQNoFlags () {0, 8}
            Memory32Fixed (ReadOnly, 0xFED00000, 0x00000400, )
        })
        Method (_CRS, 0, Serialized)
        {
            Return (BUFX)
        }
    }
}
