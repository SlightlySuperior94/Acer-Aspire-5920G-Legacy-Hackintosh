/*
 * SSDT-CpuPm-5e - Acer Aspire 5920G / Core 2 Duo T9300 (Penryn CPUID 10676, microcode 0x607). Main table from 13 Nov 2026.
 *
 * 9 P-states, the MacBookPro4,1 layout: ACPI_SMC_PlatformPlugin's MacBookPro4,1 CPU control loop has
 * StepDataDict "num-states 9" (program SP4); with 5d's 6 states it logged "no sub-config match for MacBookPro4,1
 * with 6 p-states, using default stepper instead".
 *   P0  2501 MHz  IDA marker (ACPI convention for opportunistic boost: max + 1 MHz, same control as P1). Penryn IDA
 *       engages by itself when P0/P1 is requested, IA32_MISC_ENABLE[38] is clear (it is: 0x13_6485_2489) and the
 *       other core is in C3 or deeper; then this core runs at the PERF_STATUS max ratio 13.5x = 2.7 GHz.
 *   P1..P8  12.5, 12, 11, 10, 9, 8, 7, 6x.
 * VIDs: this unit's PERF_STATUS (0x06174D2906004D29): max VID 0x29 (1.225 V), min VID 0x17 (1.000 V); intermediate
 * states on the straight line between (12.5x, 0x29) and (6x, 0x17), rounded UP (as the Intel reference code builds
 * Cpu0Ist): 12x 0x28, 11x 0x25, 10x 0x23, 9x 0x20, 8x 0x1D, 7x 0x1A (5d's values unchanged; 12x and 7x added).
 * Power column = 35 W x (f/2500) x (V/1.225)^2.
 * _CST: the BIOS's own Cpu0Cst AC branch for this CPU: C1 (MWAIT 0x00), C2 (0x10), C4 (0x30, latency 0x39). C4 needs
 * the HPET IRQ fix (SSDT-HPET + RTC/TIMR patches) because the LAPIC timer stops in C3+; the config always pairs them.
 * Rollback: alt-configs/config-cpupm-6state-c2.plist (5d: 6 states, C1/C2, no HPET changes).
 */
DefinitionBlock ("", "SSDT", 1, "ACER", "CpuPmV5", 0x00001002)
{
    External (\_PR.CPU0, ProcessorObj)
    External (\_PR.CPU1, ProcessorObj)
    Scope (\_PR.CPU0)
    {
        Name (_PPC, Zero)
        Name (_PSS, Package (0x09)
        {
            Package (0x06) { 0x09C5, 0x88B8, 0x0A, 0x0A, 0x4C29, 0x4C29 },  // 2501 MHz = IDA marker: CPU runs 13.5x (2.7 GHz) when the other core is in C4
            Package (0x06) { 0x09C4, 0x88B8, 0x0A, 0x0A, 0x4C29, 0x4C29 },  // 2500 MHz, ratio 12.5, VID 0x29 = 1.2250 V
            Package (0x06) { 0x0960, 0x8096, 0x0A, 0x0A, 0x0C28, 0x0C28 },  // 2400 MHz, ratio 12, VID 0x28 = 1.2125 V
            Package (0x06) { 0x0898, 0x6EB1, 0x0A, 0x0A, 0x0B25, 0x0B25 },  // 2200 MHz, ratio 11, VID 0x25 = 1.1750 V
            Package (0x06) { 0x07D0, 0x6064, 0x0A, 0x0A, 0x0A23, 0x0A23 },  // 2000 MHz, ratio 10, VID 0x23 = 1.1500 V
            Package (0x06) { 0x0708, 0x5130, 0x0A, 0x0A, 0x0920, 0x0920 },  // 1800 MHz, ratio 9, VID 0x20 = 1.1125 V
            Package (0x06) { 0x0640, 0x4362, 0x0A, 0x0A, 0x081D, 0x081D },  // 1600 MHz, ratio 8, VID 0x1D = 1.0750 V
            Package (0x06) { 0x0578, 0x36EB, 0x0A, 0x0A, 0x071A, 0x071A },  // 1400 MHz, ratio 7, VID 0x1A = 1.0375 V
            Package (0x06) { 0x04B0, 0x2BBB, 0x0A, 0x0A, 0x0617, 0x0617 }   // 1200 MHz, ratio 6, VID 0x17 = 1.0000 V
        })
        Name (_PSD, Package (0x01)
        {
            Package (0x05) { 0x05, Zero, Zero, 0xFE, 0x02 }
        })
        Name (_CST, Package (0x04)
        {
            0x03,
            Package (0x04)
            {
                ResourceTemplate () { Register (FFixedHW, 0x01, 0x02, 0x0000000000000000, 0x01, ) },
                0x01, 0x01, 0x03E8
            },
            Package (0x04)
            {
                ResourceTemplate () { Register (FFixedHW, 0x01, 0x02, 0x0000000000000010, 0x01, ) },
                0x02, 0x01, 0x01F4
            },
            Package (0x04)
            {
                ResourceTemplate () { Register (FFixedHW, 0x01, 0x02, 0x0000000000000030, 0x03, ) },
                0x03, 0x39, 0x64
            }
        })
    }
    Scope (\_PR.CPU1)
    {
        Name (_PPC, Zero)
        Method (_PSS, 0, NotSerialized) { Return (\_PR.CPU0._PSS) }
        Method (_PSD, 0, NotSerialized) { Return (\_PR.CPU0._PSD) }
        Method (_CST, 0, NotSerialized) { Return (\_PR.CPU0._CST) }
    }
}
