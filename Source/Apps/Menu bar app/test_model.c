/* Host test for mon_model.c: cc -std=c99 -Wall test_model.c mon_model.c -o t && ./t */
#include <stdio.h>
#include <string.h>
#include "mon_model.h"

#define DEG "\xC2\xB0"
#define MID " \xC2\xB7 "
#define DASH "\xE2\x80\x94"
#define MINUS "\xE2\x88\x92"
#define NDASH "\xE2\x80\x93"

static int fails;
static void eq(const char *what, const char *got, const char *want) {
	if (strcmp(got, want)) {
		printf("FAIL %s:\n  got  [%s]\n  want [%s]\n", what, got, want);
		fails++;
	}
}

static void sample(MonReadings *r) {           /* values from the 14 Nov 16:40 / 17:22 ioreg dumps */
	mon_clear(r);
	r->have_smc = 1;
	r->cpu_t[0] = 61; r->cpu_t[1] = 63;
	r->cpu_mhz[0] = 1683; r->cpu_mhz[1] = 1496;
	r->cpu_busy_pm[0] = 49; r->cpu_busy_pm[1] = 45;
	r->gpu_t = 65; r->gpu_core = 450; r->gpu_shader = 900; r->gpu_mem = 399;
	r->ec_t = 58;
	r->fan_rpm = 3900; r->fan_auto = 3; r->fan_held = 3; r->fan_menu = 0;
	r->lvl_rpm[0][0] = 2700; r->lvl_rpm[0][1] = 2899;
	r->lvl_rpm[1][0] = 3299; r->lvl_rpm[1][1] = 3498;
	r->ida_s[0] = 3; r->ida_s[1] = 1; r->tcc_s = 0; r->prochot_s = 0; r->vid = 0x22;
	r->bat_present = 1; r->bat_design = 4000; r->bat_max = 3277; r->bat_cycles = 180; r->bat_temp_c100 = 3033;
	r->bat_mv = 12534; r->bat_ma = 0;
	r->wlan = 1; r->bt = 0;
	snprintf(r->sata, sizeof(r->sata), "%s", "host LPM off");
	r->wake_stage = 7;
}

static void row(const MonReadings *r, int id, const char *label, const char *value) {
	char b[160];
	eq("label", mon_row_label(id), label);
	mon_row_value(r, id, b, sizeof(b));
	eq(label, b, value);
}

static void ieq(const char *what, int got, int want) {
	if (got != want) {
		printf("FAIL %s: got %d, want %d\n", what, got, want);
		fails++;
	}
}

int main(void) {
	MonReadings r;
	char b[160];

	sample(&r);
	mon_title(&r, b, sizeof(b));                          eq("title", b, "63" DEG "  3900 rpm");
	row(&r, R_CPU_TEMP, "Temperature", "61" DEG MID "63" DEG);
	row(&r, R_CPU_CLOCK, "Speed" MID "use", "1.68 GHz" MID "5 %");
	row(&r, R_CPU_TURBO, "Turbo" MID "slowed", "4 s" MID "0 s");
	row(&r, R_CPU_VOLT, "Processor voltage", "1.14 V");
	row(&r, R_GPU_TEMP, "Temperature", "65" DEG);
	row(&r, R_GPU_CLOCK, "Speed", "450" MID "900" MID "399 MHz");
	row(&r, R_FAN, "Fan", "3900 rpm");
	row(&r, R_FAN_EC, "Fan level" MID "sensor", "3" MID "58" DEG);
	row(&r, R_BAT_HEALTH, "Health", "82 %" MID "180 cycles");
	row(&r, R_BAT_POWER, "Temperature" MID "draw", "30" DEG MID "0.0 W");
	row(&r, R_SSD, "Disk power saving", "Off");
	row(&r, R_WAKE, "Last wake", "Woke normally");
	mon_fan_title(&r, b, sizeof(b));                      eq("fan title", b, "Minimum Fan Speed: Automatic");
	mon_fan_label(&r, 0, b, sizeof(b));                   eq("fan label 0", b, "Automatic");
	mon_fan_label(&r, 2, b, sizeof(b));                   eq("fan label 2", b, "Level 2" MID "3300" NDASH "3500 rpm");
	mon_radio_title(0, r.wlan, b, sizeof(b));             eq("wifi", b, "Wi-Fi: On");
	mon_radio_title(1, r.bt, b, sizeof(b));               eq("bt", b, "Bluetooth: Off");
	mon_radio_title(1, MON_NA, b, sizeof(b));             eq("bt na", b, "Bluetooth");

	r.bat_ma = -1000;
	row(&r, R_BAT_POWER, "Temperature" MID "draw", "30" DEG MID MINUS "12.5 W");
	r.bat_ma = 1500;
	row(&r, R_BAT_POWER, "Temperature" MID "draw", "30" DEG MID "+18.8 W");
	r.bat_present = 0;
	row(&r, R_BAT_HEALTH, "Health", "Not installed");
	row(&r, R_BAT_POWER, "Temperature" MID "draw", DASH);

	sample(&r); r.fan_menu = 2;
	row(&r, R_FAN_EC, "Fan level" MID "sensor", "3 (min 2)" MID "58" DEG);
	mon_fan_title(&r, b, sizeof(b));                      eq("fan title 2", b, "Minimum Fan Speed: Level 2");

	sample(&r);
	r.wake_stage = 4;  row(&r, R_WAKE, "Last wake", "Drivers did not wake");
	r.wake_stage = 2;  row(&r, R_WAKE, "Last wake", "Did not resume");
	r.wake_stage = 0;  row(&r, R_WAKE, "Last wake", "No sleep yet");
	r.wake_stage = 5;  row(&r, R_WAKE, "Last wake", "Resumed");
	snprintf(r.sata, sizeof(r.sata), "%s", "host LPM on (PxCMD.ALPE)");
	row(&r, R_SSD, "Disk power saving", "On");

	mon_clear(&r);                                        /* SMC5920G missing */
	mon_title(&r, b, sizeof(b));                          eq("title na", b, NDASH DEG "  " NDASH " rpm");
	row(&r, R_CPU_TEMP, "Temperature", DASH);
	row(&r, R_CPU_CLOCK, "Speed" MID "use", DASH);
	row(&r, R_FAN, "Fan", DASH);
	row(&r, R_SSD, "Disk power saving", DASH);
	row(&r, R_WAKE, "Last wake", DASH);
	mon_fan_label(&r, 3, b, sizeof(b));                   eq("fan label na", b, "Level 3");
	mon_fan_title(&r, b, sizeof(b));                      eq("fan title na", b, "Minimum Fan Speed");

	sample(&r); r.cpu_t[1] = MON_NA;                      /* one core missing */
	mon_title(&r, b, sizeof(b));                          eq("title one core", b, "61" DEG "  3900 rpm");
	row(&r, R_CPU_TEMP, "Temperature", "61" DEG MID DASH);

	/* brightness: AppleBacklightDisplay IODisplayParameters brightness {min 0, max 1024} (ACPIBacklight 2.0.3) */
	ieq("pct max", mon_percent(0, 1024, 1024), 100);
	ieq("pct min", mon_percent(0, 1024, 0), 0);
	ieq("pct half", mon_percent(0, 1024, 512), 50);
	ieq("pct 1", mon_percent(0, 1024, 10), 1);
	ieq("pct round", mon_percent(0, 1024, 5), 0);
	ieq("pct clamp hi", mon_percent(0, 1024, 2000), 100);
	ieq("pct clamp lo", mon_percent(10, 20, 0), 0);
	ieq("pct offset", mon_percent(10, 20, 15), 50);
	ieq("pct empty range", mon_percent(0, 0, 0), MON_NA);
	ieq("pct na", mon_percent(0, 1024, MON_NA), MON_NA);
	/* bri7e: ACPIBacklightPanel RawBrightness (5920G _BCL: 10, 20 ... 100; _BCM writes EC 0x51 = level / 10 - 1) */
	ieq("raw 0 %", mon_percent_to_raw(0, 100), 10);
	ieq("raw 100 %", mon_percent_to_raw(100, 100), 100);
	ieq("raw 50 %", mon_percent_to_raw(50, 100), 60);
	ieq("raw 5 %", mon_percent_to_raw(5, 100), 10);
	ieq("raw 6 %", mon_percent_to_raw(6, 100), 20);
	ieq("raw 95 %", mon_percent_to_raw(95, 100), 100);
	ieq("raw clamp lo", mon_percent_to_raw(-5, 100), 10);
	ieq("raw clamp hi", mon_percent_to_raw(140, 100), 100);
	ieq("raw no max", mon_percent_to_raw(0, 0), 10);
	ieq("raw max na", mon_percent_to_raw(100, MON_NA), 100);
	ieq("raw max below 0", mon_percent_to_raw(0, -7), 10);
	ieq("raw na", mon_percent_to_raw(MON_NA, 100), MON_NA);
	ieq("raw max 1", mon_percent_to_raw(50, 1), MON_NA);
	ieq("raw max 15 lo", mon_percent_to_raw(0, 15), 1);
	ieq("raw max 15 hi", mon_percent_to_raw(100, 15), 15);
	ieq("raw max 15 half", mon_percent_to_raw(50, 15), 8);
	ieq("raw max 1024 lo", mon_percent_to_raw(0, 1024), 102);
	ieq("raw max 1024 hi", mon_percent_to_raw(100, 1024), 1024);
	ieq("raw max 1024 one below top", mon_percent_to_raw(89, 1024), 918);
	ieq("pct raw 10", mon_raw_to_percent(10, 100), 0);
	ieq("pct raw 100", mon_raw_to_percent(100, 100), 100);
	ieq("pct raw 60", mon_raw_to_percent(60, 100), 56);
	ieq("pct raw 0", mon_raw_to_percent(0, 100), 0);
	ieq("pct raw over", mon_raw_to_percent(250, 100), 100);
	ieq("pct raw no max", mon_raw_to_percent(55, 0), 56);
	ieq("pct raw below 0", mon_raw_to_percent(-1, 100), MON_NA);
	ieq("pct raw na", mon_raw_to_percent(MON_NA, 100), MON_NA);
	ieq("pct raw max 1", mon_raw_to_percent(1, 1), MON_NA);
	for (int m = 2; m <= 1100; m += (m < 120 ? 1 : 97))          /* every level the slider writes reads back as itself */
		for (int p = 0; p <= 100; p++) {
			int w = mon_percent_to_raw(p, m), back = mon_percent_to_raw(mon_raw_to_percent(w, m), m);
			if (w < 1 || w > m || back != w) {
				printf("FAIL raw round trip: max %d, %d %% -> %d -> %d\n", m, p, w, back);
				fails++;
			}
		}
	mon_clear(&r);                                        ieq("bright cleared", r.bright, MON_NA);

	ieq("led cleared", r.led_mode, MON_NA);
	eq("led text cleared", r.led, "");
	eq("led auto", mon_led_label(MON_LED_AUTO), "Follows Wi-Fi");
	eq("led on", mon_led_label(MON_LED_ON), "Always On");
	eq("led off", mon_led_label(MON_LED_OFF), "Always Off");
	eq("led na", mon_led_label(MON_NA), "Follows Wi-Fi");

	/* header lines of the pane */
	MonSysInfo si;
	memset(&si, 0, sizeof(si));
	mon_hw_line(&si, b, sizeof(b));                       eq("hw nothing", b, "Core 2 Duo");
	mon_cpu_short("Intel(R) Core(TM)2 Duo CPU     T9300  @ 2.50GHz", si.cpu, sizeof(si.cpu));
	snprintf(si.gpu, sizeof(si.gpu), "GeForce 8600M GS");
	mon_hw_line(&si, b, sizeof(b));                       eq("hw no model", b, "Core 2 Duo T9300" MID "GeForce 8600M GS");
	snprintf(si.model, sizeof(si.model), "MacBookPro4,1");
	mon_hw_line(&si, b, sizeof(b));                       eq("hw", b, "Core 2 Duo T9300" MID "GeForce 8600M GS" MID "MacBookPro4,1");
	si.gpu[0] = 0;
	mon_hw_line(&si, b, sizeof(b));                       eq("hw no gpu", b, "Core 2 Duo T9300" MID "MacBookPro4,1");
	si.gpu[0] = 0; si.cpu[0] = 0; si.model[0] = 0;
	eq("lap 6930g", mon_lap_name("a6930g"), "Acer Aspire 6930 / 6930G / 6930ZG");
	eq("lap unknown", mon_lap_name("zz"), "Acer Aspire 5920G");
	eq("lap 5920g ati", mon_lap_name("a5920g-ati"), "Acer Aspire 5920G");
	/* 26 Nov: HP / Lenovo / other makers */
	eq("lap t480", mon_lap_name("lenovo-thinkpad-t480"), "Lenovo ThinkPad T480");
	eq("lap g580", mon_lap_name("lenovo-ideapad-g580"), "Lenovo G580");
	eq("lap hp250", mon_lap_name("hp-250-g8"), "HP 250 G8");
	eq("lap x360", mon_lap_name("hp-elitebook-x360-1030-g4"), "HP EliteBook x360 1030 G4");
	eq("lap asus", mon_lap_name("asus-zenbook-ux430ua"), "ASUS ZenBook UX430UA");
	eq("lap dell new", mon_lap_name("dell-xps-13-9360"), "Dell XPS 13 9360");
	eq("lap gen", mon_lap_name("lenovo-thinkpad-x1-carbon-gen7"), "Lenovo ThinkPad X1 Carbon Gen 7");
	eq("maker hp", mon_lap_maker("hp-250-g8"), "HP");
	eq("maker acer", mon_lap_maker("a5930g"), "Acer");
	eq("maker msi", mon_lap_maker("msi-gs65"), "MSI");
	eq("maker dell old", mon_lap_maker("i1520"), "Dell");
	if (mon_lap_family("lenovo-thinkpad-t480") != MON_FAM_LENOVO || mon_lap_family("hp-omen-15-dc") != MON_FAM_HP ||
		mon_lap_family("asus-x") != MON_FAM_PC || mon_lap_family("dell-xps-13") != MON_FAM_PC ||
		mon_lap_family("i1520") != MON_FAM_DELL || mon_lap_family("") != MON_FAM_5920G || mon_lap_family("zz") != MON_FAM_5920G ||
		!mon_lap_is_acer("a6930g") || mon_lap_is_acer("acer-swift-3") || mon_lap_is_acer("hp-250-g8")) {
		printf("FAIL lap families\n"); fails++;
	}
	ieq("lap fam 5920", mon_lap_family("a5920"), MON_FAM_ACER_SR);
	ieq("lap fam 5720", mon_lap_family("a5720g"), MON_FAM_ACER_MV);
	ieq("lap fam d630", mon_lap_family("ld630"), MON_FAM_DELL);
	eq("lap detect 5920g", mon_lap_detect(0x10250121, 0x10de, 0), "a5920g");
	eq("lap detect 5920g ati", mon_lap_detect(0x10250121, 0x1002, 0), "a5920g-ati");
	eq("lap detect 1525", mon_lap_detect(0x1028022f, 0, 0), "i1525");
	eq("lap detect 1525 igpu", mon_lap_detect(0x1028022f, 0x8086, 0), "i1525");
	eq("lap detect 1520 x3100", mon_lap_detect(0x102801f1, 0x8086, 0), "i1520");
	eq("lap detect 5920", mon_lap_detect(0x10250121, 0x8086, 0), "a5920");
	eq("lap detect 6920", mon_lap_detect(0x10250146, 0x10de, 0), "a6920g");
	eq("lap detect 6935", mon_lap_detect(0x10250146, 0x10de, 1), "a6935g");
	eq("lap detect 6930 ati", mon_lap_detect(0x1025015e, 0x1002, 1), "a6930g-ati");
	eq("lap detect 5730 0175", mon_lap_detect(0x10250175, 0x10de, 1), "a5730g");
	eq("lap detect wrong platform", mon_lap_detect(0x1025015e, 0x10de, 0), "");
	eq("lap detect other", mon_lap_detect(0x12345678, 0x10de, 0), "");
	eq("cpu p8400", (mon_cpu_short("Intel(R) Core(TM)2 Duo CPU     P8400  @ 2.26GHz", b, sizeof(b)), b), "Core 2 Duo P8400");
	mon_os_line(&si, b, sizeof(b));                       eq("os empty", b, "Mac OS X" MID "SMC5920G not loaded");
	mon_efi_line(&si, b, sizeof(b));                      eq("efi empty", b, "OpenCore " DASH);
	snprintf(si.os_ver, sizeof(si.os_ver), "10.6.8"); snprintf(si.os_build, sizeof(si.os_build), "10K549");
	snprintf(si.oc, sizeof(si.oc), "1.0.8 DEBUG"); snprintf(si.cfg, sizeof(si.cfg), "by-os/10.6-10.7-installed");
	snprintf(si.smc, sizeof(si.smc), "1.5.5"); si.smc_loaded = 1;
	mon_os_line(&si, b, sizeof(b));                       eq("os 10.6.8", b, "Mac OS X 10.6.8 (10K549)" MID "SMC5920G 1.5.5");
	mon_efi_line(&si, b, sizeof(b));                      eq("efi debug", b, "OpenCore 1.0.8 Debug" MID "config: by-os/10.6-10.7-installed");
	snprintf(si.os_ver, sizeof(si.os_ver), "10.11.6"); snprintf(si.os_build, sizeof(si.os_build), "15G31");
	snprintf(si.oc, sizeof(si.oc), "REL-108-2025-12-03"); si.cfg[0] = 0; si.smc[0] = 0;
	mon_os_line(&si, b, sizeof(b));                       eq("os 10.11", b, "OS X 10.11.6 (15G31)" MID "SMC5920G (before 1.5.4)");
	{   /* 26 Nov */
		MonSysInfo m = si;
		snprintf(m.os_ver, sizeof(m.os_ver), "13.6.9"); snprintf(m.os_build, sizeof(m.os_build), "22G830");
		m.smc[0] = 0; m.smc_loaded = 0;
		snprintf(m.lsmc, sizeof(m.lsmc), "1.0.0"); snprintf(m.lap, sizeof(m.lap), "lenovo-thinkpad-t480");
		mon_os_line(&m, b, sizeof(b));                    eq("os 13 lsmc", b, "macOS 13.6.9 (22G830)" MID "LaptopSMC 1.0.0");
		m.lsmc[0] = 0; m.tier = MON_TIER_LEGACY;
		mon_os_line(&m, b, sizeof(b));                    eq("os 13 pc", b, "macOS 13.6.9 (22G830)" MID "SMC sensors");
		m.tier = MON_TIER_VINTAGE;
		mon_os_line(&m, b, sizeof(b));                    eq("os mac", b, "macOS 13.6.9 (22G830)" MID "Apple SMC");
		snprintf(m.os_ver, sizeof(m.os_ver), "10.12.6"); m.os_build[0] = 0;
		mon_os_line(&m, b, sizeof(b));                    eq("os 10.12", b, "macOS 10.12.6" MID "Apple SMC");
	}
	mon_efi_line(&si, b, sizeof(b));                      eq("efi release", b, "OpenCore 1.0.8 Release");
	snprintf(si.oc, sizeof(si.oc), "1.0.8 RELEASE"); snprintf(si.cfg, sizeof(si.cfg), "LEOPARD main");
	mon_efi_line(&si, b, sizeof(b));                      eq("efi leo", b, "OpenCore 1.0.8 Release" MID "config: LEOPARD main");
	/* WiFi light GPIO menu */
	ieq("gpio code auto", mon_led_gpio_code(0), 0xFF);
	ieq("gpio code 1", mon_led_gpio_code(2), 1);
	ieq("gpio code 3 inv", mon_led_gpio_code(8), 0x83);
	ieq("gpio code oob", mon_led_gpio_code(9), 0xFF);
	for (int i = 0; i < MON_LED_GPIO_ITEMS; i++)
		ieq("gpio roundtrip", mon_led_gpio_index(mon_led_gpio_code(i)), i);
	ieq("gpio index na", mon_led_gpio_index(MON_NA), 0);
	ieq("gpio index junk", mon_led_gpio_index(0x10), 0);
	mon_led_gpio_label(0, 1, b, sizeof(b));               eq("gpio auto 1", b, "Automatic (GPIO 1)");
	mon_led_gpio_label(0, 0x80, b, sizeof(b));            eq("gpio auto 0 inv", b, "Automatic (GPIO 0, inverted)");
	mon_led_gpio_label(0, MON_NA, b, sizeof(b));          eq("gpio auto na", b, "Automatic");
	mon_led_gpio_label(3, 0, b, sizeof(b));               eq("gpio 2", b, "GPIO 2");
	mon_led_gpio_label(5, 0, b, sizeof(b));               eq("gpio 0 inv", b, "GPIO 0, inverted");
	mon_clear(&r);                                        ieq("led user cleared", r.led_user, MON_NA);

	/* 26 Nov: one CPU sensor without SMC5920G (Apple's SMC interface) */
	mon_clear(&r); r.cpu_t[0] = 54;
	mon_row_value(&r, R_CPU_TEMP, b, sizeof(b));          eq("cpu t pc", b, "54" DEG);
	r.have_smc = 1;
	mon_row_value(&r, R_CPU_TEMP, b, sizeof(b));          eq("cpu t smc one", b, "54" DEG MID DASH);
	/* 26 Nov: LaptopSMC */
	eq("perf 0", mon_perf_label(MON_PERF_BALANCED), "Balanced");
	eq("perf 1", mon_perf_label(MON_PERF_PERFORMANCE), "Performance");
	eq("perf 2", mon_perf_label(MON_PERF_QUIET), "Quiet");
	ieq("tp mic", mon_lsmc_event_action("ThinkPad", 0x101B), MON_LEV_MICMUTE);
	ieq("tp tv", mon_lsmc_event_action("ThinkPad", 0x1018), MON_LEV_LAUNCH);
	ieq("tp vol", mon_lsmc_event_action("ThinkPad", 0x1015), MON_LEV_NONE);
	ieq("idea mic", mon_lsmc_event_action("IdeaPad", 0x10008), MON_LEV_MICMUTE);
	ieq("idea novo", mon_lsmc_event_action("IdeaPad", 0x10003), MON_LEV_LAUNCH);
	ieq("hp mic", mon_lsmc_event_action("HP", 0x40270), MON_LEV_MICMUTE);
	ieq("hp info", mon_lsmc_event_action("HP", 0x4213B), MON_LEV_LAUNCH);
	ieq("hp omen", mon_lsmc_event_action("HP", 0x1D0001), MON_LEV_LAUNCH);
	ieq("hp lid", mon_lsmc_event_action("HP", 0x80001), MON_LEV_NONE);
	ieq("no kind", mon_lsmc_event_action(0, 0x101B), MON_LEV_NONE);
	ieq("tp code on idea", mon_lsmc_event_action("IdeaPad", 0x101B), MON_LEV_NONE);
	mon_lsmc_event_name("ThinkPad", 0x101B, b, sizeof(b));   eq("ev tp mic", b, "Mic mute key (0x101B)");
	mon_lsmc_event_name("ThinkPad", 0x1018, b, sizeof(b));   eq("ev tp tv", b, "ThinkVantage key (0x1018)");
	mon_lsmc_event_name("ThinkPad", 0x1013, b, sizeof(b));   eq("ev tp 13", b, "Hot key (0x1013)");
	mon_lsmc_event_name("ThinkPad", 0x5002, b, sizeof(b));   eq("ev tp lid", b, "Lid opened (0x5002)");
	mon_lsmc_event_name("ThinkPad", 0x6040, b, sizeof(b));   eq("ev tp ac", b, "Power adapter (0x6040)");
	mon_lsmc_event_name("ThinkPad", 0x7000, b, sizeof(b));   eq("ev tp other", b, "Event (0x7000)");
	mon_lsmc_event_name("IdeaPad", 0x10008, b, sizeof(b));   eq("ev idea mic", b, "Mic mute key (0x10008)");
	mon_lsmc_event_name("IdeaPad", 0x1000A, b, sizeof(b));   eq("ev idea 10", b, "VPC event 10 (0x1000A)");
	mon_lsmc_event_name("HP", 0x4213B, b, sizeof(b));        eq("ev hp info", b, "HP information key (0x4213B)");
	mon_lsmc_event_name("HP", 0x50001, b, sizeof(b));        eq("ev hp wifi", b, "Wireless switch (0x50001)");
	mon_lsmc_event_name("HP", 0, b, sizeof(b));              eq("ev none", b, "None yet");
	mon_lsmc_charge_label(0, 100, b, sizeof(b));             eq("chg full", b, "Charges to full");
	mon_lsmc_charge_label(MON_NA, 100, b, sizeof(b));        eq("chg full na", b, "Charges to full");
	mon_lsmc_charge_label(0, 80, b, sizeof(b));              eq("chg stop", b, "Stops at 80 %");
	mon_lsmc_charge_label(75, 80, b, sizeof(b));             eq("chg both", b, "Starts below 75 %" MID "stops at 80 %");
	mon_lsmc_charge_label(0, MON_NA, b, sizeof(b));          eq("chg na", b, DASH);

	if (!fails)
		printf("all tests passed\n");
	return fails != 0;
}
