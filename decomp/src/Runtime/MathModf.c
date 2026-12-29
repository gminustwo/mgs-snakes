#include "Runtime/DoubleBits.h"
#include "Runtime/Math.h"

/* Splits x into its whole part and the fraction, which is returned; both have the sign of x. */
f64 modf(f64 x, f64* whole) {
    s32 high = HIGH(x);
    s32 low = LOW(x);
    s32 exponent = ((high >> 20) & 0x7FF) - 1023;
    u32 fraction;

    if (exponent < 20) {
        if (exponent < 0) {                                 /* between -1 and 1 */
            HIGH(*whole) = high & SIGN_BIT;
            LOW(*whole) = 0;
            return x;
        } else {
            fraction = FRACTION_HIGH >> exponent;
            if (((high & fraction) | low) == 0) {
                *whole = x;
                HIGH(x) = high & SIGN_BIT;
                LOW(x) = 0;
                return x;
            } else {
                HIGH(*whole) = high & ~fraction;
                LOW(*whole) = 0;
                return x - *whole;
            }
        }
    } else if (exponent > 51) {                             /* too large for a fraction */
        *whole = x * 1.0;
        HIGH(x) = high & SIGN_BIT;
        LOW(x) = 0;
        return x;
    } else {
        fraction = 0xFFFFFFFF >> (exponent - 20);
        if ((low & fraction) == 0) {
            *whole = x;
            HIGH(x) = high & SIGN_BIT;
            LOW(x) = 0;
            return x;
        } else {
            HIGH(*whole) = high;
            LOW(*whole) = low & ~fraction;
            return x - *whole;
        }
    }
}
