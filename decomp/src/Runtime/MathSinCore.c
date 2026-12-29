#include "Runtime/DoubleBits.h"
#include "Runtime/MathParts.h"

/* The factors of x^3, x^5 ... x^13: close to -1/3!, 1/5!, ... */
#define S1 -1.66666666666666324348e-01
#define S2 8.33333333332248946124e-03
#define S3 -1.98412698298579493134e-04
#define S4 2.75573137070700676789e-06
#define S5 -2.50507602534068634195e-08
#define S6 1.58969099521155010221e-10

f64 SinCore(f64 x, f64 tail, s32 hasTail) {
    f64 square, cube, sum;
    s32 size = HIGH(x) & ALL_BUT_SIGN;

    if (size < 0x3E400000) {                                /* below 2 to the power -27 */
        if ((s32)x == 0) return x;
    }
    square = x * x;
    cube = square * x;
    sum = S2 + square * (S3 + square * (S4 + square * (S5 + square * S6)));
    if (hasTail == 0) {
        return x + cube * (S1 + square * sum);
    } else {
        return x - ((square * (0.5 * tail - cube * sum) - tail) - cube * S1);
    }
}
