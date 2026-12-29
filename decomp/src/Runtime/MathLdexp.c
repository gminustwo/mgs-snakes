#include "Runtime/DoubleBits.h"
#include "Runtime/Math.h"

#define HUGE 1.0e300
#define TINY 1.0e-300

enum { kNotANumber = 1, kInfinite, kZero, kNormal, kSubnormal };

static inline s32 KindOf(f64 x) {
    switch (HIGH(x) & INFINITE_HIGH) {
    case INFINITE_HIGH:
        if ((HIGH(x) & FRACTION_HIGH) || LOW(x)) return kNotANumber;
        return kInfinite;
    case 0:
        if ((HIGH(x) & FRACTION_HIGH) || LOW(x)) return kSubnormal;
        return kZero;
    }
    return kNormal;
}

/* x times 2 to the power by */
f64 ldexp(f64 x, s32 by) {
    s32 exponent, high, low;

    if (KindOf(x) <= kInfinite || x == 0.0) return x;

    high = HIGH(x);
    low = LOW(x);
    exponent = (high & INFINITE_HIGH) >> 20;
    if (exponent == 0) {                                    /* 0, or too small for a leading 1 */
        if ((low | (high & ALL_BUT_SIGN)) == 0) return x;
        x *= 18014398509481984.0;                           /* 2 to the power 54 */
        high = HIGH(x);
        exponent = ((high & INFINITE_HIGH) >> 20) - 54;
        if (by < -50000) return TINY * x;
    }
    if (exponent == 0x7FF) return x + x;
    exponent = exponent + by;
    if (exponent > 0x7FE) return HUGE * copysign(HUGE, x);
    if (exponent > 0) {
        HIGH(x) = (high & 0x800FFFFF) | (exponent << 20);
        return x;
    }
    if (exponent <= -54) {
        if (by > 50000) return HUGE * copysign(HUGE, x);    /* the sum went around */
        return TINY * copysign(TINY, x);
    }
    exponent += 54;
    HIGH(x) = (high & 0x800FFFFF) | (exponent << 20);
    return x * 5.55111512312578270212e-17;                  /* 2 to the power -54 */
}
