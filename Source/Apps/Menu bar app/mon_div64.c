/* AspireSMC 2.8 - 64-bit division helpers for the 32-bit (i386) builds only.
 *
 * clang turns a 64-bit / or % on i386 into calls to __udivdi3, __divdi3, __umoddi3 and __moddi3. On a Mac those live in
 * libgcc_s / libcompiler_rt, and which image exports them changed between 10.4 and 10.7. These local copies keep the
 * 10.4 / 10.5 pane and menu bar app free of that dependency. Only 32-bit operations are used here (a 64-bit / in this
 * file would call itself). Not built for x86_64. */
#ifdef __i386__
typedef unsigned long long u64;
typedef long long s64;
typedef unsigned int u32;

static u64 udivmod(u64 n, u64 d, u64 *rem) {
	if (d == 0) {                                   /* what the hardware would do: trap */
		__builtin_trap();
	}
	if ((n >> 32) == 0 && (d >> 32) == 0) {         /* the common case: both fit in 32 bits */
		u32 a = (u32)n, b = (u32)d;
		if (rem)
			*rem = a % b;
		return a / b;
	}
	if (d > n) {
		if (rem)
			*rem = n;
		return 0;
	}
	int shift = __builtin_clzll(d) - __builtin_clzll(n);
	d <<= shift;
	u64 q = 0;
	for (int i = 0; i <= shift; i++) {
		q <<= 1;
		if (n >= d) {
			n -= d;
			q |= 1;
		}
		d >>= 1;
	}
	if (rem)
		*rem = n;
	return q;
}

u64 __udivdi3(u64 n, u64 d) {
	return udivmod(n, d, 0);
}

u64 __umoddi3(u64 n, u64 d) {
	u64 r;
	udivmod(n, d, &r);
	return r;
}

s64 __divdi3(s64 a, s64 b) {
	int neg = (a < 0) != (b < 0);
	u64 q = udivmod(a < 0 ? 0 - (u64)a : (u64)a, b < 0 ? 0 - (u64)b : (u64)b, 0);
	return neg ? (s64)(0 - q) : (s64)q;
}

s64 __moddi3(s64 a, s64 b) {
	u64 r;
	udivmod(a < 0 ? 0 - (u64)a : (u64)a, b < 0 ? 0 - (u64)b : (u64)b, &r);
	return a < 0 ? (s64)(0 - r) : (s64)r;
}
#endif
