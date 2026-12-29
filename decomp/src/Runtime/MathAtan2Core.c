#include "Runtime/DoubleBits.h"
#include "Runtime/Math.h"
#include "Runtime/MathParts.h"

#define PI_ 3.14159265358979311600e+00
#define PI_REST 1.22464679914735317720e-16                  /* what PI_ lacks */

enum { kPlus, kYMinus, kXMinus, kBothMinus };

f64 Atan2Core(f64 y, f64 x) {
    f64 angle;
    s32 exponents, signs, xHigh, yHigh, xSize, ySize;
    u32 xLow, yLow;

    xHigh = HIGH(x);
    xSize = xHigh & ALL_BUT_SIGN;
    xLow = LOW(x);
    yHigh = HIGH(y);
    ySize = yHigh & ALL_BUT_SIGN;
    yLow = LOW(y);
    if ((xSize | ((xLow | -xLow) >> 31)) > INFINITE_HIGH || (ySize | ((yLow | -yLow) >> 31)) > INFINITE_HIGH) return x + y;
    if (((xHigh - ONE_HIGH) | xLow) == 0) return atan(y);   /* x is 1 */
    signs = ((yHigh >> 31) & 1) | ((xHigh >> 30) & 2);

    if ((ySize | yLow) == 0) {
        switch (signs) {
        case kPlus:
        case kYMinus:
            return y;
        case kXMinus:
            return PI_;
        case kBothMinus:
            return -PI_;
        }
    }
    if ((xSize | xLow) == 0) return yHigh < 0 ? -PI_ / 2.0 : PI_ / 2.0;
    if (xSize == INFINITE_HIGH) {
        if (ySize == INFINITE_HIGH) {
            switch (signs) {
            case kPlus:
                return PI_ / 4.0;
            case kYMinus:
                return -PI_ / 4.0;
            case kXMinus:
                return 3.0 * (PI_ / 4.0);
            case kBothMinus:
                return -3.0 * (PI_ / 4.0);
            }
        } else {
            switch (signs) {
            case kPlus:
                return 0.0;
            case kYMinus:
                return -0.0;
            case kXMinus:
                return PI_;
            case kBothMinus:
                return -PI_;
            }
        }
    }
    if (ySize == INFINITE_HIGH) return yHigh < 0 ? -PI_ / 2.0 : PI_ / 2.0;

    exponents = (ySize - xSize) >> 20;
    if (exponents > 60) {
        angle = PI_ / 2.0;
    } else if (xHigh < 0 && exponents < -60) {
        angle = 0.0;
    } else {
        angle = atan(__fabs(y / x));
    }
    switch (signs) {
    case kPlus:
        return angle;
    case kYMinus:
        HIGH(angle) ^= SIGN_BIT;
        return angle;
    case kXMinus:
        return PI_ - (angle - PI_REST);
    default:
        return (angle - PI_REST) - PI_;
    }
}
