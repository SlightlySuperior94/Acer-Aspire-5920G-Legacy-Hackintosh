/* mon_audio: sound controls for the AspireSMC pane (20 Nov). Two back ends, both plain C:
 *  - CoreAudio's HAL (AudioObject* property calls, 10.6+): works with whichever driver owns the codec, Apple's AppleHDA
 *    (native, 10.8+ default since 19 Nov) or VoodooHDA: devices, default device, port / source, volume, balance, mute,
 *    sample rate, play-through.
 *  - VoodooHDA's own mixer through VoodooHDAUserClient (Shared.h of github.com/CloverHackyColor/VoodooHDA: channel
 *    table mapped with kVoodooHDAChannelNames, kVoodooHDAActionSetMixer / SetMath through struct method 0), the same
 *    protocol VoodooHDA.prefPane 1.2 uses: every OSS mixer control the codec path has, noise reduction, stereo base. */
#ifndef MON_AUDIO_H
#define MON_AUDIO_H
#include "mon_sys.h"

#define AUD_MAXDEV 8
#define AUD_MAXSRC 8
#define AUD_MAXRATE 8
typedef struct {
	int ndev, cur;                               /* devices with streams in this direction; index of the default (-1) */
	uint32_t dev[AUD_MAXDEV];
	char devName[AUD_MAXDEV][64];
	int nsrc, curSrc, srcSettable;               /* ports / sources of the default device */
	uint32_t src[AUD_MAXSRC];
	char srcName[AUD_MAXSRC][48];
	int hasVol, volSettable, vol;                /* 0 - 100 */
	int hasDb; double db;
	int hasBal, bal;                             /* -100 (left) .. 100 (right) */
	int hasMute, mute;
	int nrate, curRate, rateSettable;            /* Hz */
	int rate[AUD_MAXRATE];
	int hasThru, thru;
	int channels;
} AudSide;
typedef struct { AudSide out, in; int applehda, voodoohda; } AudState;

void aud_read(AudState *s);
int aud_set_default(int input, uint32_t dev);
int aud_set_source(int input, uint32_t src);
int aud_set_volume(int input, int pct);
int aud_vol_get(void);                       /* pods20: the default output's volume, 0 - 100, -1 none */
int aud_set_balance(int input, int bal);
int aud_set_mute(int input, int on);
int aud_set_rate(int input, int hz);
int aud_set_thru(int on);
int aud_is_bt(uint32_t dev);                 /* pods7: 1 = the device's transport is Bluetooth (its name is not logged) */
int aud_dev_rate(uint32_t dev);              /* pods22: a device's sample rate, Hz; 0 not known */
int aud_in_jack(void);                       /* audio7: the default input's jack: 1 plugged, 0 empty, -1 not known */
int aud_bt_out_playing(void);                /* 1 = the default output is Bluetooth and a program plays to it */
void aud_calm(int sec);                      /* r1529u: a Bluetooth output is going: listener off, no device calls for sec s */
int aud_calming(void);                       /* 1 = inside that time */

#define VH_MAXCH 8
#define VH_MIX 25
typedef struct {
	int present, nch;
	char chName[VH_MAXCH][33];
	struct { int id, value, enabled; char name[33]; } mix[VH_MAXCH][VH_MIX];
	int noise[VH_MAXCH], base[VH_MAXCH], vectorize[VH_MAXCH], stereo[VH_MAXCH];
} VhState;
void vh_read(VhState *s);
int vh_report(char *o, size_t n);                 /* voodoo1: VoodooHDA's own start-up text; bytes, 0 = none */
int vh_set_mixer(int ch, int mixId, int value);          /* value 0 - 100 */
int vh_set_math(int ch, int vectorize, int stereo, int noise, int base);   /* noise, base 0 - 15 */
const char *vh_mixer_title(const char *oss);             /* "pcm" -> "PCM" ... */
int vh_save_mixer(int ch, int mixId, int value);         /* 3 Dec: set and remember (the app restores at login / wake) */
int vh_save_math(int ch, int vectorize, int stereo, int noise, int base);
int vh_restore(void);                                    /* how many remembered settings were set; -1 none / no VoodooHDA */
void vh_forget(void);                                    /* the remembered settings dropped */

/* Subwoofer under Apple's AppleHDA (20 Nov). The 5920G's subwoofer amplifier is on ALC888S pin 0x16, which layout 29
 * leaves alone, so with AppleHDA it is silent. AppleALC's user client (ALCUserClientProvider, scalar method 0 =
 * execute verb {nid, verb, param}; needs the alc-verbs property on HDEF) lets us drive it the way Linux drives an
 * extra speaker: a spare DAC gets the stream tag and format of the DAC that feeds the speakers (pin 0x15), pin 0x16 is
 * connected to that DAC's mixer and switched on, and the spare DAC's own volume = the speakers' volume + a trim.
 * Nothing is hard-coded but the two pins: DACs and mixers are read from the codec's connection lists, and nothing is
 * sent unless the codec is 10ec:0888. AppleHDA knows nothing of this, so it has to be repeated when the stream is
 * (re)started or the volume moves: sub_keep(), called by the pane while the Sound tab shows and by the menu bar app. */
typedef struct {
	int avail;                                   /* AppleALC verb client there and the codec is the ALC888 */
	int spkDac, subDac, subMix, subIdx;          /* found from the codec (0 = not found) */
	int running;                                 /* the speakers' DAC has a stream */
	int pinOn;                                   /* pin 0x16 output enabled now */
	int steps, spkGain, subGain;                 /* volume steps; current gains */
	int spkAmp, subAmp;                          /* 2.8: where the volume is - the DAC, or (ALC888: the DACs have no
	                                                amplifier, 10.9.5 codec dump of 21 Nov) the mixer after it */
} SubState;
int sub_present(void);                          /* AppleALC's verb client exists (no verbs sent) */
int aud_changed(int who);                       /* 2.8.5: 1 = CoreAudio reported a change since this caller's (0 / 1) last call, 0 none, -1 no listeners */
int aud_out_running(void);                      /* the default output device is playing (no verbs sent) */
void sub_read(SubState *s);
void sub_describe(char *out, size_t n);         /* 2.6: the codec's present state, one line */
int sub_active(void);                           /* 2.6: 1 playing through the subwoofer, 0 not, -1 codec unreadable */
int sub_codec_dump(void);                       /* 2.6: prints every widget (the app's --codec-dump) */
int sub_keep(int on, int trim);                  /* trim in volume steps, -24 .. +24; returns 1 if verbs were sent */
#endif
