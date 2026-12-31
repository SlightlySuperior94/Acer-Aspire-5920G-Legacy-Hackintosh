/* Acer 5920G Monitor - images drawn at run time (shared by the menu bar app and the preference pane). */
#ifndef MON_DRAW_H
#define MON_DRAW_H

enum { MON_ICON_SUN, MON_ICON_CPU, MON_ICON_GPU, MON_ICON_DISPLAY, MON_ICON_FAN, MON_ICON_BATTERY, MON_ICON_WIFI,
	MON_ICON_SYSTEM, MON_ICON_LIGHT,
	/* 1.8 */
	MON_ICON_MEMORY, MON_ICON_NET, MON_ICON_KEY, MON_ICON_LOCK, MON_ICON_GLOBE, MON_ICON_MAIL, MON_ICON_PLUG,
	MON_ICON_RADIO, MON_ICON_TEMP, MON_ICON_POWER,
	/* 2.7 */
	MON_ICON_SDCARD, MON_ICON_DISK, MON_ICON_DISC,
	/* 26 Nov: the laptops' mic-mute key (LaptopSMC); MON_ICON_MIC_OFF has the slash through it */
	MON_ICON_MIC, MON_ICON_MIC_OFF,
	/* 2.9.8: a pair of earbuds (the AirPods card and displays) */
	MON_ICON_PODS,
	/* r7b: the AirPods noise control modes, in PodsState.mode order (1 Off, 2 Noise Cancellation, 3 Transparency,
	   4 Adaptive): MON_ICON_NC_OFF + mode - 1. Template images on 10.5+, with a 2x rep on 10.7+ */
	MON_ICON_NC_OFF, MON_ICON_NC_ANC, MON_ICON_NC_TRANS, MON_ICON_NC_ADAPT,
	MON_ICON_COUNT };

/* NSImage (+1, from alloc), size x size points, flat grey of the given white level (0 black - 1 white) */
/* Retina: a drawn picture gets one copy per screen scale (24 Dec, on request). lockFocus makes a single
   bitmap at the scale of the main screen, so a picture went soft on the other screen, or after the scale changed. Use:
       MonHi hi; mon_hi_begin(&hi, img); do { ...draw... } while (mon_hi_next(&hi));
   The drawing runs once per copy, so it must not change anything it reads. Before 10.7 it is the plain lockFocus. */
typedef struct { void *img, *rep, *ctx; int pass, scale[2]; double w, h; } MonHi;
void mon_hi_begin(MonHi *hi, void *img);
int mon_hi_next(MonHi *hi);
void *mon_icon_image(int kind, double size, double white);
void *mon_sun_image(double size, double white);         /* = mon_icon_image(MON_ICON_SUN, ...) */
void *mon_laptop_image(int fam, double size);           /* 15 Nov: generic laptop for the other models (MON_FAM_*) */
/* 2.7: a state dot (0 none / grey, 1 green, 2 amber, 3 red), drawn for systems without the NSStatus images (10.5 and
   earlier); 10.6 and later use the system's own */
void *mon_dot_image(int state, double size);

#endif
