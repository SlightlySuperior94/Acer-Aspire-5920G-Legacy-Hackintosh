/*
 * SSDT-CpuPm-5d4 - Acer Aspire 5920G / Core 2 Duo T9300 (Penryn CPUID 10676, microcode 0x607).
 *
 * Same as SSDT-CpuPm-5c4 except the P-state voltages. 5c used VID 0x29 (1.225 V) in every state.
 * This unit's own MSR_IA32_PERF_STATUS (SysReport CPUInfo.txt) = 0x06174D2906004D29:
 *   bits 47:32 max FID/VID 0x4D29 (13.5x with IDA, VID 0x29 = 1.225 V)
 *   bits 53:48 min VID 0x17 (1.000 V), bits 28:24 min FID 6.
 * Intermediate VIDs are the straight line between (12.5x, 0x29) and (6x, 0x17), which is how the
 * Intel reference code builds Cpu0Ist at POST, each rounded UP (never below the line).
 * Power column = 35 W x (f/2500) x (V/1.225)^2.
 * IDA: no fake 13.5x state. Penryn engages IDA by itself when the top state is requested and the
 * other core sits in C3 or deeper, so it only happens with the C4 table (5d4).
 * Fallback: alt-configs/config-cpupm-5c.plist (flat 1.225 V, the tested table).
 */
DefinitionBlock ("", "SSDT", 1, "ACER", "CpuPmV4", 0x00001001)
{
    External (\_PR.CPU0, ProcessorObj)
    External (\_PR.CPU1, ProcessorObj)

    Scope (\_PR.CPU0)
    {
        Name (_PPC, Zero)
        Name (_PSS, Package (0x06)
        {
            Package (0x06) { 0x09C4, 0x88B8, 0x0A, 0x0A, 0x4C29, 0x4C29 },  // 2500 MHz, ratio 12.5, VID 0x29 = 1.2250 V
            Package (0x06) { 0x0898, 0x6EB1, 0x0A, 0x0A, 0x0B25, 0x0B25 },  // 2200 MHz, ratio 11, VID 0x25 = 1.1750 V
            Package (0x06) { 0x07D0, 0x6064, 0x0A, 0x0A, 0x0A23, 0x0A23 },  // 2000 MHz, ratio 10, VID 0x23 = 1.1500 V
            Package (0x06) { 0x0708, 0x5130, 0x0A, 0x0A, 0x0920, 0x0920 },  // 1800 MHz, ratio 9, VID 0x20 = 1.1125 V
            Package (0x06) { 0x0640, 0x4362, 0x0A, 0x0A, 0x081D, 0x081D },  // 1600 MHz, ratio 8, VID 0x1D = 1.0750 V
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
