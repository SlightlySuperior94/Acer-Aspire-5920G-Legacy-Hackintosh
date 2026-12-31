/* Acer 5920G Monitor - readings and the text of the menu (pure C, no Apple headers: host-testable). */
#ifndef MON_MODEL_H
#define MON_MODEL_H
#include <stddef.h>
#include <stdint.h>

#define MON_NA INT32_MIN                       /* value not available (older kext, no battery, ...) */

typedef struct MonReadings {
	int have_smc;                          /* SMC5920G found */
	int cpu_t[2];                          /* core temperatures, C */
	int cpu_mhz[2], cpu_busy_pm[2];        /* effective MHz, busy per mille */
	int gpu_t, gpu_core, gpu_shader, gpu_mem;
	int mch_t, ec_t;                       /* chipset (MCH) and EC sensor (CPU proximity), C */
	int fan_rpm, fan_auto, fan_held, fan_menu;
	int cool;                              /* 2.9.3: SMC5920G 1.5.19 "cool-mode": 0 off, 70-100 C; MON_NA = older kext */
	int lvl_rpm[4][2];                     /* fan level 1-4 window {low, high} rpm */
	int ida_s[2], tcc_s, prochot_s, vid;
	int bat_present, bat_design, bat_max, bat_cycles, bat_temp_c100, bat_mv, bat_ma;
	int wlan, bt;                          /* 1 on, 0 off, MON_NA unknown */
	int wake_stage;                        /* SMC5920G trace stage of the last / current wake (0-7) */
	int bright;                            /* built-in panel brightness, percent (AppleBacklightDisplay / ACPIBacklight) */
	int led_mode;                          /* SMC5920G 1.5.4 wlan-led-mode: MON_LED_* */
	int led_user;                          /* SMC5920G 1.5.5 wlan-led-user: 0xFF automatic, GPIO 0-3 | 0x80 inverted */
	int led_gpio;                          /* SMC5920G 1.5.5 wlan-led-gpio: the GPIO in use (same encoding) */
	int kbd_leds;                          /* VoodooPS2Keyboard (5920G build) LEDMask: MON_KBD_* lights allowed */
	/* 1.8 */
	int cpu_ratio[2];                      /* multiplier x10 (cpuN-ratio-x10) */
	int cpu_mhz_max[2];                    /* highest effective MHz seen */
	char guard[112];                       /* 2.9.1: SMC5920G 1.5.18 "thermal-guard" text ("" = older kext / none) */
	int cpu_nominal_khz, tjmax, plimit;    /* nominal clock, Tj max, P-state limit sent to the platform plugin */
	int cpu_tsc_khz, max_ratio_x10;        /* 2.9.4: measured TSC clock and top non-turbo multiplier x10: bus = TSC / max */
	int ec_gpu_t;                          /* the EC's own GPU sensor */
	int bat_cur, bat_charging, bat_ac, bat_full, bat_time;   /* mAh now, flags, minutes remaining (to empty / full) */
	int wakes;                             /* wakes since boot (wake-count) */
	int lid;                               /* 1 open, 0 closed (SMC5920G 1.5.12+ lid-open: the lid switch pin) */
	int ec_blvl;                           /* EC backlight level 0 - 9 (SMC5920G 1.5.15+ ec-backlight) */
	int ec_ok;                             /* ec[] holds the EC RAM dump (SMC5920G ec-ram, every EcDumpSec) */
	/* 2.9.8: SMC5920G 1.5.23 - the platform plugin's real P-state limit (plimit is what the kext sent) */
	int plimit_now, plimit_mhz, plimit_target, throttle_s, throttle_ev;
	/* 26 Nov: SMC5920G 1.5.26 - P-state limit and clock modulation together (speed-cap-mhz, 0 = full speed), the full
	   speed, the guard's modulation stage (0 off, 1 = 50 %, 2 = 25 %), its sensor (the hotter of the cores and the EC's),
	   and the temperatures (cores / sensor) at or below which it lets the processor go again */
	int speed_cap, speed_full, guard_stage, guard_t, up_core, up_sensor;
	char sata[64];                         /* SMC5920G sata-boot tail ("host LPM off"); first non-int field (mon_clear) */
	char led[48];                          /* SMC5920G wlan-led ("on (radio on)", "off: no LED in the card's SPROM ...") */
	char bt_wake[160];                     /* SMC5920G bt-wake: what the Bluetooth wake watchdog did */
	char gates[96];                        /* SMC5920G radio-gates */
	char bat_maker[24], bat_name[24];
	char throttle[160];                    /* 2.9.8: SMC5920G 1.5.23 "throttle" ("full speed: ...", "slowed to ...") */
	unsigned char ec[256];
} MonReadings;

/* WiFi indicator light (SMC5920G 1.5.4 wlan-led-mode) */
enum { MON_LED_AUTO = 0, MON_LED_ON = 1, MON_LED_OFF = 2 };
/* keyboard lock lights (PS/2 ED bits; VoodooPS2Keyboard "LEDMask", 5920G build of 1.9.2, 10.5 - 10.11) */
enum { MON_KBD_SCROLL = 1, MON_KBD_NUM = 2, MON_KBD_CAPS = 4, MON_KBD_ALL = 7 };

/* what is running: header line of the preference pane */
typedef struct MonSysInfo {
	char os_ver[16], os_build[16];         /* SystemVersion.plist: "10.6.8", "10K549" */
	char model[32];                        /* hw.model: "MacBookPro4,1" */
	char oc[40];                           /* NVRAM acer5920g-opencore ("1.0.8 DEBUG"), or opencore-version ("REL-108-...") */
	char cfg[64];                          /* NVRAM acer5920g-config ("main", "config-sata-lpm", "by-os/10.7-installed") */
	char smc[16];                          /* SMC5920G smc5920g-version ("1.5.4") */
	char smc_name[24];                     /* its class: "SMC5920G", "SMC8730G" ("" = not read: mon_smc_name) */
	int smc_radio;                         /* it publishes wlan-radio / bt-radio */
	int smc_led;                           /* voodoo1: it found a Wi-Fi card whose light it can switch (wlan-led-card) */
	int smc_loaded;                        /* SMC5920G found (older builds have no version property) */
	char lap[48];                          /* 15 Nov: laptop profile id (NVRAM acer5920g-model, else from the PCI ids);
	                                          26 Nov: 48, the HP / Lenovo ids are up to 47 ("hp-elitebook-x360-1030-g4") */
	char cpu[48];                          /* "Core 2 Duo T9300" (machdep.cpu.brand_string, shortened) */
	char gpu[48];                          /* "GeForce 8600M GS" (the display controller's model property / ids) */
	/* 1.8 */
	char kernel[40];                       /* "Darwin 10.8.0 x86_64" */
	char bootargs[256];          /* 2.9.4: 96 was one short of the 5920G Debug boot-args: "None" */
	char cpusig[48];                       /* "family 6 model 23 stepping 6, microcode 0x60c" */
	int vram_mb, ncpu, l2_kb, fsb_mhz, microcode;
	long long mem_bytes;
	/* 2.9: which of the three identities this machine gets (MON_TIER_*), and the firmware's own description */
	int tier;
	char fw_vendor[32], fw_ver[48], fw_date[16];   /* IODeviceTree:/rom vendor, version, release-date */
	/* 2.9.6 (on request): the machine's own SMBIOS names, which OpenCore passes on
	   as NVRAM oem-vendor / oem-product / oem-board-* (Misc > Security > ExposeSensitiveData bit 8, set in every config) */
	char oem_vendor[48], oem_product[64], oem_board[64];
	/* 26 Nov: LaptopSMC.kext (our HP / Lenovo driver): its version and kind ("ThinkPad", "IdeaPad", "HP"), "" without it */
	char lsmc[16], lsmc_kind[12];
	/* 26 Nov (on request in Debug view): AppleSMBIOS's IODeviceTree:/memory dimm-types / dimm-speeds */
	char mem_type[16], mem_speed[16];
	/* 3.3.5 (HP x360 pane: "8 cores", "0 MB L2", "400 MT/s"): physical cores, L3 (0 = none: a front-side-bus CPU) */
	int ncore, l3_kb;
	int fsb_raw;                           /* E02: hw.busfrequency in MHz as reported (Debug: "(reported)") */
	char mac_name[64];                     /* shots7f P02: a real Mac's name ("MacBook Air (M1, 2020)"), "" elsewhere */
} MonSysInfo;
/* 2.9 (owner: AspireSMC / LegacySMC / MacintoshSMC). ASPIRE: the laptop's own kext (SMC5920G) answers - every control.
   LEGACY: a PC without it (VirtualSMC / FakeSMC or an OpenCore start, no vendor EC / WMI calls) - sensors the system
   offers, no laptop controls. VINTAGE: a real Mac (Apple's own SMC, no SMC emulator, not started by OpenCore). */
/* 26 Nov: LAPTOP: an HP or Lenovo with LaptopSMC.kext - the firmware's own vendor controls (performance mode, battery
   care, keyboard light, hot keys), the sensors the system offers. */
enum { MON_TIER_ASPIRE = 0, MON_TIER_LEGACY = 1, MON_TIER_VINTAGE = 2, MON_TIER_LAPTOP = 3 };
const char *mon_tier_name(int tier);              /* "AspireSMC" / "LegacySMC" / "MacintoshSMC" / ThinkSMC... (ui7l) */

/* 26 Nov: what LaptopSMC.kext publishes (class LaptopSMC; tools/laptopsmc/README.md). Every value MON_NA when the
   firmware does not have that control; the ..._ok flags say which controls exist. Battery index 0 = battery 1. */
typedef struct MonLaptop {
	int loaded;
	char kind[12], ver[16];                /* "ThinkPad" / "IdeaPad" / "HP", "1.0.0" */
	int events, last_event;                /* event-count, event-last */
	int perf, perf_ok;                     /* MON_PERF_* */
	int start[2], stop[2], thr_ok[2];      /* ThinkPad charge thresholds: start 0 = firmware default, stop 100 = full */
	int inhibit[2], discharge[2], inhibit_ok, discharge_ok;
	int kbd, kbd_max, kbd_ok;              /* keyboard light 0 .. kbd_max (ThinkPad 2, IdeaPad 1) */
	int mute_ok, mic_ok;                   /* mute / mic-mute lights (write only) */
	int fan_ok, fan_rpm;
	int cons, cons_ok, rapid, rapid_ok, fnlock, fnlock_ok, usb, usb_ok;   /* IdeaPad */
	int hotkeys;                           /* ThinkPad hot-key mask on */
	/* hpx7g: LaptopSMC 1.2.0. The ..._ok / _n flags say what the kext publishes (0 without it and in a preview);
	   each value MON_NA where its key is missing */
	int cpu_ok, cpu_policy;                /* cpu-nobattery-policy: 0 automatic, 1 always, 2 the firmware's */
	int cpu_ratio, cpu_bdph, cpu_phseen, cpu_limit, cpu_pl2, cpu_nobat, cpu_reasserts;   /* cpu-* readings */
	int fan_tgt_ok, fan_tgt, fan_set, fan_ctl_ok;   /* HP: fan-target-rpm, fan-rpm-set (0 automatic), fan-control-ok */
	int temp_n, temp[7];                   /* HP: temp-cpu gpu ext local battery charger chipset, C; temp_n present */
	int tab_ok, tab_off;                   /* HP: tablet-input-on exists; tablet-input-off */
	/* ui7m-b: ThinkSMC / EnvySMC 1.0.1 (build/thinksmc/UI-CONTRACT-thinksmc1.md); 0 or MON_NA without the key */
	int curve_ok, curve_on, curve_temp, curve_n, stop_ok, safe, lap_mode, skin, fan_n, fan_rpm2, max_ok, fan_max;
	int posture_ok, posture, tab_mode;
	unsigned char curve[16];               /* fan-curve: temperature, level pairs (level 0x40 = full speed) */
	/* hpcare1: EnvySMC 1.0.2; care_err != 0 = the BIOS refused, care_pend = applies after a restart */
	int care_ok, care_ro, care_err, care_n, sen_n;
	char care_name[40], care[56], care_pend[56], care_val[8][56];
	struct { char name[28], kind; int v; } sen[16];   /* kind t C, f RPM, v mV, a mA */
} MonLaptop;
enum { MON_PERF_BALANCED = 0, MON_PERF_PERFORMANCE = 1, MON_PERF_QUIET = 2 };
const char *mon_perf_label(int mode);             /* "Balanced", "Performance", "Quiet" */
/* what an event code does (the kext's IOGeneralInterest argument): the mic-mute key, a launch key (ThinkVantage /
   HP information key / IdeaPad Novo), else nothing the app handles */
enum { MON_LEV_NONE = 0, MON_LEV_MICMUTE = 1, MON_LEV_LAUNCH = 2 };
int mon_lsmc_event_action(const char *kind, unsigned code);
void mon_lsmc_event_name(const char *kind, unsigned code, char *out, size_t n);   /* "Mic mute key (0x101B)" */
void mon_lsmc_charge_label(int start, int stop, char *out, size_t n);             /* "Charges 75 - 80 %", "Charges to full" */

/* 15 Nov: the laptops install-efi.command has configs for (LAPTOPS/models.txt ids) */
/* 26 Nov: HP and Lenovo (tools/hplenovo, ids "hp-..." / "lenovo-..."), and MON_FAM_PC for every other maker's id
   ("asus-...", "msi-..."): the maker is the id's first word. MON_FAM_DELL stays the 2007 - 2009 Dells of the Acer
   tree; a newer Dell id ("dell-xps-...") is MON_FAM_PC. */
enum { MON_FAM_5920G = 0, MON_FAM_ACER_SR = 1, MON_FAM_ACER_MV = 2, MON_FAM_DELL = 3, MON_FAM_HP = 4, MON_FAM_LENOVO = 5,
	MON_FAM_PC = 6 };
const char *mon_lap_name(const char *id);                               /* "Acer Aspire 5930G"; the 5920G for "" / unknown;
                                                                           26 Nov: an unknown maker id gets a name made
                                                                           from it ("asus-zenbook-ux430" -> "ASUS ZenBook UX430") */
int mon_lap_family(const char *id);                                     /* MON_FAM_*: which header icon */
const char *mon_lap_maker(const char *id);                              /* 26 Nov: "Acer", "Dell", "HP", "Lenovo", "ASUS" ... */
int mon_lap_is_acer(const char *id);                                    /* 26 Nov: the Acer launch keys (5920 / 5930 boards) */
const char *mon_lap_detect(uint32_t hbSubsys, uint32_t gpuVendor, int montevina);   /* host bridge subsystem (vendor << 16 | id) -> id */
/* 2 Dec: what this machine has (mon_caps): the app and the pane show a control or reading only with its bit */
enum {
	MON_CAP_FAN = 1 << 0,       /* SMC5920G fan floor, cool mode, heat guard (5920 / 5920G EC) */
	MON_CAP_EC = 1 << 1,        /* EC snapshot rows: lid, backlight level, EC sensors and status bytes */
	MON_CAP_HWLIGHTS = 1 << 2,  /* power / charge / disk / Bluetooth light states (5920G EC) */
	MON_CAP_RADIO = 1 << 3,     /* WiFi / Bluetooth power and restart, Bluetooth wake cycle (SMC5920G) */
	MON_CAP_WLED = 1 << 4,      /* WiFi light mode (SMC5920G) */
	MON_CAP_KLEDS = 1 << 5,     /* Caps Lock / Num Lock lights (the Acer tree's PS/2 keyboard kext) */
	MON_CAP_SUB = 1 << 6,       /* the 5920 / 5920G subwoofer (pin 0x16) */
	MON_CAP_BIOSMAP = 1 << 7,   /* the photographed BIOS setup (5920G) */
	MON_CAP_LAUNCH = 1 << 8,    /* the Acer launch keys */
	MON_CAP_PODS = 1 << 9,      /* the AirPods tab (Acer laptops and real Macs; Darwin 18 and older is the caller's) */
	MON_CAP_DELLSMM = 1 << 10,  /* temperatures and fan from SMCDellSensors (Dell SMM), the BIOS runs the fan */
	MON_CAP_VENDOR = 1 << 11,   /* LaptopSMC's vendor tab (HP / Lenovo) */
	MON_CAP_BATTERY = 1 << 12,  /* a battery can be fitted (live bat_present says whether it is) */
	MON_CAP_HACK = 1 << 13,     /* 3 Dec (B3): not a real Mac - Install EFI, USB Installer, the boot chain rows, the PC's
	                               Pause / Break key */
};
unsigned mon_caps(const MonSysInfo *s);
void mon_cpu_short(const char *brand, char *out, size_t n);             /* "Intel(R) Core(TM)2 Duo CPU T9300 @ 2.50GHz" -> "Core 2 Duo T9300" */

/* rows of the menu, in display order within their sections (the app owns the section headers) */
enum { R_CPU_TEMP, R_CPU_CLOCK, R_CPU_TURBO, R_CPU_VOLT, R_GPU_TEMP, R_GPU_CLOCK, R_FAN, R_FAN_EC, R_BAT_HEALTH,
	R_BAT_POWER, R_SSD, R_WAKE, MON_ROWS };

void mon_clear(MonReadings *r);                                         /* every value MON_NA, strings empty */
void mon_title(const MonReadings *r, char *out, size_t n);              /* menu bar: "63°  3900 rpm" */
const char *mon_row_label(int row);                                     /* left column */
int mon_cap_mhz(const MonReadings *r);   /* 2.9.8: the processor's speed cap now (MHz), 0 none, MON_NA unknown */
/* 26 Nov: the cap with the clock modulation counted in (SMC5920G 1.5.26 speed-cap-mhz; older kexts: mon_cap_mhz, with
   only the Turbo step off counted as full speed). *full = the full speed in MHz or MON_NA. */
int mon_speed_cap(const MonReadings *r, int *full);
void mon_row_value(const MonReadings *r, int row, char *out, size_t n); /* right column, "—" when unknown */
void mon_fan_title(const MonReadings *r, char *out, size_t n);          /* "Minimum Fan Speed: Level 2" */
void mon_fan_label(const MonReadings *r, int level, char *out, size_t n);   /* 0 "Automatic", "Level 2 · 3300–3500 rpm" */
void mon_radio_title(int dev, int state, char *out, size_t n);          /* "Wi-Fi: On" */
int mon_percent(int lo, int hi, int v);                                 /* v in [lo, hi] as 0-100, rounded; MON_NA if unusable */
/* bri7e: the brightness driver's own level (ACPIBacklightPanel RawBrightness, a _BCL level) <-> the slider's 0-100.
   max = the top level (AppleMaxBrightness), 0 or MON_NA = not known: 100. The lowest level is a tenth of the top one
   (10 of 100: the 5920G's lowest _BCL level, still lit), the steps are tenths too, so 0 is never written. */
int mon_raw_to_percent(int raw, int max);                               /* MON_NA if unusable */
int mon_percent_to_raw(int percent, int max);                           /* MON_NA if unusable */
const char *mon_led_label(int mode);                                    /* "Follows Wi-Fi", "Always On", "Always Off" */
void mon_hw_line(const MonSysInfo *s, char *out, size_t n);            /* "Core 2 Duo T9300 · GeForce 8600M GS · MacBookPro4,1" */
const char *mon_smc_name(const MonSysInfo *s);         /* "SMC5920G" / "SMC8730G" */
void mon_os_line(const MonSysInfo *s, char *out, size_t n);            /* "Mac OS X 10.6.8 (10K549) · SMC5920G 1.5.5" */
void mon_efi_line(const MonSysInfo *s, char *out, size_t n);           /* "OpenCore 1.0.8 Debug · config: main" */
#define MON_LED_GPIO_ITEMS 9                                            /* Automatic, GPIO 0-3, GPIO 0-3 inverted */
int mon_led_gpio_code(int index);                                       /* menu index -> wlan-led-user value */
int mon_led_gpio_index(int code);                                       /* wlan-led-user value -> menu index (0 auto) */
void mon_led_gpio_label(int index, int inUse, char *out, size_t n);     /* "Automatic (GPIO 1)", "GPIO 2", "GPIO 0, inverted" */

#endif
