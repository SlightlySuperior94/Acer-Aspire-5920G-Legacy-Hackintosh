/* Acer 5920G Monitor - images drawn at run time for the menu bar app and the preference pane: the small / large sun
 * either side of the brightness sliders and the section icons (processor, graphics card, display, fan, battery,
 * WiFi, gear). Flat grey line art in NSBezierPath, in the spirit of the 10.6 / 10.7 system marks; nothing is copied
 * from an Apple or Acer artwork. Plain C on the Objective-C runtime (no SDK), like the callers. Geometry is in a unit
 * square (0..1, y up) scaled to the image size; no libm (fixed direction tables). */
#include "mon_draw.h"

typedef struct objc_object *id;
typedef struct objc_selector *SEL;
#ifdef __LP64__
typedef double CGFloat;
#else
typedef float CGFloat;                                  /* 2.8: the 32-bit build */
#endif
typedef struct { CGFloat x, y; } NSPoint;
typedef struct { CGFloat width, height; } NSSize;
typedef struct { NSPoint origin; NSSize size; } NSRect;
extern id objc_getClass(const char *name);
extern SEL sel_registerName(const char *name);
extern id objc_msgSend(id self, SEL op, ...);

static id msg(id o, const char *s) { return ((id (*)(id, SEL))objc_msgSend)(o, sel_registerName(s)); }

/* ---- drawing context: one image, unit coordinates ---- */
static CGFloat U;                                      /* image size in points */
static NSPoint P(CGFloat x, CGFloat y) { NSPoint p = {x * U, y * U}; return p; }
static NSRect RR(CGFloat x0, CGFloat y0, CGFloat x1, CGFloat y1) { NSRect r = {{x0 * U, y0 * U}, {(x1 - x0) * U, (y1 - y0) * U}}; return r; }
static id path(void) { return msg(objc_getClass("NSBezierPath"), "bezierPath"); }
static void lw(id p, CGFloat w) { ((void (*)(id, SEL, CGFloat))objc_msgSend)(p, sel_registerName("setLineWidth:"), w); }
static void cap(id p, unsigned long c) { ((void (*)(id, SEL, unsigned long))objc_msgSend)(p, sel_registerName("setLineCapStyle:"), c); }
static void join(id p, unsigned long j) { ((void (*)(id, SEL, unsigned long))objc_msgSend)(p, sel_registerName("setLineJoinStyle:"), j); }
static void mv(id p, CGFloat x, CGFloat y) { ((void (*)(id, SEL, NSPoint))objc_msgSend)(p, sel_registerName("moveToPoint:"), P(x, y)); }
static void ln(id p, CGFloat x, CGFloat y) { ((void (*)(id, SEL, NSPoint))objc_msgSend)(p, sel_registerName("lineToPoint:"), P(x, y)); }
static void cv(id p, CGFloat x, CGFloat y, CGFloat c1x, CGFloat c1y, CGFloat c2x, CGFloat c2y) {
	((void (*)(id, SEL, NSPoint, NSPoint, NSPoint))objc_msgSend)(p, sel_registerName("curveToPoint:controlPoint1:controlPoint2:"),
		P(x, y), P(c1x, c1y), P(c2x, c2y));
}
static void close_(id p) { msg(p, "closePath"); }
static void oval(id p, CGFloat cx, CGFloat cy, CGFloat r) {
	((void (*)(id, SEL, NSRect))objc_msgSend)(p, sel_registerName("appendBezierPathWithOvalInRect:"), RR(cx - r, cy - r, cx + r, cy + r));
}
#ifdef __i386__
static void arcTo(id p, CGFloat x1, CGFloat y1, CGFloat x2, CGFloat y2, CGFloat r) {
	((void (*)(id, SEL, NSPoint, NSPoint, CGFloat))objc_msgSend)(p, sel_registerName("appendBezierPathWithArcFromPoint:toPoint:radius:"),
		P(x1, y1), P(x2, y2), r * U);
}
#endif
static void rrect(id p, CGFloat x0, CGFloat y0, CGFloat x1, CGFloat y1, CGFloat r) {
#ifdef __i386__
	/* 2.8: appendBezierPathWithRoundedRect:xRadius:yRadius: is 10.5; on 10.4 the same corners from four arcs (10.0) */
	if (!((signed char (*)(id, SEL, SEL))objc_msgSend)(p, sel_registerName("respondsToSelector:"),
			sel_registerName("appendBezierPathWithRoundedRect:xRadius:yRadius:"))) {
		((void (*)(id, SEL, NSPoint))objc_msgSend)(p, sel_registerName("moveToPoint:"), P((x0 + x1) / 2, y0));
		arcTo(p, x1, y0, x1, y1, r);
		arcTo(p, x1, y1, x0, y1, r);
		arcTo(p, x0, y1, x0, y0, r);
		arcTo(p, x0, y0, x1, y0, r);
		msg(p, "closePath");
		return;
	}
#endif
	((void (*)(id, SEL, NSRect, CGFloat, CGFloat))objc_msgSend)(p, sel_registerName("appendBezierPathWithRoundedRect:xRadius:yRadius:"),
		RR(x0, y0, x1, y1), r * U, r * U);
}
static void arc(id p, CGFloat cx, CGFloat cy, CGFloat r, CGFloat a0, CGFloat a1) {   /* degrees, counter-clockwise */
	((void (*)(id, SEL, NSPoint, CGFloat, CGFloat, CGFloat))objc_msgSend)(p,
		sel_registerName("appendBezierPathWithArcWithCenter:radius:startAngle:endAngle:"), P(cx, cy), r * U, a0, a1);
}
static void stroke(id p) { msg(p, "stroke"); }
static void fill(id p) { msg(p, "fill"); }

/* unit vectors every 45 degrees, counter-clockwise from +x */
static const CGFloat D8[8][2] = {{1, 0}, {0.70710678, 0.70710678}, {0, 1}, {-0.70710678, 0.70710678},
								 {-1, 0}, {-0.70710678, -0.70710678}, {0, -1}, {0.70710678, -0.70710678}};

static void sun(CGFloat line) {
	id p = path();
	oval(p, 0.5, 0.5, 0.19);
	fill(p);
	id r = path();
	lw(r, line);
	cap(r, 1);                                         /* NSRoundLineCapStyle */
	for (int i = 0; i < 8; i++) {
		mv(r, 0.5 + D8[i][0] * 0.33, 0.5 + D8[i][1] * 0.33);
		ln(r, 0.5 + D8[i][0] * 0.47, 0.5 + D8[i][1] * 0.47);
	}
	stroke(r);
}

/* processor: package with three pins a side and the die */
static void cpu(CGFloat line) {
	id p = path();
	lw(p, line);
	rrect(p, 0.22, 0.22, 0.78, 0.78, 0.06);
	stroke(p);
	id d = path();
	rrect(d, 0.37, 0.37, 0.63, 0.63, 0.03);
	fill(d);
	id pins = path();
	lw(pins, line);
	static const CGFloat at3[3] = {0.34, 0.5, 0.66}, at2[2] = {0.38, 0.62};   /* two pins a side below 14 points */
	int n = line >= 1.1 ? 3 : 2;
	const CGFloat *at = n == 3 ? at3 : at2;
	for (int i = 0; i < n; i++) {
		mv(pins, at[i], 0.22); ln(pins, at[i], 0.06);
		mv(pins, at[i], 0.78); ln(pins, at[i], 0.94);
		mv(pins, 0.22, at[i]); ln(pins, 0.06, at[i]);
		mv(pins, 0.78, at[i]); ln(pins, 0.94, at[i]);
	}
	stroke(pins);
}

/* graphics card: board, cooler fan, fin stack, edge connector */
static void gpu(CGFloat line) {
	id p = path();
	lw(p, line);
	join(p, 1);                                        /* NSRoundLineJoinStyle */
	rrect(p, 0.05, 0.30, 0.95, 0.82, 0.05);
	oval(p, 0.36, 0.56, 0.17);
	mv(p, 0.22, 0.30); ln(p, 0.22, 0.18); ln(p, 0.62, 0.18); ln(p, 0.62, 0.30);
	stroke(p);
	id hub = path();
	oval(hub, 0.36, 0.56, 0.055);
	fill(hub);
	id fins = path();
	lw(fins, line);
	int n = line >= 1.1 ? 3 : 2;                       /* fewer fins below 14 points */
	for (int i = 0; i < n; i++) {
		CGFloat x = n == 3 ? 0.66 + i * 0.09 : 0.70 + i * 0.12;
		mv(fins, x, 0.42); ln(fins, x, 0.70);
	}
	stroke(fins);
}

/* display: an open laptop */
static void display(CGFloat line) {
	id p = path();
	lw(p, line);
	join(p, 1);
	rrect(p, 0.17, 0.36, 0.83, 0.88, 0.05);
	mv(p, 0.10, 0.30); ln(p, 0.90, 0.30); ln(p, 0.98, 0.17); ln(p, 0.02, 0.17); close_(p);
	stroke(p);
	id s = path();
	rrect(s, 0.25, 0.44, 0.75, 0.80, 0.02);
	fill(s);
}

/* fan: housing ring, four swept blades, hub */
static void fan(CGFloat line) {               /* 25 Dec: four broad swept blades to the edge and a hub, no ring (it closed up at 13 pt) */
	(void)line;
	id b = path();
	for (int i = 0; i < 8; i += 2) {
		CGFloat dx = D8[i][0], dy = D8[i][1], px = -dy, py = dx;        /* blade direction, its left normal */
#define FX(r, q) 0.5 + dx * (r) + px * (q)
#define FY(r, q) 0.5 + dy * (r) + py * (q)
#define FP(r, q) FX(r, q), FY(r, q)
		mv(b, FP(0.12, -0.03));
		cv(b, FP(0.47, 0.03), FP(0.22, -0.05), FP(0.40, -0.07));
		cv(b, FP(0.26, 0.27), FP(0.50, 0.16), FP(0.36, 0.31));
		cv(b, FP(0.09, 0.08), FP(0.20, 0.24), FP(0.22, 0.10));
		close_(b);
#undef FP
#undef FX
#undef FY
	}
	fill(b);
	id hub = path();
	oval(hub, 0.5, 0.5, 0.085);
	fill(hub);
}

/* battery, about three quarters full */
static void battery(CGFloat line) {
	id p = path();
	lw(p, line);
	rrect(p, 0.05, 0.30, 0.85, 0.70, 0.06);
	stroke(p);
	id f = path();
	rrect(f, 0.86, 0.42, 0.95, 0.58, 0.02);
	rrect(f, 0.12, 0.37, 0.12 + 0.66 * 0.75, 0.63, 0.02);
	fill(f);
}

/* WiFi: three arcs over a dot */
static void wifi(CGFloat line) {
	static const CGFloat r[3] = {0.24, 0.45, 0.66};
	for (int i = 0; i < 3; i++) {
		id a = path();
		lw(a, line * 1.15);
		cap(a, 1);
		arc(a, 0.5, 0.15, r[i], 45.0, 135.0);
		stroke(a);
	}
	id d = path();
	oval(d, 0.5, 0.15, 0.075);
	fill(d);
}

/* gear: eight teeth, centre hole (even-odd fill) */
static void gear(CGFloat line) {
	static const CGFloat ct = 0.97815, st = 0.20791;  /* cos / sin 12 degrees: half tooth at the tip */
	static const CGFloat cr = 0.95630, sr = 0.29237;  /* cos / sin 17 degrees: half tooth at the root */
	const CGFloat ro = 0.47, ri = 0.35;
	id p = path();
	((void (*)(id, SEL, unsigned long))objc_msgSend)(p, sel_registerName("setWindingRule:"), 1);   /* NSEvenOddWindingRule */
	for (int i = 0; i < 8; i++) {
		CGFloat dx = D8[i][0], dy = D8[i][1], px = -dy, py = dx;
		CGFloat x0 = 0.5 + ri * (dx * cr - px * sr), y0 = 0.5 + ri * (dy * cr - py * sr);
		CGFloat x1 = 0.5 + ro * (dx * ct - px * st), y1 = 0.5 + ro * (dy * ct - py * st);
		CGFloat x2 = 0.5 + ro * (dx * ct + px * st), y2 = 0.5 + ro * (dy * ct + py * st);
		CGFloat x3 = 0.5 + ri * (dx * cr + px * sr), y3 = 0.5 + ri * (dy * cr + py * sr);
		if (i == 0) mv(p, x0, y0); else ln(p, x0, y0);
		ln(p, x1, y1); ln(p, x2, y2); ln(p, x3, y3);
	}
	close_(p);
	oval(p, 0.5, 0.5, 0.15);
	fill(p);
}

/* light bulb: open glass outline down to the neck, two base lines */
static void bulb(CGFloat line) {
	id p = path();
	lw(p, line);
	cap(p, 1);
	join(p, 1);
	arc(p, 0.5, 0.62, 0.30, -50.0, 230.0);              /* glass, open at the bottom (ends at 230 = lower left) */
	ln(p, 0.37, 0.30);
	mv(p, 0.5 + 0.30 * 0.64279, 0.62 - 0.30 * 0.76604);  /* lower right end of the glass (-50 degrees) */
	ln(p, 0.63, 0.30);
	stroke(p);
	id b = path();
	lw(b, line);
	cap(b, 1);
	mv(b, 0.36, 0.21); ln(b, 0.64, 0.21);
	mv(b, 0.41, 0.11); ln(b, 0.59, 0.11);
	stroke(b);
}

/* ---- 1.8: more section icons, also drawn large and white for the on-screen display ---- */
/* memory module: board with four chips and the contact edge */
static void memory(CGFloat line) {
	id p = path();
	lw(p, line);
	join(p, 1);
	rrect(p, 0.05, 0.34, 0.95, 0.74, 0.03);
	stroke(p);
	id c = path();
	for (int i = 0; i < 4; i++)
		rrect(c, 0.13 + i * 0.20, 0.46, 0.27 + i * 0.20, 0.64, 0.015);
	fill(c);
	id k = path();
	lw(k, line);
	for (int i = 0; i < 6; i++) {
		mv(k, 0.14 + i * 0.144, 0.34); ln(k, 0.14 + i * 0.144, 0.22);
	}
	stroke(k);
}

/* network: an arrow up and an arrow down */
static void net(CGFloat line) {
	id p = path();
	lw(p, line * 1.2);
	cap(p, 1);
	join(p, 1);
	mv(p, 0.32, 0.14); ln(p, 0.32, 0.84);
	mv(p, 0.14, 0.64); ln(p, 0.32, 0.86); ln(p, 0.50, 0.64);
	mv(p, 0.68, 0.86); ln(p, 0.68, 0.16);
	mv(p, 0.50, 0.36); ln(p, 0.68, 0.14); ln(p, 0.86, 0.36);
	stroke(p);
}

/* a key cap */
static void key(CGFloat line) {
	id p = path();
	lw(p, line);
	rrect(p, 0.08, 0.10, 0.92, 0.90, 0.12);
	rrect(p, 0.22, 0.30, 0.78, 0.82, 0.07);
	stroke(p);
}

/* padlock */
static void padlock(CGFloat line) {
	id b = path();
	rrect(b, 0.20, 0.08, 0.80, 0.52, 0.06);
	fill(b);
	id s = path();
	lw(s, line * 1.6);
	mv(s, 0.31, 0.50); ln(s, 0.31, 0.66);
	cv(s, 0.50, 0.87, 0.31, 0.78, 0.39, 0.87);         /* shackle: two quarter curves over the top */
	cv(s, 0.69, 0.66, 0.61, 0.87, 0.69, 0.78);
	ln(s, 0.69, 0.50);
	stroke(s);
}

/* globe: outline, meridian, equator, two parallels */
static void globe(CGFloat line) {
	id p = path();
	lw(p, line);
	oval(p, 0.5, 0.5, 0.43);
	((void (*)(id, SEL, NSRect))objc_msgSend)(p, sel_registerName("appendBezierPathWithOvalInRect:"), RR(0.31, 0.07, 0.69, 0.93));
	mv(p, 0.07, 0.5); ln(p, 0.93, 0.5);
	mv(p, 0.5, 0.07); ln(p, 0.5, 0.93);
	mv(p, 0.14, 0.72); cv(p, 0.86, 0.72, 0.36, 0.66, 0.64, 0.66);
	mv(p, 0.14, 0.28); cv(p, 0.86, 0.28, 0.36, 0.34, 0.64, 0.34);
	stroke(p);
}

/* envelope */
static void mail(CGFloat line) {
	id p = path();
	lw(p, line);
	join(p, 1);
	rrect(p, 0.06, 0.20, 0.94, 0.80, 0.04);
	mv(p, 0.08, 0.77); ln(p, 0.50, 0.44); ln(p, 0.92, 0.77);
	stroke(p);
}

/* mains plug: body, two pins, cable */
static void plug(CGFloat line) {
	id b = path();
	rrect(b, 0.28, 0.34, 0.72, 0.66, 0.06);
	fill(b);
	id p = path();
	lw(p, line * 1.5);
	cap(p, 1);
	mv(p, 0.40, 0.66); ln(p, 0.40, 0.88);
	mv(p, 0.60, 0.66); ln(p, 0.60, 0.88);
	mv(p, 0.50, 0.34); ln(p, 0.50, 0.10);
	stroke(p);
}

/* short-range radio: a dot with waves to both sides (not the Bluetooth mark) */
static void radio(CGFloat line) {
	static const CGFloat r[2] = {0.22, 0.40};
	for (int i = 0; i < 2; i++) {
		id a = path();
		lw(a, line * 1.15);
		cap(a, 1);
		arc(a, 0.5, 0.5, r[i], -45.0, 45.0);
		stroke(a);
		id b = path();
		lw(b, line * 1.15);
		cap(b, 1);
		arc(b, 0.5, 0.5, r[i], 135.0, 225.0);
		stroke(b);
	}
	id d = path();
	oval(d, 0.5, 0.5, 0.08);
	fill(d);
}

/* thermometer */
static void thermo(CGFloat line) {
	id p = path();
	lw(p, line);
	join(p, 1);
	rrect(p, 0.41, 0.30, 0.59, 0.94, 0.09);
	stroke(p);
	id b = path();
	oval(b, 0.5, 0.20, 0.16);
	rrect(b, 0.465, 0.24, 0.535, 0.62, 0.02);
	fill(b);
}

/* power: a ring open at the top and a bar */
static void power(CGFloat line) {
	id p = path();
	lw(p, line * 1.4);
	cap(p, 1);
	arc(p, 0.5, 0.46, 0.34, 120.0, 420.0);
	mv(p, 0.5, 0.52); ln(p, 0.5, 0.92);
	stroke(p);
}

/* 26 Nov: microphone - the capsule filled, the cradle under it, the stand; off: a slash from top left to bottom right */
static void mic(CGFloat line, int off) {
	id b = path();
	rrect(b, 0.39, 0.40, 0.61, 0.90, 0.11);
	fill(b);
	id s = path();
	lw(s, line * 1.3);
	cap(s, 1);
	arc(s, 0.5, 0.56, 0.20, 180.0, 360.0);
	mv(s, 0.30, 0.56); ln(s, 0.30, 0.62);
	mv(s, 0.70, 0.56); ln(s, 0.70, 0.62);
	mv(s, 0.5, 0.36); ln(s, 0.5, 0.14);
	mv(s, 0.36, 0.14); ln(s, 0.64, 0.14);
	if (off) {
		mv(s, 0.18, 0.90); ln(s, 0.82, 0.10);
	}
	stroke(s);
}

/* 2.7 (on request): an SD card standing up - the corner cut
   at the top right, the write-protect notch on the left edge, three contacts along the top */
static void sdcard(CGFloat line) {
	id p = path();
	lw(p, line);
	join(p, 1);
	mv(p, 0.24, 0.06); ln(p, 0.78, 0.06); ln(p, 0.78, 0.74); ln(p, 0.60, 0.94); ln(p, 0.24, 0.94);
	ln(p, 0.24, 0.68); ln(p, 0.28, 0.65); ln(p, 0.28, 0.55); ln(p, 0.24, 0.52);
	close_(p);
	stroke(p);
	id c = path();
	rrect(c, 0.33, 0.70, 0.40, 0.85, 0.015);
	rrect(c, 0.45, 0.70, 0.52, 0.85, 0.015);
	rrect(c, 0.57, 0.70, 0.64, 0.84, 0.015);
	fill(c);
}
/* 2.7: an internal drive - the case, the front panel line and its activity light */
static void disk(CGFloat line) {
	id p = path();
	lw(p, line);
	join(p, 1);
	rrect(p, 0.07, 0.26, 0.93, 0.74, 0.07);
	mv(p, 0.07, 0.42); ln(p, 0.93, 0.42);
	stroke(p);
	id d = path();
	oval(d, 0.80, 0.34, 0.035);
	oval(d, 0.17, 0.62, 0.03);
	oval(d, 0.83, 0.62, 0.03);
	fill(d);
}
/* 2.7: an optical disc - the rim, the centre hole and the label ring */
static void disc(CGFloat line) {
	id p = path();
	lw(p, line);
	oval(p, 0.5, 0.5, 0.43);
	oval(p, 0.5, 0.5, 0.09);
	stroke(p);
	id r = path();
	lw(r, line * 0.8);
	arc(r, 0.5, 0.5, 0.27, 100.0, 170.0);
	stroke(r);
}

/* 2.9.8: a pair of earbuds, mirrored - each a round head with its stem running down from the inner side. An original
   drawing (filled, like the microphone), not Apple's artwork. */
/* r1529s (on request): slimmer - each head a smaller upright oval (0.21 x 0.25, was a 0.31
   circle), each stem 0.07 wide (was 0.11) and flush with the head's inner side, the pair a little closer together */
static void pods(CGFloat line) {
	static const CGFloat hx[2] = {0.31, 0.69}, sx[2] = {0.345, 0.585};
	(void)line;
	for (int i = 0; i < 2; i++) {
		id h = path();
		((void (*)(id, SEL, NSRect))objc_msgSend)(h, sel_registerName("appendBezierPathWithOvalInRect:"),
			RR(hx[i] - 0.105, 0.575, hx[i] + 0.105, 0.825));
		fill(h);
		id st = path();
		rrect(st, sx[i], 0.12, sx[i] + 0.07, 0.70, 0.035);
		fill(st);
	}
}

/* r7b (on request), redrawn 25 Dec (on request):
   the four noise control modes, for the pane's segmented row, the menu's items and the display. Original drawings, not
   Apple's artwork. A person; a closed ring is a wall that keeps the sound out (Noise Cancellation), waves on both sides
   are the sound let in (Transparency), a wall on the left and waves on the right are both (Adaptive), and Off is the
   person alone. few: under 24 pixels there is room for one wave a side, not two. */
static void ncFigure(CGFloat k, CGFloat oy) {         /* k: the scale (1 = half the square tall), oy: up */
	id h = path();
	oval(h, 0.5, 0.5 + oy + 0.135 * k, 0.135 * k);
	fill(h);
	id b = path();
	CGFloat x0 = 0.5 - 0.25 * k, x1 = 0.5 + 0.25 * k, yb = 0.5 + oy - 0.27 * k, yt = 0.5 + oy - 0.045 * k;
	mv(b, x0, yb);
	cv(b, 0.5, yt, x0, yt - 0.07 * k, 0.5 - 0.15 * k, yt);
	cv(b, x1, yb, 0.5 + 0.15 * k, yt, x1, yt - 0.07 * k);
	close_(b);
	fill(b);
}
static void ncRing(CGFloat w, int half) {              /* the wall: all around, or the left half */
	id r = path();
	lw(r, w);
	if (half)
		arc(r, 0.5, 0.5, 0.5 - w * 0.5 / U, 90.0, 270.0);
	else
		oval(r, 0.5, 0.5, 0.5 - w * 0.5 / U);
	stroke(r);
}
static void ncWaves(CGFloat w, int left, int few) {    /* the sound, on one side */
	for (int i = few ? 1 : 0; i < 2; i++) {
		CGFloat r = few ? 0.42 : i ? 0.462 : 0.345, a = few ? 42.0 : i ? 40.0 : 36.0;
		id p = path();
		lw(p, w);
		cap(p, 1);
		arc(p, 0.5, 0.55, r, left ? 180.0 - a : -a, left ? 180.0 + a : a);
		stroke(p);
	}
}
static void ncIcon(int kind, CGFloat line, int few) {
	CGFloat wall = line * 1.2, wave = line * (few ? 1.3 : 1.0);
	switch (kind) {
		case MON_ICON_NC_OFF:   ncFigure(1.45, 0.0); break;
		case MON_ICON_NC_ANC:   ncFigure(1.08, 0.01); ncRing(wall, 0); break;
		case MON_ICON_NC_TRANS: ncFigure(few ? 0.95 : 0.88, 0.0); ncWaves(wave, 1, few); ncWaves(wave, 0, few); break;
		case MON_ICON_NC_ADAPT: ncFigure(few ? 0.95 : 0.88, 0.0); ncRing(wall, 1); ncWaves(wave, 0, few); break;
		default: break;
	}
}
/* Retina: see mon_draw.h. scale 0 = lockFocus (all that 10.4 - 10.6 have; and the normal copy when no screen is Retina,
   as before), 1 or 2 = an NSBitmapImageRep with that many pixels a point (NSGraphicsContext, 10.4 API). AppKit shows the
   copy that fits the screen. No blocks (imageWithSize:flipped:drawingHandler: needs their runtime, not on 10.4 / 10.5). */
#if defined(__i386__)                               /* a CGFloat comes back in the x87 stack there */
extern double objc_msgSend_fpret(id self, SEL op, ...);
#define HI_FP objc_msgSend_fpret
#else
#define HI_FP objc_msgSend
#endif
static double hiBacking(id s) {
	return ((signed char (*)(id, SEL, SEL))objc_msgSend)(s, sel_registerName("respondsToSelector:"), sel_registerName("backingScaleFactor")) ?
		((double (*)(id, SEL))HI_FP)(s, sel_registerName("backingScaleFactor")) : 1.0;
}
static void hiStart(MonHi *hi) {
	typedef signed char B;
	int k = hi->scale[hi->pass];
	hi->rep = hi->ctx = 0;
	if (k > 0) {
		id gc = objc_getClass("NSGraphicsContext");
		id csn = ((id (*)(id, SEL, const char *))objc_msgSend)(objc_getClass("NSString"), sel_registerName("stringWithUTF8String:"),
			"NSCalibratedRGBColorSpace");
		id rep = ((id (*)(id, SEL, unsigned char **, long, long, long, long, B, B, id, long, long))objc_msgSend)(msg(objc_getClass("NSBitmapImageRep"), "alloc"),
			sel_registerName("initWithBitmapDataPlanes:pixelsWide:pixelsHigh:bitsPerSample:samplesPerPixel:hasAlpha:isPlanar:colorSpaceName:bytesPerRow:bitsPerPixel:"),
			(unsigned char **)0, (long)(hi->w * k + 0.5), (long)(hi->h * k + 0.5), 8L, 4L, (B)1, (B)0, csn, 0L, 0L);
		id ctx = rep ? ((id (*)(id, SEL, id))objc_msgSend)(gc, sel_registerName("graphicsContextWithBitmapImageRep:"), rep) : 0;
		if (ctx) {
			NSRect all = {{0, 0}, {hi->w * k, hi->h * k}};
			msg(gc, "saveGraphicsState");
			((void (*)(id, SEL, id))objc_msgSend)(gc, sel_registerName("setCurrentContext:"), ctx);
			((void (*)(id, SEL, unsigned long))objc_msgSend)(ctx, sel_registerName("setCompositingOperation:"), 1UL);   /* copy: an empty picture */
			msg(msg(objc_getClass("NSColor"), "clearColor"), "set");
			((void (*)(id, SEL, NSRect))objc_msgSend)(objc_getClass("NSBezierPath"), sel_registerName("fillRect:"), all);
			((void (*)(id, SEL, unsigned long))objc_msgSend)(ctx, sel_registerName("setCompositingOperation:"), 2UL);   /* source over */
			id t = msg(objc_getClass("NSAffineTransform"), "transform");
			((void (*)(id, SEL, CGFloat))objc_msgSend)(t, sel_registerName("scaleBy:"), (CGFloat)k);
			msg(t, "concat");
			hi->rep = rep;
			hi->ctx = ctx;
			return;
		}
		if (rep)
			msg(rep, "release");
		if (hi->pass) {                                /* the first copy is there: leave it at that */
			hi->scale[hi->pass] = -1;
			return;
		}
		hi->scale[1] = -1;
	}
	if (k >= 0)
		msg((id)hi->img, "lockFocus");
}
void mon_hi_begin(MonHi *hi, void *img) {
	typedef signed char B;
	id sc = objc_getClass("NSScreen");
	NSSize sz = ((NSSize (*)(id, SEL))objc_msgSend)((id)img, sel_registerName("size"));
	NSSize whole = {(CGFloat)(long)(sz.width + 0.999), (CGFloat)(long)(sz.height + 0.999)};
	hi->img = img;
	hi->pass = 0;
	hi->scale[0] = 0;
	hi->scale[1] = -1;
	if (sc && ((B (*)(id, SEL, SEL))objc_msgSend)(sc, sel_registerName("instancesRespondToSelector:"), sel_registerName("backingScaleFactor"))) {
		id all = msg(sc, "screens");
		unsigned long n = all ? ((unsigned long (*)(id, SEL))objc_msgSend)(all, sel_registerName("count")) : 0;
		hi->scale[1] = 2;
		for (unsigned long i = 0; i < n; i++) {
			id s = ((id (*)(id, SEL, unsigned long))objc_msgSend)(all, sel_registerName("objectAtIndex:"), i);
			if (hiBacking(s) > 1.0)
				hi->scale[0] = 1;                      /* lockFocus would draw at 2x here: ask for the normal copy by name */
		}
		if (whole.width != sz.width || whole.height != sz.height)   /* a part of a point would stretch every pixel */
			((void (*)(id, SEL, NSSize))objc_msgSend)((id)img, sel_registerName("setSize:"), whole);
		sz = whole;
	}
	hi->w = sz.width < 1 ? 1 : sz.width;
	hi->h = sz.height < 1 ? 1 : sz.height;
	hiStart(hi);
}
int mon_hi_next(MonHi *hi) {
	if (hi->rep) {
		NSSize sz = {hi->w, hi->h};
		msg((id)hi->ctx, "flushGraphics");
		msg(objc_getClass("NSGraphicsContext"), "restoreGraphicsState");
		((void (*)(id, SEL, NSSize))objc_msgSend)((id)hi->rep, sel_registerName("setSize:"), sz);
		((void (*)(id, SEL, id))objc_msgSend)((id)hi->img, sel_registerName("addRepresentation:"), (id)hi->rep);
		msg((id)hi->rep, "release");
		hi->rep = 0;
	} else
		msg((id)hi->img, "unlockFocus");
	if (hi->pass || hi->scale[1] < 0)
		return 0;
	hi->pass = 1;
	hiStart(hi);
	return hi->scale[1] > 0;
}
/* r7b: setTemplate: on 10.5+, so the system tints the noise mode icons: Dark Mode, a selected segment, a highlighted menu item */
static void ncTemplate(id img) {
	typedef signed char B;
	if (((B (*)(id, SEL, SEL))objc_msgSend)(img, sel_registerName("respondsToSelector:"), sel_registerName("setTemplate:")))
		((void (*)(id, SEL, B))objc_msgSend)(img, sel_registerName("setTemplate:"), (B)1);
}

void *mon_icon_image(int kind, double size, double white) {
	NSSize sz = {size, size};
	id img = ((id (*)(id, SEL, NSSize))objc_msgSend)(msg(objc_getClass("NSImage"), "alloc"), sel_registerName("initWithSize:"), sz);
	if (!img)
		return 0;
	U = size;
	CGFloat line = size >= 32.0 ? size / 13.0 : size >= 14.0 ? 1.15 : 1.0;      /* 1.8: large icons keep the weight */
	MonHi hi;
	mon_hi_begin(&hi, img);
	do {
		msg(((id (*)(id, SEL, CGFloat, CGFloat))objc_msgSend)(objc_getClass("NSColor"),
			sel_registerName("colorWithCalibratedWhite:alpha:"), white, 1.0), "set");
		switch (kind) {
			case MON_ICON_SUN:     sun(size >= 32.0 ? size / 11.0 : size >= 14.0 ? 1.4 : 1.1); break;
			case MON_ICON_CPU:     cpu(line); break;
			case MON_ICON_GPU:     gpu(line); break;
			case MON_ICON_DISPLAY: display(line); break;
			case MON_ICON_FAN:     fan(line); break;
			case MON_ICON_BATTERY: battery(line); break;
			case MON_ICON_WIFI:    wifi(line); break;
			case MON_ICON_SYSTEM:  gear(line); break;
			case MON_ICON_LIGHT:   bulb(line); break;
			case MON_ICON_MEMORY:  memory(line); break;
			case MON_ICON_NET:     net(line); break;
			case MON_ICON_KEY:     key(line); break;
			case MON_ICON_LOCK:    padlock(line); break;
			case MON_ICON_GLOBE:   globe(line); break;
			case MON_ICON_MAIL:    mail(line); break;
			case MON_ICON_PLUG:    plug(line); break;
			case MON_ICON_RADIO:   radio(line); break;
			case MON_ICON_TEMP:    thermo(line); break;
			case MON_ICON_POWER:   power(line); break;
			case MON_ICON_SDCARD:  sdcard(line); break;
			case MON_ICON_DISK:    disk(line); break;
			case MON_ICON_DISC:    disc(line); break;
			case MON_ICON_MIC:     mic(line, 0); break;
			case MON_ICON_MIC_OFF: mic(line, 1); break;
			case MON_ICON_PODS:    pods(line); break;
			case MON_ICON_NC_OFF: case MON_ICON_NC_ANC: case MON_ICON_NC_TRANS: case MON_ICON_NC_ADAPT:
				ncIcon(kind, line, size * (hi.scale[hi.pass] == 2 ? 2 : 1) < 24.0); break;
			default: break;
		}
	} while (mon_hi_next(&hi));
	if (kind >= MON_ICON_NC_OFF && kind <= MON_ICON_NC_ADAPT)
		ncTemplate(img);
	return img;                                        /* +1 (alloc) */
}

void *mon_sun_image(double size, double white) { return mon_icon_image(MON_ICON_SUN, size, white); }

/* 15 Nov: a generic laptop for the pane header of the models that are not the 5920G (the 5920G keeps the owner's own
   icon). Original flat drawing - open lid, screen, deck, touchpad - no maker's logo or design; only the proportions and
   colours tell the families apart: 1 Acer 5920 (graphite, 16:10), 2 Acer 5930 / 6930 (gloss black, wider 16:9 lid,
   light strip on the front edge), 3 Dell Inspiron 1520 / 1525 (silver deck, coloured lid edge). 26 Nov: 4 HP (silver
   lid and deck, thin 16:9 lid), 5 Lenovo (matte black, a red pointing-stick dot), 6 any other maker (slate). */
static void rgb(CGFloat r, CGFloat g, CGFloat b) {
	msg(((id (*)(id, SEL, CGFloat, CGFloat, CGFloat, CGFloat))objc_msgSend)(objc_getClass("NSColor"),
		sel_registerName("colorWithCalibratedRed:green:blue:alpha:"), r, g, b, 1.0), "set");
}
void *mon_laptop_image(int fam, double size) {
	NSSize sz = {size, size};
	id img = ((id (*)(id, SEL, NSSize))objc_msgSend)(msg(objc_getClass("NSImage"), "alloc"), sel_registerName("initWithSize:"), sz);
	if (!img)
		return 0;
	U = size;
	int wide = fam == 2 || fam >= 4;                                       /* 16:9 lids */
	CGFloat lx0 = 0.12, lx1 = 0.88, ly0 = 0.33, ly1 = wide ? 0.86 : 0.90;  /* lid; the 16:9 one is lower */
	if (wide) { lx0 = 0.08; lx1 = 0.92; }
	MonHi hi;
	mon_hi_begin(&hi, img);
	do {
		/* lid */
		switch (fam) {
			case 2:  rgb(0.08, 0.08, 0.09); break;
			case 3:  rgb(0.09, 0.09, 0.10); break;                              /* 10 Dec: black bezel (was red) */
			case 4:  rgb(0.72, 0.73, 0.75); break;
			case 5:  rgb(0.11, 0.11, 0.12); break;
			case 6:  rgb(0.27, 0.31, 0.36); break;
			default: rgb(0.30, 0.31, 0.33); break;
		}
		id p = path(); rrect(p, lx0, ly0, lx1, ly1, 0.035); fill(p);
		/* screen */
		rgb(0.10, 0.16, 0.24);
		p = path(); rrect(p, lx0 + 0.035, ly0 + 0.04, lx1 - 0.035, ly1 - 0.04, 0.01); fill(p);
		rgb(0.22, 0.34, 0.50);                                                 /* a soft light band on the screen */
		p = path(); mv(p, lx0 + 0.035, ly1 - 0.04); ln(p, lx0 + 0.30, ly1 - 0.04); ln(p, lx0 + 0.12, ly0 + 0.04);
		ln(p, lx0 + 0.035, ly0 + 0.04); close_(p); fill(p);
		/* deck */
		switch (fam) {
			case 2:  rgb(0.16, 0.16, 0.17); break;
			case 3: case 4: rgb(0.80, 0.81, 0.83); break;
			case 5:  rgb(0.17, 0.17, 0.18); break;
			case 6:  rgb(0.36, 0.40, 0.45); break;
			default: rgb(0.40, 0.41, 0.43); break;
		}
		p = path(); mv(p, lx0, 0.33); ln(p, lx1, 0.33); ln(p, 0.98, 0.15); ln(p, 0.02, 0.15); close_(p); fill(p);
		/* keyboard and touchpad */
		int silver = fam == 3 || fam == 4;
		if (silver) rgb(0.35, 0.36, 0.38); else rgb(0.06, 0.06, 0.07);
		p = path(); mv(p, lx0 + 0.05, 0.315); ln(p, lx1 - 0.05, 0.315); ln(p, lx1 + 0.01, 0.235); ln(p, lx0 - 0.01, 0.235); close_(p); fill(p);
		if (silver) rgb(0.70, 0.71, 0.73); else rgb(0.24, 0.25, 0.27);
		p = path(); rrect(p, 0.42, 0.17, 0.58, 0.22, 0.008); fill(p);
		if (fam == 5) { rgb(0.80, 0.10, 0.12); p = path(); oval(p, 0.50, 0.275, 0.014); fill(p); }
		/* front edge */
		if (silver) rgb(0.66, 0.67, 0.69); else rgb(0.05, 0.05, 0.06);
		p = path(); rrect(p, 0.02, 0.11, 0.98, 0.15, 0.012); fill(p);
		if (fam == 2) { rgb(0.55, 0.62, 0.70); p = path(); rrect(p, 0.30, 0.125, 0.70, 0.135, 0.004); fill(p); }
	} while (mon_hi_next(&hi));
	return img;                                        /* +1 (alloc) */
}

/* 2.7: the state dots for the systems that have no NSStatus images (before 10.6): a small sphere - the colour, a
   darker rim and a soft light on the top half, close to the system's own gel dots */
void *mon_dot_image(int state, double size) {
	static const CGFloat col[4][3] = {{0.62, 0.62, 0.63}, {0.24, 0.74, 0.25}, {0.98, 0.72, 0.12}, {0.90, 0.22, 0.20}};
	NSSize sz = {size, size};
	id img = ((id (*)(id, SEL, NSSize))objc_msgSend)(msg(objc_getClass("NSImage"), "alloc"), sel_registerName("initWithSize:"), sz);
	if (!img)
		return 0;
	if (state < 0 || state > 3)
		state = 0;
	U = size;
	MonHi hi;
	mon_hi_begin(&hi, img);
	do {
		const CGFloat *c = col[state];
		rgb(c[0] * 0.72, c[1] * 0.72, c[2] * 0.72);
		id p = path(); oval(p, 0.5, 0.5, 0.40); fill(p);
		rgb(c[0], c[1], c[2]);
		p = path(); oval(p, 0.5, 0.5, 0.34); fill(p);
		msg(((id (*)(id, SEL, CGFloat, CGFloat))objc_msgSend)(objc_getClass("NSColor"),
			sel_registerName("colorWithCalibratedWhite:alpha:"), 1.0, 0.45), "set");
		p = path();
		((void (*)(id, SEL, NSRect))objc_msgSend)(p, sel_registerName("appendBezierPathWithOvalInRect:"), RR(0.30, 0.50, 0.70, 0.80));
		fill(p);
	} while (mon_hi_next(&hi));
	return img;                                        /* +1 (alloc) */
}
