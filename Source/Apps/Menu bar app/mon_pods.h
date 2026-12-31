/* mon_pods.h - AirPods over Apple's accessory protocol (AAP: L2CAP PSM 0x1001 on the classic Bluetooth link; the
 * BCM2045 has no Bluetooth LE and needs none for this). Protocol from the LibrePods project's documentation
 * (AAP Definitions.md, AACPManager.kt): handshake, feature flags, notifications, control commands.
 * The menu bar app owns the link (pods_tick); the pane reads the state the app publishes in the shared preferences
 * and queues commands there (pods_load / pods_cmd). 2.6 / pane 2.6. */
#ifndef MON_PODS_H
#define MON_PODS_H
#include "mon_sys.h"

enum { PODS_CMD_MODE = 1, PODS_CMD_CA, PODS_CMD_STRENGTH, PODS_CMD_ALLOW_OFF, PODS_CMD_ONE_BUD, PODS_CMD_VOL_SWIPE,
	PODS_CMD_ADAPT_VOL, PODS_CMD_TONE, PODS_CMD_CYCLE,
	/* 2.9.8 (on request, every OS X version): */
	PODS_CMD_MIC, PODS_CMD_EAR_DET, PODS_CMD_PRESS, PODS_CMD_HOLD, PODS_CMD_SWIPE_LEN, PODS_CMD_SLEEP, PODS_CMD_STEM,
	PODS_CMD_RENAME,                       /* RENAME: the new name is in the pref PodsRename */
	/* 2.9.8, second round (on request): */
	PODS_CMD_CONNECT, PODS_CMD_DISCONNECT, PODS_CMD_NOISE_NEXT,
	PODS_CMD_TAKEBACK,                   /* pods-handoff: take them back from another Apple device now */
	PODS_CMD_CHARGELIM };                  /* pods20: Optimized Charge Limit, 1 on, 0 off (last: the values above stay) */

/* what a stem press does (2.9.8, second round): PodsStem1 / 2 / 3 = one, two, three presses */
enum { PODS_ACT_PLAY, PODS_ACT_NEXT, PODS_ACT_PREV, PODS_ACT_VOLUP, PODS_ACT_VOLDOWN, PODS_ACT_NOISE, PODS_ACT_NONE,
	PODS_ACT_COUNT };

typedef struct {
	int link;            /* -1 no IOBluetooth, 0 no AirPods connected, 1 opening, 2 talking, 3 open failed (retrying),
	                        4 connected without a pairing on this system (3.3),
	                        5 connected, sound only for now: the control channel waits (pods-handoff) */
	char name[48], model[16], fw[16];
	int batt[3], chg[3]; /* left, right, case: percent or -1; 1 = charging */
	int ear[2];          /* primary, secondary pod: 0 in ear, 1 out, 2 in the case, -1 unknown */
	int mode;            /* 1 off, 2 noise cancellation, 3 transparency, 4 adaptive; 0 unknown */
	int ca;              /* conversation awareness: 1 on, 2 off, 0 unknown */
	int strength;        /* adaptive noise 0 - 100, -1 unknown */
	int allowOff, oneBud, volSwipe, adaptVol;   /* 1 on, 2 off, 0 unknown */
	int tone;            /* tone volume 0 - 100, -1 unknown */
	int cycle;           /* 2.9.4: press-and-hold modes, bit 0 Off, 1 ANC, 2 Transparency, 3 Adaptive; 0 unknown */
	/* 2.9.8: -1 = the AirPods did not report it (the pane then leaves the control off) */
	int mic;             /* microphone: 0 automatic, 1 always right, 2 always left */
	int earDet;          /* automatic ear detection: 1 on, 2 off */
	int press, hold;     /* press speed / press-and-hold duration: 0 default, 1, 2 (slower / shorter) */
	int swipeLen;        /* volume swipe wait: 1 default, 2 longer, 3 longest */
	int sleepDet;        /* pause media when falling asleep: 1 on, 2 off */
	int chgLim;          /* pods20: Optimized Charge Limit: 1 on, 2 off */
	int paired;          /* AirPods / Beats paired with this system (0: pair them or share a pairing) */
	/* 2.9.8, second round */
	int leftMin;         /* minutes of listening left at the rate the lower pod has been going down; -1 not known yet */
	int wornToday;       /* seconds with a pod in an ear today */
	int volLimited;      /* 1 = the volume was brought down to the AirPods limit since they connected */
	int stamp;           /* when the app last wrote this (CFAbsoluteTime, s) */
	int err;             /* last open / write error (IOReturn), 0 none */
	/* pods-handoff: */
	int others;          /* other devices connected to the AirPods at the same time (0 - 3) */
	int otherKind;       /* 0 unknown, 1 iPhone, 2 iPad, 3 Mac, 4 Apple Watch, 5 Apple TV, 6 Apple Vision Pro */
	int away;            /* 1 = another device has the sound now; they stay connected here */
	int signal;          /* 0 not read, 1 weak, 2 fair, 3 good */
	char otherName[32];  /* round 2: that device's own name ("the owner's iPhone") when it gave one, else "" */
} PodsState;

void pods_tick(void);                    /* app: once a second */
int pods_owning(void);                   /* 3.3.5: 1 = the AirPods connection is claimed for playback here */
void pods_get(PodsState *s);             /* app: the live state */
int pods_adaptive(const PodsState *s);   /* adaptive7b: 3 Adaptive and its level, 1 Adaptive only, 0 neither, -1 not known */
int pods_load(PodsState *s);             /* pane: 1 = fresh state from the app, 0 = the app is not answering */
int pods_cmd(int cmd, int value);        /* pane: queued for the app (PodsCmd = "<seq> <cmd> <value>"); returns seq */
int pods_cmd_seq(void);                  /* r1529r: 1 ... 10^9, (tenths of a second since 2001) % 10^9 + 1 */
int pods_cmd_ack(int *seq, char *status, size_t n);   /* r1529r, pane: PodsCmdAck = "<seq> ok|not-connected|failed";
                                            0 = none yet */
int pods_history_text(int i, char *out, size_t n);    /* r1529r: PodsHistory[i] (0 newest, 10 kept) in words; 0 none */
int pods_history_short(int i, char *out, size_t n);   /* r1529v: the menu's short form ("At 14:05, 1 h 20 min: left 30 %,
                                            right 28 % used"); 0 none */
int pods_backout_get(void);              /* r1529v: PodsBackOut, sound back to them when they return if it was theirs (on) */
void pods_backout_set(int on);
int pods_budout_get(void);               /* r1529v: PodsBudOut, the "AirPod left out" notice (on) */
void pods_budout_set(int on);
int pods_charge_text(int i, char *out, size_t n);     /* r1529r: PodsCharges[i] (0 newest, 10 kept) in words; 0 none */
int pods_quality_get(void);              /* better Bluetooth sound: a higher SBC bit rate to 10.8, AAC on 10.9 - 10.11 (asks for the
                                            password); from 10.12 on the system uses AAC with AirPods by itself */
void pods_quality_set(int on);           /* to 10.8 */
const char *pods_quality_cmd(int on);    /* 10.9 - 10.11: the command that asks for the password and sets it; 0 nothing to do */
int pods_auto_get(void);                 /* 2.9.4: page the paired AirPods every 60 s while none is connected (r1529r: on
                                            when never set) */
void pods_auto_set(int on);
int pods_lowalert_get(void);             /* 2.9.4: notification at 20 % and 10 % */
void pods_lowalert_set(int on);
int pods_earpause_get(void);               /* pause when a pod is taken out, play when it goes back (default on) */
void pods_earpause_set(int on);
int pods_earroute_get(void);               /* 2.9.6: sound moves to the AirPods when one is put in (default on) */
void pods_earroute_set(int on);
void pods_mediakey(void);                  /* 2.9.6: Play / Pause, as the media key sends it */
void pods_send(int cmd, int value);        /* 2.9.6: app only, a command sent now (menu bar menu) */
/* 2.9.8 */
int pods_stem_get(void);                   /* stem presses go to the app (play / pause, next, previous): on by default on
                                              10.4 - 10.6, whose Bluetooth audio ignores the AirPods' own buttons */
void pods_stem_set(int on);
int pods_connnote_get(void);               /* a notification with the battery levels when they connect (default on) */
void pods_connnote_set(int on);
void pods_rename(const char *name);        /* pane: queue a new name for the AirPods */
/* 2.9.8, second round */
int pods_connect(void);                    /* app: page the paired AirPods now (0 asked; -1 none paired here) */
int pods_disconnect(void);                 /* app: let them go (a phone can take them); auto-connect waits 10 min */
int pods_vollimit_get(void);               /* 0 off, else the highest output volume (%) while the AirPods play */
void pods_vollimit_set(int pct);
int pods_stemact_get(int presses);         /* 1 - 3 presses: PODS_ACT_* */
void pods_stemact_set(int presses, int act);
const char *pods_act_name(int act);
/* 26 Nov */
int pods_plain_name(const char *in, char *out, size_t n);   /* the name without " - Find My"; 1 when it had it */
int pods_seen_text(char *out, size_t n);   /* "Last connected at 17:05: L 80 %, R 75 %, case 60 %"; 0 never */
int pods_card_get(void);                   /* the battery card on screen when they connect (default on) */
void pods_card_set(int on);
void pods_left_text(const PodsState *s, char *out, size_t n);   /* "About 3 h 10 min left" / "" */
void pods_worn_text(const PodsState *s, char *out, size_t n);   /* "Worn today: 2 h 14 min" / "" */
int pods_discpause_get(void);              /* pause when they disconnect while playing (default on) */
void pods_discpause_set(int on);
int pods_last_name(char *out, size_t n);   /* the AirPods last connected here (1 = known) */
int pods_pair_name(char *out, size_t n);   /* app: the AirPods Connect pages; returns how many are paired */
void pods_power(int wake);                  /* 3.3, app: 0 the laptop is going to sleep, 1 it woke */
int pods_wakeconnect_get(void);            /* 3.3: page them after a sleep under 30 min when they were connected (on) */
void pods_wakeconnect_set(int on);
int pods_keepmic_get(void);                /* 3.3.2: the input stays the laptop's microphone while they are connected (on) */
void pods_keepmic_set(int on);
int pods_resume_get(void);                 /* r1529s: Play again when they come back within 3 min of a drop (on) */
void pods_resume_set(int on);
int pods_keepmode_get(void);               /* r1529s: put back the noise mode last used on this laptop (on) */
void pods_keepmode_set(int on);
int pods_volkeep_get(void);                /* r1529s: no louder than the volume last used with them here (on) */
void pods_volkeep_set(int on);
int pods_fullvol_can(void);               /* pods20: 1 = 10.5 - 10.9, where OS X leaves the AirPods' own volume alone */
int pods_fullvol_get(void);               /* PodsFullVol: their own volume kept at the top while they play this laptop (on) */
void pods_fullvol_set(int on);
/* app: what happened since the last call - the battery card (once a connection, when the levels are in), a noise
   mode change from the AirPods or a launch key (not one the menu or the pane asked for), a Connect that failed */
enum { PODS_EV_CARD = 1, PODS_EV_MODE = 2, PODS_EV_CONNFAIL = 4 };
int pods_event(void);
extern void (*pods_avrcp_cb)(void);               /* menu bar app: ends AVRCPAgent on its worker thread */
void pods_notices(int darwin, char *out, size_t n);     /* pane: where a notice goes now (Growl, Notification Center, alert) */
void mon_notice_images(const char *(*f)(const char *kind));   /* osd-hud-1 */
void mon_notice_osd(void (*f)(const char *kind, const char *title, const char *body));   /* shots7f D: the third place */
void mon_notice(const char *kind, const char *title, const char *body);   /* 2.9.8: Growl / Notification Center */
/* pods-handoff (4 Dec): the hand-off Apple devices do among themselves */
int pods_handoff_get(void);                /* PodsHandoff (on): answer and ask the owner's other Apple devices like a Mac */
void pods_handoff_set(int on);
extern void (*pods_perm_cb)(int what);          /* perm7h: 1 Accessibility, 2 Automation off at the moment of use */
const char *pods_kind_name(int kind);      /* "iPhone", "Mac" ... ("another device" for 0) */
void pods_others_text(const PodsState *s, char *out, size_t n);   /* "Also connected to your iPhone" / "The sound is on
                                              your iPhone now. Play something here to bring them back." / "" */
void pods_signal_text(const PodsState *s, char *out, size_t n);   /* "Weak signal: ..." / "" */
#endif
