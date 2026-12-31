// Mac OS X 10.5 (Darwin 9) kernel: no exported operator new[]/delete[] and no libgcc 64-bit division helpers
// (gcc 4.0 kexts linked libcc_kext.a statically). Compiled into VoodooPS2Controller only; its plugins list the
// controller as an OSBundleLibrary, so the 10.5 linker resolves their references here.
#include <IOKit/IOLib.h>
void * operator new[](size_t size) { return operator new(size); }
void operator delete[](void * ptr) { operator delete(ptr); }
extern "C" {
// Bitwise long division: only shifts, compares and subtractions on 64-bit values, which i386 does inline
// (no call back into these helpers). Division by zero returns 0 (no trap in the kernel).
uint64_t __udivmoddi4(uint64_t a, uint64_t b, uint64_t * rem)
{
    uint64_t q = 0, r = 0;
    if (b == 0) { if (rem) *rem = 0; return 0; }
    for (int i = 63; i >= 0; i--) {
        r = (r << 1) | ((a >> i) & 1);
        if (r >= b) { r -= b; q |= (1ULL << i); }
    }
    if (rem) *rem = r;
    return q;
}
uint64_t __udivdi3(uint64_t a, uint64_t b) { return __udivmoddi4(a, b, 0); }
uint64_t __umoddi3(uint64_t a, uint64_t b) { uint64_t r; __udivmoddi4(a, b, &r); return r; }
int64_t __divdi3(int64_t a, int64_t b)
{
    uint64_t ua = a < 0 ? 0 - (uint64_t)a : (uint64_t)a, ub = b < 0 ? 0 - (uint64_t)b : (uint64_t)b;
    uint64_t q = __udivmoddi4(ua, ub, 0);
    return ((a < 0) != (b < 0)) ? (int64_t)(0 - q) : (int64_t)q;
}
int64_t __moddi3(int64_t a, int64_t b)
{
    uint64_t ua = a < 0 ? 0 - (uint64_t)a : (uint64_t)a, ub = b < 0 ? 0 - (uint64_t)b : (uint64_t)b, r;
    __udivmoddi4(ua, ub, &r);
    return a < 0 ? (int64_t)(0 - r) : (int64_t)r;
}
}
