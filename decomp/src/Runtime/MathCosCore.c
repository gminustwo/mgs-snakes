#include "Runtime/DoubleBits.h"
#include "Runtime/MathParts.h"

/* The factors of x^4, x^6 ... x^14: close to 1/4!, -1/6!, ... */
#define C1 4.16666666666666019037e-02
#define C2 -1.38888888888741095749e-03
#define C3 2.48015872894767294178e-05
#define C4 -2.75573143513906633035e-07
#define C5 2.08757232129817482790e-09
#define C6 -1.13596475577881948265e-11

f64 CosCore(f64 x, f64 tail) {
    f64 part, half, square, sum, near;
    s32 size = HIGH(x) & ALL_BUT_SIGN;

    if (size < 0x3E400000) {                                /* below 2 to the power -27 */
        if ((s32)x == 0) return 1.0;
    }
    square = x * x;
    sum = square * (C1 + square * (C2 + square * (C3 + square * (C4 + square * (C5 + square * C6)))));
    if (size < 0x3FD33333) {                                /* 0.3 */
        return 1.0 - (0.5 * square - (square * sum - x * tail));
    } else {
        if (size > 0x3FE90000) {                            /* 0.78125 */
            part = 0.28125;
        } else {
            HIGH(part) = size - 0x200000;                   /* a quarter of x, exact in 1 - part */
            LOW(part) = 0;
        }
        half = 0.5 * square - part;
        near = 1.0 - part;
        return near - (half - (square * sum - x * tail));
    }
}
