#ifndef RUNTIME_MATHPARTS_H
#define RUNTIME_MATHPARTS_H

#include "types.h"

/* What the library's math functions are made of (src/Runtime/Math*.c), all for doubles; angles in radians. The public functions around
   them are in Math.h. The methods are those of Sun's fdlibm, which the compiler's library was made from; the C here is written from the
   game's instructions. */

f64 AcosCore(f64 x);                                        /* 80015114 */
f64 AsinCore(f64 x);                                        /* 80015424 */
f64 Atan2Core(f64 y, f64 x);                                /* 80015688 */
f64 FmodCore(f64 x, f64 y);                                 /* 80015918 */
f64 PowCore(f64 x, f64 y);                                  /* 80015C54 */

/* Takes quarters of a circle off x until pi / 4 at most is left, as rest[0] + rest[1]. Returns how many (the lower bits). */
s32 ReduceAngle(f64 x, f64* rest);                          /* 80016508 */
/* The same for large numbers: x in `count` pieces of 24 bits, the first times 2 to the power exponent. precision: 0 to 3, how many
   doubles the result gets. twoOverPi: its digits, 24 bits each. */
s32 ReduceLargeAngle(f64* x, f64* rest, s32 exponent, s32 count, s32 precision, const s32* twoOverPi);   /* 8001699C */

/* For x between -pi / 4 and pi / 4; tail is what x lacks in precision. */
f64 CosCore(f64 x, f64 tail);                               /* 800168A8 */
f64 SinCore(f64 x, f64 tail, s32 hasTail);                  /* 800177F0 */
f64 TanCore(f64 x, f64 tail, s32 kind);                     /* 80017890  kind 1: the tangent, -1: -1 / tangent */

#endif
