/* padfeel1 (24 Dec 2026, the owner: the 5920G's trackpad should feel like the 8730G's). Once per user on the 5920G, 10.6 - 10.11
   (our 1.9.2 pad driver). Through mon_drv_set, so Restore Trackpad Defaults takes it back and later choices win.
   The 5920G's pad counts 59 units per mm sideways and 109 up and down, the 8730G's 61 and 81. UnitsPerMMX : Y = 50 : 70 makes
   the driver stretch x by 7/5, which gives the 8730G's ratio; Resolution 2700 then gives its speed (2000 there). Every setting
   measured along x grows by 7/5 as well, so taps, swipes and sideways scrolling stay as they are. */
#define TPF_CLS "ApplePS2SynapticsTouchPad"
#define TPF_FLAG "PadFeel1"
static void padFeelOnce(int is5920, int darwin) {
	static const char *const xk[] = {"TapThresholdX", "DoubleTapThresholdX", "MultiFingerHorizontalDivisor", "SwipeDeltaX",
		"ZoneLeft", "ZoneRight", "EdgeLeft", "EdgeRight", "CenterX"};
	char f[8];
	long long ux = 0, uy = 0, v;
	if (!is5920 || darwin < 10 || darwin > 15 || !mon_pref_get_str(TPF_FLAG, f, sizeof f)) return;
	if (mon_drv_get(TPF_CLS, "UnitsPerMMX", &ux) || mon_drv_get(TPF_CLS, "UnitsPerMMY", &uy)) return;   /* no such pad: ask again */
	if (ux == uy) {
		if (mon_drv_set(TPF_CLS, "UnitsPerMMY", 'n', 70, 0, 1)) return;
		if (mon_drv_set(TPF_CLS, "UnitsPerMMX", 'n', 50, 0, 1)) { mon_drv_set(TPF_CLS, "UnitsPerMMY", 'n', uy, 0, 1); return; }
		mon_pref_set_str(TPF_FLAG, "1");                       /* from here on: never a second 7/5 */
		for (unsigned i = 0; i < sizeof xk / sizeof *xk; i++)
			if (!mon_drv_get(TPF_CLS, xk[i], &v) && v > 0)
				mon_drv_set(TPF_CLS, xk[i], 'n', (v * 7 + 2) / 5, 0, 1);
		mon_drv_set(TPF_CLS, "Resolution", 'n', 2700, 0, 1);
	} else {
		mon_pref_set_str(TPF_FLAG, "1");                       /* someone chose own units: leave the pad's scale alone */
	}
	mon_drv_set(TPF_CLS, "SmoothInput", 'b', 1, 0, 1);
	mon_drv_set(TPF_CLS, "UnsmoothInput", 'b', 1, 0, 1);
}
