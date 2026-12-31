/* mic_dsp.h - voice processing for the Aspire 5920G internal microphones (Mac OS X 10.4 - 10.7, VoodooHDA).
 * Freestanding C (no libm, no libc): the same file runs in the kernel extension and in the cloud test.
 * Stereo in, stereo out, float32, any block size. Order as on real Macs: gain and voice EQ, noise reduction, soft limit.
 * Noise reduction: short-time spectrum (21 ms window, 75 % overlap); noise tracked by speech presence probability
 * (Gerkmann & Hendriks, "Unbiased MMSE-based noise power estimation with low complexity and low tracking delay", 2012);
 * gain = log-spectral amplitude estimator (Ephraim & Malah 1985), never below -20 dB, smoothed over neighbouring bins.
 * Both channels go through one complex FFT (left = real, right = imaginary) and share one real, symmetric gain, so
 * the stereo picture stays and the cost is one transform per hop. */
#ifndef MIC_DSP_H
#define MIC_DSP_H
typedef unsigned int mu32;
#define MIC_NMAX 2048               /* 192 kHz */
#define MIC_BANDS 6
typedef struct { float b0,b1,b2,a1,a2; } MicBiquad;
typedef struct { float cosw[MIC_NMAX/2], sinw[MIC_NMAX/2], win[MIC_NMAX]; unsigned short rev[MIC_NMAX];
	MicBiquad eq[MIC_BANDS]; mu32 rate, n, hop, nbands; float gain, vol, aNoise, aPres, aDD, lgmin, cap; } MicTables;
typedef struct { float z[2][MIC_BANDS][2]; float in[2][MIC_NMAX], ola[2][MIC_NMAX], out[2][MIC_NMAX/4];
	float noise[MIC_NMAX/2+1], pbar[MIC_NMAX/2+1], prev[MIC_NMAX/2+1], re[MIC_NMAX], im[MIC_NMAX], g[MIC_NMAX/2+1];
	mu32 fill, frames; } MicState;

static __inline__ float mic_fabs(float x) { return x < 0 ? -x : x; }
typedef union { float f; int i; } MicBits;
/* 2^x and log2(x), good to about 1e-4 relative: plenty for a gain */
static float mic_exp2(float x)
{
	MicBits u; int n; float f;
	if (x < -120.0f) return 0.0f;
	if (x > 120.0f) x = 120.0f;
	n = (int)x; if ((float)n > x) n--;
	f = x - (float)n;
	u.i = (n + 127) << 23;
	return u.f * (1.0f + f * (0.69315168f + f * (0.24013971f + f * (0.05586624f + f * (0.00894283f + f * 0.00189646f)))));
}
static float mic_log2(float x)
{
	MicBits u; int e; float m, t, t2;
	if (x < 1e-30f) x = 1e-30f;
	u.f = x; e = ((u.i >> 23) & 255) - 127; u.i = (u.i & 0x7fffff) | 0x3f800000; m = u.f;
	if (m > 1.41421356f) { m *= 0.5f; e++; }
	t = (m - 1.0f) / (m + 1.0f); t2 = t * t;
	return (float)e + t * (2.88539129f + t2 * (0.96179662f + t2 * (0.57707855f + t2 * 0.41219859f)));
}
static double mic_sin(double x)      /* set-up only: Taylor after folding to [-pi/2, pi/2] */
{
	const double pi = 3.14159265358979323846; double x2, t, s; int k;
	while (x > pi) x -= 2 * pi;
	while (x < -pi) x += 2 * pi;
	if (x > pi / 2) x = pi - x;
	if (x < -pi / 2) x = -pi - x;
	x2 = x * x; t = x; s = x;
	for (k = 1; k < 12; k++) { t *= -x2 / ((2 * k) * (2 * k + 1)); s += t; }
	return s;
}
static double mic_cos(double x) { return mic_sin(x + 1.57079632679489661923); }
static double mic_sqrt(double x) { double r = x > 1 ? x : 1; int i; for (i = 0; i < 60; i++) r = 0.5 * (r + x / r); return r; }

/* The same filters AppleHDA computes for its layouts (DspFuncEQ): sinh1 = sinh(1 / 2Q), A = 10^(dB / 40) */
static void mic_band(MicBiquad *q, int type, double fc, double sinh1, double A, double fs)
{
	double w = 6.28318530717958647693 * fc / fs, c, s, al, b0, b1, b2, a0, a1, a2, be;
	if (fc > 0.45 * fs) { q->b0 = 1; q->b1 = q->b2 = q->a1 = q->a2 = 0; return; }
	c = mic_cos(w); s = mic_sin(w); al = s * sinh1;
	if (type == 1) { b0 = (1 + c) / 2; b1 = -(1 + c); b2 = b0; a0 = 1 + al; a1 = -2 * c; a2 = 1 - al; }
	else if (type == 4) { b0 = 1 + al * A; b1 = -2 * c; b2 = 1 - al * A; a0 = 1 + al / A; a1 = -2 * c; a2 = 1 - al / A; }
	else { be = (A * A + 1) / 0.70710678 - (A - 1) * (A - 1); be = be > 0 ? mic_sqrt(be) * s : 0;
		b0 = A * ((A + 1) + (A - 1) * c + be); b1 = -2 * A * ((A - 1) + (A + 1) * c); b2 = A * ((A + 1) + (A - 1) * c - be);
		a0 = (A + 1) - (A - 1) * c + be; a1 = 2 * ((A - 1) - (A + 1) * c); a2 = (A + 1) - (A - 1) * c - be; }
	q->b0 = (float)(b0 / a0); q->b1 = (float)(b1 / a0); q->b2 = (float)(b2 / a0); q->a1 = (float)(a1 / a0); q->a2 = (float)(a2 / a0);
}
/* voice = 1: the internal mics (gain + voice EQ); 0: a mic in the jack (rumble filter and noise reduction only) */
static void mic_setup(MicTables *t, mu32 rate, int voice)
{
	mu32 n = rate <= 50000 ? 1024 : 2048, i, j, k, bits; double hopms;
	t->rate = rate; t->n = n; t->hop = n / 4;
	for (i = 0; i < n / 2; i++) { t->cosw[i] = (float)mic_cos(6.28318530717958647693 * i / n); t->sinw[i] = (float)mic_sin(6.28318530717958647693 * i / n); }
	for (i = 0; i < n; i++) t->win[i] = (float)mic_sin(3.14159265358979323846 * (i + 0.5) / n);   /* sine window twice = Hann; 75 % overlap sums to 2 */
	for (bits = 0; (1u << bits) < n; bits++) ;
	for (i = 0; i < n; i++) { for (j = 0, k = 0; k < bits; k++) if (i >> k & 1) j |= 1u << (bits - 1 - k); t->rev[i] = (unsigned short)j; }
	/* sinh(1/(2Q)): Q .707 -> .767, .8 -> .6665, .7 -> .7763 ; A = 10^(dB/40) */
	t->nbands = 0;
	mic_band(&t->eq[t->nbands++], 1, 110, 0.7675, 1, rate);
	if (voice) {
		mic_band(&t->eq[t->nbands++], 4, 280, 0.6665, 0.7943, rate);    /* -4 dB: boxiness */
		mic_band(&t->eq[t->nbands++], 4, 650, 0.6665, 0.8913, rate);    /* -2 dB */
		mic_band(&t->eq[t->nbands++], 4, 3400, 0.7763, 1.3335, rate);   /* +5 dB: consonants */
		mic_band(&t->eq[t->nbands++], 6, 6500, 0.7675, 1.1885, rate);   /* +3 dB: air */
	}
	t->gain = voice == 2 ? 3.76f : voice ? 7.08f : 1.0f; t->vol = 1.0f;     /* +11.5 dB on AppleHDA's hardware level (+30 dB), +17 on VoodooHDA's (+24.5): equally loud */
	hopms = 1000.0 * t->hop / rate;
	t->aNoise = mic_exp2((float)(hopms / 16.0) * mic_log2(0.8f));
	t->aPres = mic_exp2((float)(hopms / 16.0) * mic_log2(0.9f));
	t->aDD = mic_exp2((float)(hopms / 8.0) * mic_log2(0.95f));
	t->cap = n * 1.6e-4f;          /* white noise at -55 dBFS before the gain */
	t->lgmin = mic_log2(0.1f);     /* at most 20 dB */
}
static void mic_reset(MicState *s, const float *noise, mu32 n)
{
	mu32 i; char *p = (char *)s;
	for (i = 0; i < sizeof(*s); i++) p[i] = 0;
	if (noise) { for (i = 0; i <= n / 2; i++) s->noise[i] = noise[i]; s->frames = 8; }
}
static void mic_fft(const MicTables *t, float *re, float *im)     /* in place, decimation in time; inverse = swap re and im */
{
	mu32 n = t->n, i, j, k, m, st;
	for (i = 0; i < n; i++) { j = t->rev[i]; if (j > i) { float a = re[i]; re[i] = re[j]; re[j] = a; a = im[i]; im[i] = im[j]; im[j] = a; } }
	for (m = 1, st = n / 2; m < n; m <<= 1, st >>= 1)
		for (k = 0; k < m; k++) {
			float c = t->cosw[k * st], s = t->sinw[k * st];
			for (i = k; i < n; i += 2 * m) {
				float a = re[i + m] * c + im[i + m] * s, b = im[i + m] * c - re[i + m] * s;
				re[i + m] = re[i] - a; im[i + m] = im[i] - b; re[i] += a; im[i] += b;
			}
		}
}
static void mic_frame(const MicTables *t, MicState *s, int reduce)
{
	mu32 n = t->n, h = n / 2, hop = t->hop, i, k; float *re = s->re, *im = s->im, y0 = 0;
	for (i = 0; i < n; i++) { re[i] = s->in[0][i] * t->win[i]; im[i] = s->in[1][i] * t->win[i]; y0 += re[i] * re[i] + im[i] * im[i]; }
	if (reduce && y0 > 2e-5f) {          /* a muted input (below about -95 dBFS) says nothing about the room: keep what was learned */
		mic_fft(t, re, im);
		for (k = 0; k <= h; k++) {
			mu32 m = (n - k) & (n - 1); float y, nz, ga, p, xi, v, lg, e, gl;
			y = 0.5f * (re[k] * re[k] + im[k] * im[k] + re[m] * re[m] + im[m] * im[m]) + 1e-12f;     /* |L|^2 + |R|^2 */
			nz = s->noise[k];
			if (s->frames < 8) { nz = s->frames ? nz + (y - nz) * 0.2f : y; if (nz > t->cap) nz = t->cap; }      /* first 40 ms: whatever is there, but no louder than a noisy room */
			if (nz < 1e-12f) nz = 1e-12f;
			ga = y / nz; if (ga > 1000.0f) ga = 1000.0f;
			/* speech presence with the fixed prior SNR of 15 dB */
			p = 1.0f / (1.0f + 32.62f * mic_exp2(-1.39840f * ga));                     /* xi/(1+xi) * log2(e) = 0.96935 * 1.442695 */
			s->pbar[k] = t->aPres * s->pbar[k] + (1.0f - t->aPres) * p;
			e = p; if (s->pbar[k] > 0.99f && e > 0.99f) e = 0.99f;
			s->noise[k] = t->aNoise * nz + (1.0f - t->aNoise) * (e * nz + (1.0f - e) * y);
			/* gain */
			xi = t->aDD * s->prev[k] / nz + (1.0f - t->aDD) * (ga > 1.0f ? ga - 1.0f : 0.0f);
			if (xi < 0.003f) xi = 0.003f;
			v = xi / (1.0f + xi); gl = v; v *= ga;
			if (v < 0.1f) e = -0.69541f * mic_log2(v) - 0.6f; else if (v <= 1.0f) e = -0.46479f * mic_log2(v) + 0.166f; else e = mic_exp2(-1.72740f * v - 0.86370f);
			gl *= mic_exp2(0.72135f * e); if (gl > 1.0f) gl = 1.0f;                     /* exp(E1(v)/2) */
			s->prev[k] = gl * gl * y;
			lg = mic_log2(gl); s->g[k] = lg < t->lgmin ? t->lgmin : lg;
		}
		for (k = 0; k <= h; k++) {                                                        /* light smoothing over neighbours: no musical noise */
			mu32 m = (n - k) & (n - 1); float a = s->g[k ? k - 1 : 0], b = s->g[k], c = s->g[k < h ? k + 1 : h], g;
			g = mic_exp2(0.25f * a + 0.5f * b + 0.25f * c);
			re[k] *= g; im[k] *= g; if (m != k) { re[m] *= g; im[m] *= g; }
		}
		mic_fft(t, im, re);
		{ float c = 1.0f / (float)n; for (i = 0; i < n; i++) { re[i] *= c; im[i] *= c; } }
		if (s->frames < 8) s->frames++;
	}
	for (i = 0; i < n; i++) { s->ola[0][i] += 0.5f * re[i] * t->win[i]; s->ola[1][i] += 0.5f * im[i] * t->win[i]; }
	for (k = 0; k < 2; k++) {
		for (i = 0; i < hop; i++) s->out[k][i] = s->ola[k][i];
		for (i = 0; i < n - hop; i++) { s->ola[k][i] = s->ola[k][i + hop]; s->in[k][i] = s->in[k][i + hop]; }
		for (i = n - hop; i < n; i++) s->ola[k][i] = 0;
	}
}
static __inline__ float mic_soft(float x)     /* clean up to -3 dBFS, then bends instead of clipping */
{
	float a = mic_fabs(x), d;
	if (a <= 0.707f) return x;
	d = (a - 0.707f) / 0.293f; a = 0.707f + 0.293f * d / (1.0f + d);
	return x < 0 ? -a : a;
}
/* x: interleaved, ch channels, the first two are processed (a mono stream uses the same data twice) */
static void mic_process(const MicTables *t, MicState *s, float *x, mu32 frames, mu32 ch, int reduce)
{
	mu32 i, c, b, base = t->n - t->hop;
	for (i = 0; i < frames; i++, x += ch) {
		for (c = 0; c < 2; c++) {
			float v = x[c < ch ? c : 0] * t->gain + 1e-15f;
			for (b = 0; b < t->nbands; b++) {
				const MicBiquad *q = &t->eq[b]; float *z = s->z[c][b], y = q->b0 * v + z[0];
				z[0] = q->b1 * v - q->a1 * y + z[1]; z[1] = q->b2 * v - q->a2 * y; v = y;
			}
			s->in[c][base + s->fill] = v;
		}
		x[0] = mic_soft(t->vol * s->out[0][s->fill]); if (ch > 1) x[1] = mic_soft(t->vol * s->out[1][s->fill]);
		if (++s->fill == t->hop) { mic_frame(t, s, reduce); s->fill = 0; }
	}
}
#endif
