/*
 * SSDT-CpuPm-5u2 (25 Nov 2026) - UNDERVOLT TEST, never a default. SSDT-CpuPm-5i with every P-state's VID lowered by
 * 7 steps (87.5 mV), never below the CPU's own minimum VID 0x17 (1.0000 V). Same ratios, same 9 states, same _CST.
 * Why: the machine reaches 90 - 93 C in 20 - 30 s of load (collect-perf 23 Nov); dynamic power goes with V^2
 * (2500 MHz: 1.0500 V instead of 1.1375 V = 15 % less). The stable margin differs per CPU: a too-low voltage shows as a
 * freeze, a panic or wrong results under load. Test: alt-configs/config-undervolt-2.plist, then collect-perf
 * (cpu2 phase) and 15 minutes of real load; back to the main config at the first oddity.
 * Built with iasl -oE + tools/strip_ext.py (a fresh build of 5i.dsl reproduces 5i.aml byte for byte, checked).
 */
/*
 * SSDT-CpuPm-5i (19 Nov 2026, 14:55) = 5g with one change: the _CST entry for MWAIT 0x30 has Type 4, not 3.
 * Apple's ACPI_SMC_PlatformPlugin (10.9.5 binary, pushCPU_CSTData) reads the _CST Type field as the C-state number
 * (1..7; 5 and 6/7 have their own branches), not as the ACPI type 1-3, and Macs' own tables are written that way.
 * With Type 3 no perf log ever showed a deep C-state: HPET timer 0 never re-armed, idle 67 C, IDA never engaged.
 * Same finding on InsanelyMac ("DSDT - Vanilla Speedstep", p. 63): "Using 3 just won't trigger C4"; 0x4 does.
 * Rollback: alt-configs/config-cpupm-cst-type3.plist (= SSDT-CpuPm-5g).
 * BUILD: SSDT-CpuPm-5i.aml is SSDT-CpuPm-5g.aml with byte 349 (the Type) 03 -> 04, OEM revision 0x1005 and a new
 * checksum - NOT a fresh iasl build: iasl 20230628 adds an If (Zero) { External ... } block (29 bytes) that the tested
 * 5g.aml does not have, and old ACPI interpreters may not know the External opcode.
 *
 * SSDT-CpuPm-5g - Acer Aspire 5920G / Core 2 Duo T9300 (Penryn CPUID 10676). Main table from 14 Nov 2026 (16:00).
 * Same as 5f (IDA P0 0x4D29, 9 states, C1/C2/C4) with the VIDs of P1..P7 corrected.
 *
 * Why: 5d/5e/5f took the top VID from IA32_PERF_STATUS[47:32] = 0x4D29. That field reports the IDA point while IDA
 * is in use (coreboot src/cpu/intel/speedstep/speedstep.c: "The values in IA32_PERF_STATUS change when using turbo
 * mode"; the normal maximum is in IA32_PLATFORM_ID). SMC5920G 1.4.0's MSR snapshot on this unit (14 Nov 15:16):
 *   IA32_PLATFORM_ID 0x001C0000_98F4CC22 -> HFM 12.5x @ VID 0x22 (1.1375 V)
 *   IA32_PERF_STATUS 0x06174C22_06004C22 -> the CPU itself runs 12.5x @ VID 0x22 when IDA is not granted
 *   MSR_FSB_CLOCK_VCC 0x80174D29_43450811 -> IDA 13.5x @ VID 0x29 (1.2250 V), Super LFM 0x0811 @ VID 0x11
 *   IA32_THERM2_CTL 0x617 -> LFM 6x @ VID 0x17 (1.0000 V)
 * So every 5f state from 12.5x down to 7x asked for up to 87.5 mV more than the CPU's own operating points
 * (12.5x at 1.225 V instead of 1.1375 V: about 16 % more dynamic core power at the most used state).
 * 5g: P1 = the HFM point 0x4C22; P2..P7 on the straight line between (12.5x, 0x22) and (6x, 0x17), rounded UP
 * (Intel reference code / coreboot speedstep_gen_pstates interpolate the same two points; rounding up keeps every
 * state at or above that line). P0 stays the fused IDA point 0x4D29. Power = 35 W x (f / 2500) x (V / 1.1375)^2.
 * Rollbacks: alt-configs/config-cpupm-vid-old.plist (5f), config-cpupm-noida.plist (5e).
 * Super LFM (800 MHz, dynamic FSB) is in SSDT-CpuPm-5h / alt-configs/config-cpupm-slfm.plist (opt-in).
 *
 * History (5f/5e): 9 P-states = the MacBookPro4,1 layout (ACPI_SMC_PlatformPlugin CPU loop "num-states 9").
 * _CST: the BIOS's own Cpu0Cst AC branch for this CPU: C1 (MWAIT 0x00), C2 (0x10), C4 (0x30, latency 0x39). With
 * IA32_MISC_ENABLE 0x13_6485_2489 (C2E bit 26, C4E bit 32, hard C4E bit 33 set by the BIOS) C2 and C4 are the
 * enhanced (voltage-lowering) states. C4 needs the HPET IRQ fix (SSDT-HPET + RTC/TIMR patches); the config pairs them.
 */
DefinitionBlock ("", "SSDT", 1, "ACER", "CpuPmV6", 0x00001007)
{
    External (\_PR.CPU0, ProcessorObj)
    External (\_PR.CPU1, ProcessorObj)
    Scope (\_PR.CPU0)
    {
        Name (_PPC, Zero)
        Name (_PSS, Package (0x09)
        {
            Package (0x06) { 0x09C5, 0x88B8, 0x0A, 0x0A, 0x4D22, 0x4D22 },  // 2501 MHz = IDA state, ratio 13.5, VID 0x22 = 1.1375 V (was 0x29 = 1.2250 V)
            Package (0x06) { 0x09C4, 0x747E, 0x0A, 0x0A, 0x4C1B, 0x4C1B },  // 2500 MHz, ratio 12.5, VID 0x1B = 1.0500 V (was 0x22 = 1.1375 V)
            Package (0x06) { 0x0960, 0x6FD6, 0x0A, 0x0A, 0x0C1B, 0x0C1B },  // 2400 MHz, ratio 12, VID 0x1B = 1.0500 V (was 0x22 = 1.1375 V)
            Package (0x06) { 0x0898, 0x61B1, 0x0A, 0x0A, 0x0B19, 0x0B19 },  // 2200 MHz, ratio 11, VID 0x19 = 1.0250 V (was 0x20 = 1.1125 V)
            Package (0x06) { 0x07D0, 0x5488, 0x0A, 0x0A, 0x0A17, 0x0A17 },  // 2000 MHz, ratio 10, VID 0x17 = 1.0000 V (was 0x1E = 1.0875 V)
            Package (0x06) { 0x0708, 0x4C14, 0x0A, 0x0A, 0x0917, 0x0917 },  // 1800 MHz, ratio 9, VID 0x17 = 1.0000 V (was 0x1D = 1.0750 V)
            Package (0x06) { 0x0640, 0x43A0, 0x0A, 0x0A, 0x0817, 0x0817 },  // 1600 MHz, ratio 8, VID 0x17 = 1.0000 V (was 0x1B = 1.0500 V)
            Package (0x06) { 0x0578, 0x3B2C, 0x0A, 0x0A, 0x0717, 0x0717 },  // 1400 MHz, ratio 7, VID 0x17 = 1.0000 V (was 0x19 = 1.0250 V)
            Package (0x06) { 0x04B0, 0x32B8, 0x0A, 0x0A, 0x0617, 0x0617 }   // 1200 MHz, ratio 6, VID 0x17 = 1.0000 V (was 0x17 = 1.0000 V)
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
                0x04, 0x39, 0x64    /* 5i: Type = C-state number, see header */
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
