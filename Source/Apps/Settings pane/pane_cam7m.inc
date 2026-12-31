/* pane_cam7m.inc (ui-round 7m, 17 Dec 2026): Devices > Camera, the approved Camera mockup, from the webcam thread's
   build/uvc140/CAMERA-SECTION-SPEC.md. The UVC5920G 1.4.0 kext path (UVC5920GCtl, 5920G on 10.6-10.10), read and
   written through the I/O Registry (no root); 7m-b: every other camera and system through cam_direct.h (IOUSBLib by
   vtable slots, cam7_glue.h). The page
   shows only where the camera service is (or in Custom Preview, with a sample camera). The live picture is in
   pane_cam9.inc (c9), on a button because the camera light comes on. The list is read when the page is built and after
   each change: no timers. Values are kept in CameraSaved (a dictionary, pane prefs) for the menu bar app to apply at
   login. Included after pane_dev7m.inc. */
#define CAM7_MAX 20
#ifndef PI_CAMERA
#define PI_CAMERA MON_ICON_DISPLAY                  /* no camera glyph yet: the screen one */
#endif
typedef struct {
	char key[24], label[40], autoFor[24];
	long min, max, step, def, value;
	int settable, disabled, isMode;
	id ctl;
} Cam7Ctl;
static Cam7Ctl gCam7[3][CAM7_MAX];
static int gCam7N[3];
static io_object_t gCam7Svc;
static id gCam7St[3][5];

#include "cam7_glue.h"                           /* 7m-b: the direct UVC path, any camera, any system */
static CamDirect gCam7D;
static int gCam7DTried;
static int cam7Direct(void) {                         /* opened once per pane (the device interface, not the device) */
	if (!gCam7DTried && !gPreview) {
		gCam7DTried = 1;
		camdOpen(&gCam7D);
	}
	return gCam7D.dev != 0;
}
static io_object_t cam7Svc(void) {
	if (!gCam7Svc)
		gCam7Svc = IOServiceGetMatchingService(0, (CFDictionaryRef)IOServiceMatching("UVC5920GCtl"));
	return gCam7Svc;
}
static int cam7Present(void) { return cam7Svc() != 0 || gPreview || cam7Direct(); }
static id cam7Key(id d, const char *k) {                  /* d: an NSDictionary (CFDictionary, toll-free) */
	CFStringRef s = CFStringCreateWithCString(0, k, kCFStringEncodingUTF8);
	id o = s && d ? m1(d, "objectForKey:", (id)s) : 0;
	if (s) CFRelease(s);
	return o;
}
static long cam7N(id d, const char *k, long dflt) {
	id o = cam7Key(d, k);
	return o && responds(o, "longValue") ? mGetLong(o, "longValue") : dflt;
}
static void cam7S(id d, const char *k, char *out, size_t n) {
	id o = cam7Key(d, k);
	const char *u = o && responds(o, "UTF8String") ? ((const char *(*)(id, SEL))objc_msgSend)(o, S("UTF8String")) : 0;
	snprintf(out, n, "%s", u ? u : "");
}
static id cam7Num(long v) { return ((id (*)(id, SEL, long))objc_msgSend)(C("NSNumber"), S("numberWithLong:"), v); }
static int cam7Put(const char *key, id value) {          /* {key: value} to the kext's setProperties */
	CFStringRef k = CFStringCreateWithCString(0, key, kCFStringEncodingUTF8);
	int kr = k && cam7Svc() ? (int)IORegistryEntrySetCFProperty(cam7Svc(), k, (CFTypeRef)value) : -1;
	if (k) CFRelease(k);
	return kr;
}
static id cam7Prop(const char *key) {                    /* +1: the caller releases it */
	CFStringRef k = CFStringCreateWithCString(0, key, kCFStringEncodingUTF8);
	CFTypeRef p = k && cam7Svc() ? IORegistryEntryCreateCFProperty(cam7Svc(), k, 0, 0) : 0;
	if (k) CFRelease(k);
	return (id)p;
}
static void cam7Save(const char *key, long v, int forget) {   /* CameraSaved {key: n}; forget: clear it all */
	CFStringRef app = CFStringCreateWithCString(0, "org.acer5920g.monitor", kCFStringEncodingUTF8);
	CFStringRef nm = CFStringCreateWithCString(0, "CameraSaved", kCFStringEncodingUTF8);
	if (app && nm) {
		id md = m0(C("NSMutableDictionary"), "dictionary");
		CFTypeRef old = forget ? 0 : CFPreferencesCopyAppValue(nm, app);
		if (old && responds((id)old, "objectForKey:"))
			m1(md, "addEntriesFromDictionary:", (id)old);
		if (old) CFRelease(old);
		if (key) {
			CFStringRef k = CFStringCreateWithCString(0, key, kCFStringEncodingUTF8);
			if (k) { m2(md, "setObject:forKey:", cam7Num(v), (id)k); CFRelease(k); }
		}
		CFPreferencesSetAppValue(nm, mGetLong(md, "count") ? (CFTypeRef)md : 0, app);
		CFPreferencesAppSynchronize(app);
	}
	if (app) CFRelease(app);
	if (nm) CFRelease(nm);
}

static void cam7Sample(int m) {                          /* Custom Preview without the camera: the CrystalEye's list */
	static const struct { const char *k, *l, *a; long mn, mx, st, df, v; } s[] = {
		{"Brightness", "Brightness", "", -64, 64, 1, 0, 0}, {"Contrast", "Contrast", "", 0, 64, 1, 32, 32},
		{"Saturation", "Saturation", "", 0, 128, 1, 64, 64}, {"Hue", "Hue", "", -40, 40, 1, 0, 0},
		{"Sharpness", "Sharpness", "", 0, 6, 1, 3, 3}, {"Gamma", "Gamma", "", 72, 500, 1, 100, 100},
		{"WhiteBalanceAuto", "Automatic White Balance", "WhiteBalance", 0, 1, 1, 1, 1},
		{"WhiteBalance", "White Balance", "", 2800, 6500, 1, 4600, 4600},
		{"BacklightComp", "Backlight Compensation", "", 0, 2, 1, 1, 1},
		{"PowerLineFrequency", "Anti-Flicker", "", 0, 2, 1, 1, 1},
		{"AutoExposureMode", "Automatic Exposure", "ExposureTime", 0, 0, 9, 8, 8},
		{"ExposureTime", "Exposure", "", 3, 2047, 1, 156, 156}};
	gCam7N[m] = 0;
	for (unsigned i = 0; i < sizeof(s) / sizeof(s[0]); i++) {
		Cam7Ctl *c = &gCam7[m][gCam7N[m]++];
		memset(c, 0, sizeof(*c));
		snprintf(c->key, sizeof(c->key), "%s", s[i].k);
		snprintf(c->label, sizeof(c->label), "%s", s[i].l);
		snprintf(c->autoFor, sizeof(c->autoFor), "%s", s[i].a);
		c->min = s[i].mn, c->max = s[i].mx, c->step = s[i].st, c->def = s[i].df, c->value = s[i].v;
		c->settable = 1;
		c->isMode = !strcmp(c->key, "AutoExposureMode");
	}
}
static void cam7ReadDirect(int m) {                   /* 7m-b: GET_INFO / MIN / MAX / RES / DEF / CUR per control */
	gCam7N[m] = 0;
	for (int j = 0; j < gCam7D.map.n && gCam7N[m] < CAM7_MAX; j++) {
		int i = gCam7D.map.def[j];
		SInt32 info = 0, mn = 0, mx = 0, res = 1, def = 0, cur = 0;
		int mode = kUvcCtl[i].where == UVC_CT && kUvcCtl[i].sel == 0x02;
		if (camdGet(&gCam7D, i, 0x86, &info) || !(info & 1))
			continue;
		if (!mode && (camdGet(&gCam7D, i, 0x82, &mn) || camdGet(&gCam7D, i, 0x83, &mx)))
			continue;
		camdGet(&gCam7D, i, 0x84, &res);
		camdGet(&gCam7D, i, 0x87, &def);
		camdGet(&gCam7D, i, 0x81, &cur);
		Cam7Ctl *c = &gCam7[m][gCam7N[m]++];
		memset(c, 0, sizeof(*c));
		snprintf(c->key, sizeof(c->key), "%s", kUvcCtl[i].key);
		snprintf(c->label, sizeof(c->label), "%s", kUvcCtl[i].label);
		c->min = mn, c->max = mx, c->step = mode ? res : (res > 0 ? res : 1), c->def = def, c->value = cur;
		c->settable = uvcc_settable((UInt8)info), c->disabled = (info & 4) != 0, c->isMode = mode;
		if (kUvcCtl[i].autoOf != 0xFF)
			for (int k = 0; k < UVCC_DEFS; k++)
				if (kUvcCtl[k].where == kUvcCtl[i].where && kUvcCtl[k].bit == kUvcCtl[i].autoOf)
					snprintf(c->autoFor, sizeof(c->autoFor), "%s", kUvcCtl[k].key);
	}
}
static void cam7Read(int m) {                            /* the camera's own list, never a fixed one */
	if (!cam7Svc()) {
		if (cam7Direct())
			cam7ReadDirect(m);
		else
			cam7Sample(m);
		return;
	}
	cam7Put("Refresh", ((id (*)(id, SEL, BOOL))objc_msgSend)(C("NSNumber"), S("numberWithBool:"), 1));
	id a = cam7Prop("Controls");
	gCam7N[m] = 0;
	long n = a && responds(a, "count") ? mGetLong(a, "count") : 0;
	for (long i = 0; i < n && gCam7N[m] < CAM7_MAX; i++) {
		id d = ((id (*)(id, SEL, unsigned long))objc_msgSend)(a, S("objectAtIndex:"), (unsigned long)i);
		if (!d || !responds(d, "objectForKey:"))
			continue;
		Cam7Ctl *c = &gCam7[m][gCam7N[m]++];
		memset(c, 0, sizeof(*c));
		cam7S(d, "Key", c->key, sizeof(c->key));
		cam7S(d, "Label", c->label, sizeof(c->label));
		cam7S(d, "AutoFor", c->autoFor, sizeof(c->autoFor));
		c->min = cam7N(d, "Min", 0), c->max = cam7N(d, "Max", 0), c->step = cam7N(d, "Step", 1);
		c->def = cam7N(d, "Default", 0), c->value = cam7N(d, "Value", 0);
		c->settable = (int)cam7N(d, "Settable", 1), c->disabled = (int)cam7N(d, "Disabled", 0);
		c->isMode = !strcmp(c->key, "AutoExposureMode");
	}
	if (a) CFRelease((CFTypeRef)a);
}
static int cam7Find(int m, const char *key) {
	for (int i = 0; i < gCam7N[m]; i++)
		if (!strcmp(gCam7[m][i].key, key))
			return i;
	return -1;
}
static int cam7AutoOn(Cam7Ctl *c) { return c->isMode ? c->value != 1 : c->value != 0; }
static void cam7Sync(int m) {                            /* values into the controls; auto on greys what it drives */
	for (int i = 0; i < gCam7N[m]; i++) {
		Cam7Ctl *c = &gCam7[m][i];
		if (!c->ctl)
			continue;
		int grey = !c->settable || c->disabled || gPreview;
		for (int j = 0; j < gCam7N[m]; j++)
			if (gCam7[m][j].autoFor[0] && !strcmp(gCam7[m][j].autoFor, c->key) && cam7AutoOn(&gCam7[m][j]))
				grey = 1;
		if (c->isMode || c->autoFor[0])
			mLong(c->ctl, "setState:", cam7AutoOn(c)); /* sel-ok: a check box or switch from check(), a pop-up or a slider: NSControl setState:/setEnabled: are 10.0 */
		else if (!strcmp(c->key, "PowerLineFrequency"))
			mLong(c->ctl, "selectItemAtIndex:", c->value);
		else
			mDouble(c->ctl, "setDoubleValue:", (double)c->value);
		mBool(c->ctl, "setEnabled:", !grey); /* sel-ok: a check box or switch from check(), a pop-up or a slider: NSControl setState:/setEnabled: are 10.0 */
	}
}
static void cam7Name(char *o, size_t n) {               /* cam32: the USB product name, tidied; "" when there is none */
	char b[64] = "";
	o[0] = 0;
	io_object_t s = camdFind();
	if (!s) return;
	CFStringRef k = CFStringCreateWithCString(0, "USB Product Name", kCFStringEncodingUTF8);
	CFTypeRef p = k ? IORegistryEntryCreateCFProperty(s, k, 0, 0) : 0;
	if (p && CFGetTypeID(p) == CFStringGetTypeID())
		CFStringGetCString((CFStringRef)p, b, sizeof(b), kCFStringEncodingUTF8);
	if (p) CFRelease(p);
	if (k) CFRelease(k);
	IOObjectRelease(s);
	size_t j = 0;
	for (const char *c = b; *c && j + 1 < n; c++) {
		char x = *c == '_' ? ' ' : *c;
		if (x != ' ' || (j && o[j - 1] != ' ')) o[j++] = x;
	}
	while (j && o[j - 1] == ' ') j--;
	o[j] = 0;
}
static void cam7Status(int m) {
	char b[200], name[64] = "", ver[16] = "", mode[160] = "";
	id st = cam7Prop("Status");
	cam7S(st, "Name", name, sizeof(name));
	cam7S(st, "Version", ver, sizeof(ver));
	cam7S(st, "Mode", mode, sizeof(mode));
	long run = cam7N(st, "Streaming", 0), w = cam7N(st, "Width", 0), h = cam7N(st, "Height", 0);
	long af = cam7N(st, "AppFpsX100", 0), cf = cam7N(st, "CameraFpsX100", 0), alt = cam7N(st, "Alt", 0), ab = cam7N(st, "AltBytes", 0);
	if (st) CFRelease((CFTypeRef)st);
	if (!gPreview) {                                   /* cam32: the camera's own name, whoever made the laptop */
		char u[64];
		cam7Name(u, sizeof(u));
		if (u[0]) snprintf(name, sizeof(name), "%s", u);
	} else if (!cam7Svc())                             /* Custom Preview's sample */
		snprintf(name, sizeof(name), "%s", mon_lap_is_acer(gSys.lap) ? "Acer CrystalEye webcam" : "Built-in camera"), snprintf(ver, sizeof(ver), "1.4.0"), w = 640, h = 480, af = 3000, cf = 1500, ab = 1600, alt = 4;
	if (gCam7St[m][0]) setStr(gCam7St[m][0], "setStringValue:", name[0] ? name : "Camera");
	if (!cam7Svc() && cam7Direct()) {                  /* 7m-b: the system's own driver: no status from it */
		if (gCam7St[m][1]) setStr(gCam7St[m][1], "setStringValue:", m == 2 ? "System driver" : "");
		if (gCam7St[m][2]) setStr(gCam7St[m][2], "setStringValue:", "Settings go to the camera itself");
		if (gCam7St[m][3]) setStr(gCam7St[m][3], "setStringValue:", "");
		if (gCam7St[m][4]) setStr(gCam7St[m][4], "setStringValue:", "Direct USB requests (UVC 1.0 controls)");
		return;
	}
	if (gCam7St[m][1]) setStr(gCam7St[m][1], "setStringValue:", run ? "In use" : "Not in use");
	snprintf(b, sizeof(b), "Driver UVC5920G %s", ver[0] ? ver : DASH);
	if (gCam7St[m][2]) setStr(gCam7St[m][2], "setStringValue:", b);
	if (w > 0 && h > 0) {
		snprintf(b, sizeof(b), "%ld \xC3\x97 %ld at %ld fps", w, h, (af + 50) / 100);
		if (cf > 0 && (cf + 50) / 100 != (af + 50) / 100) {
			size_t l = strlen(b);
			snprintf(b + l, sizeof(b) - l, " (camera sends %ld)", (cf + 50) / 100);
		}
	} else
		snprintf(b, sizeof(b), "%s", run ? DASH : "Shown while an app uses the camera");
	if (gCam7St[m][3]) setStr(gCam7St[m][3], "setStringValue:", b);
	if (gCam7St[m][4]) {
		snprintf(b, sizeof(b), "%ld bytes per microframe (setting %ld)%s%s", ab, alt, mode[0] ? MID : "", mode);
		setStr(gCam7St[m][4], "setStringValue:", b);
	}
}
static void cam7Row(id self, SEL _cmd, id sender) {
	(void)self; (void)_cmd;
	if (!sender || !responds(sender, "tag") || gPreview)
		return;
	int m = (int)(gU - gUIs), i = (int)mGetLong(sender, "tag");
	if (i < 0 || i >= gCam7N[m])
		return;
	Cam7Ctl *c = &gCam7[m][i];
	long v;
	if (c->isMode)                                    /* on: aperture priority (8) if the camera has it, else auto (2) */
		v = responds(sender, "state") && mGetLong(sender, "state") ? (c->step & 8 ? 8 : 2) : 1;
	else if (c->autoFor[0])
		v = responds(sender, "state") && mGetLong(sender, "state") != 0;
	else if (!strcmp(c->key, "PowerLineFrequency"))
		v = responds(sender, "indexOfSelectedItem") ? mGetLong(sender, "indexOfSelectedItem") : c->value;
	else
		v = (long)(mGetDouble(sender, "doubleValue") + (mGetDouble(sender, "doubleValue") < 0 ? -0.5 : 0.5));
	id d = m2(C("NSDictionary"), "dictionaryWithObject:forKey:", cam7Num(v), m0(C("NSString"), "string"));
	CFStringRef k = CFStringCreateWithCString(0, c->key, kCFStringEncodingUTF8);
	if (k) d = m2(C("NSDictionary"), "dictionaryWithObject:forKey:", cam7Num(v), (id)k);
	int kr = !k ? -1 : cam7Svc() ? cam7Put("Set", d) : camdSet(&gCam7D, c->key, (SInt32)v);   /* 7m-b: direct path */
	if (k) CFRelease(k);
	if (kr == 0)
		cam7Save(c->key, v, 0);
	else
		note("The camera didn\xE2\x80\x99t take that setting.");
	cam7Read(m);
	cam7Sync(m);
}
static void cam7Reset(id self, SEL _cmd, id sender) {
	(void)self; (void)_cmd; (void)sender;
	if (gPreview)
		return;
	int m = (int)(gU - gUIs);
	if (cam7Svc())
		cam7Put("Defaults", ((id (*)(id, SEL, BOOL))objc_msgSend)(C("NSNumber"), S("numberWithBool:"), 1));
	else                                               /* 7m-b: direct path: each control's own default */
		for (int i = 0; i < gCam7N[m]; i++)
			if (gCam7[m][i].settable)
				camdSet(&gCam7D, gCam7[m][i].key, (SInt32)gCam7[m][i].def);
	cam7Save(0, 0, 1);
	cam7Read(m);
	cam7Sync(m);
	note("Camera settings back to the camera\xE2\x80\x99s own defaults.");
}
static void cam7Booth(id self, SEL _cmd, id sender) {
	(void)self; (void)_cmd; (void)sender;
	if (!openAppId("com.apple.PhotoBooth") && !openAppPath("/Applications/Photo Booth.app"))
		note("Photo Booth isn\xE2\x80\x99t on this system.");
}
static void cam7Copy(id self, SEL _cmd, id sender) {     /* Debug view: status and controls as text, for logs */
	(void)self; (void)_cmd; (void)sender;
	int m = (int)(gU - gUIs);
	static char t[4000];
	snprintf(t, sizeof(t), "Camera report\n");
	for (int k = 0; k < 5; k++)
		if (gCam7St[m][k]) {
			id s = m0(gCam7St[m][k], "stringValue");
			const char *u = s ? ((const char *(*)(id, SEL))objc_msgSend)(s, S("UTF8String")) : 0;
			size_t l = strlen(t);
			snprintf(t + l, sizeof(t) - l, "%s\n", u ? u : "");
		}
	for (int i = 0; i < gCam7N[m]; i++) {
		Cam7Ctl *c = &gCam7[m][i];
		size_t l = strlen(t);
		snprintf(t + l, sizeof(t) - l, "%s = %ld (min %ld, max %ld, step %ld, default %ld%s%s)\n", c->key, c->value, c->min, c->max,
			c->step, c->def, c->settable ? "" : ", read only", c->disabled ? ", set automatically" : "");
	}
	CFStringRef s = CFStringCreateWithCString(0, t, kCFStringEncodingUTF8);
	CFStringRef ty = CFStringCreateWithCString(0, "NSStringPboardType", kCFStringEncodingUTF8);
	id pb = m0(C("NSPasteboard"), "generalPasteboard");
	if (s && ty && pb) {
		m2(pb, "declareTypes:owner:", m1(C("NSArray"), "arrayWithObject:", (id)ty), 0);
		m2(pb, "setString:forType:", (id)s, (id)ty);
		note("Camera report copied.");
	}
	if (s) CFRelease(s);
	if (ty) CFRelease(ty);
}

static CGFloat cam7Ctl(id v, int m, int i, CGFloat x, CGFloat y) {   /* one control row; returns the next y */
	Cam7Ctl *c = &gCam7[m][i];
	char tip[200];
	if (c->isMode || c->autoFor[0]) {
		if (c->isMode && !(c->step & 1))              /* no manual exposure: nothing to switch */
			return y;
		c->ctl = keep(check(v, R(x - 2, y + 2, COL_W, 18), c->label, "cam7Row:", i));
		setStr(c->ctl, "setToolTip:", "On: the camera sets it itself, and the slider below is greyed.");
		return y + 26;
	}
	int two = strlen(c->label) > 16;                 /* a long name (Backlight Compensation): its own line above */
	label(v, R(x - 2, y + 3, two ? COL_W : 112, 17), c->label, 12.0, 0, uiTextColor(), 0);
	if (two)
		y += 20;
	if (!strcmp(c->key, "PowerLineFrequency")) {
		static const char *pl[3] = {"Off", "50 Hz", "60 Hz"};
		int n = c->max >= 2 ? 3 : (int)c->max + 1;
		c->ctl = keep(popup(v, R(x + 112, y, COL_W - 110, 24), pl, n < 1 ? 1 : n, "cam7Row:", i));
		setStr(c->ctl, "setToolTip:", "Stops lights flickering in the picture: 50 Hz in Australia and Europe, 60 Hz in America.");
		return y + 28;
	}
	c->ctl = slider(v, R(x + 112, y + 2, COL_W - 116, 20), (double)c->min, (double)c->max, "cam7Row:", i, 1);
	mBool(c->ctl, "setContinuous:", 0);              /* sent when the knob is let go */
	static const char *const help[][2] = {           /* r1 */
		{"Brightness", "Makes the picture lighter or darker."},
		{"Contrast", "The difference between light and dark."},
		{"Saturation", "How strong the colours are."},
		{"Hue", "Shifts every colour. Leave it unless skin looks wrong."},
		{"Sharpness", "How crisp edges look."},
		{"Gamma", "Lightens or darkens the middle tones."},
		{"WhiteBalance", "Warmer or cooler colours."},
		{"BacklightComp", "Brightens your face when a window or lamp is behind you."},
		{"Gain", "Brightens a dark picture, with more grain."},
		{"ExposureTime", "Higher is brighter but blurs movement."},
		{"Focus", "Sets the lens by hand."},
		{"Zoom", "Sets the lens by hand."},
		{"AutoExposurePriority", "Lets the camera take fewer pictures a second in dim light, so they stay bright."},
	};
	const char *what = "One of the camera\xE2\x80\x99s own picture settings.";
	char def[40] = "";
	for (int k = 0; k < (int)(sizeof(help) / sizeof(help[0])); k++)
		if (!strcmp(c->key, help[k][0]))
			what = help[k][1];
	if (m == 2)
		snprintf(def, sizeof(def), " Default: %ld.", c->def);
	snprintf(tip, sizeof(tip), "%s%s%s", what, def, c->disabled ? " Set automatically just now." : !c->settable ? " Read only." : "");
	setStr(c->ctl, "setToolTip:", tip);
	return y + 26;
}
#include "pane_cam9.inc"
static void tabCamera(id v) {
	int m = (int)(gU - gUIs);
	CGFloat y = section(v, COL_L, 6, "Camera", PI_CAMERA);
	for (int k = 0; k < 5; k++)
		gCam7St[m][k] = 0;
	gCam7St[m][0] = keep(label(v, R(COL_L - 2, y, COL_W, 17), "", 13.0, 1, uiTextColor(), 0));
	setStr(gCam7St[m][0], "setToolTip:", "The camera this page controls.");
	y += 20;
	if (DBG || cam7Svc() || !cam7Direct()) {          /* r1: only the camera's own driver says if it is in use */
		gCam7St[m][1] = keep(label(v, R(COL_L - 2, y, COL_W, 16), "", 11.0, 0, uiSecondaryColor(), 0));
		setStr(gCam7St[m][1], "setToolTip:", "Whether an app is using the camera right now.");
		y += 18;
	}
	if (DBG) {                                       /* r1: driver, picture size and rate: Debug View's */
		gCam7St[m][2] = keep(label(v, R(COL_L - 2, y, COL_W, 16), "", 11.0, 0, uiSecondaryColor(), 0));
		setStr(gCam7St[m][2], "setToolTip:", "The camera driver and its version.");
		y += 18;
		gCam7St[m][3] = keep(label(v, R(COL_L - 2, y, COL_W, 16), "", 11.0, 0, uiSecondaryColor(), 0));
		setStr(gCam7St[m][3], "setToolTip:", "The picture size and frame rate in use, and what the camera really sends.");
		y += 18;
		gCam7St[m][4] = keep(wrapped(v, R(COL_L - 2, y, COL_W + 4, 32), DASH));
		setStr(gCam7St[m][4], "setToolTip:", "USB transfer details of the running picture.");
		y += 34;
	}
	y += 6;
	cam7Read(m);
	int more = 30 + cam9Rows(m) > 440;               /* c9: a second column of settings: a lower screen, no note */
	y = cam9Card(v, m, y, more);
	gCam9Btn[m] = keep(button(v, R(COL_L - 6, y, 146, 28), "Start Preview", "cam9Toggle:", 0));
	setStr(gCam9Btn[m], "setToolTip:", CAM9_TIP);
	setStr(button(v, R(COL_L + 136, y, COL_W - 130, 28), "Open Photo Booth", "cam7Booth:", 0), "setToolTip:",
		"Shows the camera\xE2\x80\x99s picture in its own window.");
	y += 32;
	setStr(button(v, R(COL_L - 6, y, COL_W + 12, 28), "Reset to Defaults", "cam7Reset:", 0), "setToolTip:",
		"Every picture setting back to the camera\xE2\x80\x99s own default.");
	y += 32;
	if (DBG) {
		setStr(button(v, R(COL_L - 6, y, 190, 28), "Copy Camera Report", "cam7Copy:", 0), "setToolTip:",
			"Copies the status lines and every control\xE2\x80\x99s value and range, for a log.");
		y += 32;
	}
	if (!more)
		wrapped(v, R(COL_L - 2, y + 2, COL_W + 4, 46), "These settings apply in every app that uses the camera.");
	y += more ? 0 : 50;
	endCard(v, y);
	CGFloat yr = section(v, COL_R, 6, "Picture", PI_CAMERA), yl = y + 10, x = COL_R;
	int left = 0;
	for (int i = 0; i < gCam7N[m]; i++) {
		if (!left && yr > 440) {                       /* the rest under the Camera card */
			endCard(v, yr + 2);
			left = 1, x = COL_L;
			yr = section(v, COL_L, yl, "More Picture", PI_CAMERA);
		}
		yr = cam7Ctl(v, m, i, x, yr);
	}
	endCard(v, yr + 2);
	cam7Status(m);
	cam7Sync(m);
}
