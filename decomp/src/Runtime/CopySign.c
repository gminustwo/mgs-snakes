#include "Runtime/DoubleBits.h"
#include "Runtime/Math.h"

/* x with the sign of y */
f64 copysign(f64 x, f64 y) {
    HIGH(x) = (HIGH(x) & ALL_BUT_SIGN) | (HIGH(y) & SIGN_BIT);
    return x;
}
