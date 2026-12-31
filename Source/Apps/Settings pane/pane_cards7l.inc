/* ---- ui7l devopts-5 (build/coordination/device-options.md, UI / script contract): Devices > Cards ----
   The cards picked when the EFI was installed, from NVRAM 7C436110-AB2A-4BBB-A880-FE41995C9F82:acer5920g-devices
   ("slot=opt ..."), one row each, and Change… beside each: it opens Install Acer EFI with that slot's pop-up in front
   (OpenDevices = when, OpenDevicesSlot = the slot's number, read by the app when it becomes active, as OpenOtherSetup).
   Read when the page is built: one nvram call, no timer. */
static const char *const kCdSlot[8][2] = {{"wifi", "Wi-Fi"}, {"bt", "Bluetooth"}, {"lan", "Ethernet"}, {"wwan", "Mobile broadband"},
	{"tv", "TV tuner"}, {"cpu", "Processor"}, {"gpu", "Graphics card"}, {"modem", "Modem"}};
static void cdWords(const char *o, char *b, size_t n) {   /* "bcm4312-native" -> "bcm4312 native" */
	size_t k = 0;
	for (; *o && k + 1 < n; o++)
		b[k++] = *o == '-' || *o == '_' ? ' ' : *o;
	b[k] = 0;
}
static void cdSlotPref(long s) {                     /* c9: Install Acer EFI opens at this slot; also for a pick without drivers */
	CFStringRef app = CFStringCreateWithCString(0, "org.acer5920g.installer", kCFStringEncodingUTF8);
	CFStringRef k1 = CFStringCreateWithCString(0, "OpenDevices", kCFStringEncodingUTF8);
	CFStringRef k2 = CFStringCreateWithCString(0, "OpenDevicesSlot", kCFStringEncodingUTF8);
	long long v = (long long)CFAbsoluteTimeGetCurrent(), sl = s;
	CFNumberRef n1 = CFNumberCreate(0, kCFNumberSInt64Type, &v), n2 = CFNumberCreate(0, kCFNumberSInt64Type, &sl);
	if (app && k1 && k2 && n1 && n2) {
		CFPreferencesSetAppValue(k1, n1, app);
		CFPreferencesSetAppValue(k2, n2, app);
		CFPreferencesAppSynchronize(app);
	}
	if (n1) CFRelease(n1);
	if (n2) CFRelease(n2);
	if (k1) CFRelease(k1);
	if (k2) CFRelease(k2);
	if (app) CFRelease(app);
}
static void cdChange(id self, SEL _cmd, id sender) {
	int maj = 0, min = 0;
	cdSlotPref(mGetLong(sender, "tag"));
	osVer(&maj, &min);
	if (openWindowApp(appPath(EFI_APP, "Install Acer EFI.app"), "InstallAcerEFI", maj, min))
		done("Install Acer EFI opened at this card. Pick another one there, then Install.");   /* r1: one short line */
	else
		done("Install Acer EFI is not on this system yet: open it from the EFI download.");
}
static void tabCardsOld(id v) {                       /* no devices.txt or devopt.awk on this system, or a preview */
	char val[600] = "";
	mon_nvram_str("acer5920g-devices", val, sizeof(val));   /* ui7m-c: IODeviceTree:/options, no nvram process at open */
	for (char *z = val; *z; z++)
		if (*z == '\n' || *z == '\r')
			*z = 0;
	CGFloat y = section(v, COL_L, 6, "Cards Picked at Install", MON_ICON_PLUG);
	int rows = 0;
	for (char *p = val; *p && rows < 8; ) {        /* "slot=opt slot=opt" */
		while (*p == ' ')
			p++;
		char *e = strchr(p, ' '), *eq = strchr(p, '=');
		if (e)
			*e = 0;
		if (eq && (!e || eq < e)) {
			*eq = 0;
			int s = -1;
			for (int i = 0; i < 8; i++)
				if (!strcmp(kCdSlot[i][0], p))
					s = i;
			if (s >= 0) {
				char w[120];
				cdWords(eq + 1, w, sizeof(w));
				label(v, R(COL_L - 2, y, COL_W - 90, 17), kCdSlot[s][1], 12.0, 0, uiSecondaryColor(), 0);   /* shots1222: two lines, clear of the button */
				if (DBG)                                   /* r1: the installer's own id for the card ("bcm4312 native"): Debug */
					setStr(label(v, R(COL_L - 2, y + 16, COL_W - 90, 17), w, 12.0, 0, uiTextColor(), 0), "setToolTip:",
						"The card chosen for this slot when the EFI was installed.");
				id b = button(v, R(COL_L + COL_W - 86, y + 6, 88, 22), "Change\xE2\x80\xA6", "cdChange:", s);
				setStr(b, "setToolTip:", "Opens Install Acer EFI at this card, to pick another one.");
				y += 40;
				rows++;
			}
		}
		if (!e)
			break;
		p = e + 1;
	}
	if (!rows) {
		id w = wrapped(v, R(COL_L, y, COL_W, 44), "No card was picked at install: the cards found in this laptop are used.");
		y += wrapFit(w) + 4;
		id b = button(v, R(COL_L - 4, y, 150, 24), "Change Cards\xE2\x80\xA6", "cdChange:", 0);
		setStr(b, "setToolTip:", "Opens Install Acer EFI at the card pop-ups.");
		y += 30;
	}
	endCard(v, y + 4);
	y = section(v, COL_R, 6, "About Cards", PI_WRENCH);
	id w = wrapped(v, R(COL_R, y, COL_W, 90), rows ? "Swapped a card? Change\xE2\x80\xA6 opens Install Acer EFI at that card." :
		"Swapped a card? Change Cards\xE2\x80\xA6 opens Install Acer EFI.");   /* r1: the button this page really has */
	y += wrapFit(w);
	endCard(v, y + 4);
}
#include "pane_cards9.inc"                         /* c9 */
