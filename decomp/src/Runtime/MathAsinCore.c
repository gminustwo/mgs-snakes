#include "Runtime/DoubleBits.h"
#include "Runtime/MathParts.h"

#define HUGE 1.0e300
#define HALF_PI 1.57079632679489655800e+00
#define HALF_PI_REST 6.12323399573676603587e-17             /* what HALF_PI lacks */
#define QUARTER_PI 7.85398163397448278999e-01
/* The arcsine of x is close to x + x * P(x * x) / Q(x * x) up to 0.5. */
#define P0 1.66666666666666657415e-01
#define P1 -3.25565818622400915405e-01
#define P2 2.01212532134862925881e-01
#define P3 -4.00555345006794114027e-02
#define P4 7.91534994289814532176e-04
#define P5 3.47933107596021167570e-05
#define Q1 -2.40339491173441421878e+00
#define Q2 2.02094576023350569471e+00
#define Q3 -6.88283971605453293030e-01
#define Q4 7.70381505559019352791e-02

f64 AsinCore(f64 x) {
    f64 square, ratio, p, q, error, r, root;
    s32 high = HIGH(x);
    s32 size = high & ALL_BUT_SIGN;

    if (size >= ONE_HIGH) {
        if (((size - ONE_HIGH) | LOW(x)) == 0) return x * HALF_PI + x * HALF_PI_REST;
        return NOT_A_NUMBER;
    } else if (size < 0x3FE00000) {                         /* below 0.5 */
        if (size < 0x3E400000) {                            /* below 2 to the power -27 */
            if (HUGE + x > 1.0) return x;                   /* always */
        } else {
            square = x * x;
        }
        p = square * (P0 + square * (P1 + square * (P2 + square * (P3 + square * (P4 + square * P5)))));
        q = 1.0 + square * (Q1 + square * (Q2 + square * (Q3 + square * Q4)));
        ratio = p / q;
        return x + x * ratio;
    }

    /* through half the angle */
    ratio = 1.0 - __fabs(x);
    square = ratio * 0.5;
    p = square * (P0 + square * (P1 + square * (P2 + square * (P3 + square * (P4 + square * P5)))));
    q = 1.0 + square * (Q1 + square * (Q2 + square * (Q3 + square * Q4)));
    root = SquareRoot(square);
    if (size >= 0x3FEF3333) {                               /* 0.975 */
        ratio = p / q;
        square = HALF_PI - (2.0 * (root + root * ratio) - HALF_PI_REST);
    } else {
        ratio = root;
        LOW(ratio) = 0;
        error = (square - ratio * ratio) / (root + ratio);
        r = p / q;
        p = 2.0 * root * r - (HALF_PI_REST - 2.0 * error);
        q = QUARTER_PI - 2.0 * ratio;
        square = QUARTER_PI - (p - q);
    }
    if (high > 0) return square;
    return -square;
}
