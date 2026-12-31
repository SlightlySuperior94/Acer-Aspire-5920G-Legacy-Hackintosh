/* Runs the exact cave bytes (cave.bin) mapped at 0x10000000 + 0x10cac, with VoodooHDA's audioCommit,
   hpSwitchHandler and sendCommand replaced by C stubs at the same offsets (+0x10000000). The cave only uses
   rel32 calls, so the bytes are identical to what goes into the kext at 0x10cac. */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>
#define BASE 0x10000000UL
static uint32_t verbs[32]; static int nverb, cads[32];
static uint32_t pinctl15 = 0x40, amp15 = 0x00;
static uint32_t sendCommand(void *self, uint32_t verb, int cad) {
	verbs[nverb] = verb; cads[nverb++] = cad;
	if (verb == 0x015F0700) return pinctl15;
	if (verb == 0x015BA000) return amp15;
	return 0;
}
static int commits, hps; static void *hp_self, *hp_fg; static int hp_nid; static unsigned hp_pres;
static void audioCommit(void *self, void *fg) { commits++; }
static void hpSwitch(void *self, void *fg, int nid, unsigned pres) { hps++; hp_self = self; hp_fg = fg; hp_nid = nid; hp_pres = pres; }
static void stub(uint8_t *at, void *fn) {      /* movabs rax, fn ; jmp rax */
	at[0] = 0x48; at[1] = 0xb8; memcpy(at + 2, &fn, 8); at[10] = 0xff; at[11] = 0xe0;
}
struct codec { char pad[8]; int cad; };
struct fg { char pad[8]; int start, end; char pad2[8]; struct codec *codec; };
static int fails;
static void expect(const char *what, int ok) { if (!ok) { printf("FAIL %s\n", what); fails++; } }
int main(void) {
	uint8_t *m = mmap((void *)BASE, 0x20000, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
	if (m != (void *)BASE) { perror("mmap"); return 2; }
	FILE *f = fopen("cave.bin", "rb"); size_t n = fread(m + 0x10cac, 1, 4096, f); fclose(f);
	stub(m + 0xc3ca, (void *)audioCommit); stub(m + 0x12418, (void *)hpSwitch); stub(m + 0x3d74, (void *)sendCommand);
	void (*wrap_commit)(void *, void *) = (void *)(m + 0x10cac);
	void (*wrap_hp)(void *, void *, int, unsigned) = (void *)(m + 0x10cac + 0x22);
	struct codec c0 = {{0}, 0}, c1 = {{0}, 1};
	struct fg g = {{0}, 0x02, 0x25, {0}, &c0};
	char self[16];
	/* 1. commit, speakers on: 0x16 = conn 0, OUT, unmuted, EAPD */
	wrap_commit(self, &g);
	expect("commit called", commits == 1);
	uint32_t want1[] = {0x015F0700, 0x015BA000, 0x01670100, 0x01670740, 0x0163B000, 0x01670C02};
	expect("6 verbs", nverb == 6);
	for (int i = 0; i < 6 && i < nverb; i++) { expect("verb", verbs[i] == want1[i]); expect("cad 0", cads[i] == 0); }
	/* 2. headphones in, VoodooHDA muted 0x15 by amp: sub muted too; args passed through */
	nverb = 0; amp15 = 0x80; pinctl15 = 0x40;
	wrap_hp(self, &g, 0x14, 1);
	expect("hp called with args", hps == 1 && hp_self == self && hp_fg == &g && hp_nid == 0x14 && hp_pres == 1);
	expect("mute mirrored", nverb == 6 && verbs[3] == 0x01670740 && verbs[4] == 0x0163B080);
	/* 3. muted by pin control instead */
	nverb = 0; amp15 = 0; pinctl15 = 0x00;
	wrap_hp(self, &g, 0x14, 1);
	expect("pin ctl mirrored", nverb == 6 && verbs[3] == 0x01670700 && verbs[4] == 0x0163B000);
	/* 4. codec 1 (modem) and a group without node 0x16: nothing sent */
	nverb = 0; g.codec = &c1; wrap_commit(self, &g); expect("cad 1 skipped", nverb == 0);
	g.codec = &c0; g.start = 0x17; wrap_commit(self, &g); expect("range skipped", nverb == 0);
	g.start = 0x02; g.end = 0x16; wrap_commit(self, &g); expect("end skipped", nverb == 0);
	g.end = 0x25; wrap_commit(self, (void *)0); expect("null fg skipped", nverb == 0);
	/* 5. sendCommand timeout (all ones): sub muted */
	nverb = 0; amp15 = 0xFFFFFFFF; pinctl15 = 0xFFFFFFFF; wrap_commit(self, &g);
	expect("timeout -> muted", nverb == 6 && verbs[3] == 0x01670740 && verbs[4] == 0x0163B080);
	printf("%zu cave bytes, %s\n", n, fails ? "FAILED" : "all tests passed");
	return fails != 0;
}
