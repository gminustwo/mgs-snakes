#include "Runtime/DoubleBits.h"
#include "Runtime/MathParts.h"

static const f64 kZeros[2] = {0.0, -0.0};

/* What x / y leaves, with the sign of x: a long division bit by bit, so it is exact. */
f64 FmodCore(f64 x, f64 y) {
    s32 n, xHigh, yHigh, high, xExponent, yExponent, sign, i;
    u32 xLow, yLow, low;

    xHigh = HIGH(x);
    xLow = LOW(x);
    yHigh = HIGH(y);
    yLow = LOW(y);
    sign = xHigh & SIGN_BIT;
    xHigh ^= sign;
    yHigh &= ALL_BUT_SIGN;

    if ((yHigh | yLow) == 0 || xHigh >= INFINITE_HIGH || (yHigh | ((yLow | -yLow) >> 31)) > INFINITE_HIGH) return (x * y) / (x * y);
    if (xHigh <= yHigh) {
        if (xHigh < yHigh || xLow < yLow) return x;
        if (xLow == yLow) return kZeros[(u32)sign >> 31];
    }

    /* The exponents; numbers too small for a leading 1 have theirs counted. */
    if (xHigh < 0x100000) {
        if (xHigh == 0) {
            for (xExponent = -1043, i = xLow; i > 0; i <<= 1) xExponent -= 1;
        } else {
            for (xExponent = -1022, i = xHigh << 11; i > 0; i <<= 1) xExponent -= 1;
        }
    } else {
        xExponent = (xHigh >> 20) - 1023;
    }
    if (yHigh < 0x100000) {
        if (yHigh == 0) {
            for (yExponent = -1043, i = yLow; i > 0; i <<= 1) yExponent -= 1;
        } else {
            for (yExponent = -1022, i = yHigh << 11; i > 0; i <<= 1) yExponent -= 1;
        }
    } else {
        yExponent = (yHigh >> 20) - 1023;
    }

    /* The fractions with their leading 1 in the same place */
    if (xExponent >= -1022) {
        xHigh = 0x100000 | (FRACTION_HIGH & xHigh);
    } else {
        n = -1022 - xExponent;
        if (n <= 31) {
            xHigh = (xHigh << n) | (xLow >> (32 - n));
            xLow <<= n;
        } else {
            xHigh = xLow << (n - 32);
            xLow = 0;
        }
    }
    if (yExponent >= -1022) {
        yHigh = 0x100000 | (FRACTION_HIGH & yHigh);
    } else {
        n = -1022 - yExponent;
        if (n <= 31) {
            yHigh = (yHigh << n) | (yLow >> (32 - n));
            yLow <<= n;
        } else {
            yHigh = yLow << (n - 32);
            yLow = 0;
        }
    }

    n = xExponent - yExponent;
    while (n--) {
        high = xHigh - yHigh;
        low = xLow - yLow;
        if (xLow < yLow) high -= 1;
        if (high < 0) {
            xHigh = xHigh + xHigh + (xLow >> 31);
            xLow = xLow + xLow;
        } else {
            if ((high | low) == 0) return kZeros[(u32)sign >> 31];
            xHigh = high + high + (low >> 31);
            xLow = low + low;
        }
    }
    high = xHigh - yHigh;
    low = xLow - yLow;
    if (xLow < yLow) high -= 1;
    if (high >= 0) {
        xHigh = high;
        xLow = low;
    }

    /* back to a double */
    if ((xHigh | xLow) == 0) return kZeros[(u32)sign >> 31];
    while (xHigh < 0x100000) {
        xHigh = xHigh + xHigh + (xLow >> 31);
        xLow = xLow + xLow;
        yExponent -= 1;
    }
    if (yExponent >= -1022) {
        xHigh = (xHigh - 0x100000) | ((yExponent + 1023) << 20);
        HIGH(x) = xHigh | sign;
        LOW(x) = xLow;
    } else {
        n = -1022 - yExponent;
        if (n <= 20) {
            xLow = (xLow >> n) | ((u32)xHigh << (32 - n));
            xHigh >>= n;
        } else if (n <= 31) {
            xLow = (xHigh << (32 - n)) | (xLow >> n);
            xHigh = sign;
        } else {
            xLow = xHigh >> (n - 32);
            xHigh = sign;
        }
        HIGH(x) = xHigh | sign;
        LOW(x) = xLow;
    }
    return x;
}
