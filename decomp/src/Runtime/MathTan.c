#include "Runtime/DoubleBits.h"
#include "Runtime/Math.h"
#include "Runtime/MathParts.h"

f64 tan(f64 x) {
    f64 rest[2];
    f64 tail = 0.0;
    s32 quarters;
    s32 size = HIGH(x);

    size &= ALL_BUT_SIGN;
    if (size <= 0x3FE921FB) {                               /* pi / 4 */
        return TanCore(x, tail, 1);
    } else if (size >= INFINITE_HIGH) {
        return x - x;
    } else {
        quarters = ReduceAngle(x, rest);
        return TanCore(rest[0], rest[1], 1 - ((quarters & 1) << 1));
    }
}
