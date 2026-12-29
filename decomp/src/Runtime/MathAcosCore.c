#include "Runtime/DoubleBits.h"
#include "Runtime/MathParts.h"

#define PI_ 3.14159265358979311600e+00
#define HALF_PI 1.57079632679489655800e+00
#define HALF_PI_REST 6.12323399573676603587e-17             /* what HALF_PI lacks */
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

f64 AcosCore(f64 x) {
    f64 square, p, q, ratio, rest, root, error, top;
    s32 high = HIGH(x);
    s32 size = high & ALL_BUT_SIGN;

    if (size >= ONE_HIGH) {
        if (((size - ONE_HIGH) | LOW(x)) == 0) {
            if (high > 0) return 0.0;
            return PI_;
        }
        return NOT_A_NUMBER;
    }
    if (size < 0x3FE00000) {                                /* below 0.5 */
        if (size <= 0x3C600000) return HALF_PI;
        square = x * x;
        p = square * (P0 + square * (P1 + square * (P2 + square * (P3 + square * (P4 + square * P5)))));
        q = 1.0 + square * (Q1 + square * (Q2 + square * (Q3 + square * Q4)));
        ratio = p / q;
        return HALF_PI - (x - (HALF_PI_REST - x * ratio));
    } else if (high < 0) {                                  /* through half the angle */
        square = (1.0 + x) * 0.5;
        p = square * (P0 + square * (P1 + square * (P2 + square * (P3 + square * (P4 + square * P5)))));
        q = 1.0 + square * (Q1 + square * (Q2 + square * (Q3 + square * Q4)));
        root = SquareRoot(square);
        ratio = p / q;
        rest = ratio * root - HALF_PI_REST;
        return PI_ - 2.0 * (root + rest);
    } else {
        square = (1.0 - x) * 0.5;
        root = SquareRoot(square);
        top = root;
        LOW(top) = 0;
        error = (square - top * top) / (root + top);
        p = square * (P0 + square * (P1 + square * (P2 + square * (P3 + square * (P4 + square * P5)))));
        q = 1.0 + square * (Q1 + square * (Q2 + square * (Q3 + square * Q4)));
        ratio = p / q;
        rest = ratio * root + error;
        return 2.0 * (top + rest);
    }
}
