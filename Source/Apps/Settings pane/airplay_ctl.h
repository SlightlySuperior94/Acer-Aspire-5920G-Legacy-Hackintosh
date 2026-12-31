/* airplay_ctl.h - on, off and status of "AirPlay Speaker" (tools/airplay) for the AspireSMC pane.
   Plain C, i386 and x86_64, nothing newer than 10.4 is called. No polling and no process left behind:
   ap_status() reads one small file and asks for one process number, so call it only while the tab is on screen.

     char exe[1024];
     if (ap_offered(pane_bundle_path, exe, sizeof exe))  -> show the AirPlay tab
     ap_is_on()                                          -> the switch
     ap_start(exe, &set) / ap_stop()                     -> 0 = done; also call ap_start after Name, Output or Buffer changed
     ap_status(&st)                                      -> the Status card */
#ifndef AIRPLAY_CTL_H
#define AIRPLAY_CTL_H
#ifndef MON_SYS_H /* the pane brings its own declarations: include mon_sys.h first there */
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#define AP_ERRNO errno
#else
extern int open(const char *, int, ...), close(int), dup2(int, int), fork(void), waitpid(int, int *, int), kill(int, int);
extern int execl(const char *, const char *, ...), access(const char *, int), unlink(const char *), rename(const char *, const char *);
extern int chmod(const char *, unsigned short), mkdir(const char *, unsigned short), atoi(const char *);
extern void _exit(int) __attribute__((noreturn));
extern int fputc(int, FILE *), fputs(const char *, FILE *), fprintf(FILE *, const char *, ...), ferror(FILE *), fclose(FILE *);
extern char *fgets(char *, int, FILE *);
extern int *__error(void);
#define AP_ERRNO (*__error())
#ifndef O_WRONLY
#define O_WRONLY 1
#endif
#ifndef O_RDWR
#define O_RDWR 2
#endif
#ifndef O_CREAT
#define O_CREAT 0x200
#endif
#ifndef O_TRUNC
#define O_TRUNC 0x400
#endif
#ifndef EINTR
#define EINTR 4
#endif
#ifndef ESRCH
#define ESRCH 3
#endif
#endif

#define AP_LABEL "org.acer5920g.airplay"
#define AP_APP "Contents/Resources/AirPlay Speaker.app/Contents/MacOS/AirPlaySpeaker"
#define AP_LOG "AirPlay Speaker.log" /* in ~/Library/Logs */
#define AP_WARNING "Anyone on your network can play sound through this laptop. There is no password."

enum { AP_FAST, AP_BALANCED, AP_QUALITY, AP_STABLE }; /* Buffer: Fast, Balanced (default), Quality, Stable */
static const int apBufferMs[4] = {150, 350, 550, 1500};

typedef struct {
	char name[256]; /* UTF-8; "" = the computer's name. Cut to 50 bytes here */
	char uid[256];  /* CoreAudio device UID; "" = the system's output (default). A missing device falls back to it */
	int buffer;     /* AP_FAST ... AP_STABLE */
} ApSet;

enum { AP_OFF, AP_STARTING, AP_WAITING, AP_PLAYING, AP_FAULT };
typedef struct {
	int state;
	char name[128]; /* what to choose on the iPhone; "" until it is on the network */
	int fallback;   /* 1 = the chosen output is not there: the system's output is used instead */
	char since[32]; /* "2026-12-30 21:04:05" when playing or stopped last, else "" */
} ApStatus;

static int apPath(char *out, size_t n, const char *tail) {
	const char *h = getenv("HOME");
	return h && *h == '/' && snprintf(out, n, "%s/Library/%s", h, tail) < (int)n;
}
static int apPlist(char *out, size_t n) { return apPath(out, n, "LaunchAgents/" AP_LABEL ".plist"); }
static int apLog(char *out, size_t n) { return apPath(out, n, "Logs/" AP_LOG); }

/* 10.6.8 with a 64-bit processor (the 32-bit kernel is fine) and the helper in this pane. Proven on 10.6.8 only:
   raise the 10 here once it has played on a later system */
static int ap_offered(const char *bundle, char *exe, size_t n) {
	char rel[32] = "";
	int maj = 0, min = 0, x64 = 0;
	size_t l = sizeof(rel) - 1, k = sizeof(x64);
	if (sysctlbyname("kern.osrelease", rel, &l, 0, 0) != 0 || sscanf(rel, "%d.%d", &maj, &min) != 2 || maj != 10 || min < 8)
		return 0;
	if (sysctlbyname("hw.optional.x86_64", &x64, &k, 0, 0) != 0 || !x64)
		return 0;
	return snprintf(exe, n, "%s/" AP_APP, bundle) < (int)n && access(exe, 1) == 0;
}
static int ap_is_on(void) {
	char p[1024];
	return apPlist(p, sizeof(p)) && access(p, 0) == 0;
}

static int apLaunchctl(const char *verb, const char *plist) {
	int c = fork();
	if (c == 0) {
		int fd = open("/dev/null", O_RDWR);
		if (fd >= 0) dup2(fd, 0), dup2(fd, 1), dup2(fd, 2);
		execl("/bin/launchctl", "launchctl", verb, "-S", "Aqua", plist, (char *)0);
		_exit(127);
	}
	int st = -1;
	if (c < 0)
		return -1;
	while (waitpid(c, &st, 0) < 0)
		if (AP_ERRNO != EINTR)
			return -1;
	return (st & 0177) == 0 ? (st >> 8) & 0xff : -1; /* WIFEXITED, WEXITSTATUS */
}
static void apEsc(FILE *f, const char *s) {
	for (; *s; s++)
		if (*s == '&') fputs("&amp;", f);
		else if (*s == '<') fputs("&lt;", f);
		else if (*s == '>') fputs("&gt;", f);
		else if ((unsigned char)*s >= 32) fputc(*s, f); /* a control character would make the plist unreadable */
}
static int apWrite(const char *p, const char *exe, const ApSet *s) {
	char tmp[1040], log[1024], name[256];
	int b = s->buffer < AP_FAST || s->buffer > AP_STABLE ? AP_BALANCED : s->buffer;
	size_t n;
	if (!apLog(log, sizeof(log)))
		return -1;
	snprintf(name, sizeof(name), "%s", s->name);
	if ((n = strlen(name)) > 50) { /* never half a character */
		for (n = 50; n && (name[n] & 0xC0) == 0x80; n--) ;
		name[n] = 0;
	}
	snprintf(tmp, sizeof(tmp), "%s.new", p);
	FILE *f = fopen(tmp, "w");
	if (!f)
		return -1;
	fputs("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
		"<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
		"<plist version=\"1.0\">\n<dict>\n\t<key>Label</key>\n\t<string>" AP_LABEL "</string>\n"
		"\t<key>ProgramArguments</key>\n\t<array>\n\t\t<string>", f);
	apEsc(f, exe);
	fputs("</string>\n", f);
	if (name[0]) {
		fputs("\t\t<string>-a</string>\n\t\t<string>", f);
		apEsc(f, name);
		fputs("</string>\n\t\t<string>-p</string>\n\t\t<string>5000</string>\n\t\t<string>-v</string>\n", f);
	}
	fputs("\t</array>\n\t<key>EnvironmentVariables</key>\n\t<dict>\n\t\t<key>SNOW_UID</key>\n\t\t<string>", f);
	apEsc(f, s->uid);
	fprintf(f, "</string>\n\t\t<key>SNOW_PROFILE</key>\n\t\t<string>%d</string>\n"
		"\t\t<key>SNOW_BUFFER</key>\n\t\t<string>%d</string>\n\t</dict>\n"
		"\t<key>RunAtLoad</key>\n\t<true/>\n\t<key>LimitLoadToSessionType</key>\n\t<string>Aqua</string>\n"
		"\t<key>StandardErrorPath</key>\n\t<string>", b, apBufferMs[b]);
	apEsc(f, log);
	fputs("</string>\n</dict>\n</plist>\n", f);
	int bad = ferror(f);
	bad |= fclose(f) != 0; /* a full disk shows here */
	if (bad || chmod(tmp, 0644) != 0 || rename(tmp, p) != 0) {
		unlink(tmp);
		return -1;
	}
	return 0;
}
static int ap_stop(void) {
	char p[1024];
	if (!apPlist(p, sizeof(p)))
		return -1;
	if (access(p, 0) != 0)
		return 0;
	apLaunchctl("unload", p);
	return unlink(p);
}
static int ap_start(const char *exe, const ApSet *s) {
	char p[1024], d[1024], log[1024];
	int fd;
	if (!apPlist(p, sizeof(p)) || !apLog(log, sizeof(log)) || ap_stop() != 0)
		return -1;
	if (apPath(d, sizeof(d), "LaunchAgents")) mkdir(d, 0755);
	if (apPath(d, sizeof(d), "Logs")) mkdir(d, 0700);
	if ((fd = open(log, O_WRONLY | O_CREAT | O_TRUNC, 0644)) >= 0) /* only this start counts for ap_status() */
		close(fd);
	if (apWrite(p, exe, s) != 0)
		return -1;
	if (apLaunchctl("load", p) == 0)
		return 0;
	unlink(p);
	return -1;
}

static void apCopy(char *out, size_t n, const char *from) { /* up to the end of the line */
	size_t i = 0;
	while (i + 1 < n && from[i] && from[i] != '\n') out[i] = from[i], i++;
	out[i] = 0;
}
static void ap_status(ApStatus *st) {
	char p[1024], line[1024], *q, *r;
	int pid = 0, up = 0, play = 0;
	memset(st, 0, sizeof(*st));
	if (!ap_is_on())
		return;
	st->state = AP_STARTING;
	FILE *f = apLog(p, sizeof(p)) ? fopen(p, "r") : 0;
	if (!f)
		return;
	while (fgets(line, sizeof(line), f)) {
		if (!(q = strstr(line, "SnowAir: ")))
			continue;
		q += 9;
		if (!strncmp(q, "AirPlay Speaker 1", 17) && (r = strstr(q, ", process "))) { /* a new start: what stood before is over */
			int now = atoi(r + 10);
			if (now != pid) up = play = st->fallback = 0, st->name[0] = st->since[0] = 0;
			pid = now;
		} else if (!strncmp(q, "on the network as \"", 19)) {
			r = strchr(q + 19, '@'); /* "0016CB000000@NAME" */
			apCopy(st->name, sizeof(st->name), r ? r + 1 : q + 19);
			if ((r = strrchr(st->name, '"'))) *r = 0; /* the last one: a computer's name may hold others */
			up = 1;
		} else if (!strncmp(q, "selected output unavailable", 27)) st->fallback = 1;
		else if (!strncmp(q, "AirPlay playing ", 16)) play = 1, apCopy(st->since, sizeof(st->since), q + 16);
		else if (!strncmp(q, "AirPlay stopped ", 16)) play = 0, apCopy(st->since, sizeof(st->since), q + 16);
	}
	fclose(f);
	if (pid && kill(pid, 0) != 0 && AP_ERRNO == ESRCH)
		st->state = AP_FAULT; /* it quit: the reason is in the log (Show Log) */
	else if (pid)
		st->state = play ? AP_PLAYING : up ? AP_WAITING : AP_STARTING;
}
#endif
