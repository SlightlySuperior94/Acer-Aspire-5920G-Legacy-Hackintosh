/* Acer 5920G Monitor - IORegistry access (SMC5920G, AppleSmartBattery, AppleBacklightDisplay). */
#ifndef MON_IO_H
#define MON_IO_H
#include "mon_model.h"

enum { MON_RADIO_OFF = 0, MON_RADIO_ON = 1, MON_RADIO_RESTART = 2 };

void mon_read(MonReadings *r);                 /* every field; MON_NA where the registry has nothing */
int mon_set_fan(int level);                    /* SMC5920G fan-menu-level: 0 automatic, 1-4 minimum level; 0 = ok */
int mon_set_radio(int dev, int action);        /* dev 0 WLAN, 1 Bluetooth; MON_RADIO_*; 0 = ok */
int mon_set_brightness(int percent);           /* built-in panel 0-100 (IODisplaySetFloatParameter; bri7e: else the
                                                  brightness driver's RawBrightness); 0 = ok */
int mon_bright_via(void);                      /* bri7e: 0 no brightness control, 1 the display's "brightness", 2 the
                                                  brightness driver itself (ACPIBacklightPanel RawBrightness);
                                                  shots7f: 3 DisplayServices (a real Mac) */
void mon_bright_again(void);                   /* bri7e: a missing display / driver is looked for again by the next read
                                                  (menu open, pane open, tab change), not up to a minute later */
int mon_old_os(void);                          /* bri7e: 1 on Mac OS X 10.5 and older (Darwin 9 and older) */
int mon_set_cool(int c);                       /* 2.9.3: SMC5920G cool-mode: 0 off, 70-100 = from that temperature; 0 = ok */
void mon_save_fan_pref(int level);             /* org.acer5920g.monitor FanFloorLevel (applied by the app at login) */
int mon_set_led(int mode);                     /* SMC5920G 1.5.4 wlan-led-mode MON_LED_*; 0 = ok */
int mon_set_led_gpio(int code);                /* SMC5920G 1.5.5 wlan-led-user: 0xFF automatic, GPIO 0-3 | 0x80; 0 = ok */
int mon_set_tp_log(int touches);               /* 3.3.2: trackpad (5920G tp30) ExtButtonLog: log the next touches; 0 = ok */
void mon_pref_sync_once(CFStringRef app);      /* r1529y: CFPreferencesAppSynchronize at most once a second */
void mon_pref_watch(void);                     /* r1529y (A-APP-3 step 2), app: synchronize on a pane post, else every 10 s */
void mon_pref_dirty(void);                     /* r1529y, app: the pane posted "org.acer5920g.monitor.prefs" */
extern void (*mon_pref_hook)(void);            /* r1529y, pane: posts that after each write to org.acer5920g.monitor */
void mon_pref_written(void);                   /* r1529y: calls mon_pref_hook (mon_io.c and mon_pods.c setters) */
int mon_set_kbd_leds(int mask);                /* VoodooPS2Keyboard LEDMask: MON_KBD_* lights allowed, 0 = all off; 0 = ok */
int mon_lights_off(int off);                   /* 1: WiFi light + keyboard lights off (old settings saved); 0: back */
void mon_pref_set_int(const char *key, int v); /* org.acer5920g.monitor (shared by the app and the pane) */
int mon_pref_get_int(const char *key, int lo, int hi, int def);
/* 2.9.6: what a launch key does (pane Settings sheet). Prefs KeyAct1 (blue e), KeyAct2 (Pause / Break), KeyAct3 (Web),
   KeyAct4 (Mail), KeyAct7 (little-person); 0 or missing = the key's own action */
enum { MON_KA_DEFAULT, MON_KA_PANE, MON_KA_APPS, MON_KA_MISSION, MON_KA_WEB, MON_KA_MAIL, MON_KA_FINDER, MON_KA_MUSIC,
	MON_KA_PLAY, MON_KA_LOCK, MON_KA_NONE,
	/* 2.9.8 (after NONE, so the numbers already stored keep their meaning): the AirPods' next noise mode, and Connect /
	   Disconnect */
	MON_KA_PODS_NOISE, MON_KA_PODS_LINK,
	/* 26 Nov (owner: an "Other..." choice that shows what was picked, and more fun actions). OTHER opens the app or file
	   kept in KeyApp<id> (path) / KeyBid<id> (bundle id, when the app moves) */
	MON_KA_OTHER, MON_KA_SCREENSAVER, MON_KA_DISPLAY_SLEEP, MON_KA_SLEEP, MON_KA_SHOT, MON_KA_DASHBOARD, MON_KA_CALC,
	MON_KA_TERMINAL, MON_KA_ACTIVITY, MON_KA_WIFI, MON_KA_BT, MON_KA_LIGHTS, MON_KA_FAN_BOOST, MON_KA_STATUS, MON_KA_COIN,
	MON_KA_COUNT };
/* 26 Nov: the order the pane lists them in ("Other..." near the end, "Nothing" last) */
#define MON_KA_ORDER {MON_KA_PANE, MON_KA_APPS, MON_KA_MISSION, MON_KA_DASHBOARD, MON_KA_WEB, MON_KA_MAIL, MON_KA_FINDER, \
	MON_KA_MUSIC, MON_KA_PLAY, MON_KA_CALC, MON_KA_TERMINAL, MON_KA_ACTIVITY, MON_KA_SHOT, MON_KA_SCREENSAVER, \
	MON_KA_DISPLAY_SLEEP, MON_KA_SLEEP, MON_KA_LOCK, MON_KA_WIFI, MON_KA_BT, MON_KA_LIGHTS, MON_KA_FAN_BOOST, MON_KA_STATUS, \
	MON_KA_COIN, MON_KA_PODS_NOISE, MON_KA_PODS_LINK, MON_KA_OTHER, MON_KA_NONE}
void mon_pref_set_str(const char *key, const char *v);   /* 26 Nov: string preference; v 0 or "" removes it */
int mon_pref_get_str(const char *key, char *out, int n); /* 0 = found ("" and -1 when missing) */
void mon_read_quick(int *bright, int *radios, int *ac, int *charge);
int mon_read_bright(void);                     /* ddc1: the built-in brightness percent alone, MON_NA without one */
int mon_bright_round(int percent);             /* ddc1: the percent the panel will read back for this one */
int mon_radio_watch(void (*fn)(void));          /* B1 (review 3): fn when SMC5920G's radios change; 0 = watching */   /* 1.8: for the on-screen display */
int mon_vhda_defaults(void);                   /* 1.8: VoodooHDA stereo / noise defaults (5920G); 0 = ok, -1 not loaded */
/* 26 Nov: LaptopSMC.kext (HP / Lenovo) */
void mon_lsmc_read(MonLaptop *l);              /* loaded = 0 without it; every value MON_NA the firmware lacks */
int mon_lsmc_set_bool(const char *key, int on);          /* ui7m-b: "fan-curve-on", "fan-max"; 0 = ok */
int mon_lsmc_set_str(const char *key, const char *v);    /* hpcare1: "battery-care"; 0 = ok */
int mon_lsmc_set_curve(const unsigned char *c, int n);   /* ui7m-b: fan-curve, n pairs; 0 = ok */
int mon_lsmc_curve_parse(const char *s, unsigned char *c); /* ui7m-b: "45:1,55:2" -> pairs (up to 8); the count */
int mon_lsmc_set(const char *key, int v);      /* "perf-mode", "charge-stop-1", "conservation" ...; 0 = ok */
int mon_lsmc_charge(const MonLaptop *l, int stop);   /* ThinkPad charge limit, stop 100 = full; both batteries; 0 = ok */
int mon_lsmc_watch(void (*fn)(unsigned code, void *ctx), void *ctx);   /* events on the main run loop; 0 = watching */
int mon_fan_count(void);                       /* realmac7f2: SMC FNum (0 = no fan), MON_NA unknown */
int mon_display_sleep(void);                    /* 26 Nov: launch keys: the panel off now (IODisplayWrangler); 0 = ok */
int mon_system_sleep(void);                     /* sleep now (IOPMSleepSystem, console user); 0 = ok */
void mon_sysinfo(MonSysInfo *s);               /* OS version, model, OpenCore / config (NVRAM), SMC5920G version */

/* 3 Dec 2026: driver settings, remembered and set again by the app at login (Drv:<class> in org.acer5920g.monitor) */
int mon_nv_gain(void);                                              /* nvgain: an NVIDIA card only NVIDIA's own driver runs: 1 Maxwell, 2 Pascal, else 0 */
int mon_drv_present(const char *cls);                               /* 1 = the driver's service is there */
int mon_drv_get(const char *cls, const char *key, long long *v);    /* number or bool (0 / 1); 0 = found */
int mon_drv_get_str(const char *cls, const char *key, char *out, int n);
int mon_drv_set(const char *cls, const char *key, int kind, long long v, const char *s, int save);  /* kind n l b s; 0 = ok */
int mon_drv_saved(const char *cls, const char *key);                /* 1 = a remembered change */
int mon_drv_reset(const char *cls);                                 /* the values from before the first change; forgotten */
void mon_drv_reapply(void);                                         /* the app: at login */
void mon_drv_forget(const char *cls, const char *key);              /* no longer set again at login */
int mon_drv_default(const char *cls, const char *key, long long *v);   /* before the first change; 0 = found */
void mon_nvram_str(const char *key, char *out, int n);              /* 3 Dec: "" when missing */
int mon_kv_get(const char *pref, const char *key, char *out, int n);   /* "key<TAB>value" lines in a string pref; 0 = found */
int mon_kv_put(const char *pref, const char *key, const char *val);    /* val 0 removes */

#endif
