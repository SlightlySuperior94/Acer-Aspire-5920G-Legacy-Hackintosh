/*
 * SSDT-CpuPm-5c4 - Acer Aspire 5920G / Core 2 Duo T9300 (Penryn CPUID 10676, microcode 0x607).
 *
 * Opt-in variant of SSDT-CpuPm-5c with the firmware's C4 state (alt-configs/config-cstate-c4.plist).
 * Use only after sleep/wake works with 5c; deep C-states stop the LAPIC timer and the HPET has no IRQs. P-states (_PSS/_PPC/_PSD) are unchanged from 5b.
 * _CST is new: 5b had one C1 entry (access size 0) and every logged boot printed
 *   ACPI_SMC_PlatformPlugin::pushCPU_CSTData - _CST evaluation failed (x2, CPU0 and CPU1).
 * The C-states below are the BIOS's own Cpu0Cst (ROM module Q00, PmRef/Cpu0Cst rev 0x3001),
 * branch "CFGD & 0x80", which is what the firmware returns on AC for this CPU
 * (runtime CFGD 0x11376BF7): C1 MWAIT 0x00, C2 MWAIT 0x10, C4 MWAIT 0x30 (reported as type 3),
 * same latencies and power figures, same FFixedHW encoding Apple's own tables use.
 * Both CPUs get static objects (no Load() from firmware memory, no _PDC dependency).
 * The OEM CpuPm SSDT is still dropped by ACPI/Delete; SSDT-PMVARS still supplies CFGD/PDC0/PDC1
 * for the OEM Cpu0Tst/Cpu1Tst throttling tables.
 */
DefinitionBlock ("", "SSDT", 1, "ACER", "CpuPmC4", 0x00001001)
{
    External (\_PR.CPU0, ProcessorObj)
    External (\_PR.CPU1, ProcessorObj)

    Scope (\_PR.CPU0)
    {
        Name (_PPC, Zero)
        Name (_PSS, Package (0x06)
        {
            Package (0x06) { 0x09C4, 0x88B8, 0x0A, 0x0A, 0x4C29, 0x4C29 },  // 2500 MHz, ratio 12.5
            Package (0x06) { 0x0898, 0x6D60, 0x0A, 0x0A, 0x0B29, 0x0B29 },  // 2200
            Package (0x06) { 0x07D0, 0x61A8, 0x0A, 0x0A, 0x0A29, 0x0A29 },  // 2000
            Package (0x06) { 0x0708, 0x5208, 0x0A, 0x0A, 0x0929, 0x0929 },  // 1800
            Package (0x06) { 0x0640, 0x4268, 0x0A, 0x0A, 0x0829, 0x0829 },  // 1600
            Package (0x06) { 0x04B0, 0x2EE0, 0x0A, 0x0A, 0x0629, 0x0629 }   // 1200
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
