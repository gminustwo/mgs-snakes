#include "Runtime/DoubleBits.h"
#include "Runtime/Math.h"

#define HUGE 1.0e300

/* The next whole number up. The sums with HUGE are always above 0: they only tell the processor that the result was not exact. */
f64 ceil(f64 x) {
    s32 high = HIGH(x);
    s32 low = LOW(x);
    s32 exponent = ((high >> 20) & 0x7FF) - 1023;
    u32 fraction, sum;

    if (exponent < 20) {
        if (exponent < 0) {                                 /* between -1 and 1 */
            if (HUGE + x > 0.0) {
                if (high < 0) {
                    high = SIGN_BIT;                        /* -0 */
                    low = 0;
                } else if ((high | low) != 0) {
                    high = ONE_HIGH;
                    low = 0;
                }
            }
        } else {
            fraction = FRACTION_HIGH >> exponent;
            if (((high & fraction) | low) == 0) return x;
            if (HUGE + x > 0.0) {
                if (high > 0) high += 0x100000 >> exponent;
                high &= ~fraction;
                low = 0;
            }
        }
    } else if (exponent > 51) {
        if (exponent == 0x400) return x + x;                /* infinite or not a number */
        return x;
    } else {
        fraction = 0xFFFFFFFF >> (exponent - 20);
        if ((low & fraction) == 0) return x;
        if (HUGE + x > 0.0) {
            if (high > 0) {
                if (exponent == 20) {
                    high += 1;
                } else {
                    sum = low + (1 << (52 - exponent));
                    if (sum < (u32)low) high += 1;          /* carry */
                    low = sum;
                }
            }
            low &= ~fraction;
        }
    }
    HIGH(x) = high;
    LOW(x) = low;
    return x;
}
