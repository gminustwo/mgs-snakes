#include "Runtime/DoubleBits.h"
#include "Runtime/Math.h"
#include "Runtime/MathParts.h"

f64 sin(f64 x) {
    f64 rest[2];
    f64 tail = 0.0;
    s32 quarters;
    s32 size = HIGH(x);

    size &= ALL_BUT_SIGN;
    if (size <= 0x3FE921FB) {                               /* pi / 4 */
        return SinCore(x, tail, 0);
    } else if (size >= INFINITE_HIGH) {
        return x - x;
    } else {
        quarters = ReduceAngle(x, rest);
        switch (quarters & 3) {
        case 0:
            return SinCore(rest[0], rest[1], 1);
        case 1:
            return CosCore(rest[0], rest[1]);
        case 2:
            return -SinCore(rest[0], rest[1], 1);
        default:
            return -CosCore(rest[0], rest[1]);
        }
    }
}
