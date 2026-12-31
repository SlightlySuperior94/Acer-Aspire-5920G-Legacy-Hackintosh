/*
 * SSDT-CpuPm-5f - Acer Aspire 5920G / Core 2 Duo T9300 (Penryn CPUID 10676, microcode 0x607). Main table from 14 Nov 2026.
 * Same as 5e except P0's control/status: 0x4D29 (the IDA operating point) instead of 0x4C29.
 *
 * Why (14 Nov, collect-perf 14:24 with SMC5920G 1.3.3): with 5e's P0 = 0x4C29 the single-core phase stayed at
 * ratio 12.5 / 2500 MHz while the other core was 92-95 % idle, so IDA never engaged. Penryn engages IDA only when
 * the OS requests the IDA operating point itself: the Intel reference code / coreboot (src/cpu/intel/speedstep,
 * speedstep_get_limits) builds the turbo _PSS entry from MSR_FSB_CLOCK_VCC (0xCE)[63:32] = IDA ratio + VID and writes
 * that as control. On this CPU IA32_PERF_STATUS[47:32] (the max operating point, which reports the IDA point while IDA
 * is enabled) = 0x4D29: ratio 13 + half bit = 13.5x, VID 0x29. The CPU itself ran at 0x4D29 at boot (PERF_STATUS low
 * word 0x4D29 with the other core parked). A P0 request of 0x4D29 runs 13.5x only while the other core is in C3 or
 * deeper (CC3/CC4); with both cores busy the CPU stays at 12.5x. VID 0x29 is the fused VID of that point, so the
 * voltage is the CPU's own, not a guess. SMC5920G 1.4.0 logs MSR 0xCE / 0x199 / 0x1A0 and counts IDA seconds.
 * Rollback: alt-configs/config-cpupm-noida.plist (5e).
 *
 * History (5e):
 * 9 P-states, the MacBookPro4,1 layout: ACPI_SMC_PlatformPlugin's MacBookPro4,1 CPU control loop has
 * StepDataDict "num-states 9" (program SP4); with 5d's 6 states it logged "no sub-config match for MacBookPro4,1
 * with 6 p-states, using default stepper instead".
 *   P0  2501 MHz  IDA marker (ACPI convention for opportunistic boost: max + 1 MHz). 5e used P1's control here,
 *       assuming IDA engages on a P1 request (IA32_MISC_ENABLE[38] is clear: 0x13_6485_2489); hardware said no (above).
 *   P1..P8  12.5, 12, 11, 10, 9, 8, 7, 6x.
 * VIDs: this unit's PERF_STATUS (0x06174D2906004D29): max VID 0x29 (1.225 V), min VID 0x17 (1.000 V); intermediate
 * states on the straight line between (12.5x, 0x29) and (6x, 0x17), rounded UP (as the Intel reference code builds
 * Cpu0Ist): 12x 0x28, 11x 0x25, 10x 0x23, 9x 0x20, 8x 0x1D, 7x 0x1A (5d's values unchanged; 12x and 7x added).
 * Power column = 35 W x (f/2500) x (V/1.225)^2.
 * _CST: the BIOS's own Cpu0Cst AC branch for this CPU: C1 (MWAIT 0x00), C2 (0x10), C4 (0x30, latency 0x39). C4 needs
 * the HPET IRQ fix (SSDT-HPET + RTC/TIMR patches) because the LAPIC timer stops in C3+; the config always pairs them.
 * Rollback: alt-configs/config-cpupm-6state-c2.plist (5d: 6 states, C1/C2, no HPET changes).
 */
DefinitionBlock ("", "SSDT", 1, "ACER", "CpuPmV6", 0x00001003)
{
    External (\_PR.CPU0, ProcessorObj)
    External (\_PR.CPU1, ProcessorObj)
    Scope (\_PR.CPU0)
    {
        Name (_PPC, Zero)
        Name (_PSS, Package (0x09)
        {
            Package (0x06) { 0x09C5, 0x88B8, 0x0A, 0x0A, 0x4D29, 0x4D29 },  // 2501 MHz = IDA state (ACPI convention P1 + 1 MHz): request 13.5x @ VID 0x29, granted while the other core is in C3/C4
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
