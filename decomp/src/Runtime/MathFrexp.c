#include "Runtime/DoubleBits.h"
#include "Runtime/Math.h"

/* x as 0.5 to 1 times 2 to the power exponent */
f64 frexp(f64 x, s32* exponent) {
    s32 high = HIGH(x);
    s32 size = high & ALL_BUT_SIGN;
    s32 low = LOW(x);

    *exponent = 0;
    if (size >= INFINITE_HIGH || (size | low) == 0) return x;
    if (size < 0x100000) {                                  /* too small for a leading 1 */
        x *= 18014398509481984.0;                           /* 2 to the power 54 */
        high = HIGH(x);
        size = high & ALL_BUT_SIGN;
        *exponent = -54;
    }
    *exponent += (size >> 20) - 1022;
    high = (high & 0x800FFFFF) | 0x3FE00000;
    HIGH(x) = high;
    return x;
}
