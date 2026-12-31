/* ask7j.h (ui-round7j, 16 Dec 2026): questions from the root scripts.
   install-efi.command and make-installer-usb.command print "@@ASK <question>" or "@@ASK <KEY> <question>" on a line of
   their own when they need a yes or no, answer No themselves ("...the installer window gave no answer for it.") and
   stop. ask7jFind() takes the last such line of a run's output: the question, and what answers Yes when the same job
   runs again: EFI5920G_ANSWER_<KEY>=yes, or for the plain form EFI5920G_PRESET_ANYWAY=1 when the question is the
   "...anyway?" one (the only plain question known on 16 Dec); env stays empty for any other plain question.
   A KEY is A-Z, 0-9 and _, starting with a letter, at least 5 long or holding an _ ("EFI ..." starts a question).
   Nothing ever answers Yes by itself: the app asks, No is the default button. */
#ifndef ASK7J_H
#define ASK7J_H
static int ask7jFind(const char *run, char *q, size_t qn, char *env, size_t en) {
	const char *p = run, *last = 0;
	q[0] = env[0] = 0;
	while (p && (p = strstr(p, "@@ASK ")) != 0) {
		if (p == run || p[-1] == '\n')
			last = p;
		p += 6;
	}
	if (!last)
		return 0;
	const char *s = last + 6;
	while (*s == ' ')
		s++;
	size_t n = 0, k = 0;
	int us = 0;
	while (s[n] && s[n] != '\n' && s[n] != '\r')
		n++;
	while (k < n && ((s[k] >= 'A' && s[k] <= 'Z') || (s[k] >= '0' && s[k] <= '9') || s[k] == '_')) {
		if (s[k] == '_')
			us = 1;
		k++;
	}
	if (k < n && s[k] == ' ' && s[0] >= 'A' && s[0] <= 'Z' && (k >= 5 || (us && k >= 3))) {
		snprintf(env, en, "EFI5920G_ANSWER_%.*s=yes", (int)k, s);
		s += k + 1;
		n -= k + 1;
	}
	while (n && s[n - 1] == ' ')
		n--;
	snprintf(q, qn, "%.*s", (int)n, s);
	if (!env[0])
		for (size_t i = 0; i + 6 <= n; i++)
			if ((s[i] | 32) == 'a' && (s[i + 1] | 32) == 'n' && (s[i + 2] | 32) == 'y' && (s[i + 3] | 32) == 'w' &&
				(s[i + 4] | 32) == 'a' && (s[i + 5] | 32) == 'y') {
				snprintf(env, en, "EFI5920G_PRESET_ANYWAY=1");
				break;
			}
	return q[0] != 0;
}
/* ui7m-c7: Escape = the alert's first button (AppKit binds Escape only to one named Cancel): an invisible twin with its
   target, action and tag (NSAlert answers with the sender's tag). Call after the last addButtonWithTitle:. */
static void ask7jEsc(id al) {
	id bs = ((id (*)(id, SEL))objc_msgSend)(al, sel_registerName("buttons"));
	id w = ((id (*)(id, SEL))objc_msgSend)(al, sel_registerName("window"));
	id v = w ? ((id (*)(id, SEL))objc_msgSend)(w, sel_registerName("contentView")) : 0;
	if (!v || !bs || ((unsigned long (*)(id, SEL))objc_msgSend)(bs, sel_registerName("count")) < 1)
		return;
	id b = ((id (*)(id, SEL, unsigned long))objc_msgSend)(bs, sel_registerName("objectAtIndex:"), 0UL);
	id t = ((id (*)(id, SEL))objc_msgSend)(((id (*)(id, SEL))objc_msgSend)((id)objc_getClass("NSButton"), sel_registerName("alloc")),
		sel_registerName("init"));
	CFStringRef e = CFStringCreateWithCString(0, "\x1b", kCFStringEncodingUTF8);
	((void (*)(id, SEL, BOOL))objc_msgSend)(t, sel_registerName("setTransparent:"), 1);
	((void (*)(id, SEL, BOOL))objc_msgSend)(t, sel_registerName("setRefusesFirstResponder:"), 1);
	((void (*)(id, SEL, id))objc_msgSend)(t, sel_registerName("setTarget:"), ((id (*)(id, SEL))objc_msgSend)(b, sel_registerName("target")));
	((void (*)(id, SEL, SEL))objc_msgSend)(t, sel_registerName("setAction:"), ((SEL (*)(id, SEL))objc_msgSend)(b, sel_registerName("action")));
	((void (*)(id, SEL, long))objc_msgSend)(t, sel_registerName("setTag:"), ((long (*)(id, SEL))objc_msgSend)(b, sel_registerName("tag")));
	if (e) {
		((void (*)(id, SEL, id))objc_msgSend)(t, sel_registerName("setKeyEquivalent:"), (id)e);
		CFRelease(e);
	}
	((void (*)(id, SEL, id))objc_msgSend)(v, sel_registerName("addSubview:"), t);
	((void (*)(id, SEL))objc_msgSend)(t, sel_registerName("release"));
}
/* the question as a sheet on w: Cancel (Return, the default; answers No) and Continue (Yes); the answer goes to target's
   askEnded:returnCode:contextInfo: (1001 = Yes) */
static void ask7jSheet(id w, id target, const char *question, const char *info) {
	id al = ((id (*)(id, SEL))objc_msgSend)(((id (*)(id, SEL))objc_msgSend)((id)objc_getClass("NSAlert"), sel_registerName("alloc")),
		sel_registerName("init"));
	CFStringRef t = CFStringCreateWithCString(0, question, kCFStringEncodingUTF8), i = CFStringCreateWithCString(0, info, kCFStringEncodingUTF8);
	CFStringRef no = CFStringCreateWithCString(0, "Cancel", kCFStringEncodingUTF8), yes = CFStringCreateWithCString(0, "Continue", kCFStringEncodingUTF8);
	((void (*)(id, SEL, long))objc_msgSend)(al, sel_registerName("setAlertStyle:"), 0L);   /* NSWarningAlertStyle */
	((void (*)(id, SEL, id))objc_msgSend)(al, sel_registerName("setMessageText:"), (id)t);
	((void (*)(id, SEL, id))objc_msgSend)(al, sel_registerName("setInformativeText:"), (id)i);
	((id (*)(id, SEL, id))objc_msgSend)(al, sel_registerName("addButtonWithTitle:"), (id)no);    /* 1000, Return */
	((id (*)(id, SEL, id))objc_msgSend)(al, sel_registerName("addButtonWithTitle:"), (id)yes);   /* 1001 */
	ask7jEsc(al);
	if (t) CFRelease(t);
	if (i) CFRelease(i);
	if (no) CFRelease(no);
	if (yes) CFRelease(yes);
	((void (*)(id, SEL, id, id, SEL, void *))objc_msgSend)(al, sel_registerName("beginSheetModalForWindow:modalDelegate:didEndSelector:contextInfo:"),
		w, target, sel_registerName("askEnded:returnCode:contextInfo:"), (void *)0);
}
/* r2: any question of ours as a sheet on w, answered before this returns (1000, 1001, ...; -1 = no answer: do nothing).
   askEnded:returnCode:contextInfo: hands its call to ask7jRunEnd() first. A window that is hidden, or a second question
   while one is open, gets the plain alert. */
static struct { int open; long code; } a7Run;
__attribute__((unused)) static int ask7jRunEnd(long code, void *ctx) {
	if (ctx != (void *)&a7Run)
		return 0;
	a7Run.open = 0;
	a7Run.code = code;
	((void (*)(id, SEL))objc_msgSend)(((id (*)(id, SEL))objc_msgSend)((id)objc_getClass("NSApplication"), sel_registerName("sharedApplication")),
		sel_registerName("stopModal"));
	return 1;
}
__attribute__((unused)) static long ask7jRun(id al, id w, id target) {
	if (!w || !target || a7Run.open || !((BOOL (*)(id, SEL))objc_msgSend)(w, sel_registerName("isVisible")))   /* sel-ok: w is a window (NSWindow 10.0) */
		return ((long (*)(id, SEL))objc_msgSend)(al, sel_registerName("runModal"));
	a7Run.open = 1;
	a7Run.code = -1;
	((void (*)(id, SEL, id, id, SEL, void *))objc_msgSend)(al, sel_registerName("beginSheetModalForWindow:modalDelegate:didEndSelector:contextInfo:"),
		w, target, sel_registerName("askEnded:returnCode:contextInfo:"), (void *)&a7Run);
	id aw = ((id (*)(id, SEL))objc_msgSend)(al, sel_registerName("window"));
	if (a7Run.open)
		((long (*)(id, SEL, id))objc_msgSend)(((id (*)(id, SEL))objc_msgSend)((id)objc_getClass("NSApplication"), sel_registerName("sharedApplication")),
			sel_registerName("runModalForWindow:"), aw);
	a7Run.open = 0;
	((void (*)(id, SEL, id))objc_msgSend)(aw, sel_registerName("orderOut:"), (id)0);
	return a7Run.code;
}
static void ask7jClose(id alert) {                 /* in askEnded: the sheet goes before anything else starts */
	id w = alert ? ((id (*)(id, SEL))objc_msgSend)(alert, sel_registerName("window")) : 0;
	if (w)
		((void (*)(id, SEL, id))objc_msgSend)(w, sel_registerName("orderOut:"), (id)0);
	if (alert)
		((void (*)(id, SEL))objc_msgSend)(alert, sel_registerName("release"));
}
#endif
