/*
 * SSDT-CpuPm-5h - Acer Aspire 5920G / T9300: 5g plus Super LFM (opt-in, alt-configs/config-cpupm-slfm.plist).
 * Super LFM (Penryn + PM965 "dynamic FSB frequency switching"): ratio 8 with the FSB halved inside the CPU and the
 * GMCH after a handshake (no change on the external BCLK) = 800 MHz at VID 0x11 (0.925 V). Supported AND enabled on
 * this unit: MSR_EXT_CONFIG 0xEE = 0x9EB90400, bits 27 (supported) and 28 (enabled, set by the BIOS); the BIOS
 * itself leaves the second core in it at boot (IA32_PERF_CTL 0x8811 in SMC5920G's msr-boot). Control = 0x8811 as
 * coreboot encodes it (bit 15 dynamic FSB, ratio bits 12:8, VID 5:0, from MSR 0xCE[15:0]).
 * The MacBookPro4,1 CPU loop wants 9 states, so 7x is left out: IDA, 12.5, 12, 11, 10, 9, 8, 6, SLFM.
 * UNTESTED with AppleIntelCPUPowerManagement: check collect-perf (lowest MHz ~800 in idle, no TSC drift:
 * SMC5920G "tsc-hpet-khz" stays ~2500000) before keeping it.
 */
DefinitionBlock ("", "SSDT", 1, "ACER", "CpuPmV6", 0x00001104)
{
    External (\_PR.CPU0, ProcessorObj)
    External (\_PR.CPU1, ProcessorObj)
    Scope (\_PR.CPU0)
    {
        Name (_PPC, Zero)
        Name (_PSS, Package (0x09)
        {
            Package (0x06) { 0x09C5, 0x88B8, 0x0A, 0x0A, 0x4D29, 0x4D29 },  // 2501 MHz = IDA state (P1 + 1 MHz): 13.5x @ VID 0x29 (MSR 0xCE[63:32]), granted while the other core is in C3/C4
            Package (0x06) { 0x09C4, 0x88B8, 0x0A, 0x0A, 0x4C22, 0x4C22 },  // 2500 MHz, ratio 12.5, VID 0x22 = 1.1375 V (IA32_PLATFORM_ID HFM point, what the CPU runs by itself)
            Package (0x06) { 0x0960, 0x8340, 0x0A, 0x0A, 0x0C22, 0x0C22 },  // 2400 MHz, ratio 12,   VID 0x22 = 1.1375 V
            Package (0x06) { 0x0898, 0x7315, 0x0A, 0x0A, 0x0B20, 0x0B20 },  // 2200 MHz, ratio 11,   VID 0x20 = 1.1125 V
            Package (0x06) { 0x07D0, 0x63F9, 0x0A, 0x0A, 0x0A1E, 0x0A1E },  // 2000 MHz, ratio 10,   VID 0x1E = 1.0875 V
            Package (0x06) { 0x0708, 0x57EB, 0x0A, 0x0A, 0x091D, 0x091D },  // 1800 MHz, ratio 9,    VID 0x1D = 1.0750 V
            Package (0x06) { 0x0640, 0x4A8E, 0x0A, 0x0A, 0x081B, 0x081B },  // 1600 MHz, ratio 8,    VID 0x1B = 1.0500 V
            Package (0x06) { 0x04B0, 0x32B8, 0x0A, 0x0A, 0x0617, 0x0617 },  // 1200 MHz, ratio 6,    VID 0x17 = 1.0000 V (IA32_THERM2_CTL LFM point)
            Package (0x06) { 0x0320, 0x1CEE, 0x0A, 0x0A, 0x8811, 0x8811 }   // 800 MHz = Super LFM: dynamic FSB (bit 15, FSB halved in CPU + GMCH) ratio 8, VID 0x11 = 0.9250 V (MSR 0xCE[15:0])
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
