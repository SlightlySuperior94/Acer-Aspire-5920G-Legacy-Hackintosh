/* ==== 1.8 (31 Dec 2026): the readers for 2011 and 2012 laptops,
   Sandy Bridge and Ivy Bridge with a 6 or 7 series chipset, made for the Acer Aspire 5750G (HM65, HD 3000, GT 520M,
   BCM57785, AR9287). Register meanings: coreboot (bd82x6x, sandybridge, inteltool), Linux i915, ath9k. They write to the
   same files as the readers for later laptops. ==== */
static int snb_host(void) { u32 v = cfg(0, 0, 0, 0), d = v >> 16; return (v & 0xFFFF) == 0x8086 && ((d & 0xFFF3) == 0x0100 || (d & 0xFFF3) == 0x0150) && (d & 15) != 12; }   /* 0100 04 08, 0150 54 58 */
static int gen67(void) {                                      /* 6 = HD 2000 / 3000, 7 = HD 2500 / 4000, 0 = neither */
    static const u16 a[] = {0x0102, 0x0106, 0x010A, 0x0112, 0x0116, 0x0122, 0x0126}, b[] = {0x0152, 0x0156, 0x015A, 0x0162, 0x0166, 0x016A};
    u32 id = cfg(0, 2, 0, 0); if ((id & 0xFFFF) != 0x8086 || (cfg(0, 2, 0, 8) >> 24) != 3) return 0;
    for (u32 i = 0; i < 7; i++) if (a[i] == id >> 16) return 6;
    for (u32 i = 0; i < 6; i++) if (b[i] == id >> 16) return 7;
    return 0;
}
static u64 rcba6(void) { u32 v = cfg(0, 31, 0, 0xF0); u64 a = v & 0xFFFFC000u; return pch6() && v != ~0u && (v & 1) && a && mmok(a, 0x4000) && rr(a + 0x3410) != ~0u ? a : 0; }

/* ---- pmc.txt: the power management registers live in the LPC bridge, the ACPI I/O block and RCBA on these chipsets ---- */
static void pmc6(void) {
    u32 a0 = cfg(0, 31, 0, 0xA0), a4 = cfg(0, 31, 0, 0xA4), ac = cfg(0, 31, 0, 0xAC), id = cfg(0, 31, 0, 0) >> 16, io = cfg(0, 31, 0, 0x40) & 0xFF80, v; u64 rc = rcba6();
    ps(id < 0x1E00 ? "6 series chipset (LPC bridge " : "7 series chipset (LPC bridge "); hx(id, 4); ps("), registers of its LPC bridge\r\n");
    rg("ACPI_CNTL  ", cfg(0, 31, 0, 0x44) & 0xFF, "7 ACPI_EN");
    rg("GEN_PMCON_1", a0 & 0xFFFF, "10 BIOS_PCI_EXP,9 PWRBTN_LVL,4 SMI_LOCK,3 PSEUDO_CLKRUN,2 CLKRUN_EN");
    rg("GEN_PMCON_2", a0 >> 16, "7 DRAM_INIT,5 MEM_SR,4 SYS_RST_STS,3 CTS,2 MIN_SLP_S4,1 SYSPWR_FLR,0 PWROK_FLR");
    rg("GEN_PMCON_3", a4 & 0xFFFF, "15 PME_B0_S5_DIS,14 SUS_PWR_FLR,13 WOL_EN_OVRD,12 DIS_SLP_X_STRCH,9 HOST_RST_STS,3 S4ASE,2 RTC_PWR_STS,1 PWR_FLR,0 stay_off_after_G3");
    { static const char *const s3[4] = {"60 us", "1 ms", "50 ms", "2 s"}; ps("  SLP_S3# at least "); ps(s3[a4 >> 10 & 3]); ps(", SLP_S4# at least "); dec(4 - (a4 >> 4 & 3)); ps(a4 & 8 ? " s\r\n" : " s (bit 3 off: NOT enforced, only the built-in minimum applies)\r\n"); }
    if (a4 & 0x4000) ps("  = suspend power was lost since the bit was last cleared\r\n");
    if (a4 & 4) ps("  = RTC power was lost: CMOS battery empty or removed\r\n");
    rg("PMCON lock ", a4 >> 16 & 0xFF, 0); rg("C-state cnf", cfg(0, 31, 0, 0xA8), 0);
    rg("ETR3       ", ac, "31 CF9LOCK,20 CF9GR,18 CWORWRE");
    rg("GPIO_ROUT  ", cfg(0, 31, 0, 0xB8), 0);
    ps("  = GPI 0-15 routed to:"); v = cfg(0, 31, 0, 0xB8); for (u32 i = 0; i < 16; i++) if (v >> 2 * i & 3) { static const char *const to[4] = {"", "SMI", "SCI", "NMI"}; pc(' '); dec(i); pc('='); ps(to[v >> 2 * i & 3]); } nl();
    rg("BIOS_CNTL  ", cfg8(0, 31, 0, 0xDC), "5 SMM_BWP,4 TOP_SWAP,1 BIOS_LOCK_EN,0 BIOS_WRITE_EN");
    rg("SERIRQ_CNTL", cfg8(0, 31, 0, 0x64), 0);
    ps("  PIRQ A-H "); hx(cfg(0, 31, 0, 0x60), 8); pc(' '); hx(cfg(0, 31, 0, 0x68), 8); nl();
    if (io && (cfg(0, 31, 0, 0x44) & 0x80)) {
#define P32(o) inl((u16)(io + (o)))
#define P16(o) inw16((u16)(io + (o)))
        ps("\r\nACPI I/O block at "); hx(io, 4); nl();                /* 14h-19h are never touched: a read enters a C-state */
        rg("PM1_STS   ", P16(0), "15 WAK,14 PCIEXPWAK,11 PRBTNOR,10 RTC,8 PWRBTN,5 GBL,4 BM,0 TMROF"); rg("PM1_EN    ", P16(2), "14 PCIEXPWAK_DIS,10 RTC,8 PWRBTN,5 GBL,0 TMROF");
        v = P32(4); rg("PM1_CNT   ", v, "0 SCI_EN,1 BM_RLD"); ps("  SLP_TYP field "); dec(v >> 10 & 7); ps(" (0 S0, 5 S3, 6 S4, 7 S5)"); nl(); rg("PROC_CNT  ", P32(0x10), "17 THTL_STS,8 FORCE_THTL,4 THTL_EN");
        static const char gp[] = "1 HOT_PLUG,2 SWGPE,6 TCOSCI,7 SMB_WAK,8 RI,9 PCI_EXP,10 BATLOW,11 PME,13 PME_B0,16 GPI0,17 GPI1,18 GPI2,19 GPI3,20 GPI4,21 GPI5,22 GPI6,23 GPI7,24 GPI8,25 GPI9,26 GPI10,27 GPI11,28 GPI12,29 GPI13,30 GPI14,31 GPI15";
        rg("GPE0_STS lo", P32(0x20), gp); rg("GPE0_STS hi", P32(0x24), "3 GPI27,6 WAKE_ALARM"); rg("GPE0_EN lo ", P32(0x28), gp); rg("GPE0_EN hi ", P32(0x2C), "3 GPI27,6 WAKE_ALARM");
        rg("SMI_EN    ", P32(0x30), "0 GBL_SMI,2 BIOS,3 LEGACY_USB,4 SLP_SMI,5 APMC,6 SWSMI_TMR,11 MCSMI,13 TCO,14 PERIODIC,17 LEGACY_USB2,18 INTEL_USB2,27 GPIO_UNLOCK");
        rg("SMI_STS   ", P32(0x34), "2 BIOS,3 LEGACY_USB,4 SLP,5 APM,6 SWSMI_TMR,8 PM1,9 GPE0,10 GPI,11 MCSMI,12 DEVMON,13 TCO,14 PERIODIC,15 SERIRQ,16 SMBUS,17 LEGACY_USB2,18 INTEL_USB2,20 PCI_EXP,21 MONITOR,26 SPI,27 GPIO_UNLOCK");
        rg("ALT_GP_SMI", P32(0x38), 0); rg("UPRWC     ", P16(0x3C), 0); rg("GPE_CNTL  ", P16(0x42), 0); rg("DEVACT    ", P16(0x44), 0); rg("PM2_CNT   ", inb((u16)(io + 0x50)), 0); rg("C3_RES    ", P32(0x54), 0);
        ps("  TCO: count "); hx(P16(0x60) & 0x3FFu, 3); ps(", initial "); hx(P16(0x72) & 0x3FFu, 3); nl();
        rg("TCO1_STS  ", P16(0x64), "12 DMISERR,10 DMISMI,9 DMISCI,8 BIOSWR,7 NEWCENTURY,3 TIMEOUT,2 TCO_INT,1 SW_TCO_SMI,0 NMI2SMI"); rg("TCO2_STS  ", P16(0x66), "4 SMLINK_SLAVE_SMI,2 BOOT,1 SECOND_TIMEOUT,0 INTRUDER");
        rg("TCO1_CNT  ", P16(0x68), "12 LOCK,11 TIMER_HALTED,9 NMI2SMI_EN,8 NMI_NOW"); rg("TCO2_CNT  ", P16(0x6A), 0);
#undef P32
#undef P16
    }
    if (!rc) { ps("\r\nRCBA: switched off or silent, not read\r\n"); goto sata; }
    {
        static const char fd[] = "1 PCI_BRIDGE,2 SATA1,3 SMBUS,4 HD_AUDIO,13 EHCI2,14 LPC,15 EHCI1,16 PCIE1,17 PCIE2,18 PCIE3,19 PCIE4,20 PCIE5,21 PCIE6,22 PCIE7,23 PCIE8,24 THERMAL,25 SATA2,27 XHCI";
        static const struct { u16 o; const char *n, *b; } t[] = {
            {0x0050, "CIR0", 0}, {0x0400, "RPC", 0}, {0x0404, "RPFN", 0}, {0x21A4, "DMI LCAP", 0}, {0x21A8, "DMI LCTL LSTS", 0}, {0x2234, "DMIC", 0},
            {0x3100, "D31IP", 0}, {0x3104, "D30IP", 0}, {0x3108, "D29IP", 0}, {0x310C, "D28IP", 0}, {0x3110, "D27IP", 0}, {0x3114, "D26IP", 0}, {0x3118, "D25IP", 0}, {0x3124, "D22IP", 0}, {0x3128, "D20IP", 0},
            {0x3140, "D31IR D30IR", 0}, {0x3144, "D29IR D28IR", 0}, {0x3148, "D27IR", 0}, {0x314C, "D26IR", 0}, {0x3150, "D25IR", 0}, {0x315C, "D22IR", 0}, {0x3160, "D20IR", 0},
            {0x31FC, "OIC", 0}, {0x3310, "PRSTS", "5 WOL_OVR_WK,0 ME_HOST_WAKE"}, {0x3314, "CIR7", 0}, {0x3318, "PM_CFG", 0}, {0x3324, "CIR8", 0}, {0x3330, "CIR10", 0}, {0x3340, "CIR11", 0}, {0x3350, "CIR13", 0}, {0x33C8, "PMSYNC", 0},
            {0x3400, "RC", "4 upper_CMOS_38-3F_locked,3 lower_CMOS_38-3F_locked,2 upper_CMOS_on"}, {0x3404, "HPTC", "7 HPET_on"}, {0x3410, "GCS", "5 NO_REBOOT,0 BIOS_ILD"}, {0x3414, "BUC", "5 GBE_off,0 TOP_SWAP"},
            {0x3418, "FD (functions off)", fd}, {0x341C, "CG", 0}, {0x3420, "PDSW", 0}, {0x3424, "DISPBDF", 0}, {0x3428, "FD2 (functions off)", "1 MEI1,2 MEI2,3 IDER,4 KT"}, {0x3590, "MISCCTL", 0}, {0x359C, "USBPDO (USB 2 ports off)", 0}, {0x35A0, "USBOCM1", 0}, {0x35A4, "USBOCM2", 0}, {0x35B0, "RMHWKCTL", 0}};
        ps("\r\nRCBA block at "); hx((u32)rc, 8); nl();
        for (u32 i = 0; i < sizeof(t) / sizeof(t[0]); i++) { v = rr(rc + t[i].o); ps("  "); hx(t[i].o, 4); pc(' '); ps(t[i].n); ps(" = "); hx(v, 8); if (t[i].b) bn(v, t[i].b); nl(); }
        v = rr(rc + 0x404); ps("  PCIe ports hidden from the system:"); { int k = 0; for (u32 i = 0; i < 8; i++) if (v >> (4 * i + 3) & 1) { pc(' '); dec(i + 1); k++; } if (!k) ps(" none"); } nl();
        ps("  over-current pins: USB 2 ports"); { u32 m[2] = {rr(rc + 0x35A0), rr(rc + 0x35A4)}; for (u32 i = 0; i < 8; i++) { u32 b = m[i >> 2] >> 8 * (i & 3) & 0xFF; if (!b) continue; ps(" OC"); dec(i); pc('='); int k = 0; for (u32 p = 0; p < 8; p++) if (b >> p & 1) { if (k++) pc(','); dec(p + (i >> 2) * 8); } } } nl();
        ps("  USB 2 port tuning (USBIR0-13):"); for (u32 i = 0; i < 14; i++) { pc(' '); hx(rr(rc + 0x3500 + 4 * i), 8); } nl();
    }
sata:
    for (u32 f = 2; f <= 5; f += 3) if (intel_fn(31, f) && cfg(0, 31, f, 8) >> 24 == 1) {
        ps("\r\nDisk controller 00:1f."); dec(f); kv("MAP", cfg16(0, 31, f, 0x90), 4); kv("PCS", cfg16(0, 31, f, 0x92), 4); kv("SCLKCG", cfg(0, 31, f, 0x94), 8); nl();
        u64 h = cfg(0, 31, f, 8) >> 16 == 0x0106 ? membar(0xF8 | f, 0x24, 0x800) : 0;
        if (!h) continue;
        u32 pi = rr(h + 0x0C), cap = rr(h); if (cap == ~0u) continue;
        ps(" "); kv("CAP", cap, 8); kv("GHC", rr(h + 4), 8); kv("PI", pi, 8); kv("CAP2", rr(h + 0x24), 8); nl();
        for (u32 p = 0; p < 6; p++) if (pi >> p & 1) {
            u64 q = h + 0x100 + 0x80 * p; u32 s = rr(q + 0x28); static const char *const sp[4] = {"no link", "1.5 Gbit/s", "3 Gbit/s", "6 Gbit/s"};
            ps("  port "); dec(p); ps(": "); ps((s >> 4 & 15) < 4 ? sp[s >> 4 & 15] : "?"); kv("SSTS", s, 8); kv("SCTL", rr(q + 0x2C), 8); kv("SERR", rr(q + 0x30), 8); kv("CMD", rr(q + 0x18), 8); kv("SIG", rr(q + 0x24), 8); nl();
        }
    }
    flush("pmc.txt"); sum("Power management, chipset switches, SATA links: pmc.txt\r\n");
}

/* ---- gpio.txt: 76 pads in the GPIO I/O block; the names of their other functions are those of the 6 series datasheet ---- */
static void gpio6(void) {
    static const char pn[] = "BMBUSY#|TACH1|PIRQE#|PIRQF#|PIRQG#|PIRQH#|TACH2|TACH3||OC5#|OC6#|SMBALERT#|LAN_PHY_PWR_CTRL|HDA_DOCK_RST#|OC7#||SATA4GP|TACH0|PCIECLKRQ1#|SATA1GP|PCIECLKRQ2#|SATA0GP|SCLOCK|LDRQ1#||PCIECLKRQ3#|PCIECLKRQ4#|||SLP_LAN#|SUSWARN#|ACPRESENT|"
        "CLKRUN#|HDA_DOCK_EN#|STP_PCI#|NMI#|SATA2GP|SATA3GP|SLOAD|SDATAOUT0|OC1#|OC2#|OC3#|OC4#|PCIECLKRQ5#|PCIECLKRQ6#|PCIECLKRQ7#|PEG_A_CLKRQ#|SDATAOUT1|SATA5GP|REQ1#|GNT1#|REQ2#|GNT2#|REQ3#|GNT3#|PEG_B_CLKRQ#||SML1CLK|OC0#|SML0ALERT#|SUS_STAT#|SUSCLK|SLP_S5#|"
        "CLKOUTFLEX0|CLKOUTFLEX1|CLKOUTFLEX2|CLKOUTFLEX3|TACH4|TACH5|TACH6|TACH7|BATLOW#|PCIECLKRQ0#|SML1ALERT#/PCHHOT#|SML1DATA";
    static const u8 uo[3] = {0x00, 0x30, 0x40}, so[3] = {0x04, 0x34, 0x44}, lo[3] = {0x0C, 0x38, 0x48}, ro[3] = {0x60, 0x64, 0x68};
    u32 b = cfg(0, 31, 0, 0x48) & 0xFF80, on = cfg8(0, 31, 0, 0x4C), rt = cfg(0, 31, 0, 0xB8), us[3], io[3], lv[3], rs[3], bl, iv, ne; const char *p = pn;
    ps("GPIO pads of the 6 / 7 series PCH (I/O block)\r\n\r\n");
    if (!b || !(on & 0x10)) { ps("The GPIO block is switched off: not read\r\n"); flush("gpio.txt"); sum("GPIO: block switched off, not read\r\n"); return; }
    for (u32 i = 0; i < 3; i++) { us[i] = inl((u16)(b + uo[i])); io[i] = inl((u16)(b + so[i])); lv[i] = inl((u16)(b + lo[i])); rs[i] = inl((u16)(b + ro[i])); }
    bl = inl((u16)(b + 0x18)); iv = inl((u16)(b + 0x2C)); ne = inl((u16)(b + 0x28));
    ps("block "); hx(b, 4); kv("BLINK", bl, 8); kv("INV", iv, 8); kv("NMI_EN", ne & 0xFFFF, 4); kv("lock", on & 1, 1); nl();
    for (u32 g = 0; g < 76; g++) {
        u32 w = g >> 5, m = g & 31;
        ps("GPIO"); dec(g); pc(' '); if (g < 10) pc(' ');
        int gp = us[w] >> m & 1;
        if (!gp) { ps("native "); const char *q = p; while (*q && *q != '|') pc(*q++); if (q == p) ps("(none known)"); }
        else {
            ps(io[w] >> m & 1 ? "in =" : "out="); dec(lv[w] >> m & 1);
            if (g < 32 && (iv >> m & 1) && (io[w] >> m & 1)) ps(" inverted");
            if (g < 32 && (bl >> m & 1) && !(io[w] >> m & 1)) ps(" blinking");
            if (g < 16 && (rt >> 2 * g & 3)) ps((rt >> 2 * g & 3) == 1 ? " SMI" : (rt >> 2 * g & 3) == 2 ? " SCI" : " NMI");
            ps("   ("); const char *q = p; while (*q && *q != '|') pc(*q++); if (q == p) ps("GPIO only"); pc(')');
        }
        if (rs[w] >> m & 1) ps(" (kept through a restart)");
        nl();
        while (*p && *p != '|') p++;
        if (*p) p++;
    }
    flush("gpio.txt"); sum("GPIO: all 76 pads of the PCH in gpio.txt\r\n");
}

/* ---- the Management Engine's two status words on a 5, 6 or 7 series chipset ---- */
static void mestat6(u32 b, u32 d, u32 f) {
    static const char *const op[8] = {"preboot", "M0 with UMA", "2", "3", "M3 without UMA", "M0 without UMA", "bring-up", "M0 without UMA, error"},
        *const ph[8] = {"ROM", "BUP", "uKernel", "policy", "module loading", "unknown", "host communication", "7"},
        *const er[8] = {"none", "uncategorised failure", "2", "image failure", "debug failure", "5", "6", "7"};
    u32 h = cfg(b, d, f, 0x40), g = cfg(b, d, f, 0x48);
    if (h == ~0u) return;
    ps("  operation state "); ps(op[h >> 6 & 7]); bn(h, "4 MANUFACTURING_MODE,5 FLASH_PARTITION_TABLE_BAD,9 firmware_ready,10 BRINGUP_LOADER_FAILED,11 update_running");
    ps("; error "); ps((h >> 12 & 15) < 8 ? er[h >> 12 & 15] : "?"); ps("; phase "); ps(ph[g >> 28 & 7]); ps(", status "); hx(g >> 16 & 0xFF, 2); ps(", power event "); hx(g >> 24 & 15, 1); ps("; UMA "); hx(cfg(b, d, f, 0x44), 8); ps("; host general status "); hx(cfg(b, d, f, 0x4C), 8); nl();
}

/* ---- hostbridge.txt ---- */
static void host6(void) {
    static const struct { u8 o, w; const char *n; } hc[] = {{0x40, 1, "PXPEPBAR"}, {0x48, 1, "MCHBAR"}, {0x50, 0, "GGC"}, {0x54, 0, "DEVEN"}, {0x58, 0, "PAVPC"}, {0x5C, 0, "DPR"}, {0x60, 1, "PCIEXBAR"}, {0x68, 1, "DMIBAR"}, {0x70, 1, "MESEG_BASE"}, {0x78, 1, "MESEG_MASK"},
        {0x80, 0, "PAM0-3"}, {0x84, 0, "PAM4-6, LAC"}, {0x88, 0, "SMRAMC"}, {0x90, 1, "REMAPBASE"}, {0x98, 1, "REMAPLIMIT"}, {0xA0, 1, "TOM"}, {0xA8, 1, "TOUUD"}, {0xB0, 0, "BDSM"}, {0xB4, 0, "BGSM"}, {0xB8, 0, "TSEGMB"}, {0xBC, 0, "TOLUD"}, {0xDC, 0, "SKPAD"}, {0xE4, 0, "CAPID0_A"}, {0xE8, 0, "CAPID0_B"}};
    u32 id = cfg(0, 0, 0, 0) >> 16, g = cfg(0, 0, 0, 0x50), de = cfg(0, 0, 0, 0x54), ca = cfg(0, 0, 0, 0xE4), cb = cfg(0, 0, 0, 0xE8); int ivb = id >= 0x0150; u64 v, m;
    ps("Host bridge 00:00.0 ("); ps(ivb ? "Ivy Bridge)\r\n" : "Sandy Bridge)\r\n");
    for (u32 i = 0; i < sizeof(hc) / sizeof(hc[0]); i++) { u32 o = hc[i].o; hx(o, 2); ps(": "); if (hc[i].w) hx(cfg(0, 0, 0, o + 4), 8); hx(cfg(0, 0, 0, o), 8); pc(' '); ps(hc[i].n); nl(); }
    static const char *const dm[8] = {"no limit named", "2667", "2400", "2133", "1867", "1600", "1333", "1067"};
    ps("Graphics stolen memory "); dec(bf(g, 7, 3) * 32); ps(" MB at "); hx(cfg(0, 0, 0, 0xB0) & 0xFFF00000u, 8); ps(", GTT "); dec(bf(g, 9, 8)); ps(" MB, VGA "); ps(g >> 1 & 1 ? "off" : "on"); nl();
    ps("Devices on: PEG0 "); dec(de >> 3 & 1); ps(" PEG1 "); dec(de >> 2 & 1); ps(" PEG2 "); dec(de >> 1 & 1); ps(" graphics "); dec(de >> 4 & 1); ps(" thermal "); dec(de >> 7 & 1); ps("; VT-d "); ps(ca >> 23 & 1 ? "fused off" : "available"); ps("; DDR3 limit "); ps(dm[ivb ? bf(cb, 6, 4) : bf(ca, 2, 0)]); nl(); nl();
    v = hb64(0x48); m = v & 0x7FFFFF8000ull;
    if ((v & 1) && mmok(m, 0x8000) && rr(m + 0x5000) != ~0u) {
        static const struct { u16 o; const char *n; } r[] = {{0x5000, "MAD_CHNL"}, {0x5004, "MAD_DIMM_CH0"}, {0x5008, "MAD_DIMM_CH1"}, {0x500C, "MAD_DIMM_CH2"}, {0x5014, "MAD_ZR"}, {0x5034, "MRC_REVISION"}, {0x5060, "PM_SREF_CONFIG"}, {0x5064, "PM_DLL_CONFIG"}, {0x50FC, "MC_LOCK"},
            {0x5400, "GFXVTBAR"}, {0x5404, "GFXVTBAR high"}, {0x5410, "VTVC0BAR"}, {0x5414, "VTVC0BAR high"}, {0x5880, "MEM_TRML_ESTIMATION_CONFIG"}, {0x5888, "MEM_TRML_THRESHOLDS_CONFIG"}, {0x58A8, "MEM_TRML_INTERRUPT"},
            {0x5930, "PACKAGE_POWER_SKU"}, {0x5934, "PACKAGE_POWER_SKU high"}, {0x5938, "PACKAGE_POWER_SKU_UNIT"}, {0x5948, "GT_PERF_STATUS"}, {0x5978, "PACKAGE_TEMPERATURE"}, {0x597C, "PP0_TEMPERATURE"}, {0x5980, "PP1_TEMPERATURE"}, {0x5994, "RP_STATE_LIMITS"}, {0x5998, "RP_STATE_CAP"}, {0x59A0, "PACKAGE_POWER_LIMIT"}, {0x59A4, "PACKAGE_POWER_LIMIT high"},
            {0x5D10, "SSKPD"}, {0x5D14, "SSKPD high"}, {0x5DA8, "BIOS_RESET_CPL"}, {0x5E00, "MC_BIOS_REQ"}, {0x5E04, "MC_BIOS_DATA"}, {0x5F00, "SAPMCTL"}, {0x5F10, "SAPMTIMERS"}, {0x5F18, "BANDTIMERS"}};
        ps("MCHBAR "); hx64(m); nl(); for (u32 i = 0; i < sizeof(r) / sizeof(r[0]); i++) rl(m, r[i].o, r[i].n);
        u32 md = rr(m + 0x5E04), ck = md & 0xFF, r100 = ivb && (md >> 8 & 1), un = rr(m + 0x5938);
        ps("Memory DDR3, clock multiplier "); dec(ck); ps(r100 ? " x 100 MHz = about " : " x 133.33 MHz = about "); dec(r100 ? ck * 200 : ck * 26667 / 100); ps(" MT/s"); nl();
        for (u32 c = 0; c < 2; c++) {
            u32 d = rr(m + 0x5004 + 4 * c); u64 t = m + 0x4000 + 0x400 * c;
            if (!(d & 0xFFFF)) { ps("Channel "); dec(c); ps(" empty\r\n"); continue; }
            for (u32 k = 0; k < 2; k++) { u32 z = d >> 8 * k & 0xFF; if (!z) continue; ps("Channel "); dec(c); ps((d >> 16 & 1) ^ k ? " slot 1 " : " slot 0 "); dec(z * 256); ps(" MB x"); dec(d >> (19 + k) & 1 ? 16 : 8); ps(", ranks "); dec((d >> (17 + k) & 1) + 1); nl(); }
            u32 b = rr(t), a = rr(t + 4), f = rr(t + 0x298); static const char *const cr[4] = {"1N", "?", "2N", "3N"};
            ps(" "); kv("TC_DBP", b, 8); kv("TC_RAP", a, 8); kv("TC_RWP", rr(t + 8), 8); kv("TC_OTHP", rr(t + 0xC), 8); kv("TC_RFP", rr(t + 0x294), 8); kv("TC_RFTP", f, 8); kv("TC_SRFTP", rr(t + 0x2A4), 8); nl();
            ps("  CL "); dec(bf(b, 11, 8)); ps(" tRCD "); dec(bf(b, 3, 0)); ps(" tRP "); dec(bf(b, 7, 4)); ps(" tRAS "); dec(bf(b, 23, 16)); ps(" CWL "); dec(bf(b, 15, 12)); ps(" tRRD "); dec(bf(a, 3, 0)); ps(" tRTP "); dec(bf(a, 7, 4)); ps(" tWTR "); dec(bf(a, 15, 12)); ps(" tFAW "); dec(bf(a, 23, 16)); ps(" tWR "); dec(bf(a, 28, 24)); ps(" tRFC "); dec(bf(f, 24, 16)); ps(" tREFI "); dec(bf(f, 15, 0)); ps(" command rate "); ps(cr[a >> 30]); nl();
        }
        u32 rp = rr(m + 0x5998), li = rr(m + 0x5994), l = rr(m + 0x59A0), h = rr(m + 0x59A4);
        ps("Graphics clocks: max "); dec((rp & 255) * 50); ps(" base "); dec((rp >> 8 & 255) * 50); ps(" min "); dec((rp >> 16 & 255) * 50); ps(" MHz, limit set "); dec((li & 255) * 50); nl();
        ps("Package limits:"); plim(" PL1 ", l, un); plim("; PL2 ", h, un); ps(h >> 31 ? "; LOCKED" : "; not locked"); ps("; TDP "); watt(rr(m + 0x5930), un & 15); nl();
        ps("Temperatures: package "); dec(rr(m + 0x5978) & 255); ps(" cores "); dec(rr(m + 0x597C) & 255); ps(" graphics "); dec(rr(m + 0x5980) & 255); ps(" C; BIOS setup of power management finished "); dec(rr(m + 0x5DA8) & 1); nl(); nl();
        if (!(ca >> 23 & 1)) { if (de >> 4 & 1) vtd("graphics", rr(m + 0x5400) | (u64)rr(m + 0x5404) << 32); vtd("everything else", rr(m + 0x5410) | (u64)rr(m + 0x5414) << 32); }
    } else { ps("MCHBAR off or silent: not read"); nl(); }
    v = hb64(0x68); m = v & 0x7FFFFFF000ull;
    if ((v & 1) && mmok(m, 0x1000) && rr(m) != ~0u) {
        u32 lc = rr(m + 0x84), ls = rr(m + 0x88); static const char *const gt[4] = {"?", "2.5", "5", "8"};
        ps("DMI link x"); dec(bf(ls, 25, 20)); pc(' '); ps(gt[bf(ls, 17, 16)]); ps(" GT/s, able to do x"); dec(bf(lc, 9, 4)); pc(' '); ps(gt[bf(lc, 1, 0)]); ps(", ASPM "); dec(ls & 3); kv("LCAP", lc, 8); kv("LCTL/LSTS", ls, 8); kv("LCTL2/LSTS2", rr(m + 0x98), 8); nl();
    }
    flush("hostbridge.txt"); sum("Host bridge, memory timings, power limits, VT-d: hostbridge.txt\r\n");
}

/* ---- igpu.txt: Gen6 / Gen7 display. Nothing below 40000h is read (it needs a wake-up write), nor GMBUS2 / 3 in the list ---- */
static const GREG g6Reg[] = {
    {0x41000, 1, 0, "CPU_VGACNTRL"}, {0x42000, 1, 0, "CHICKEN1"}, {0x42014, 1, 0, "FUSE_STRAP"}, {0x42020, 1, 0, "DSPCLK_GATE_D"}, {0x43208, 1, 0, "FBC_CONTROL"}, {0x44000, 4, 0, "DE ISR IMR IIR IER"}, {0x44030, 1, 0, "DIGITAL_PORT_HOTPLUG"},
    {0x45000, 1, 0, "DISP_ARB_CTL"}, {0x45100, 1, 0, "WM0_PIPEA"}, {0x45104, 1, 0, "WM0_PIPEB"}, {0x45108, 3, 0, "WM1 WM2 WM3"}, {0x48250, 2, 0, "BLC_PWM_CPU_CTL2 CTL"},
    {0x145948, 1, 0, "GT_PERF_STATUS"}, {0x145994, 2, 0, "RP_STATE_LIMITS CAP"},
    {0x60000, 6, 0, "A HTOTAL HBLANK HSYNC VTOTAL VBLANK VSYNC"}, {0x6001C, 1, 0, "PIPESRC_A"}, {0x60030, 8, 0, "A DATA_M1 N1 M2 N2 LINK_M1 N1 M2 N2"}, {0x60100, 1, 0, "FDI_TX_CTL_A"},
    {0x61000, 6, 0, "B HTOTAL HBLANK HSYNC VTOTAL VBLANK VSYNC"}, {0x6101C, 1, 0, "PIPESRC_B"}, {0x61100, 1, 0, "FDI_TX_CTL_B"}, {0x64000, 1, 0, "DP_A"},
    {0x68070, 2, 0, "PF_WIN_POS_A SZ"}, {0x68080, 1, 0, "PF_CTL_A"}, {0x68870, 2, 0, "PF_WIN_POS_B SZ"}, {0x68880, 1, 0, "PF_CTL_B"},
    {0x70008, 1, 0, "PIPECONF_A"}, {0x70080, 3, 0, "CURCNTR CURBASE CURPOS A"}, {0x70180, 1, 0, "DSPCNTR_A"}, {0x70184, 2, 0, "DSPLINOFF STRIDE A"}, {0x7019C, 1, 0, "DSPSURF_A"},
    {0x71008, 1, 0, "PIPECONF_B"}, {0x71180, 1, 0, "DSPCNTR_B"}, {0x71184, 2, 0, "DSPLINOFF STRIDE B"}, {0x7119C, 1, 0, "DSPSURF_B"},
    {0xC2000, 2, 0, "SOUTH_CHICKEN1 2"}, {0xC2014, 1, 0, "SFUSE_STRAP"}, {0xC2020, 1, 0, "SOUTH_DSPCLK_GATE_D"}, {0xC4000, 4, 0, "SDE ISR IMR IIR IER"}, {0xC4030, 1, 0, "PCH_PORT_HOTPLUG"}, {0xC5010, 6, 0, "GPIOA-F"}, {0xC5100, 2, 0, "GMBUS0 1"}, {0xC5110, 1, 0, "GMBUS4"}, {0xC5120, 1, 0, "GMBUS5"},
    {0xC6014, 2, 0, "PCH_DPLL_A B"}, {0xC6040, 4, 0, "FPA0 FPA1 FPB0 FPB1"}, {0xC6200, 2, 0, "DREF_CONTROL RAWCLK_FREQ"}, {0xC6208, 3, 0, "TMR_CFG SSC4_PARMS SSC4_AUX"}, {0xC7000, 1, 0, "PCH_DPLL_SEL"}, {0xC7200, 5, 0, "PP STATUS CONTROL ON OFF DIVISOR"}, {0xC8250, 2, 0, "BLC_PWM_PCH_CTL1 2"},
    {0xE0000, 6, 0, "PCH A HTOTAL HBLANK HSYNC VTOTAL VBLANK VSYNC"}, {0xE0300, 1, 0, "TRANS_DP_CTL_A"}, {0xE1000, 6, 0, "PCH B HTOTAL HBLANK HSYNC VTOTAL VBLANK VSYNC"},
    {0xE1100, 1, 0, "PCH_ADPA (VGA)"}, {0xE1140, 1, 0, "HDMIB"}, {0xE1150, 1, 0, "HDMIC"}, {0xE1160, 1, 0, "HDMID"}, {0xE1180, 1, 0, "PCH_LVDS"}, {0xE4100, 1, 0, "DP_B"}, {0xE4200, 1, 0, "DP_C"}, {0xE4300, 1, 0, "DP_D"},
    {0xF0008, 1, 0, "TRANSCONF_A"}, {0xF000C, 1, 0, "FDI_RX_CTL_A"}, {0xF1008, 1, 0, "TRANSCONF_B"}, {0xF100C, 1, 0, "FDI_RX_CTL_B"}};
static void igpu6(int gen) {
    u32 gg = cfg(0, 0, 0, 0x50), lv, pi, p, sel, pll, dp, fp, clk = 0, m, n, vco;
    ps(gen == 6 ? "Sandy Bridge" : "Ivy Bridge"); ps(" graphics as the BIOS left it. Registers behind the graphics engine's own power switch are left out.\r\n\r\n");
    ln("memory taken from RAM"); dec((gg >> 3 & 31) * 32); ps(" MB at "); hx(cfg(0, 2, 0, 0x5C) & 0xFFF00000, 8); ps(", GTT "); dec(gg >> 8 & 3); ps(" MB, aperture at "); hx(cfg(0, 2, 0, 0x18) & 0xF0000000u, 8); nl();
    gG = bar0(0x10, 0x200000);
    if (!gG || G(0x70008) == ~0u) { ps("  registers: not reachable (memory decoding off, asleep, or above 4 GB for the 32-bit build)\r\n"); flush("igpu.txt"); sum("Graphics registers: not reachable\r\n"); return; }
    lv = G(0xE1180); pi = lv >> 29 & 3;
    ln("panel port (LVDS)"); ps(lv >> 31 ? "on, pipe " : "OFF, pipe "); pc((char)('A' + pi)); ps((lv >> 2 & 3) == 3 ? ", TWO channels" : ", one channel"); ps((lv >> 6 & 3) == 3 ? ", 24 bit" : ", 18 bit"); if (lv >> 25 & 1) ps(", dithered"); ps(lv >> 1 & 1 ? ", panel detected at reset" : ", no panel detected at reset"); nl();
    if (G(0x64000) >> 31) { ln("panel port (eDP)"); ps("on"); nl(); }
    if ((lv >> 31) && pi < 2) {
        u32 b = 0x60000 + 0x1000 * pi, ha = (G(b) & 0xFFFF) + 1, ht = (G(b) >> 16) + 1, va = (G(b + 12) & 0xFFFF) + 1, vt = (G(b + 12) >> 16) + 1, hs = G(b + 8), vs = G(b + 20);
        sel = G(0xC7000) >> (4 * pi); pll = sel & 1; dp = G(0xC6014 + 4 * pll); fp = G(0xC6040 + 8 * pll);
        u32 ref = (dp >> 13 & 3) == 3 ? 100000 : 120000, p1 = dp >> 16 & 0xFF, k = 0, p2 = dp >> 24 & 1 ? 7 : 14;
        while (k < 8 && !(p1 >> k & 1)) k++;
        n = (fp >> 16 & 0x3F) + 2; m = 5 * ((fp >> 8 & 0x3F) + 2) + (fp & 0x3F) + 2; vco = muldiv(ref, m, n); clk = k < 8 ? vco / ((k + 1) * p2) : 0;
        ln("panel mode"); dec(ha); ps(" x "); dec(va); ps(", total "); dec(ht); ps(" x "); dec(vt); ps(", sync "); dec((hs & 0xFFFF) + 1); pc('-'); dec((hs >> 16) + 1); ps(" / "); dec((vs & 0xFFFF) + 1); pc('-'); dec((vs >> 16) + 1); nl();
        ln("pixel clock"); milli(clk); ps(" MHz, refresh "); milli(ht && vt ? muldiv(clk, 1000000, ht * vt) : 0); ps(" Hz; PLL "); pc((char)('A' + pll)); ps(dp >> 31 ? " on" : " OFF"); ps((dp >> 13 & 3) == 3 ? ", spread spectrum ON (100 MHz reference)" : ", no spread spectrum (120 MHz reference)"); nl();
        chip("Panel as the BIOS left it: LVDS, "); chip((lv >> 2 & 3) == 3 ? "two channels, " : "one channel, "); chip((lv >> 6 & 3) == 3 ? "24 bit, " : "18 bit, "); chipdec(ha); chip(" x "); chipdec(va); chip((dp >> 13 & 3) == 3 ? ", spread spectrum on\r\n" : ", no spread spectrum\r\n");
        p = 0x1000 * pi; if (G(0x70008 + p) >> 30 & 1) { u32 f0 = G(0x70040 + p), f1; gStall(500000); f1 = G(0x70040 + p); ln("frames in 0.5 s"); dec(f1 - f0); nl(); }
    }
    ppsline();
    { static const char *const pt[4] = {"LVDS", "DP A", "DP C", "DP D"}; ln("panel power belongs to"); ps(pt[G(0xC7208) >> 30]); nl(); }
    { u32 raw = G(0xC6204) & 0x3FF, c1 = G(0xC8250), c2 = G(0xC8254), cc = G(0x48250), cd = G(0x48254), per = c2 >> 16, du = c1 >> 30 & 1 ? c2 & 0xFFFF : cd & 0xFFFF, hz = per ? raw * 1000000 / (per * 128) : 0;
      ln("backlight PWM"); ps(c1 >> 31 ? "on" : "OFF"); ps(cc >> 31 ? "" : " (CPU side off)"); ps(c1 >> 29 & 1 ? ", active low" : ", active high"); ps(", period "); hx(per, 4); ps(" x 128 / "); dec(raw); ps(" MHz = "); dec(hz); ps(" Hz, duty "); hx(du, 4); ps(" = "); dec(per ? du * 100 / per : 0); ps(" %"); nl();
      ps("  = the period is the highest brightness step macOS must use with this panel (PWM max "); hx(per, 4); ps(")\r\n");
      chip("Backlight as the BIOS left it: PWM "); chipdec(hz); chip(" Hz, max "); chiphx(per, 4); chip(", "); chipdec(per ? du * 100 / per : 0); chip(" %\r\n"); }
    { u32 rp = G(0x145998); ln("GPU clock, MHz"); ps("max "); dec((rp & 255) * 50); ps(", base "); dec((rp >> 8 & 255) * 50); ps(", min "); dec((rp >> 16 & 255) * 50); nl(); }
    ln("outputs wired"); { static const struct { u32 o; const char *n; } q[] = {{0xE1140, "HDMI B"}, {0xE1150, "HDMI C"}, {0xE1160, "HDMI D"}, {0xE4100, "DP B"}, {0xE4200, "DP C"}, {0xE4300, "DP D"}}; for (u32 i = 0; i < 6; i++) { u32 x = G(q[i].o); if (x >> 2 & 1) { ps(q[i].n); ps(x >> 31 ? " (on) " : " "); } } ps("(by each port's detect bit)"); nl(); }
    nl(); ps("Registers\r\n");
    for (u32 i = 0; i < sizeof(g6Reg) / sizeof(*g6Reg); i++) grow(g6Reg[i].o, g6Reg[i].n, g6Reg[i].t);
    if (gen == 7) { grow(0x62000, 6, "C HTOTAL HBLANK HSYNC VTOTAL VBLANK VSYNC"); grow(0x72008, 1, "PIPECONF_C"); }
    flush("igpu.txt"); sum("Graphics registers: igpu.txt\r\n");
}

/* ---- edid-gmbus-N.bin: each display's EDID, asked by the graphics chip's own I2C master (Linux intel_gmbus.c). Only read commands ---- */
static int gm_wait(u32 want) {                                /* 1 = there, 0 = nobody answered (NAK), -1 = time-out */
    for (int i = 0; i < 2000; i++) { u32 s = G(0xC5108); if (s >> 10 & 1) return 0; if (s & want) return 1; gStall(25); }
    return -1;
}
static int gm_idle(void) { for (int i = 0; i < 1000; i++) { if (!(G(0xC5108) >> 9 & 1)) return 1; gStall(20); } return 0; }
static int gm_read(u32 pin, u32 off, u32 n, u8 *o) {          /* off goes out as the index of the same transfer: no write cycle of ours */
    int r = 1; u32 k = 0;
    rw(gG + 0xC5100, pin);                                    /* 100 kHz */
    rw(gG + 0xC5104, 0x40000000u | 2u << 25 | 1u << 25 | n << 16 | off << 8 | 0x50u << 1 | 1);
    while (k < n && (r = gm_wait(1u << 11)) == 1) { u32 v = G(0xC510C); for (u32 j = 0; j < 4 && k < n; j++, v >>= 8) o[k++] = (u8)v; }
    if (r == 1) { rw(gG + 0xC5104, 0x40000000u | 4u << 25); if (!gm_idle()) r = -1; }
    if (r != 1) { (void)gm_idle(); rw(gG + 0xC5104, 0x80000000u); rw(gG + 0xC5104, 0); }
    rw(gG + 0xC5100, 0);
    return r;
}
static void gmbus6(void) {
    static const struct { u8 pin; const char *n; } t[] = {{3, "the panel (LVDS)"}, {2, "VGA"}, {5, "HDMI / DP B"}, {4, "HDMI / DP C"}, {6, "HDMI / DP D"}};
    static u8 e[256]; int nf = 0;
    ps("Each display's own identity chip (EDID), asked over the graphics chip's I2C lines. Only read commands are sent.\r\n\r\n");
    u32 s = G(0xC5108), g0 = G(0xC5100), g4 = G(0xC5110), g5 = G(0xC5120), own = !(s >> 15 & 1);      /* a read that finds INUSE clear takes it */
    if (s == ~0u || !gm_idle()) { ps("The I2C master is busy: not used.\r\n"); if (s != ~0u && own) rw(gG + 0xC5108, 1u << 15); flush("edid-gmbus.txt"); sum("Display EDID: the graphics I2C master is busy\r\n"); return; }
    rw(gG + 0xC5110, 0); rw(gG + 0xC5120, 0);                 /* no interrupts, 8 bit index */
    for (u32 i = 0; i < 5; i++) {
        char nm[24] = "edid-gmbus-0.bin"; u8 c = 0; u32 n = 128; int r;
        ps(t[i].n); ps(": ");
        if (t[i].pin == 3 && !(G(0xC7200) >> 31)) { ps("panel power is off, not asked\r\n"); continue; }
        memset(e, 0xFF, 256); r = gm_read(t[i].pin, 0, 128, e);
        if (r < 0) { ps("the I2C master did not finish\r\n"); continue; }
        if (!r) { ps("nothing answers\r\n"); continue; }
        if (e[0] || e[1] != 0xFF || e[7]) { ps("answers, but not with an EDID\r\n"); hexrows(e, 16, 0); continue; }
        for (int j = 0; j < 128; j++) c = (u8)(c + e[j]);
        if (e[126] && e[126] != 0xFF && gm_read(t[i].pin, 128, 128, e + 128) == 1) n = 256;
        nm[11] = (char)('0' + t[i].pin); fwrite_all(nm, e, n); nf++;
        dec(n); ps(" bytes in "); ps(nm); ps(c ? ", checksum WRONG" : ", checksum right"); ps(", maker "); { u32 w = (u32)e[8] << 8 | e[9]; for (int j = 10; j >= 0; j -= 5) pc((char)('@' + (w >> j & 31))); } ps(" product "); hx(v16(e + 10), 4); ps(" (serial number left out below)\r\n");
        chip(t[i].pin == 3 ? "Panel: EDID maker word " : "Display: EDID maker word "); chiphx((u32)e[8] << 8 | e[9], 4); chip(" product "); chiphx(v16(e + 10), 4); chip("\r\n");
        memset(e + 12, 0, 4); for (int j = 54; j < 126; j += 18) if (!e[j] && !e[j + 1] && e[j + 3] == 0xFF) memset(e + j + 5, 0x2E, 13);
        hexrows(e, 128, 0);
    }
    rw(gG + 0xC5100, g0); rw(gG + 0xC5110, g4); rw(gG + 0xC5120, g5); if (own) rw(gG + 0xC5108, 1u << 15);
    flush("edid-gmbus.txt"); sum("Display EDID over the graphics chip: "); sumhx((u32)nf, 1); sum(" answered (edid-gmbus.txt)\r\n");
}

/* ---- Atheros 802.11n (AR5008 to AR9287), the EEPROM window of Linux ath9k: a read of word n at 2000h + 4n, then the answer at 407Ch ---- */
static int athrd(void *cx, u32 a, u32 n, u8 *o) {
    u64 r = *(u64 *)cx;
    for (u32 i = 0; i < n; i += 2) {
        u32 v = 0x10000; int k = 0;
        (void)rr(r + 0x2000 + ((a + i) >> 1 << 2));
        for (; k < 500 && ((v = rr(r + 0x407C)) & 0x50000); k++) { if (k > 20 && !(v & 0x10000)) break; gStall(10); }
        if (v == ~0u || (v & 0x10000)) { memset(o + i, 0xFF, n - i); return 0; }
        if (v & 0xC0000) v = 0xFFFF;                          /* a word the card keeps closed, or has not */
        o[i] = (u8)v; o[i + 1] = (u8)(v >> 8);
    }
    return 1;
}
static void athchip(u32 x, u32 dv) {
    u64 r = bar0(x, 0x10000); char nm[40]; static u8 h[0x300];
    bdfname(nm, "wifi-chip-", x, ".bin");
    if (!r) { ps("  Switched off or not mapped, not read.\r\n"); sum("Wi-Fi card: its memory was not read (wifi-chip.txt)\r\n"); return; }
    u32 st = rr(r + 0x7044), fw = rr(r + 0x704C), sr = rr(r + 0x4020), rst = rr(r + 0x7040); int up = 0;
    pcielink(x);
    ps(" "); kv("SREV", sr, 8); kv("RTC status", st, 8); kv("force wake", fw, 8); kv("WA", rr(r + 0x4004), 8); nl();
    if (st == ~0u || fw == ~0u) { ps("  The card does not answer.\r\n"); sum("Wi-Fi card: does not answer\r\n"); return; }
    if ((st & 15) == 1) {                                     /* never started since power-on: its clock block has to leave reset, as at every driver start */
        rw(r + 0x704C, 3); rw(r + 0x4000, 1); rw(r + 0x7040, 0); gStall(5); rw(r + 0x4000, 0); rw(r + 0x7040, 1);
    } else rw(r + 0x704C, fw | 1);
    for (int i = 0; i < 2000 && !up; i++) { up = (rr(r + 0x7044) & 15) == 2; if (!up) gStall(20); }
    if (!up) { ps("  The card did not wake up, not read.\r\n"); sum("Wi-Fi card: did not wake up, not read\r\n"); }
    else if (!athrd(&r, 0, 0x300, h)) { ps("  Its memory did not answer.\r\n"); sum("Wi-Fi card: its memory did not answer\r\n"); }
    else {
        u32 mg = v16(h), at = dv == 0x2D || dv == 0x2E ? 256 : dv == 0x2B || dv == 0x2C ? 128 : 512;       /* where the calibration data starts, bytes: 9287 / 9285 / the rest */
        ps("  Magic word "); hx(mg, 4); ps(mg == 0xA55A ? " (right)" : mg == 0x5AA5 ? " (right, swapped)" : " (not the usual one)");
        kv("data length", v16(h + at), 4); kv("checksum", v16(h + at + 2), 4); kv("version", v16(h + at + 4), 4); kv("regulatory domain", v16(h + at + 8), 4); nl();
        u32 l = v16(h + at), c = 0; static u8 d[0x1000];
        if (mg == 0xA55A && l >= 0x40 && l <= 0xE00 && !(l & 1) && athrd(&r, at, l, d)) { for (u32 i = 0; i < l; i += 2) c ^= v16(d + i); ps(c == 0xFFFF ? "  Calibration data's checksum is right\r\n" : "  Calibration data's checksum is WRONG\r\n"); }
        int q = chipsave(nm, athrd, &r, 0x1000); chipres("  Wi-Fi card's memory", nm, 0x1000, q);
    }
    if ((st & 15) == 1) { rw(r + 0x7040, rst); }
    rw(r + 0x704C, fw);
}

/* ---- Broadcom BCM57765 class: the SD, MemoryStick and xD functions beside the network function ---- */
static int sdhci6(void) {
    int nf = 0;
    for (u32 i = 0; i < gNDev; i++) {
        u32 x = gDev[i], id = cfg(DB(x), 0), dv = id >> 16, c; u64 r;
        if ((id & 0xFFFF) != 0x14E4 || (dv != 0x16BC && dv != 0x16BE && dv != 0x16BF)) continue;
        nf++; ps("Broadcom card reader "); bdf(x); ps(dv == 0x16BC ? " SD / MMC\r\n" : dv == 0x16BE ? " MemoryStick\r\n" : " xD\r\n"); pcielink(x);
        if (dv != 0x16BC) continue;
        r = linkup(x) ? membar(x, 0x10, 0x100) : 0;
        if (!r || (c = rr(r + 0x40)) == ~0u) { ps("  Asleep or not mapped: its registers were not read.\r\n"); continue; }
        kv("CAPS", c, 8); kv("CAPS1", rr(r + 0x44), 8); kv("MAXCURR", rr(r + 0x48), 8); kv("version", rr(r + 0xFC) >> 16, 4); kv("PRESENT", rr(r + 0x24), 8); kv("HOST/POWER", rr(r + 0x28), 8); kv("CLOCK", rr(r + 0x2C), 8); nl();
        ps("  base clock "); dec(c >> 8 & ((rr(r + 0xFC) >> 16 & 0xFF) >= 2 ? 0xFF : 0x3F)); ps(" MHz,"); bn(c, "18 8-bit,19 ADMA2,21 high-speed,22 SDMA,23 suspend,24 3.3V,25 3.0V,26 1.8V,28 64-bit"); ps(rr(r + 0x24) >> 16 & 1 ? "; card in" : "; no card"); nl();
        sum("Card reader: Broadcom SD registers in cardreader.txt\r\n");
    }
    return nf;
}
static void necusb(u32 x) {                                   /* NEC / Renesas uPD720200, 720201, 720202: firmware version in configuration space */
    u32 id = cfg(DB(x), 0);
    if ((id & 0xFFFF) == 0x1033 && id >> 16 == 0x0194) { u32 v = cfg(DB(x), 0x6C); ps("  NEC uPD720200"); kv("firmware", v >> 8 & 0xFFFF, 4); ps(" (register 6C = "); hx(v, 8); ps(")\r\n"); }
    if ((id & 0xFFFF) == 0x1912 && (id >> 16 == 0x0014 || id >> 16 == 0x0015)) { u32 v = cfg(DB(x), 0x6C); ps("  Renesas uPD72020x"); kv("firmware", v >> 8 & 0xFFFF, 4); ps(" (register 6C = "); hx(v, 8); ps(")\r\n"); }
}
