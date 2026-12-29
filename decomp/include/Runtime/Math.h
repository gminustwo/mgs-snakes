#ifndef RUNTIME_MATH_H
#define RUNTIME_MATH_H

#include "types.h"

/* The compiler's library (math.h). */

f64 sin(f64 x);
f64 cos(f64 x);
f64 asin(f64 x);
f64 atan2(f64 y, f64 x);
f64 fmod(f64 x, f64 y);
f64 pow(f64 x, f64 y);
f64 tan(f64 x);
f64 acos(f64 x);
f64 atan(f64 x);
f64 floor(f64 x);
f64 ceil(f64 x);
f64 copysign(f64 x, f64 y);
f64 frexp(f64 x, s32* exponent);
f64 ldexp(f64 x, s32 by);
f64 modf(f64 x, f64* whole);

/* For floats: math.h's powf, tanf, sinf, cosf and atanf in the main program; the module has copies of its own (Engine/Math.h). */
f32 PowFloat(f32 x, f32 y);         /* 80018580 */
f32 TanFloat(f32 x);
f32 SinFloat(f32 x);
f32 CosFloat(f32 x);
f32 AtanFloat(f32 x);

enum { kFloatNan = 1, kFloatInfinite, kFloatZero, kFloatNormal, kFloatTiny };      /* tiny: too small to be normal */
s32 FloatKind(f32 x);               /* 80018634  __fpclassifyf */

extern const s32 __float_min[];     /* 8027DDD8  the smallest normal number's bits */
#define FLT_MIN (*(const f32*)__float_min)
extern const s32 __float_max[];     /* 8027DDDC  the largest one's */
#define FLT_MAX (*(const f32*)__float_max)

#endif
