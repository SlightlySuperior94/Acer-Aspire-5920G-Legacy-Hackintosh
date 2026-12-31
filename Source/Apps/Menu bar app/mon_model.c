/* Acer 5920G Monitor - menu text from MonReadings. Integer arithmetic only. */
#include "mon_model.h"

/* declared here, not from <stdio.h> / <string.h>: the Mac build has no SDK headers (libSystem provides both) */
extern int snprintf(char *str, size_t size, const char *format, ...);
extern char *strstr(const char *haystack, const char *needle);
extern size_t strlen(const char *s);
extern int strcmp(const char *a, const char *b);

#define DEG "\xC2\xB0"                     /* ° */
#define MID " \xC2\xB7 "                   /* · */
#define DASH "\xE2\x80\x94"                /* — unknown value */
#define NDASH "\xE2\x80\x93"               /* – */
#define MINUS "\xE2\x88\x92"               /* − */

void mon_clear(MonReadings *r) {
	int *p = (int *)r;
	size_t n = offsetof(MonReadings, sata) / sizeof(int);
	for (size_t i = 0; i < n; i++)
		p[i] = MON_NA;
	r->have_smc = 0;
	r->bat_present = 0;
	r->ec_ok = 0;
	r->sata[0] = 0;
	r->led[0] = 0;
	r->bt_wake[0] = r->gates[0] = r->bat_maker[0] = r->bat_name[0] = 0;
	r->throttle[0] = 0;
}


static int na(int v) { return v == MON_NA; }

/* 2.9.8: the processor's speed cap now, 0 = none, MON_NA = not known. SMC5920G 1.5.23 reads the platform plugin's own
   limit back (plimit-now); older builds only say what they sent (plimit-cpu), which on 10.9 was not what applied. */
int mon_cap_mhz(const MonReadings *r) {
	int lim = !na(r->plimit_now) && r->plimit_now != 0xFF ? r->plimit_now : r->plimit;
	if (na(lim))
		return MON_NA;
	if (lim == 0)
		return 0;
	return !na(r->plimit_mhz) && r->plimit_mhz > 0 ? r->plimit_mhz : MON_NA;
}

int mon_speed_cap(const MonReadings *r, int *full) {
	int f = !na(r->speed_full) && r->speed_full > 0 ? r->speed_full :
		!na(r->cpu_nominal_khz) && r->cpu_nominal_khz > 0 ? r->cpu_nominal_khz / 1000 : MON_NA;
	if (full)
		*full = f;
	if (!na(r->speed_cap))
		return r->speed_cap;
	int c = mon_cap_mhz(r);
	if (!na(c) && c > 0 && !na(f) && c + 20 >= f)
		return 0;                                  /* only the Turbo step is off: full speed */
	return c;
}

static int imax(int a, int b) {
	if (na(a)) return b;
	if (na(b)) return a;
	return a > b ? a : b;
}

/* "61°" or "—" */
static const char *deg(int v, char *b, size_t n) {
	if (na(v)) snprintf(b, n, DASH);
	else snprintf(b, n, "%d" DEG, v);
	return b;
}

static const char *num(int v, const char *unit, char *b, size_t n) {
	if (na(v)) snprintf(b, n, DASH);
	else snprintf(b, n, "%d%s", v, unit);
	return b;
}

static int round100(int v) { return (v + 50) / 100 * 100; }

void mon_title(const MonReadings *r, char *out, size_t n) {
	int t = imax(r->cpu_t[0], r->cpu_t[1]);
	char a[16], b[16];
	if (na(t)) snprintf(a, sizeof(a), NDASH); else snprintf(a, sizeof(a), "%d", t);
	if (na(r->fan_rpm)) snprintf(b, sizeof(b), NDASH); else snprintf(b, sizeof(b), "%d", r->fan_rpm);
	snprintf(out, n, "%s" DEG "  %s rpm", a, b);
}

const char *mon_row_label(int row) {
	switch (row) {
		case R_CPU_TEMP:   return "Temperature";
		case R_CPU_CLOCK:  return "Speed" MID "use";   /* shots7f M01: the pane's plain words (the menu has no Debug view) */
		case R_CPU_TURBO:  return "Turbo" MID "slowed";
		case R_CPU_VOLT:   return "Processor voltage";
		case R_GPU_TEMP:   return "Temperature";
		case R_GPU_CLOCK:  return "Speed";
		case R_FAN:        return "Fan";
		case R_FAN_EC:     return "Fan level" MID "sensor";
		case R_BAT_HEALTH: return "Health";
		case R_BAT_POWER:  return "Temperature" MID "power";   /* r1: plain word for the watts */
		case R_SSD:        return "Disk power saving";
		case R_WAKE:       return "Last wake";
		default:           return "";
	}
}

static void watts(const MonReadings *r, char *b, size_t n) {
	if (na(r->bat_mv) || na(r->bat_ma)) {
		snprintf(b, n, DASH);
		return;
	}
	long long p = (long long)r->bat_mv * r->bat_ma;               /* microwatts */
	long long a = p < 0 ? -p : p;
	long long d = (a + 50000) / 100000;                           /* tenths of a watt */
	snprintf(b, n, "%s%lld.%lld W", p < 0 ? MINUS : p > 0 ? "+" : "", d / 10, d % 10);
}

void mon_row_value(const MonReadings *r, int row, char *out, size_t n) {
	char a[32], b[32], c[32];
	switch (row) {
		case R_CPU_TEMP:
			if (na(r->cpu_t[0]) && na(r->cpu_t[1])) snprintf(out, n, DASH);
			else if (!r->have_smc && na(r->cpu_t[1])) deg(r->cpu_t[0], out, n);   /* 26 Nov: one sensor (the SMC of the */
			else if (!r->have_smc && na(r->cpu_t[0])) deg(r->cpu_t[1], out, n);   /* other machines) */
			else snprintf(out, n, "%s" MID "%s", deg(r->cpu_t[0], a, sizeof(a)), deg(r->cpu_t[1], b, sizeof(b)));
			break;
		case R_CPU_CLOCK: {
			int mhz = imax(r->cpu_mhz[0], r->cpu_mhz[1]), cnt = 0, sum = 0;
			for (int i = 0; i < 2; i++)
				if (!na(r->cpu_busy_pm[i])) { sum += r->cpu_busy_pm[i]; cnt++; }
			if (na(mhz) && !cnt) { snprintf(out, n, DASH); break; }
			if (na(mhz)) snprintf(a, sizeof(a), DASH);
			else { int h = (mhz + 5) / 10; snprintf(a, sizeof(a), "%d.%02d GHz", h / 100, h % 100); }
			if (!cnt) snprintf(b, sizeof(b), DASH);
			else snprintf(b, sizeof(b), "%d %%", (sum / cnt + 5) / 10);
			snprintf(out, n, "%s" MID "%s", a, b);
			break;
		}
		case R_CPU_TURBO: {
			int ida = na(r->ida_s[0]) && na(r->ida_s[1]) ? MON_NA :
				(na(r->ida_s[0]) ? 0 : r->ida_s[0]) + (na(r->ida_s[1]) ? 0 : r->ida_s[1]);
			int thr = na(r->tcc_s) && na(r->prochot_s) ? MON_NA :
				(na(r->tcc_s) ? 0 : r->tcc_s) + (na(r->prochot_s) ? 0 : r->prochot_s);
			if (!na(r->throttle_s))                /* 2.9.8: + the seconds under SMC5920G's P-state limit */
				thr = (na(thr) ? 0 : thr) + r->throttle_s;
			int cap = mon_speed_cap(r, 0);
			if (na(ida) && na(thr) && na(cap)) { snprintf(out, n, DASH); break; }
			if (!na(cap) && cap > 0) {             /* slowed down right now: say to what */
				int h = (cap + 50) / 100;
				snprintf(b, sizeof(b), "now %d.%d GHz max", h / 10, h % 10);
			} else
				num(thr, " s", b, sizeof(b));
			snprintf(out, n, "%s" MID "%s", num(ida, " s", a, sizeof(a)), b);
			break;
		}
		case R_CPU_VOLT:
			if (na(r->vid)) snprintf(out, n, DASH);
			else {
				int cv = (7125 + 125 * r->vid + 50) / 100;    /* V = 0.7125 + 0.0125 * VID, in hundredths */
				snprintf(out, n, "%d.%02d V", cv / 100, cv % 100);
			}
			break;
		case R_GPU_TEMP:
			deg(r->gpu_t, out, n);
			break;
		case R_GPU_CLOCK:
			if (na(r->gpu_core) && na(r->gpu_shader) && na(r->gpu_mem)) snprintf(out, n, DASH);
			else snprintf(out, n, "%s" MID "%s" MID "%s MHz", num(r->gpu_core, "", a, sizeof(a)),
						  num(r->gpu_shader, "", b, sizeof(b)), num(r->gpu_mem, "", c, sizeof(c)));
			break;
		case R_FAN:
			num(r->fan_rpm, " rpm", out, n);
			break;
		case R_FAN_EC:
			if (na(r->fan_held) && na(r->ec_t)) { snprintf(out, n, DASH); break; }
			if (na(r->fan_held)) snprintf(a, sizeof(a), DASH);
			else if (!na(r->fan_menu) && r->fan_menu > 0) snprintf(a, sizeof(a), "%d (min %d)", r->fan_held, r->fan_menu);
			else snprintf(a, sizeof(a), "%d", r->fan_held);
			snprintf(out, n, "%s" MID "%s", a, deg(r->ec_t, b, sizeof(b)));
			break;
		case R_BAT_HEALTH:
			if (!r->bat_present) { snprintf(out, n, "Not installed"); break; }
			if (na(r->bat_design) || na(r->bat_max) || r->bat_design <= 0) snprintf(a, sizeof(a), DASH);
			else snprintf(a, sizeof(a), "%d %%", (int)(((long long)r->bat_max * 100 + r->bat_design / 2) / r->bat_design));
			snprintf(out, n, "%s" MID "%s", a, r->bat_cycles == 0 ? "cycles not reported" :   /* review 5: not "0 cycles" */
				num(r->bat_cycles, " cycles", b, sizeof(b)));
			break;
		case R_BAT_POWER:
			if (!r->bat_present) { snprintf(out, n, DASH); break; }
			if (na(r->bat_temp_c100)) snprintf(a, sizeof(a), DASH);
			else snprintf(a, sizeof(a), "%d" DEG, (r->bat_temp_c100 + 50) / 100);
			watts(r, b, sizeof(b));
			if (r->bat_ac == 1 && !strcmp(b + (b[0] == '+' ? 1 : strstr(b, MINUS) == b ? 3 : 0), "0.0 W"))
				snprintf(out, n, "%s", a);         /* shots7f M01: full on the adapter: no "0.0 W" */
			else
				snprintf(out, n, "%s" MID "%s", a, b);
			break;
		case R_SSD:
			if (!r->sata[0]) snprintf(out, n, DASH);
			else if (strstr(r->sata, "host LPM off")) snprintf(out, n, "Off");
			else if (strstr(r->sata, "host LPM on")) snprintf(out, n, "On");
			else snprintf(out, n, "%s", r->sata);
			break;
		case R_WAKE: {
			static const char *word[8] = {"No sleep yet", "Did not resume", "Did not resume", "Drivers did not wake",
				"Drivers did not wake", "Resumed", "Resumed", "Woke normally"};   /* shots7f M01 */
			if (na(r->wake_stage) || r->wake_stage < 0 || r->wake_stage > 7) snprintf(out, n, DASH);
			else snprintf(out, n, "%s", word[r->wake_stage]);
			break;
		}
		default:
			if (n) out[0] = 0;
	}
}

void mon_fan_title(const MonReadings *r, char *out, size_t n) {
	if (na(r->fan_menu))
		snprintf(out, n, "Minimum Fan Speed");
	else if (r->fan_menu <= 0)
		snprintf(out, n, "Minimum Fan Speed: Automatic");
	else
		snprintf(out, n, "Minimum Fan Speed: Level %d", r->fan_menu);
}

void mon_fan_label(const MonReadings *r, int level, char *out, size_t n) {
	if (level <= 0) {
		snprintf(out, n, "Automatic");
		return;
	}
	if (level > 4) level = 4;
	int lo = r->lvl_rpm[level - 1][0], hi = r->lvl_rpm[level - 1][1];
	if (na(lo) || na(hi) || lo <= 0 || hi <= 0)
		snprintf(out, n, "Level %d", level);
	else
	{
		/* istat8b (deep pass 16 Dec: level 3 3900-4100 overlapped level 4 4000-4400): where rounding to 100 would make
		   two levels overlap, the edge is shown to 10 rpm and kept inside its own level */
		int a = round100(lo), b = round100(hi);
		if (level < 4) {
			int nl = r->lvl_rpm[level][0];
			if (!na(nl) && nl > 0 && b >= round100(nl)) b = (hi < nl - 1 ? hi : nl - 1) / 10 * 10;
		}
		if (level > 1) {
			int ph = r->lvl_rpm[level - 2][1];
			if (!na(ph) && ph > 0 && a <= round100(ph)) a = (lo + 9) / 10 * 10;
		}
		snprintf(out, n, "Level %d" MID "%d" NDASH "%d rpm", level, a, b);
	}
}

int mon_percent(int lo, int hi, int v) {
	if (na(lo) || na(hi) || na(v) || hi <= lo)
		return MON_NA;
	if (v < lo) v = lo;
	if (v > hi) v = hi;
	return (int)(((long long)(v - lo) * 100 + (hi - lo) / 2) / (hi - lo));
}

/* bri7e: the top level (0 = no usable range), the lowest level and the step between levels */
static int rawSpan(int max, int *lo, int *step) {
	if (na(max) || max <= 0)
		max = 100;
	*step = max >= 10 ? max / 10 : 1;
	*lo = *step;
	return max > *lo ? max : 0;
}
int mon_raw_to_percent(int raw, int max) {
	int lo, step, hi = rawSpan(max, &lo, &step);
	if (!hi || na(raw) || raw < 0)
		return MON_NA;
	int n = (hi - lo) / step;                      /* levels above the lowest one; the top one may be a longer step */
	int k = raw >= hi ? n : raw <= lo ? 0 : (raw - lo + step / 2) / step;
	if (k > n - 1 && raw < hi) k = n - 1;
	return mon_percent(0, n, k);
}
int mon_percent_to_raw(int percent, int max) {
	int lo, step, hi = rawSpan(max, &lo, &step);
	if (!hi || na(percent))
		return MON_NA;
	if (percent < 0) percent = 0;
	if (percent > 100) percent = 100;
	int n = (hi - lo) / step;
	int k = (int)(((long long)percent * n + 50) / 100);
	return k >= n ? hi : lo + k * step;
}

void mon_radio_title(int dev, int state, char *out, size_t n) {
	const char *name = dev ? "Bluetooth" : "Wi-Fi";
	if (na(state)) snprintf(out, n, "%s", name);
	else snprintf(out, n, "%s: %s", name, state ? "On" : "Off");
}

const char *mon_led_label(int mode) {
	switch (mode) {
		case MON_LED_ON:  return "Always On";
		case MON_LED_OFF: return "Always Off";
		default:          return "Follows Wi-Fi";
	}
}

/* 26 Nov: LaptopSMC */
const char *mon_perf_label(int mode) {
	return mode == MON_PERF_PERFORMANCE ? "Performance" : mode == MON_PERF_QUIET ? "Quiet" : "Balanced";
}

/* ThinkPad: MHKP hot keys are 0x1001 + the key's bit (0x17 ThinkVantage, 0x1A mic mute); IdeaPad: 0x10000 | VPC bit
   (3 Novo, 8 mic mute, as the Linux ideapad driver reads them); HP: WMI event id << 16 | data, id 4 = a bezel key
   whose code comes from the hot-key query (0x270 mic mute, 0x213B the information key), id 0x1D the Omen key */
int mon_lsmc_event_action(const char *kind, unsigned code) {
	if (!kind)
		return MON_LEV_NONE;
	if (!strcmp(kind, "ThinkPad"))
		return code == 0x101B ? MON_LEV_MICMUTE : code == 0x1018 ? MON_LEV_LAUNCH : MON_LEV_NONE;
	if (!strcmp(kind, "IdeaPad"))
		return code == 0x10008 ? MON_LEV_MICMUTE : code == 0x10003 ? MON_LEV_LAUNCH : MON_LEV_NONE;
	if (!strcmp(kind, "HP"))
		return code == 0x40270 ? MON_LEV_MICMUTE : (code == 0x4213B || (code >> 16) == 0x1D) ? MON_LEV_LAUNCH : MON_LEV_NONE;
	return MON_LEV_NONE;
}

void mon_lsmc_event_name(const char *kind, unsigned code, char *out, size_t n) {
	const char *w = 0;
	char tmp[40];
	if (!kind || !kind[0] || code == 0) {
		snprintf(out, n, "None yet");
		return;
	}
	if (!strcmp(kind, "ThinkPad")) {
		static const char *fn[0x20] = {"Fn+F1", "Fn+F2", "Fn+F3", "Fn+F4", "Fn+F5", "Fn+F6", "Fn+F7", "Fn+F8", "Fn+F9",
			"Fn+F10", "Fn+F11", "Fn+F12", "Fn+Backspace", "Fn+Insert", "Fn+Delete", "Brightness up", "Brightness down",
			"ThinkLight", 0, "Fn+Space", "Volume up", "Volume down", "Mute", "ThinkVantage key", 0, 0, "Mic mute key"};
		if (code >= 0x1001 && code <= 0x1020 && fn[code - 0x1001])
			w = fn[code - 0x1001];
		else if ((code & 0xF000) == 0x1000)
			w = "Hot key";
		else if ((code & 0xF000) == 0x4000)
			w = "Dock or keyboard cover";
		else if ((code & 0xF000) == 0x5000)
			w = code == 0x5001 ? "Lid closed" : code == 0x5002 ? "Lid opened" : "Lid or tablet mode";
		else if ((code & 0xF000) == 0x6000)
			w = code == 0x6040 ? "Power adapter" : code == 0x6032 ? "Performance mode set" : "Thermal or power";
	} else if (!strcmp(kind, "IdeaPad") && (code >> 16) == 1) {
		static const char *vpc[16] = {"Special button", 0, "Display power", "Novo button", "Brightness", "Touchpad switch",
			"Display switch key", "Camera key", "Mic mute key", "Radio switch", 0, "Fn+F16 key", "Keyboard light",
			"Airplane mode key"};
		w = vpc[code & 0xF];
		if (!w) {
			snprintf(tmp, sizeof(tmp), "VPC event %u", code & 0xFFFF);
			w = tmp;
		}
	} else if (!strcmp(kind, "HP")) {
		unsigned id = code >> 16, d = code & 0xFFFF;
		if (id == 4)
			w = d == 0x270 ? "Mic mute key" : d == 0x213B ? "HP information key" : d == 0x21A9 ? "Touchpad switch key" :
				d == 0x231B ? "Help key" : d == 0x20E6 ? "Programmable key" : d == 0x2169 ? "Rotate key" : "Bezel key";
		else
			w = id == 1 ? "Dock" : id == 3 ? "Power adapter" : id == 5 ? "Wireless switch" : id == 6 ? "Battery throttle" :
				id == 8 ? "Lid" : id == 9 ? "Screen rotation" : id == 0x0D ? "Keyboard light" : id == 0x1A ? "Camera switch" :
				id == 0x1D ? "Omen key" : "WMI event";
	}
	snprintf(out, n, "%s (0x%X)", w ? w : "Event", code);
}

void mon_lsmc_charge_label(int start, int stop, char *out, size_t n) {
	if (stop == MON_NA)
		snprintf(out, n, "%s", DASH);
	else if (stop >= 100 && (start == MON_NA || start <= 0))
		snprintf(out, n, "Charges to full");
	else if (start == MON_NA || start <= 0)
		snprintf(out, n, "Stops at %d %%", stop);
	else
		snprintf(out, n, "Starts below %d %%" MID "stops at %d %%", start, stop);
}

void mon_hw_line(const MonSysInfo *s, char *out, size_t n) {
	const char *cpu = s->cpu[0] ? s->cpu : "Core 2 Duo";
	const char *gpu = s->gpu[0] ? s->gpu : "";
	/* shots7f P02: a real Mac whose title is its model ID already (no name known) leaves it out here */
	const char *model = s->tier == MON_TIER_VINTAGE && !s->mac_name[0] ? "" : s->model;
	snprintf(out, n, "%s%s%s%s%s", cpu, gpu[0] ? MID : "", gpu, model[0] ? MID : "", model);
}

/* 15 Nov 03:30: the laptops of tools/build-unified.py's LAPTOP_MODELS (LAPTOPS/models.txt): id (NVRAM acer5920g-model),
   name, header icon family, host bridge subsystem (vendor << 16 | id), Montevina host bridge (2a40), GPU vendor of
   that variant (0x8086 = GMA X3100). Other Acer boards use the MON_FAM_ACER_MV icon; SMC5920G only knows the 5920 /
   5920G EC (MON_FAM_5920G / MON_FAM_ACER_SR). */
static const struct { const char *id, *name; int fam; uint32_t sub; int mv; uint32_t gv; } LAPS[] = {
	{"a5920g", "Acer Aspire 5920G", MON_FAM_5920G, 0x10250121, 0, 0x10de},
	{"a5920", "Acer Aspire 5920 (GMA X3100)", MON_FAM_ACER_SR, 0x10250121, 0, 0x8086},
	{"a5920g-ati", "Acer Aspire 5920G", MON_FAM_5920G, 0x10250121, 0, 0x1002},
	{"a4720g", "Acer Aspire 4720G / 4720Z", MON_FAM_ACER_MV, 0x1025011d, 0, 0x10de},
	{"a4920g", "Acer Aspire 4920 / 4920G", MON_FAM_ACER_MV, 0x1025012b, 0, 0x1002},
	{"a5720g", "Acer Aspire 5720 / 7720 (G / Z / ZG)", MON_FAM_ACER_MV, 0x1025011e, 0, 0x10de},
	{"a5720g-ati", "Acer Aspire 5720 / 7720 (G / Z / ZG) with Radeon", MON_FAM_ACER_MV, 0x1025011e, 0, 0x1002},
	{"a5315", "Acer Aspire 5315 / 5715Z", MON_FAM_ACER_MV, 0x10250136, 0, 0x8086},
	{"a6920g", "Acer Aspire 6920 / 6920G", MON_FAM_ACER_MV, 0x10250146, 0, 0x10de},
	{"a6920g-ati", "Acer Aspire 6920 / 6920G with Radeon", MON_FAM_ACER_MV, 0x10250146, 0, 0x1002},
	{"a8920g", "Acer Aspire 8920 / 8920G", MON_FAM_ACER_MV, 0x10250145, 0, 0x10de},
	{"a8920g-ati", "Acer Aspire 8920 / 8920G with Radeon", MON_FAM_ACER_MV, 0x10250145, 0, 0x1002},
	{"a4930g", "Acer Aspire 4930 / 4930G", MON_FAM_ACER_MV, 0x1025013e, 1, 0x10de},
	{"a5730g", "Acer Aspire 5730 / 5730Z / 5730ZG", MON_FAM_ACER_MV, 0x10250141, 1, 0x10de},
	{"a5730g", "Acer Aspire 5730 / 5730Z / 5730ZG", MON_FAM_ACER_MV, 0x10250175, 1, 0x10de},
	{"a5930g", "Acer Aspire 5930 / 5930G", MON_FAM_ACER_MV, 0x1025013f, 1, 0x10de},
	{"a5935g", "Acer Aspire 5935 / 5935G", MON_FAM_ACER_MV, 0x10250200, 1, 0x10de},
	{"a5935g", "Acer Aspire 5935 / 5935G", MON_FAM_ACER_MV, 0x10250259, 1, 0x10de},
	{"a6930g", "Acer Aspire 6930 / 6930G / 6930ZG", MON_FAM_ACER_MV, 0x1025015e, 1, 0x10de},
	{"a6930g-ati", "Acer Aspire 6930 / 6930G / 6930ZG with Radeon", MON_FAM_ACER_MV, 0x1025015e, 1, 0x1002},
	{"a6935g", "Acer Aspire 6935 / 6935G", MON_FAM_ACER_MV, 0x10250146, 1, 0x10de},
	{"a7730g", "Acer Aspire 7730 / 7730G / 7730ZG", MON_FAM_ACER_MV, 0x10250142, 1, 0x10de},
	{"a8730g", "Acer Aspire 8730 / 8730G / 8730ZG", MON_FAM_ACER_MV, 0x1025017e, 1, 0x10de},     /* a8730g-app1 */
	{"a8730g-ati", "Acer Aspire 8730G", MON_FAM_ACER_MV, 0x1025017e, 1, 0x1002},
	{"a7738g", "Acer Aspire 7738G", MON_FAM_ACER_MV, 0x10250201, 1, 0x10de},
	{"a8930g", "Acer Aspire 8930 / 8930G", MON_FAM_ACER_MV, 0x10250145, 1, 0x10de},
	{"i1420", "Dell Inspiron 1420", MON_FAM_DELL, 0x102801f3, 0, 0x10de},
	{"i1520", "Dell Inspiron 1520", MON_FAM_DELL, 0x102801f1, 0, 0x10de},
	{"i1525", "Dell Inspiron 1525 / 1526", MON_FAM_DELL, 0x1028022f, 0, 0x8086},
	{"i1720", "Dell Inspiron 1720 / 1721", MON_FAM_DELL, 0x102801f2, 0, 0x10de},
	{"i1318", "Dell Inspiron 1318", MON_FAM_DELL, 0x10280286, 0, 0x8086},
	{"xm1330", "Dell XPS M1330", MON_FAM_DELL, 0x10280209, 0, 0x10de},
	{"xm1530", "Dell XPS M1530", MON_FAM_DELL, 0x1028022e, 0, 0x10de},
	{"v1310", "Dell Vostro 1310", MON_FAM_DELL, 0x1028026f, 0, 0x10de},
	{"v1400", "Dell Vostro 1400", MON_FAM_DELL, 0x10280227, 0, 0x10de},
	{"v1500", "Dell Vostro 1500", MON_FAM_DELL, 0x10280228, 0, 0x10de},
	{"v1510", "Dell Vostro 1510", MON_FAM_DELL, 0x10280273, 0, 0x10de},
	{"v1700", "Dell Vostro 1700", MON_FAM_DELL, 0x10280229, 0, 0x10de},
	{"ld530", "Dell Latitude D530", MON_FAM_DELL, 0x10280200, 0, 0x8086},
	{"ld630", "Dell Latitude D630", MON_FAM_DELL, 0x102801f9, 0, 0x10de},
	{"ld830", "Dell Latitude D830", MON_FAM_DELL, 0x102801fe, 0, 0x10de},
	{"s1535", "Dell Studio 1535 / 1536", MON_FAM_DELL, 0x10280254, 0, 0x1002},
	{"s1735", "Dell Studio 1735 / 1736", MON_FAM_DELL, 0x10280256, 0, 0x1002},
	{"s1537", "Dell Studio 1537", MON_FAM_DELL, 0x1028029f, 1, 0x1002},
	{"s1555", "Dell Studio 1555", MON_FAM_DELL, 0x102802be, 1, 0x1002},
	{"s1737", "Dell Studio 1737", MON_FAM_DELL, 0x102802a0, 1, 0x1002},
	/* 2 Dec (1529o): the Toshiba of the Acer tree (LAPTOPS/tl505): before this row "tl505" fell through to the 5920G's
	   name, family and controls */
	{"tl505", "Toshiba Satellite L505", MON_FAM_PC, 0x1179ff1e, 1, 0x8086},
};

static int same(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }

#include "mon_laps_pc.h"                          /* 26 Nov: PCLAPS, the HP / Lenovo models (mklaps.py) */

/* 26 Nov: makers of the ids that are not in a table, by the id's first word, and how a word is written in a name */
#define NMAKERS 26                                /* WORDS: the makers first, hp and lenovo at 0 and 1 */
static const struct { const char *w, *s; } WORDS[] = {
	{"hp", "HP"}, {"lenovo", "Lenovo"}, {"asus", "ASUS"}, {"msi", "MSI"}, {"dell", "Dell"}, {"acer", "Acer"},
	{"huawei", "Huawei"}, {"xiaomi", "Xiaomi"}, {"chuwi", "Chuwi"}, {"medion", "Medion"}, {"alldocube", "Alldocube"},
	{"microsoft", "Microsoft"}, {"samsung", "Samsung"}, {"lg", "LG"}, {"razer", "Razer"}, {"toshiba", "Toshiba"},
	{"fujitsu", "Fujitsu"}, {"gigabyte", "Gigabyte"}, {"honor", "Honor"}, {"teclast", "Teclast"}, {"gpd", "GPD"},
	{"google", "Google"}, {"sony", "Sony"}, {"vaio", "VAIO"}, {"clevo", "Clevo"}, {"tongfang", "Tongfang"},
	{"thinkpad", "ThinkPad"}, {"ideapad", "IdeaPad"}, {"thinkbook", "ThinkBook"}, {"elitebook", "EliteBook"},
	{"probook", "ProBook"}, {"zbook", "ZBook"}, {"envy", "ENVY"}, {"omen", "OMEN"}, {"xps", "XPS"}, {"rog", "ROG"},
	{"tuf", "TUF"}, {"zenbook", "ZenBook"}, {"vivobook", "VivoBook"}, {"matebook", "MateBook"}, {"redmibook", "RedmiBook"},
	{"x360", "x360"}, {"2in1", "2-in-1"}, {"generic", "(generic)"}, {"and", "and"}, {"with", "with"},
};
static const char *word(const char *w, size_t n) {
	for (size_t i = 0; i < sizeof(WORDS) / sizeof(WORDS[0]); i++) {
		size_t k = 0;
		while (k < n && WORDS[i].w[k] == w[k]) k++;
		if (k == n && !WORDS[i].w[k]) return WORDS[i].s;
	}
	return 0;
}
static int maker_word(const char *id, size_t *len) {   /* index in WORDS of the id's first word if it is a maker */
	size_t n = 0;
	while (id[n] && id[n] != '-') n++;
	if (!id[n] || !n) return -1;
	for (size_t i = 0; i < NMAKERS; i++) {
		size_t k = 0;
		while (k < n && WORDS[i].w[k] == id[k]) k++;
		if (k == n && !WORDS[i].w[k]) { if (len) *len = n; return (int)i; }
	}
	return -1;
}
static int pc_index(const char *id) {
	for (size_t i = 0; id && i < sizeof(PCLAPS) / sizeof(PCLAPS[0]); i++)
		if (same(id, PCLAPS[i].id)) return (int)i;
	return -1;
}
/* a name from the id: the maker and the known words as written (WORDS), "gen1" -> "Gen 1", words of letters and digits
   in capitals ("t480" -> "T480", "15iml" -> "15IML"), other words with a capital first letter */
static void name_from_id(const char *id, char *out, size_t n) {
	size_t o = 0;
	out[0] = 0;
	while (*id && o + 1 < n) {
		size_t w = 0;
		while (id[w] && id[w] != '-') w++;
		char tmp[24];
		const char *s = word(id, w);
		if (!s) {
			int dig = 0, alpha = 0;
			size_t k;
			for (k = 0; k < w; k++) { if (id[k] >= '0' && id[k] <= '9') dig = 1; else alpha = 1; }
			if (w > 3 && w < 8 && id[0] == 'g' && id[1] == 'e' && id[2] == 'n' && dig && id[3] >= '0' && id[3] <= '9')
				snprintf(tmp, sizeof(tmp), "Gen %.*s", (int)(w - 3), id + 3);
			else {
				for (k = 0; k < w && k + 1 < sizeof(tmp); k++) {
					char ch = id[k];
					if (ch >= 'a' && ch <= 'z' && ((dig && alpha) || k == 0)) ch = (char)(ch - 32);
					tmp[k] = ch;
				}
				tmp[k] = 0;
			}
			s = tmp;
		}
		o += (size_t)snprintf(out + o, n - o, "%s%s", o ? " " : "", s);
		if (o >= n) { out[n - 1] = 0; return; }
		id += w;
		if (*id == '-') id++;
	}
}

const char *mon_lap_name(const char *id) {
	for (size_t i = 0; id && i < sizeof(LAPS) / sizeof(LAPS[0]); i++)
		if (same(id, LAPS[i].id))
			return LAPS[i].name;
	int p = pc_index(id);
	if (p >= 0)
		return PCLAPS[p].name;
	if (id && maker_word(id, 0) >= 0) {
		static char nm[96];
		name_from_id(id, nm, sizeof(nm));
		return nm;
	}
	return LAPS[0].name;
}

int mon_lap_family(const char *id) {
	for (size_t i = 0; id && i < sizeof(LAPS) / sizeof(LAPS[0]); i++)
		if (same(id, LAPS[i].id))
			return LAPS[i].fam;
	int p = pc_index(id);
	if (p >= 0)
		return PCLAPS[p].fam;
	int m = id ? maker_word(id, 0) : -1;
	if (m == 0) return MON_FAM_HP;
	if (m == 1) return MON_FAM_LENOVO;
	if (m > 1) return MON_FAM_PC;
	return MON_FAM_5920G;
}

static int in_tree(const char *id) {               /* 2 Dec: an id of LAPS (the laptops of the Acer tree's EFI) */
	for (size_t i = 0; id && id[0] && i < sizeof(LAPS) / sizeof(LAPS[0]); i++)
		if (same(id, LAPS[i].id)) return 1;
	return 0;
}

const char *mon_lap_maker(const char *id) {
	int f = mon_lap_family(id);
	if (f <= MON_FAM_ACER_MV) return "Acer";
	if (f == MON_FAM_DELL) return "Dell";
	if (in_tree(id)) {                             /* 2 Dec: a LAPS row of another maker: its name's first word */
		const char *n = mon_lap_name(id);
		char lw[16];
		size_t k = 0;
		for (; n[k] && n[k] != ' ' && k + 1 < sizeof(lw); k++)
			lw[k] = n[k] >= 'A' && n[k] <= 'Z' ? (char)(n[k] + 32) : n[k];
		const char *w = word(lw, k);
		if (w) return w;
	}
	int m = id ? maker_word(id, 0) : -1;
	return m >= 0 ? WORDS[m].s : f == MON_FAM_HP ? "HP" : f == MON_FAM_LENOVO ? "Lenovo" : "PC";
}

int mon_lap_is_acer(const char *id) {
	return mon_lap_family(id) <= MON_FAM_ACER_MV;
}

/* 2 Dec (on request):
   the one place that says which controls and readings this machine has. The app and the pane hide what is not in it;
   what is in it can still be greyed by a live reading (no SMC5920G answer, stock keyboard kext). */
const char *mon_smc_name(const MonSysInfo *s) { return s->smc_name[0] ? s->smc_name : "SMC5920G"; }
unsigned mon_caps(const MonSysInfo *s) {
	if (s->tier == MON_TIER_VINTAGE)
		return MON_CAP_PODS | MON_CAP_BATTERY;     /* a real Mac: Apple's SMC runs fan, lights and radios */
	int fam = s->lap[0] ? mon_lap_family(s->lap) : s->tier == MON_TIER_ASPIRE ? MON_FAM_5920G : MON_FAM_PC;
	int smc = s->smc_loaded || s->smc[0];
	unsigned c = MON_CAP_BATTERY | MON_CAP_HACK;
	if (smc && fam <= MON_FAM_ACER_SR)             /* SMC5920G's EC map is the 5920 / 5920G's only */
		c |= MON_CAP_FAN | MON_CAP_EC | MON_CAP_HWLIGHTS;
	int a8730 = same(s->lap, "a8730g") || same(s->lap, "a8730g-ati");/* a8730g-app1: its EC radio / light map is not known yet */
	if (smc && !a8730)                             /* its radio, WiFi light GPIO and Bluetooth wake cycle (all boards) */
		c |= MON_CAP_RADIO | MON_CAP_WLED;
	if (smc && a8730 && s->smc_radio)              /* SMC8730G 1.1.0: through Acer's WMI method, no light map */
		c |= MON_CAP_RADIO;
	if (smc && a8730 && s->smc_led)                /* voodoo1: the Wi-Fi light, once its driver has found the card */
		c |= MON_CAP_WLED;
	if (in_tree(s->lap) || (!s->lap[0] && s->tier == MON_TIER_ASPIRE))
		c |= MON_CAP_KLEDS;                        /* the tree's PS/2 keyboard kext (the lights-only build switches them) */
	if (fam == MON_FAM_5920G)
		c |= MON_CAP_SUB | MON_CAP_BIOSMAP;
	if (a8730)
		c |= MON_CAP_SUB;                          /* 2.1 Dolby: subwoofer on ALC888S pin 0x17 */
	if (fam <= MON_FAM_ACER_MV)
		c |= MON_CAP_LAUNCH | MON_CAP_PODS;
	else if (s->lap[0] && same(mon_lap_maker(s->lap), "Acer"))
		c |= MON_CAP_PODS;                         /* a newer Acer (MORE-LAPTOPS): the AirPods tab, not the old launch keys */
	if (fam == MON_FAM_DELL)
		c |= MON_CAP_DELLSMM;
	if (s->lsmc[0])
		c |= MON_CAP_VENDOR;
	return c;
}

/* same rule as install-efi.command's lap_match: host bridge subsystem + Santa Rosa / Montevina, then the variant with
   this GPU vendor, else the board's first one (its X3100 properties ride along with the discrete variant) */
const char *mon_lap_detect(uint32_t hb, uint32_t gv, int montevina) {
	const char *first = "";
	for (size_t i = 0; i < sizeof(LAPS) / sizeof(LAPS[0]); i++) {
		if (LAPS[i].sub != hb || LAPS[i].mv != (montevina != 0))
			continue;
		if (!first[0])
			first = LAPS[i].id;
		if (LAPS[i].gv == gv || (gv == 0 && LAPS[i].gv == 0x8086))
			return LAPS[i].id;
	}
	return first;
}

/* brand string -> "Core 2 Duo T9300": drop (R) (TM), "Intel", "CPU", "Processor", "@ 2.50GHz"; one blank between words */
void mon_cpu_short(const char *brand, char *out, size_t n) {
	char w[32];
	size_t o = 0, l;
	const char *p = brand;
	if (!n) return;
	out[0] = 0;
	while (*p && *p != '@') {
		while (*p == ' ') p++;
		l = 0;
		while (*p && *p != ' ' && *p != '@' && l + 1 < sizeof(w)) {
			if (*p == '(' && (p[1] == 'R' || p[1] == 'T') && (p[2] == ')' || (p[2] == 'M' && p[3] == ')'))) {
				p += p[2] == ')' ? 3 : 4;      /* (R) / (TM) */
				continue;
			}
			w[l++] = *p++;
		}
		while (*p && *p != ' ' && *p != '@') p++;
		w[l] = 0;
		if (!l || same(w, "Intel") || same(w, "CPU") || same(w, "Processor"))
			continue;
		o += snprintf(out + o, o < n ? n - o : 0, "%s%s", o ? " " : "", same(w, "Core2") ? "Core 2" : w);
	}
	if (o >= n) out[n - 1] = 0;
}

/* "1.0.8 DEBUG" (our NVRAM variable) or OpenCore's own "REL-108-2025-12-03" / "DBG-108-..." */
static void ocText(const char *v, char *out, size_t n) {
	const char *kind = "";
	if (!v[0]) {
		snprintf(out, n, "OpenCore " DASH);
		return;
	}
	if ((v[0] == 'R' || v[0] == 'D' || v[0] == 'N') && v[3] == '-' && v[4] >= '0' && v[4] <= '9' && v[5] >= '0' &&
		v[5] <= '9' && v[6] >= '0' && v[6] <= '9') {
		kind = v[0] == 'R' ? " Release" : v[0] == 'D' ? " Debug" : "";
		snprintf(out, n, "OpenCore %c.%c.%c%s", v[4], v[5], v[6], kind);
		return;
	}
	char ver[16];
	size_t i = 0;
	while (v[i] && v[i] != ' ' && i + 1 < sizeof(ver)) {
		ver[i] = v[i];
		i++;
	}
	ver[i] = 0;
	if (strstr(v, "DEBUG")) kind = " Debug";
	else if (strstr(v, "RELEASE")) kind = " Release";
	snprintf(out, n, "OpenCore %s%s", ver, kind);
}

void mon_os_line(const MonSysInfo *s, char *out, size_t n) {
	char os[48], smc[48];
	int minor = 0;
	const char *p = s->os_ver;
	if (p[0] == '1' && p[1] == '0' && p[2] == '.')
		for (p += 3; *p >= '0' && *p <= '9'; p++)
			minor = minor * 10 + (*p - '0');
	else if (p[0] >= '1' && p[0] <= '9' && (p[1] == '.' || (p[1] >= '0' && p[1] <= '9')))
		minor = 12;                                /* 26 Nov: 11 and later are macOS too (it said "Mac OS X 13.6") */
	if (!s->os_ver[0])
		snprintf(os, sizeof(os), "Mac OS X");
	else if (s->os_build[0])
		snprintf(os, sizeof(os), "%s %s (%s)", minor >= 12 ? "macOS" : minor >= 8 ? "OS X" : "Mac OS X", s->os_ver, s->os_build);
	else
		snprintf(os, sizeof(os), "%s %s", minor >= 12 ? "macOS" : minor >= 8 ? "OS X" : "Mac OS X", s->os_ver);
	if (s->smc[0])
		snprintf(smc, sizeof(smc), "%s %s", mon_smc_name(s), s->smc);
	else if (s->smc_loaded)
		snprintf(smc, sizeof(smc), "%s (before 1.5.4)", mon_smc_name(s));
	else if (s->lsmc[0])                           /* 26 Nov: the HP / Lenovo driver */
		snprintf(smc, sizeof(smc), "LaptopSMC %s", s->lsmc);
	else if (s->tier == MON_TIER_VINTAGE)
		snprintf(smc, sizeof(smc), "Apple SMC");
	else if (mon_lap_family(s->lap) > MON_FAM_ACER_MV || (!s->lap[0] && s->tier != MON_TIER_ASPIRE))
		/* 3 Dec (B3): the Dells and a PC no laptop list knows never get SMC5920G */
		snprintf(smc, sizeof(smc), "SMC sensors");
	else
		snprintf(smc, sizeof(smc), "SMC5920G not loaded");
	snprintf(out, n, "%s" MID "%s", os, smc);
}

void mon_efi_line(const MonSysInfo *s, char *out, size_t n) {
	char oc[48];
	if (s->tier == MON_TIER_VINTAGE && !s->oc[0] && !s->cfg[0]) {   /* 3 Dec (B3): a real Mac started by its own firmware */
		snprintf(out, n, "%s%s", s->fw_ver[0] ? "Firmware " : "Apple firmware", s->fw_ver);   /* shots7f P02 */
		return;
	}
	ocText(s->oc, oc, sizeof(oc));
	if (s->cfg[0])
		snprintf(out, n, "%s" MID "config: %s", oc, s->cfg);
	else
		snprintf(out, n, "%s", oc);
}

int mon_led_gpio_code(int index) {
	if (index <= 0 || index >= MON_LED_GPIO_ITEMS)
		return 0xFF;
	return index <= 4 ? index - 1 : ((index - 5) | 0x80);
}

int mon_led_gpio_index(int code) {
	if (code == MON_NA || code < 0 || code == 0xFF || (code & ~0x83))
		return 0;
	return (code & 0x80) ? 5 + (code & 3) : 1 + (code & 3);
}

void mon_led_gpio_label(int index, int inUse, char *out, size_t n) {
	if (index <= 0 || index >= MON_LED_GPIO_ITEMS) {
		if (inUse == MON_NA || inUse < 0 || (inUse & ~0x83))
			snprintf(out, n, "Automatic");
		else
			snprintf(out, n, "Automatic (GPIO %d%s)", inUse & 3, (inUse & 0x80) ? ", inverted" : "");
		return;
	}
	int c = mon_led_gpio_code(index);
	snprintf(out, n, "GPIO %d%s", c & 3, (c & 0x80) ? ", inverted" : "");
}
