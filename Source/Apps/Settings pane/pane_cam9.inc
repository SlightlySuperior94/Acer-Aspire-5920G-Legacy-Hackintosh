/* pane_cam9.inc (c9, 23 Dec 2026; on request): Devices > Camera, the live picture. Up to 10.13 cam_preview.h draws in the pane (no camera permission there).
   10.14 on Contents/Helpers/Camera Preview.app asks macOS in its own name and sends the pictures (cam_feed.h).
   Starts only with Start Preview; stops when the page, tab, pane or window can't be seen, when the display sleeps, on a
   user switch and after two minutes. Included by pane_cam7m.inc. */
#define CAMP_HAVE_DECLS
extern void *dlopen(const char *, int);
#include "../common/cam_preview.h"
#ifdef __LP64__
extern CFDataRef CFDataCreate(CFAllocatorRef, const UInt8 *, CFIndex);
#include "../common/cam_feed.h"
#endif
#ifdef __arm64__
#define CAM9_CENTRE 1                                 /* NSTextAlignmentCenter */
#else
#define CAM9_CENTRE 2
#endif
static id gCam9Box[3], gCam9Btn[3], gCam9Msg[3];
static CamPreview gCam9P;
static int gCam9M = -1, gCam9Off[3];                 /* the page it runs on; Off: its button opens Privacy settings */
static double gCam9T;
#define CAM9_TIP "Shows what the camera sees, mirrored. The camera light is on while it runs."   /* r1 */

static void cam9Say(int m, const char *t) {
	setStr(gCam9Msg[m], "setStringValue:", t);
	hide(gCam9Msg[m], !t[0]);
}
static void cam9End(const char *t) {
	int m = gCam9M;
	if (m < 0)
		return;
	gCam9M = -1;
	if (gCam9P.kind)
		camPreviewStop(&gCam9P);
#ifdef __LP64__
	camFeedStop();
#endif
	setStr(gCam9Btn[m], "setTitle:", gCam9Off[m] ? "Privacy Settings\xE2\x80\xA6" : "Start Preview");
	setStr(gCam9Btn[m], "setToolTip:", gCam9Off[m] ? "Opens Privacy settings, where Camera Preview can be allowed to use the camera." : CAM9_TIP);
	cam9Say(m, t);
}
static void cam9Stop(void) { cam9End(""); }
static void cam9Watch(void) {                          /* refresh(): it can't be seen any more, or two minutes are over */
	if (gCam9M < 0)
		return;
	id b = gCam9Box[gCam9M];
	int gone = !b || !m0(b, "window");
	for (id v = b; v && !gone; v = m0(v, "superview"))   /* isHiddenOrHasHiddenAncestor is 10.5 */
		gone = ((BOOL (*)(id, SEL))objc_msgSend)(v, S("isHidden"));   /* sel-ok: views only, NSView isHidden 10.3 */
	if (gone)
		cam9Stop();
	else if (gCam9P.kind && CFAbsoluteTimeGetCurrent() - gCam9T > 120.0)
		cam9End("Paused after two minutes.");
}
#ifdef __LP64__
static int gCam9Live;                                  /* pictures have come since the button was pressed */
static void cam9Feed(int st) {                         /* cam_feed.h, main thread */
	int m = gCam9M;
	if (m < 0)
		return;
	if (st == CAMF_LIVE) {
		gCam9Live = 1;
		cam9Say(m, "");
	}
	else if (st == CAMF_ASKING)
		cam9Say(m, "macOS is asking if Camera Preview may use the camera.");
	else {
		gCam9Off[m] = st == CAMF_OFF;
		cam9End(st == CAMF_OFF ? "Camera Preview isn\xE2\x80\x99t allowed to use the camera. Turn it on in the Privacy settings." :
			st == CAMF_LIMITED ? "The camera isn\xE2\x80\x99t allowed on this account." :
			st == CAMF_NONE ? "No camera found." : st == CAMF_PAUSED ? "Paused after two minutes." :
			gCam9Live ? "The preview stopped." : "The preview couldn\xE2\x80\x99t start. Photo Booth shows the camera too.");
	}
}
static int cam9Helper(id self, char *p, unsigned long n) {
	id b = m0(m0(self, "bundle"), "bundlePath");
	if (!b || n < 64 || !CFStringGetCString((CFStringRef)b, p, (CFIndex)n - 48, kCFStringEncodingUTF8))
		return 0;
	snprintf(p + strlen(p), 48, "/Contents/Helpers/Camera Preview.app");
	return access(p, 0) == 0;
}
#endif
static void cam9Toggle(id self, SEL _cmd, id sender) {
	(void)_cmd;
	int m = (int)(gU - gUIs), r;
	if (gPreview || !gCam9Box[m])
		return;
	if (gCam9M >= 0) {
		cam9Stop();
		return;
	}
	if (gCam9Off[m]) {
		gCam9Off[m] = 0;
		setStr(gCam9Btn[m], "setTitle:", "Start Preview");
		setStr(gCam9Btn[m], "setToolTip:", CAM9_TIP);
		if (liveDarwin() < 22 || !openUrlStr("x-apple.systempreferences:com.apple.settings.PrivacySecurity.extension?Privacy_Camera"))
			openUrlStr("x-apple.systempreferences:com.apple.preference.security?Privacy_Camera");
		return;
	}
	NSRect f = ui_rect(gCam9Box[m], "frame");
	gCam9M = m;
	gCam9T = CFAbsoluteTimeGetCurrent();
	setStr(gCam9Btn[m], "setTitle:", "Stop Preview");
	if (liveDarwin() < 18) {
		r = camPreviewStart(&gCam9P, gCam9Box[m], f.size.width, f.size.height, 1);
		if (r != CAMP_OK)
			cam9End(r == CAMP_NO_CAMERA ? "No camera found." : "The preview couldn\xE2\x80\x99t start. Photo Booth shows the camera too.");
		else
			cam9Say(m, "");
		return;
	}
	r = 0;
#ifdef __LP64__
	char p[1200];
	gCam9Live = 0;
	r = cam9Helper(self, p, sizeof(p)) && camFeedStart(p, gCam9Box[m], f.size.width, f.size.height, cam9Feed);
#endif
	if (r)
		cam9Say(m, "Starting\xE2\x80\xA6");
	else
		cam9End("The preview couldn\xE2\x80\x99t start. Photo Booth shows the camera too.");
}
static CGFloat cam9Rows(int m) {                       /* the height every control needs, as cam7Ctl lays them out */
	CGFloat h = 0;
	for (int i = 0; i < gCam7N[m]; i++) {
		Cam7Ctl *c = &gCam7[m][i];
		if (c->isMode && !(c->step & 1))
			continue;
		h += !strcmp(c->key, "PowerLineFrequency") ? 28 : 26;
		if (!c->isMode && !c->autoFor[0] && strlen(c->label) > 16)
			h += 20;
	}
	return h;
}
static CGFloat cam9Card(id v, int m, CGFloat y, int small) {   /* the black screen with its message; returns the next y */
	CGFloat ph = small ? 96 : (CGFloat)(int)(COL_W * 9 / 16);
	NSRect r = R(COL_L - 2, y, COL_W + 4, ph);
	id bk = mRect(m0(C("NSBox"), "alloc"), "initWithFrame:", r);
	if (responds(bk, "setFillColor:")) {               /* 10.5 */
		mLong(bk, "setBoxType:", 4);
		mLong(bk, "setTitlePosition:", 0);
		mLong(bk, "setBorderType:", 0);
		m1(bk, "setFillColor:", m0(C("NSColor"), "blackColor"));
		if (responds(bk, "setCornerRadius:")) mFloat(bk, "setCornerRadius:", 4.0);
		m1(v, "addSubview:", bk);
	} else {
		id t = label(v, r, "", 11.0, 0, m0(C("NSColor"), "blackColor"), 0);
		mBool(t, "setDrawsBackground:", 1);
		m1(t, "setBackgroundColor:", m0(C("NSColor"), "blackColor"));
	}
	m0(bk, "release");
	gCam9Off[m] = 0;
	gCam9Box[m] = keep(flipView(r));
	m1(v, "addSubview:", gCam9Box[m]);
	m0(gCam9Box[m], "release");
	gCam9Msg[m] = keep(wrapped(v, R(COL_L + 10, y + ph / 2 - 22, COL_W - 20, 44), ""));
	m1(gCam9Msg[m], "setTextColor:", m0(C("NSColor"), "whiteColor"));
	mLong(gCam9Msg[m], "setAlignment:", CAM9_CENTRE);
	hide(gCam9Msg[m], 1);
	return y + ph + 6;
}
